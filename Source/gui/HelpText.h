#pragma once

#include <juce_core/juce_core.h>
#include <map>

namespace cb::ui
{
// Plain-language help for every user-facing control (tooltips + GUIDE line).
inline juce::String plainHelp (const juce::String& paramId, const juce::String& fallback = {})
{
    static const std::map<juce::String, const char*> help {
        { "noise", "NOISE: one-knob suppressor at the start of the chain. 0 is off; turn up to tuck down hiss and room between phrases, without chopping breaths." },
        { "inTrim",   "INPUT: how loud your vocal comes in. Aim for the meter to sit mid-scale; MAKE IT SOUND GOOD sets it for you." },
        { "mic",      "MIC: picks a microphone character (tube, ribbon, dynamic, broadcast, bright, phone)." },
        { "micProx",  "PROXIMITY: how close the mic sounds. More = bassier and more intimate." },
        { "micColor", "COLOR: how strongly the mic's character is applied." },
        { "drive",    "DRIVE: tape/tube warmth and grit. A little thickens, a lot distorts." },
        { "smooth",   "SMOOTH: evens out loud and quiet words (compression)." },
        { "tame",     "TAME: turns down harsh S and SH sounds (de-esser)." },
        { "tuneMidi",   "MIDI: play notes into the plug-in. SCALE = held notes become the scale, NOTES = sing exactly the note you hold." },
        { "tuneAutoFix","AUTO-FIX: fixes warble, robotic steps and tuned breaths by itself, within safe limits." },
        { "echoThrow",  "THROW: hold to throw the vocal into a long echo; let go and it rings out." },
        { "bypMic",     "BYPASS: switch the MIC stage out to compare (click-free)." },
        { "bypTame",    "TAME OFF: switch the de-esser out to compare." },
        { "bypSmooth",  "BYPASS: switch the compressor and resonance tamer out to compare." },
        { "bypDrive",   "BYPASS: switch DRIVE out to compare (timing stays the same)." },
        { "bypTone",    "BYPASS: switch TONE / EQ out to compare." },
        { "bypEcho",    "BYPASS: switch the echo out." },
        { "bypSpace",   "BYPASS: switch the reverb out." },
        { "bypWidth",   "BYPASS: switch WIDTH out (good for a mono check)." },
        { "lowCpu",     "LOW CPU: no harmony or resonance tamer, lighter reverb modulation. Same latency." },
        { "harmony",    "HARMONY: adds backing voices that follow your key (MIX mode only)." },
        { "harmMode",   "VOICES: +3rd, +5th, both, or an octave up / down." },
        { "limitOn",    "LIMIT: a final true-peak limiter so the output never clips, even between samples." },
        { "limitCeiling", "CEILING: the loudest the output may get (dB true peak). -1 is a safe default." },
        { "deessFreq",  "FREQ: where the S lives (used when AUTO is off). 4-10 kHz is typical." },
        { "deessRange", "RANGE: the most an S can be turned down." },
        { "deessAuto",  "AUTO: FREQ follows your S sounds by itself." },
        { "deessSens",  "SENS: higher catches softer S sounds. It learns your voice, so dark and bright singers both work." },
        { "deessMode",  "BAND: WIDE turns down everything above FREQ, NARROW only a band around it." },
        { "deessListen","LISTEN: hear only what the de-esser is cutting. Turn it off when done!" },
        { "sProtect",   "S-PROT: keeps S sounds out of the echo and reverb so they don't splash." },
        { "smoothRes","RES: removes ringing, honky resonances in the voice." },
        { "toneTilt", "TONE: left = darker, right = brighter." },
        { "warmth",   "WARMTH: low-mid body. More = fuller, less = thinner." },
        { "presence", "PRESENCE: helps words cut through the beat." },
        { "air",      "AIR: sparkle on the very top." },
        { "hpf",      "LOW CUT: removes rumble and boominess below the voice." },
        { "echo",     "ECHO: tape echo amount. It ducks under your words and repeats in the gaps." },
        { "echoTime", "TIME: echo delay in ms (when SYNC is off)." },
        { "echoFeedback", "FDBK: how many times the echo repeats." },
        { "echoDuck", "DUCK: how much the echo dips while you sing." },
        { "space",    "SPACE: reverb amount. It ducks under your words and blooms in the gaps." },
        { "spaceDecay", "DECAY: how long the reverb rings." },
        { "spacePreDelay", "PRE-DELAY: a short gap before the reverb starts, keeps words clear." },
        { "spaceDuck", "DUCK: how much the reverb dips while you sing." },
        { "duckRelease", "RELEASE: how fast reverb and echo come back after you stop singing." },
        { "spaceLowCut", "LOW CUT: keeps the reverb out of the low end so the mix stays clear." },
        { "width",    "WIDTH: makes the vocal wider (micro shift, doubler or stereo widening)." },
        { "ride",     "RIDE: automatically rides the level so quiet lines come up and loud ones go down." },
        { "mix",      "MIX: blend between your dry vocal (0) and the full chain (100)." },
        { "output",   "OUTPUT: final level. The safety ceiling stops it from clipping." },
        { "tuneOn",   "TUNE: pitch correction on/off." },
        { "tuneSpeed","TIGHTNESS: one knob from light and natural (about 100 ms) through pop in the middle to a hard snap at the far right (0 ms)." },
        { "tuneHumanize", "HUMANIZE: leaves small natural drift alone." },
        { "tuneRefMode", "REF: A440 (standard). AUTO only follows a recording that is clearly off concert pitch (about 25 cents+). MANUAL sets an offset in cents." },
        { "trackMode","TRACK: low-latency mode for recording through the plug-in." },
    };
    auto it = help.find (paramId);
    return it != help.end() ? juce::String (it->second) : fallback;
}
} // namespace cb::ui
