#pragma once

#include "DspUtil.h"
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

namespace cb::dsp
{
// FINAL: bus-safe true-peak limiter (our own design).
//  * True peak: 4x polyphase windowed-sinc interpolation estimates the
//    inter-sample peaks (what a DAC / codec will see), plus the sample itself.
//  * TRACK mode keeps the latency budget: no lookahead, instant attack on the
//    sample peak plus the true peak of the samples just before it (overs of a
//    fraction of a dB are possible there; the safety ceiling still holds).
//  * Lookahead L (1.5 ms, MIX): the required gain is min-held
//    over L+1 samples and box-averaged over L, so gain reaches its target
//    before the peak arrives - no overs, no clicks. Release ~80 ms.
//  * Stereo-linked. Constant latency L + 4 even when off.
//  * A second, gain-free delay line carries the bypass/dry signal so the
//    host-visible bypass crossfade stays aligned.
class TruePeakLimiter
{
public:
    static constexpr int kPhases = 4, kTaps = 8;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        Lfull = std::max (8, (int) std::lround (0.0015 * sr));
        Llow = 0;
        maxL = Lfull;
        // phases 1..3 of a 4x interpolator (phase 0 is the sample itself)
        for (int ph = 0; ph < kPhases; ++ph)
        {
            double sum = 0.0;
            for (int k = 0; k < kTaps; ++k)
            {
                const double t = (double) (k - kTaps / 2 + 1) - (double) ph / kPhases; // offset from the interpolation point
                const double x = kPi * t;
                const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (x) / x;
                const double w = 0.42 + 0.5 * std::cos (kPi * t / (kTaps / 2.0)) + 0.08 * std::cos (2.0 * kPi * t / (kTaps / 2.0)); // Blackman
                coef[(size_t) ph][(size_t) k] = (float) (sinc * std::max (0.0, w));
                sum += coef[(size_t) ph][(size_t) k];
            }
            for (auto& c : coef[(size_t) ph]) c = (float) (c / sum);
        }
        const int size = nextPow2 (maxL + kTaps + 8);
        for (auto& b : wetBuf) b.assign ((size_t) size, 0.0f);
        for (auto& b : dryBuf) b.assign ((size_t) size, 0.0f);
        reqBuf.assign ((size_t) size, 1.0f);
        envBuf.assign ((size_t) size, 1.0f);
        mask = size - 1;
        kRel = onePoleCoeff (0.08f, (float) sr);
        setLowLatency (low);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : wetBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : dryBuf) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (reqBuf.begin(), reqBuf.end(), 1.0f);
        std::fill (envBuf.begin(), envBuf.end(), 1.0f);
        wp = 0; env = 1.0f; boxSum = (double) L; maxGr = 0.0f;
    }

    void setLowLatency (bool isLow) noexcept
    {
        low = isLow;
        L = low ? 1 : Lfull;
        std::fill (envBuf.begin(), envBuf.end(), 1.0f);
        boxSum = (double) L;
    }
    int getLatencySamples (bool isLow) const noexcept { return isLow ? 0 : Lfull + kTaps / 2; }

    // wet: in/out (limited, delayed). dry: in/out (delayed only).
    inline void processSample (float* wet, float* dry, int nc, bool on, float ceilingGain) noexcept
    {
        float peak = 0.0f;
        for (int c = 0; c < nc; ++c)
        {
            auto& b = wetBuf[(size_t) c];
            b[(size_t) wp] = wet[c];
            dryBuf[(size_t) c][(size_t) wp] = dry[c];
            // true peak around the sample kTaps/2 old
            for (int ph = 0; ph < kPhases; ++ph)
            {
                float s = 0.0f;
                for (int k = 0; k < kTaps; ++k) s += coef[(size_t) ph][(size_t) k] * b[(size_t) ((wp - (kTaps - 1) + k) & mask)];
                peak = std::max (peak, std::abs (s));
            }
        }
        if (low)
            for (int c = 0; c < nc; ++c) peak = std::max (peak, std::abs (wet[c]));
        const float req = (on && peak > ceilingGain) ? ceilingGain / peak : 1.0f;
        if (low)
        {
            // TRACK: zero latency - instant attack, same release
            env = req < env ? req : req + kRel * (env - req);
            for (int c = 0; c < nc; ++c) wet[c] *= env;
            maxGr = std::max (maxGr, -20.0f * std::log10 (std::max (1.0e-6f, env)));
            wp = (wp + 1) & mask;
            return;
        }
        reqBuf[(size_t) wp] = req;
        // min-hold over the last L+1 requirements
        float hold = 1.0f;
        for (int k = 0; k <= L; ++k) hold = std::min (hold, reqBuf[(size_t) ((wp - k) & mask)]);
        env = hold < env ? hold : hold + kRel * (env - hold);
        // box average over L
        boxSum += (double) env - (double) envBuf[(size_t) ((wp - L) & mask)];
        envBuf[(size_t) wp] = env;
        const float g = std::min (1.0f, (float) (boxSum / (double) L));
        const int d = L + kTaps / 2;
        for (int c = 0; c < nc; ++c)
        {
            wet[c] = wetBuf[(size_t) c][(size_t) ((wp - d) & mask)] * g;
            dry[c] = dryBuf[(size_t) c][(size_t) ((wp - d) & mask)];
        }
        maxGr = std::max (maxGr, -20.0f * std::log10 (std::max (1.0e-6f, g)));
        wp = (wp + 1) & mask;
    }

    float takeMaxGrDb() noexcept { const float r = maxGr; maxGr = 0.0f; return r; }

    // offline true-peak meter (4x, same interpolator) for tests
    float truePeak (const float* x, int n) const noexcept
    {
        float pk = 0.0f;
        for (int i = kTaps; i < n; ++i)
            for (int ph = 0; ph < kPhases; ++ph)
            {
                float s = 0.0f;
                for (int k = 0; k < kTaps; ++k) s += coef[(size_t) ph][(size_t) k] * x[i - (kTaps - 1) + k];
                pk = std::max (pk, std::abs (s));
            }
        return pk;
    }

private:
    static int nextPow2 (int v) { int s = 1; while (s < v) s <<= 1; return s; }
    static constexpr double kPi = 3.14159265358979323846;
    double sr = 48000.0, boxSum = 1.0;
    int Lfull = 72, Llow = 24, maxL = 72, L = 72, mask = 0, wp = 0;
    bool low = false;
    float env = 1.0f, kRel = 0.999f, maxGr = 0.0f;
    std::array<std::array<float, kTaps>, kPhases> coef {};
    std::array<std::vector<float>, 2> wetBuf, dryBuf;
    std::vector<float> reqBuf, envBuf;
};
} // namespace cb::dsp
