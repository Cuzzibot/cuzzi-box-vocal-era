#pragma once

#include "DspUtil.h"
#include "Ducker.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace cb::dsp
{
// ECHO: tape-style delay.
//  - delay time glides (pitchy "tape" repitch when you change it)
//  - wow (slow) + flutter (fast) modulation
//  - feedback path is band-limited (low cut / high cut) and softly saturated,
//    so repeats get darker and dirtier like a worn tape loop - dub-ready
//  - tape voicing in the loop: pre-emphasis -> asymmetric saturation ->
//    de-emphasis (highs compress first, like tape), DC blocker so the
//    asymmetry never builds up offset, and wow = sine + slow random drift
//  - THROW: while held the vocal is sent at full level into a longer-feedback
//    echo; after release nothing new goes in and the tail rings out
//  - output auto-ducked from the dry vocal
// The Echo macro sets the return level and scales feedback up with it.
class TapeEcho
{
public:
    static constexpr float kMaxDelaySec = 2.2f;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& d : lines) d.resize ((int) (kMaxDelaySec * sr) + 64);
        glide = onePoleCoeff (0.18f, sr);
        kThrowIn = onePoleCoeff (0.004f, sr); kThrowOutA = onePoleCoeff (0.004f, sr); kThrowOutR = onePoleCoeff (1.6f, sr);
        kDrift = onePoleCoeff (0.25f, sr);
        for (int c = 0; c < 2; ++c)
        {
            preEmph[(size_t) c].set (FType::HighShelf, sr, 3000.0, 0.7, 5.0);
            deEmph[(size_t) c].set (FType::HighShelf, sr, 3000.0, 0.7, -5.0);
        }
        dcK = 1.0f - 2.0f * kPi * 12.0f / sr;
        duck.prepare (sampleRate);
        levelSm.reset (sampleRate, 0.05);
        fbSm.reset (sampleRate, 0.05);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : lines) d.reset();
        for (auto& f : lowCut) f.reset();
        for (auto& f : highCut) f.reset();
        for (auto& f : preEmph) f.reset();
        for (auto& f : deEmph) f.reset();
        dcX.fill (0.0f); dcY.fill (0.0f);
        throwIn = throwOut = drift = driftT = 0.0f;
        duck.reset();
        phaseWow = phaseFlutter = 0.0f;
        delaySamples = -1.0f;
    }

    // in: dry vocal (numCh), key: duck activity, out: echo return added into out
    void process (const float* const* in, int numCh, int n, const float* key, float* const* out,
                  float amount01, float delayMs, float feedback01, float lowCutHz, float highCutHz,
                  float wow01, float duck01, float duckReleaseMs = 250.0f, bool throwOn = false) noexcept
    {
        duck.setRelease (duckReleaseMs);
        const float target = std::clamp (delayMs * 0.001f * sr, 2.0f, (float) lines[0].capacity() - 400.0f);
        if (delaySamples < 0.0f) delaySamples = target;
        levelSm.setTargetValue (std::pow (amount01, 1.3f) * 0.9f);
        fbSm.setTargetValue (feedback01 * (0.35f + 0.65f * amount01));

        for (int c = 0; c < 2; ++c)
        {
            lowCut[(size_t) c].set (FType::HighPass, sr, lowCutHz, 0.6);
            highCut[(size_t) c].set (FType::LowPass, sr, highCutHz, 0.6);
        }

        const float wowDepth = wow01 * 0.0025f * sr;      // up to 2.5 ms
        const float flutterDepth = wow01 * 0.00025f * sr; // up to 0.25 ms
        const float wowInc = 2.0f * kPi * 0.55f / sr, flutInc = 2.0f * kPi * 6.3f / sr;

        for (int i = 0; i < n; ++i)
        {
            delaySamples = target + glide * (delaySamples - target);
            phaseWow += wowInc;     if (phaseWow > 2.0f * kPi) phaseWow -= 2.0f * kPi;
            phaseFlutter += flutInc; if (phaseFlutter > 2.0f * kPi) phaseFlutter -= 2.0f * kPi;
            const float level = levelSm.getNextValue();
            // THROW: full send while held; level + feedback hold up so the tail rings out
            const float tIn = throwOn ? 1.0f : 0.0f;
            throwIn = tIn + kThrowIn * (throwIn - tIn);
            throwOut = tIn + (tIn > throwOut ? kThrowOutA : kThrowOutR) * (throwOut - tIn);
            const float outG = std::max (level, 0.8f * throwOut);
            const float inG = std::clamp ((level + std::max (0.0f, 0.8f - level) * throwIn) / std::max (outG, 1.0e-4f), 0.0f, 1.0f);
            const float fb = std::max (fbSm.getNextValue(), 0.55f * throwOut);
            const float g = duck.next (key[i], duck01) * outG;
            // slow random drift for the wow (smoothed noise, new target ~4x a second)
            if (++driftCount >= (int) (0.25f * sr)) { driftCount = 0; rng = rng * 1664525u + 1013904223u; driftT = (float) (rng >> 8) / 16777216.0f * 2.0f - 1.0f; }
            drift = driftT + kDrift * (drift - driftT);

            const float monoIn = numCh > 1 ? 0.5f * (in[0][i] + in[1][i]) : in[0][i];
            for (int c = 0; c < numCh; ++c)
            {
                // right channel modulates in a different phase for a wide, living tape image
                const float ph = c == 0 ? 0.0f : 1.7f;
                const float mod = wowDepth * (1.0f + 0.7f * std::sin (phaseWow + ph) + 0.3f * drift) + flutterDepth * (1.0f + std::sin (phaseFlutter + ph * 2.0f));
                auto& line = lines[(size_t) c];
                const float rd = line.read (delaySamples + mod + (c == 0 ? 0.0f : 0.012f * sr * amount01));
                float fbSig = highCut[(size_t) c].process (lowCut[(size_t) c].process (rd, c), c);
                // tape voicing: emphasis -> asymmetric soft saturation -> de-emphasis -> DC block
                fbSig = preEmph[(size_t) c].process (fbSig, c);
                fbSig = (fastTanh (fbSig * 1.15f + 0.1f) - kBiasOff) * 0.87f;
                fbSig = deEmph[(size_t) c].process (fbSig, c);
                const float y = fbSig - dcX[(size_t) c] + dcK * dcY[(size_t) c];
                dcX[(size_t) c] = fbSig; dcY[(size_t) c] = y;
                fbSig = y;
                const float src = (numCh > 1 ? (0.75f * in[c][i] + 0.25f * monoIn) : monoIn) * inG;
                line.push (src + fb * fbSig);
                out[c][i] += rd * g;
            }
        }
    }

private:
    float sr = 44100.0f, glide = 0.999f, delaySamples = -1.0f;
    float phaseWow = 0.0f, phaseFlutter = 0.0f;
    std::array<DelayLine, 2> lines;
    std::array<Biquad, 2> lowCut, highCut, preEmph, deEmph;
    std::array<float, 2> dcX {}, dcY {};
    float dcK = 0.998f, throwIn = 0.0f, throwOut = 0.0f, kThrowIn = 0.99f, kThrowOutA = 0.99f, kThrowOutR = 0.9999f;
    float drift = 0.0f, driftT = 0.0f, kDrift = 0.9999f;
    int driftCount = 0;
    uint32_t rng = 12345u;
    static inline const float kBiasOff = fastTanh (0.1f);
    DuckGain duck;
public:
    float takeDuckDb() noexcept { return duck.takeMinDb(); }
private:
    juce::SmoothedValue<float> levelSm, fbSm;
};
} // namespace cb::dsp
