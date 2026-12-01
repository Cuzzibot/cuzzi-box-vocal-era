// Offline DSP sanity checks for the Vocal Era chain.
//  - reports latency, checks dry path alignment (Mix 0 => delayed input)
//  - runs every era + mic + mode in mono and stereo, checks for NaN/Inf/blow-ups
//  - stress: extreme parameter values, odd block sizes
//  - rough CPU cost per second of stereo audio at 48 kHz
#include <numeric>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "dsp/Rider.h"
#include "dsp/PitchSlot.h"
#include "dsp/KeyDetector.h"
#include "dsp/Space.h"
#include "Parameters.h"
#include "Parameters.h"
#include "Eras.h"
#include "Presets.h"
#include "dsp/Width.h"
#include "dsp/Dynamics.h"
#include "dsp/NoiseGate.h"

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
    l.inputBuses.add (juce::AudioChannelSet::disabled()); // sidechain (AUTO KEY)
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
        for (float speed : { 0.0f, 20.0f })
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
            std::cout << "Tune retune " << speed << " ms: 445 Hz in -> " << f << " Hz out (target 440), max step " << maxStep << std::endl;
            CHECK (std::abs (f - 440.0f) < 1.5f, "Tune not correcting to the nearest note");
            CHECK (maxStep < 0.12f, "Tune output has discontinuities");
        }
        {
            cb::dsp::PitchSlot ps;
            ps.prepare (48000.0, 512);
            std::vector<float> imp (2048, 0.0f);
            imp[0] = 1.0f;
            float* chs[1] = { imp.data() };
            ps.process (chs, 1, 2048, false, 0xFFF, 0.0f, 0.0f);
            int at = -1;
            for (int i = 0; i < 2048; ++i) if (std::abs (imp[(size_t) i]) > 0.5f) { at = i; break; }
            std::cout << "Tune off: impulse at " << at << " (reported latency " << ps.getLatencySamples() << ")" << std::endl;
            CHECK (at == ps.getLatencySamples(), "Tune-off path is not a pure delay of the reported latency");
        }
    }

    // 5d) AUTO KEY: candidate ranking on known progressions (incl. a +46 ct detuned one)
    {
        const float fs = 48000.0f;
        auto progression = [fs] (std::vector<std::vector<int>> chords, float cents, float secPerChord)
        {
            std::vector<float> y;
            for (int rep = 0; rep < 2; ++rep)
                for (auto& ch : chords)
                {
                    const int len = (int) (secPerChord * fs);
                    for (int i = 0; i < len; ++i)
                    {
                        const float t = (float) i / fs;
                        float v = 0.0f;
                        for (size_t k = 0; k < ch.size(); ++k)
                        {
                            const int midi = ch[k] + (k == 0 ? -12 : 0); // root doubled in the bass
                            const float f0 = 440.0f * std::pow (2.0f, ((float) midi - 69.0f + cents * 0.01f) / 12.0f);
                            for (int h = 1; h <= 6; ++h)
                                if (f0 * (float) h < 5000.0f)
                                    v += 0.08f / (float) h * std::sin (2.0f * juce::MathConstants<float>::pi * f0 * (float) h * t);
                        }
                        const float env = std::min (1.0f, std::min (t, secPerChord - t) / 0.02f);
                        y.push_back (v * env);
                    }
                }
            return y;
        };
        auto detect = [fs] (const std::vector<float>& y)
        {
            cb::dsp::KeyDetector kd;
            kd.prepare (fs);
            kd.startListening();
            for (size_t pos = 0; pos < y.size(); pos += 512)
            {
                const float* chs[1] = { y.data() + pos };
                kd.push (chs, 1, (int) std::min<size_t> (512, y.size() - pos), 1);
            }
            return kd.analyseCollected (0.0f);
        };
        auto describe = [] (const cb::dsp::KeyResult& r)
        {
            juce::String s;
            for (auto& c : r.candidates) s << cb::dsp::KeyDetector::name (c) << " " << juce::roundToInt (c.confidence * 100) << "%  ";
            return s;
        };
        auto has = [] (const cb::dsp::KeyResult& r, int key, int scale, size_t within)
        {
            for (size_t i = 0; i < r.candidates.size() && i < within; ++i)
                if (r.candidates[i].key == key && r.candidates[i].scale == scale) return true;
            return false;
        };
        // F minor: i - VI - III - VII  (Fm, Db, Ab, Eb)
        const std::vector<std::vector<int>> fm { { 65, 68, 72 }, { 61, 65, 68 }, { 68, 72, 75 }, { 63, 67, 70 } };
        // C major: I - IV - V - I
        const std::vector<std::vector<int>> cmaj { { 60, 64, 67 }, { 65, 69, 72 }, { 67, 71, 74 }, { 60, 64, 67 } };
        for (auto [label, chords, cents, k1, s1, k2, s2] : {
                 std::tuple { "F minor prog", fm, 0.0f, 5, 1, 8, 0 },
                 std::tuple { "F minor prog +46c", fm, 46.0f, 5, 1, 8, 0 },
                 std::tuple { "C major prog", cmaj, 0.0f, 0, 0, 9, 1 } })
        {
            const auto r = detect (progression (chords, cents, 1.0f));
            std::cout << "AutoKey " << label << ": tuning " << r.tuningCents << " ct, chips: " << describe (r) << std::endl;
            CHECK (r.ok && r.candidates.size() >= 3 && r.candidates.size() <= 4, "AutoKey: expected 3-4 chips");
            CHECK (has (r, k1, s1, 2) || has (r, k2, s2, 2), "AutoKey: true key not ranked in the top 2");
            CHECK (has (r, k1, s1, 4) && has (r, k2, s2, 4), "AutoKey: relative major/minor pair missing from the chips");
            bool sorted = true;
            for (size_t i = 1; i < r.candidates.size(); ++i) sorted &= r.candidates[i].confidence <= r.candidates[i - 1].confidence;
            CHECK (sorted, "AutoKey: chips not ordered by confidence");
            CHECK (std::abs (r.tuningCents - cents) < 6.0f, "AutoKey: tuning estimate off");
        }
    }

    // 5e) TUNE reference: a take sung consistently +46 ct sharp stays in tune with
    //     itself in AUTO (no big shifts), while the A440 grid drags it ~46 ct
    {
        const float fs = 48000.0f;
        juce::Random r2 (77);
        std::vector<float> take;
        const int melody[] = { 65, 68, 72, 70, 67, 65, 63, 65, 68, 67, 65, 72, 70, 68 }; // F minor
        float ph = 0.0f;
        for (int rep = 0; rep < 2; ++rep)
            for (int m : melody)
            {
                const float noteDev = (r2.nextFloat() - 0.5f) * 16.0f; // +/-8 ct per note
                const int len = (int) (0.45f * fs);
                for (int i = 0; i < len; ++i)
                {
                    const float t = (float) i / fs;
                    const float c = 46.0f + noteDev + 10.0f * std::sin (2.0f * juce::MathConstants<float>::pi * 5.5f * t);
                    const float f0 = 440.0f * std::pow (2.0f, ((float) (m - 12) - 69.0f + c * 0.01f) / 12.0f);
                    ph += 2.0f * juce::MathConstants<float>::pi * f0 / fs;
                    if (ph > 1000.0f) ph -= 1000.0f * 0.0f + 2.0f * juce::MathConstants<float>::pi * std::floor (ph / (2.0f * juce::MathConstants<float>::pi));
                    float v = 0.0f;
                    for (int h = 1; h <= 5; ++h) v += 0.25f / (float) h * std::sin (ph * (float) h);
                    const float env = std::min (1.0f, std::min (t, 0.45f - t) / 0.015f);
                    take.push_back (v * env);
                }
            }
        auto run = [&] (int refMode, float manual, float& refOut)
        {
            cb::dsp::PitchSlot ps;
            ps.prepare (fs, 256);
            std::vector<float> shifts;
            std::vector<float> blk (256);
            const int mask = cb::tuneScaleMask (5, 1);
            for (size_t pos = 0; pos + 256 <= take.size(); pos += 256)
            {
                std::copy (take.begin() + (long) pos, take.begin() + (long) pos + 256, blk.begin());
                float* chs[1] = { blk.data() };
                ps.process (chs, 1, 256, true, mask, 0.0f, 0.0f, refMode, manual);
                if ((float) pos / fs > 3.0f && ps.getDetectedMidiNote() > 0.0f) shifts.push_back (std::abs (ps.getShiftSemitones()));
            }
            refOut = ps.getReferenceCents();
            std::sort (shifts.begin(), shifts.end());
            return shifts.empty() ? 99.0f : shifts[shifts.size() / 2] * 100.0f;
        };
        float refA = 0, ref0 = 0, refM = 0;
        const float autoShift = run (1, 0.0f, refA), a440Shift = run (0, 0.0f, ref0), manShift = run (2, 46.0f, refM);
        std::cout << "Tune REF on a +46 ct take: AUTO ref " << refA << " ct, median |shift| " << autoShift
                  << " ct;  MANUAL +46: " << manShift << " ct;  A440: " << a440Shift << " ct" << std::endl;
        CHECK (std::abs (refA - 46.0f) < 6.0f, "Tune REF auto: reference estimate off");
        CHECK (autoShift < 12.0f, "Tune REF auto: consistent singer is being shifted");
        CHECK (manShift < 12.0f, "Tune REF manual: +46 ct take is being shifted");
        CHECK (a440Shift > 30.0f, "Tune REF A440: sanity - should pull the take to A440");

        // a take that is only ~13 ct sharp must stay on A440 even in AUTO (not become a new reference)
        {
            std::vector<float> take13;
            float ph = 0.0f;
            for (int m : melody)
            {
                const int len = (int) (0.40f * fs);
                for (int i = 0; i < len; ++i)
                {
                    const float t = (float) i / fs;
                    const float f0 = 440.0f * std::pow (2.0f, ((float) (m - 12) - 69.0f + 13.0f * 0.01f) / 12.0f);
                    ph += 2.0f * juce::MathConstants<float>::pi * f0 / fs;
                    if (ph > 6.2831853f) ph -= 6.2831853f;
                    float v = 0.0f;
                    for (int h = 1; h <= 5; ++h) v += 0.25f / (float) h * std::sin (ph * (float) h);
                    take13.push_back (v * std::min (1.0f, std::min (t, 0.40f - t) / 0.015f));
                }
            }
            cb::dsp::PitchSlot psA, psB;
            psA.prepare (fs, 256); psB.prepare (fs, 256);
            std::vector<float> shA, shB;
            std::vector<float> blk (256);
            const int mask13 = cb::tuneScaleMask (5, 1);
            auto run13 = [&] (cb::dsp::PitchSlot& ps, int mode, std::vector<float>& sh)
            {
                for (size_t pos = 0; pos + 256 <= take13.size(); pos += 256)
                {
                    std::copy (take13.begin() + (long) pos, take13.begin() + (long) pos + 256, blk.begin());
                    float* chs[1] = { blk.data() };
                    ps.process (chs, 1, 256, true, mask13, 0.0f, 0.0f, mode, 0.0f);
                    if ((float) pos / fs > 2.0f && ps.getDetectedMidiNote() > 0.0f) sh.push_back (std::abs (ps.getShiftSemitones()) * 100.0f);
                }
            };
            run13 (psA, 0, shA); run13 (psB, 1, shB);
            auto med = [] (std::vector<float> v) { if (v.empty()) return 99.0f; std::sort (v.begin(), v.end()); return v[v.size() / 2]; };
            std::cout << "Tune REF on a +13 ct take: AUTO ref " << psB.getReferenceCents() << " ct (grid in use), median |shift| AUTO "
                      << med (shB) << " ct, A440 " << med (shA) << " ct" << std::endl;
            CHECK (std::abs (psB.getReferenceCents()) < 8.0f, "Tune REF auto absorbed a 13 ct singer offset");
            CHECK (med (shA) > 8.0f && med (shB) > 8.0f, "Tune REF: 13 ct take was not pulled toward A440");
        }
    }

    // 5f) SPACE low-cut: the reverb return is high-passed by the control
    {
        const float fs = 48000.0f;
        auto wetRms = [fs] (float hz, float lowCut)
        {
            cb::dsp::Space sp;
            sp.prepare (fs);
            const int n = 512;
            std::vector<float> inL (n), outL (n), outR (n), key (n, 0.0f);
            double e = 0.0; int cnt = 0;
            for (int b = 0; b < 200; ++b)
            {
                for (int i = 0; i < n; ++i) inL[(size_t) i] = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * hz * (float) (b * n + i) / fs);
                std::fill (outL.begin(), outL.end(), 0.0f);
                std::fill (outR.begin(), outR.end(), 0.0f);
                const float* in[2] = { inL.data(), inL.data() };
                float* out[2] = { outL.data(), outR.data() };
                sp.process (in, 2, n, key.data(), out, 0.6f, 0, 2.0f, 10.0f, 0.3f, 0.0f, lowCut);
                if (b > 60) for (int i = 0; i < n; ++i) { e += outL[(size_t) i] * outL[(size_t) i]; ++cnt; }
            }
            return std::sqrt (e / cnt);
        };
        const float a80 = (float) juce::Decibels::gainToDecibels (wetRms (80.0f, 20.0f) / wetRms (80.0f, 400.0f));
        const float a2k = (float) juce::Decibels::gainToDecibels (wetRms (2000.0f, 20.0f) / wetRms (2000.0f, 400.0f));
        const float a80b = (float) juce::Decibels::gainToDecibels (wetRms (80.0f, 20.0f) / wetRms (80.0f, 160.0f));
        std::cout << "Space low-cut: 80 Hz return -" << a80 << " dB at 400 Hz cut (-" << a80b << " dB at 160 Hz), 2 kHz -" << a2k << " dB" << std::endl;
        CHECK (a80 > 18.0f, "Space low-cut: 80 Hz not attenuated enough at 400 Hz setting");
        CHECK (a80b > 4.0f, "Space low-cut: 160 Hz setting has no effect at 80 Hz");
        CHECK (a2k < 1.5f, "Space low-cut: cuts the mids");
    }

    // 5g) TRACK (low-latency) mode: reported latency, dry alignment, click-free
    //     switching, and the short-window TUNE still lands on pitch
    {
        auto dryImpulse = [] (VocalEraProcessor& p)
        {
            setParam (p, cb::pid::mix, 0.0f);
            for (int i = 0; i < 10; ++i) { juce::AudioBuffer<float> z (2, 256); z.clear(); juce::MidiBuffer m; p.processBlock (z, m); }
            int where = -1;
            for (int b = 0; b < 8 && where < 0; ++b)
            {
                juce::AudioBuffer<float> buf (2, 256); buf.clear();
                if (b == 0) { buf.setSample (0, 10, 1.0f); buf.setSample (1, 10, 1.0f); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) if (std::abs (buf.getSample (0, i)) > 0.5f) { where = b * 256 + i; break; }
            }
            return where - 10;
        };
        VocalEraProcessor pm, pt;
        pm.prepareToPlay (48000.0, 256);
        setParam (pt, cb::pid::trackMode, 1.0f);
        pt.prepareToPlay (48000.0, 256);
        const int latM = pm.getLatencySamples(), latT = pt.getLatencySamples();
        const int dM = dryImpulse (pm), dT = dryImpulse (pt);
        std::cout << "TRACK mode @48k: MIX latency " << latM << " smp (" << latM / 48.0 << " ms), TRACK " << latT
                  << " smp (" << latT / 48.0 << " ms); dry impulse MIX " << dM << ", TRACK " << dT << std::endl;
        CHECK (latT < 240, "TRACK: latency not under 5 ms");
        CHECK (dM == latM && dT == latT, "TRACK: dry path not aligned to the reported latency");

        // live switch: latency follows, no big steps in the output
        VocalEraProcessor ps;
        ps.prepareToPlay (48000.0, 256);
        ps.loadEra (2);
        setParam (ps, cb::pid::tuneOn, 1.0f);
        float maxStep = 0.0f, prev = 0.0f; bool finite = true;
        for (int b = 0; b < 400; ++b)
        {
            if (b == 150) setParam (ps, cb::pid::trackMode, 1.0f);
            if (b == 300) setParam (ps, cb::pid::trackMode, 0.0f);
            juce::AudioBuffer<float> buf (2, 256);
            for (int i = 0; i < 256; ++i)
            {
                const float t = (float) (b * 256 + i) / 48000.0f;
                const float v = 0.2f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * t);
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            juce::MidiBuffer m; ps.processBlock (buf, m);
            for (int i = 0; i < 256; ++i) { const float v = buf.getSample (0, i); finite &= std::isfinite (v); if (b > 20) maxStep = std::max (maxStep, std::abs (v - prev)); prev = v; }
            if (b == 200) CHECK (ps.getLatencySamples() == latT, "TRACK: live switch did not report the low latency");
        }
        CHECK (ps.getLatencySamples() == latM, "TRACK: switching back did not restore the MIX latency");
        std::cout << "TRACK live switch: max sample step " << maxStep << std::endl;
        CHECK (finite && maxStep < 0.12f, "TRACK: switching clicks");

        // short-window TUNE accuracy (incl. a low male note -> single-period grains)
        auto zc = [] (const std::vector<float>& y, int from, float fs)
        {
            double first = -1, last = 0; int count = 0;
            for (size_t i = (size_t) from + 1; i < y.size(); ++i)
                if (y[i - 1] < 0.0f && y[i] >= 0.0f)
                {
                    const double t = (double) (i - 1) + y[i - 1] / (double) (y[i - 1] - y[i]);
                    if (first < 0) first = t; else ++count;
                    last = t;
                }
            return count > 0 ? (float) (fs * count / (last - first)) : 0.0f;
        };
        for (auto [inHz, target] : { std::pair { 445.0f, 440.0f }, std::pair { 111.5f, 110.0f } })
            for (bool low : { false, true })
            {
                cb::dsp::PitchSlot slot;
                slot.setLowLatency (low);
                slot.prepare (48000.0, 256);
                std::vector<float> y, blk (256);
                float mstep = 0.0f, pv = 0.0f;
                for (int b = 0; b < 600; ++b)
                {
                    for (int i = 0; i < 256; ++i)
                    {
                        const float t = (float) (b * 256 + i) / 48000.0f;
                        blk[(size_t) i] = 0.4f * std::sin (2.0f * juce::MathConstants<float>::pi * inHz * t)
                                        + 0.15f * std::sin (2.0f * juce::MathConstants<float>::pi * 2.0f * inHz * t);
                    }
                    float* chs[1] = { blk.data() };
                    slot.process (chs, 1, 256, true, 0xFFF, 0.0f, 0.0f);
                    for (float v : blk) { y.push_back (v); if (b > 100) mstep = std::max (mstep, std::abs (v - pv)); pv = v; }
                }
                const float f = zc (y, (int) (1.5f * 48000.0f), 48000.0f);
                const float errC = 1200.0f * std::log2 (f / target);
                std::cout << "Tune " << (low ? "TRACK" : "MIX  ") << " " << inHz << " Hz -> " << f << " Hz (" << errC
                          << " ct from " << target << "), max step " << mstep << std::endl;
                CHECK (std::abs (errC) < 6.0f, "Tune " << (low ? "TRACK" : "MIX") << " not landing on pitch at " << inHz << " Hz");
                CHECK (mstep < 0.12f, "Tune output discontinuities");
            }
    }

    // 5h) Auto-duck on the echo + reverb returns, keyed from the dry vocal:
    //     wet level while singing vs in the gaps, and the RELEASE control
    {
        const float fs = 48000.0f;
        // 1.2 s phrase, 1.2 s gap, x4; harmonic "vowel" with a little vibrato
        std::vector<float> in;
        float ph = 0.0f;
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < (int) (2.4f * fs); ++i)
            {
                const float t = (float) i / fs;
                const bool sing = t < 1.2f;
                const float f0 = 196.0f * (1.0f + 0.004f * std::sin (2.0f * juce::MathConstants<float>::pi * 5.0f * t));
                ph += 2.0f * juce::MathConstants<float>::pi * f0 / fs;
                if (ph > 6.2831853f) ph -= 6.2831853f;
                float v = 0.0f;
                for (int h = 1; h <= 8; ++h) v += 0.2f / (float) h * std::sin (ph * (float) h);
                const float env = sing ? std::min (1.0f, std::min (t, 1.2f - t) / 0.02f) : 0.0f;
                in.push_back (v * env);
            }
        auto render = [&] (float space, float echo, float duck, float relMs)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::space, space }, std::pair { cb::pid::echo, echo }, std::pair { cb::pid::spaceDuck, duck },
                                  std::pair { cb::pid::echoDuck, duck }, std::pair { cb::pid::duckRelease, relMs }, std::pair { cb::pid::width, 0.0f },
                                  std::pair { cb::pid::ride, 0.0f } })
                setParam (p, id, v);
            std::vector<float> out;
            for (size_t pos = 0; pos + 256 <= in.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, in[pos + (size_t) i]); buf.setSample (1, i, in[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) out.push_back (buf.getSample (0, i));
            }
            return out;
        };
        const auto dry = render (0.0f, 0.0f, 0.0f, 250.0f);
        const int lat = 774;
        auto wetDb = [&] (const std::vector<float>& y, float from, float to) // average over phrases 2-4
        {
            double e = 0.0; long cnt = 0;
            for (int k = 1; k < 4; ++k)
                for (int i = (int) ((2.4f * k + from) * fs); i < (int) ((2.4f * k + to) * fs); ++i)
                {
                    const size_t j = (size_t) (i + lat);
                    if (j >= y.size()) break;
                    const double w = y[j] - dry[j];
                    e += w * w; ++cnt;
                }
            return (float) juce::Decibels::gainToDecibels (std::sqrt (e / std::max (1L, cnt)), -120.0);
        };
        const auto w0 = render (40.0f, 30.0f, 0.0f, 250.0f), w35 = render (40.0f, 30.0f, 35.0f, 250.0f);
        const auto w35fast = render (40.0f, 30.0f, 35.0f, 80.0f), w35slow = render (40.0f, 30.0f, 35.0f, 1200.0f);
        const float sing0 = wetDb (w0, 0.3f, 1.15f), sing35 = wetDb (w35, 0.3f, 1.15f);
        const float gap0 = wetDb (w0, 1.3f, 1.8f), gap35 = wetDb (w35, 1.3f, 1.8f);
        const float earlyFast = wetDb (w35fast, 1.25f, 1.45f), earlySlow = wetDb (w35slow, 1.25f, 1.45f), early0 = wetDb (w0, 1.25f, 1.45f);
        std::cout << "Auto-duck 35%: wet while singing " << sing35 - sing0 << " dB vs no duck; in gaps " << gap35 - gap0
                  << " dB; first 200 ms of the gap: release 80 ms " << earlyFast - early0 << " dB, 1200 ms " << earlySlow - early0 << " dB" << std::endl;
        CHECK (sing35 - sing0 < -4.0f, "Auto-duck: wet not dipping while singing");
        CHECK (gap35 - gap0 > -2.5f, "Auto-duck: wet not blooming back in the gaps");
        CHECK (earlySlow < earlyFast - 2.0f, "Auto-duck: RELEASE has no audible effect");
    }

    // 5i) ANALYZE ("Make my vocal sound good"): gain staging makes quiet and
    //     hot takes land at the same level, sibilant takes get more TAME, the
    //     key is found, and UNDO restores everything
    {
        const float fs = 48000.0f;
        auto makeTake = [fs] (float levelDb, float sibAmount, float cents)
        {
            juce::Random r (5);
            std::vector<float> y;
            const int melody[] = { 65, 68, 72, 70, 67, 65, 63, 65, 68, 67, 65, 72, 70, 68 };
            float ph = 0.0f, hpPrev = 0.0f;
            const float g = juce::Decibels::decibelsToGain (levelDb) * 2.0f;
            for (int rep = 0; rep < 2; ++rep)
                for (int m : melody)
                {
                    const int len = (int) (0.42f * fs);
                    for (int i = 0; i < len; ++i)
                    {
                        const float t = (float) i / fs;
                        const float f0 = 440.0f * std::pow (2.0f, ((float) (m - 12) - 69.0f + cents * 0.01f) / 12.0f);
                        ph += 2.0f * juce::MathConstants<float>::pi * f0 / fs;
                        if (ph > 6.2831853f) ph -= 6.2831853f;
                        float v = 0.0f;
                        for (int h = 1; h <= 10; ++h) v += 0.3f / (float) h * std::sin (ph * (float) h);
                        float env = std::min (1.0f, std::min (t, 0.42f - t) / 0.02f);
                        // an "S" at the start of every other note: high-passed noise
                        if (t < 0.08f && (m % 2) == 1) { const float n = r.nextFloat() * 2.0f - 1.0f; const float hp = n - hpPrev; hpPrev = n; v = v * 0.2f + sibAmount * hp; env = 1.0f; }
                        y.push_back (g * v * env);
                    }
                    for (int i = 0; i < (int) (0.08f * fs); ++i) y.push_back (0.0f);
                }
            return y;
        };
        auto analyseTake = [fs] (VocalEraProcessor& p, const std::vector<float>& take)
        {
            p.startAnalyze();
            for (size_t pos = 0; pos + 256 <= take.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, take[pos + (size_t) i]); buf.setSample (1, i, take[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
            }
            return p.finishAnalyze();
        };
        auto outRms = [] (VocalEraProcessor& p, const std::vector<float>& take)
        {
            double e = 0.0; long n = 0;
            for (size_t pos = 0; pos + 256 <= take.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, take[pos + (size_t) i]); buf.setSample (1, i, take[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                if (pos > 48000) for (int i = 0; i < 256; ++i) { const double v = buf.getSample (0, i); e += v * v; ++n; }
            }
            return (float) juce::Decibels::gainToDecibels (std::sqrt (e / std::max (1L, n)));
        };
        auto param = [] (VocalEraProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
        struct R { float trim, tame, out, outBefore; juce::String key; };
        auto run = [&] (float levelDb, float sib, float cents)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            setParam (p, cb::pid::echo, 0.0f); setParam (p, cb::pid::space, 0.0f);
            const auto take = makeTake (levelDb, sib, cents);
            const float before = outRms (p, take);
            const auto& st = analyseTake (p, take);
            R r { param (p, cb::pid::inTrim), param (p, cb::pid::tame), outRms (p, take), before, {} };
            if (st.key.ok) r.key = cb::dsp::KeyDetector::name (st.key.candidates[0], true);
            std::cout << "Analyze take @" << levelDb << " dBFS (S " << sib << ", " << cents << " ct): trim " << r.trim << " dB, tame "
                      << r.tame << "%, key " << r.key << ", REF mode " << param (p, cb::pid::tuneRefMode) << ", output "
                      << r.outBefore << " -> " << r.out << " dBFS  [" << p.analyzeSummary() << "]" << std::endl;
            CHECK (st.ok, "Analyze: no result");
            CHECK (p.canUndoAnalyze(), "Analyze: no undo point");
            p.undoAnalyze();
            CHECK (std::abs (param (p, cb::pid::inTrim) - 0.0f) < 0.01f, "Analyze: UNDO did not restore INPUT");
            return r;
        };
        const R quiet = run (-38.0f, 0.4f, 0.0f), hot = run (-10.0f, 0.4f, 0.0f), sibilant = run (-22.0f, 1.6f, 0.0f), dull = run (-22.0f, 0.05f, 0.0f);
        const R detuned = run (-22.0f, 0.4f, 46.0f);
        std::cout << "Analyze gain staging: output spread " << std::abs (quiet.outBefore - hot.outBefore) << " dB before -> "
                  << std::abs (quiet.out - hot.out) << " dB after" << std::endl;
        CHECK (std::abs (quiet.out - hot.out) < 2.0f, "Analyze: quiet and hot takes do not end up at a similar level");
        CHECK (quiet.trim > hot.trim + 20.0f, "Analyze: gain staging does not compensate the level difference");
        CHECK (sibilant.tame > dull.tame + 15.0f, "Analyze: sibilant take not given more TAME");
        CHECK (quiet.key.contains ("F MIN") || quiet.key.contains ("AB MAJ") || quiet.key.contains ("Ab MAJ"), "Analyze: key not found");
        juce::ignoreUnused (detuned);
    }

    // 5j) Starter presets + EASY macros: everything loads, stays finite and
    //     bounded; CLEAN up reduces the sibilant band; TUNE macro engages tune
    {
        VocalEraProcessor p;
        p.prepareToPlay (48000.0, 256);
        for (int i = 0; i < cb::getNumStarterPresets(); ++i)
        {
            p.loadStarterPreset (i);
            bool finite;
            const float pk = runNoise (p, 2, 256, 120, rng, finite);
            CHECK (finite && pk < 8.0f, "Preset " << cb::getStarterPreset (i).name << " problem, peak " << pk);
            CHECK (p.getCurrentPreset() == i, "Preset index not tracked");
        }
        std::cout << "Starter presets: " << cb::getNumStarterPresets() << " loaded and run" << std::endl;
        auto hfRatio = [&] (float clean)
        {
            VocalEraProcessor q;
            q.prepareToPlay (48000.0, 256);
            q.loadEra (2);
            setParam (q, cb::pid::echo, 0.0f); setParam (q, cb::pid::space, 0.0f); setParam (q, cb::pid::width, 0.0f);
            setParam (q, cb::pid::drive, 0.0f); setParam (q, cb::pid::air, 0.0f); // keep generated HF out of the measurement
            setParam (q, cb::pid::easyClean, clean);
            juce::Random r (9);
            cb::dsp::Biquad hp; hp.set (cb::dsp::FType::HighPass, 48000.0, 5000.0, 0.7);
            double eh = 0.0, ea = 0.0;
            for (int b = 0; b < 400; ++b)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i)
                {
                    const float t = (float) (b * 256 + i) / 48000.0f;
                    float v = 0.25f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * t) + 0.08f * std::sin (2.0f * juce::MathConstants<float>::pi * 660.0f * t);
                    if ((b / 25) % 3 == 0) v += 0.15f * (r.nextFloat() * 2.0f - 1.0f);
                    buf.setSample (0, i, v); buf.setSample (1, i, v);
                }
                juce::MidiBuffer m; q.processBlock (buf, m);
                if (b > 40) for (int i = 0; i < 256; ++i) { const float v = buf.getSample (0, i); const float h = hp.process (v, 0); eh += h * h; ea += v * v; }
            }
            return (float) (10.0 * std::log10 (eh / ea));
        };
        const float h50 = hfRatio (0.0f), h100 = hfRatio (100.0f); // full CLEAN sweep
        std::cout << "EASY CLEAN 0 -> 100: >5 kHz share " << h50 << " -> " << h100 << " dB" << std::endl;
        CHECK (h100 < h50 - 2.0f, "EASY CLEAN does not reduce the sibilant band");
        setParam (p, cb::pid::easyTune, 60.0f);
        setParam (p, cb::pid::easyClean, 100.0f); setParam (p, cb::pid::easyWarm, 0.0f); setParam (p, cb::pid::easyBig, 100.0f); setParam (p, cb::pid::easySpace, 100.0f);
        bool finite;
        const float pk = runNoise (p, 2, 256, 200, rng, finite);
        CHECK (finite && pk < 8.0f, "EASY macro extremes problem");
    }

    // 5k) TAME v2 (sibilance-tracking de-esser): S events reduced, vowels
    //     (body) nearly untouched; S-protect keeps S out of the reverb send
    {
        const float fs = 48000.0f;
        juce::Random r (11);
        std::vector<float> take; std::vector<char> isS;
        float ph = 0.0f, prevN = 0.0f;
        for (int k = 0; k < 16; ++k)
        {
            for (int i = 0; i < (int) (0.09f * fs); ++i) // "S": bright noise burst
            {
                const float nz = r.nextFloat() * 2.0f - 1.0f;
                const float hp = nz - prevN; prevN = nz;
                const float t = (float) i / (0.09f * fs);
                take.push_back (0.12f * hp * std::sin (juce::MathConstants<float>::pi * t)); isS.push_back (1);
            }
            const float f0 = 180.0f + 20.0f * (float) (k % 5);
            for (int i = 0; i < (int) (0.40f * fs); ++i) // vowel with bright harmonics
            {
                const float t = (float) i / fs;
                ph += 2.0f * juce::MathConstants<float>::pi * f0 / fs;
                if (ph > 6.2831853f) ph -= 6.2831853f;
                float v = 0.0f;
                for (int h = 1; h <= 30; ++h) v += 0.22f / (float) h * std::sin (ph * (float) h);
                take.push_back (v * std::min (1.0f, std::min (t, 0.4f - t) / 0.02f)); isS.push_back (0);
            }
        }
        auto render = [&] (float tame, bool sprot, float space)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::tame, tame }, std::pair { cb::pid::echo, 0.0f }, std::pair { cb::pid::space, space },
                                  std::pair { cb::pid::width, 0.0f }, std::pair { cb::pid::ride, 0.0f }, std::pair { cb::pid::smoothRes, 0.0f },
                                  std::pair { cb::pid::sProtect, sprot ? 1.0f : 0.0f }, std::pair { cb::pid::spaceDuck, 0.0f } })
                setParam (p, id, v);
            setParam (p, cb::pid::tuneOn, 1.0f); setParam (p, cb::pid::tuneSpeed, 0.0f); // voicing detector on, lightest tightness (~100 ms)
            std::vector<float> out;
            for (size_t pos = 0; pos + 256 <= take.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, take[pos + (size_t) i]); buf.setSample (1, i, take[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) out.push_back (buf.getSample (0, i));
            }
            return out;
        };
        const int lat = 774;
        auto measure = [&] (const std::vector<float>& y, bool sPart, bool hfOnly)
        {
            cb::dsp::Biquad hp; hp.set (cb::dsp::FType::HighPass, fs, 4000.0, 0.7);
            double e = 0.0; long n = 0;
            for (size_t i = 0; i + (size_t) lat < y.size(); ++i)
            {
                const float v = y[i + (size_t) lat];
                const float h = hp.process (v, 0);
                if (i > (size_t) fs && (isS[i] != 0) == sPart) { const float w = hfOnly ? h : v; e += (double) w * w; ++n; }
            }
            return (float) (10.0 * std::log10 (e / std::max (1L, n) + 1e-20));
        };
        const auto off = render (0.0f, true, 0.0f);
        for (float amt : { 30.0f, 60.0f, 100.0f })
        {
            const auto on = render (amt, true, 0.0f);
            const float sRed = measure (off, true, true) - measure (on, true, true);
            const float body = measure (on, false, false) - measure (off, false, false);
            const float bodyHf = measure (on, false, true) - measure (off, false, true);
            std::cout << "TAME v2 @" << amt << "%: S band (4 kHz+) reduced " << sRed << " dB; vowel body level change " << body
                      << " dB (vowel >4 kHz " << bodyHf << " dB)" << std::endl;
            CHECK (sRed > (amt > 90.0f ? 6.0f : amt > 50.0f ? 5.0f : 2.0f), "TAME v2: sibilance not reduced enough");
            CHECK (std::abs (body) < 0.5f, "TAME v2: vowel body level changed");
            CHECK (bodyHf > -2.0f, "TAME v2: dulls the vowels");
        }
        // S-protect: reverb wet energy during S, protect on vs off (TAME off so only the send changes)
        const auto dryNoFx = render (0.0f, false, 0.0f), wetP = render (0.0f, true, 60.0f), wetN = render (0.0f, false, 60.0f);
        auto wetS = [&] (const std::vector<float>& y)
        {
            // high band of the effect return during each S and 120 ms after it
            cb::dsp::Biquad hp; hp.set (cb::dsp::FType::HighPass, fs, 4000.0, 0.7);
            double e = 0.0; long n = 0; int since = 1 << 20;
            for (size_t i = (size_t) fs; i + (size_t) lat < y.size(); ++i)
            {
                since = isS[i] ? 0 : since + 1;
                const float w = hp.process (y[i + (size_t) lat] - dryNoFx[i + (size_t) lat], 0);
                if (since < (int) (0.12f * fs)) { e += (double) w * w; ++n; }
            }
            return (float) (10.0 * std::log10 (e / std::max (1L, n) + 1e-20));
        };
        std::cout << "S-protect: reverb return during S " << wetS (wetP) - wetS (wetN) << " dB vs off" << std::endl;
        CHECK (wetS (wetP) < wetS (wetN) - 1.0f, "S-protect has no effect");
    }

    // 5l) SMART TUNE / AUTO-FIX + FIX MY TUNE on a detuned synthetic vocal
    {
        const float fs = 48000.0f;
        float meanOff = 0.0f;
        auto makeTake = [&] (bool withE, unsigned seed)
        {
            // G minor line, each note randomly +/-35 ct, 5.5 Hz vibrato, 60 ms slides,
            // breathy gaps, the whole singer +46 ct sharp of A440 (clearly off concert pitch)
            juce::Random r ((juce::int64) seed);
            const int gm[] = { 67, 70, 72, 74, 72, 70, 67, 65, 67, 74, 75, 74, 72, 70, 69, 67 };
            std::vector<float> x;
            float ph = 0.0f, cur = 67.0f;
            meanOff = 0.0f;
            for (int k = 0; k < 16; ++k)
            {
                int note = gm[k];
                if (withE && (k % 3 == 1)) note = 64; // E natural: not in G minor
                const float target = (float) note + 0.46f + (r.nextFloat() * 2.0f - 1.0f) * 0.35f;
                const int len = (int) (0.65f * fs), gap = (int) (0.10f * fs);
                for (int i = 0; i < len; ++i)
                {
                    const float t = (float) i / fs;
                    const float glide = std::min (1.0f, t / 0.06f);
                    const float m = cur + (target - cur) * glide + 0.20f * std::sin (2.0f * juce::MathConstants<float>::pi * 5.5f * t) * std::min (1.0f, t / 0.25f);
                    ph += 2.0f * juce::MathConstants<float>::pi * 440.0f * std::exp2 ((m - 69.0f) / 12.0f) / fs;
                    if (ph > 6.2831853f) ph -= 6.2831853f;
                    float v = 0.0f;
                    for (int h = 1; h <= 18; ++h) v += (0.3f / (float) h) * std::sin (ph * (float) h);
                    const float env = std::min (1.0f, std::min (t, 0.65f - t) / 0.02f);
                    x.push_back (0.5f * v * env);
                }
                cur = target;
                meanOff += (target - (float) note) * 100.0f / 16.0f;
                for (int i = 0; i < gap; ++i) x.push_back (0.01f * (r.nextFloat() * 2.0f - 1.0f)); // breath
            }
            return x;
        };
        // judge: pitch-track the OUTPUT and measure held-note distance from the
        // true grid (G minor on the singer's +46 ct reference) - independent of the plugin's own grid
        std::vector<float> outMono;
        auto judge = [&] (float refCents)
        {
            cb::dsp::SmartTune ev; ev.prepare (12000.0f);
            std::vector<float> d;
            for (size_t i = 0; i + 4 <= outMono.size(); i += 4) d.push_back (0.25f * (outMono[i] + outMono[i + 1] + outMono[i + 2] + outMono[i + 3]));
            const auto pt = ev.trackPitch (d.data(), (int) d.size());
            const int mask = cb::tuneScaleMask (7, 1);
            std::vector<float> err;
            for (size_t i = 8; i < pt.size(); ++i)
            {
                float lo = 1e9f, hi = -1e9f; bool ok = true;
                for (int k = 0; k < 8; ++k) { const float v = pt[i - (size_t) k]; if (v <= 0.0f) { ok = false; break; } lo = std::min (lo, v); hi = std::max (hi, v); }
                if (! ok || hi - lo > 0.45f) continue;
                const float r = pt[i] - refCents * 0.01f;
                float best = 9.0f;
                for (int m = (int) r - 7; m <= (int) r + 7; ++m) if ((mask >> (((m % 12) + 12) % 12)) & 1) best = std::min (best, std::abs (r - (float) m));
                err.push_back (best * 100.0f);
            }
            if (err.empty()) return 99.0f;
            std::nth_element (err.begin(), err.begin() + (long) err.size() / 2, err.end());
            return err[err.size() / 2];
        };
        auto play = [&] (VocalEraProcessor& p, const std::vector<float>& x)
        {
            outMono.clear();
            int b = 0;
            for (size_t pos = 0; pos + 256 <= x.size(); pos += 256, ++b)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, x[pos + (size_t) i]); buf.setSample (1, i, x[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) outMono.push_back (buf.getSample (0, i));
                if (b % 4 == 0) p.smartTuneTick(); // ~20 Hz of audio time (the plugin uses a 20 Hz timer)
            }
        };
        auto setup = [&] (VocalEraProcessor& p, int key, int scale, float speed, float human, float ref, float fix)
        {
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::echo, 0.0f }, std::pair { cb::pid::space, 0.0f }, std::pair { cb::pid::width, 0.0f },
                                  std::pair { cb::pid::tuneOn, 1.0f }, std::pair { cb::pid::tuneKey, (float) key }, std::pair { cb::pid::tuneScale, (float) scale },
                                  std::pair { cb::pid::tuneSpeed, speed }, std::pair { cb::pid::tuneHumanize, human }, std::pair { cb::pid::tuneRefMode, ref },
                                  std::pair { cb::pid::tuneAutoFix, fix } })
                setParam (p, id, v);
            p.setTuneNoteMask (cb::tuneScaleMask (key, scale));
            p.prepareToPlay (fs, 256);
        };
        auto show = [&] (const char* tag, const VocalEraProcessor& p)
        {
            const auto& st = p.getSmartTune().getStats();
            const auto& a = p.getSmartTune().getAssist();
            std::cout << "SMART TUNE " << tag << ": held-note error in " << st.inputCents << " ct -> out " << st.residualCents
                      << " ct; warble " << st.warbleCents << " ct; steps " << st.stepsPerSec << "/s; flips " << st.flipsPerSec
                      << "/s; wrong-degree " << st.wrongDegPct << "%; breaths shifted " << st.breathShiftPct << "% | assist speed "
                      << a.speedTrim << " human " << a.humanTrim << " hyst " << a.hysteresis << " glide " << a.transMs << " ms breath "
                      << (int) a.breathGuard << " extra 0x" << juce::String::toHexString (a.extraMask) << std::endl;
            return st;
        };
        const auto takeE = makeTake (true, 5);
        const auto take = makeTake (false, 3);
        const float trueRef = meanOff;
        { outMono = take; std::cout << "SMART TUNE take: singer reference +" << trueRef << " ct; input held-note error vs true grid " << judge (trueRef) << " ct" << std::endl; }

        // hard snap, AUTO-FIX off vs on (two passes so it has time to settle)
        VocalEraProcessor a; setup (a, 7, 1, 100.0f, 0.0f, 1.0f, 0.0f); play (a, take); play (a, take);
        const auto sOff = show ("hard, AUTO-FIX off", a);
        std::cout << "  judged vs true grid: " << judge (trueRef) << " ct" << std::endl;
        VocalEraProcessor b; setup (b, 7, 1, 100.0f, 0.0f, 1.0f, 1.0f); play (b, take); play (b, take);
        const auto sOn = show ("hard, AUTO-FIX on ", b);
        CHECK (sOff.residualCents < 12.0f, "SMART TUNE: hard tune residual too high " << sOff.residualCents);
        CHECK (sOn.residualCents < sOff.residualCents + 6.0f, "AUTO-FIX made the tuning much worse");
        CHECK (sOn.breathShiftPct <= sOff.breathShiftPct + 0.5f, "AUTO-FIX shifts more breaths");
        CHECK (sOn.stepsPerSec <= sOff.stepsPerSec + 0.2f, "AUTO-FIX adds robotic steps");

        // FIX MY TUNE from the wrong key and A440
        VocalEraProcessor c; setup (c, 0, 0, 20.0f, 30.0f, 0.0f, 0.0f);
        play (c, take);
        show ("wrong key (C maj, A440)", c);
        const float jBefore = judge (trueRef);
        c.startTuneFix();
        for (int pass = 0; pass < 3 && c.isTuneFixing(); ++pass) play (c, take);
        if (c.isTuneFixing()) c.finishTuneFix();
        const auto& fx = c.getLastTuneFix();
        std::cout << "FIX MY TUNE: " << c.tuneFixSummary() << " (ref " << fx.refCents << " ct, conf " << fx.refConf << ", vibrato " << fx.vibratoCents << " ct)" << std::endl;
        CHECK (fx.ok, "FIX MY TUNE failed");
        CHECK ((fx.key == 7 && fx.scale == 1) || (fx.key == 10 && fx.scale == 0), "FIX MY TUNE key wrong: " << fx.key << "/" << fx.scale);
        CHECK (std::abs (fx.refCents - trueRef) < 12.0f, "FIX MY TUNE reference off: " << fx.refCents << " vs " << trueRef);
        CHECK (c.apvts.getRawParameterValue (cb::pid::tuneRefMode)->load() > 0.5f, "FIX MY TUNE did not switch REF to AUTO");
        c.prepareToPlay (fs, 256);
        play (c, take); play (c, take);
        show ("after FIX MY TUNE", c);
        const float jAfter = judge (trueRef);
        std::cout << "FIX MY TUNE: output held-note error vs the true grid " << jBefore << " ct before -> " << jAfter << " ct after" << std::endl;
        CHECK (jAfter < jBefore - 10.0f, "FIX MY TUNE did not improve tuning");
        c.undoTuneFix();
        CHECK (c.apvts.getRawParameterValue (cb::pid::tuneKey)->load() < 0.5f, "FIX MY TUNE undo failed");

        // a singer who means a note outside the scale (E natural in G minor)
        VocalEraProcessor d; setup (d, 7, 1, 0.0f, 0.0f, 1.0f, 1.0f); play (d, takeE); play (d, takeE);
        show ("E naturals in G minor", d);
        CHECK ((d.getSmartTune().getAssist().extraMask >> 4) & 1, "AUTO-FIX did not keep the sung E");

        // real-time: the tap is idle while TUNE is off
        VocalEraProcessor e; setup (e, 7, 1, 25.0f, 20.0f, 0.0f, 1.0f); setParam (e, cb::pid::tuneOn, 0.0f);
        play (e, take);
        const auto w0 = e.getSmartTune().getStats().voicedSec;
        CHECK (w0 == 0.0f, "SMART TUNE monitor ran with TUNE off");
    }

    // 5m) FINAL true-peak limiter: inter-sample overs caught, transparent below the ceiling
    {
        const float fs = 48000.0f;
        cb::dsp::TruePeakLimiter meter; meter.prepare (fs);
        auto run = [&] (float gainDb, bool on, float ceiling, std::vector<float>& inOut)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::bypass, 1.0f }, std::pair { cb::pid::limitOn, on ? 1.0f : 0.0f },
                                  std::pair { cb::pid::limitCeiling, ceiling }, std::pair { cb::pid::output, gainDb } })
                setParam (p, id, v);
            // bypassed chain = pure delay; switch bypass off so only Output gain + limiter act
            setParam (p, cb::pid::bypass, 0.0f);
            for (auto* id : { cb::pid::mix }) setParam (p, id, 0.0f); // MIX 0: dry only -> limiter sees dry * output gain
            std::vector<float> out;
            for (size_t pos = 0; pos + 256 <= inOut.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, inOut[pos + (size_t) i]); buf.setSample (1, i, inOut[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) out.push_back (buf.getSample (0, i));
            }
            return std::pair { out, p.getLatencySamples() };
        };
        // fs/4 sine at 45 deg phase: samples at 0.707 of the true peak (classic inter-sample over)
        std::vector<float> x;
        for (int i = 0; i < (int) fs * 2; ++i)
        {
            const float env = (i / 4800) % 2 == 0 ? 1.0f : 0.25f; // bursts
            x.push_back (0.9f * env * std::sin (juce::MathConstants<float>::pi * 0.5f * (float) i + 0.785398f));
        }
        auto [hot, lat] = run (6.0f, true, -1.0f, x);
        auto [hotOff, lat2] = run (6.0f, false, -1.0f, x);
        juce::ignoreUnused (lat2);
        const float tpOn = juce::Decibels::gainToDecibels (meter.truePeak (hot.data() + 4800, (int) hot.size() - 4800));
        const float tpOff = juce::Decibels::gainToDecibels (meter.truePeak (hotOff.data() + 4800, (int) hotOff.size() - 4800));
        float spOff = 0.0f; for (size_t i = 4800; i < hotOff.size(); ++i) spOff = std::max (spOff, std::abs (hotOff[i]));
        std::cout << "LIMITER: +6 dB fs/4 bursts: true peak " << tpOff << " dBTP (sample peak " << juce::Decibels::gainToDecibels (spOff)
                  << " dBFS) off -> " << tpOn << " dBTP on (ceiling -1); latency " << lat << " samples" << std::endl;
        CHECK (tpOn < -0.85f, "LIMITER: true peak over the ceiling " << tpOn);
        // transparency: quiet program unchanged (null vs limiter off)
        std::vector<float> q;
        juce::Random r (4);
        for (int i = 0; i < (int) fs; ++i) q.push_back (0.1f * std::sin (0.05f * (float) i) + 0.02f * (r.nextFloat() - 0.5f));
        auto [qOn, l1] = run (0.0f, true, -1.0f, q);
        auto [qOff, l2] = run (0.0f, false, -1.0f, q);
        juce::ignoreUnused (l1, l2);
        float diff = 0.0f; for (size_t i = 0; i < qOn.size(); ++i) diff = std::max (diff, std::abs (qOn[i] - qOff[i]));
        std::cout << "LIMITER: below ceiling, max difference vs off " << diff << std::endl;
        CHECK (diff < 1.0e-6f, "LIMITER is not transparent below the ceiling");
    }

    // 5n) TUNE MIDI: Notes mode snaps to the held note, Scale mode uses the held notes as the scale
    {
        const float fs = 48000.0f;
        auto runMidi = [&] (int mode, std::initializer_list<int> notes)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::echo, 0.0f }, std::pair { cb::pid::space, 0.0f }, std::pair { cb::pid::width, 0.0f },
                                  std::pair { cb::pid::tuneOn, 1.0f }, std::pair { cb::pid::tuneSpeed, 100.0f }, std::pair { cb::pid::tuneHumanize, 0.0f },
                                  std::pair { cb::pid::tuneMidi, (float) mode }, std::pair { cb::pid::tuneScale, 7.0f } })
                setParam (p, id, v);
            p.setTuneNoteMask (0xFFF);
            std::vector<float> out;
            for (int b = 0; b < 500; ++b)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i)
                {
                    const float t = (float) (b * 256 + i) / fs;
                    const float v = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 445.0f * t) + 0.1f * std::sin (2.0f * juce::MathConstants<float>::pi * 890.0f * t);
                    buf.setSample (0, i, v); buf.setSample (1, i, v);
                }
                juce::MidiBuffer m;
                if (b == 10) for (int nn : notes) m.addEvent (juce::MidiMessage::noteOn (1, nn, (juce::uint8) 100), 0);
                p.processBlock (buf, m);
                if (b > 200) for (int i = 0; i < 256; i += 4) out.push_back (buf.getSample (0, i));
            }
            cb::dsp::SmartTune ev; ev.prepare (12000.0f);
            auto pt = ev.trackPitch (out.data(), (int) out.size());
            std::vector<float> v; for (float x : pt) if (x > 0.0f) v.push_back (x);
            if (v.empty()) return -1.0f;
            std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
            return v[v.size() / 2];
        };
        const float none = runMidi (2, {}), notes = runMidi (2, { 70 }), scale = runMidi (1, { 60, 64, 67 });
        std::cout << "TUNE MIDI: 445 Hz sung, chromatic: no MIDI -> MIDI " << none << "; NOTES A#4 held -> " << notes
                  << "; SCALE C-E-G held -> " << scale << std::endl;
        CHECK (std::abs (none - 69.0f) < 0.1f, "TUNE MIDI: no-MIDI case wrong");
        CHECK (std::abs (notes - 70.0f) < 0.1f, "TUNE MIDI: Notes mode did not snap to the held note");
        CHECK (std::abs (scale - 67.0f) < 0.1f, "TUNE MIDI: Scale mode did not use the held notes");
    }

    // 5o) SPACE: echo density (NED, 1.0 = noise-like) and decay of Plate / Spring / Room
    {
        const float fs = 48000.0f;
        for (int type : { 0, 1, 2 })
        {
            cb::dsp::Space sp; sp.prepare (fs);
            const int N = (int) (fs * 3.0f);
            std::vector<float> inL ((size_t) N, 0.0f), key ((size_t) N, 0.0f), oL ((size_t) N, 0.0f), oR ((size_t) N, 0.0f);
            inL[0] = 1.0f;
            for (int pos = 0; pos < N; pos += 256)
            {
                const float* in[2] = { inL.data() + pos, inL.data() + pos };
                float* out[2] = { oL.data() + pos, oR.data() + pos };
                sp.process (in, 2, std::min (256, N - pos), key.data() + pos, out, 1.0f, type, 2.0f, 0.0f, 0.3f, 0.0f, 20.0f);
            }
            auto ned = [&] (float t0, float t1)
            {
                double acc = 0.0; int nw = 0;
                const int W = (int) (0.02f * fs);
                for (int a = (int) (t0 * fs); a + W <= (int) (t1 * fs); a += W)
                {
                    double e = 0.0; for (int i = a; i < a + W; ++i) e += (double) oL[(size_t) i] * oL[(size_t) i];
                    const double sd = std::sqrt (e / W); int c = 0;
                    for (int i = a; i < a + W; ++i) c += std::abs (oL[(size_t) i]) > sd ? 1 : 0;
                    acc += (double) c / W / 0.3173; ++nw;
                }
                return (float) (acc / std::max (1, nw));
            };
            // RT60 from the energy decay curve (-5 -> -25 dB, x3)
            std::vector<double> edc ((size_t) N);
            double run = 0.0;
            for (int i = N - 1; i >= 0; --i) { run += (double) oL[(size_t) i] * oL[(size_t) i] + (double) oR[(size_t) i] * oR[(size_t) i]; edc[(size_t) i] = run; }
            int i5 = -1, i25 = -1;
            for (int i = 0; i < N; ++i)
            {
                const double db = 10.0 * std::log10 (edc[(size_t) i] / edc[0] + 1e-30);
                if (i5 < 0 && db < -5.0) i5 = i;
                if (i25 < 0 && db < -25.0) { i25 = i; break; }
            }
            const float rt60 = (i5 >= 0 && i25 > i5) ? 3.0f * (float) (i25 - i5) / fs : -1.0f;
            const float d1 = ned (0.05f, 0.15f), d2 = ned (0.15f, 0.6f);
            std::cout << "SPACE " << (type == 0 ? "Plate " : type == 1 ? "Spring" : "Room  ") << ": echo density (NED) 50-150 ms "
                      << d1 << ", 150-600 ms " << d2 << "; RT60 " << rt60 << " s (DECAY 2.0 s)" << std::endl;
            if (type == 0) { CHECK (d2 > 0.85f, "Plate tail not dense"); CHECK (rt60 > 1.3f && rt60 < 2.8f, "Plate RT60 off: " << rt60); }
            if (type == 2) { CHECK (d2 > 0.8f, "Room tail not dense"); CHECK (rt60 > 0.6f && rt60 < 1.9f, "Room RT60 off: " << rt60); }
        }
    }

    // 5p) ECHO: THROW sends only while held and the tail rings out; feedback stays bounded; TAP tempo
    {
        const float fs = 48000.0f;
        cb::dsp::TapeEcho e; e.prepare (fs);
        const int N = (int) (fs * 3.0f);
        std::vector<float> in ((size_t) N, 0.0f), key ((size_t) N, 0.0f), oL ((size_t) N, 0.0f), oR ((size_t) N, 0.0f);
        for (int i = 0; i < N; ++i)
        {
            const float t = (float) i / fs;
            const bool a = t < 0.4f, b = t > 1.2f && t < 1.6f;
            if (a || b) in[(size_t) i] = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 330.0f * t);
        }
        for (int pos = 0; pos < N; pos += 256)
        {
            const float t = (float) pos / fs;
            const float* ins[2] = { in.data() + pos, in.data() + pos };
            float* outs[2] = { oL.data() + pos, oR.data() + pos };
            // ECHO 0 (no normal send), THROW held only for the first phrase
            e.process (ins, 2, std::min (256, N - pos), key.data() + pos, outs, 0.0f, 250.0f, 0.35f, 150.0f, 6000.0f, 0.25f, 0.0f, 250.0f, t < 0.4f);
        }
        auto rmsDb = [&] (float t0, float t1) { double s = 0; int c = 0; for (int i = (int) (t0 * fs); i < (int) (t1 * fs); ++i) { s += (double) oL[(size_t) i] * oL[(size_t) i]; ++c; }
                                                return (float) (10.0 * std::log10 (s / std::max (1, c) + 1e-20)); };
        const float tail = rmsDb (0.45f, 1.1f), later = rmsDb (1.45f, 2.2f);
        std::cout << "THROW: echo return after release (thrown phrase tail) " << tail << " dBFS; echo of the un-thrown phrase " << later << " dBFS" << std::endl;
        CHECK (tail > -30.0f, "THROW tail missing");
        CHECK (later < tail - 25.0f, "THROW leaks un-thrown vocal into the echo");
        // max feedback + full level on loud noise: bounded
        cb::dsp::TapeEcho e2; e2.prepare (fs);
        juce::Random r (2);
        float pk = 0.0f;
        for (int b = 0; b < 1500; ++b)
        {
            float bl[256], br[256], ol[256] = {}, orr[256] = {}, k[256] = {};
            for (int i = 0; i < 256; ++i) bl[i] = br[i] = b < 200 ? r.nextFloat() - 0.5f : 0.0f;
            const float* ins[2] = { bl, br }; float* outs[2] = { ol, orr };
            e2.process (ins, 2, 256, k, outs, 1.0f, 120.0f, 0.95f, 40.0f, 15000.0f, 1.0f, 0.0f);
            for (int i = 0; i < 256; ++i) pk = std::max (pk, std::abs (ol[i]));
        }
        std::cout << "ECHO: feedback 95 %, level 100 %, 8 s: peak " << pk << std::endl;
        CHECK (pk < 2.5f && std::isfinite (pk), "ECHO feedback not bounded");
        VocalEraProcessor p;
        for (double t : { 1000.0, 1500.0, 2000.0, 2500.0 }) p.tapTempo (t);
        std::cout << "TAP: 4 taps 500 ms apart -> " << p.getTapBpm() << " BPM" << std::endl;
        CHECK (std::abs (p.getTapBpm() - 120.0f) < 0.5f, "TAP tempo wrong");
    }

    // 5q) Aliasing sweep: hot sines through the whole chain (DRIVE 100, every
    //     sat mode, MIX 4x and TRACK 2x oversampling); worst non-harmonic
    //     spectral peak relative to the fundamental
    {
        for (double fsD : { 44100.0, 48000.0, 96000.0 })
        {
            const float fs = (float) fsD;
            float worstAll = -200.0f;
            juce::String worstAt;
            for (int track : { 0, 1 })
                for (int mode : { 0, 1, 2 })
                    for (float f0 : { 3000.0f, 7000.0f, 11000.0f, 15000.0f })
                    {
                        VocalEraProcessor p;
                        p.prepareToPlay (fsD, 512);
                        p.loadEra (2);
                        for (auto [id, v] : { std::pair { cb::pid::echo, 0.0f }, std::pair { cb::pid::space, 0.0f }, std::pair { cb::pid::width, 0.0f },
                                              std::pair { cb::pid::drive, 100.0f }, std::pair { cb::pid::satMode, (float) mode }, std::pair { cb::pid::tuneOn, 0.0f },
                                              std::pair { cb::pid::trackMode, (float) track }, std::pair { cb::pid::ride, 0.0f }, std::pair { cb::pid::tame, 0.0f },
                                              std::pair { cb::pid::smoothRes, 0.0f }, std::pair { cb::pid::limitOn, 0.0f }, std::pair { cb::pid::output, -6.0f },
                                              std::pair { cb::pid::easyClean, 50.0f }, std::pair { cb::pid::easyWarm, 50.0f }, std::pair { cb::pid::easyBig, 50.0f }, std::pair { cb::pid::easySpace, 50.0f } })
                            setParam (p, id, v);
                        p.prepareToPlay (fsD, 512);
                        constexpr int order = 15, N = 1 << order;
                        std::vector<float> out;
                        const int blocks = (int) (fs * 1.5f) / 512 + N / 512 + 2;
                        double ph = 0.0;
                        for (int b = 0; b < blocks; ++b)
                        {
                            juce::AudioBuffer<float> buf (2, 512);
                            for (int i = 0; i < 512; ++i) { const float v = 0.5f * (float) std::sin (ph); ph += 2.0 * juce::MathConstants<double>::pi * f0 / fsD; buf.setSample (0, i, v); buf.setSample (1, i, v); }
                            juce::MidiBuffer m; p.processBlock (buf, m);
                            for (int i = 0; i < 512; ++i) out.push_back (buf.getSample (0, i));
                        }
                        std::vector<float> fftData (2 * N, 0.0f);
                        const size_t off = out.size() - (size_t) N;
                        for (int i = 0; i < N; ++i)
                        {
                            const double w = 0.35875 - 0.48829 * std::cos (2 * juce::MathConstants<double>::pi * i / N) + 0.14128 * std::cos (4 * juce::MathConstants<double>::pi * i / N) - 0.01168 * std::cos (6 * juce::MathConstants<double>::pi * i / N);
                            fftData[(size_t) i] = out[off + (size_t) i] * (float) w;
                        }
                        juce::dsp::FFT fft (order);
                        fft.performFrequencyOnlyForwardTransform (fftData.data());
                        const float binHz = fs / (float) N;
                        auto bin = [&] (float hz) { return (int) std::lround (hz / binHz); };
                        std::vector<char> harm ((size_t) N / 2, 0);
                        for (int k = 1; k * f0 < fs * 0.5f; ++k)
                            for (int d = -8; d <= 8; ++d) { const int bb = bin (k * f0) + d; if (bb > 0 && bb < N / 2) harm[(size_t) bb] = 1; }
                        float fund = 0.0f; for (int d = -3; d <= 3; ++d) fund = std::max (fund, fftData[(size_t) (bin (f0) + d)]);
                        float worst = 0.0f; int worstBin = 0;
                        for (int bb = bin (40.0f); bb < bin (std::min (20000.0f, fs * 0.47f)); ++bb)
                            if (! harm[(size_t) bb] && fftData[(size_t) bb] > worst) { worst = fftData[(size_t) bb]; worstBin = bb; }
                        const float rel = 20.0f * std::log10 (worst / fund + 1e-12f);
                        if (rel > -60.0f && fsD == 48000.0) std::cout << "  alias " << (track ? "TRACK " : "MIX ") << mode << " " << f0 << " Hz: " << rel << " dB at " << worstBin * binHz << " Hz" << std::endl;
                        if (rel > worstAll) { worstAll = rel; worstAt = juce::String (track ? "TRACK " : "MIX ") + (mode == 0 ? "Tape" : mode == 1 ? "Tube" : "Console") + " " + juce::String (f0 / 1000.0f, 0) + " kHz -> alias at " + juce::String (worstBin * binHz, 0) + " Hz"; }
                    }
            std::cout << "ALIASING @" << fsD / 1000.0 << " kHz: worst non-harmonic peak " << worstAll << " dB re fundamental (" << worstAt << ")" << std::endl;
            CHECK (worstAll < -50.0f, "Aliasing too high @" << fsD << ": " << worstAll << " dB");
        }
    }

    // 5r) SMOOTH voicings: static gain reduction and timing per mode (+20 dB step)
    {
        const float fs = 48000.0f;
        for (int mode : { 0, 1, 2 })
        {
            cb::dsp::Compressor c; c.prepare (fs);
            std::vector<float> gr;
            for (int b = 0; b < 400; ++b)
            {
                float l[128], r[128];
                const float amp = (b >= 100 && b < 250) ? 0.5f : 0.05f;
                for (int i = 0; i < 128; ++i) l[i] = r[i] = amp * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) (b * 128 + i) / fs);
                float* ch[2] = { l, r };
                c.process (ch, 2, 128, 0.6f, mode, -24.0f, 4.0f, 10.0f, 120.0f);
                gr.push_back (c.takeMaxGrDb());
            }
            const float steady = gr[240];
            int att = -1, rel = -1;
            for (int b = 100; b < 250; ++b) if (att < 0 && gr[(size_t) b] > 0.63f * steady) att = b - 100;
            for (int b = 250; b < 400; ++b) if (rel < 0 && gr[(size_t) b] < 0.37f * steady) rel = b - 250;
            std::cout << "SMOOTH " << (mode == 0 ? "Opto" : mode == 1 ? "FET " : "Vox ") << ": GR at +20 dB step " << steady
                      << " dB, attack ~" << att * 128.0f / fs * 1000.0f << " ms, release ~" << rel * 128.0f / fs * 1000.0f << " ms" << std::endl;
            CHECK (steady > 2.0f && steady < 30.0f, "SMOOTH mode " << mode << " gain reduction implausible");
        }
    }

    // 5s) HARMONY: diatonic voices land on the right notes; formants stay put (PSOLA)
    {
        const float fs = 48000.0f;
        auto vowel = [&] (std::vector<float>& x, float f0)
        {
            // harmonics shaped by two fixed formants (700 Hz, 1200 Hz) - a vowel "ah"
            double ph = 0.0;
            for (int i = 0; i < (int) (fs * 2.0f); ++i)
            {
                float v = 0.0f;
                for (int h = 1; h * f0 < 5000.0f; ++h)
                {
                    const float fh = h * f0;
                    const float env = std::exp (-std::pow ((fh - 700.0f) / 250.0f, 2.0f)) + 0.6f * std::exp (-std::pow ((fh - 1200.0f) / 300.0f, 2.0f)) + 0.05f;
                    v += env * (float) std::sin (ph * h);
                }
                ph += 2.0 * juce::MathConstants<double>::pi * f0 / fs;
                x.push_back (0.12f * v);
            }
        };
        std::vector<float> x; vowel (x, 220.0f);
        auto render = [&] (float level, int mode)
        {
            VocalEraProcessor p;
            p.prepareToPlay (fs, 256);
            p.loadEra (2);
            for (auto [id, v] : { std::pair { cb::pid::echo, 0.0f }, std::pair { cb::pid::space, 0.0f }, std::pair { cb::pid::width, 0.0f },
                                  std::pair { cb::pid::tuneOn, 0.0f }, std::pair { cb::pid::tuneKey, 9.0f }, std::pair { cb::pid::tuneScale, 0.0f },
                                  std::pair { cb::pid::harmony, level }, std::pair { cb::pid::harmMode, (float) mode }, std::pair { cb::pid::drive, 0.0f },
                                  std::pair { cb::pid::smooth, 0.0f }, std::pair { cb::pid::ride, 0.0f }, std::pair { cb::pid::limitOn, 0.0f } })
                setParam (p, id, v);
            p.setTuneNoteMask (cb::tuneScaleMask (9, 0)); // A major
            std::vector<float> out;
            for (size_t pos = 0; pos + 256 <= x.size(); pos += 256)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { buf.setSample (0, i, x[pos + (size_t) i]); buf.setSample (1, i, x[pos + (size_t) i]); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                for (int i = 0; i < 256; ++i) out.push_back (0.5f * (buf.getSample (0, i) + buf.getSample (1, i)));
            }
            return out;
        };
        // spectrum of the steady part: centroid (formant position) and share of energy on a harmonic grid
        auto spectrum = [&] (const std::vector<float>& y)
        {
            constexpr int order = 15, N = 1 << order;
            std::vector<float> d (2 * N, 0.0f);
            const size_t off = y.size() - (size_t) N - 4000;
            for (int i = 0; i < N; ++i) d[(size_t) i] = y[off + (size_t) i] * (0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / N));
            juce::dsp::FFT fft (order); fft.performFrequencyOnlyForwardTransform (d.data());
            d.resize (N / 2); for (auto& v : d) v *= v;
            return d;
        };
        const float binHz = fs / (float) (1 << 15);
        auto centroid = [&] (const std::vector<float>& S)
        {
            double num = 0, den = 0;
            for (int b = (int) (60 / binHz); b < (int) (4000 / binHz); ++b) { num += (double) b * binHz * S[(size_t) b]; den += S[(size_t) b]; }
            return (float) (num / den);
        };
        auto gridShare = [&] (const std::vector<float>& S, float f0, int stepK)
        {
            double on = 0, all = 0;
            for (int b = (int) (60 / binHz); b < (int) (4000 / binHz); ++b)
            {
                const float f = (float) b * binHz; all += S[(size_t) b];
                const int k = (int) std::lround (f / f0);
                if (k >= 1 && (k - 1) % stepK == 0 && std::abs (f - (float) k * f0) < 0.015f * (float) k * f0 + 3.0f) on += S[(size_t) b];
            }
            return (float) (on / all);
        };
        const auto dry = render (0.0f, 0);
        const float cDry = centroid (spectrum (dry));
        for (int mode : { 0, 1, 2, 3, 4 })
        {
            const auto wet = render (100.0f, mode);
            std::vector<float> hv (wet.size());
            for (size_t i = 0; i < wet.size(); ++i) hv[i] = wet[i] - dry[i]; // the harmony voices alone
            const auto S = spectrum (hv);
            const float cH = centroid (S);
            // A3 (220 Hz) in A major -> C#4 / E4 / both / A4 / A2
            const float f3 = 277.18f, f5 = 329.63f;
            const float share = mode == 0 ? gridShare (S, f3, 1) : mode == 1 ? gridShare (S, f5, 1)
                              : mode == 2 ? gridShare (S, f3, 1) + gridShare (S, f5, 1) : mode == 3 ? gridShare (S, 440.0f, 1) : gridShare (S, 110.0f, 1);
            const float odd = mode == 4 ? gridShare (S, 110.0f, 2) : 0.0f;
            double e = 0; for (auto v : hv) e += (double) v * v;
            double ed = 0; for (auto v : dry) ed += (double) v * v;
            static const char* names[] = { "+3rd     ", "+5th     ", "+3rd&+5th", "Oct Up   ", "Oct Down " };
            std::cout << "HARMONY " << names[mode] << ": " << juce::roundToInt (share * 100) << "% of voice energy on the target harmonics"
                      << (mode == 4 ? juce::String (" (") + juce::String (juce::roundToInt (odd * 100)) + "% on odd 110 Hz harmonics)" : juce::String())
                      << ", level " << 10.0 * std::log10 (e / ed) << " dB vs lead, spectral centroid " << cH << " Hz vs lead " << cDry << " Hz" << std::endl;
            CHECK (share > 0.9f, "HARMONY voice off its target note (mode " << mode << ")");
            CHECK (cH / cDry < 1.2f && cH / cDry > 0.8f, "HARMONY formants moved (mode " << mode << ")");
            if (mode == 4) CHECK (odd > 0.04f, "HARMONY octave down has no sub-octave periodicity");
        }
        {
            // TRACK mode: no harmony (and no extra latency)
            VocalEraProcessor p; setParam (p, cb::pid::trackMode, 1.0f); setParam (p, cb::pid::harmony, 100.0f);
            p.prepareToPlay (fs, 256);
            std::cout << "HARMONY in TRACK: latency " << p.getLatencySamples() << " samples (muted)" << std::endl;
            CHECK (p.getLatencySamples() < 240, "HARMONY changed TRACK latency");
        }
    }

    // 5t) SECTION BYPASS: all sections out = the input, delayed by the reported latency;
    //     switching is click-free
    {
        const double fs = 48000.0;
        VocalEraProcessor p;
        p.prepareToPlay (fs, 256);
        p.loadEra (2);
        for (auto* id : { cb::pid::bypMic, cb::pid::bypTame, cb::pid::bypSmooth, cb::pid::bypDrive, cb::pid::bypTone,
                          cb::pid::bypEcho, cb::pid::bypSpace, cb::pid::bypWidth })
            setParam (p, id, 1.0f);
        for (auto [id, v] : { std::pair { cb::pid::tuneOn, 0.0f }, std::pair { cb::pid::ride, 0.0f }, std::pair { cb::pid::limitOn, 0.0f },
                              std::pair { cb::pid::inTrim, 0.0f }, std::pair { cb::pid::output, 0.0f }, std::pair { cb::pid::mix, 100.0f },
                              std::pair { cb::pid::easyClean, 50.0f }, std::pair { cb::pid::easyWarm, 50.0f }, std::pair { cb::pid::easyBig, 50.0f },
                              std::pair { cb::pid::easySpace, 50.0f }, std::pair { cb::pid::easyTune, 0.0f } })
            setParam (p, id, v);
        const int lat = p.getLatencySamples();
        juce::Random r2 (7);
        std::vector<float> in, out;
        for (int b = 0; b < 200; ++b)
        {
            juce::AudioBuffer<float> buf (2, 256);
            for (int i = 0; i < 256; ++i) { const float v = 0.25f * (r2.nextFloat() * 2.0f - 1.0f); buf.setSample (0, i, v); buf.setSample (1, i, v); in.push_back (v); }
            juce::MidiBuffer m; p.processBlock (buf, m);
            for (int i = 0; i < 256; ++i) out.push_back (buf.getSample (0, i));
        }
        double e = 0, d = 0;
        for (size_t i = 20000; i < out.size(); ++i) { e += (double) in[i - (size_t) lat] * in[i - (size_t) lat]; d += std::pow ((double) out[i] - in[i - (size_t) lat], 2.0); }
        const double nullDb = 10.0 * std::log10 (d / e + 1e-30);
        std::cout << "BYPASS all sections: output vs input delayed " << lat << " samples nulls to " << nullDb << " dB" << std::endl;
        CHECK (nullDb < -60.0, "BYPASS all sections does not null against the delayed input (" << nullDb << " dB)");

        // click check: flip each bypass on a steady 220 Hz tone; max sample step stays near the tone's own
        float worst = 0.0f, ref = 0.0f;
        for (auto* id : { cb::pid::bypMic, cb::pid::bypSmooth, cb::pid::bypDrive, cb::pid::bypTone, cb::pid::bypEcho, cb::pid::bypSpace, cb::pid::bypWidth })
        {
            VocalEraProcessor q; q.prepareToPlay (fs, 256); q.loadEra (1);
            float last = 0.0f, maxStep = 0.0f, maxStepRef = 0.0f;
            for (int b = 0; b < 160; ++b)
            {
                if (b == 100) setParam (q, id, 1.0f);
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { const float v = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) (b * 256 + i) / 48000.0f); buf.setSample (0, i, v); buf.setSample (1, i, v); }
                juce::MidiBuffer m; q.processBlock (buf, m);
                for (int i = 0; i < 256; ++i)
                {
                    const float y = buf.getSample (0, i), st = std::abs (y - last); last = y;
                    if (b >= 60 && b < 100) maxStepRef = std::max (maxStepRef, st);
                    if (b >= 100 && b < 104) maxStep = std::max (maxStep, st);
                }
            }
            worst = std::max (worst, maxStep / std::max (1e-6f, maxStepRef)); ref = std::max (ref, maxStepRef);
        }
        std::cout << "BYPASS switching: worst sample step during a switch = " << worst << "x the steady-state step" << std::endl;
        CHECK (worst < 2.0f, "BYPASS switch clicks (" << worst << "x)");
    }

    // 5u) LOW CPU, MONO check, clip latch, CPU meter
    {
        auto cpuFor = [&] (bool low)
        {
            VocalEraProcessor p; p.prepareToPlay (48000.0, 256); p.loadStarterPreset (cb::getNumStarterPresets() - 1); // Ike Sound
            setParam (p, cb::pid::harmony, 50.0f); setParam (p, cb::pid::smoothRes, 60.0f); setParam (p, cb::pid::lowCpu, low ? 1.0f : 0.0f);
            bool finite;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            runNoise (p, 2, 256, 48000 * 10 / 256, rng, finite);
            return std::make_pair (juce::Time::getMillisecondCounterHiRes() - t0, p.meters.cpuLoad.load());
        };
        const auto hi = cpuFor (false), lo = cpuFor (true);
        std::cout << "LOW CPU: Ike Sound + harmony + res, 10 s stereo: " << hi.first << " ms normal vs " << lo.first << " ms LOW CPU ("
                  << juce::roundToInt (100.0 * (1.0 - lo.first / hi.first)) << "% less); CPU meter read " << hi.second * 100.0f << "% / " << lo.second * 100.0f << "%" << std::endl;
        CHECK (lo.first < hi.first * 0.9, "LOW CPU saves less than 10%");
        CHECK (hi.second > 0.0f && hi.second < 1.0f, "CPU meter out of range");

        VocalEraProcessor p; p.prepareToPlay (48000.0, 256); p.loadEra (2);
        setParam (p, cb::pid::width, 100.0f);
        juce::Random r3 (3);
        auto run = [&] (int blocks, float amp)
        {
            for (int b = 0; b < blocks; ++b)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int i = 0; i < 256; ++i) { const float v = amp * std::sin (2.0f * juce::MathConstants<float>::pi * 330.0f * (float) (b * 256 + i) / 48000.0f) + 0.02f * r3.nextFloat(); buf.setSample (0, i, v); buf.setSample (1, i, v); }
                juce::MidiBuffer m; p.processBlock (buf, m);
                if (b == blocks - 1) return std::abs (buf.getSample (0, 100) - buf.getSample (1, 100));
            }
            return 0.0f;
        };
        run (200, 0.2f);
        const float corr = p.meters.correlation.load(), loss = p.meters.monoLossDb.load();
        p.setMonoCheck (true);
        const float lrDiff = run (20, 0.2f);
        p.setMonoCheck (false);
        std::cout << "MONO check: correlation " << corr << ", mono sum " << loss << " dB vs stereo; with MONO on L-R = " << lrDiff << std::endl;
        CHECK (corr > -1.01f && corr <= 1.01f && lrDiff < 1e-6f, "MONO check broken");
        CHECK (! p.meters.inClip.load(), "clip latched without clipping");
        run (4, 1.2f);
        CHECK (p.meters.inClip.load(), "input clip not latched at 1.2 FS");
        std::cout << "CLIP: input clip latched at 1.2 FS, not at 0.2 FS" << std::endl;
    }

    // 5v) UNDO / REDO, A/B, user presets (save -> load -> delete)
    {
        VocalEraProcessor p; p.prepareToPlay (48000.0, 256);
        auto& pm = p.getPresets();
        auto gesture = [&] (const char* id, float v)
        {
            auto* prm = p.apvts.getParameter (id);
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture();
            juce::Thread::sleep (300); pm.tick();
        };
        auto val = [&] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
        pm.tick();
        const float d0 = val (cb::pid::drive);
        gesture (cb::pid::drive, 70.0f);
        gesture (cb::pid::space, 10.0f);
        // automation (no gesture) must not create an undo step
        setParam (p, cb::pid::echo, 33.0f); pm.tick();
        const int depth = pm.undoDepth();
        pm.undo();
        const bool u1 = std::abs (val (cb::pid::space) - 10.0f) > 0.01f && std::abs (val (cb::pid::drive) - 70.0f) < 0.01f;
        pm.undo();
        const bool u2 = std::abs (val (cb::pid::drive) - d0) < 0.01f;
        pm.redo();
        const bool r1 = std::abs (val (cb::pid::drive) - 70.0f) < 0.01f;
        std::cout << "UNDO: " << depth << " steps after 2 edits + automation; undo/undo/redo " << (u1 && u2 && r1 ? "ok" : "WRONG") << std::endl;
        CHECK (depth == 2 && u1 && u2 && r1, "UNDO/REDO wrong (depth " << depth << ")");

        // A/B
        gesture (cb::pid::mic, 0.0f);
        pm.selectSlot (1);                    // B starts as a copy of A
        gesture (cb::pid::mic, 2.0f);
        pm.selectSlot (0);
        const bool a = juce::roundToInt (val (cb::pid::mic)) == 0;
        pm.selectSlot (1);
        const bool b = juce::roundToInt (val (cb::pid::mic)) == 2;
        std::cout << "A/B: slot A mic " << (a ? "kept" : "LOST") << ", slot B mic " << (b ? "kept" : "LOST") << std::endl;
        CHECK (a && b, "A/B slots don't hold their settings");

        // user preset round trip (temporary category, deleted again)
        gesture (cb::pid::drive, 42.0f);
        const auto res = pm.saveUser ("dsp-check temp", "zz-dsp-check");
        gesture (cb::pid::drive, 5.0f);
        int idx = -1;
        for (int i = 0; i < (int) pm.entries().size(); ++i) if (pm.entries()[(size_t) i].name == "dsp-check temp") idx = i;
        if (idx >= 0) pm.load (idx);
        const bool rt = std::abs (val (cb::pid::drive) - 42.0f) < 0.01f;
        const int nFactory = cb::getNumStarterPresets();
        std::cout << "PRESETS: " << nFactory << " factory in " << pm.categories().size() << " categories; user save/load round trip "
                  << (res.wasOk() && rt ? "ok" : "FAILED " + res.getErrorMessage()) << std::endl;
        CHECK (res.wasOk() && rt, "user preset save/load failed");
        if (idx >= 0) pm.deleteUser (idx);
        cb::PresetManager::userFolder().getChildFile ("zz-dsp-check").deleteRecursively();
    }

    // 7) STABILITY MATRIX: 44.1 / 48 / 96 kHz x block sizes 32..2048 (+ random sizes up to the
    //    prepared one): reported latency + dry alignment, automation fuzz while running, finite and
    //    bounded output; then silence (tails die, no denormal slow-down), host bypass alignment,
    //    state save -> restore, CPU at each rate.
    {
        int configs = 0;
        for (double fs : { 44100.0, 48000.0, 96000.0 })
        {
            double cpuPct = 0.0;
            for (int block : { 32, 64, 128, 256, 441, 512, 1024, 2048 })
            {
                VocalEraProcessor p;
                p.prepareToPlay (fs, block);
                const int lat = p.getLatencySamples();
                // dry alignment (MIX 0)
                setParam (p, cb::pid::mix, 0.0f);
                int where = -1;
                {
                    std::vector<float> x ((size_t) (lat + 4 * block + 64), 0.0f);
                    x[5] = 1.0f;
                    for (size_t pos = 0; pos < x.size() && where < 0; pos += (size_t) block)
                    {
                        juce::AudioBuffer<float> buf (2, block); buf.clear();
                        for (int i = 0; i < block && pos + (size_t) i < x.size(); ++i) { buf.setSample (0, i, x[pos + (size_t) i]); buf.setSample (1, i, x[pos + (size_t) i]); }
                        juce::MidiBuffer m; p.processBlock (buf, m);
                        for (int i = 0; i < block; ++i) if (std::abs (buf.getSample (0, i)) > 0.5f) { where = (int) pos + i; break; }
                    }
                }
                CHECK (where == 5 + lat, "dry misaligned at " << fs << " Hz / " << block << " (" << where << " vs " << 5 + lat << ")");
                setParam (p, cb::pid::mix, 100.0f);
                p.loadStarterPreset (cb::getNumStarterPresets() - 1);
                setParam (p, cb::pid::harmony, 40.0f);
                // run 2 s with random block sizes and parameter automation
                juce::Random r ((juce::int64) (fs + block));
                juce::AudioBuffer<float> buf (2, block);
                const int total = (int) (2.0 * fs);
                float pk = 0.0f; bool finite = true;
                auto params = p.getParameters();
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int done = 0; done < total;)
                {
                    const int len = (r.nextInt (4) == 0) ? 1 + r.nextInt (block) : block;
                    for (int i = 0; i < len; ++i)
                    {
                        const float t = (float) (done + i) / (float) fs;
                        const float v = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 196.0f * t) * (0.6f + 0.4f * std::sin (6.0f * t))
                                      + 0.05f * (r.nextFloat() - 0.5f);
                        buf.setSample (0, i, v); buf.setSample (1, i, v);
                    }
                    if (r.nextInt (8) == 0) // automation: a few random params move
                        for (int k = 0; k < 3; ++k)
                        {
                            auto* prm = params[r.nextInt (params.size())];
                            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm); rp != nullptr
                                && rp->getParameterID() != cb::pid::bypass && rp->getParameterID() != cb::pid::trackMode)
                                prm->setValueNotifyingHost (r.nextFloat());
                        }
                    juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, 0, len);
                    juce::MidiBuffer m; p.processBlock (view, m);
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < len; ++i) { const float y = view.getSample (c, i); finite &= std::isfinite (y); pk = std::max (pk, std::abs (y)); }
                    done += len;
                }
                const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
                cpuPct = std::max (cpuPct, ms / 20.0);
                CHECK (finite && pk < 8.0f, "unstable at " << fs << " Hz / block " << block << " (peak " << pk << ")");
                ++configs;
            }
            std::cout << "STABILITY " << fs / 1000.0 << " kHz: 8 block sizes (32..2048, plus random sizes) with automation fuzz OK; worst CPU "
                      << juce::String (cpuPct, 1) << " % of one core (with harmony, incl. signal generation)" << std::endl;

            // silence after signal: tails die out, no denormal slow-down
            {
                VocalEraProcessor p; p.prepareToPlay (fs, 512); p.loadStarterPreset (cb::getNumStarterPresets() - 1);
                bool finite;
                runNoise (p, 2, 512, (int) (fs / 512), rng, finite);
                juce::AudioBuffer<float> z (2, 512);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                float tail = 0.0f;
                const int blocks = (int) (20.0 * fs / 512);
                for (int b = 0; b < blocks; ++b)
                {
                    z.clear(); juce::MidiBuffer m; p.processBlock (z, m);
                    if (b >= blocks - 4) tail = std::max (tail, z.getMagnitude (0, 512));
                }
                const double msSilent = juce::Time::getMillisecondCounterHiRes() - t0;
                const double pctSilent = msSilent / 200.0;
                std::cout << "  silence: tail after 20 s " << juce::Decibels::gainToDecibels (tail, -200.0f) << " dBFS, CPU on silence "
                          << juce::String (pctSilent, 1) << " %" << std::endl;
                CHECK (tail < 1.0e-4f, "tail does not die out at " << fs);
                CHECK (pctSilent < 3.0 * cpuPct + 2.0, "silence costs more CPU than signal (denormals?) at " << fs);
            }
            // host bypass keeps timing
            {
                VocalEraProcessor p; p.prepareToPlay (fs, 256);
                const int lat = p.getLatencySamples();
                int where = -1;
                for (int b = 0; b * 256 < lat + 600 && where < 0; ++b)
                {
                    juce::AudioBuffer<float> buf (2, 256); buf.clear();
                    if (b == 0) { buf.setSample (0, 3, 1.0f); buf.setSample (1, 3, 1.0f); }
                    juce::MidiBuffer m; p.processBlockBypassed (buf, m);
                    for (int i = 0; i < 256; ++i) if (std::abs (buf.getSample (0, i)) > 0.5f) { where = b * 256 + i; break; }
                }
                CHECK (where == 3 + lat, "host bypass misaligned at " << fs);
                std::cout << "  host bypass: impulse at " << where << " = 3 + latency " << lat << " (" << juce::String (1000.0 * lat / fs, 2) << " ms)"
                          << ", TRACK " << p.getLatencyForMode (true) << " samples (" << juce::String (1000.0 * p.getLatencyForMode (true) / fs, 2) << " ms)" << std::endl;
            }
        }
        // state round trip
        {
            VocalEraProcessor a; a.prepareToPlay (48000.0, 256);
            juce::Random r (99);
            for (auto* prm : a.getParameters()) prm->setValueNotifyingHost (r.nextFloat());
            a.setCustomNotes (0x0A5); a.setTuneNoteMask (0x0A5);
            juce::MemoryBlock mb; a.getStateInformation (mb);
            VocalEraProcessor b; b.prepareToPlay (48000.0, 256);
            b.setStateInformation (mb.getData(), (int) mb.getSize());
            int diff = 0;
            for (int i = 0; i < a.getParameters().size(); ++i)
                if (a.getParameters()[i]->getCurrentValueAsText() != b.getParameters()[i]->getCurrentValueAsText())
                {
                    if (++diff < 30) std::cout << "  differs: " << dynamic_cast<juce::RangedAudioParameter*> (a.getParameters()[i])->getParameterID()
                                               << " " << a.getParameters()[i]->getValue() << " vs " << b.getParameters()[i]->getValue() << std::endl;
                }
            std::cout << "STATE: " << a.getParameters().size() << " parameters + tune notes saved and restored, " << diff << " differ (compared as displayed values; "
                      << mb.getSize() << " bytes)" << std::endl;
            CHECK (diff == 0 && b.getTuneNoteMask() == 0x0A5 && b.getCustomNotes() == 0x0A5, "state round trip lost something");
        }
        std::cout << "STABILITY: " << configs << " rate x block configs" << std::endl;
    }

    // 8) DIAGNOSTICS report: has the essentials, no secrets / paths of the user's files
    {
        VocalEraProcessor p; p.prepareToPlay (48000.0, 256);
        setParam (p, cb::pid::drive, 61.0f);
        bool finite; runNoise (p, 2, 256, 50, rng, finite);
        const auto rep = p.diagnosticsReport();
        const bool ok = rep.contains ("Version") && rep.contains ("Latency") && rep.contains ("850 samples") && rep.contains ("drive")
                     && rep.contains ("Sample rate") && rep.contains ("CPU load");
        std::cout << "DIAGNOSTICS: report " << rep.length() << " chars, " << juce::StringArray::fromLines (rep).size() << " lines, essentials "
                  << (ok ? "present" : "MISSING") << std::endl;
        CHECK (ok, "diagnostics report incomplete");
        juce::File ("/tmp/cuzzi-diagnostics-sample.txt").replaceWithText (rep);
    }


    // NOISE: one-knob suppressor (zero added latency; off at 0; light default leaves a mid-level tone alone)
    {
        cb::dsp::NoiseSuppressor g;
        g.prepare (48000.0);
        auto fill = [] (std::vector<float>& L, std::vector<float>& R, float amp, float hz) {
            const float w = 2.0f * 3.14159265f * hz / 48000.0f;
            for (size_t i = 0; i < L.size(); ++i) { const float x = amp * std::sin (w * (float) i); L[i] = R[i] = x; }
        };
        const int N = 48000;
        std::vector<float> L (N), R (N);
        float* ch[2] = { L.data(), R.data() };
        // off: mid-level tone unchanged
        fill (L, R, juce::Decibels::decibelsToGain (-12.0f), 1000.0f);
        const float inRms = (float) std::sqrt (std::accumulate (L.begin(), L.end(), 0.0, [] (double a, float x) { return a + (double) x * x; }) / (double) N);
        g.process (ch, 2, N, 0.0f);
        const float offRms = (float) std::sqrt (std::accumulate (L.begin(), L.end(), 0.0, [] (double a, float x) { return a + (double) x * x; }) / (double) N);
        CHECK (std::abs (offRms - inRms) < 1.0e-6f, "NOISE at 0 changed the signal");
        // light default (~18): a -12 dB tone should stay (threshold is around -61 dB)
        g.reset();
        fill (L, R, juce::Decibels::decibelsToGain (-12.0f), 1000.0f);
        g.process (ch, 2, N, 0.18f);
        const float lightRms = (float) std::sqrt (std::accumulate (L.begin(), L.end(), 0.0, [] (double a, float x) { return a + (double) x * x; }) / (double) N);
        CHECK (std::abs (juce::Decibels::gainToDecibels (lightRms / inRms)) < 0.2f, "light NOISE reduced a mid-level tone");
        // high amount should tuck a quiet -50 dB tone
        g.reset();
        fill (L, R, juce::Decibels::decibelsToGain (-50.0f), 1000.0f);
        const float qIn = (float) std::sqrt (std::accumulate (L.begin(), L.end(), 0.0, [] (double a, float x) { return a + (double) x * x; }) / (double) N);
        g.process (ch, 2, N, 0.80f);
        const float qOut = (float) std::sqrt (std::accumulate (L.begin(), L.end(), 0.0, [] (double a, float x) { return a + (double) x * x; }) / (double) N);
        CHECK (qOut < qIn * 0.4f, "high NOISE did not reduce a quiet tone");
        // zero added latency: impulse stays on the same sample
        g.reset();
        std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f);
        L[64] = R[64] = 1.0f;
        g.process (ch, 2, 256, 0.18f);
        int peakAt = 0; float pk = 0.0f;
        for (int i = 0; i < 256; ++i) if (std::abs (L[(size_t) i]) > pk) { pk = std::abs (L[(size_t) i]); peakAt = i; }
        CHECK (peakAt == 64 && pk > 0.9f, "NOISE added latency or crushed an on-threshold impulse");
        bool finite = std::isfinite (qOut) && std::isfinite (lightRms);
        CHECK (finite, "NOISE produced a non-finite sample");
        std::cout << "NOISE: off dB " << juce::Decibels::gainToDecibels (offRms / inRms)
                  << ", light mid-tone " << juce::Decibels::gainToDecibels (lightRms / inRms)
                  << " dB, quiet-tone reduction " << juce::Decibels::gainToDecibels (qOut / qIn)
                  << " dB, impulse @ " << peakAt << std::endl;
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
