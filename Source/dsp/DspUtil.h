#pragma once

#include <cmath>
#include <array>
#include <algorithm>
#include <vector>

// Small, allocation-free DSP building blocks used by every stage.
// Everything here is real-time safe once prepare()/resize() has run.
namespace cb::dsp
{
inline constexpr float kPi = 3.14159265358979f;
inline constexpr int kMaxCh = 2;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float clamp01 (float x) noexcept   { return std::clamp (x, 0.0f, 1.0f); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline bool differs (float a, float b) noexcept { return std::abs (a - b) > 1.0e-7f; }

// One-pole coefficient for a time constant (seconds) at a rate.
inline float onePoleCoeff (float timeSec, float rate) noexcept
{
    return timeSec <= 0.0f ? 0.0f : std::exp (-1.0f / (timeSec * rate));
}

//==============================================================================
// Control-rate smoother: call next(n) once per sub-block of n samples.
struct BlockSmoother
{
    float current = 0.0f, target = 0.0f, timeSec = 0.03f, rate = 44100.0f;

    void prepare (float sampleRate, float smoothingSec, float initial) noexcept
    {
        rate = sampleRate; timeSec = smoothingSec; current = target = initial;
    }
    void snap() noexcept { current = target; }
    float next (int numSamples) noexcept
    {
        const float k = 1.0f - std::exp (-(float) numSamples / (timeSec * rate));
        current += (target - current) * k;
        if (std::abs (target - current) < 1.0e-6f) current = target;
        return current;
    }
};

//==============================================================================
// RBJ cookbook biquad, transposed direct form II, up to 2 channels.
enum class FType { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf, AllPass };

struct BiquadCoeffs
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};

inline BiquadCoeffs makeBiquad (FType type, double sampleRate, double freq, double q, double gainDb = 0.0) noexcept
{
    freq = std::clamp (freq, 10.0, sampleRate * 0.49);
    q = std::max (q, 0.05);
    const double w0 = 2.0 * 3.141592653589793 * freq / sampleRate;
    const double cw = std::cos (w0), sw = std::sin (w0);
    const double alpha = sw / (2.0 * q);
    const double A = std::pow (10.0, gainDb / 40.0);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

    switch (type)
    {
        case FType::LowPass:  b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FType::HighPass: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FType::BandPass: b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FType::AllPass:  b0 = 1 - alpha; b1 = -2 * cw; b2 = 1 + alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case FType::Peak:
            b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
            a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
        case FType::LowShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq);
            a0 = (A + 1) + (A - 1) * cw + sq; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sq; break;
        }
        case FType::HighShelf:
        {
            const double sq = 2 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq);
            a0 = (A + 1) - (A - 1) * cw + sq; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sq; break;
        }
    }
    return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) };
}

struct Biquad
{
    BiquadCoeffs c;
    std::array<float, kMaxCh> s1 {}, s2 {};

    void reset() noexcept { s1.fill (0.0f); s2.fill (0.0f); }
    void set (const BiquadCoeffs& nc) noexcept { c = nc; }
    void set (FType t, double sr, double f, double q, double g = 0.0) noexcept { c = makeBiquad (t, sr, f, q, g); }

    inline float process (float x, int ch) noexcept
    {
        const float y = c.b0 * x + s1[(size_t) ch];
        s1[(size_t) ch] = c.b1 * x - c.a1 * y + s2[(size_t) ch];
        s2[(size_t) ch] = c.b2 * x - c.a2 * y;
        return y;
    }
};

//==============================================================================
// DC blocker (one-pole high-pass ~10 Hz).
struct DcBlocker
{
    float R = 0.9995f;
    std::array<float, kMaxCh> x1 {}, y1 {};
    void prepare (double sr) noexcept { R = (float) std::exp (-2.0 * 3.141592653589793 * 10.0 / sr); reset(); }
    void reset() noexcept { x1.fill (0.0f); y1.fill (0.0f); }
    inline float process (float x, int ch) noexcept
    {
        const float y = x - x1[(size_t) ch] + R * y1[(size_t) ch];
        x1[(size_t) ch] = x; y1[(size_t) ch] = y;
        return y;
    }
};

//==============================================================================
// Envelope follower in the linear domain with separate attack/release.
struct EnvFollower
{
    float att = 0.0f, rel = 0.0f, env = 0.0f;
    void set (float attackSec, float releaseSec, float rate) noexcept
    {
        att = onePoleCoeff (attackSec, rate); rel = onePoleCoeff (releaseSec, rate);
    }
    void reset() noexcept { env = 0.0f; }
    inline float process (float x) noexcept
    {
        const float k = x > env ? att : rel;
        env = x + k * (env - x);
        return env;
    }
};

//==============================================================================
// Simple circular delay line with fractional (cubic Hermite) reads.
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, writePos = 0;

    void resize (int minSamples)
    {
        int size = 1;
        while (size < minSamples + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); writePos = 0; }
    int capacity() const noexcept { return mask - 3; }

    inline void push (float x) noexcept { buf[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }

    // delay in samples (>= 1), read relative to the most recently pushed sample
    inline float readInt (int d) const noexcept { return buf[(size_t) ((writePos - d) & mask)]; }

    inline float read (float d) const noexcept
    {
        d = std::clamp (d, 2.0f, (float) capacity());
        const int i = (int) d;
        const float f = d - (float) i;
        const float y0 = readInt (i - 1), y1 = readInt (i), y2 = readInt (i + 1), y3 = readInt (i + 2);
        const float c0 = y1, c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
};

// Fast tanh-like soft clipper (Pade), accurate enough for saturation stages.
inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
} // namespace cb::dsp
