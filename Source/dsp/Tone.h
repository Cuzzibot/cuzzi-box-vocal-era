#pragma once

#include "DspUtil.h"
#include <complex>

namespace cb::dsp
{
// Tone: low cut + Warmth (low shelf), Presence (bell), Air (high shelf)
// followed by the Advanced 4-band EQ. Coefficients update every 32 samples
// from smoothed parameters, so sweeping knobs never zippers.
struct ToneParams
{
    float hpfHz = 80.0f;
    float warmth = 0.0f, presence = 0.0f, air = 0.0f;   // -1..1 macros
    float tilt = 0.0f;                                  // TONE knob, -1 dark .. +1 bright
    float warmHz = 180.0f, presHz = 4000.0f, airHz = 12000.0f;
    float eq1Hz = 120.0f, eq1Db = 0.0f;
    float eq2Hz = 500.0f, eq2Db = 0.0f, eq2Q = 1.0f;
    float eq3Hz = 2500.0f, eq3Db = 0.0f, eq3Q = 1.0f;
    float eq4Hz = 10000.0f, eq4Db = 0.0f;
};

class Tone
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& s : sm) s.prepare ((float) sampleRate, 0.03f, 0.0f);
        setTargets (ToneParams {});
        for (auto& s : sm) s.snap();
        update();
        reset();
    }

    void reset() noexcept { for (auto& f : f_) f.reset(); }

    void process (float* const* ch, int numCh, int n, const ToneParams& p) noexcept
    {
        setTargets (p);
        for (int start = 0; start < n; start += 32)
        {
            const int len = std::min (32, n - start);
            bool changed = false;
            for (auto& s : sm) { const float b = s.current; changed |= differs (s.next (len), b); }
            if (changed) update();
            for (int c = 0; c < numCh; ++c)
            {
                float* d = ch[c] + start;
                for (int i = 0; i < len; ++i)
                {
                    float x = d[i];
                    for (auto& f : f_) x = f.process (x, c);
                    d[i] = x;
                }
            }
        }
    }

private:
    enum { kHpf, kWarm, kPres, kAir, kWarmHz, kPresHz, kAirHz, kE1Hz, kE1Db, kE2Hz, kE2Db, kE2Q,
           kE3Hz, kE3Db, kE3Q, kE4Hz, kE4Db, kTilt, kNum };

    void setTargets (const ToneParams& p) noexcept
    {
        sm[kHpf].target = std::log (p.hpfHz);
        // Warmth: low shelf up to +/-6 dB. Presence: bell +/-7 dB. Air: shelf +/-9 dB.
        sm[kWarm].target = p.warmth * 6.0f;
        sm[kPres].target = p.presence * 7.0f;
        sm[kAir].target = p.air * 9.0f;
        sm[kWarmHz].target = std::log (p.warmHz); sm[kPresHz].target = std::log (p.presHz); sm[kAirHz].target = std::log (p.airHz);
        sm[kE1Hz].target = std::log (p.eq1Hz); sm[kE1Db].target = p.eq1Db;
        sm[kE2Hz].target = std::log (p.eq2Hz); sm[kE2Db].target = p.eq2Db; sm[kE2Q].target = p.eq2Q;
        sm[kE3Hz].target = std::log (p.eq3Hz); sm[kE3Db].target = p.eq3Db; sm[kE3Q].target = p.eq3Q;
        sm[kE4Hz].target = std::log (p.eq4Hz); sm[kE4Db].target = p.eq4Db;
        sm[kTilt].target = p.tilt;
    }

    void update() noexcept
    {
        auto hz = [this] (int i) { return (double) std::exp (sm[(size_t) i].current); };
        auto v = [this] (int i) { return (double) sm[(size_t) i].current; };
        f_[0].set (FType::HighPass, sr, hz (kHpf), 0.707);
        f_[1].set (FType::LowShelf, sr, hz (kWarmHz), 0.6, v (kWarm));
        // presence also lifts gently and adds a slight low-mid clean-up when pushed
        f_[2].set (FType::Peak, sr, hz (kPresHz), 0.9, v (kPres));
        f_[3].set (FType::HighShelf, sr, hz (kAirHz), 0.6, v (kAir));
        f_[4].set (FType::LowShelf, sr, hz (kE1Hz), 0.7, v (kE1Db));
        f_[5].set (FType::Peak, sr, hz (kE2Hz), v (kE2Q), v (kE2Db));
        f_[6].set (FType::Peak, sr, hz (kE3Hz), v (kE3Q), v (kE3Db));
        f_[7].set (FType::HighShelf, sr, hz (kE4Hz), 0.7, v (kE4Db));
        f_[8].set (FType::Peak, sr, 350.0, 0.8, -std::max (0.0, v (kPres)) * 0.25);
        // TONE tilt around ~1 kHz: dark <-> bright
        f_[9].set (FType::LowShelf, sr, 300.0, 0.6, -v (kTilt) * 4.0);
        f_[10].set (FType::HighShelf, sr, 3000.0, 0.6, v (kTilt) * 5.0);
    }

    double sr = 44100.0;
    std::array<BlockSmoother, kNum> sm;
    std::array<Biquad, 11> f_;

public:
    // Magnitude response (dB) of the whole tone section at a frequency, from
    // the target parameters - used by the EQ screen to draw the curve.
    static float responseDb (const ToneParams& p, double sampleRate, double freq) noexcept
    {
        auto mag = [&] (const BiquadCoeffs& c)
        {
            const double w = 2.0 * 3.141592653589793 * freq / sampleRate;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
            const auto num = (double) c.b0 + (double) c.b1 * z1 + (double) c.b2 * z2;
            const auto den = 1.0 + (double) c.a1 * z1 + (double) c.a2 * z2;
            return std::abs (num / den);
        };
        double m = 1.0;
        m *= mag (makeBiquad (FType::HighPass, sampleRate, p.hpfHz, 0.707));
        m *= mag (makeBiquad (FType::LowShelf, sampleRate, p.warmHz, 0.6, p.warmth * 6.0f));
        m *= mag (makeBiquad (FType::Peak, sampleRate, p.presHz, 0.9, p.presence * 7.0f));
        m *= mag (makeBiquad (FType::HighShelf, sampleRate, p.airHz, 0.6, p.air * 9.0f));
        m *= mag (makeBiquad (FType::LowShelf, sampleRate, p.eq1Hz, 0.7, p.eq1Db));
        m *= mag (makeBiquad (FType::Peak, sampleRate, p.eq2Hz, p.eq2Q, p.eq2Db));
        m *= mag (makeBiquad (FType::Peak, sampleRate, p.eq3Hz, p.eq3Q, p.eq3Db));
        m *= mag (makeBiquad (FType::HighShelf, sampleRate, p.eq4Hz, 0.7, p.eq4Db));
        m *= mag (makeBiquad (FType::Peak, sampleRate, 350.0, 0.8, -std::max (0.0f, p.presence * 7.0f) * 0.25));
        m *= mag (makeBiquad (FType::LowShelf, sampleRate, 300.0, 0.6, -p.tilt * 4.0f));
        m *= mag (makeBiquad (FType::HighShelf, sampleRate, 3000.0, 0.6, p.tilt * 5.0f));
        return 20.0f * (float) std::log10 (std::max (m, 1.0e-6));
    }
};
} // namespace cb::dsp
