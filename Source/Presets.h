#pragma once

#include "Eras.h"

namespace cb
{
// Starter presets: an era plus a few overrides, grouped by category. The
// names are plain style descriptions (artist names are only internal style
// references, never shown).
struct StarterPreset
{
    const char* name;
    const char* category;
    const char* blurb;      // one plain-language line for the screen / guide
    int era;
    const EraSetting* overrides;
    int numOverrides;
};

int getNumStarterPresets();
const StarterPreset& getStarterPreset (int index);

// Loads the era, resets the EASY macros to neutral, then applies the
// overrides. Message thread.
void applyStarterPreset (juce::AudioProcessorValueTreeState&, int index);
}
