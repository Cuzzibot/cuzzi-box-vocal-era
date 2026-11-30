#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// All parameter IDs live here so the DSP, eras, GUI and tests agree.
namespace cb::pid
{
    // Global / I/O
    inline constexpr const char* inTrim   = "inTrim";
    inline constexpr const char* mic      = "mic";
    inline constexpr const char* bypass   = "bypass";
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

    // Advanced: mic
    inline constexpr const char* micProx  = "micProx";
    inline constexpr const char* micColor = "micColor";
    // Advanced: de-esser
    inline constexpr const char* deessFreq  = "deessFreq";
    inline constexpr const char* deessRange = "deessRange";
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
    // Advanced: width / doubler
    inline constexpr const char* widthMode   = "widthMode";   // Micro Shift / Doubler / Wide
    inline constexpr const char* dblDelay    = "dblDelay";    // Width Delay (ms)
    inline constexpr const char* dblDetune   = "dblDetune";   // Width Detune (cents)
    inline constexpr const char* widthLowCut = "widthLowCut"; // Width Tone / low-cut on the wet (Hz)
}

namespace cb
{
    juce::StringArray micNames();
    juce::StringArray echoNoteNames();
    juce::StringArray widthModeNames();
    float echoNoteBeats (int index); // length of the note in quarter-note beats

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
}
