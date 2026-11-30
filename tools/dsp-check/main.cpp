// Offline DSP sanity checks for the Vocal Era chain.
//  - reports latency, checks dry path alignment (Mix 0 => delayed input)
//  - runs every era + mic + mode in mono and stereo, checks for NaN/Inf/blow-ups
//  - stress: extreme parameter values, odd block sizes
//  - rough CPU cost per second of stereo audio at 48 kHz
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "dsp/Rider.h"
#include "dsp/PitchSlot.h"
#include "Parameters.h"
#include "Eras.h"
#include "dsp/Width.h"
#include "dsp/Dynamics.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << std::endl; } } while (0)

static void setParam (VocalEraProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

static float runNoise (VocalEraProcessor& p, int numCh, int block, int blocks, juce::Random& rng, bool& finite)
{
    juce::AudioBuffer<float> buf (numCh, block);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    finite = true;
    for (int b = 0; b < blocks; ++b)
    {
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < block; ++i)
            {
                // vowel-ish buzz + noise bursts (sibilance)
                const float t = (float) (b * block + i) / 48000.0f;
                float s = 0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 180.0f * t)
                        + 0.12f * std::sin (2.0f * juce::MathConstants<float>::pi * 2700.0f * t);
                if ((b / 20) % 3 == 0) s += 0.2f * (rng.nextFloat() * 2.0f - 1.0f);
                buf.setSample (c, i, s);
            }
        p.processBlock (buf, midi);
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < block; ++i)
            {
                const float v = buf.getSample (c, i);
                if (! std::isfinite (v)) finite = false;
                peak = std::max (peak, std::abs (v));
            }
    }
    return peak;
}

static bool setLayout (VocalEraProcessor& p, int numCh)
{
    auto set = numCh == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    juce::AudioProcessor::BusesLayout l;
    l.inputBuses.add (set);
    l.outputBuses.add (set);
    return p.setBusesLayout (l);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::Random rng (1234);

    // 1) latency + dry alignment
    {
        VocalEraProcessor p;
        p.prepareToPlay (48000.0, 512);
        const int lat = p.getLatencySamples();
        std::cout << "Latency @48k: " << lat << " samples" << std::endl;
        setParam (p, cb::pid::mix, 0.0f);
        for (int i = 0; i < 20; ++i) { juce::AudioBuffer<float> z (2, 512); z.clear(); juce::MidiBuffer m; p.processBlock (z, m); }
        // impulse at sample 10, then scan enough blocks to cover the latency
        int where = -1;
        for (int b = 0; b < 4 && where < 0; ++b)
        {
            juce::AudioBuffer<float> buf (2, 512);
            buf.clear();
            if (b == 0) { buf.setSample (0, 10, 1.0f); buf.setSample (1, 10, 1.0f); }
            juce::MidiBuffer m;
            p.processBlock (buf, m);
            for (int i = 0; i < 512; ++i) if (std::abs (buf.getSample (0, i)) > 0.5f) { where = b * 512 + i; break; }
        }
        std::cout << "Dry impulse at " << where << " (expected " << 10 + lat << ")" << std::endl;
        CHECK (where == 10 + lat, "dry path not latency-aligned");
    }

    // 2) every era x layout, plus mic/mode sweeps
    for (int numCh : { 1, 2 })
    {
        VocalEraProcessor p;
        CHECK (setLayout (p, numCh), "layout not accepted");
        p.prepareToPlay (48000.0, 256);
        for (int e = 0; e < cb::getNumEras(); ++e)
        {
            p.loadEra (e);
            bool finite;
            const float pk = runNoise (p, numCh, 256, 400, rng, finite);
            std::cout << (numCh == 1 ? "mono  " : "stereo") << " era " << cb::getEra (e).name << ": peak " << pk << std::endl;
            CHECK (finite, "non-finite output");
            CHECK (pk < 8.0f, "output blew up");
        }
        for (int mic = 0; mic < 6; ++mic)
            for (int sat = 0; sat < 3; ++sat)
            {
                setParam (p, cb::pid::mic, (float) mic);
                setParam (p, cb::pid::satMode, (float) sat);
                setParam (p, cb::pid::compMode, (float) (mic % 2));
                setParam (p, cb::pid::spaceType, (float) (sat % 2));
                bool finite;
                const float pk = runNoise (p, numCh, 256, 60, rng, finite);
                CHECK (finite && pk < 8.0f, "mic/sat sweep problem mic=" << mic << " sat=" << sat);
            }
    }

    // 3) extremes + odd block sizes larger than prepared
    {
        VocalEraProcessor p;
        p.prepareToPlay (44100.0, 128);
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (1.0f);
        bool finite;
        float pk = runNoise (p, 2, 1000, 200, rng, finite); // block > prepared size
        std::cout << "All params max: peak " << pk << std::endl;
        CHECK (finite, "non-finite at extremes");
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (0.0f);
        pk = runNoise (p, 2, 37, 500, rng, finite);
        std::cout << "All params min: peak " << pk << std::endl;
        CHECK (finite, "non-finite at minimums");
        for (int k = 0; k < 50; ++k)
        {
            for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (rng.nextFloat());
            pk = runNoise (p, 2, 1 + rng.nextInt (700), 10, rng, finite);
            CHECK (finite && pk < 50.0f, "random fuzz problem, peak " << pk);
        }
    }

    // 4) WIDTH stage: micro-shift pitch accuracy, glitch-free output, mono compatibility
    {
        const float fs = 48000.0f;
        // a) pitch: one micro-shift voice, +10 cents on a 440 Hz sine
        cb::dsp::MicroShiftVoice v;
        v.prepare (fs, 0.05f);
        const float ratio = std::pow (2.0f, 10.0f / 1200.0f);
        int crossings = 0; float prev = 0.0f, maxStep = 0.0f, prevY = 0.0f;
        const int settle = (int) fs, len = (int) (fs * 4.0f);
        for (int i = 0; i < settle + len; ++i)
        {
            const float x = 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (float) i / fs);
            const float y = v.process (x, ratio, 0.012f * fs, 0.0f);
            if (i >= settle)
            {
                if (prev <= 0.0f && y > 0.0f) ++crossings;
                maxStep = std::max (maxStep, std::abs (y - prevY));
            }
            prev = y; prevY = y;
        }
        const float measured = (float) crossings / 4.0f;
        const float expected = 440.0f * ratio;
        std::cout << "Micro-shift +10 ct on 440 Hz: measured " << measured << " Hz (expected " << expected
                  << "), max sample step " << maxStep << " (clean sine step ~0.029)" << std::endl;
        CHECK (std::abs (measured - expected) < 0.6f, "micro-shift pitch off");
        CHECK (maxStep < 0.06f, "micro-shift glitch (discontinuity)");

        // b) mono compatibility: mono-sum level with WIDTH 100% vs 0%, each mode
        auto monoSumRms = [&] (int mode, float amount)
        {
            cb::dsp::Width w;
            w.prepare (fs);
            juce::Random r (7);
            std::vector<float> L (256), R (256);
            double acc = 0.0; long cnt = 0;
            for (int b = 0; b < 600; ++b)
            {
                for (int i = 0; i < 256; ++i)
                {
                    const float t = (float) (b * 256 + i) / fs;
                    const float s = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * t)
                                  + 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi * 1650.0f * t)
                                  + 0.05f * (r.nextFloat() * 2.0f - 1.0f);
                    L[(size_t) i] = s; R[(size_t) i] = s;
                }
                float* chs[2] = { L.data(), R.data() };
                w.process (chs, 2, 256, amount, mode, 12.0f, 12.0f, 250.0f);
                if (b > 100)
                    for (int i = 0; i < 256; ++i) { const double m = 0.5 * (L[(size_t) i] + R[(size_t) i]); acc += m * m; ++cnt; }
            }
            return std::sqrt (acc / (double) cnt);
        };
        const double ref = monoSumRms (0, 0.0f);
        for (int mode = 0; mode < 3; ++mode)
        {
            const double db = 20.0 * std::log10 (monoSumRms (mode, 1.0f) / ref);
            std::cout << "Width mode " << cb::widthModeNames()[mode] << " @100%: mono-sum level change " << db << " dB" << std::endl;
            CHECK (db > -1.5 && db < 3.0, "width mode not mono compatible");
        }
    }

    // 5) VOX compressor: perceived level roughly constant across the knob,
    //    limiter holds the ceiling, expander pulls down quiet gaps
    {
        const float fs = 48000.0f;
        auto run = [&] (float amount, float& outRmsDb, float& outPeak, float& gapDb)
        {
            cb::dsp::Compressor c;
            c.prepare (fs);
            juce::Random r (3);
            std::vector<float> L (256), R (256);
            double acc = 0.0, gapAcc = 0.0; long cnt = 0, gapCnt = 0; outPeak = 0.0f;
            for (int b = 0; b < 1500; ++b)
            {
                const bool gap = (b / 60) % 4 == 3;             // phrase gaps (quiet room noise)
                const float env = gap ? 0.004f : (0.12f + 0.25f * std::abs (std::sin ((float) b * 0.05f)));
                for (int i = 0; i < 256; ++i)
                {
                    const float t = (float) (b * 256 + i) / fs;
                    float s = env * (std::sin (2.0f * juce::MathConstants<float>::pi * 200.0f * t)
                                     + 0.5f * std::sin (2.0f * juce::MathConstants<float>::pi * 600.0f * t));
                    if (! gap && i % 97 == 0) s *= 2.5f;          // transients
                    s += gap ? 0.003f * (r.nextFloat() * 2.0f - 1.0f) : 0.0f;
                    L[(size_t) i] = s; R[(size_t) i] = s;
                }
                float* chs[2] = { L.data(), R.data() };
                c.process (chs, 2, 256, amount, cb::dsp::Compressor::Vox, -24.0f, 4.0f, 10.0f, 150.0f);
                if (b > 100)
                    for (int i = 0; i < 256; ++i)
                    {
                        const double v = L[(size_t) i];
                        outPeak = std::max (outPeak, (float) std::abs (v));
                        if (gap) { gapAcc += v * v; ++gapCnt; } else { acc += v * v; ++cnt; }
                    }
            }
            outRmsDb = (float) (10.0 * std::log10 (acc / (double) cnt));
            gapDb = (float) (10.0 * std::log10 (gapAcc / (double) gapCnt + 1e-20));
        };
        float r0, p0, g0, r1, p1, g1, r2, p2, g2;
        run (0.0f, r0, p0, g0);
        run (0.5f, r1, p1, g1);
        run (1.0f, r2, p2, g2);
        std::cout << "Vox: phrase RMS " << r0 << " / " << r1 << " / " << r2 << " dB (Smooth 0/50/100%), peak "
                  << p0 << " / " << p1 << " / " << p2 << ", gap level " << g0 << " / " << g1 << " / " << g2 << " dB" << std::endl;
        CHECK (std::abs (r1 - r0) < 3.0f && std::abs (r2 - r0) < 3.0f, "Vox perceived level not held");
        CHECK (p2 <= 0.92f, "Vox limiter over ceiling");
        CHECK (g2 < g0 - 3.0f, "Vox expander not reducing gaps");
    }

    // 5b) RIDE: a quiet steady vocal gets ridden up toward the target, within range
    {
        cb::dsp::Rider rd;
        rd.prepare (48000.0);
        std::vector<float> L (256), R (256);
        float lastDb = 0.0f;
        for (int b = 0; b < 1200; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                const float s = 0.0316f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) (b * 256 + i) / 48000.0f); // ~-33 dB RMS
                L[(size_t) i] = s; R[(size_t) i] = s;
            }
            float* chs[2] = { L.data(), R.data() };
            rd.process (chs, 2, 256, 1.0f, -18.0f, 0.5f);
            lastDb = rd.getGainDb();
        }
        std::cout << "Ride: -33 dB RMS input, target -18, range 12 -> gain " << lastDb << " dB" << std::endl;
        CHECK (lastDb > 10.0f && lastDb <= 12.01f, "Ride not riding up within range");
    }

    // 5c) TUNE: a sung A4 that is 20 cents sharp gets pulled to 440 Hz; tune off = pure delay
    {
        auto measure = [] (const std::vector<float>& y, int from, float fs)
        {
            // zero-crossing frequency with linear interpolation
            double first = -1, last = -1; int count = 0;
            for (size_t i = (size_t) from + 1; i < y.size(); ++i)
                if (y[i - 1] < 0.0f && y[i] >= 0.0f)
                {
                    const double t = (double) (i - 1) + y[i - 1] / (double) (y[i - 1] - y[i]);
                    if (first < 0) first = t; else ++count;
                    last = t;
                }
            return count > 0 ? (float) (fs * count / (last - first)) : 0.0f;
        };
        for (float speed : { 1.0f, 0.5f })
        {
            cb::dsp::PitchSlot ps;
            const float fs = 48000.0f;
            ps.prepare (fs, 512);
            std::vector<float> y;
            std::vector<float> blk (256);
            float maxStep = 0.0f, prev = 0.0f;
            for (int b = 0; b < 600; ++b)
            {
                for (int i = 0; i < 256; ++i)
                {
                    const float t = (float) (b * 256 + i) / fs;
                    blk[(size_t) i] = 0.4f * std::sin (2.0f * juce::MathConstants<float>::pi * 445.0f * t)
                                    + 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi * 890.0f * t);
                }
                float* chs[1] = { blk.data() };
                ps.process (chs, 1, 256, true, 0xFFF, speed, 0.0f);
                for (float v : blk) { y.push_back (v); if (b > 100) maxStep = std::max (maxStep, std::abs (v - prev)); prev = v; }
            }
            const float f = measure (y, (int) (1.5f * fs), fs);
            std::cout << "Tune speed " << (int) (speed * 100) << ": 445 Hz in -> " << f << " Hz out (target 440), max step " << maxStep << std::endl;
            CHECK (std::abs (f - 440.0f) < 1.5f, "Tune not correcting to the nearest note");
            CHECK (maxStep < 0.12f, "Tune output has discontinuities");
        }
        {
            cb::dsp::PitchSlot ps;
            ps.prepare (48000.0, 512);
            std::vector<float> imp (2048, 0.0f);
            imp[0] = 1.0f;
            float* chs[1] = { imp.data() };
            ps.process (chs, 1, 2048, false, 0xFFF, 1.0f, 0.0f);
            int at = -1;
            for (int i = 0; i < 2048; ++i) if (std::abs (imp[(size_t) i]) > 0.5f) { at = i; break; }
            std::cout << "Tune off: impulse at " << at << " (reported latency " << ps.getLatencySamples() << ")" << std::endl;
            CHECK (at == ps.getLatencySamples(), "Tune-off path is not a pure delay of the reported latency");
        }
    }

    // 6) CPU
    {
        VocalEraProcessor p;
        p.prepareToPlay (48000.0, 256);
        p.loadEra (4);
        bool finite;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        runNoise (p, 2, 256, 48000 * 10 / 256, rng, finite);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::cout << "CPU: 10 s stereo @48k (Modern Trap) processed in " << ms << " ms (" << (ms / 100.0) << "% of one core, includes test-signal generation)" << std::endl;
    }

    std::cout << (failures == 0 ? "ALL DSP CHECKS PASSED" : "DSP CHECKS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
