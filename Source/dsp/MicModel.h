#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// Our own mic "character" models. Each model is a voicing: tonal curve,
// proximity (bass build-up) and a little harmonic flavour. Switching models
// glides all of the numbers so changing mics never clicks.
struct MicProfile
{
    float hpfHz, proxHz, proxMaxDb;
    float midHz, midQ, midDb;
    float presHz, presQ, presDb;
    float shelfHz, shelfDb;
    float lpfHz;        // 20000 => effectively open
    float evenH, oddH;  // harmonic flavour amounts
    float bandLimit;    // 1 => extra steep band-limiting (phone)
};

inline const MicProfile& micProfile (int index) noexcept
{
    static const MicProfile profiles[] = {
        // Vintage Tube Condenser: round lows, silky top, warm even harmonics
        { 30.0f, 150.0f, 5.0f,   300.0f, 0.8f, 1.0f,   5000.0f, 1.0f, 2.5f,  11000.0f, 1.5f,  20000.0f, 0.14f, 0.03f, 0.0f },
        // Ribbon: big proximity, soft dark top
        { 25.0f, 120.0f, 7.0f,   500.0f, 0.7f, 1.5f,   3000.0f, 0.8f, -1.5f,  8000.0f, -6.0f, 15000.0f, 0.06f, 0.04f, 0.0f },
        // 70s Dynamic: mid-forward bite, rolled top, a bit gritty
        { 60.0f, 200.0f, 6.0f,   800.0f, 0.9f, -1.0f,  4500.0f, 1.2f, 4.0f,  10000.0f, -5.0f, 14000.0f, 0.04f, 0.09f, 0.0f },
        // Broadcast Dynamic: thick, smooth, close-talk radio voice
        { 45.0f, 180.0f, 8.0f,   350.0f, 0.9f, 1.0f,   2500.0f, 0.8f, 1.0f,   9000.0f, -4.0f, 16000.0f, 0.03f, 0.05f, 0.0f },
        // Modern Bright Condenser: clean, scooped low-mids, airy
        { 30.0f, 120.0f, 3.0f,   250.0f, 1.0f, -1.5f,  6000.0f, 0.9f, 3.0f,  12000.0f, 4.5f,  20000.0f, 0.02f, 0.01f, 0.0f },
        // Phone: band-limited, honky, crunchy
        { 380.0f, 200.0f, 0.0f, 1000.0f, 0.7f, 4.0f,   2500.0f, 1.0f, 3.0f,   3000.0f, -6.0f,  3400.0f, 0.10f, 0.25f, 1.0f },
    };
    return profiles[std::clamp (index, 0, 5)];
}

class MicModel
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float r = (float) sampleRate;
        for (auto& s : sm) s.prepare (r, 0.08f, 0.0f);
        setTargets (micProfile (0), 0.5f, 0.5f);
        for (auto& s : sm) s.snap();
        dc.prepare (sampleRate);
        const double hc = std::min (7000.0, sampleRate / 6.5); // 4th-order Butterworth
        hLp[0].set (FType::LowPass, sampleRate, hc, 0.5412);
        hLp[1].set (FType::LowPass, sampleRate, hc, 1.3066);
        updateFilters();
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : filters) f.reset();
        for (auto& f : hLp) f.reset();
        dc.reset();
    }

    void process (float* const* ch, int numCh, int n, int micIndex, float proximity01, float color01) noexcept
    {
        setTargets (micProfile (micIndex), proximity01, color01);

        for (int start = 0; start < n; start += kChunk)
        {
            const int len = std::min (kChunk, n - start);
            bool changed = false;
            for (auto& s : sm)
            {
                const float before = s.current;
                s.next (len);
                changed |= differs (before, s.current);
            }
            if (changed) updateFilters();

            const float e = sm[kEven].current, o = sm[kOdd].current, bl = sm[kBand].current;
            for (int c = 0; c < numCh; ++c)
            {
                float* d = ch[c] + start;
                for (int i = 0; i < len; ++i)
                {
                    float x = d[i];
                    for (int f = 0; f < kBandOnly; ++f)
                        x = filters[(size_t) f].process (x, c);
                    // extra band-limiting (phone) is always running and crossfaded in
                    const float xb = filters[7].process (filters[6].process (x, c), c);
                    x += bl * (xb - x);
                    // light harmonic flavour (even via x^2, odd via x^3). The shaper
                    // only hears a copy band-limited below fs/6, so the 2nd and 3rd
                    // harmonics it adds always land below Nyquist (no aliasing, no
                    // oversampling latency); the dry signal itself stays full-band.
                    const float t = std::clamp (hLp[1].process (hLp[0].process (x, c), c), -1.5f, 1.5f);
                    x = x + e * t * t - o * t * t * t * 0.33f;
                    d[i] = dc.process (x, c);
                }
            }
        }
    }

private:
    static constexpr int kChunk = 32;
    enum { kHpf, kProxHz, kProxDb, kMidHz, kMidQ, kMidDb, kPresHz, kPresQ, kPresDb,
           kShelfHz, kShelfDb, kLpfHz, kEven, kOdd, kBand, kNumSm };
    // filters: 0 hpf, 1 prox shelf, 2 mid, 3 pres, 4 shelf, 5 lpf, 6 extra hpf, 7 extra lpf
    static constexpr int kBandOnly = 6;
    static constexpr int kNumFilters = 8;

    void setTargets (const MicProfile& p, float prox, float color) noexcept
    {
        // frequencies are smoothed in the log domain
        sm[kHpf].target = std::log (p.hpfHz);
        sm[kProxHz].target = std::log (p.proxHz);
        sm[kProxDb].target = p.proxMaxDb * (1.5f * prox - 0.25f); // far = thin, close = bass build-up
        sm[kMidHz].target = std::log (p.midHz);   sm[kMidQ].target = p.midQ;   sm[kMidDb].target = p.midDb;
        sm[kPresHz].target = std::log (p.presHz); sm[kPresQ].target = p.presQ; sm[kPresDb].target = p.presDb;
        sm[kShelfHz].target = std::log (p.shelfHz); sm[kShelfDb].target = p.shelfDb;
        sm[kLpfHz].target = std::log (p.lpfHz);
        sm[kEven].target = p.evenH * 2.0f * color;
        sm[kOdd].target = p.oddH * 2.0f * color;
        sm[kBand].target = p.bandLimit;
    }

    void updateFilters() noexcept
    {
        auto f = [this] (int i) { return (double) std::exp (sm[(size_t) i].current); };
        const double nyq = sr * 0.45;
        filters[0].set (FType::HighPass, sr, f (kHpf), 0.707);
        filters[1].set (FType::LowShelf, sr, f (kProxHz), 0.7, sm[kProxDb].current);
        filters[2].set (FType::Peak, sr, f (kMidHz), sm[kMidQ].current, sm[kMidDb].current);
        filters[3].set (FType::Peak, sr, f (kPresHz), sm[kPresQ].current, sm[kPresDb].current);
        filters[4].set (FType::HighShelf, sr, f (kShelfHz), 0.7, sm[kShelfDb].current);
        filters[5].set (FType::LowPass, sr, std::min (f (kLpfHz), nyq), 0.707);
        filters[6].set (FType::HighPass, sr, f (kHpf), 0.9);
        filters[7].set (FType::LowPass, sr, std::min (f (kLpfHz), nyq), 0.9);
    }

    double sr = 44100.0;
    std::array<BlockSmoother, kNumSm> sm;
    std::array<Biquad, kNumFilters> filters;
    std::array<Biquad, 2> hLp; // band-limits what the harmonic shaper hears
    DcBlocker dc;
};
} // namespace cb::dsp
