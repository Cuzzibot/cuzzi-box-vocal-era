#pragma once

#include "DspUtil.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>

namespace cb::dsp
{
// AUTO KEY: listens to the sidechain (the beat) - or the vocal input when no
// sidechain is connected - and ranks candidate keys.
//
//  * Audio thread: push() low-passes, decimates to ~12 kHz and appends to a
//    preallocated buffer while listening (lock-free, no allocation).
//  * Message thread: analyse() estimates the recording's tuning offset
//    (circular mean of spectral-peak cents), folds an FFT spectrum (65 Hz-2 kHz)
//    into a 12-bin chroma on that tuning, and correlates it with the
//    Krumhansl-Kessler major/minor profiles for all 24 keys. The top keys are
//    returned with a softmax confidence; the relative major/minor of the
//    winner is always included (F minor <-> Ab major share every note).
struct KeyCandidate
{
    int key = 0;       // pitch class, 0 = C
    int scale = 0;     // tuner scale index: 0 = Major, 1 = Minor
    float confidence = 0.0f; // 0..1, softmax over all 24 keys
    float correlation = 0.0f;
};

struct KeyResult
{
    bool ok = false;
    float tuningCents = 0.0f; // the material's reference offset vs A440
    std::vector<KeyCandidate> candidates; // best first, up to 4
};

class KeyDetector
{
public:
    static constexpr float kSeconds = 10.0f;

    void prepare (double sampleRate)
    {
        dec = std::max (1, (int) std::lround (sampleRate / 12000.0));
        fsd = (float) (sampleRate / dec);
        buf.assign ((size_t) (kSeconds * fsd) + 16, 0.0f);
        const auto c = makeBiquad (FType::LowPass, sampleRate, 3000.0, 0.707);
        lp1.c = c; lp2.c = c;
        lp1.reset(); lp2.reset();
        decCount = 0;
        count.store (0);
    }

    // message thread
    void startListening() noexcept { listening.store (false); count.store (0); active.store (0); listening.store (true); }
    void stopListening() noexcept { listening.store (false); }
    bool isListening() const noexcept { return listening.load(); }
    float secondsCollected() const noexcept { return (float) count.load() / std::max (1.0f, fsd); }
    float secondsWithSignal() const noexcept { return (float) active.load() / std::max (1.0f, fsd); }
    int sourceUsed() const noexcept { return source.load(); } // 0 vocal input, 1 sidechain

    // audio thread
    void push (const float* const* ch, int numCh, int n, int src) noexcept
    {
        if (! listening.load (std::memory_order_relaxed) || numCh <= 0) return;
        int c = count.load (std::memory_order_relaxed);
        const int cap = (int) buf.size();
        int act = active.load (std::memory_order_relaxed);
        for (int i = 0; i < n && c < cap; ++i)
        {
            float m = 0.0f;
            for (int k = 0; k < numCh; ++k) m += ch[k][i];
            const float y = lp2.process (lp1.process (m / (float) numCh));
            if (++decCount >= dec)
            {
                decCount = 0;
                buf[(size_t) c++] = y;
                if (std::abs (y) > 1.0e-3f) ++act;
            }
        }
        source.store (src, std::memory_order_relaxed);
        active.store (act, std::memory_order_relaxed);
        count.store (c, std::memory_order_release);
        if (c >= cap) listening.store (false);
    }

    // message thread: analyse what has been collected so far
    KeyResult analyseCollected (float preferredTuningCents = 0.0f) const
    {
        const int n = count.load (std::memory_order_acquire);
        return analyse (buf.data(), n, fsd, preferredTuningCents);
    }

    // Pure function (used by the plug-in and by the offline tests).
    // preferredTuningCents: when the tuning estimate is ambiguous by a whole
    // semitone (e.g. +46 vs -54 ct), choose the representation closest to it
    // so key names agree with the tuner's reference.
    static KeyResult analyse (const float* x, int n, float fs, float preferredTuningCents = 0.0f)
    {
        KeyResult res;
        constexpr int order = 12, N = 1 << order, hopN = N / 2;
        if (n < N * 2) return res;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) N), work ((size_t) (2 * N)), mag ((size_t) (N / 2 + 1));
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);
        const int kLo = (int) std::ceil (65.0f * N / fs), kHi = std::min (N / 2 - 1, (int) (2000.0f * N / fs));

        struct Frame { std::vector<float> m; float w; };
        std::vector<Frame> frames;
        double tc = 0.0, ts = 0.0;
        for (int start = 0; start + N <= n; start += hopN)
        {
            std::fill (work.begin(), work.end(), 0.0f);
            double e = 0.0;
            for (int i = 0; i < N; ++i) { const float v = x[start + i] * win[(size_t) i]; work[(size_t) i] = v; e += v * v; }
            if (e / N < 1.0e-8) continue; // silence
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
            Frame f { std::vector<float> ((size_t) (kHi + 2), 0.0f), 1.0f };
            for (int k = 0; k <= kHi + 1; ++k) f.m[(size_t) k] = work[(size_t) k];
            // tuning: spectral peaks, quadratic-interpolated, weighted by magnitude
            float mx = 0.0f;
            for (int k = kLo; k <= kHi; ++k) mx = std::max (mx, f.m[(size_t) k]);
            for (int k = kLo; k <= kHi; ++k)
            {
                const float a = f.m[(size_t) k - 1], b = f.m[(size_t) k], c = f.m[(size_t) k + 1];
                if (b < a || b < c || b < 0.05f * mx) continue;
                const float den = a - 2.0f * b + c;
                const float d = std::abs (den) > 1.0e-12f ? 0.5f * (a - c) / den : 0.0f;
                const float hz = ((float) k + d) * fs / (float) N;
                const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
                const float ang = 2.0f * kPi * (midi - std::round (midi));
                tc += b * std::cos (ang);
                ts += b * std::sin (ang);
            }
            f.w = (float) std::sqrt (e / N);
            frames.push_back (std::move (f));
        }
        if (frames.size() < 3) return res;

        float tuning = (float) (std::atan2 (ts, tc) / (2.0 * kPi)) * 100.0f; // -50..50
        while (tuning - preferredTuningCents > 50.0f) tuning -= 100.0f;
        while (tuning - preferredTuningCents < -50.0f) tuning += 100.0f;
        res.tuningCents = tuning;

        // chroma from spectral peaks on the detected tuning. Peaks that are the
        // 3rd/5th/6th harmonic of a lower peak are discounted (otherwise every
        // note also votes for its fifth and third and the result drifts to the
        // dominant key); low notes get a little extra weight (bass = root).
        std::array<double, 12> chroma {};
        std::vector<std::pair<float, float>> peaks; // (hz, mag)
        for (auto& f : frames)
        {
            peaks.clear();
            float mx = 0.0f;
            for (int k = kLo; k <= kHi; ++k) mx = std::max (mx, f.m[(size_t) k]);
            for (int k = kLo; k <= kHi; ++k)
            {
                const float a = f.m[(size_t) k - 1], b = f.m[(size_t) k], c = f.m[(size_t) k + 1];
                if (b < a || b < c || b < 0.02f * mx) continue;
                const float den = a - 2.0f * b + c;
                const float d = std::abs (den) > 1.0e-12f ? 0.5f * (a - c) / den : 0.0f;
                peaks.push_back ({ ((float) k + d) * fs / (float) N, b });
            }
            std::array<double, 12> c {};
            double tot = 0.0;
            for (auto& [hz, m] : peaks)
            {
                float w = 1.0f;
                for (auto& [hz2, m2] : peaks)
                {
                    if (hz2 >= hz * 0.9f) break; // peaks are sorted by frequency
                    for (int h : { 3, 5, 6 })
                        if (std::abs (hz2 * (float) h / hz - 1.0f) < 0.015f && m2 > 0.25f * m) w = std::min (w, 0.15f);
                }
                const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f) - tuning * 0.01f;
                const int pc = (((int) std::lround (midi)) % 12 + 12) % 12;
                const float bass = hz < 260.0f ? 1.5f : 1.0f;
                const double v = std::log1p (100.0 * m) * w * bass;
                c[(size_t) pc] += v; tot += v;
            }
            if (tot <= 0.0) continue;
            for (int i = 0; i < 12; ++i) chroma[(size_t) i] += c[(size_t) i] / tot * f.w;
        }

        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        auto corr = [&] (const double* prof, int key)
        {
            double mx = 0, my = 0;
            for (int i = 0; i < 12; ++i) { mx += chroma[(size_t) ((i + key) % 12)]; my += prof[i]; }
            mx /= 12; my /= 12;
            double sxy = 0, sxx = 0, syy = 0;
            for (int i = 0; i < 12; ++i)
            {
                const double a = chroma[(size_t) ((i + key) % 12)] - mx, b = prof[i] - my;
                sxy += a * b; sxx += a * a; syy += b * b;
            }
            return sxx > 0 && syy > 0 ? sxy / std::sqrt (sxx * syy) : 0.0;
        };
        std::vector<KeyCandidate> all;
        for (int k = 0; k < 12; ++k)
        {
            all.push_back ({ k, 0, 0.0f, (float) corr (maj, k) });
            all.push_back ({ k, 1, 0.0f, (float) corr (mnr, k) });
        }
        double z = 0.0;
        for (auto& c : all) z += std::exp (c.correlation / 0.1);
        for (auto& c : all) c.confidence = (float) (std::exp (c.correlation / 0.1) / z);
        std::sort (all.begin(), all.end(), [] (const KeyCandidate& a, const KeyCandidate& b) { return a.correlation > b.correlation; });

        std::vector<KeyCandidate> top (all.begin(), all.begin() + 4);
        const auto& best = top[0];
        const int relKey = best.scale == 1 ? (best.key + 3) % 12 : (best.key + 9) % 12;
        const int relScale = 1 - best.scale;
        auto isRel = [&] (const KeyCandidate& c) { return c.key == relKey && c.scale == relScale; };
        if (std::none_of (top.begin(), top.end(), isRel))
            top[3] = *std::find_if (all.begin(), all.end(), isRel);
        std::sort (top.begin(), top.end(), [] (const KeyCandidate& a, const KeyCandidate& b) { return a.correlation > b.correlation; });
        res.candidates = top;
        res.ok = true;
        return res;
    }

    static juce::String name (const KeyCandidate& c, bool shortForm = true)
    {
        // flats for the keys that are usually spelled flat
        static const char* sharpNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char* majNames[12]   = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        static const char* minNames[12]   = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
        juce::ignoreUnused (sharpNames);
        const juce::String root = c.scale == 0 ? majNames[c.key] : minNames[c.key];
        return root + (c.scale == 0 ? (shortForm ? " MAJ" : " major") : (shortForm ? " MIN" : " minor"));
    }

private:
    struct Lp { BiquadCoeffs c; float s1 = 0, s2 = 0;
        float process (float x) noexcept { const float y = c.b0 * x + s1; s1 = c.b1 * x - c.a1 * y + s2; s2 = c.b2 * x - c.a2 * y; return y; }
        void reset() noexcept { s1 = s2 = 0; } };
    std::vector<float> buf;
    int dec = 4, decCount = 0;
    float fsd = 12000.0f;
    Lp lp1, lp2;
    std::atomic<int> count { 0 }, active { 0 }, source { 0 };
    std::atomic<bool> listening { false };
};
} // namespace cb::dsp
