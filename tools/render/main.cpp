// Offline renderer for listening tests: runs a WAV through the full plug-in
// (same processor the hosts load) and writes a 24-bit WAV, latency-aligned
// with the input. Usage:
//   CuzziRender <in> <out.wav> [--era 0..4|-1] [--tune off|natural|hard]
//               [--key 0..11] [--scale 0..7] [--start s] [--dur s] [--preroll s]
//               [--nofx] [--set paramId=value ...] [--dry]
//   e.g. --set trackMode=1 renders in the low-latency TRACK mode
//   --analyze runs MAKE IT SOUND GOOD on the region first, prints the result
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Parameters.h"
#include "Eras.h"
using namespace cb;

static void setParam (VocalEraProcessor& p, const juce::String& id, float value)
{
    if (auto* prm = p.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    else
        std::cerr << "unknown param " << id << std::endl;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 3) { std::cerr << "usage: CuzziRender in out.wav [options]" << std::endl; return 1; }
    const juce::File in (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    int era = -1, preset = -1, key = 9, scale = 1;
    juce::String tune;
    double start = 0.0, dur = 10.0, preroll = 2.0;
    bool nofx = false, dry = false;
    juce::StringArray sets;
    juce::String pitchLog;
    bool autoKey = false, analyze = false, fixTune = false, smartStats = false;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        auto next = [&] { return i + 1 < argc ? juce::String (argv[++i]) : juce::String(); };
        if (a == "--era") era = next().getIntValue();
        else if (a == "--preset") preset = next().getIntValue();
        else if (a == "--tune") tune = next();
        else if (a == "--key") key = next().getIntValue();
        else if (a == "--scale") scale = next().getIntValue();
        else if (a == "--start") start = next().getDoubleValue();
        else if (a == "--dur") dur = next().getDoubleValue();
        else if (a == "--preroll") preroll = next().getDoubleValue();
        else if (a == "--nofx") nofx = true;
        else if (a == "--dry") dry = true;
        else if (a == "--set") sets.add (next());
        else if (a == "--pitchlog") pitchLog = next();
        else if (a == "--autokey") autoKey = true;
        else if (a == "--analyze") analyze = true;
        else if (a == "--fixtune") fixTune = true;
        else if (a == "--smartstats") smartStats = true;
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (in));
    if (reader == nullptr) { std::cerr << "cannot read " << in.getFullPathName() << std::endl; return 1; }
    const double sr = reader->sampleRate;
    const auto startS = (juce::int64) (start * sr);
    const auto preS = (juce::int64) std::min ((double) startS, preroll * sr);
    const auto outLen = (juce::int64) (dur * sr);
    const auto readFrom = startS - preS;
    const int block = 128;

    VocalEraProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, block);
    proc.prepareToPlay (sr, block);
    if (era >= 0) proc.loadEra (era);
    if (preset >= 0) proc.loadStarterPreset (preset); // factory preset as the plug-in loads it
    if (tune.isEmpty()) tune = preset >= 0 ? "keep" : "off"; // keep = leave TUNE as the preset set it
    proc.setTuneNoteMask (tuneScaleMask (key, scale));
    setParam (proc, pid::tuneKey, (float) key);
    setParam (proc, pid::tuneScale, (float) scale);
    if (tune == "natural") { setParam (proc, pid::tuneOn, 1.0f); setParam (proc, pid::tuneSpeed, cb::kTuneStyles[0].retuneMs); setParam (proc, pid::tuneHumanize, cb::kTuneStyles[0].humanize); }
    else if (tune == "pop") { setParam (proc, pid::tuneOn, 1.0f); setParam (proc, pid::tuneSpeed, cb::kTuneStyles[1].retuneMs); setParam (proc, pid::tuneHumanize, cb::kTuneStyles[1].humanize); }
    else if (tune == "hard") { setParam (proc, pid::tuneOn, 1.0f); setParam (proc, pid::tuneSpeed, cb::kTuneStyles[2].retuneMs); setParam (proc, pid::tuneHumanize, cb::kTuneStyles[2].humanize); }
    else if (tune != "keep") setParam (proc, pid::tuneOn, 0.0f);
    if (nofx) { setParam (proc, pid::echo, 0.0f); setParam (proc, pid::space, 0.0f); setParam (proc, pid::width, 0.0f); }
    for (auto& s : sets) setParam (proc, s.upToFirstOccurrenceOf ("=", false, false), s.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    proc.prepareToPlay (sr, block); // re-prepare so TRACK mode (latency) set via --set applies

    const int lat = dry ? 0 : proc.getLatencySamples();
    const auto total = preS + outLen + lat;
    juce::AudioBuffer<float> all (2, (int) total);
    all.clear();
    {
        juce::AudioBuffer<float> tmp ((int) reader->numChannels, (int) total);
        tmp.clear();
        const auto avail = juce::jmin (total, reader->lengthInSamples - readFrom);
        reader->read (&tmp, 0, (int) juce::jmax ((juce::int64) 0, avail), readFrom, true, true);
        for (int c = 0; c < 2; ++c)
            all.copyFrom (c, 0, tmp, juce::jmin (c, (int) reader->numChannels - 1), 0, (int) total);
    }

    if (autoKey)
    {
        // AUTO KEY on the input (what the sidechain would hear), on the render region
        std::vector<float> mono;
        const int dec = juce::jmax (1, (int) std::lround (sr / 12000.0));
        cb::dsp::KeyDetector kd;
        kd.prepare (sr);
        kd.startListening();
        kd.push (all.getArrayOfReadPointers(), 2, (int) total, 1);
        juce::ignoreUnused (mono, dec);
        const auto r = kd.analyseCollected (0.0f);
        std::cout << "AUTO KEY: tuning " << r.tuningCents << " ct;";
        for (auto& c : r.candidates) std::cout << "  " << cb::dsp::KeyDetector::name (c, false) << " " << juce::roundToInt (c.confidence * 100) << "%";
        std::cout << std::endl;
    }

    if (analyze && ! dry)
    {
        // MAKE IT SOUND GOOD on the render region, then render with the result
        juce::AudioBuffer<float> copy (all);
        juce::MidiBuffer midi;
        proc.startAnalyze();
        for (int pos = 0; pos < (int) total && proc.isAnalyzing(); pos += block)
        {
            juce::AudioBuffer<float> view (copy.getArrayOfWritePointers(), 2, pos, juce::jmin (block, (int) total - pos));
            proc.processBlock (view, midi);
        }
        const auto& st = proc.finishAnalyze();
        std::cout << "ANALYZE: " << proc.analyzeSummary() << "  (active rms " << st.activeRmsDb << " dBFS, peak " << st.peakDb
                  << ", crest " << st.crestDb << ", sib " << st.sibilanceDb << "/" << st.sibPeakDb << " dB, rumble " << st.rumbleDb
                  << ", bright " << st.brightnessDb << ")" << std::endl;
        for (auto* id : { "inTrim", "ride", "smooth", "tame", "hpf", "air", "presence", "tuneKey", "tuneScale", "tuneRefMode", "easyTune" })
            std::cout << "  " << id << " = " << proc.apvts.getRawParameterValue (id)->load() << std::endl;
        proc.prepareToPlay (sr, block);
    }

    const int tickEvery = juce::jmax (1, (int) std::lround (sr / 20.0 / block)); // SMART TUNE ticks at ~20 Hz of audio time
    auto printSmart = [&] (const char* tag)
    {
        const auto& st = proc.getSmartTune().getStats();
        const auto& a = proc.getSmartTune().getAssist();
        std::cout << tag << ": held-note error in " << st.inputCents << " ct -> out " << st.residualCents << " ct (median, last 4 s)"
                  << "; warble +" << st.warbleCents << " ct; steps " << st.stepsPerSec << "/s; flips " << st.flipsPerSec
                  << "/s; wrong-degree " << st.wrongDegPct << "%; breaths shifted " << st.breathShiftPct << "%"
                  << " | assist speed " << a.speedTrim << " human " << a.humanTrim << " hyst " << a.hysteresis << " glide " << a.transMs
                  << " ms breath " << (int) a.breathGuard << " extra 0x" << juce::String::toHexString (a.extraMask) << std::endl;
    };
    if (fixTune && ! dry)
    {
        juce::AudioBuffer<float> copy (all);
        juce::MidiBuffer midi;
        proc.startTuneFix();
        int b = 0;
        for (int pos = 0; pos < (int) total && proc.isTuneFixing(); pos += block, ++b)
        {
            juce::AudioBuffer<float> view (copy.getArrayOfWritePointers(), 2, pos, juce::jmin (block, (int) total - pos));
            proc.processBlock (view, midi);
            if (b % tickEvery == 0) proc.smartTuneTick();
        }
        proc.smartTuneTick();
        printSmart ("BEFORE FIX");
        if (proc.isTuneFixing()) proc.finishTuneFix();
        std::cout << "FIX MY TUNE: " << proc.tuneFixSummary() << "  (vibrato " << proc.getLastTuneFix().vibratoCents << " ct, slides "
                  << proc.getLastTuneFix().slidePct << "%, ref conf " << proc.getLastTuneFix().refConf << ")" << std::endl;
        proc.prepareToPlay (sr, block);
    }

    if (! dry)
    {
        juce::MidiBuffer midi;
        juce::String log;
        int tickB = 0;
        for (int pos = 0; pos < (int) total; pos += block)
        {
            const int len = juce::jmin (block, (int) total - pos);
            juce::AudioBuffer<float> view (all.getArrayOfWritePointers(), 2, pos, len);
            proc.processBlock (view, midi);
            if (++tickB % tickEvery == 0) proc.smartTuneTick();
            if (pitchLog.isNotEmpty())
                log << juce::String ((double) (pos + len) / sr - (double) preS / sr, 4) << " "
                    << proc.meters.pitchIn.load() << " " << proc.meters.pitchOut.load() << " "
                    << proc.meters.tuneRefCents.load() << " " << proc.meters.tuneAutoRefConf.load() << "\n";
        }
        if (pitchLog.isNotEmpty())
            juce::File::getCurrentWorkingDirectory().getChildFile (pitchLog).replaceWithText (log);
    }

    juce::AudioBuffer<float> res (2, (int) outLen);
    for (int c = 0; c < 2; ++c) res.copyFrom (c, 0, all, c, (int) (preS + lat), (int) outLen);

    out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (out.createOutputStream().release());
    auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr) { std::cerr << "cannot write" << std::endl; return 1; }
    writer->writeFromAudioSampleBuffer (res, 0, res.getNumSamples());
    writer.reset();
    std::cout << "wrote " << out.getFullPathName() << " (latency " << lat << " samples)" << std::endl;
    if (smartStats || fixTune) printSmart (fixTune ? "AFTER FIX" : "SMART TUNE");
    return 0;
}
