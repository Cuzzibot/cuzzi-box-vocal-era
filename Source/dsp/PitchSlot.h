#pragma once
#include <atomic>
#include <cstdint>

#include "DspUtil.h"
#include <vector>

namespace cb::dsp
{
// TUNE: pitch correction (our own design), right after the input trim so the
// whole chain hears the corrected voice.
//
//  * Detection: YIN on a decimated (~12 kHz) mono copy, 20 ms window, hop
//    ~3.3 ms, parabolic interpolation, voicing gate. The analysis centre sits
//    ~13-16 ms in the past, which is why the audio path is delayed by 16 ms:
//    the correction then lines up with the audio it was measured on (with a
//    longer window / shorter delay the shift lags vibrato and barely helps).
//  * Target: nearest enabled note of the key/scale mask (12-bit), with
//    hysteresis so notes don't flip between neighbours.
//  * Retune speed (ms): time constant of the correction, standard convention.
//    0 = hard snap (robotic, vibrato flattened). ~16 ms = tight pop. 80-200 ms
//    = natural (vibrato and slides ride on a slowly-corrected centre).
//    shift = target - smoothed(detected pitch).
//  * Humanize: softens correction of small deviations (keeps natural drift).
//  * Reference: A440 (default), manual offset, or AUTO. AUTO only shifts the
//    grid when the recording is clearly off concert pitch (~25 ct+ and tight);
//    a singer who is simply ~10-20 ct sharp is corrected to A440, not used as
//    a new reference. Chromatic fallback holds out-of-scale passing tones
//    instead of yanking them to the nearest scale degree.
//  * Shifter: dual-tap crossfaded delay line whose grain length tracks a
//    multiple of the detected period (pitch-synchronous -> no comb phasing on
//    sustained notes). Falls back to a clean pure delay when no shift is needed.
//  * Latency: fixed (16 ms), reported always so timing never jumps when TUNE
//    is switched; with TUNE off the path is a pure delay.
//  * Low-latency (TRACK) variant: 4.8 ms delay, 13.5 ms analysis window. The
//    dual-tap grain shifter needs ~1 period of delay *per side*, so TRACK uses
//    a single moving tap instead that jumps by exactly one detected period
//    (with a short crossfade) when it reaches either end of its 0..2L range.
//    Works for notes whose period fits (>= ~105 Hz, G#2); lower notes pass
//    uncorrected. The correction trails the audio it was measured on by a few
//    ms more, so hard snap is a little less tight on fast note changes.
class PitchSlot
{
public:
    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = (float) sampleRate;
        Lfull = std::max (16, (int) std::lround (0.016 * sampleRate));
        Llow = std::max (16, (int) std::lround (0.00483 * sampleRate));
        int size = 1;
        while (size < 2 * Lfull + 16) size <<= 1;
        mask = size - 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);

        dec = std::max (1, (int) std::lround (sampleRate / 12000.0));
        fsd = fs / (float) dec;
        Nfull = (int) (0.020f * fsd);
        Nlow = (int) (0.0135f * fsd);
        tauMax = (int) (fsd / 70.0f);
        tauMin = std::max (2, (int) (fsd / 1100.0f));
        hop = std::max (1, (int) (0.0033f * fsd));
        refDecay = std::exp (-((float) hop / fsd) / 4.0f); // ~4 s of held singing
        detSize = 1;
        while (detSize < Nfull + tauMax + 4) detSize <<= 1;
        det.assign ((size_t) detSize, 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        tapRing.assign ((size_t) kTapSize, TapFrame {});
        lp1.c = makeBiquad (FType::LowPass, sampleRate, 2200.0, 0.707);
        lp2.c = lp1.c;
        applyMode();
        reset();
    }

    // false = full quality (16 ms), true = low latency (4.5 ms). Call from the
    // audio thread between blocks (no allocation); the output should be faded
    // around the switch because the delay tap jumps.
    void setLowLatency (bool low) noexcept
    {
        if (low == lowLatency) return;
        lowLatency = low;
        applyMode();
        W = std::min (W, wMax); wTarget = std::min (wTarget, wMax);
        tapD = oldD = (float) L; xfade = 0.0f;
    }
    bool isLowLatency() const noexcept { return lowLatency; }

    void reset() noexcept
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        std::fill (det.begin(), det.end(), 0.0f);
        lp1.reset(); lp2.reset();
        wp = 0; detW = 0; decCount = 0; hopCount = 0;
        phase = 0.0f; W = wMax; wTarget = wMax; tapD = oldD = (float) L; xfade = 0.0f;
        shift = 0.0f; shiftTarget = 0.0f; mix = 0.0f; shiftSm = 0.0f; lastDip = 1.0f;
        tapAcc = TapFrame {}; tapN = 0;
        curTarget = -1; unvoicedHops = 0; autoRef = 0.0f; autoConf = 0.0f; autoEngaged = false; refC = refS = refW = 0.0f; lastMidi = 0.0f; centre = 0.0f; prevTau = -1.0f; detectedMidi = -1.0f; outMidi = -1.0f; voiced = false; periodic = false; formDbUsed = 0.0f;
        for (auto& f : formant) f.reset();
    }

    int getLatencySamples() const noexcept { return L; }
    int getLatencySamples (bool low) const noexcept { return low ? Llow : Lfull; }
    float getReferenceCents() const noexcept { return refSemis * 100.0f; }       // grid in use
    float getAutoReferenceCents() const noexcept { return autoRef * 100.0f; }    // singer's estimate
    float getAutoReferenceConfidence() const noexcept { return autoConf; }       // 0..1
    float getShiftSemitones() const noexcept { return shift; }
    bool isPeriodicNow() const noexcept { return periodic; } // this hop is pitched (no hold-over)
    float getPeriodSamples() const noexcept { return period; }  // detected period at the host rate

    // SMART TUNE assist (set by AUTO-FIX from the message thread via the
    // processor; plain values read once per block)
    //  hysteresis: how far (semitones) the pitch must move before the target
    //              note changes (0.62 default; higher = fewer flip-flops)
    //  transMs:    glide time for big target jumps (0 = instant snap)
    //  breathGuard: breathy / half-pitched frames are left uncorrected
    //  extraMask:  notes the singer clearly means that are added to the scale
    void setAssist (float hysteresis, float transMs, bool breathGuard, int extraMask) noexcept
    {
        hyst = std::clamp (hysteresis, 0.55f, 0.85f);
        transSec = std::clamp (transMs, 0.0f, 80.0f) * 0.001f;
        guardBreath = breathGuard;
        assistMask = extraMask & 0xFFF;
    }

    // Monitoring tap for SMART TUNE: decimated (~12 kHz) dry, tuned and
    // shifter-mix samples of channel 1, aligned. Written by the audio thread
    // into a preallocated ring (no locks); read on the message thread.
    struct TapFrame { float dry = 0.0f, wet = 0.0f, mix = 0.0f; };
    static constexpr int kTapSize = 1 << 18; // ~21 s at 12 kHz
    void setTapEnabled (bool e) noexcept { tapOn.store (e, std::memory_order_relaxed); }
    float getTapRate() const noexcept { return fsd; }
    uint32_t getTapWritePos() const noexcept { return tapWrite.load (std::memory_order_acquire); }
    const TapFrame& tapAt (uint32_t pos) const noexcept { return tapRing[(size_t) (pos & (kTapSize - 1))]; }
    float getDetectedMidiNote() const noexcept { return voiced ? detectedMidi : -1.0f; }
    float getCorrectedMidiNote() const noexcept { return voiced ? detectedMidi + shift : -1.0f; }

    // refMode: 0 = A440 grid, 1 = auto (the singer's own reference, estimated
    // from their held notes), 2 = manual offset refCents
    void process (float* const* ch, int numCh, int n, bool on, int noteMask, float retuneMs, float human01,
                  int refMode = 0, float refCentsManual = 0.0f) noexcept
    {
        // AUTO: only adopt a shifted grid for a clearly off-concert recording.
        if (std::abs (autoRef) > 0.25f && autoConf > 0.30f) autoEngaged = true;
        if (std::abs (autoRef) < 0.18f || autoConf < 0.18f) autoEngaged = false;
        const float autoGrid = autoEngaged ? autoRef : 0.0f;
        refSemis = refMode == 1 ? autoGrid : refMode == 2 ? std::clamp (refCentsManual, -50.0f, 50.0f) * 0.01f : 0.0f;
        noteMask &= 0xFFF;
        if (noteMask == 0) noteMask = 0xFFF;
        // Retune (ms) is the time constant of the *note centre*. 0 ms still has a
        // 1.5 ms floor so the shifter never zipper-clicks; vibrato is already gone.
        const float tauCentre = std::max (0.0015f, std::clamp (retuneMs, 0.0f, 250.0f) * 0.001f);
        const float kCentre = std::exp (-((float) hop / fsd) / tauCentre);
        const float kShift = onePoleCoeff (0.004f, fs); // de-zipper only
        const float kMix = onePoleCoeff (0.008f, fs);
        const float kW = onePoleCoeff (0.03f, fs);
        // Built-in note-change glide (not just AUTO-FIX): none on hard snap.
        if (transSec <= 0.0f && retuneMs >= 4.0f)
            transSec = std::min (0.025f, retuneMs * 0.00035f);
        // Formant shelf: upward shifts brighten, so tilt the wet the other way.
        const float formDb = std::clamp (-1.15f * shift, -6.0f, 6.0f);
        if (std::abs (formDb - formDbUsed) > 0.15f)
        {
            formDbUsed = formDb;
            const auto fc = makeBiquad (FType::HighShelf, (double) fs, 2800.0, 0.7, (double) formDb);
            for (auto& f : formant) f.c = fc;
        }

        for (int i = 0; i < n; ++i)
        {
            // write + detection feed
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) { buf[(size_t) c][(size_t) wp] = ch[c][i]; mono += ch[c][i]; }
            mono /= (float) numCh;
            const float f = lp2.process (lp1.process (mono, 0), 0);
            if (++decCount >= dec)
            {
                decCount = 0;
                det[(size_t) detW] = f;
                detW = (detW + 1) & (detSize - 1);
                if (++hopCount >= hop) { hopCount = 0; analyse (noteMask, human01, kCentre); if (! on) shiftTarget = 0.0f; } // detector always runs (voicing for TAME, REF learning)
            }

            shift = shiftTarget + kShift * (shift - shiftTarget);
            // shift only periodic (voiced) frames; consonants, breaths and plosives
            // pass through the clean delay so transients aren't doubled or moved
            const bool fits = ! lowLatency || period <= (float) (2 * L - 8);
            const bool clear = ! guardBreath || lastDip < 0.2f; // breathy frames stay natural
            const float wantMix = (periodic && fits && clear && std::abs (shift) > 0.004f) ? 1.0f : 0.0f;
            mix = wantMix + kMix * (mix - wantMix);
            W = wTarget + kW * (W - wTarget);

            const float ratio = std::exp2 (shift / 12.0f);
            if (lowLatency)
            {
                processLowSample (ch, numCh, i, ratio);
                pushTap (buf[0][(size_t) ((wp - L) & mask)], ch[0][i]);
                wp = (wp + 1) & mask;
                continue;
            }
            phase += (1.0f - ratio) / W;
            phase -= std::floor (phase);
            const float p2 = phase + 0.5f - std::floor (phase + 0.5f);
            const float d1 = (float) L + (phase - 0.5f) * W;
            const float d2 = (float) L + (p2 - 0.5f) * W;
            const float s1 = std::sin (kPi * phase), s2 = std::sin (kPi * p2);
            const float g1 = s1 * s1, g2 = s2 * s2;

            for (int c = 0; c < numCh; ++c)
            {
                const auto& b = buf[(size_t) c];
                const float dry = b[(size_t) ((wp - L) & mask)];
                float y = dry;
                if (mix > 1.0e-4f)
                {
                    float sh = g1 * read (b, d1) + g2 * read (b, d2);
                    sh = formant[(size_t) c].process (sh, 0);
                    y = dry + mix * (sh - dry);
                }
                else
                    formant[(size_t) c].process (dry, 0); // keep filter state continuous
                ch[c][i] = y;
            }
            pushTap (buf[0][(size_t) ((wp - L) & mask)], ch[0][i]);
            wp = (wp + 1) & mask;
        }
    }

private:
    inline void pushTap (float dry, float wet) noexcept
    {
        if (! tapOn.load (std::memory_order_relaxed)) return;
        tapAcc.dry += dry; tapAcc.wet += wet; tapAcc.mix += mix;
        if (++tapN >= dec)
        {
            const float g = 1.0f / (float) tapN;
            const uint32_t w = tapWrite.load (std::memory_order_relaxed);
            tapRing[(size_t) (w & (kTapSize - 1))] = { tapAcc.dry * g, tapAcc.wet * g, tapAcc.mix * g };
            tapWrite.store (w + 1, std::memory_order_release);
            tapAcc = TapFrame {}; tapN = 0;
        }
    }
    // TRACK shifter: one tap moving at (1 - ratio) samples/sample inside
    // [2, 2L-2]; at an end it jumps by one period (seamless on periodic sound)
    // and the old position fades out over a short crossfade.
    void processLowSample (float* const* ch, int numCh, int i, float ratio) noexcept
    {
        if (mix <= 1.0e-4f) { tapD = (float) L; xfade = 0.0f; } // re-centre while idle
        else
        {
            tapD += 1.0f - ratio;
            if (xfade > 0.0f) oldD += 1.0f - ratio;
            const float P = std::max (8.0f, period);
            const float lo = 2.0f, hi = (float) (2 * L - 3);
            if ((tapD < lo && tapD + P <= hi) || (tapD > hi && tapD - P >= lo))
            {
                oldD = tapD;
                tapD += tapD < lo ? P : -P;
                xfLen = std::clamp (P * 0.25f, 16.0f, 96.0f);
                xfade = 1.0f;
            }
            tapD = std::clamp (tapD, lo, hi);
            oldD = std::clamp (oldD, lo, hi);
        }
        const float xg = xfade > 0.0f ? 0.5f - 0.5f * std::cos (kPi * xfade) : 0.0f; // old tap weight
        for (int c = 0; c < numCh; ++c)
        {
            const auto& b = buf[(size_t) c];
            const float dry = b[(size_t) ((wp - L) & mask)];
            float y = dry;
            if (mix > 1.0e-4f)
            {
                float sh = read (b, tapD);
                if (xg > 0.0f) sh = xg * read (b, oldD) + (1.0f - xg) * sh;
                sh = formant[(size_t) c].process (sh, 0);
                y = dry + mix * (sh - dry);
            }
            else
                formant[(size_t) c].process (dry, 0);
            ch[c][i] = y;
        }
        if (xfade > 0.0f) xfade = std::max (0.0f, xfade - 1.0f / xfLen);
    }

    void applyMode() noexcept
    {
        L = lowLatency ? Llow : Lfull;
        N = lowLatency ? Nlow : Nfull;
        tauMax = std::min ((int) (fsd / (lowLatency ? 75.0f : 70.0f)), (int) diff.size() - 2);
        wMax = 2.0f * ((float) L - 2.0f);
    }

    float read (const std::vector<float>& b, float d) const noexcept
    {
        const float pos = (float) wp - d;
        const float fl = std::floor (pos);
        const int i0 = (int) fl;
        const float t = pos - fl;
        // 4-point cubic (Hermite)
        const float xm1 = b[(size_t) ((i0 - 1) & mask)], x0 = b[(size_t) (i0 & mask)];
        const float x1 = b[(size_t) ((i0 + 1) & mask)], x2 = b[(size_t) ((i0 + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    void analyse (int noteMask, float human01, float kCentre) noexcept
    {
        // window: the newest N samples, compared against copies tau samples
        // older (so the analysis centre is ~N/2 + tau/2 in the past, not N/2 + tauMax)
        const int start = (detW - N) & (detSize - 1);
        auto x = [&] (int k) { return det[(size_t) ((start + k) & (detSize - 1))]; };
        float energy = 0.0f;
        for (int k = 0; k < N; ++k) energy += x (k) * x (k);
        const float rms = std::sqrt (energy / (float) N);

        // sibilant / breath: high zero-crossing rate and lots of HF — pass through
        int zc = 0; float hf = 0.0f, px = x (0);
        for (int k = 1; k < N; ++k)
        {
            const float xk = x (k);
            hf += (xk - px) * (xk - px);
            if (xk * px < 0.0f) ++zc;
            px = xk;
        }
        const bool sibilant = rms > 0.003f && (float) zc > 0.18f * (float) N && hf > 0.45f * energy;

        float tauEst = -1.0f;
        if (rms > 0.003f && ! sibilant)
        {
            float running = 0.0f;
            diff[0] = 1.0f;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                float s = 0.0f;
                for (int k = 0; k < N; ++k) { const float d = x (k) - x (k - tau); s += d * d; }
                running += s;
                diff[(size_t) tau] = running > 0.0f ? s * (float) tau / running : 1.0f;
            }
            // first dip under the threshold (classic YIN); otherwise accept the
            // global minimum when it is still clearly periodic (breathy voices)
            int pick = -1;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (diff[(size_t) tau] < 0.15f)
                {
                    while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                    pick = tau;
                    break;
                }
            if (pick < 0)
            {
                int best = tauMin;
                for (int tau = tauMin; tau < tauMax; ++tau)
                    if (diff[(size_t) tau] < diff[(size_t) best]) best = tau;
                if (diff[(size_t) best] < 0.28f && best + 1 < tauMax) pick = best;
            }
            // prefer the shorter period if a half-tau dip is almost as deep (octave-down error)
            if (pick >= 2 * tauMin)
            {
                int half = pick / 2;
                while (half - 1 >= tauMin && diff[(size_t) half - 1] < diff[(size_t) half]) --half;
                while (half + 1 < tauMax && diff[(size_t) half + 1] < diff[(size_t) half]) ++half;
                if (half >= tauMin && diff[(size_t) half] < 0.22f
                    && diff[(size_t) half] <= diff[(size_t) pick] * 1.8f)
                    pick = half;
            }
            // stick to the previous period across an octave jump unless the new dip is clearly better
            if (pick > 0 && prevTau > 0.0f)
            {
                const int prev = std::clamp ((int) std::lround (prevTau), tauMin, tauMax - 1);
                const float ratio = (float) pick / prevTau;
                const bool octJump = (ratio > 1.7f && ratio < 2.35f) || (ratio > 0.42f && ratio < 0.59f);
                if (octJump && diff[(size_t) prev] < 0.25f && diff[(size_t) prev] <= diff[(size_t) pick] * 1.4f)
                    pick = prev;
            }
            if (pick > 0)
            {
                const float a = diff[(size_t) pick - 1], b = diff[(size_t) pick], c = diff[(size_t) pick + 1];
                const float den = a - 2.0f * b + c;
                tauEst = (float) pick + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f);
                lastDip = b;
            }
        }

        periodic = tauEst > 0.0f;
        if (tauEst <= 0.0f)
        {
            // short dropouts (consonants, breathy frames) keep the last shift so
            // slow speeds don't sag back to the uncorrected pitch mid-note
            if (++unvoicedHops * hop > (int) (0.12f * fsd))
            {
                voiced = false;
                shiftTarget = 0.0f;
            }
            return;
        }
        const float hz = fsd / tauEst;
        const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
        updateAutoReference (midi);
        if (! voiced || unvoicedHops * hop > (int) (0.05f * fsd) || std::abs (midi - centre) > 5.0f)
            centre = midi; // new phrase or octave jump: start the centre on the note
        else
            centre = midi + kCentre * (centre - midi);
        unvoicedHops = 0;
        voiced = true;
        detectedMidi = midi;
        prevTau = tauEst;

        // nearest enabled note on the (reference-shifted) grid, with hysteresis.
        // Chromatic fallback: a clearly intended passing tone (close to a black-key
        // / out-of-scale semitone, far from the scale) is held, not yanked.
        const int fullMask = noteMask | assistMask;
        auto allowed = [&] (int m) { return ((fullMask >> (((m % 12) + 12) % 12)) & 1) != 0; };
        const float rel = centre - refSemis; // pitch on the singer's grid
        int nAllow = 0; for (int b = 0; b < 12; ++b) nAllow += (fullMask >> b) & 1;
        const bool scaleOpen = nAllow >= 5 && nAllow < 12; // diatonic (not chromatic, not a 1-note MIDI lock)

        int chrom = (int) std::lround (rel);
        float scaleD = 99.0f; int scaleBest = chrom;
        for (int m = (int) std::lround (rel) - 6; m <= (int) std::lround (rel) + 6; ++m)
            if (allowed (m) && std::abs ((float) m - rel) < scaleD) { scaleD = std::abs ((float) m - rel); scaleBest = m; }
        const bool passing = scaleOpen && ! allowed (chrom)
                             && std::abs (rel - (float) chrom) < 0.22f && scaleD > 0.40f;
        auto targetOk = [&] (int m) { return allowed (m) || (passing && m == chrom); };
        if (curTarget < 0 || ! targetOk (curTarget) || std::abs (rel - (float) curTarget) > hyst)
            curTarget = passing ? chrom : scaleBest;
        float dev = (float) curTarget - rel;
        dev *= 1.0f - human01 * 0.85f * std::exp (-(dev * dev) / (0.15f * 0.15f)); // spare drift within ~15 ct
        dev = std::clamp (dev, -6.0f, 6.0f);
        // transition smoothing: big jumps (note changes) glide instead of stepping
        if (transSec > 0.0f && (gliding || std::abs (dev - shiftSm) > 0.35f))
        {
            shiftSm = dev + std::exp (-((float) hop / fsd) / transSec) * (shiftSm - dev);
            gliding = std::abs (dev - shiftSm) > 0.02f;
        }
        else
        {
            shiftSm = dev; gliding = false;
        }
        shiftTarget = shiftSm;

        // pitch-synchronous grain: W = 2k periods, <= wMax
        const float P = fs / hz;
        period = P;
        const float k = std::floor (wMax / (2.0f * P));
        wTarget = k >= 1.0f ? 2.0f * k * P : wMax;
    }

    // Singer's reference estimate: circular mean of the fractional semitone of
    // steady (held) frames, ~4 s memory of singing. A singer who is consistently
    // N cents off A440 gives a tight cluster at N; a sloppy one gives a weak
    // resultant (low confidence) and the estimate barely moves.
    void updateAutoReference (float midi) noexcept
    {
        const bool steady = voiced && std::abs (midi - lastMidi) < 0.03f; // < 3 ct per hop
        lastMidi = midi;
        if (! steady) return;
        const float frac = midi - std::round (midi);
        const float a = 2.0f * kPi * frac;
        const float k = refDecay;
        refC = k * refC + (1.0f - k) * std::cos (a);
        refS = k * refS + (1.0f - k) * std::sin (a);
        refW = k * refW + (1.0f - k);
        const float R = std::sqrt (refC * refC + refS * refS) / std::max (1.0e-6f, refW);
        autoConf = refW > 0.1f ? R : R * refW * 10.0f; // ramp in over the first ~half second of held notes
        if (autoConf < 0.18f) return; // real voices (slides, vibrato) give R ~0.2-0.4; random pitch ~0.05
        float est = std::atan2 (refS, refC) / (2.0f * kPi); // -0.5..0.5 semitones
        // Same naming as A440 / AUTO KEY: the offset lives in -50..+50 ct (so a
        // singer 46 ct sharp is "G +46", not "G# -54", and key chips match the
        // keyboard). Small hysteresis (+/-58 ct) so a singer right at the
        // quarter-tone boundary doesn't flip the note names back and forth.
        while (est - autoRef > 0.5f) est -= 1.0f;
        while (est - autoRef < -0.5f) est += 1.0f;
        autoRef += (est - autoRef) * 0.05f;
        if (autoRef > 0.58f) autoRef -= 1.0f;
        if (autoRef < -0.58f) autoRef += 1.0f;
    }

    struct Lp { BiquadCoeffs c; float s1 = 0, s2 = 0;
        float process (float x, int) noexcept { const float y = c.b0 * x + s1; s1 = c.b1 * x - c.a1 * y + s2; s2 = c.b2 * x - c.a2 * y; return y; }
        void reset() noexcept { s1 = s2 = 0; } };

    float fs = 48000.0f, fsd = 12000.0f, wMax = 1000.0f, W = 1000.0f, wTarget = 1000.0f;
    int L = 576, Lfull = 768, Llow = 216, mask = 2047, wp = 0;
    int Nfull = 240, Nlow = 162;
    bool lowLatency = false;
    float tapD = 216.0f, oldD = 216.0f, xfade = 0.0f, xfLen = 32.0f, period = 400.0f;
    std::array<std::vector<float>, kMaxCh> buf;
    int dec = 4, N = 480, tauMax = 184, tauMin = 10, hop = 64, detSize = 1024, detW = 0, decCount = 0, hopCount = 0;
    std::vector<float> det, diff;
    Lp lp1, lp2;
    float phase = 0.0f, shift = 0.0f, shiftTarget = 0.0f, mix = 0.0f;
    int curTarget = -1, unvoicedHops = 0;
    float refSemis = 0.0f, autoRef = 0.0f, autoConf = 0.0f, refC = 0.0f, refS = 0.0f, refW = 0.0f, lastMidi = 0.0f, refDecay = 0.999f, prevTau = -1.0f, formDbUsed = 0.0f;
    bool autoEngaged = false;
    std::array<Lp, kMaxCh> formant;
    float centre = 0.0f;
    float hyst = 0.62f, transSec = 0.0f, shiftSm = 0.0f, lastDip = 1.0f;
    bool guardBreath = false, gliding = false;
    int assistMask = 0;
    std::vector<TapFrame> tapRing;
    TapFrame tapAcc;
    int tapN = 0;
    std::atomic<uint32_t> tapWrite { 0 };
    std::atomic<bool> tapOn { false };
    float detectedMidi = -1.0f, outMidi = -1.0f;
    bool voiced = false, periodic = false;
};
} // namespace cb::dsp
