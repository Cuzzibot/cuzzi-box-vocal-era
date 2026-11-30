#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// Auto-duck key: follows the dry vocal and returns how "busy" it is (0..1).
// Echo and Space each turn this into their own gain with their Duck amount,
// so the throws sit under the words and bloom in the gaps.
class DuckKey
{
public:
    void prepare (double sampleRate) { env.set (0.004f, 0.22f, (float) sampleRate); reset(); }
    void reset() noexcept { env.reset(); }

    // fills keyOut[0..n) with 0..1 activity
    void process (const float* const* ch, int numCh, int n, float* keyOut) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            float p = 0.0f;
            for (int c = 0; c < numCh; ++c) p = std::max (p, std::abs (ch[c][i]));
            const float e = env.process (p);
            keyOut[i] = clamp01 ((gainToDb (e) + 48.0f) / 30.0f); // -48 dBFS..-18 dBFS -> 0..1
        }
    }

private:
    EnvFollower env;
};

struct DuckGain
{
    float g = 1.0f, k = 0.999f;
    void prepare (double sr) noexcept { k = onePoleCoeff (0.02f, (float) sr); g = 1.0f; }
    void reset() noexcept { g = 1.0f; }
    inline float next (float key, float duck01) noexcept
    {
        const float target = dbToGain (-30.0f * duck01 * key);
        g = target + k * (g - target);
        return g;
    }
};
} // namespace cb::dsp
