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
        duck.reset();
        phaseWow = phaseFlutter = 0.0f;
        delaySamples = -1.0f;
    }

    // in: dry vocal (numCh), key: duck activity, out: echo return added into out
    void process (const float* const* in, int numCh, int n, const float* key, float* const* out,
                  float amount01, float delayMs, float feedback01, float lowCutHz, float highCutHz,
                  float wow01, float duck01, float duckReleaseMs = 250.0f) noexcept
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
            const float fb = fbSm.getNextValue();
            const float g = duck.next (key[i], duck01) * level;

            const float monoIn = numCh > 1 ? 0.5f * (in[0][i] + in[1][i]) : in[0][i];
            for (int c = 0; c < numCh; ++c)
            {
                // right channel modulates in a different phase for a wide, living tape image
                const float ph = c == 0 ? 0.0f : 1.7f;
                const float mod = wowDepth * (1.0f + std::sin (phaseWow + ph)) + flutterDepth * (1.0f + std::sin (phaseFlutter + ph * 2.0f));
                auto& line = lines[(size_t) c];
                const float rd = line.read (delaySamples + mod + (c == 0 ? 0.0f : 0.012f * sr * amount01));
                float fbSig = highCut[(size_t) c].process (lowCut[(size_t) c].process (rd, c), c);
                fbSig = fastTanh (fbSig * 1.15f) * 0.87f;
                const float src = numCh > 1 ? (0.75f * in[c][i] + 0.25f * monoIn) : monoIn;
                line.push (src + fb * fbSig);
                out[c][i] += rd * g;
            }
        }
    }

private:
    float sr = 44100.0f, glide = 0.999f, delaySamples = -1.0f;
    float phaseWow = 0.0f, phaseFlutter = 0.0f;
    std::array<DelayLine, 2> lines;
    std::array<Biquad, 2> lowCut, highCut;
    DuckGain duck;
public:
    float takeDuckDb() noexcept { return duck.takeMinDb(); }
private:
    juce::SmoothedValue<float> levelSm, fbSm;
};
} // namespace cb::dsp
