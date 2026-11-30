#pragma once

#include "DspUtil.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace cb::dsp
{
// WIDTH: doubler + stereo widener.
// Two short, slowly detuned delay "takes" of the vocal are panned left and
// right (an ADT-style double), then the side signal is lifted. The Width macro
// raises both together. In mono the doubler just thickens the centre.
class Width
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& d : voice) d.resize ((int) (0.08f * sr));
        amountSm.reset (sampleRate, 0.05);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : voice) d.reset();
        phA = 0.0f; phB = 1.3f;
        hp.reset();
    }

    void process (float* const* ch, int numCh, int n, float amount01, float delayMs, float detuneCents) noexcept
    {
        amountSm.setTargetValue (amount01);
        const float fA = 0.31f, fB = 0.43f;
        // delay modulation depth for a given detune: ratio-1 = 2*pi*f*depth
        const float ratio = std::pow (2.0f, detuneCents / 1200.0f) - 1.0f;
        const float depthA = ratio / (2.0f * kPi * fA) * sr;
        const float depthB = ratio / (2.0f * kPi * fB) * sr;
        const float baseA = delayMs * 0.001f * sr;
        const float baseB = delayMs * 1.37f * 0.001f * sr;
        hp.set (FType::HighPass, sr, 180.0, 0.7); // keep the doubles out of the low end

        const float incA = 2.0f * kPi * fA / sr, incB = 2.0f * kPi * fB / sr;
        for (int i = 0; i < n; ++i)
        {
            const float a = amountSm.getNextValue();
            phA += incA; if (phA > 2.0f * kPi) phA -= 2.0f * kPi;
            phB += incB; if (phB > 2.0f * kPi) phB -= 2.0f * kPi;

            const float mono = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            const float src = hp.process (mono, 0);
            voice[0].push (src);
            voice[1].push (src);
            const float vA = voice[0].read (baseA + depthA * (1.0f + std::sin (phA)) + 2.0f);
            const float vB = voice[1].read (baseB + depthB * (1.0f + std::sin (phB)) + 2.0f);
            const float dbl = a * 0.45f;

            if (numCh > 1)
            {
                float l = ch[0][i] + dbl * vA;
                float r = ch[1][i] + dbl * vB;
                // M/S widen
                const float m = 0.5f * (l + r), s = 0.5f * (l - r) * (1.0f + 0.8f * a);
                ch[0][i] = m + s;
                ch[1][i] = m - s;
            }
            else
            {
                ch[0][i] += dbl * 0.5f * (vA + vB);
            }
        }
    }

private:
    float sr = 44100.0f, phA = 0.0f, phB = 1.3f;
    std::array<DelayLine, 2> voice;
    Biquad hp;
    juce::SmoothedValue<float> amountSm;
};
} // namespace cb::dsp
