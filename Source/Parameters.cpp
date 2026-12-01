#include "Parameters.h"

namespace cb
{
juce::StringArray micNames()
{
    return { "Vintage Tube Condenser", "Ribbon", "70s Dynamic",
             "Broadcast Dynamic", "Modern Bright Condenser", "Phone" };
}

juce::StringArray widthModeNames()
{
    return { "Micro Shift", "Doubler", "Wide" };
}

juce::StringArray tuneKeyNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::StringArray tuneScaleNames()
{
    return { "Major", "Minor", "Harmonic Minor", "Major Pent", "Minor Pent", "Dorian", "Phrygian", "Chromatic", "Custom" };
}

juce::StringArray tuneMidiNames()
{
    return { "Off", "Scale", "Notes" };
}

juce::StringArray tuneRefModeNames()
{
    return { "A440", "AUTO", "MANUAL" };
}

int tuneScaleMask (int key, int scale)
{
    static const int intervals[8][8] = {
        { 0, 2, 4, 5, 7, 9, 11, -1 }, { 0, 2, 3, 5, 7, 8, 10, -1 }, { 0, 2, 3, 5, 7, 8, 11, -1 },
        { 0, 2, 4, 7, 9, -1, -1, -1 }, { 0, 3, 5, 7, 10, -1, -1, -1 }, { 0, 2, 3, 5, 7, 9, 10, -1 },
        { 0, 1, 3, 5, 7, 8, 10, -1 },  { -2, -1, -1, -1, -1, -1, -1, -1 } };
    scale = juce::jlimit (0, 7, scale);
    key = juce::jlimit (0, 11, key);
    if (intervals[scale][0] == -2) return 0xFFF;
    int mask = 0;
    for (int i : intervals[scale])
        if (i >= 0) mask |= 1 << ((key + i) % 12);
    return mask;
}

juce::StringArray echoNoteNames()
{
    return { "1/2", "1/4 D", "1/4", "1/4 T", "1/8 D", "1/8", "1/8 T", "1/16" };
}

float echoNoteBeats (int index)
{
    static constexpr float beats[] = { 2.0f, 1.5f, 1.0f, 2.0f / 3.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f };
    return beats[juce::jlimit (0, 7, index)];
}

namespace
{
    using APF = juce::AudioParameterFloat;
    using APC = juce::AudioParameterChoice;
    using APB = juce::AudioParameterBool;
    using Attr = juce::AudioParameterFloatAttributes;

    juce::ParameterID id (const char* s) { return { s, 1 }; }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    Attr withUnit (const juce::String& unit, int decimals = 1)
    {
        return Attr().withLabel (unit).withStringFromValueFunction (
            [decimals] (float v, int) { return juce::String (v, decimals); });
    }

    Attr hzAttr()
    {
        return Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + "k" : juce::String (juce::roundToInt (v));
        });
    }

    Attr pctAttr() { return withUnit ("%", 0); }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addGroup = [&layout] (const char* gid, const char* name, auto&&... params)
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> (gid, name, "|");
        (g->addChild (std::move (params)), ...);
        layout.add (std::move (g));
    };

    // ---- Main / macro section --------------------------------------------
    addGroup ("main", "Main",
        std::make_unique<APF> (id (pid::inTrim), "Input", juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::noise), "Noise", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 18.0f, pctAttr()),
        std::make_unique<APC> (id (pid::mic), "Mic", micNames(), 0),
        std::make_unique<APF> (id (pid::drive), "Drive", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, pctAttr()),
        std::make_unique<APF> (id (pid::smooth), "Smooth", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 45.0f, pctAttr()),
        std::make_unique<APF> (id (pid::tame), "Tame", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pctAttr()),
        std::make_unique<APF> (id (pid::smoothRes), "Smooth Res", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, pctAttr()),
        std::make_unique<APF> (id (pid::warmth), "Warmth", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 10.0f, pctAttr()),
        std::make_unique<APF> (id (pid::presence), "Presence", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 20.0f, pctAttr()),
        std::make_unique<APF> (id (pid::air), "Air", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 25.0f, pctAttr()),
        std::make_unique<APF> (id (pid::echo), "Echo", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f, pctAttr()),
        std::make_unique<APF> (id (pid::space), "Space", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, pctAttr()),
        std::make_unique<APF> (id (pid::width), "Width", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pctAttr()),
        std::make_unique<APF> (id (pid::ride), "Ride", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pctAttr()),
        std::make_unique<APF> (id (pid::toneTilt), "Tone", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, pctAttr()),
        std::make_unique<APF> (id (pid::mix), "Mix", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pctAttr()),
        std::make_unique<APF> (id (pid::output), "Output", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.01f), 0.0f, withUnit ("dB")),
        std::make_unique<APB> (id (pid::bypass), "Bypass", false),
        std::make_unique<APB> (id (pid::trackMode), "Track Mode (low latency)", false));

    addGroup ("easy", "Easy",
        std::make_unique<APF> (id (pid::easyClean), "Easy Clean", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::easyWarm),  "Easy Warm",  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::easyBig),   "Easy Big",   juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::easySpace), "Easy Space", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::easyTune),  "Easy Tune",  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()));

    // ---- Advanced: per-stage controls ----------------------------------------
    addGroup ("ride", "Ride",
        std::make_unique<APF> (id (pid::rideTarget), "Ride Target", juce::NormalisableRange<float> (-30.0f, -6.0f, 0.1f), -18.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::rideSpeed), "Ride Speed", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()));

    addGroup ("mic", "Mic",
        std::make_unique<APF> (id (pid::micProx), "Mic Proximity", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::micColor), "Mic Color", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()));

    addGroup ("deess", "De-Ess",
        std::make_unique<APF> (id (pid::deessFreq), "De-Ess Freq", skewed (2000.0f, 12000.0f, 6000.0f, 1.0f), 6500.0f, hzAttr()),
        std::make_unique<APF> (id (pid::deessRange), "De-Ess Range", juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 10.0f, withUnit ("dB")),
        std::make_unique<APB> (id (pid::deessAuto), "De-Ess Auto Freq", true),
        std::make_unique<APF> (id (pid::deessSens), "De-Ess Sensitivity", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APC> (id (pid::deessMode), "De-Ess Band", juce::StringArray { "Wide", "Narrow" }, 0),
        std::make_unique<APB> (id (pid::deessListen), "De-Ess Listen", false),
        std::make_unique<APB> (id (pid::sProtect), "S-Protect Sends", true));

    addGroup ("res", "Smooth Res",
        std::make_unique<APF> (id (pid::resDepth), "Res Depth", juce::NormalisableRange<float> (0.0f, 18.0f, 0.1f), 8.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::resSpeed), "Res Speed", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()),
        std::make_unique<APF> (id (pid::resSharp), "Res Sharpness", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pctAttr()));

    addGroup ("comp", "Compressor",
        std::make_unique<APC> (id (pid::compMode), "Comp Mode", juce::StringArray { "Opto", "FET", "Vox" }, 0),
        std::make_unique<APF> (id (pid::compThresh), "Comp Threshold", juce::NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -24.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::compRatio), "Comp Ratio", skewed (1.0f, 20.0f, 4.0f, 0.01f), 4.0f, withUnit (":1")),
        std::make_unique<APF> (id (pid::compAttack), "Comp Attack", skewed (0.05f, 100.0f, 8.0f, 0.01f), 10.0f, withUnit ("ms", 2)),
        std::make_unique<APF> (id (pid::compRelease), "Comp Release", skewed (10.0f, 1500.0f, 150.0f, 0.1f), 150.0f, withUnit ("ms", 0)));

    addGroup ("sat", "Saturation",
        std::make_unique<APC> (id (pid::satMode), "Sat Mode", juce::StringArray { "Tape", "Tube", "Console" }, 0),
        std::make_unique<APF> (id (pid::satMaxDrive), "Sat Max Drive", juce::NormalisableRange<float> (0.0f, 36.0f, 0.1f), 24.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::satBias), "Sat Bias", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, pctAttr()));

    addGroup ("tone", "Tone",
        std::make_unique<APF> (id (pid::hpf), "Low Cut", skewed (20.0f, 400.0f, 90.0f, 1.0f), 80.0f, hzAttr()),
        std::make_unique<APF> (id (pid::warmFreq), "Warmth Freq", skewed (60.0f, 400.0f, 180.0f, 1.0f), 180.0f, hzAttr()),
        std::make_unique<APF> (id (pid::presFreq), "Presence Freq", skewed (1500.0f, 8000.0f, 4000.0f, 1.0f), 4000.0f, hzAttr()),
        std::make_unique<APF> (id (pid::airFreq), "Air Freq", skewed (6000.0f, 18000.0f, 11000.0f, 1.0f), 12000.0f, hzAttr()),
        std::make_unique<APF> (id (pid::eq1Freq), "EQ1 Freq", skewed (40.0f, 600.0f, 150.0f, 1.0f), 120.0f, hzAttr()),
        std::make_unique<APF> (id (pid::eq1Gain), "EQ1 Gain", juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::eq2Freq), "EQ2 Freq", skewed (150.0f, 3000.0f, 600.0f, 1.0f), 500.0f, hzAttr()),
        std::make_unique<APF> (id (pid::eq2Gain), "EQ2 Gain", juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::eq2Q), "EQ2 Q", skewed (0.3f, 8.0f, 1.2f, 0.01f), 1.0f, withUnit ("", 2)),
        std::make_unique<APF> (id (pid::eq3Freq), "EQ3 Freq", skewed (800.0f, 10000.0f, 3000.0f, 1.0f), 2500.0f, hzAttr()),
        std::make_unique<APF> (id (pid::eq3Gain), "EQ3 Gain", juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, withUnit ("dB")),
        std::make_unique<APF> (id (pid::eq3Q), "EQ3 Q", skewed (0.3f, 8.0f, 1.2f, 0.01f), 1.0f, withUnit ("", 2)),
        std::make_unique<APF> (id (pid::eq4Freq), "EQ4 Freq", skewed (4000.0f, 20000.0f, 10000.0f, 1.0f), 10000.0f, hzAttr()),
        std::make_unique<APF> (id (pid::eq4Gain), "EQ4 Gain", juce::NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f, withUnit ("dB")));

    addGroup ("echo", "Echo",
        std::make_unique<APB> (id (pid::echoSync), "Echo Sync", true),
        std::make_unique<APC> (id (pid::echoNote), "Echo Note", echoNoteNames(), 2),
        std::make_unique<APF> (id (pid::echoTime), "Echo Time", skewed (20.0f, 2000.0f, 350.0f, 0.1f), 375.0f, withUnit ("ms", 0)),
        std::make_unique<APF> (id (pid::echoFeedback), "Echo Feedback", juce::NormalisableRange<float> (0.0f, 95.0f, 0.1f), 35.0f, pctAttr()),
        std::make_unique<APF> (id (pid::echoLowCut), "Echo Low Cut", skewed (20.0f, 1000.0f, 200.0f, 1.0f), 200.0f, hzAttr()),
        std::make_unique<APF> (id (pid::echoHighCut), "Echo High Cut", skewed (1000.0f, 18000.0f, 4500.0f, 1.0f), 4500.0f, hzAttr()),
        std::make_unique<APF> (id (pid::echoWow), "Echo Wow/Flutter", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f, pctAttr()),
        std::make_unique<APF> (id (pid::echoDuck), "Echo Duck", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pctAttr()));

    addGroup ("space", "Space",
        std::make_unique<APC> (id (pid::spaceType), "Space Type", juce::StringArray { "Plate", "Spring", "Room" }, 0),
        std::make_unique<APF> (id (pid::spaceDecay), "Space Decay", skewed (0.2f, 10.0f, 1.8f, 0.01f), 1.8f, withUnit ("s", 2)),
        std::make_unique<APF> (id (pid::spacePreDelay), "Space Pre-Delay", juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f), 20.0f, withUnit ("ms", 0)),
        std::make_unique<APF> (id (pid::spaceDamp), "Space Damping", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f, pctAttr()),
        std::make_unique<APF> (id (pid::spaceDuck), "Space Duck", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f, pctAttr()),
        std::make_unique<APF> (id (pid::duckRelease), "Duck Release", skewed (40.0f, 2000.0f, 250.0f, 1.0f), 250.0f, withUnit ("ms", 0)),
        std::make_unique<APF> (id (pid::spaceLowCut), "Space Low Cut", skewed (20.0f, 500.0f, 140.0f, 1.0f), 120.0f, hzAttr()));

    addGroup ("width", "Width",
        std::make_unique<APC> (id (pid::widthMode), "Width Mode", widthModeNames(), 0),
        std::make_unique<APF> (id (pid::dblDetune), "Width Detune", juce::NormalisableRange<float> (0.0f, 25.0f, 0.1f), 9.0f, withUnit ("ct")),
        std::make_unique<APF> (id (pid::dblDelay), "Width Delay", juce::NormalisableRange<float> (2.0f, 30.0f, 0.1f), 12.0f, withUnit ("ms")),
        std::make_unique<APF> (id (pid::widthLowCut), "Width Low Cut", skewed (60.0f, 1200.0f, 300.0f, 1.0f), 250.0f, hzAttr()));

    addGroup ("tune", "Tune",
        std::make_unique<APB> (id (pid::tuneOn), "Tune On", false),
        std::make_unique<APC> (id (pid::tuneKey), "Tune Key", tuneKeyNames(), 0),
        std::make_unique<APC> (id (pid::tuneScale), "Tune Scale", tuneScaleNames(), 1),
        std::make_unique<APF> (id (pid::tuneSpeed), "Tightness", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), kTuneDefaultTightness, pctAttr()),
        std::make_unique<APF> (id (pid::tuneHumanize), "Tune Humanize", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f, pctAttr()),
        std::make_unique<APC> (id (pid::tuneRefMode), "Tune Reference", tuneRefModeNames(), 0),
        std::make_unique<APF> (id (pid::tuneRefCents), "Tune Ref Offset", juce::NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f, withUnit ("ct")),
        std::make_unique<APB> (id (pid::tuneAutoFix), "Tune Auto-Fix", true),
        std::make_unique<APC> (id (pid::tuneMidi), "Tune MIDI", tuneMidiNames(), 2),
        std::make_unique<APB> (id (pid::echoThrow), "Echo Throw", false),
        std::make_unique<APF> (id (pid::harmony), "Harmony", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr()),
        std::make_unique<APC> (id (pid::harmMode), "Harmony Voices", juce::StringArray { "+3rd", "+5th", "+3rd & +5th", "Oct Up", "Oct Down" }, 0),
        std::make_unique<APB> (id (pid::bypMic), "Bypass Mic", false),
        std::make_unique<APB> (id (pid::bypTame), "Bypass Tame", false),
        std::make_unique<APB> (id (pid::bypSmooth), "Bypass Smooth", false),
        std::make_unique<APB> (id (pid::bypDrive), "Bypass Drive", false),
        std::make_unique<APB> (id (pid::bypTone), "Bypass Tone", false),
        std::make_unique<APB> (id (pid::bypEcho), "Bypass Echo", false),
        std::make_unique<APB> (id (pid::bypSpace), "Bypass Space", false),
        std::make_unique<APB> (id (pid::bypWidth), "Bypass Width", false),
        std::make_unique<APB> (id (pid::lowCpu), "Low CPU", false),
        std::make_unique<APB> (id (pid::limitOn), "Limiter", true),
        std::make_unique<APF> (id (pid::limitCeiling), "Limiter Ceiling", juce::NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -1.0f, withUnit ("dBTP")));

    return layout;
}
} // namespace cb
