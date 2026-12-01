#pragma once

#include <cmath>
#include <juce_audio_processors/juce_audio_processors.h>

// All parameter IDs live here so the DSP, eras, GUI and tests agree.
namespace cb::pid
{
    // Global / I/O
    inline constexpr const char* inTrim   = "inTrim";
    inline constexpr const char* noise    = "noise";  // one-knob suppressor (0 = off)
    inline constexpr const char* mic      = "mic";
    inline constexpr const char* bypass   = "bypass";
    inline constexpr const char* trackMode = "trackMode"; // low-latency TRACK mode

    // EASY mode macros (offsets on top of the full chain; 50 = neutral)
    inline constexpr const char* easyClean = "easyClean";
    inline constexpr const char* easyWarm  = "easyWarm";
    inline constexpr const char* easyBig   = "easyBig";
    inline constexpr const char* easySpace = "easySpace";
    inline constexpr const char* easyTune  = "easyTune";  // 0 = TUNE as set in Advanced
    inline constexpr const char* mix      = "mix";
    inline constexpr const char* output   = "output";

    // Macro one-knobs (each moves several internal settings)
    inline constexpr const char* drive     = "drive";
    inline constexpr const char* smooth    = "smooth";
    inline constexpr const char* tame      = "tame";
    inline constexpr const char* smoothRes = "smoothRes";
    inline constexpr const char* warmth    = "warmth";
    inline constexpr const char* presence  = "presence";
    inline constexpr const char* air       = "air";
    inline constexpr const char* echo      = "echo";
    inline constexpr const char* space     = "space";
    inline constexpr const char* width     = "width";
    inline constexpr const char* ride      = "ride";      // vocal rider amount
    inline constexpr const char* toneTilt  = "toneTilt";  // TONE knob: dark <-> bright tilt

    // Advanced: rider
    inline constexpr const char* rideTarget = "rideTarget";
    inline constexpr const char* rideSpeed  = "rideSpeed";
    // Advanced: mic
    inline constexpr const char* micProx  = "micProx";
    inline constexpr const char* micColor = "micColor";
    // Advanced: de-esser
    inline constexpr const char* deessFreq  = "deessFreq";
    inline constexpr const char* deessRange = "deessRange";
    inline constexpr const char* deessAuto  = "deessAuto";   // FREQ follows the S
    inline constexpr const char* deessSens  = "deessSens";
    inline constexpr const char* deessMode  = "deessMode";   // Wide / Narrow
    inline constexpr const char* deessListen = "deessListen";
    inline constexpr const char* sProtect   = "sProtect";    // keep S out of echo/reverb sends
    // Advanced: resonance tamer
    inline constexpr const char* resDepth = "resDepth";
    inline constexpr const char* resSpeed = "resSpeed";
    inline constexpr const char* resSharp = "resSharp";
    // Advanced: compressor
    inline constexpr const char* compMode    = "compMode";
    inline constexpr const char* compThresh  = "compThresh";
    inline constexpr const char* compRatio   = "compRatio";
    inline constexpr const char* compAttack  = "compAttack";
    inline constexpr const char* compRelease = "compRelease";
    // Advanced: saturation
    inline constexpr const char* satMode     = "satMode";
    inline constexpr const char* satMaxDrive = "satMaxDrive";
    inline constexpr const char* satBias     = "satBias";
    // Advanced: tone + 4-band EQ
    inline constexpr const char* hpf      = "hpf";
    inline constexpr const char* warmFreq = "warmFreq";
    inline constexpr const char* presFreq = "presFreq";
    inline constexpr const char* airFreq  = "airFreq";
    inline constexpr const char* eq1Freq = "eq1Freq";
    inline constexpr const char* eq1Gain = "eq1Gain";
    inline constexpr const char* eq2Freq = "eq2Freq";
    inline constexpr const char* eq2Gain = "eq2Gain";
    inline constexpr const char* eq2Q    = "eq2Q";
    inline constexpr const char* eq3Freq = "eq3Freq";
    inline constexpr const char* eq3Gain = "eq3Gain";
    inline constexpr const char* eq3Q    = "eq3Q";
    inline constexpr const char* eq4Freq = "eq4Freq";
    inline constexpr const char* eq4Gain = "eq4Gain";
    // Advanced: echo
    inline constexpr const char* echoSync     = "echoSync";
    inline constexpr const char* echoNote     = "echoNote";
    inline constexpr const char* echoTime     = "echoTime";
    inline constexpr const char* echoFeedback = "echoFeedback";
    inline constexpr const char* echoLowCut   = "echoLowCut";
    inline constexpr const char* echoHighCut  = "echoHighCut";
    inline constexpr const char* echoWow      = "echoWow";
    inline constexpr const char* echoDuck     = "echoDuck";
    // Advanced: space
    inline constexpr const char* spaceType     = "spaceType";
    inline constexpr const char* spaceDecay    = "spaceDecay";
    inline constexpr const char* spacePreDelay = "spacePreDelay";
    inline constexpr const char* spaceDamp     = "spaceDamp";
    inline constexpr const char* spaceDuck     = "spaceDuck";
    inline constexpr const char* duckRelease   = "duckRelease"; // echo + space duck recovery
    inline constexpr const char* spaceLowCut   = "spaceLowCut";   // low-cut on the reverb return (Hz)
    // Advanced: width / doubler
    inline constexpr const char* widthMode   = "widthMode";   // Micro Shift / Doubler / Wide
    inline constexpr const char* dblDelay    = "dblDelay";    // Width Delay (ms)
    inline constexpr const char* dblDetune   = "dblDetune";   // Width Detune (cents)
    inline constexpr const char* widthLowCut = "widthLowCut"; // Width Tone / low-cut on the wet (Hz)
    // Tune (phase 2 DSP; parameters + UI exist now so sessions keep the settings)
    inline constexpr const char* tuneOn       = "tuneOn";
    inline constexpr const char* tuneKey      = "tuneKey";
    inline constexpr const char* tuneScale    = "tuneScale";
    inline constexpr const char* tuneSpeed    = "tuneSpeed";
    inline constexpr const char* tuneHumanize = "tuneHumanize";
    inline constexpr const char* tuneRefMode  = "tuneRefMode";  // A440 / Auto / Manual
    inline constexpr const char* tuneRefCents = "tuneRefCents"; // manual reference offset (cents)
    inline constexpr const char* tuneAutoFix  = "tuneAutoFix";
    inline constexpr const char* tuneMidi     = "tuneMidi";     // Off / Scale (held notes) / Notes (latest note)
    inline constexpr const char* echoThrow    = "echoThrow";    // momentary dub throw
    inline constexpr const char* harmony      = "harmony";      // backing harmony level
    inline constexpr const char* harmMode     = "harmMode";
    // per-section bypass (MIC TAME SMOOTH DRIVE TONE ECHO SPACE WIDTH) + low-CPU mode
    inline constexpr const char* bypMic    = "bypMic";
    inline constexpr const char* bypTame   = "bypTame";
    inline constexpr const char* bypSmooth = "bypSmooth";
    inline constexpr const char* bypDrive  = "bypDrive";
    inline constexpr const char* bypTone   = "bypTone";
    inline constexpr const char* bypEcho   = "bypEcho";
    inline constexpr const char* bypSpace  = "bypSpace";
    inline constexpr const char* bypWidth  = "bypWidth";
    inline constexpr const char* lowCpu    = "lowCpu";
    inline constexpr const char* limitOn      = "limitOn";      // FINAL true-peak limiter
    inline constexpr const char* limitCeiling = "limitCeiling"; // dBTP  // SMART TUNE: bounded self-adjusting assist
}

namespace cb
{
// TIGHTNESS (0-100, stored in tuneSpeed): 0 = light / natural (~100 ms retune),
// 50 = pop (~16 ms), 100 = hard snap (0 ms). The curve is a power law so the
// middle of the knob sits at pop. Default 60 is a little tighter than pop.
inline constexpr float kTuneTightnessGamma = 2.643856189f; // 0.5 ^ g = 0.16
inline constexpr float kTuneDefaultTightness = 60.0f;      // ~8.8 ms

inline float tightnessToRetuneMs (float tightness01) noexcept
{
    tightness01 = std::clamp (tightness01, 0.0f, 1.0f);
    return 100.0f * std::pow (1.0f - tightness01, kTuneTightnessGamma);
}
inline float retuneMsToTightness (float ms) noexcept
{
    if (ms <= 0.0f) return 1.0f;
    const float n = std::clamp (ms, 0.0f, 100.0f) / 100.0f;
    return 1.0f - std::pow (n, 1.0f / kTuneTightnessGamma);
}
// Humanize follows the same gesture: 30 at light, ~13 at pop, 0 at hard.
inline float tightnessToHumanize01 (float tightness01) noexcept
{
    tightness01 = std::clamp (tightness01, 0.0f, 1.0f);
    return 0.30f * std::pow (1.0f - tightness01, 1.2f);
}

    juce::StringArray micNames();
    juce::StringArray echoNoteNames();
    juce::StringArray widthModeNames();
    juce::StringArray tuneKeyNames();
    juce::StringArray tuneScaleNames();
    juce::StringArray tuneRefModeNames();
    juce::StringArray tuneMidiNames();
    int tuneScaleMask (int keyIndex, int scaleIndex); // 12-bit pitch-class mask (bit 0 = C)
    float echoNoteBeats (int index); // length of the note in quarter-note beats

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
