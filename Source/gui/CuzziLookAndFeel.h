#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cb::ui
{
// Palette: 2000s glossy chrome + 60s car-radio details (ribbed grille,
// black bulb knobs on chrome collars, black push keys, amber dial glow).
namespace colours
{
    inline const juce::Colour chromeHi    { 0xfff4f6f9 };
    inline const juce::Colour chromeLight { 0xffdde2e8 };
    inline const juce::Colour chromeMid   { 0xffaeb6c0 };
    inline const juce::Colour chromeDark  { 0xff69727d };
    inline const juce::Colour chromeDeep  { 0xff3b424b };
    inline const juce::Colour ink         { 0xff15181d };
    inline const juce::Colour inkSoft     { 0xff3a4049 };
    inline const juce::Colour blue        { 0xff1f7cff };
    inline const juce::Colour blueGlow    { 0xff62b0ff };
    inline const juce::Colour amber       { 0xffffc451 };
    inline const juce::Colour amberDim    { 0xff8a5512 };
    inline const juce::Colour glassDark   { 0xff121417 };
    inline const juce::Colour green       { 0xff8dffa6 };
    inline const juce::Colour greenDim    { 0xff2c7444 };
}

juce::Font font (float height, bool bold = true);

// Shared drawing helpers (used by the editor, dial and panels)
void drawRibbedChrome (juce::Graphics&, juce::Rectangle<float> area, float corner, float ribPitch = 4.0f);
void drawChromeBezel (juce::Graphics&, juce::Rectangle<float> area, float corner, float thickness);
void drawSmoothChrome (juce::Graphics&, juce::Rectangle<float> area, float corner);
void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
void drawEngraved (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area,
                   const juce::Font& f, juce::Justification j, juce::Colour ink = colours::ink);
void drawNameplate (juce::Graphics&, juce::Rectangle<float> area, const juce::String& text, float textHeight);
// Recessed radio dial: chrome bezel + glass with a soft green-and-amber backlight.
// Returns the glass area.
juce::Rectangle<float> drawDialWindow (juce::Graphics&, juce::Rectangle<float> area);
void drawDialGlassReflection (juce::Graphics&, juce::Rectangle<float> glass);
void drawRecessedChannel (juce::Graphics&, juce::Rectangle<float> area, float corner);

class CuzziLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CuzziLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return font (14.0f, false); }
    juce::Font getLabelFont (juce::Label&) override { return font (12.0f); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return font (13.0f); }
    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip, const juce::Rectangle<float>& body) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    // The big bulb knob, reusable for static renders
    static void drawBulbKnob (juce::Graphics&, juce::Rectangle<float> bounds, float pos, float startAngle,
                              float endAngle, bool bipolar, bool enabled, bool small);
};
} // namespace cb::ui
