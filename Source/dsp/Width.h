#pragma once

#include "DspUtil.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace cb::dsp
{
//==============================================================================
// Micro pitch-shift voice: dual-tap crossfaded delay-line shifter.
// Two read taps sweep through a short window half a cycle apart; each tap is
// faded with sin^2 so the two gains always sum to 1. The sweep rate sets the
// pitch ratio (a few cents here), so there are no clicks and no FFT latency.
class MicroShiftVoice
{
public:
    void prepare (float sampleRate, float maxDelaySec)
    {
        sr = sampleRate;
        window = 0.040f * sr; // 40 ms crossfade window
        line.resize ((int) ((maxDelaySec + 0.045f) * sr) + 8);
        reset();
    }
    void reset() noexcept { line.reset(); phase = 0.0f; baseDelay = -1.0f; }

    // ratio = pitch ratio (e.g. 1.005), delaySamples = fixed pre-delay
    inline float process (float x, float ratio, float delaySamples, float glide) noexcept
    {
        if (baseDelay < 0.0f) baseDelay = delaySamples;
        baseDelay = delaySamples + glide * (baseDelay - delaySamples);
        line.push (x);

        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase); // wrap into [0, 1)
        float p2 = phase + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;

        const float s1 = std::sin (kPi * phase), s2 = std::sin (kPi * p2);
        const float a = line.read (baseDelay + 2.0f + phase * window);
        const float b = line.read (baseDelay + 2.0f + p2 * window);
        return s1 * s1 * a + s2 * s2 * b;
    }

    float getWindowSamples() const noexcept { return window; }

private:
    float sr = 44100.0f, window = 1764.0f, phase = 0.0f, baseDelay = -1.0f;
    DelayLine line;
};

//==============================================================================
// WIDTH stage. Three modes, crossfaded so switching never clicks:
//  Micro Shift - two micro-pitch-shifted voices (+cents left, -cents right)
//                with separate short delays, low-cut on the wet, plus a
//                gentle side lift. Mono sum stays solid (voices are added on
//                top of an untouched centre).
//  Doubler     - two slowly detuned delay "takes" (ADT-style), panned L/R.
//  Wide        - pure mid/side widening, only above the low-cut so the low
//                end stays mono.
// The WIDTH macro sets the amount for whichever mode is active.
// Added latency: none. The dry/centre path is not delayed; the voices'
// short delays are the effect itself.
class Width
{
public:
    enum Mode { MicroShift = 0, Doubler = 1, Wide = 2 };
    static constexpr float kMaxDelayMs = 30.0f;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& d : voice) d.resize ((int) (0.08f * sr));
        for (auto& v : shift) v.prepare (sr, kMaxDelayMs * 0.001f * 1.5f + 0.005f);
        amountSm.reset (sampleRate, 0.05);
        for (auto& w : modeSm) w.reset (sampleRate, 0.06);
        centsSm.prepare (sr, 0.05f, 9.0f);
        glide = onePoleCoeff (0.08f, sr);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : voice) d.reset();
        for (auto& v : shift) v.reset();
        phA = 0.0f; phB = 1.3f;
        hp.reset(); wetHp.reset(); sideHp.reset(); wetLp.reset();
        for (auto& w : modeSm) w.setCurrentAndTargetValue (w.getTargetValue());
    }

    void process (float* const* ch, int numCh, int n, float amount01, int mode,
                  float delayMs, float detuneCents, float lowCutHz) noexcept
    {
        amountSm.setTargetValue (amount01);
        for (int m = 0; m < 3; ++m) modeSm[(size_t) m].setTargetValue (m == mode ? 1.0f : 0.0f);
        centsSm.target = detuneCents;
        const float cents = centsSm.next (n);
        const float rUp = std::pow (2.0f, cents / 1200.0f), rDown = 1.0f / rUp;
        delayMs = std::clamp (delayMs, 1.0f, kMaxDelayMs);

        // doubler LFO depth for a given detune: ratio-1 = 2*pi*f*depth
        const float fA = 0.31f, fB = 0.43f;
        const float ratio = rUp - 1.0f;
        const float depthA = ratio / (2.0f * kPi * fA) * sr;
        const float depthB = ratio / (2.0f * kPi * fB) * sr;
        const float baseA = delayMs * 0.001f * sr;
        const float baseB = delayMs * 1.37f * 0.001f * sr;
        const float shiftL = delayMs * 0.001f * sr;
        const float shiftR = delayMs * 1.45f * 0.001f * sr; // separate delays per side
        hp.set (FType::HighPass, sr, 180.0, 0.7);
        wetHp.set (FType::HighPass, sr, lowCutHz, 0.7);
        wetLp.set (FType::LowPass, sr, 12000.0, 0.7);
        sideHp.set (FType::HighPass, sr, lowCutHz, 0.7);

        const float incA = 2.0f * kPi * fA / sr, incB = 2.0f * kPi * fB / sr;
        for (int i = 0; i < n; ++i)
        {
            const float a = amountSm.getNextValue();
            const float wMs = modeSm[0].getNextValue(), wDb = modeSm[1].getNextValue(), wWd = modeSm[2].getNextValue();
            phA += incA; if (phA > 2.0f * kPi) phA -= 2.0f * kPi;
            phB += incB; if (phB > 2.0f * kPi) phB -= 2.0f * kPi;

            const float mono = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];

            // doubler voices (always running so mode changes crossfade cleanly)
            const float src = hp.process (mono, 0);
            voice[0].push (src);
            voice[1].push (src);
            const float vA = voice[0].read (baseA + depthA * (1.0f + std::sin (phA)) + 2.0f);
            const float vB = voice[1].read (baseB + depthB * (1.0f + std::sin (phB)) + 2.0f);

            // micro-shift voices: low-cut + soft top on the wet feed
            const float wetIn = wetLp.process (wetHp.process (mono, 0), 0);
            const float sL = shift[0].process (wetIn, rUp, shiftL, glide);
            const float sR = shift[1].process (wetIn, rDown, shiftR, glide);

            const float dblG = a * 0.45f * wDb;
            const float msG = a * 0.55f * wMs;
            const float addL = dblG * vA + msG * sL;
            const float addR = dblG * vB + msG * sR;
            const float sideLift = a * (0.8f * wDb + 0.3f * wMs);
            const float wideLift = a * 1.3f * wWd;

            if (numCh > 1)
            {
                const float l = ch[0][i] + addL, r = ch[1][i] + addR;
                const float m = 0.5f * (l + r);
                float s = 0.5f * (l - r);
                s = s * (1.0f + sideLift) + wideLift * sideHp.process (s, 0);
                ch[0][i] = m + s;
                ch[1][i] = m - s;
            }
            else
            {
                ch[0][i] += 0.5f * (addL + addR);
            }
        }
    }

    // Extra latency introduced on the main path (none - see class comment).
    int getLatencySamples() const noexcept { return 0; }

private:
    float sr = 44100.0f, phA = 0.0f, phB = 1.3f, glide = 0.999f;
    std::array<DelayLine, 2> voice;
    std::array<MicroShiftVoice, 2> shift;
    Biquad hp, wetHp, wetLp, sideHp;
    juce::SmoothedValue<float> amountSm;
    std::array<juce::SmoothedValue<float>, 3> modeSm;
    BlockSmoother centsSm;
};
} // namespace cb::dsp
