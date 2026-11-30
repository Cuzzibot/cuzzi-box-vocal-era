#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// RIDE: vocal rider (our own design). Rides the vocal level toward a target
// before the rest of the chain, like an engineer riding the fader: slow,
// smooth gain moves within +/- range, frozen during silence/breaths so it
// never pumps the room up between phrases. The RIDE macro sets the range and
// how quickly it follows.
class Rider
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        rmsK = onePoleCoeff (0.05f, sr);
        reset();
    }

    void reset() noexcept { rms = 0.0f; gainDb = 0.0f; }

    void process (float* const* ch, int numCh, int n, float amount01, float targetDb, float speed01) noexcept
    {
        const float range = 12.0f * amount01;
        const float tau = lerp (0.9f, 0.12f, speed01) * lerp (1.3f, 0.8f, amount01);
        const float gk = onePoleCoeff (tau, sr);
        const bool active = amount01 > 0.0005f;

        for (int i = 0; i < n; ++i)
        {
            float pk = 0.0f;
            for (int c = 0; c < numCh; ++c) pk = std::max (pk, std::abs (ch[c][i]));
            rms = pk * pk + rmsK * (rms - pk * pk);
            const float levelDb = 10.0f * std::log10 (rms + 1.0e-12f) + 3.0f;

            float want = gainDb;                       // hold during silence
            if (! active) want = 0.0f;
            else if (levelDb > -50.0f) want = std::clamp (targetDb - levelDb, -range, range);
            gainDb = want + gk * (gainDb - want);

            const float g = dbToGain (gainDb);
            for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
        }
        lastGainDb = gainDb;
    }

    float getGainDb() const noexcept { return lastGainDb; }

private:
    float sr = 44100.0f, rmsK = 0.99f, rms = 0.0f, gainDb = 0.0f, lastGainDb = 0.0f;
};
} // namespace cb::dsp
