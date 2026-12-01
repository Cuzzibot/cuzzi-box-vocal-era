#pragma once

#include <juce_graphics/juce_graphics.h>

// Panel geometry for the "car radio v2" skin (UI units, 1000 x 460).
// Kept separate from drawing so the skin layer can be swapped without
// touching the editor's behaviour.
namespace cb::ui::layout
{
inline constexpr int width = 1000, height = 460;

inline juce::Rectangle<float> plate()        { return { 0.0f, 0.0f, 1000.0f, 460.0f }; }
inline juce::Rectangle<float> grilleLeft()   { return { 20.0f, 18.0f, 214.0f, 424.0f }; }
inline juce::Rectangle<float> grilleRight()  { return { 766.0f, 18.0f, 214.0f, 424.0f }; }
inline juce::Rectangle<float> screenFrame()  { return { 250.0f, 16.0f, 500.0f, 300.0f }; }
inline juce::Rectangle<float> nameplate()    { return { 280.0f, 32.0f, 440.0f, 40.0f }; }
inline juce::Rectangle<float> glass()        { return { 280.0f, 80.0f, 440.0f, 164.0f }; }
inline juce::Rectangle<float> keyTray()      { return { 276.0f, 252.0f, 448.0f, 54.0f }; }
inline juce::Rectangle<float> tuneBlock()    { return { 640.0f, 256.0f, 80.0f, 46.0f }; }

// big knobs: 3 per side
inline constexpr float bigKnob = 96.0f;
inline juce::Point<float> bigKnobCentre (int index) // 0..2 left (top->bottom), 3..5 right
{
    const float x = index < 3 ? 127.0f : 873.0f;
    const float y = 100.0f + 136.0f * (float) (index % 3);
    return { x, y };
}
inline juce::Rectangle<float> bigLabel (int index)
{
    auto c = bigKnobCentre (index);
    return { c.x - 45.0f, c.y - 77.0f, 90.0f, 20.0f };
}

// deck row: NOISE INPUT RIDE WIDTH MIX OUTPUT, then lamp + speaker
inline constexpr int deckCount = 6;
inline constexpr int deckNoise = 0, deckInput = 1, deckRide = 2, deckWidth = 3, deckMix = 4, deckOutput = 5;
inline constexpr float smallKnob = 46.0f;
inline juce::Point<float> deckKnobCentre (int index) { return { 268.0f + 70.0f * (float) index, 384.0f }; }
inline juce::Rectangle<float> deckLabel (int index)
{
    auto c = deckKnobCentre (index);
    return { c.x - 34.0f, 340.0f, 68.0f, 16.0f };
}
inline juce::Point<float> lampCentre()    { return { 680.0f, 384.0f }; }
inline juce::Point<float> speakerCentre() { return { 722.0f, 384.0f }; }
// latching TRACK (low latency) key under the lamp + speaker
inline juce::Rectangle<float> trackKey()  { return { 664.0f, 414.0f, 78.0f, 24.0f }; }
// latching GUIDE key, left of TRACK
inline juce::Rectangle<float> guideKey()  { return { 580.0f, 414.0f, 78.0f, 24.0f }; }
inline juce::Rectangle<float> throwKey()  { return { 258.0f, 414.0f, 78.0f, 24.0f }; }
inline juce::Rectangle<float> tapKey()    { return { 342.0f, 414.0f, 78.0f, 24.0f }; }
} // namespace cb::ui::layout
