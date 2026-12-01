#pragma once

#include "PitchSlot.h"
#include <array>
#include <cmath>
#include <vector>
#include <algorithm>
#include <climits>

namespace cb::dsp
{
// SMART TUNE / AUTO-FIX - message-thread monitor for TUNE.
//
// The audio thread only copies a decimated (~12 kHz) dry / tuned / shifter-mix
// stream into PitchSlot's ring. Here, off the audio thread, both streams are
// pitch-tracked (YIN, 10 ms hop) and compared:
//
//   residual    median distance of the TUNED pitch from the nearest scale note
//               on held notes (cents) - what the listener hears as "off"
//   warble      extra fast pitch jitter the tuner added (cents, out - in)
//   steps       sudden output pitch jumps that the singer didn't sing
//               (robotic stair-steps), per second of singing
//   flips       output note changes while the singer holds one note
//               (wrong-degree flip-flop), per second
//   wrongDeg    share of held frames where the singer sits clearly ON a note
//               outside the scale and gets dragged to another degree
//   breathShift share of breathy (half-pitched) frames the shifter touched
//
// AUTO-FIX turns those into small, bounded nudges (speed / humanize /
// hysteresis / transition glide / breath guard / scale relax) that relax back
// to neutral when the problem goes away. "LISTEN & FIX" collects a take and
// sets the real TUNE controls (key, scale, reference, speed, humanize).
class SmartTune
{
public:
    struct Stats
    {
        float residualCents = 0.0f, inputCents = 0.0f, warbleCents = 0.0f;
        float stepsPerSec = 0.0f, flipsPerSec = 0.0f, wrongDegPct = 0.0f, breathShiftPct = 0.0f;
        float voicedSec = 0.0f;
        int wrongPc = -1; // most-dragged pitch class
    };

    struct Assist
    {
        float speedTrim = 0.0f;   // added to TUNE speed (0..1 scale), -0.25..+0.1
        float humanTrim = 0.0f;   // added to HUMANIZE, 0..+0.3
        float hysteresis = 0.62f; // semitones, 0.62..0.80
        float transMs = 0.0f;     // 0..40
        bool breathGuard = false;
        int extraMask = 0;        // up to 2 extra pitch classes
    };

    enum Flag { kSlower = 1, kHuman = 2, kSticky = 4, kGlide = 8, kBreath = 16, kScale = 32, kFaster = 64 };

    struct TakeResult
    {
        bool ok = false;
        int key = 0, scale = 0;   // tuner scale index 0 major / 1 minor
        float refCents = 0.0f, refConf = 0.0f;
        float speed01 = 0.7f, human01 = 0.3f;
        float vibratoCents = 0.0f, slidePct = 0.0f;
        float medianOffCents = 0.0f; // input, vs its own best key/reference
        float voicedSec = 0.0f;
    };

    struct FramePub { float in = -1.0f, out = -1.0f, mix = 0.0f, clarity = 1.0f; };

    void prepare (float tapRate)
    {
        fs = tapRate;
        hopN = std::max (1, (int) std::lround (0.010f * fs));
        winN = (int) std::lround (0.032f * fs);
        tauMax = (int) (fs / 70.0f);
        tauMin = std::max (2, (int) (fs / 1100.0f));
        const int len = winN + tauMax + hopN + 8;
        int sz = 1; while (sz < len * 2) sz <<= 1;
        histD.assign ((size_t) sz, 0.0f); histW.assign ((size_t) sz, 0.0f); histM.assign ((size_t) sz, 0.0f);
        histMask = sz - 1;
        cmnd.assign ((size_t) tauMax + 2, 0.0f);
        frames.assign ((size_t) kWin, Frame {});
        take.reserve ((size_t) kTakeMax);
        reset();
    }

    void reset()
    {
        std::fill (histD.begin(), histD.end(), 0.0f); std::fill (histW.begin(), histW.end(), 0.0f); std::fill (histM.begin(), histM.end(), 0.0f);
        histPos = 0; sinceHop = 0; fCount = 0; fHead = 0;
        assist = Assist {}; flags = 0; stats = Stats {}; cleanSecs = 0; updates = 0; lastWrongPc = -1; lastSeen = 0;
        take.clear(); collecting = false;
    }

    void setGrid (int noteMask, float refSemis) noexcept { mask = noteMask & 0xFFF; if (mask == 0) mask = 0xFFF; ref = refSemis; }

    // pull everything new from the PitchSlot ring (call ~10-30x per second)
    void pull (const PitchSlot& p)
    {
        const uint32_t w = p.getTapWritePos();
        if (w - readPos > (uint32_t) (PitchSlot::kTapSize - 4096)) readPos = w - (uint32_t) (fs * 0.5f); // fell behind: skip
        for (; readPos != w; ++readPos)
        {
            const auto& t = p.tapAt (readPos);
            push (t.dry, t.wet, t.mix);
        }
    }

    // also usable directly (tests)
    void push (float dry, float wet, float mixv)
    {
        histD[(size_t) histPos] = dry; histW[(size_t) histPos] = wet; histM[(size_t) histPos] = mixv;
        histPos = (histPos + 1) & histMask;
        if (++sinceHop >= hopN) { sinceHop = 0; analyseFrame(); }
    }

    // once a second or so: recompute stats over the last ~4 s and (if on) move the assist
    void update (bool autoFixOn)
    {
        computeStats();
        if (! autoFixOn) { assist = Assist {}; flags = 0; return; }
        if (++updates <= 3 || stats.voicedSec < 2.0f) return; // warm-up / not enough singing yet - hold
        int f = 0;
        bool problem = false;
        // each problem has to show up in two updates running before anything moves
        int seen = 0;
        if (stats.warbleCents > 3.0f) seen |= kHuman;
        if (stats.stepsPerSec > 0.6f) seen |= kGlide;
        if (stats.flipsPerSec > 0.3f) seen |= kSticky;
        if (stats.breathShiftPct > 3.0f) seen |= kBreath;
        if (stats.residualCents > 18.0f && assist.humanTrim < 0.05f && stats.warbleCents < 2.0f && stats.stepsPerSec < 0.3f) seen |= kFaster;
        const int act = seen & lastSeen;
        lastSeen = seen;
        if (act & kHuman) { assist.humanTrim = std::min (0.30f, assist.humanTrim + 0.05f); assist.speedTrim = std::max (-0.25f, assist.speedTrim - 0.04f); problem = true; }
        if (act & kGlide) { assist.transMs = std::min (40.0f, assist.transMs + 8.0f); problem = true; }
        if (act & kSticky) { assist.hysteresis = std::min (0.72f, assist.hysteresis + 0.03f); problem = true; }
        if (act & kBreath) { assist.breathGuard = true; problem = true; }
        if (act & kFaster) { assist.speedTrim = std::min (0.10f, assist.speedTrim + 0.03f); problem = true; }
        // scale relax only when the same note is dragged in two updates running
        if (stats.wrongDegPct > 6.0f && stats.wrongPc >= 0 && stats.wrongPc == lastWrongPc && popcount (assist.extraMask) < 2) { assist.extraMask |= 1 << stats.wrongPc; problem = true; }
        lastWrongPc = stats.wrongDegPct > 6.0f ? stats.wrongPc : -1;
        if (problem) cleanSecs = 0;
        else if (++cleanSecs > 4)
        {
            // relax towards neutral, slowly
            assist.humanTrim *= 0.8f; assist.speedTrim *= 0.8f; assist.transMs *= 0.8f;
            assist.hysteresis = 0.62f + 0.8f * (assist.hysteresis - 0.62f);
            if (cleanSecs > 20) { assist.breathGuard = false; assist.extraMask = 0; }
        }
        if (assist.speedTrim < -0.02f) f |= kSlower;
        if (assist.speedTrim > 0.02f) f |= kFaster;
        if (assist.humanTrim > 0.02f) f |= kHuman;
        if (assist.hysteresis > 0.64f) f |= kSticky;
        if (assist.transMs > 2.0f) f |= kGlide;
        if (assist.breathGuard) f |= kBreath;
        if (assist.extraMask != 0) f |= kScale;
        flags = f;
    }

    const Stats& getStats() const noexcept { return stats; }
    const Assist& getAssist() const noexcept { return assist; }
    int getFlags() const noexcept { return flags; }

    // ---- LISTEN & FIX ----
    void beginTake() { take.clear(); collecting = true; }
    bool isCollecting() const noexcept { return collecting; }
    float takeVoicedSec() const noexcept
    {
        int v = 0; for (auto& t : take) v += t.in > 0.0f ? 1 : 0;
        return (float) v * (float) hopN / fs;
    }
    float takeSec() const noexcept { return (float) take.size() * (float) hopN / fs; }
    TakeResult finishTake()
    {
        collecting = false;
        return analyseTake (take, (float) hopN / fs);
    }

    // offline: pitch track a mono buffer at the tap rate (tests / tools)
    std::vector<float> trackPitch (const float* x, int n)
    {
        std::vector<float> out;
        for (int s = winN + tauMax; s + 1 < n; s += hopN)
        {
            float clar;
            out.push_back (yin ([&] (int k) { return x[s - winN - tauMax + k]; }, clar));
        }
        return out;
    }

    static TakeResult analyseTake (const std::vector<FramePub>& fr, float hopSec);

private:
    struct Frame { float in = -1.0f, out = -1.0f, mix = 0.0f, clarity = 1.0f; };
    static constexpr int kWin = 400;        // 4 s of frames
    static constexpr int kTakeMax = 3000;   // 30 s

    static int popcount (int m) { int c = 0; while (m) { c += m & 1; m >>= 1; } return c; }

    template <typename Get>
    float yin (Get x, float& clarity)
    {
        // x(k), k = 0 .. winN + tauMax - 1 (oldest first); returns MIDI or -1
        clarity = 1.0f;
        float e = 0.0f;
        for (int k = tauMax; k < winN + tauMax; ++k) e += x (k) * x (k);
        if (std::sqrt (e / (float) winN) < 0.003f) return -1.0f;
        float running = 0.0f;
        cmnd[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float s = 0.0f;
            for (int k = tauMax; k < winN + tauMax; ++k) { const float d = x (k) - x (k - tau); s += d * d; }
            running += s;
            cmnd[(size_t) tau] = running > 0.0f ? s * (float) tau / running : 1.0f;
        }
        int pick = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (cmnd[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                pick = tau; break;
            }
        if (pick < 0)
        {
            int best = tauMin;
            for (int tau = tauMin; tau < tauMax; ++tau) if (cmnd[(size_t) tau] < cmnd[(size_t) best]) best = tau;
            if (cmnd[(size_t) best] < 0.35f && best + 1 < tauMax) pick = best;
        }
        if (pick <= 0) return -1.0f;
        const float a = cmnd[(size_t) pick - 1], b = cmnd[(size_t) pick], c = cmnd[(size_t) pick + 1];
        const float den = a - 2.0f * b + c;
        const float tau = (float) pick + (std::abs (den) > 1.0e-9f ? 0.5f * (a - c) / den : 0.0f);
        clarity = b;
        return 69.0f + 12.0f * std::log2 ((fs / tau) / 440.0f);
    }

    void analyseFrame()
    {
        const int start = (histPos - winN - tauMax) & histMask;
        Frame f;
        float clD, clW;
        f.in = yin ([&] (int k) { return histD[(size_t) ((start + k) & histMask)]; }, clD);
        f.out = yin ([&] (int k) { return histW[(size_t) ((start + k) & histMask)]; }, clW);
        float m = 0.0f;
        for (int k = 0; k < hopN; ++k) m += histM[(size_t) ((histPos - 1 - k) & histMask)];
        f.mix = m / (float) hopN;
        f.clarity = clD;
        frames[(size_t) fHead] = f;
        fHead = (fHead + 1) % kWin;
        fCount = std::min (fCount + 1, kWin);
        if (collecting && (int) take.size() < kTakeMax) take.push_back ({ f.in, f.out, f.mix, f.clarity });
    }

    bool allowed (int m) const noexcept { return ((mask >> (((m % 12) + 12) % 12)) & 1) != 0; }
    float distToGrid (float midi) const noexcept
    {
        const float r = midi - ref;
        float best = 99.0f;
        for (int m = (int) std::floor (r) - 6; m <= (int) std::ceil (r) + 6; ++m)
            if (allowed (m)) best = std::min (best, std::abs (r - (float) m));
        return best;
    }

    void computeStats()
    {
        Stats s;
        if (fCount < 12) { stats = s; return; }
        std::vector<float> res, inErr;
        res.reserve ((size_t) fCount); inErr.reserve ((size_t) fCount);
        double warbO = 0.0, warbI = 0.0; int warbN = 0, steps = 0, flips = 0, wrong = 0, held = 0, breathy = 0, breathyShift = 0, voiced = 0;
        std::array<int, 12> wrongHist {};
        int runNote = INT_MIN, prevRunNote = INT_MIN, runLen = 0;
        auto at = [&] (int i) -> const Frame& { return frames[(size_t) ((fHead - fCount + i + kWin) % kWin)]; };
        for (int i = 2; i < fCount; ++i)
        {
            const Frame& f = at (i); const Frame& p = at (i - 1); const Frame& pp = at (i - 2);
            if (f.in <= 0.0f || f.out <= 0.0f) { if (f.in > 0.0f && f.clarity > 0.15f) ++breathy; continue; }
            ++voiced;
            if (f.clarity > 0.15f) { ++breathy; if (f.mix > 0.5f) ++breathyShift; }
            // held: input steady over the last 8 frames (80 ms)
            bool isHeld = i >= 8;
            if (isHeld)
            {
                float lo = 1e9f, hi = -1e9f;
                for (int k = 0; k < 8; ++k) { const float v = at (i - k).in; if (v <= 0.0f) { isHeld = false; break; } lo = std::min (lo, v); hi = std::max (hi, v); }
                isHeld = isHeld && hi - lo < 0.45f;
            }
            if (p.in > 0.0f && p.out > 0.0f)
            {
                const float dOut = std::abs (f.out - p.out), dIn = std::abs (f.in - p.in);
                if (dOut > 0.6f && dOut < 2.5f && dIn < 0.25f) ++steps; // (bigger = octave slip of the tracker)
            }
            // flip-flop: while the singer holds a note the output goes A -> B -> A
            // (B lasting 30-300 ms)
            if (isHeld)
            {
                const int on = (int) std::lround (f.out - ref);
                if (on != runNote)
                {
                    if (runNote != INT_MIN && on == prevRunNote && runLen >= 3 && runLen <= 30) ++flips;
                    prevRunNote = runNote; runNote = on; runLen = 1;
                }
                else ++runLen;
            }
            else { runNote = prevRunNote = INT_MIN; runLen = 0; }
            if (isHeld)
            {
                ++held;
                res.push_back (distToGrid (f.out) * 100.0f);
                inErr.push_back (distToGrid (f.in) * 100.0f);
                if (pp.out > 0.0f && p.out > 0.0f && pp.in > 0.0f && p.in > 0.0f)
                {
                    const float jo = f.out - 2.0f * p.out + pp.out, ji = f.in - 2.0f * p.in + pp.in;
                    warbO += (double) jo * jo; warbI += (double) ji * ji; ++warbN;
                }
                const float r = f.in - ref;
                const int near = (int) std::lround (r);
                if (std::abs (r - (float) near) < 0.25f && ! allowed (near) && std::abs (f.out - f.in) > 0.5f)
                { ++wrong; ++wrongHist[(size_t) (((near % 12) + 12) % 12)]; }
            }
        }
        const float vsec = (float) voiced * (float) hopN / fs;
        s.voicedSec = vsec;
        auto median = [] (std::vector<float>& v) { if (v.empty()) return 0.0f; std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end()); return v[v.size() / 2]; };
        s.residualCents = median (res);
        s.inputCents = median (inErr);
        // extra fast jitter of the tuned pitch over the sung pitch (rms of the 2nd difference, cents)
        s.warbleCents = warbN > 0 ? (float) (100.0 * (std::sqrt (warbO / warbN) - std::sqrt (warbI / warbN))) : 0.0f;
        s.stepsPerSec = vsec > 0.2f ? (float) steps / vsec : 0.0f;
        s.flipsPerSec = vsec > 0.2f ? (float) flips / vsec : 0.0f;
        s.wrongDegPct = held > 0 ? 100.0f * (float) wrong / (float) held : 0.0f;
        s.breathShiftPct = voiced > 0 ? 100.0f * (float) breathyShift / (float) voiced : 0.0f;
        int bi = 0; for (int k = 1; k < 12; ++k) if (wrongHist[(size_t) k] > wrongHist[(size_t) bi]) bi = k;
        s.wrongPc = wrongHist[(size_t) bi] > 0 ? bi : -1;
        stats = s;
    }

    float fs = 12000.0f, ref = 0.0f;
    int hopN = 120, winN = 384, tauMax = 171, tauMin = 10, mask = 0xFFF;
    std::vector<float> histD, histW, histM, cmnd;
    int histMask = 0, histPos = 0, sinceHop = 0;
    std::vector<Frame> frames;
    int fCount = 0, fHead = 0, cleanSecs = 0, flags = 0, lastWrongPc = -1, updates = 0, lastSeen = 0;
    uint32_t readPos = 0;
    Assist assist;
    Stats stats;
    std::vector<FramePub> take;
    bool collecting = false;
};

// LISTEN & FIX: key from a duration-weighted pitch-class histogram of held
// notes (on the singer's own reference), reference from the circular mean of
// held-note cents, speed / humanize from vibrato depth and slide share.
inline SmartTune::TakeResult SmartTune::analyseTake (const std::vector<FramePub>& fr, float hopSec)
{
    TakeResult r;
    std::vector<float> in;
    for (auto& f : fr) in.push_back (f.in);
    const int n = (int) in.size();
    int voiced = 0;
    for (float v : in) voiced += v > 0.0f ? 1 : 0;
    r.voicedSec = (float) voiced * hopSec;
    if (r.voicedSec < 2.0f) return r;
    // held frames
    std::vector<char> held ((size_t) n, 0);
    for (int i = 6; i < n; ++i)
    {
        float lo = 1e9f, hi = -1e9f; bool ok = true;
        for (int k = 0; k < 7; ++k) { const float v = in[(size_t) (i - k)]; if (v <= 0.0f) { ok = false; break; } lo = std::min (lo, v); hi = std::max (hi, v); }
        held[(size_t) i] = ok && hi - lo < 0.5f;
    }
    // reference: circular mean of fractional semitones
    double c = 0.0, s = 0.0; int hn = 0;
    for (int i = 0; i < n; ++i)
        if (held[(size_t) i]) { const double a = 2.0 * 3.14159265358979 * (in[(size_t) i] - std::round (in[(size_t) i])); c += std::cos (a); s += std::sin (a); ++hn; }
    if (hn < 20) return r;
    const float refS = (float) (std::atan2 (s, c) / (2.0 * 3.14159265358979));
    r.refConf = (float) (std::sqrt (c * c + s * s) / hn);
    r.refCents = refS * 100.0f;
    // pitch-class histogram on that reference
    std::array<double, 12> pc {};
    for (int i = 0; i < n; ++i)
        if (held[(size_t) i]) { const int m = (int) std::lround (in[(size_t) i] - refS); pc[(size_t) (((m % 12) + 12) % 12)] += 1.0; }
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    auto corr = [&] (const double* prof, int key)
    {
        double mx = 0, my = 0; for (int k = 0; k < 12; ++k) { mx += pc[(size_t) k]; my += prof[k]; } mx /= 12; my /= 12;
        double sxy = 0, sxx = 0, syy = 0;
        for (int k = 0; k < 12; ++k) { const double x = pc[(size_t) ((k + key) % 12)] - mx, y = prof[k] - my; sxy += x * y; sxx += x * x; syy += y * y; }
        return sxy / std::sqrt (sxx * syy + 1e-12);
    };
    double best = -2.0;
    for (int k = 0; k < 12; ++k)
        for (int sc = 0; sc < 2; ++sc)
        { const double v = corr (sc == 0 ? maj : mnr, k); if (v > best) { best = v; r.key = k; r.scale = sc; } }
    // vibrato depth: held-frame deviation from a 150 ms moving average
    double vib = 0.0; int vn = 0, slides = 0, vt = 0;
    for (int i = 7; i < n - 7; ++i)
    {
        if (in[(size_t) i] <= 0.0f || in[(size_t) i - 1] <= 0.0f) continue;
        ++vt;
        if (std::abs (in[(size_t) i] - in[(size_t) i - 1]) > 0.08f) ++slides;
        if (! held[(size_t) i]) continue;
        double m = 0; int mc = 0;
        for (int k = -7; k <= 7; ++k) if (in[(size_t) (i + k)] > 0.0f) { m += in[(size_t) (i + k)]; ++mc; }
        vib += std::abs (in[(size_t) i] - m / mc) * 100.0; ++vn;
    }
    r.vibratoCents = vn > 0 ? (float) (vib / vn) : 0.0f;
    r.slidePct = vt > 0 ? 100.0f * (float) slides / (float) vt : 0.0f;
    // more vibrato / slides -> gentler, more human; steady singer -> firmer
    r.speed01 = std::clamp ((12.0f + 2.0f * r.vibratoCents + 0.5f * r.slidePct) * 0.01f, 0.0f, 1.2f); // *100 = ms
    r.human01 = std::clamp (0.10f + 0.006f * r.vibratoCents, 0.10f, 0.35f);
    // median off-key of the input on that key/reference
    std::vector<float> off;
    for (int i = 0; i < n; ++i)
        if (held[(size_t) i]) { const float v = in[(size_t) i] - refS; off.push_back (std::abs (v - std::round (v)) * 100.0f); }
    std::nth_element (off.begin(), off.begin() + (long) off.size() / 2, off.end());
    r.medianOffCents = off[off.size() / 2];
    r.ok = true;
    return r;
}
} // namespace cb::dsp
