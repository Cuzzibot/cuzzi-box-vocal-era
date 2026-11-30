#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace cb
{
// Era presets: each one loads the whole chain (mic, dynamics, colour, FX,
// and the Advanced settings behind the macros). Tweak from there.
struct EraSetting { const char* paramId; float value; };

struct Era
{
    const char* name;       // full name (host program name)
    const char* keyLabel;   // push-button key label
    const char* dialLabel;  // label on the amber dial scale
    const EraSetting* settings;
    int numSettings;
};

int getNumEras();
const Era& getEra (int index);

// Applies an era to the parameters (notifies host). Call from the message thread.
void applyEra (juce::AudioProcessorValueTreeState& apvts, int index);
}
