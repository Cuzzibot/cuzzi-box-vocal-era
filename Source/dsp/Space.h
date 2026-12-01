#pragma once

#include "DspUtil.h"
#include "Ducker.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace cb::dsp
{
// SPACE: our own reverbs.
//  Plate  - input diffusion (4 allpasses) into an 8-line feedback delay
//           network with a Hadamard mixing matrix and per-line damping.
//           Dense, bright, smooth - the classic vocal plate idea.
//  Spring - a dispersive loop: a chain of stretched allpasses inside a
//           feedback delay, band-limited, which gives the "boing"/drip of a
//           spring tank - the dub/roots sound.
// Both are fed from the vocal (+ some echo) and auto-ducked from the dry vocal.
class Space
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const float scale = sr / 1000.0f;
        preDelay[0].resize ((int) (0.21f * sr) + 8);
        preDelay[1].resize ((int) (0.21f * sr) + 8);

        static constexpr float diffMs[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
        for (int i = 0; i < 4; ++i)
        {
            diffLen[(size_t) i] = std::max (2, (int) (diffMs[i] * scale));
            diff[(size_t) i].resize (diffLen[(size_t) i] + 2);
        }

        static constexpr float fdnMs[8] = { 31.7f, 37.3f, 41.9f, 45.1f, 53.9f, 59.3f, 67.7f, 73.1f };
        for (int i = 0; i < 8; ++i)
        {
            fdnLen[(size_t) i] = std::max (8, (int) (fdnMs[i] * scale));
            fdn[(size_t) i].resize (fdnLen[(size_t) i] + 64);
        }

        static constexpr float springMs[2] = { 37.0f, 43.0f };
        for (int c = 0; c < 2; ++c)
        {
            springLen[(size_t) c] = std::max (8, (int) (springMs[c] * scale));
            springLoop[(size_t) c].resize (springLen[(size_t) c] + 8);
            for (int k = 0; k < kSpringAp; ++k)
                springAp[(size_t) c][(size_t) k].resize (kSpringStretch + 2);
        }

        duck.prepare (sampleRate);
        levelSm.reset (sampleRate, 0.05);
        inBand[0].set (FType::HighPass, sr, 120.0, 0.7);
        lowCutHz = 120.0f;
        inBand[1].set (FType::LowPass, sr, 9000.0, 0.7);
        springBand[0].set (FType::HighPass, sr, 180.0, 0.7);
        springBand[1].set (FType::LowPass, sr, 4200.0, 0.7);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : preDelay) d.reset();
        for (auto& d : diff) d.reset();
        for (auto& d : fdn) d.reset();
        for (auto& d : springLoop) d.reset();
        for (auto& row : springAp) for (auto& d : row) d.reset();
        for (auto& f : inBand) f.reset();
        for (auto& f : springBand) f.reset();
        damp.fill (0.0f);
        springDamp.fill (0.0f);
        duck.reset();
        lfo = 0.0f;
    }

    void process (const float* const* in, int numCh, int n, const float* key, float* const* out,
                  float amount01, int type, float decaySec, float preDelayMs, float damp01, float duck01,
                  float lowCut = 120.0f, float duckReleaseMs = 250.0f) noexcept
    {
        duck.setRelease (duckReleaseMs);
        // return low-cut (the reverb is linear, so cutting its input = cutting its return)
        lowCut = std::clamp (lowCut, 20.0f, 500.0f);
        if (std::abs (lowCut - lowCutHz) > 0.25f)
        {
            // glide (per block) so sweeping the control never zippers
            lowCutHz += std::clamp (lowCut - lowCutHz, -0.35f * lowCutHz, 0.35f * lowCutHz);
            inBand[0].set (FType::HighPass, sr, lowCutHz, 0.7);
        }
        levelSm.setTargetValue (std::pow (amount01, 1.2f) * 0.8f);
        const float rt = std::max (0.1f, decaySec * (0.6f + 0.4f * amount01));
        const float pd = std::clamp (preDelayMs * 0.001f * sr, 2.0f, (float) preDelay[0].capacity());
        const float dampK = lerp (0.05f, 0.75f, damp01);

        std::array<float, 8> fdnGain {};
        for (int i = 0; i < 8; ++i)
            fdnGain[(size_t) i] = std::pow (10.0f, -3.0f * (float) fdnLen[(size_t) i] / (rt * sr));
        std::array<float, 2> springGain {};
        for (int c = 0; c < 2; ++c)
            springGain[(size_t) c] = std::pow (10.0f, -3.0f * (float) (springLen[(size_t) c] + kSpringAp * kSpringStretch) / (rt * sr));

        const float lfoInc = 2.0f * kPi * 0.3f / sr;

        for (int i = 0; i < n; ++i)
        {
            const float level = levelSm.getNextValue();
            const float g = duck.next (key[i], duck01) * level;
            const float inL = in[0][i];
            const float inR = numCh > 1 ? in[1][i] : inL;
            float mono = 0.5f * (inL + inR);
            mono = inBand[1].process (inBand[0].process (mono, 0), 0);

            preDelay[0].push (mono);
            const float x = preDelay[0].read (pd);

            float wetL = 0.0f, wetR = 0.0f;
            if (type == 0) plate (x, fdnGain, dampK, wetL, wetR);
            else           spring (x, springGain, dampK, wetL, wetR);

            lfo += lfoInc; if (lfo > 2.0f * kPi) lfo -= 2.0f * kPi;

            if (numCh > 1) { out[0][i] += wetL * g; out[1][i] += wetR * g; }
            else           out[0][i] += 0.5f * (wetL + wetR) * g;
        }
    }

private:
    static constexpr int kSpringAp = 10;
    static constexpr int kSpringStretch = 3;

    inline float allpass (DelayLine& d, int len, float x, float gain) noexcept
    {
        const float delayed = d.readInt (len);
        const float v = x + gain * delayed;
        d.push (v);
        return delayed - gain * v;
    }

    void plate (float x, const std::array<float, 8>& gains, float dampK, float& outL, float& outR) noexcept
    {
        // input diffusion
        x = allpass (diff[0], diffLen[0], x, 0.72f);
        x = allpass (diff[1], diffLen[1], x, 0.72f);
        x = allpass (diff[2], diffLen[2], x, 0.62f);
        x = allpass (diff[3], diffLen[3], x, 0.62f);

        std::array<float, 8> s {};
        const float modA = 8.0f + std::sin (lfo) * 6.0f, modB = 8.0f + std::cos (lfo) * 6.0f;
        for (int k = 0; k < 8; ++k)
        {
            const float v = k == 1 ? fdn[1].read ((float) fdnLen[1] + modA)
                          : k == 5 ? fdn[5].read ((float) fdnLen[5] + modB)
                                   : fdn[(size_t) k].readInt (fdnLen[(size_t) k]);
            damp[(size_t) k] = v + dampK * (damp[(size_t) k] - v); // one-pole low-pass in the loop
            s[(size_t) k] = damp[(size_t) k] * gains[(size_t) k];
        }

        outL = 0.6f * (s[0] - s[2] + s[4] - s[6] + 0.5f * (s[1] + s[5]));
        outR = 0.6f * (s[1] - s[3] + s[5] - s[7] + 0.5f * (s[2] + s[6]));

        // 8x8 fast Walsh-Hadamard transform (normalised)
        for (int len = 1; len < 8; len <<= 1)
            for (int i0 = 0; i0 < 8; i0 += len << 1)
                for (int j = i0; j < i0 + len; ++j)
                {
                    const float a = s[(size_t) j], b = s[(size_t) (j + len)];
                    s[(size_t) j] = a + b; s[(size_t) (j + len)] = a - b;
                }
        const float norm = 0.35355339f;
        for (int k = 0; k < 8; ++k)
            fdn[(size_t) k].push (s[(size_t) k] * norm + (k & 1 ? -x : x) * 0.5f);
    }

    void spring (float x, const std::array<float, 2>& gains, float dampK, float& outL, float& outR) noexcept
    {
        float o[2];
        for (int c = 0; c < 2; ++c)
        {
            auto& loop = springLoop[(size_t) c];
            float v = loop.readInt (springLen[(size_t) c]);
            // dispersion: stretched allpass chain -> chirpy, drippy spring character
            for (int k = 0; k < kSpringAp; ++k)
                v = allpass (springAp[(size_t) c][(size_t) k], kSpringStretch, v, c == 0 ? 0.62f : 0.58f);
            v = springBand[(size_t) c].process (v, c);
            springDamp[(size_t) c] = v + dampK * 0.6f * (springDamp[(size_t) c] - v);
            v = springDamp[(size_t) c];
            o[c] = v;
            loop.push (fastTanh (x * 0.7f + v * gains[(size_t) c]));
        }
        outL = o[0] * 1.4f;
        outR = o[1] * 1.4f;
    }

    float sr = 44100.0f, lfo = 0.0f;
    std::array<DelayLine, 2> preDelay;
    std::array<DelayLine, 4> diff;
    std::array<int, 4> diffLen {};
    std::array<DelayLine, 8> fdn;
    std::array<int, 8> fdnLen {};
    std::array<float, 8> damp {};
    std::array<DelayLine, 2> springLoop;
    std::array<int, 2> springLen {};
    std::array<std::array<DelayLine, kSpringAp>, 2> springAp;
    std::array<float, 2> springDamp {};
    std::array<Biquad, 2> inBand, springBand;
    DuckGain duck;
public:
    float takeDuckDb() noexcept { return duck.takeMinDb(); }
private:
    float lowCutHz = 120.0f;
    juce::SmoothedValue<float> levelSm;
};
} // namespace cb::dsp
