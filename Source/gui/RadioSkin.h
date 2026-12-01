#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Layout.h"
#include <array>

// "Car radio v2" skin: everything that decides how the panel LOOKS lives
// here (faceplate render, glass, fonts, palette), so the skin can be swapped
// without touching behaviour.
namespace cb::ui::skin
{
namespace col
{
    inline const juce::Colour phosphor    { 0xff8dffa6 };   // screen green
    inline const juce::Colour phosphorDim { 0xff2c7444 };
    inline const juce::Colour phosphorLow { 0xff15361f };
    inline const juce::Colour amber       { 0xffffc451 };   // readouts
    inline const juce::Colour cyan        { 0xff5ee6ff };
    inline const juce::Colour red         { 0xffff4a3d };
    inline const juce::Colour labelInk    { 0xff17191c };
    inline const juce::Colour pill        { 0xffe9ebee };
    inline const juce::Colour keyText     { 0xfff4f4f2 };
}

juce::Font ui (float height, bool bold = true);
juce::Font script (float height);

// Renders the static panel (chrome faceplate + printed/vector details) at
// `scale` pixels per UI unit.
juce::Image renderPanel (float scale);

// Screen glass: call drawGlass first in a screen's paint(), drawGlassOverlay
// last (paintOverChildren) for the reflections.
void drawGlass (juce::Graphics&, juce::Rectangle<float>);
void drawGlassOverlay (juce::Graphics&, juce::Rectangle<float>);
void drawScreenTabs (juce::Graphics&, juce::Rectangle<float> area, int active, std::array<juce::Rectangle<float>, 4>& hitAreas);

// Label pill above a big knob (light enamel plate, dark text)
void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool lit);
// Engraved dark text on chrome (deck labels)
void drawEngravedText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float height, bool lit);
// Red jewel lamp
void drawJewel (juce::Graphics&, juce::Point<float> centre, float radius, bool on);
} // namespace cb::ui::skin
