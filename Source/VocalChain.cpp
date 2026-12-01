#include "VocalChain.h"

namespace cb
{
void VocalChain::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    sr = sampleRate;
    maxBlock = std::max (1, maxBlockSize);
    numCh = juce::jlimit (1, 2, numChannels);

    pitch.prepare (sr, maxBlock);
    rider.prepare (sr);
    mic.prepare (sr);
    deesser.prepare (sr);
    res.prepare (sr);
    comp.prepare (sr);
    sat.prepare (sr, maxBlock, numCh);
    tone.prepare (sr);
    duckKey.prepare (sr);
    echo.prepare (sr);
    space.prepare (sr);
    width.prepare (sr);
    limiter.prepare (sr);
    limiter.setLowLatency (trackMode);

    chainFull = pitch.getLatencySamples (false) + sat.getLatencySamples (false) + width.getLatencySamples();
    chainLow  = pitch.getLatencySamples (true)  + sat.getLatencySamples (true)  + width.getLatencySamples();
    latencyFull = chainFull + limiter.getLatencySamples (false);
    latencyLow  = chainLow + limiter.getLatencySamples (true);
    latency = trackMode ? latencyLow : latencyFull;
    chainLatency = trackMode ? chainLow : chainFull;

    for (auto& d : dryLine) d.resize (std::max (latencyFull, latencyLow) + 8);
    dryBuf.setSize (2, maxBlock, false, true, false);
    fxIn.setSize (2, maxBlock, false, true, false);
    echoBuf.setSize (2, maxBlock, false, true, false);
    key.assign ((size_t) maxBlock, 0.0f);
    sibEvent.assign ((size_t) maxBlock, 0.0f);
    sibKey.assign ((size_t) maxBlock, 0.0f);
    preTune.resize (std::max (latencyFull, latencyLow) + 16);

    trimSm.reset (sr, 0.03);
    outSm.reset (sr, 0.03);
    mixSm.reset (sr, 0.03);
    bypassSm.reset (sr, 0.02);
    reset();
}

void VocalChain::setTrackMode (bool track) noexcept
{
    if (track == trackMode) return;
    trackMode = track;
    pitch.setLowLatency (track);
    sat.setLowLatency (track);
    limiter.setLowLatency (track);
    latency = track ? latencyLow : latencyFull;
    chainLatency = track ? chainLow : chainFull;
}

void VocalChain::reset()
{
    pitch.reset(); rider.reset(); mic.reset(); deesser.reset(); res.reset(); comp.reset(); sat.reset();
    tone.reset(); duckKey.reset(); echo.reset(); space.reset(); width.reset(); limiter.reset();
    for (auto& d : dryLine) d.reset();
    preTune.reset();
    dryBuf.clear(); fxIn.clear(); echoBuf.clear();
    trimSm.setCurrentAndTargetValue (trimSm.getTargetValue());
    outSm.setCurrentAndTargetValue (outSm.getTargetValue());
    mixSm.setCurrentAndTargetValue (mixSm.getTargetValue());
    bypassSm.setCurrentAndTargetValue (bypassSm.getTargetValue());
}

// Output safety: transparent below -1 dBFS, then a soft knee that never lets the
// processed signal exceed 0 dBFS (protects fixed-point bounces and live use).
static inline float safetyCeiling (float x) noexcept
{
    constexpr float t = 0.8913f; // -1 dBFS
    const float a = std::abs (x);
    if (a <= t) return x;
    return std::copysign (t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t)), x);
}

void VocalChain::process (float* const* ch, int numChannels, int n, const ChainParams& p, ChainMeters& meters) noexcept
{
    const int nc = juce::jlimit (1, numCh, numChannels);
    n = std::min (n, maxBlock);
    if (n <= 0) return;

    // 0) latency-aligned dry copy (for Mix and click-free Bypass)
    for (int c = 0; c < nc; ++c)
    {
        auto* d = dryBuf.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            dryLine[(size_t) c].push (ch[c][i]);
            d[i] = dryLine[(size_t) c].readInt (chainLatency + 1);
        }
    }

    // 1) input trim
    trimSm.setTargetValue (juce::Decibels::decibelsToGain (p.inTrimDb));
    for (int i = 0; i < n; ++i)
    {
        const float g = trimSm.getNextValue();
        for (int c = 0; c < nc; ++c)
        {
            ch[c][i] *= g;
            meters.inPeak = std::max (meters.inPeak, std::abs (ch[c][i]));
        }
    }

    // TAME key: mono copy before TUNE, read back ~2 ms ahead of the TUNE output
    {
        const int look = std::max (1, (int) std::lround (0.002 * sr));
        const int d = std::max (0, pitch.getLatencySamples() - look);
        for (int i = 0; i < n; ++i)
        {
            float m = 0.0f;
            for (int c = 0; c < nc; ++c) m += ch[c][i];
            preTune.push (m / (float) nc);
            sibKey[(size_t) i] = preTune.readInt (d + 1);
        }
    }

    // 2) TUNE (pitch correction; pure delay when off so latency is constant)
    pitch.process (ch, nc, n, p.tuneOn, p.tuneMask, p.tuneSpeed, p.tuneHumanize, p.tuneRefMode, p.tuneRefCents);
    meters.pitchIn = pitch.getDetectedMidiNote();
    meters.pitchOut = pitch.getCorrectedMidiNote();
    meters.tuneRefCents = pitch.getReferenceCents();
    meters.tuneAutoRefCents = pitch.getAutoReferenceCents();
    meters.tuneAutoRefConf = pitch.getAutoReferenceConfidence();

    // 2b) Ride (vocal rider)
    rider.process (ch, nc, n, p.ride, p.rideTarget, p.rideSpeed);
    meters.rideDb = rider.getGainDb();

    // 3) mic character
    mic.process (ch, nc, n, p.mic, p.micProx, p.micColor);

    // 4) Tame (de-esser)
    {
        dsp::DeEsser::Settings ds;
        ds.amount01 = p.tame; ds.freqHz = p.deessFreq; ds.rangeDb = p.deessRange; ds.sens01 = p.deessSens;
        ds.autoFreq = p.deessAuto; ds.narrow = p.deessNarrow; ds.listen = p.deessListen;
        deesser.process (ch, nc, n, ds, sibKey.data(), pitch.isPeriodicNow(), sibEvent.data());
    }

    // 5) Smooth Res (dynamic resonance tamer)
    res.process (ch, nc, n, p.smoothRes, p.resDepth, p.resSpeed, p.resSharp);

    // 6) Smooth (compressor)
    comp.process (ch, nc, n, p.smooth, p.compMode, p.compThresh, p.compRatio, p.compAttack, p.compRelease);

    // 7) Drive (oversampled saturation)
    {
        juce::dsp::AudioBlock<float> block (ch, (size_t) nc, (size_t) n);
        sat.process (block, p.drive, p.satMode, p.satMaxDrive, p.satBias);
    }

    // 8) Tone + 4-band EQ
    tone.process (ch, nc, n, p.tone);

    // 9/10) Echo then Space, both fed from the processed vocal, both ducked by it
    for (int c = 0; c < nc; ++c)
    {
        fxIn.copyFrom (c, 0, ch[c], n);
        echoBuf.clear (c, 0, n);
    }
    duckKey.process (fxIn.getArrayOfReadPointers(), nc, n, key.data());
    // S-protect: S events don't splash into the echo / reverb sends
    if (p.sProtect)
        for (int c = 0; c < nc; ++c)
        {
            auto* f = fxIn.getWritePointer (c);
            for (int i = 0; i < n; ++i) f[i] *= 1.0f - 0.9f * sibEvent[(size_t) i];
        }

    echo.process (fxIn.getArrayOfReadPointers(), nc, n, key.data(), echoBuf.getArrayOfWritePointers(),
                  p.echo, p.echoMs, p.echoFeedback, p.echoLowCut, p.echoHighCut, p.echoWow, p.echoDuck, p.duckReleaseMs, p.echoThrow);
    meters.echoDuckDb = std::min (meters.echoDuckDb, echo.takeDuckDb());

    for (int c = 0; c < nc; ++c)
    {
        fxIn.addFrom (c, 0, echoBuf, c, 0, n, 0.5f); // the reverb hears some echo too
        juce::FloatVectorOperations::add (ch[c], echoBuf.getReadPointer (c), n);
    }

    space.process (fxIn.getArrayOfReadPointers(), nc, n, key.data(), ch,
                   p.space, p.spaceType, p.spaceDecay, p.spacePreDelay, p.spaceDamp, p.spaceDuck, p.spaceLowCut, p.duckReleaseMs);
    meters.spaceDuckDb = std::min (meters.spaceDuckDb, space.takeDuckDb());

    // 11) Width (doubler + widener)
    width.process (ch, nc, n, p.width, p.widthMode, p.dblDelay, p.dblDetune, p.widthLowCut);

    // 12) Mix, Output, Bypass crossfade
    mixSm.setTargetValue (p.mix);
    outSm.setTargetValue (juce::Decibels::decibelsToGain (p.outputDb));
    bypassSm.setTargetValue (p.bypass ? 1.0f : 0.0f);
    bool bad = false;
    const float ceilG = juce::Decibels::decibelsToGain (p.limitCeilingDb);
    for (int i = 0; i < n; ++i)
    {
        const float m = mixSm.getNextValue(), g = outSm.getNextValue(), b = bypassSm.getNextValue();
        float w[2], dr[2];
        for (int c = 0; c < nc; ++c)
        {
            const float dry = dryBuf.getSample (c, i);
            w[c] = (dry + m * (ch[c][i] - dry)) * g;
            dr[c] = dry;
        }
        limiter.processSample (w, dr, nc, p.limitOn, ceilG); // FINAL true-peak limiter (delays both)
        for (int c = 0; c < nc; ++c)
        {
            const float dry = dr[c];
            const float wet = safetyCeiling (w[c]);
            float y = wet + b * (dry - wet);
            if (! std::isfinite (y)) { bad = true; y = 0.0f; }
            ch[c][i] = y;
            meters.outPeak = std::max (meters.outPeak, std::abs (y));
        }
    }

    meters.compGrDb = std::max (meters.compGrDb, comp.takeMaxGrDb());
    meters.limGrDb = std::max (meters.limGrDb, limiter.takeMaxGrDb());
    meters.deessGrDb = std::max (meters.deessGrDb, deesser.takeMaxReductionDb());
    meters.resCutDb = std::max (meters.resCutDb, res.takeMaxCutDb());

    if (bad) // never let a numerical blow-up stick around
    {
        for (int c = 0; c < nc; ++c) juce::FloatVectorOperations::clear (ch[c], n);
        reset();
    }
}
} // namespace cb
