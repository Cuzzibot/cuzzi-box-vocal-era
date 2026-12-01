#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "Eras.h"
#include "Presets.h"

using namespace cb;

VocalEraProcessor::VocalEraProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CuzziVocalEra", createParameterLayout())
{
    auto get = [this] (const char* id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };
    raw.inTrim = get (pid::inTrim); raw.noise = get (pid::noise); raw.mic = get (pid::mic); raw.bypass = get (pid::bypass);
    raw.mix = get (pid::mix); raw.output = get (pid::output);
    raw.drive = get (pid::drive); raw.smooth = get (pid::smooth); raw.tame = get (pid::tame);
    raw.smoothRes = get (pid::smoothRes); raw.warmth = get (pid::warmth); raw.presence = get (pid::presence);
    raw.air = get (pid::air); raw.echo = get (pid::echo); raw.space = get (pid::space); raw.width = get (pid::width);
    raw.micProx = get (pid::micProx); raw.micColor = get (pid::micColor);
    raw.deessFreq = get (pid::deessFreq); raw.deessRange = get (pid::deessRange);
    raw.deessAuto = get (pid::deessAuto); raw.deessSens = get (pid::deessSens); raw.deessMode = get (pid::deessMode);
    raw.deessListen = get (pid::deessListen); raw.sProtect = get (pid::sProtect);
    raw.tuneAutoFix = get (pid::tuneAutoFix); raw.tuneMidi = get (pid::tuneMidi); raw.echoThrow = get (pid::echoThrow); raw.harmony = get (pid::harmony); raw.harmMode = get (pid::harmMode); raw.lowCpu = get (pid::lowCpu);
    {
        const char* ids[8] = { pid::bypMic, pid::bypTame, pid::bypSmooth, pid::bypDrive, pid::bypTone, pid::bypEcho, pid::bypSpace, pid::bypWidth };
        for (int i = 0; i < 8; ++i) raw.byp[i] = get (ids[i]);
    }
    raw.limitOn = get (pid::limitOn); raw.limitCeiling = get (pid::limitCeiling);
    raw.resDepth = get (pid::resDepth); raw.resSpeed = get (pid::resSpeed); raw.resSharp = get (pid::resSharp);
    raw.compMode = get (pid::compMode); raw.compThresh = get (pid::compThresh); raw.compRatio = get (pid::compRatio);
    raw.compAttack = get (pid::compAttack); raw.compRelease = get (pid::compRelease);
    raw.satMode = get (pid::satMode); raw.satMaxDrive = get (pid::satMaxDrive); raw.satBias = get (pid::satBias);
    raw.hpf = get (pid::hpf); raw.warmFreq = get (pid::warmFreq); raw.presFreq = get (pid::presFreq); raw.airFreq = get (pid::airFreq);
    raw.eq1Freq = get (pid::eq1Freq); raw.eq1Gain = get (pid::eq1Gain);
    raw.eq2Freq = get (pid::eq2Freq); raw.eq2Gain = get (pid::eq2Gain); raw.eq2Q = get (pid::eq2Q);
    raw.eq3Freq = get (pid::eq3Freq); raw.eq3Gain = get (pid::eq3Gain); raw.eq3Q = get (pid::eq3Q);
    raw.eq4Freq = get (pid::eq4Freq); raw.eq4Gain = get (pid::eq4Gain);
    raw.echoSync = get (pid::echoSync); raw.echoNote = get (pid::echoNote); raw.echoTime = get (pid::echoTime);
    raw.echoFeedback = get (pid::echoFeedback); raw.echoLowCut = get (pid::echoLowCut); raw.echoHighCut = get (pid::echoHighCut);
    raw.echoWow = get (pid::echoWow); raw.echoDuck = get (pid::echoDuck);
    raw.spaceType = get (pid::spaceType); raw.spaceDecay = get (pid::spaceDecay); raw.spacePreDelay = get (pid::spacePreDelay);
    raw.spaceDamp = get (pid::spaceDamp); raw.spaceDuck = get (pid::spaceDuck); raw.spaceLowCut = get (pid::spaceLowCut);
    raw.dblDelay = get (pid::dblDelay); raw.dblDetune = get (pid::dblDetune);
    raw.widthMode = get (pid::widthMode); raw.widthLowCut = get (pid::widthLowCut);
    raw.ride = get (pid::ride); raw.rideTarget = get (pid::rideTarget); raw.rideSpeed = get (pid::rideSpeed);
    raw.toneTilt = get (pid::toneTilt);
    raw.tuneOn = get (pid::tuneOn); raw.tuneSpeed = get (pid::tuneSpeed); raw.tuneHumanize = get (pid::tuneHumanize);
    raw.tuneRefMode = get (pid::tuneRefMode); raw.tuneRefCents = get (pid::tuneRefCents);
    raw.trackMode = get (pid::trackMode); raw.duckRelease = get (pid::duckRelease);
    raw.easyClean = get (pid::easyClean); raw.easyWarm = get (pid::easyWarm); raw.easyBig = get (pid::easyBig);
    raw.easySpace = get (pid::easySpace); raw.easyTune = get (pid::easyTune);

    bypassParam = apvts.getParameter (pid::bypass);

    // global (per-user, not per-session) settings
    juce::PropertiesFile::Options opts;
    opts.applicationName = "VocalEra";
    opts.folderName = "Cuzzi Box";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    globalSettings = std::make_unique<juce::PropertiesFile> (opts);
    uiSoundsEnabled.store (globalSettings->getBoolValue ("uiSounds", true));
    guideOn.store (! globalSettings->getBoolValue ("firstRunDone", false)); // guide on until the walkthrough is done
    if (! apvts.state.hasProperty ("tuneNotes"))
        apvts.state.setProperty ("tuneNotes", tuneScaleMask (0, 1), nullptr);

    tuneMaskAtomic.store (getTuneNoteMask());
    // open on the 90s R&B era so the first sound is a finished chain
    applyEra (apvts, currentEra.load());
    apvts.state.setProperty ("era", currentEra.load(), nullptr);
    presets = std::make_unique<cb::PresetManager> (*this);
    startTimerHz (20); // SMART TUNE monitor + undo history (message thread)
}

VocalEraProcessor::~VocalEraProcessor()
{
    stopTimer();
    presets.reset();
}

bool VocalEraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VocalEraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numCh = juce::jlimit (1, 2, getTotalNumOutputChannels());
    const int maxBlock = juce::jmax (32, samplesPerBlock);
    preparedRate = sampleRate; preparedBlock = samplesPerBlock;
    chain.setTrackMode (getP (raw.trackMode) > 0.5f);
    chain.prepare (sampleRate, maxBlock, numCh);
    modeFade = 0;
    setLatencySamples (chain.getLatencySamples());

    uiSounds.prepare (sampleRate);
    keyDetector.prepare (sampleRate);
    analyzer.prepare (sampleRate);
    smartReady.store (false);
    smartTune.prepare (chain.getPitch().getTapRate());
    smartReady.store (true);
    sibHp.set (cb::dsp::FType::HighPass, sampleRate, 5000.0, 0.707);
    sibHp.reset();
    sibE = allE = rmsE = peakHold = 0.0f;
    bypassDelay.setSize (2, chain.getMaxLatencySamples() + 1, false, true, false);
    bypassDelay.clear();
    bypassWritePos = 0;
    updateParams();
}

void VocalEraProcessor::reset()
{
    chain.reset();
    bypassDelay.clear();
    bypassWritePos = 0;
}

void VocalEraProcessor::updateParams() noexcept
{
    auto& p = params;
    p.inTrimDb = getP (raw.inTrim);
    p.noise = getP (raw.noise) * 0.01f;
    p.ride = getP (raw.ride) * 0.01f;
    p.rideTarget = getP (raw.rideTarget);
    p.rideSpeed = getP (raw.rideSpeed) * 0.01f;
    p.tone.tilt = getP (raw.toneTilt) * 0.01f;
    p.tuneOn = getP (raw.tuneOn) > 0.5f;
    p.tuneMask = tuneMaskAtomic.load();
    {
        const float t01 = juce::jlimit (0.0f, 1.0f, getP (raw.tuneSpeed) * 0.01f);
        p.tuneSpeed = tightnessToRetuneMs (t01);
        p.tuneHumanize = tightnessToHumanize01 (t01);
    }
    p.tuneRefMode = juce::roundToInt (getP (raw.tuneRefMode));
    p.tuneRefCents = getP (raw.tuneRefCents);
    p.mic = juce::roundToInt (getP (raw.mic));
    p.micProx = getP (raw.micProx) * 0.01f;
    p.micColor = getP (raw.micColor) * 0.01f;
    p.tame = getP (raw.tame) * 0.01f;
    p.deessFreq = getP (raw.deessFreq);
    p.deessRange = getP (raw.deessRange);
    p.deessSens = getP (raw.deessSens) * 0.01f;
    p.deessAuto = getP (raw.deessAuto) > 0.5f;
    p.deessNarrow = getP (raw.deessMode) > 0.5f;
    p.deessListen = getP (raw.deessListen) > 0.5f;
    p.sProtect = getP (raw.sProtect) > 0.5f;
    p.smoothRes = getP (raw.smoothRes) * 0.01f;
    p.resDepth = getP (raw.resDepth);
    p.resSpeed = getP (raw.resSpeed) * 0.01f;
    p.resSharp = getP (raw.resSharp) * 0.01f;
    p.smooth = getP (raw.smooth) * 0.01f;
    p.compMode = juce::roundToInt (getP (raw.compMode));
    p.compThresh = getP (raw.compThresh);
    p.compRatio = getP (raw.compRatio);
    p.compAttack = getP (raw.compAttack);
    p.compRelease = getP (raw.compRelease);
    p.drive = getP (raw.drive) * 0.01f;
    p.satMode = juce::roundToInt (getP (raw.satMode));
    p.satMaxDrive = getP (raw.satMaxDrive);
    p.satBias = getP (raw.satBias) * 0.01f;

    auto& t = p.tone;
    t.hpfHz = getP (raw.hpf);
    t.warmth = getP (raw.warmth) * 0.01f;
    t.presence = getP (raw.presence) * 0.01f;
    t.air = getP (raw.air) * 0.01f;
    t.warmHz = getP (raw.warmFreq); t.presHz = getP (raw.presFreq); t.airHz = getP (raw.airFreq);
    t.eq1Hz = getP (raw.eq1Freq); t.eq1Db = getP (raw.eq1Gain);
    t.eq2Hz = getP (raw.eq2Freq); t.eq2Db = getP (raw.eq2Gain); t.eq2Q = getP (raw.eq2Q);
    t.eq3Hz = getP (raw.eq3Freq); t.eq3Db = getP (raw.eq3Gain); t.eq3Q = getP (raw.eq3Q);
    t.eq4Hz = getP (raw.eq4Freq); t.eq4Db = getP (raw.eq4Gain);

    p.echo = getP (raw.echo) * 0.01f;
    p.echoFeedback = getP (raw.echoFeedback) * 0.01f;
    p.echoLowCut = getP (raw.echoLowCut);
    p.echoHighCut = getP (raw.echoHighCut);
    p.echoWow = getP (raw.echoWow) * 0.01f;
    p.echoDuck = getP (raw.echoDuck) * 0.01f;

    // tempo sync
    float bpm = 120.0f;
    bool hasTempo = false, playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying() || pos->getIsRecording();
            if (auto b = pos->getBpm())
                if (*b > 20.0 && *b < 400.0) { bpm = (float) *b; hasTempo = true; }
        }
    if (! hasTempo) bpm = tapBpm.load (std::memory_order_relaxed); // TAP tempo when the host has none
    p.echoThrow = getP (raw.echoThrow) > 0.5f;
    meters.hostPlaying.store (playing);
    meters.bpm.store (bpm);
    meters.hostHasTempo.store (hasTempo);
    if (getP (raw.echoSync) > 0.5f)
        p.echoMs = juce::jlimit (20.0f, 2000.0f, 60000.0f / bpm * echoNoteBeats (juce::roundToInt (getP (raw.echoNote))));
    else
        p.echoMs = getP (raw.echoTime);
    meters.echoMs.store (p.echoMs);

    p.space = getP (raw.space) * 0.01f;
    p.spaceType = juce::roundToInt (getP (raw.spaceType));
    p.spaceDecay = getP (raw.spaceDecay);
    p.spacePreDelay = getP (raw.spacePreDelay);
    p.spaceDamp = getP (raw.spaceDamp) * 0.01f;
    p.spaceDuck = getP (raw.spaceDuck) * 0.01f;
    p.duckReleaseMs = getP (raw.duckRelease);
    p.spaceLowCut = getP (raw.spaceLowCut);

    p.width = getP (raw.width) * 0.01f;
    p.dblDelay = getP (raw.dblDelay);
    p.dblDetune = getP (raw.dblDetune);
    p.widthMode = juce::roundToInt (getP (raw.widthMode));
    p.widthLowCut = getP (raw.widthLowCut);
    p.mix = getP (raw.mix) * 0.01f;
    p.outputDb = getP (raw.output);
    p.bypass = getP (raw.bypass) > 0.5f;
    p.limitOn = getP (raw.limitOn) > 0.5f;
    p.harmony = getP (raw.harmony) * 0.01f;
    p.harmMode = juce::roundToInt (getP (raw.harmMode));
    p.lowCpu = getP (raw.lowCpu) > 0.5f;
    for (int i = 0; i < 8; ++i) p.secBypass[(size_t) i] = getP (raw.byp[i]) > 0.5f;
    p.limitCeilingDb = getP (raw.limitCeiling);
    applyEasyMacros (p);
    // SMART TUNE assist: bounded nudges on top of the user's TUNE settings
    if (p.tuneOn && getP (raw.tuneAutoFix) > 0.5f)
    {
        // speedTrim > 0 means faster (fewer ms), < 0 means more natural
        p.tuneSpeed = juce::jlimit (0.0f, 200.0f, p.tuneSpeed - asSpeed.load (std::memory_order_relaxed) * 80.0f);
        p.tuneHumanize = juce::jlimit (0.0f, 1.0f, p.tuneHumanize + asHuman.load (std::memory_order_relaxed));
        chain.getPitch().setAssist (asHyst.load (std::memory_order_relaxed), asTrans.load (std::memory_order_relaxed),
                                    asBreath.load (std::memory_order_relaxed), asMask.load (std::memory_order_relaxed));
    }
    else
        chain.getPitch().setAssist (0.62f, 0.0f, false, 0);
}

// EASY macros: plain-language offsets on top of whatever the era / Advanced
// settings are (50 = no change), so they never fight the full controls.
void VocalEraProcessor::applyEasyMacros (cb::ChainParams& p) const noexcept
{
    auto bip = [this] (std::atomic<float>* a) { return juce::jlimit (-1.0f, 1.0f, (getP (a) - 50.0f) / 50.0f); };
    auto c01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };
    auto cb1 = [] (float v) { return juce::jlimit (-1.0f, 1.0f, v); };
    const float clean = bip (raw.easyClean), warm = bip (raw.easyWarm), big = bip (raw.easyBig), space = bip (raw.easySpace);

    // CLEAN: less S, fewer harsh resonances, a little more low cut and control
    p.tame = c01 (p.tame + 0.35f * clean);
    p.deessRange = juce::jlimit (0.0f, 24.0f, p.deessRange + 6.0f * std::max (0.0f, clean));
    p.deessSens = c01 (p.deessSens + 0.25f * clean);
    p.smoothRes = c01 (p.smoothRes + 0.30f * clean);
    p.tone.hpfHz = juce::jlimit (20.0f, 400.0f, p.tone.hpfHz * std::exp2 (0.7f * clean));
    p.smooth = c01 (p.smooth + 0.12f * clean);
    // WARM: low-mid body + colour, softer top
    p.tone.warmth = cb1 (p.tone.warmth + 0.45f * warm);
    p.drive = c01 (p.drive + 0.25f * warm);
    p.tone.air = cb1 (p.tone.air - 0.25f * warm);
    p.tone.tilt = cb1 (p.tone.tilt - 0.25f * warm);
    // BIG: width, density and a lift in presence/air
    p.width = c01 (p.width + 0.35f * big);
    p.smooth = c01 (p.smooth + 0.18f * big);
    p.tone.presence = cb1 (p.tone.presence + 0.20f * big);
    p.tone.air = cb1 (p.tone.air + 0.20f * big);
    // SPACE: reverb + echo together
    p.space = c01 (p.space + 0.40f * space);
    p.echo = c01 (p.echo + 0.30f * space);
    // TUNE: 0 = as set in Advanced; above 0 = on, amount = speed
    const float tune = getP (raw.easyTune) * 0.01f;
    if (tune > 0.005f)
    {
        p.tuneOn = true;
        // Easy TUNE 100 = hard snap, low amounts = lighter / more natural
        p.tuneSpeed = tightnessToRetuneMs (tune);
        p.tuneHumanize = tightnessToHumanize01 (tune);
    }
}

void VocalEraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int c = numIn; c < numOut; ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    updateParams();
    handleMidi (midi);
    if (const int mm = midiMaskAtomic.load (std::memory_order_relaxed); mm != 0) params.tuneMask = mm;

    // AUTO KEY feed (only while listening): sidechain if it carries signal, else the vocal
    if (keyDetector.isListening())
    {
        bool fed = false;
        if (getBusCount (true) > 1)
            if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0)
            {
                auto sc = getBusBuffer (buffer, true, 1);
                float mag = 0.0f;
                for (int c = 0; c < sc.getNumChannels(); ++c) mag = juce::jmax (mag, sc.getMagnitude (c, 0, sc.getNumSamples()));
                if (mag > 1.0e-4f)
                {
                    keyDetector.push (sc.getArrayOfReadPointers(), juce::jmin (2, sc.getNumChannels()), sc.getNumSamples(), 1);
                    fed = true;
                }
            }
        if (! fed)
        {
            auto in = getBusBuffer (buffer, true, 0);
            keyDetector.push (in.getArrayOfReadPointers(), juce::jmin (2, in.getNumChannels()), in.getNumSamples(), 0);
        }
    }

    const int nc = juce::jlimit (1, 2, juce::jmin (buffer.getNumChannels(), numOut));
    const int total = buffer.getNumSamples();
    if (analyzer.isListening())
        analyzer.push (buffer.getArrayOfReadPointers(), nc, total);
    updateInputStats (buffer.getReadPointer (0), total);
    auto* const* ch = buffer.getArrayOfWritePointers();
    // input clip: the signal arriving at the plug-in hit full scale
    for (int c = 0; c < nc && ! meters.inClip.load (std::memory_order_relaxed); ++c)
        if (juce::FloatVectorOperations::findMaximum (ch[c], total) >= 0.999f || juce::FloatVectorOperations::findMinimum (ch[c], total) <= -0.999f)
            meters.inClip.store (true);

    ChainMeters m;
    const int maxBlock = chain.getMaxBlockSize();
    for (int start = 0; start < total; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, total - start);
        float* sub[2] = { ch[0] + start, nc > 1 ? ch[1] + start : nullptr };
        chain.process (sub, nc, len, params, m);
    }

    applyTrackModeSwitch (ch, nc, total);
    measureOutput (ch, nc, total);

    // UI sounds: only while the transport is stopped (never on a playing/recording mix)
    if (uiSoundsEnabled.load() && ! meters.hostPlaying.load())
        uiSounds.render (ch, nc, total);
    else
        uiSounds.discardPending();

    // simple peak-hold style meters (GUI decays them)
    auto hold = [] (std::atomic<float>& a, float v) { if (v > a.load()) a.store (v); };
    hold (meters.inPeak, m.inPeak);
    hold (meters.outPeak, m.outPeak);
    hold (meters.compGrDb, m.compGrDb);
    hold (meters.deessGrDb, m.deessGrDb);
    hold (meters.deessUiDb, m.deessGrDb);
    hold (meters.compUiDb, m.compGrDb);
    hold (meters.limGrDb, m.limGrDb);
    hold (meters.resCutDb, m.resCutDb);
    meters.rideDb.store (m.rideDb);
    meters.pitchIn.store (m.pitchIn);
    meters.pitchOut.store (m.pitchOut);
    meters.tuneRefCents.store (m.tuneRefCents);
    meters.tuneAutoRefCents.store (m.tuneAutoRefCents);
    meters.tuneAutoRefConf.store (m.tuneAutoRefConf);
    auto holdMin = [] (std::atomic<float>& a, float v) { if (v < a.load()) a.store (v); };
    holdMin (meters.echoDuckDb, m.echoDuckDb);
    holdMin (meters.spaceDuckDb, m.spaceDuckDb);

    // CPU: time spent vs the block's real-time budget
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    const float load = (float) (used / ((double) juce::jmax (1, total) / sr));
    const float k = std::exp (-(float) total / (float) (0.5 * sr));
    meters.cpuLoad.store (k * meters.cpuLoad.load (std::memory_order_relaxed) + (1.0f - k) * load, std::memory_order_relaxed);
    hold (meters.cpuPeak, load);
}

// Output analysis + MONO check: correlation and the level change of a mono sum
// (over ~300 ms), output clip latch, then (when MONO is on) L = R = (L + R) / 2.
void VocalEraProcessor::measureOutput (float* const* ch, int nc, int n) noexcept
{
    for (int c = 0; c < nc && ! meters.outClip.load (std::memory_order_relaxed); ++c)
        if (juce::FloatVectorOperations::findMaximum (ch[c], n) >= 0.999f || juce::FloatVectorOperations::findMinimum (ch[c], n) <= -0.999f)
            meters.outClip.store (true);
    if (nc < 2) return;
    for (int i = 0; i < n; ++i)
    {
        const double l = ch[0][i], r = ch[1][i];
        sLL += l * l; sRR += r * r; sLR += l * r; sM += 0.25 * (l + r) * (l + r);
    }
    corrCount += n;
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    if (corrCount >= (int) (0.3 * sr))
    {
        const double e = 0.5 * (sLL + sRR);
        if (e > 1.0e-8 * corrCount)
        {
            meters.correlation.store ((float) (sLR / std::sqrt (sLL * sRR + 1.0e-30)));
            meters.monoLossDb.store ((float) (10.0 * std::log10 ((sM + 1.0e-30) / e)));
        }
        sLL = sRR = sLR = sM = 0.0; corrCount = 0;
    }
    if (monoCheck.load (std::memory_order_relaxed))
        for (int i = 0; i < n; ++i) { const float m = 0.5f * (ch[0][i] + ch[1][i]); ch[0][i] = ch[1][i] = m; }
}

// Live input stats for GUIDE: peak (held ~2 s), RMS and sibilance ratio
// (energy above 5 kHz vs broadband), smoothed over ~300 ms. Cheap, no allocation.
void VocalEraProcessor::updateInputStats (const float* x, int n) noexcept
{
    if (n <= 0) return;
    const double sr = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const float k = std::exp (-(float) n / (float) (0.3 * sr));
    float pk = 0.0f, e = 0.0f, es = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float v = x[i];
        pk = std::max (pk, std::abs (v));
        e += v * v;
        const float h = sibHp.process (v, 0);
        es += h * h;
    }
    e /= (float) n; es /= (float) n;
    rmsE = k * rmsE + (1.0f - k) * e;
    allE = k * allE + (1.0f - k) * e;
    sibE = k * sibE + (1.0f - k) * es;
    peakHold = std::max (pk, peakHold * std::exp (-(float) n / (float) (2.0 * sr)));
    inputStats.peakDb.store (juce::Decibels::gainToDecibels (peakHold, -100.0f));
    inputStats.rmsDb.store (juce::Decibels::gainToDecibels (std::sqrt (rmsE), -100.0f));
    if (allE > 1.0e-7f) inputStats.sibDb.store (10.0f * std::log10 ((sibE + 1.0e-12f) / allE));
}

// TRACK (low latency) <-> MIX switch. The block that sees the change is faded
// out in the old mode, then the chain switches (no allocation) and the new
// latency is reported to the host; the next block fades back in.
void VocalEraProcessor::applyTrackModeSwitch (float* const* ch, int nc, int n) noexcept
{
    if (modeFade > 0) // fade in after a switch
    {
        const int len = juce::jmin (n, modeFade);
        const int pos = kModeFadeLen - modeFade;
        for (int i = 0; i < len; ++i)
        {
            const float g = (float) (pos + i) / (float) kModeFadeLen;
            for (int c = 0; c < nc; ++c) ch[c][i] *= g;
        }
        modeFade -= len;
    }
    const bool want = getP (raw.trackMode) > 0.5f;
    if (want == chain.isTrackMode()) return;
    // fade out the tail of this block (still the old mode), then switch
    const int len = juce::jmin (n, kModeFadeLen);
    for (int c = 0; c < nc; ++c)
        for (int i = 0; i < len; ++i)
            ch[c][n - len + i] *= 1.0f - (float) (i + 1) / (float) len;
    chain.setTrackMode (want);
    modeFade = kModeFadeLen;
    setLatencySamples (chain.getLatencySamples());
}

void VocalEraProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // host bypass: pass audio through delayed by our latency so timing stays put
    const int latency = getLatencySamples();
    const int nc = juce::jmin (buffer.getNumChannels(), 2);
    const int size = bypassDelay.getNumSamples();
    if (latency <= 0 || size < latency + 1) return;
    int wp = bypassWritePos;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int c = 0; c < nc; ++c)
        {
            auto* d = bypassDelay.getWritePointer (c);
            const float in = buffer.getSample (c, i);
            const int rp = (wp + size - latency) % size;
            d[wp] = in;
            buffer.setSample (c, i, d[rp]);
        }
        wp = (wp + 1) % size;
    }
    bypassWritePos = wp;
}

void VocalEraProcessor::loadEra (int index)
{
    index = juce::jlimit (0, getNumEras() - 1, index);
    currentEra.store (index);
    applyEra (apvts, index);
    apvts.state.setProperty ("era", index, nullptr);
    int preset = -1; // the plain starter preset for this era
    for (int i = 0; i < cb::getNumStarterPresets() && preset < 0; ++i)
        if (cb::getStarterPreset (i).era == index) preset = i;
    currentPreset.store (preset);
    apvts.state.setProperty ("preset", preset, nullptr);
}

void VocalEraProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("era", currentEra.load(), nullptr);
    state.setProperty ("version", CUZZI_VERSION_STRING, nullptr);
    state.setProperty ("tuneSpeedIsMs", true, nullptr);
    state.setProperty ("tuneSpeedIsTightness", true, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalEraProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            currentEra.store (juce::jlimit (0, getNumEras() - 1, (int) tree.getProperty ("era", 2)));
            tuneMaskAtomic.store (getTuneNoteMask());
            currentPreset.store ((int) tree.getProperty ("preset", -1));
            if (tree.hasProperty ("guide")) guideOn.store ((bool) tree.getProperty ("guide"));
            if (tree.hasProperty ("tapBpm")) tapBpm.store (juce::jlimit (40.0f, 240.0f, (float) tree.getProperty ("tapBpm")));
            // tuneSpeed is tightness 0-100 (100 = hard snap). Older sessions stored
            // milliseconds (tuneSpeedIsMs) or, before that, a 0-100 amount (100 = hard).
            if (! (bool) apvts.state.getProperty ("tuneSpeedIsTightness", false))
            {
                if (auto* prm = apvts.getParameter (pid::tuneSpeed))
                {
                    const float stored = apvts.getRawParameterValue (pid::tuneSpeed)->load();
                    float ms = stored;
                    if (! (bool) apvts.state.getProperty ("tuneSpeedIsMs", false))
                    {
                        const float oldAmt = juce::jlimit (0.0f, 100.0f, stored);
                        const float t = 1.0f - oldAmt * 0.01f;
                        ms = juce::jlimit (0.0f, 200.0f, 4.0f + 400.0f * t * t);
                    }
                    const float tightness = retuneMsToTightness (ms) * 100.0f;
                    prm->setValueNotifyingHost (prm->convertTo0to1 (tightness));
                }
                apvts.state.setProperty ("tuneSpeedIsTightness", true, nullptr);
            }
            if (presets != nullptr) presets->noteStateRestored();
        }
}

void VocalEraProcessor::setUiSoundsEnabled (bool on)
{
    uiSoundsEnabled.store (on);
    if (! on) uiSounds.discardPending();
    if (globalSettings != nullptr)
    {
        globalSettings->setValue ("uiSounds", on);
        globalSettings->saveIfNeeded();
    }
}

int VocalEraProcessor::getTuneNoteMask() const
{
    return (int) apvts.state.getProperty ("tuneNotes", tuneScaleMask (0, 1)) & 0xFFF;
}

void VocalEraProcessor::setTuneNoteMask (int mask)
{
    apvts.state.setProperty ("tuneNotes", mask & 0xFFF, nullptr);
    tuneMaskAtomic.store (mask & 0xFFF);
}

juce::AudioProcessorEditor* VocalEraProcessor::createEditor()
{
    return new VocalEraEditor (*this);
}

#if ! CUZZI_SNAPSHOT_BUILD
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalEraProcessor();
}
#endif

//==============================================================================
void VocalEraProcessor::startKeyListening()
{
    keyDetector.startListening();
}

const cb::dsp::KeyResult& VocalEraProcessor::finishKeyListening()
{
    keyDetector.stopListening();
    // name keys on the same reference the tuner uses (auto/manual offset)
    float pref = 0.0f;
    const int refMode = juce::roundToInt (apvts.getRawParameterValue (pid::tuneRefMode)->load());
    if (refMode == 1) pref = meters.tuneAutoRefCents.load();
    else if (refMode == 2) pref = apvts.getRawParameterValue (pid::tuneRefCents)->load();
    auto r = keyDetector.analyseCollected (pref);
    if (r.ok) setKeyResult (r);
    else { keyResult = r; ++keyVersion; }
    return keyResult;
}

void VocalEraProcessor::setKeyResult (const cb::dsp::KeyResult& r)
{
    keyResult = r;
    keyCandidateIndex = -1;
    ++keyVersion;
    if (r.ok && ! r.candidates.empty()) applyKeyCandidate (0);
}

void VocalEraProcessor::applyKeyCandidate (int index)
{
    if (index < 0 || index >= (int) keyResult.candidates.size()) return;
    const auto& c = keyResult.candidates[(size_t) index];
    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
            prm->endChangeGesture();
        }
    };
    set (pid::tuneKey, (float) c.key);
    set (pid::tuneScale, (float) c.scale);
    setTuneNoteMask (tuneScaleMask (c.key, c.scale));
    keyCandidateIndex = index;
    ++keyVersion;
}

//==============================================================================
void VocalEraProcessor::startAnalyze()
{
    analyzer.start();
}

const cb::dsp::AnalyzeStats& VocalEraProcessor::finishAnalyze()
{
    analyzer.stop();
    float pref = 0.0f;
    const int refMode = juce::roundToInt (apvts.getRawParameterValue (pid::tuneRefMode)->load());
    if (refMode == 1) pref = meters.tuneAutoRefCents.load();
    else if (refMode == 2) pref = apvts.getRawParameterValue (pid::tuneRefCents)->load();
    auto st = analyzer.analyseCollected (pref);
    if (st.ok) applyAnalyze (st);
    else lastAnalyze = st;
    return lastAnalyze;
}

void VocalEraProcessor::applyAnalyze (const cb::dsp::AnalyzeStats& st)
{
    lastAnalyze = st;
    if (! st.ok) return;
    preAnalyzeState = apvts.copyState();
    preAnalyzeMask = getTuneNoteMask();
    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
            prm->endChangeGesture();
        }
    };
    const float trimNow = apvts.getRawParameterValue (pid::inTrim)->load();
    for (auto& s : cb::dsp::VocalAnalyzer::suggest (st, trimNow)) set (s.paramId, s.value);
    if (st.key.ok && ! st.key.candidates.empty())
    {
        // tune to the detected key, on the singer's own reference if they are off A440
        if (std::abs (st.key.tuningCents) > 25.0f) set (pid::tuneRefMode, 1.0f);
        setKeyResult (st.key);
        if (apvts.getRawParameterValue (pid::easyTune)->load() < 0.5f && apvts.getRawParameterValue (pid::tuneOn)->load() < 0.5f)
            set (pid::easyTune, 30.0f); // natural correction
    }
}

void VocalEraProcessor::undoAnalyze()
{
    if (! preAnalyzeState.isValid()) return;
    // restore every parameter through the host-visible path
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto child = preAnalyzeState.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid())
            {
                const float v = (float) child.getProperty ("value");
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->convertTo0to1 (v));
                rp->endChangeGesture();
            }
        }
    setTuneNoteMask (preAnalyzeMask);
    preAnalyzeState = {};
}

juce::String VocalEraProcessor::analyzeSummary() const
{
    const auto& s = lastAnalyze;
    if (! s.ok) return "NOT ENOUGH VOCAL - PLAY A SUNG SECTION AND TRY AGAIN";
    juce::String t;
    const float trim = apvts.getRawParameterValue (pid::inTrim)->load();
    t << "LEVEL " << (trim >= 0 ? "+" : "") << juce::String (trim, 1) << " DB";
    t << "   S: " << (s.sibPeakDb > -6.0f ? "HIGH" : s.sibPeakDb > -12.0f ? "MEDIUM" : "LOW");
    if (s.key.ok && ! s.key.candidates.empty())
    {
        t << "   KEY " << cb::dsp::KeyDetector::name (s.key.candidates[0], true);
        if (std::abs (s.key.tuningCents) > 25.0f) t << " (" << (s.key.tuningCents > 0 ? "+" : "") << juce::roundToInt (s.key.tuningCents) << "C REF)";
    }
    return t;
}

void VocalEraProcessor::loadStarterPreset (int index)
{
    index = juce::jlimit (0, cb::getNumStarterPresets() - 1, index);
    const auto& p = cb::getStarterPreset (index);
    currentEra.store (p.era);
    cb::applyStarterPreset (apvts, index);
    currentPreset.store (index);
    apvts.state.setProperty ("era", p.era, nullptr);
    apvts.state.setProperty ("preset", index, nullptr);
}

void VocalEraProcessor::setGuideOn (bool on)
{
    guideOn.store (on);
    apvts.state.setProperty ("guide", on, nullptr);
}

bool VocalEraProcessor::isFirstRunDone() const
{
    return globalSettings != nullptr && globalSettings->getBoolValue ("firstRunDone", false);
}

void VocalEraProcessor::setFirstRunDone (bool done)
{
    if (globalSettings == nullptr) return;
    globalSettings->setValue ("firstRunDone", done);
    globalSettings->saveIfNeeded();
}

void VocalEraProcessor::cycleKeyCandidate()
{
    const int n = (int) keyResult.candidates.size();
    if (n > 0) applyKeyCandidate ((keyCandidateIndex + 1) % n);
}

//==============================================================================
// SMART TUNE / AUTO-FIX
void VocalEraProcessor::timerCallback() { smartTuneTick(); presets->tick(); }

void VocalEraProcessor::restoreExtraState (const juce::ValueTree& t)
{
    if (t.hasProperty ("era")) currentEra.store (juce::jlimit (0, getNumEras() - 1, (int) t.getProperty ("era")));
    apvts.state.setProperty ("era", currentEra.load(), nullptr);
    for (auto* id : { "tuneNotes", "customNotes" })
        if (t.hasProperty (id)) apvts.state.setProperty (id, t.getProperty (id), nullptr);
    tuneMaskAtomic.store (getTuneNoteMask());
}

void VocalEraProcessor::setParamValue (const char* id, float value)
{
    if (auto* prm = apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void VocalEraProcessor::smartTuneTick()
{
    if (! smartReady.load()) return;
    auto& pitch = chain.getPitch();
    const bool tuneOnNow = params.tuneOn;
    const bool fixOn = apvts.getRawParameterValue (pid::tuneAutoFix)->load() > 0.5f;
    pitch.setTapEnabled (tuneOnNow || smartTune.isCollecting());
    smartTune.setGrid (getTuneNoteMask(), pitch.getReferenceCents() * 0.01f);
    smartTune.pull (pitch);
    if (++smartTicks >= 20) // once a second
    {
        smartTicks = 0;
        smartTune.update (fixOn && tuneOnNow);
        const auto& a = smartTune.getAssist();
        asSpeed.store (a.speedTrim); asHuman.store (a.humanTrim); asHyst.store (a.hysteresis);
        asTrans.store (a.transMs); asBreath.store (a.breathGuard); asMask.store (a.extraMask);
    }
    if (smartTune.isCollecting() && tuneFixProgress() >= 1.0f)
        finishTuneFix();
}

void VocalEraProcessor::startTuneFix()
{
    smartTune.beginTake();
    chain.getPitch().setTapEnabled (true);
}

float VocalEraProcessor::tuneFixProgress() const noexcept
{
    if (! smartTune.isCollecting()) return 0.0f;
    // done after 8 s of singing, or 25 s in any case
    return juce::jlimit (0.0f, 1.0f, juce::jmax (smartTune.takeVoicedSec() / 8.0f, smartTune.takeSec() / 25.0f));
}

const cb::dsp::SmartTune::TakeResult& VocalEraProcessor::finishTuneFix()
{
    lastTuneFix = smartTune.finishTake();
    const auto& r = lastTuneFix;
    if (! r.ok) return lastTuneFix;
    preTuneFixState = apvts.copyState();
    preTuneFixMask = getTuneNoteMask();
    setParamValue (pid::tuneOn, 1.0f);
    setParamValue (pid::tuneKey, (float) r.key);
    setParamValue (pid::tuneScale, (float) r.scale);
    setTuneNoteMask (tuneScaleMask (r.key, r.scale));
    // the singer's own reference when they are clearly off A440
    setParamValue (pid::tuneRefMode, (std::abs (r.refCents) > 25.0f && r.refConf > 0.25f) ? 1.0f : 0.0f);
    setParamValue (pid::tuneSpeed, retuneMsToTightness (r.speed01 * 100.0f) * 100.0f); // speed01*100 = ms
    setParamValue (pid::tuneHumanize, r.human01 * 100.0f);
    setParamValue (pid::tuneAutoFix, 1.0f);
    setParamValue (pid::easyTune, 0.0f); // the real TUNE controls now carry the setting
    return lastTuneFix;
}

void VocalEraProcessor::undoTuneFix()
{
    if (! preTuneFixState.isValid()) return;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto child = preTuneFixState.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid())
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child.getProperty ("value")));
                rp->endChangeGesture();
            }
        }
    setTuneNoteMask (preTuneFixMask);
    preTuneFixState = {};
}

juce::String VocalEraProcessor::tuneFixSummary() const
{
    const auto& r = lastTuneFix;
    if (! r.ok) return "NOT ENOUGH SINGING - SING A FEW LINES AND TRY AGAIN";
    juce::String t;
    t << tuneKeyNames()[r.key] << (r.scale == 0 ? " MAJ" : " MIN");
    if (std::abs (r.refCents) > 25.0f && r.refConf > 0.25f) t << "  REF " << (r.refCents >= 0 ? "+" : "") << juce::roundToInt (r.refCents) << "C";
    t << "  TIGHTNESS " << juce::roundToInt (retuneMsToTightness (r.speed01 * 100.0f) * 100.0f);
    t << "  (YOU WERE " << juce::roundToInt (r.medianOffCents) << "C OFF)";
    return t;
}

juce::String VocalEraProcessor::autoFixStatus() const
{
    if (apvts.getRawParameterValue (pid::tuneAutoFix)->load() < 0.5f || ! params.tuneOn) return {};
    const int f = smartTune.getFlags();
    const auto& st = smartTune.getStats();
    juce::StringArray bits;
    using ST = cb::dsp::SmartTune;
    if (f & ST::kGlide) bits.add ("SMOOTHER STEPS");
    if (f & (ST::kSlower | ST::kHuman)) bits.add ("LESS WARBLE");
    if (f & ST::kSticky) bits.add ("STEADIER NOTES");
    if (f & ST::kBreath) bits.add ("BREATHS NATURAL");
    if (f & ST::kScale) bits.add ("KEEPING YOUR NOTES");
    if (f & ST::kFaster) bits.add ("TIGHTER");
    juce::String t = "AUTO-FIX";
    if (st.voicedSec > 1.0f) t << "  " << juce::roundToInt (st.inputCents) << "C > " << juce::roundToInt (st.residualCents) << "C";
    t << (bits.isEmpty() ? juce::String ("  OK") : "  " + bits.joinIntoString (" / "));
    return t;
}

//==============================================================================
// TUNE MIDI: held notes become the scale (Scale) or the latest held note is
// the only target (Notes). Audio thread, no allocation.
void VocalEraProcessor::handleMidi (const juce::MidiBuffer& midi) noexcept
{
    const int mode = juce::roundToInt (getP (raw.tuneMidi));
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) { midiHeld[(size_t) m.getNoteNumber()] = true; midiLast = m.getNoteNumber(); }
        else if (m.isNoteOff()) { midiHeld[(size_t) m.getNoteNumber()] = false; if (midiLast == m.getNoteNumber()) midiLast = -1; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { midiHeld.fill (false); midiLast = -1; }
    }
    int held = 0, newest = midiLast;
    for (int n = 0; n < 128; ++n)
        if (midiHeld[(size_t) n]) { held |= 1 << (n % 12); if (newest < 0) newest = n; }
    int mask = 0;
    if (mode == 1) mask = held;
    else if (mode == 2 && newest >= 0) mask = 1 << (newest % 12);
    midiMaskAtomic.store (mask, std::memory_order_relaxed);
}

int VocalEraProcessor::getCustomNotes() const
{
    return (int) apvts.state.getProperty ("customNotes", tuneScaleMask (0, 1)) & 0xFFF;
}

void VocalEraProcessor::setCustomNotes (int mask)
{
    apvts.state.setProperty ("customNotes", mask & 0xFFF, nullptr);
}

void VocalEraProcessor::tapTempo (double nowMs)
{
    if (nowMs < 0.0) nowMs = juce::Time::getMillisecondCounterHiRes();
    if (numTaps > 0 && nowMs - taps[(size_t) (numTaps - 1)] > 2000.0) numTaps = 0; // new run of taps
    if (numTaps == (int) taps.size()) { std::rotate (taps.begin(), taps.begin() + 1, taps.end()); --numTaps; }
    taps[(size_t) numTaps++] = nowMs;
    if (numTaps >= 2)
    {
        const double avg = (taps[(size_t) (numTaps - 1)] - taps[0]) / (numTaps - 1);
        const float bpm = juce::jlimit (40.0f, 240.0f, (float) (60000.0 / avg));
        tapBpm.store (bpm);
        apvts.state.setProperty ("tapBpm", bpm, nullptr);
    }
}

// Diagnostics / bug-report text (no audio, no personal data): build, host,
// audio setup, latency, load and every parameter that differs from default.
juce::String VocalEraProcessor::diagnosticsReport() const
{
    juce::String s;
    auto line = [&s] (const juce::String& k, const juce::String& v) { s << k.paddedRight (' ', 18) << v << "\n"; };
    s << "Cuzzi Box Vocal Era - diagnostics\n=================================\n";
    line ("Version", CUZZI_VERSION_STRING);
    line ("Built", juce::String (__DATE__) + " " + __TIME__);
    line ("JUCE", juce::SystemStats::getJUCEVersion());
    line ("Format", juce::AudioProcessor::getWrapperTypeDescription (wrapperType));
    line ("Host", juce::PluginHostType().getHostDescription());
    line ("OS", juce::SystemStats::getOperatingSystemName() + (juce::SystemStats::isOperatingSystem64Bit() ? " (64-bit)" : ""));
    line ("CPU", juce::SystemStats::getCpuModel() + ", " + juce::String (juce::SystemStats::getNumCpus()) + " cores");
    line ("Sample rate", juce::String (preparedRate, 0) + " Hz");
    line ("Block size", juce::String (preparedBlock) + " (max per call)");
    line ("Channels", juce::String (getTotalNumInputChannels()) + " in / " + juce::String (getTotalNumOutputChannels()) + " out");
    const double sr = preparedRate > 0.0 ? preparedRate : 48000.0;
    line ("Latency", juce::String (getLatencySamples()) + " samples (" + juce::String (1000.0 * getLatencySamples() / sr, 2) + " ms)"
                     + "  MIX " + juce::String (chain.getLatencySamples (false)) + " / TRACK " + juce::String (chain.getLatencySamples (true)));
    line ("Mode", juce::String (chain.isTrackMode() ? "TRACK" : "MIX") + (getP (raw.lowCpu) > 0.5f ? ", LOW CPU" : "")
                  + (monoCheck.load() ? ", MONO check on" : ""));
    line ("CPU load", juce::String (meters.cpuLoad.load() * 100.0f, 1) + " % of real time (peak " + juce::String (meters.cpuPeak.load() * 100.0f, 1) + " %)");
    line ("Clip", juce::String ("in ") + (meters.inClip.load() ? "YES" : "no") + ", out " + (meters.outClip.load() ? "YES" : "no"));
    line ("Era / preset", getEra (currentEra.load()).name + juce::String (" / ") + (presets != nullptr ? presets->currentName() : juce::String()));
    line ("Tune notes", "0x" + juce::String::toHexString (getTuneNoteMask()));
    line ("Smart Tune", autoFixStatus().isEmpty() ? juce::String ("idle") : autoFixStatus());
    s << "\nParameters changed from default:\n";
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (std::abs (rp->getValue() - rp->getDefaultValue()) > 1.0e-5f)
                s << "  " << rp->getParameterID().paddedRight (' ', 16) << rp->getCurrentValueAsText() << "\n";
    return s;
}
