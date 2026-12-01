#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// Auto-duck key: follows the dry vocal and returns how "busy" it is (0..1).
// Echo and Space each turn this into their own gain with their Duck amount,
// so the throws sit under the words and bloom in the gaps. Keyed from the
// plugin's own dry vocal, no lookahead, so it adds no latency.
class DuckKey
{
public:
    // short key release so gaps are seen quickly; the audible recovery time is
    // DuckGain's release (the RELEASE control)
    void prepare (double sampleRate) { env.set (0.004f, 0.03f, (float) sampleRate); reset(); }
    void reset() noexcept { env.reset(); }

    // fills keyOut[0..n) with 0..1 activity
    void process (const float* const* ch, int numCh, int n, float* keyOut) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            float p = 0.0f;
            for (int c = 0; c < numCh; ++c) p = std::max (p, std::abs (ch[c][i]));
            const float e = env.process (p);
            keyOut[i] = clamp01 ((gainToDb (e) + 44.0f) / 24.0f); // -44 dBFS..-20 dBFS -> 0..1
        }
    }

private:
    EnvFollower env;
};

struct DuckGain
{
    float g = 1.0f, kAtt = 0.999f, kRel = 0.9999f, rate = 48000.0f, relMs = -1.0f, minG = 1.0f;
    void prepare (double sr) noexcept { rate = (float) sr; kAtt = onePoleCoeff (0.015f, rate); setRelease (250.0f); g = 1.0f; }
    void reset() noexcept { g = 1.0f; minG = 1.0f; }
    // recovery time once the vocal stops (per block): ~95% back after `ms`
    void setRelease (float ms) noexcept
    {
        ms = std::clamp (ms, 20.0f, 3000.0f);
        if (std::abs (ms - relMs) > 0.01f) { relMs = ms; kRel = onePoleCoeff (ms * 0.001f / 3.0f, rate); }
    }
    inline float next (float key, float duck01) noexcept
    {
        const float target = dbToGain (-30.0f * duck01 * key);
        const float k = target < g ? kAtt : kRel;
        g = target + k * (g - target);
        minG = std::min (minG, g);
        return g;
    }
    // deepest gain since the last call, in dB (<= 0), for the GR meter
    float takeMinDb() noexcept { const float d = gainToDb (std::max (minG, 1.0e-4f)); minG = g; return d; }
};
} // namespace cb::dsp
