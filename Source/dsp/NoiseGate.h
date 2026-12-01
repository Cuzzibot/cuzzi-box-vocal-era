#pragma once
#include "DspUtil.h"

namespace cb::dsp
{
// One-knob downward expander after the input trim, before TUNE / compression.
// amount 0 = off. Turning the knob up raises the threshold. Fast attack, a
// short hold and a smooth release so breaths and phrase tails are not chopped.
// Linked stereo, no lookahead (zero added latency), no allocations in process.
class NoiseSuppressor
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        atk = onePoleCoeff (0.0010f, sr); // 1 ms
        rel = onePoleCoeff (0.160f, sr);  // 160 ms
        gSm = onePoleCoeff (0.0020f, sr); // 2 ms gain smoother only
        holdSamps = std::max (1, (int) std::lround (0.045 * sampleRate)); // 45 ms
        reset();
    }

    void reset() noexcept { env = 0.0f; gain = 1.0f; hold = 0; }

    void process (float* const* ch, int nCh, int n, float amount01) noexcept
    {
        amount01 = std::clamp (amount01, 0.0f, 1.0f);
        if (amount01 <= 0.0005f)
        {
            for (int i = 0; i < n; ++i)
            {
                float x = 0.0f;
                for (int c = 0; c < nCh; ++c) x = std::max (x, std::abs (ch[c][i]));
                updateEnv (x);
            }
            gain = 1.0f;
            return;
        }

        // 0 -> -68 dBFS, 1 -> -28 dBFS. A light default (~0.18) sits around -61 dB.
        const float thresh = std::pow (10.0f, (-68.0f + 40.0f * amount01) / 20.0f);
        const float expK = 1.5f; // 2.5:1 downward expansion
        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            for (int c = 0; c < nCh; ++c) x = std::max (x, std::abs (ch[c][i]));
            updateEnv (x);
            const float e = std::max (env, 1.0e-8f);
            float gWant = 1.0f;
            const float overDb = 20.0f * std::log10 (e / thresh);
            if (overDb < 0.0f)
            {
                // 6 dB soft knee into the expansion
                const float blend = overDb >= -6.0f ? -overDb / 6.0f : 1.0f;
                const float gDb = std::max (-36.0f, expK * overDb * blend);
                gWant = std::pow (10.0f, gDb / 20.0f);
            }
            if (gWant >= gain) gain = gWant;           // instant attack
            else gain = gWant + gSm * (gain - gWant);  // 2 ms de-zipper on the way down
            for (int c = 0; c < nCh; ++c) ch[c][i] *= gain;
        }
    }

private:
    void updateEnv (float x) noexcept
    {
        if (x >= env) { env = x + atk * (env - x); hold = holdSamps; }
        else if (hold > 0) --hold;
        else env = x + rel * (env - x);
    }

    float sr = 48000.0f, atk = 0.05f, rel = 0.7f, gSm = 0.05f, env = 0.0f, gain = 1.0f;
    int holdSamps = 2000, hold = 0;
};
} // namespace cb::dsp
