#pragma once

#include "DspUtil.h"
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

namespace cb::dsp
{
// HARMONY: up to two backing voices (+3rd / +5th in the key, octave up/down).
// Formant-safe TD-PSOLA (our own): two-period Hann grains are cut from the
// input at analysis marks one period apart (the period comes from TUNE's
// detector) and laid down at synthesis marks P/ratio apart, so the voice's
// spectral envelope (formants) stays put while the pitch moves - no chipmunk.
//
// Timing: grains are laid down just ahead of the output point and cut from
// input at least one half-grain old, so total delay = TUNE's MIX latency and
// the voices line up with the tuned lead. Pitches below
// fs / Pmax (~125 Hz) and TRACK mode are left without harmony.
class Harmony
{
public:
    static constexpr int kVoices = 2;

    void prepare (double sampleRate, int totalDelay)
    {
        sr = (float) sampleRate;
        total = std::max (32, totalDelay);
        pMax = total / 2;
        int sz = 1; while (sz < total * 4 + 64) sz <<= 1;
        inBuf.assign ((size_t) sz, 0.0f);
        for (auto& b : acc) b.assign ((size_t) sz, 0.0f);
        mask = sz - 1;
        kGain = onePoleCoeff (0.02f, sr);
        reset();
    }

    void reset() noexcept
    {
        std::fill (inBuf.begin(), inBuf.end(), 0.0f);
        for (auto& b : acc) std::fill (b.begin(), b.end(), 0.0f);
        tIn = 0; aMark = -1.0; for (auto& s : sMark) s = -1.0;
        gain = 0.0f;
    }

    int getMinPeriodHz() const noexcept { return (int) std::ceil (sr / (float) pMax); }

    // in: mono pre-TUNE vocal. outL/outR: harmony added (aligned with TUNE's output).
    // ratio[v] = frequency ratio for voice v (0 = voice off), pan[v] -1..1.
    void process (const float* in, float* outL, float* outR, int n, float periodSamples, bool voiced,
                  const std::array<float, kVoices>& ratio, const std::array<float, kVoices>& pan, float level) noexcept
    {
        const float P = periodSamples;
        const bool usable = voiced && P > 8.0f && P < (float) pMax - 2.0f && level > 0.0005f;
        const int hCap = pMax - 1;
        for (int i = 0; i < n; ++i)
        {
            inBuf[(size_t) (tIn & mask)] = in[i];
            const long long R = tIn - total;                 // output time
            const double aRef = (double) (tIn - 1 - hCap);   // newest analysis centre with a full grain
            if (usable)
            {
                if (aMark < 0.0 || aRef - aMark > 4.0 * P) aMark = aRef;
                while (aMark + P <= aRef) aMark += P;
                for (int v = 0; v < kVoices; ++v)
                {
                    if (ratio[(size_t) v] <= 0.0f) { sMark[(size_t) v] = -1.0; continue; }
                    const float step = P / ratio[(size_t) v];
                    const int h = std::min ((int) P, hCap); // classic two-period grains
                    if (sMark[(size_t) v] < 0.0 || (double) R - sMark[(size_t) v] > 4.0 * P) sMark[(size_t) v] = (double) (R + h + 1);
                    while (sMark[(size_t) v] <= (double) (R + h + 1))
                    {
                        // analysis mark nearest the synthesis mark (marks are P apart)
                        double c = aMark;
                        while (c - sMark[(size_t) v] > 0.5 * P) c -= P;
                        addGrain (v, c, sMark[(size_t) v], P, h, ratio[(size_t) v]);
                        sMark[(size_t) v] += step;
                    }
                }
            }
            else { aMark = -1.0; for (auto& sm : sMark) sm = -1.0; }

            const float gt = usable ? level : 0.0f;
            gain = gt + kGain * (gain - gt);
            // output: centre timeline minus pMax (all grains touching it are in)
            const size_t o = (size_t) ((tIn - total) & mask);
            float l = 0.0f, r = 0.0f;
            for (int v = 0; v < kVoices; ++v)
            {
                const float y = acc[(size_t) v][o];
                acc[(size_t) v][o] = 0.0f;
                const float pv = pan[(size_t) v];
                l += y * std::sqrt (0.5f * (1.0f - pv)); r += y * std::sqrt (0.5f * (1.0f + pv));
            }
            outL[i] += l * gain;
            if (outR != nullptr) outR[i] += r * gain;
            ++tIn;
        }
    }

private:
    void addGrain (int v, double centreIn, double centreOut, float P, int h, float ratio) noexcept
    {
        const int ci = (int) std::lround (centreIn), co = (int) std::lround (centreOut);
        // normalise the overlap-add: Hann grains of length 2h spaced P/ratio sum to ~h*ratio/P
        const float norm = std::min (2.0f, P / ((float) h * std::max (ratio, 1.0e-3f)));
        auto& a = acc[(size_t) v];
        for (int k = -h; k <= h; ++k)
        {
            const float w = 0.5f + 0.5f * std::cos (3.14159265f * (float) k / (float) (h + 1));
            a[(size_t) ((co + k) & mask)] += w * norm * inBuf[(size_t) ((ci + k) & mask)];
        }
    }

    float sr = 48000.0f, gain = 0.0f, kGain = 0.999f;
    int total = 768, pMax = 384, mask = 0;
    long long tIn = 0;
    double aMark = -1.0;
    std::array<double, kVoices> sMark { -1.0, -1.0 };
    std::vector<float> inBuf;
    std::array<std::vector<float>, kVoices> acc;
};
} // namespace cb::dsp
