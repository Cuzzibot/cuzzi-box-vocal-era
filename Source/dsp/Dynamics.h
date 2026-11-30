#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
//==============================================================================
// TAME: split-band de-esser. Detects sibilance in a high band and only turns
// that band down: out = x - hp(x) * (1 - g). With no reduction it is a null.
class DeEsser
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        env.set (0.0005f, 0.06f, (float) sampleRate);
        freqSm.prepare ((float) sampleRate, 0.05f, 6500.0f);
        updateFilters (6500.0f);
        reset();
    }

    void reset() noexcept { detect.reset(); detect2.reset(); split.reset(); env.reset(); gr = 1.0f; }

    // amount01 = Tame macro. rangeDb = max reduction.
    void process (float* const* ch, int numCh, int n, float amount01, float freqHz, float rangeDb) noexcept
    {
        // Tame macro -> threshold + ratio together
        const float thresholdDb = -8.0f - 34.0f * amount01;
        const float slope = 1.0f - 1.0f / (2.0f + 6.0f * amount01);
        const bool active = amount01 > 0.0005f;
        freqSm.target = freqHz;

        for (int start = 0; start < n; start += 32)
        {
            const int len = std::min (32, n - start);
            const float before = freqSm.current;
            if (differs (freqSm.next (len), before)) updateFilters (freqSm.current);

            for (int i = start; i < start + len; ++i)
            {
                float peak = 0.0f;
                for (int c = 0; c < numCh; ++c)
                    peak = std::max (peak, std::abs (detect2.process (detect.process (ch[c][i], c), c)));

                const float e = env.process (peak);
                float target = 1.0f;
                if (active)
                {
                    const float over = gainToDb (e) - thresholdDb;
                    if (over > 0.0f) target = dbToGain (-std::min (rangeDb, over * slope));
                }
                gr = target + 0.995f * (gr - target);
                const float k = 1.0f - gr;
                for (int c = 0; c < numCh; ++c)
                {
                    const float hp = split.process (ch[c][i], c);
                    ch[c][i] -= hp * k;
                }
                maxReductionDb = std::max (maxReductionDb, -gainToDb (gr));
            }
        }
    }

    float takeMaxReductionDb() noexcept { const float r = maxReductionDb; maxReductionDb = 0.0f; return r; }

private:
    void updateFilters (float f) noexcept
    {
        detect.set (FType::HighPass, sr, f, 0.707);
        detect2.set (FType::Peak, sr, f * 1.2, 0.8, 4.0);
        split.set (FType::HighPass, sr, f * 0.85, 0.6);
    }

    double sr = 44100.0;
    Biquad detect, detect2, split;
    EnvFollower env;
    BlockSmoother freqSm;
    float gr = 1.0f, maxReductionDb = 0.0f;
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
