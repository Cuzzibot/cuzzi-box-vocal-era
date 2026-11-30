#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// Tone: low cut + Warmth (low shelf), Presence (bell), Air (high shelf)
// followed by the Advanced 4-band EQ. Coefficients update every 32 samples
// from smoothed parameters, so sweeping knobs never zippers.
struct ToneParams
{
    float hpfHz = 80.0f;
    float warmth = 0.0f, presence = 0.0f, air = 0.0f;   // -1..1 macros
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
           kE3Hz, kE3Db, kE3Q, kE4Hz, kE4Db, kNum };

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
    }

    double sr = 44100.0;
    std::array<BlockSmoother, kNum> sm;
    std::array<Biquad, 9> f_;
};
} // namespace cb::dsp
