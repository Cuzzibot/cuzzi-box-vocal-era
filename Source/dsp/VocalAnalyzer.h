#pragma once

#include "DspUtil.h"
#include "KeyDetector.h"
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>

namespace cb::dsp
{
// ANALYZE ("Make my vocal sound good"): listens to ~8 s of the raw vocal
// input, then measures level, peaks, dynamics, sibilance, low rumble and
// brightness, and runs Auto Key on the same audio. The audio thread only
// copies samples into a preallocated buffer; analysis runs on the message
// thread. suggest() turns the measurements into chain settings.
struct AnalyzeStats
{
    bool ok = false;
    float seconds = 0.0f, activeSeconds = 0.0f;
    float activeRmsDb = -100.0f, peakDb = -100.0f, crestDb = 0.0f;
    float sibilanceDb = -30.0f;  // 4.5-10 kHz vs 150 Hz-4 kHz energy, voiced+unvoiced active frames
    float sibPeakDb = -30.0f;    // 95th percentile of the per-frame ratio (S events)
    float rumbleDb = -40.0f;     // < 90 Hz vs 150 Hz-4 kHz
    float brightnessDb = -20.0f; // 6-12 kHz vs 150 Hz-4 kHz
    KeyResult key;
};

struct AnalyzeSetting { const char* paramId; float value; };

class VocalAnalyzer
{
public:
    static constexpr float kSeconds = 10.0f;

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        buf.assign ((size_t) (kSeconds * fs) + 16, 0.0f);
        count.store (0);
        keys.prepare (sampleRate);
    }

    // message thread
    void start() noexcept { listening.store (false); count.store (0); active.store (0); keys.startListening(); listening.store (true); }
    void stop() noexcept { listening.store (false); keys.stopListening(); }
    bool isListening() const noexcept { return listening.load(); }
    float secondsCollected() const noexcept { return (float) count.load() / std::max (1.0f, fs); }
    float secondsWithSignal() const noexcept { return (float) active.load() / std::max (1.0f, fs); }

    // audio thread (raw input, before any processing)
    void push (const float* const* ch, int numCh, int n) noexcept
    {
        if (! listening.load (std::memory_order_relaxed) || numCh <= 0) return;
        keys.push (ch, numCh, n, 0);
        int c = count.load (std::memory_order_relaxed), act = active.load (std::memory_order_relaxed);
        const int cap = (int) buf.size();
        for (int i = 0; i < n && c < cap; ++i)
        {
            float m = 0.0f;
            for (int k = 0; k < numCh; ++k) m += ch[k][i];
            m /= (float) numCh;
            buf[(size_t) c++] = m;
            if (std::abs (m) > 3.0e-3f) ++act;
        }
        active.store (act, std::memory_order_relaxed);
        count.store (c, std::memory_order_release);
        if (c >= cap) listening.store (false);
    }

    // message thread
    AnalyzeStats analyseCollected (float preferredTuningCents = 0.0f) const
    {
        auto s = analyse (buf.data(), count.load (std::memory_order_acquire), fs);
        s.key = keys.analyseCollected (preferredTuningCents);
        return s;
    }

    static AnalyzeStats analyse (const float* x, int n, float fs)
    {
        AnalyzeStats st;
        constexpr int order = 11, N = 1 << order;
        st.seconds = (float) n / fs;
        if (n < N * 4) return st;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) N), work ((size_t) (2 * N));
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);
        auto bin = [&] (float hz) { return std::clamp ((int) std::lround (hz * N / fs), 1, N / 2 - 1); };
        const int b90 = bin (90.0f), b150 = bin (150.0f), b4k = bin (4000.0f), b45 = bin (4500.0f), b10k = bin (10000.0f),
                  b6k = bin (6000.0f), b12k = bin (12000.0f);

        struct F { float rmsDb, body, sib, low, air; };
        std::vector<F> frames;
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) peak = std::max (peak, std::abs (x[i]));
        for (int start = 0; start + N <= n; start += N / 2)
        {
            double e = 0.0;
            for (int i = 0; i < N; ++i) { const float v = x[start + i]; e += (double) v * v; work[(size_t) i] = v * win[(size_t) i]; }
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (work.data(), true);
            auto band = [&] (int a, int b) { double s = 0.0; for (int k = a; k < b; ++k) s += (double) work[(size_t) k] * work[(size_t) k]; return (float) s + 1.0e-12f; };
            frames.push_back ({ gainToDb ((float) std::sqrt (e / N)), band (b150, b4k), band (b45, b10k), band (1, b90), band (b6k, b12k) });
        }
        float maxDb = -200.0f;
        for (auto& f : frames) maxDb = std::max (maxDb, f.rmsDb);
        const float gate = std::max (-55.0f, maxDb - 30.0f);
        double eAct = 0.0, body = 0.0, sib = 0.0, low = 0.0, air = 0.0;
        std::vector<float> ratios;
        int nAct = 0;
        for (auto& f : frames)
        {
            if (f.rmsDb < gate) continue;
            ++nAct;
            eAct += std::pow (10.0, f.rmsDb / 10.0);
            body += f.body; sib += f.sib; low += f.low; air += f.air;
            ratios.push_back (10.0f * std::log10 (f.sib / f.body));
        }
        if (nAct < 8) return st;
        std::sort (ratios.begin(), ratios.end());
        st.ok = true;
        st.activeSeconds = (float) nAct * (float) (N / 2) / fs;
        st.activeRmsDb = (float) (10.0 * std::log10 (eAct / nAct));
        st.peakDb = gainToDb (peak);
        st.crestDb = st.peakDb - st.activeRmsDb;
        st.sibilanceDb = (float) (10.0 * std::log10 (sib / body));
        st.sibPeakDb = ratios[(size_t) (0.95f * (float) (ratios.size() - 1))];
        st.rumbleDb = (float) (10.0 * std::log10 (low / body));
        st.brightnessDb = (float) (10.0 * std::log10 (air / body));
        return st;
    }

    // Measurements -> settings. currentTrimDb: the INPUT trim now (the
    // measured level is before it). Values are plain parameter units.
    static std::vector<AnalyzeSetting> suggest (const AnalyzeStats& s, float currentTrimDb)
    {
        std::vector<AnalyzeSetting> out;
        if (! s.ok) return out;
        auto map = [] (float v, float a, float b, float lo, float hi) { return lo + (hi - lo) * std::clamp ((v - a) / (b - a), 0.0f, 1.0f); };
        // gain staging: active level to ~-20 dBFS RMS, peaks kept under -3 dBFS
        float trim = -20.0f - s.activeRmsDb;
        trim = std::min (trim, -3.0f - s.peakDb);
        trim = std::clamp (trim, -24.0f, 24.0f);
        juce::ignoreUnused (currentTrimDb);
        out.push_back ({ "inTrim", std::round (trim * 2.0f) * 0.5f });
        // rider keeps the level consistent between quiet and loud lines
        out.push_back ({ "ride", map (s.crestDb, 14.0f, 26.0f, 25.0f, 50.0f) });
        // dynamics: spikier takes get more smoothing
        out.push_back ({ "smooth", map (s.crestDb, 12.0f, 24.0f, 35.0f, 60.0f) });
        // sibilance -> de-ess amount and frequency
        out.push_back ({ "tame", map (std::max (s.sibilanceDb + 6.0f, s.sibPeakDb), -14.0f, 0.0f, 15.0f, 70.0f) });
        // low rumble -> low cut
        out.push_back ({ "hpf", map (s.rumbleDb, -30.0f, -10.0f, 80.0f, 140.0f) });
        // brightness -> air / presence (dull takes get lifted, bright ones left alone)
        out.push_back ({ "air", map (s.brightnessDb, -28.0f, -12.0f, 40.0f, 0.0f) });
        out.push_back ({ "presence", map (s.brightnessDb, -28.0f, -12.0f, 30.0f, 5.0f) });
        // space that stays out of the words
        out.push_back ({ "spaceDuck", 35.0f });
        out.push_back ({ "echoDuck", 35.0f });
        out.push_back ({ "duckRelease", 250.0f });
        out.push_back ({ "spaceLowCut", 160.0f });
        return out;
    }

private:
    float fs = 48000.0f;
    std::vector<float> buf;
    std::atomic<int> count { 0 }, active { 0 };
    std::atomic<bool> listening { false };
    KeyDetector keys;
};
} // namespace cb::dsp
