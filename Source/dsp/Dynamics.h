#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
//==============================================================================
// TAME: split-band de-esser. Only the sibilant band is turned down:
// out = x - band(x) * (1 - g). With no reduction it is a null.
class DeEsser
{
public:
    // TAME v2: sibilance-tracking split-band de-esser.
    //  * Detector: energy above ~4 kHz relative to the 200 Hz-3 kHz body, on a
    //    copy of the vocal taken *before* TUNE. TUNE delays the main path, so
    //    the detector sees each S ~2 ms early (lookahead) at no extra latency,
    //    in MIX and TRACK alike.
    //  * Adaptive: the threshold sits SENSITIVITY dB above a slow baseline of
    //    the singer's own ratio, so dark and bright voices both work.
    //  * Voicing-aware: while TUNE's detector hears a pitched vowel, the
    //    ratio has to clear a higher bar, so bright vowels aren't ducked.
    //  * Only the sibilant band is turned down (WIDE: shelf-like high band,
    //    NARROW: a band around FREQ). FREQ follows the S (AUTO) or is manual.
    //  * LISTEN solos the band being reduced. event() feeds S-protect for the
    //    echo/reverb sends.
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float fsr = (float) sampleRate;
        sEnv.set (0.0005f, 0.015f, fsr);
        bEnv.set (0.001f, 0.012f, fsr); // fast: an S right after a vowel must not be masked by its tail
        kAtt = onePoleCoeff (0.001f, fsr);
        kRel = onePoleCoeff (0.045f, fsr);
        kBase = onePoleCoeff (3.0f, fsr);     // baseline rises slowly...
        kBaseDn = onePoleCoeff (0.8f, fsr);   // ...and falls faster (tracks the vowels, not S tails)
        kFreq = onePoleCoeff (0.15f, fsr);
        dHp1.set (FType::HighPass, sr, 4000.0, 0.707); dHp2.c = dHp1.c;
        bHp.set (FType::HighPass, sr, 200.0, 0.707); bLp.set (FType::LowPass, sr, 3000.0, 0.707);
        static constexpr float probe[3] = { 4800.0f, 6800.0f, 9200.0f };
        for (int b = 0; b < 3; ++b) probes[(size_t) b].set (FType::BandPass, sr, std::min ((double) probe[b], sr * 0.45), 2.0);
        freq = 6500.0f;
        updateSplit (freq, false);
        reset();
    }

    void reset() noexcept
    {
        dHp1.reset(); dHp2.reset(); bHp.reset(); bLp.reset(); split.reset(); split2.reset();
        for (auto& p : probes) p.reset();
        sEnv.reset(); bEnv.reset();
        grDb = 0.0f; baseline = -18.0f; ev = 0.0f;
        probeE.fill (0.0f);
    }

    struct Settings { float amount01 = 0.3f, freqHz = 6500.0f, rangeDb = 10.0f, sens01 = 0.5f; bool autoFreq = true, narrow = false, listen = false; };

    // key: mono pre-TUNE vocal, aligned ~2 ms ahead of ch (nullptr = use ch).
    // eventOut (optional): 0..1 sibilance event per sample (for S-protect).
    void process (float* const* ch, int numCh, int n, const Settings& st, const float* key, bool voiced, float* eventOut) noexcept
    {
        const bool active = st.amount01 > 0.0005f;
        // amount sets the depth (share of RANGE) and leans on the threshold a little
        const float depth = st.rangeDb * std::min (1.0f, 0.1f + 1.2f * st.amount01);
        const float offset = 13.0f - 10.0f * std::clamp (st.sens01, 0.0f, 1.0f) - 3.0f * st.amount01 + (voiced ? 4.0f : 0.0f);
        const float targetFreq = std::clamp (st.freqHz, 2000.0f, 12000.0f);
        for (int start = 0; start < n; start += 32)
        {
            const int len = std::min (32, n - start);
            // frequency: follow the S (energy-weighted log centre of 3 probes) or manual
            float want = targetFreq;
            if (st.autoFreq)
            {
                static constexpr float probe[3] = { 4800.0f, 6800.0f, 9200.0f };
                const float tot = probeE[0] + probeE[1] + probeE[2];
                if (tot > 1.0e-9f)
                {
                    float lg = 0.0f;
                    for (int b = 0; b < 3; ++b) lg += probeE[(size_t) b] / tot * std::log2 (probe[b]);
                    want = std::clamp (std::exp2 (lg), 4000.0f, 10000.0f);
                }
            }
            const float kf = std::pow (kFreq, (float) len);
            const float nf = want + kf * (freq - want);
            if (std::abs (nf - freq) > 5.0f || st.narrow != lastNarrow) { freq = nf; updateSplit (freq, st.narrow); }

            for (int i = start; i < start + len; ++i)
            {
                float kx = 0.0f;
                if (key != nullptr) kx = key[i];
                else { for (int c = 0; c < numCh; ++c) kx += ch[c][i]; kx /= (float) numCh; }
                const float sb = dHp2.process (dHp1.process (kx, 0), 0);
                const float bb = bLp.process (bHp.process (kx, 0), 0);
                const float es = sEnv.process (sb * sb), eb = bEnv.process (bb * bb);
                const float ratio = 10.0f * std::log10 ((es + 1.0e-10f) / (eb + 1.0e-9f));
                const bool loud = es > 1.0e-7f || eb > 1.0e-5f; // S band or body present (~-70 / -50 dBFS)
                float target = 0.0f;
                float e01 = 0.0f;
                if (loud)
                {
                    const float over = ratio - (baseline + offset);
                    if (over > 0.0f)
                    {
                        e01 = std::min (1.0f, over / 8.0f);
                        if (active) target = std::min (depth, over * 3.0f);
                        for (int b = 0; b < 3; ++b) { const float v = probes[(size_t) b].process (kx, 0); probeE[(size_t) b] = 0.999f * probeE[(size_t) b] + 0.001f * v * v; }
                    }
                    else
                        baseline = ratio + (ratio > baseline ? kBase : kBaseDn) * (baseline - ratio); // learn the singer (non-S frames)
                    baseline = std::clamp (baseline, -40.0f, 0.0f);
                }
                grDb = target + (target > grDb ? kAtt : kRel) * (grDb - target);
                ev = e01 + (e01 > ev ? kAtt : kRel) * (ev - e01);
                if (eventOut != nullptr) eventOut[i] = ev;
                const float k = 1.0f - dbToGain (-grDb);
                for (int c = 0; c < numCh; ++c)
                {
                    float band = split.process (ch[c][i], c);
                    if (st.narrow) band = split2.process (band, c);
                    ch[c][i] = st.listen ? band : ch[c][i] - band * k;
                }
                maxReductionDb = std::max (maxReductionDb, grDb);
            }
        }
    }

    float takeMaxReductionDb() noexcept { const float r = maxReductionDb; maxReductionDb = 0.0f; return r; }
    float getFrequency() const noexcept { return freq; }
    float getBaselineDb() const noexcept { return baseline; }

private:
    void updateSplit (float f, bool narrow) noexcept
    {
        lastNarrow = narrow;
        if (narrow)
        {
            // band around f: HP + LP (an octave wide), sums back cleanly when unreduced
            split.set (FType::HighPass, sr, f * 0.7, 0.707);
            split2.set (FType::LowPass, sr, std::min ((double) f * 1.45, sr * 0.45), 0.707);
        }
        else
            split.set (FType::HighPass, sr, f * 0.6, 0.6);
    }

    double sr = 44100.0;
    Biquad dHp1, dHp2, bHp, bLp, split, split2;
    std::array<Biquad, 3> probes;
    std::array<float, 3> probeE {};
    EnvFollower sEnv, bEnv;
    float kAtt = 0.9f, kRel = 0.999f, kBase = 0.9999f, kBaseDn = 0.9999f, kFreq = 0.999f;
    float grDb = 0.0f, baseline = -18.0f, ev = 0.0f, freq = 6500.0f, maxReductionDb = 0.0f;
    bool lastNarrow = false;
};

//==============================================================================
// SMOOTH RES: our own dynamic resonance tamer.
// A bank of log-spaced analysis bands watches the voice. Whenever one band
// pokes out above the level of its neighbours (a ringing resonance rather than
// the natural spectral tilt), a matching dynamic notch dips just that region
// for as long as it rings, then lets go. Stereo-linked.
class ResonanceTamer
{
public:
    static constexpr int kBands = 12;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float lo = 450.0f, hi = 11000.0f;
        for (int b = 0; b < kBands; ++b)
        {
            centre[(size_t) b] = lo * std::pow (hi / lo, (float) b / (float) (kBands - 1));
            if (centre[(size_t) b] > sr * 0.42) centre[(size_t) b] = (float) (sr * 0.42);
            analysis[(size_t) b].set (FType::BandPass, sr, centre[(size_t) b], 4.0);
            cutSm[(size_t) b].prepare ((float) sr, 0.01f, 0.0f);
            appliedCut[(size_t) b] = 0.0f;
            notch[(size_t) b].set (FType::Peak, sr, centre[(size_t) b], 3.0, 0.0);
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : analysis) f.reset();
        for (auto& f : notch) f.reset();
        for (auto& e : env) e = 0.0f;
        for (auto& c : cutSm) { c.target = 0.0f; c.snap(); }
        for (auto& a : appliedCut) a = 0.0f;
    }

    void process (float* const* ch, int numCh, int n, float amount01, float depthDb, float speed01, float sharp01) noexcept
    {
        const bool active = amount01 > 0.0005f;
        if (! active)
        {
            // off and fully released: nothing to do (saves the 2 x kBands filters per sample)
            bool idle = true;
            for (int b = 0; b < kBands; ++b) idle = idle && appliedCut[(size_t) b] <= 0.0f;
            if (idle) return;
        }
        // speed -> detector times (fast = snappier, more "hunting")
        const float attSec = lerp (0.025f, 0.002f, speed01);
        const float relSec = lerp (0.30f, 0.04f, speed01);
        const float aAtt = onePoleCoeff (attSec, (float) sr), aRel = onePoleCoeff (relSec, (float) sr);
        const float q = lerp (1.8f, 9.0f, sharp01);
        // macro -> sensitivity (how far above neighbours before acting) + strength
        const float thresholdDb = lerp (10.0f, 2.5f, amount01);
        const float strength = lerp (0.4f, 1.6f, amount01);
        for (auto& c : cutSm) c.timeSec = relSec * 0.5f;

        for (int start = 0; start < n; start += 32)
        {
            const int len = std::min (32, n - start);

            // 1) analysis: track squared band energy (stereo-linked)
            for (int b = 0; b < kBands; ++b)
            {
                auto& f = analysis[(size_t) b];
                float e = env[(size_t) b];
                for (int i = start; i < start + len; ++i)
                {
                    float p = 0.0f;
                    for (int c = 0; c < numCh; ++c)
                    {
                        const float y = f.process (ch[c][i], c);
                        p = std::max (p, y * y);
                    }
                    const float k = p > e ? aAtt : aRel;
                    e = p + k * (e - p);
                }
                env[(size_t) b] = e;
                levelDb[(size_t) b] = 10.0f * std::log10 (e + 1.0e-12f);
            }

            // 2) decide cuts: compare each band with its neighbours
            for (int b = 0; b < kBands; ++b)
            {
                float target = 0.0f;
                if (active && levelDb[(size_t) b] > -70.0f)
                {
                    float ref;
                    if (b == 0) ref = levelDb[1];
                    else if (b == kBands - 1) ref = levelDb[(size_t) kBands - 2];
                    else ref = 0.5f * (levelDb[(size_t) b - 1] + levelDb[(size_t) b + 1]);
                    const float excess = levelDb[(size_t) b] - ref - thresholdDb;
                    if (excess > 0.0f) target = std::min (depthDb, excess * strength);
                }
                cutSm[(size_t) b].target = target;
                const float cut = cutSm[(size_t) b].next (len);
                if (std::abs (cut - appliedCut[(size_t) b]) > 0.05f || (cut <= 0.0f && appliedCut[(size_t) b] > 0.0f) || differs (q, lastQ))
                {
                    appliedCut[(size_t) b] = cut;
                    notch[(size_t) b].set (FType::Peak, sr, centre[(size_t) b], q, -cut);
                }
                maxCut = std::max (maxCut, cut);
            }
            lastQ = q;

            // 3) apply the dynamic notches
            for (int b = 0; b < kBands; ++b)
            {
                auto& f = notch[(size_t) b];
                for (int c = 0; c < numCh; ++c)
                    for (int i = start; i < start + len; ++i)
                        ch[c][i] = f.process (ch[c][i], c);
            }
        }
    }

    float takeMaxCutDb() noexcept { const float r = maxCut; maxCut = 0.0f; return r; }

private:
    double sr = 44100.0;
    std::array<float, kBands> centre {}, env {}, levelDb {}, appliedCut {};
    std::array<Biquad, kBands> analysis, notch;
    std::array<BlockSmoother, kBands> cutSm;
    float lastQ = 0.0f, maxCut = 0.0f;
};

//==============================================================================
// SMOOTH: compressor with three characters.
//  Opto: RMS-ish detection, wide soft knee, program-dependent release that
//        slows down the harder it works.
//  FET:  peak detection, fast attack, tight knee, a touch of output grit.
//  Vox:  one-knob vocal leveller (our own design). The Smooth knob alone
//        lowers the threshold and raises the ratio, auto makeup keeps the
//        perceived level roughly constant, a downward expander whose threshold
//        tracks below the compressor's cleans up breaths/room between phrases,
//        and a soft-knee near-brickwall limiter catches what is left.
//        Detection is RMS with a touch of peak; attack follows the crest factor
//        (faster on spiky transients) and release slows with sustained
//        gain reduction. Advanced threshold/ratio/times are ignored in Vox.
// In Opto/FET the Smooth macro sweeps from "no compression" to the Advanced
// settings: threshold and ratio move together and makeup follows.
class Compressor
{
public:
    enum Mode { Opto = 0, Fet = 1, Vox = 2 };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        reset();
    }

    void reset() noexcept
    {
        rmsState = 0.0f; grDb = 0.0f; makeupState = 1.0f;
        avgGr = 0.0f; expGrDb = 0.0f; limEnv = 0.0f; peakHold = 0.0f; activeDb = -24.0f; inEnergy = outEnergy = 0.0f;
    }

    void process (float* const* ch, int numCh, int n, float amount01, int mode,
                  float thresholdDb, float ratio, float attackMs, float releaseMs) noexcept
    {
        if (mode == Vox) { processVox (ch, numCh, n, amount01); return; }

        const bool fet = mode == Fet;
        const float a = clamp01 (amount01);
        const float thr = thresholdDb * a;
        const float r = 1.0f + (ratio - 1.0f) * a;
        const float knee = fet ? 3.0f : 10.0f;
        const float makeupDb = -thr * (1.0f - 1.0f / r) * 0.55f;
        const float makeup = dbToGain (makeupDb);
        const float atk = onePoleCoeff ((fet ? attackMs * 0.5f : attackMs * 1.5f) * 0.001f, sr);
        const float rmsK = onePoleCoeff (fet ? 0.0005f : 0.008f, sr);

        for (int i = 0; i < n; ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < numCh; ++c) peak = std::max (peak, std::abs (ch[c][i]));

            float levelDb;
            if (fet) levelDb = gainToDb (peak);
            else
            {
                rmsState = peak * peak + rmsK * (rmsState - peak * peak);
                levelDb = 10.0f * std::log10 (rmsState + 1.0e-12f) + 3.0f;
            }

            const float target = gainComputer (levelDb, thr, r, knee);

            float rel = releaseMs;
            if (! fet) rel *= 0.6f + std::min (grDb, 15.0f) / 6.0f; // program-dependent opto release
            const float relK = onePoleCoeff (rel * 0.001f, sr);
            const float k = target > grDb ? atk : relK;
            grDb = target + k * (grDb - target);

            makeupState = makeup + 0.999f * (makeupState - makeup);
            const float g = dbToGain (-grDb) * makeupState;
            for (int c = 0; c < numCh; ++c)
            {
                float y = ch[c][i] * g;
                if (fet) y = y - 0.04f * y * y * y * (1.0f / 3.0f) * std::min (1.0f, grDb / 6.0f);
                ch[c][i] = y;
            }
            maxGr = std::max (maxGr, grDb);
        }
    }

    float takeMaxGrDb() noexcept { const float r = maxGr; maxGr = 0.0f; return r; }

private:
    // soft-knee downward compression curve; returns positive dB of reduction
    static float gainComputer (float levelDb, float thr, float r, float knee) noexcept
    {
        const float over = levelDb - thr;
        if (2.0f * over < -knee) return 0.0f;
        if (2.0f * std::abs (over) <= knee)
        {
            const float t = over + knee * 0.5f;
            return (1.0f - 1.0f / r) * t * t / (2.0f * knee);
        }
        return (1.0f - 1.0f / r) * over;
    }

    void processVox (float* const* ch, int numCh, int n, float amount01) noexcept
    {
        const float a = clamp01 (amount01);
        const bool active = a > 0.0005f;
        // one knob -> threshold, ratio, knee, expander, makeup together
        const float thr = -6.0f - 22.0f * a;
        const float r = 1.5f + 3.0f * a;
        const float knee = 9.0f;
        const float expRatio = 1.0f + 3.0f * a;           // up to 1:4 downward
        const float expRange = 24.0f * a;                 // max dB of expansion

        const float rmsK = onePoleCoeff (0.010f, sr);
        const float peakRel = onePoleCoeff (0.050f, sr);
        const float slowK = onePoleCoeff (1.5f, sr);
        const float expClose = onePoleCoeff (0.060f, sr), expOpen = onePoleCoeff (0.003f, sr);
        const float ceiling = dbToGain (-0.8f);
        const float limRel = onePoleCoeff (0.060f, sr);

        for (int i = 0; i < n; ++i)
        {
            float peak = 0.0f;
            for (int c = 0; c < numCh; ++c) peak = std::max (peak, std::abs (ch[c][i]));

            // RMS with a touch of peak
            rmsState = peak * peak + rmsK * (rmsState - peak * peak);
            peakHold = peak > peakHold ? peak : peak + peakRel * (peakHold - peak);
            const float rmsDb = 10.0f * std::log10 (rmsState + 1.0e-12f) + 3.0f;
            const float pkDb = gainToDb (peakHold);
            const float levelDb = std::max (rmsDb, pkDb - 6.0f);

            float target = active ? gainComputer (levelDb, thr, r, knee) : 0.0f;

            // program-dependent times: spiky (high crest) => faster attack;
            // long sustained reduction => slower release
            const float crest = std::clamp ((pkDb - rmsDb) / 12.0f, 0.0f, 1.0f);
            const float atkMs = lerp (22.0f, 2.0f, crest);

            // long-term level of the *singing* (gaps don't drag it down) and the
            // average gain reduction while singing -> auto makeup that keeps the
            // perceived level roughly where it was with Smooth at zero
            const bool singing = rmsDb > activeDb - 15.0f;
            if (singing)
            {
                activeDb = rmsDb + slowK * (activeDb - rmsDb);
                // energy in vs energy after compression (pre-makeup), while singing
                const float gc = dbToGain (-grDb);
                const float e = peak * peak;
                inEnergy = e + slowK * (inEnergy - e);
                outEnergy = e * gc * gc + slowK * (outEnergy - e * gc * gc);
            }
            avgGr = 10.0f * std::log10 ((inEnergy + 1.0e-12f) / (outEnergy + 1.0e-12f));
            const float makeupDb = active ? std::clamp (avgGr, 0.0f, 24.0f) : 0.0f;
            const float makeup = dbToGain (makeupDb);
            const float expThr = std::min (thr - 6.0f, activeDb - 18.0f); // tracks below comp threshold and the voice
            const float relMs = 70.0f * (1.0f + std::min (avgGr, 12.0f) / 3.0f);
            const float k = target > grDb ? onePoleCoeff (atkMs * 0.001f, sr) : onePoleCoeff (relMs * 0.001f, sr);
            // gated release: in the gaps the gain reduction is held, so the
            // auto makeup never pulls the room/breaths up between phrases
            if (! (active && rmsDb < expThr && target < grDb))
                grDb = target + k * (grDb - target);

            // downward expander below expThr
            float expTarget = 0.0f;
            if (active && rmsDb < expThr)
                expTarget = std::min (expRange, (expThr - rmsDb) * (expRatio - 1.0f));
            expGrDb = expTarget + (expTarget > expGrDb ? expClose : expOpen) * (expGrDb - expTarget);

            makeupState = makeup + 0.999f * (makeupState - makeup);
            const float g = dbToGain (-(grDb + expGrDb)) * makeupState;

            // output peak for the limiter (linked)
            float outPk = 0.0f;
            for (int c = 0; c < numCh; ++c) outPk = std::max (outPk, std::abs (ch[c][i] * g));
            limEnv = outPk > limEnv ? outPk : outPk + limRel * (limEnv - outPk);
            const float limG = limEnv > ceiling ? ceiling / limEnv : 1.0f;

            for (int c = 0; c < numCh; ++c)
            {
                float y = ch[c][i] * g * limG;
                // soft knee into the ceiling (catches the instant-attack residue)
                const float ay = std::abs (y), kneeStart = ceiling * 0.85f;
                if (ay > kneeStart)
                {
                    const float over = (ay - kneeStart) / (ceiling - kneeStart);
                    y = std::copysign (kneeStart + (ceiling - kneeStart) * fastTanh (over), y);
                }
                ch[c][i] = y;
            }
            maxGr = std::max (maxGr, grDb + gainToDb (1.0f / limG));
        }
    }

    float sr = 44100.0f, rmsState = 0.0f, grDb = 0.0f, maxGr = 0.0f, makeupState = 1.0f;
    float avgGr = 0.0f, expGrDb = 0.0f, limEnv = 0.0f, peakHold = 0.0f, activeDb = -24.0f;
    float inEnergy = 0.0f, outEnergy = 0.0f;
};
} // namespace cb::dsp
