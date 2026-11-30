#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

class VocalEraProcessor;

namespace cb::ui
{
// Screens that open "in" the radio dial glass, on top of the tuning scale.

//==============================================================================
// Section detail: the real controls of one stage (opened by clicking a
// knob's nameplate). Float -> small knob, choice -> combo, bool -> lamp.
class SectionDetail : public juce::Component
{
public:
    SectionDetail (juce::AudioProcessorValueTreeState&, const juce::String& title,
                   std::initializer_list<std::pair<const char*, const char*>> items);
    ~SectionDetail() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    void setHint (const juce::String& h) { hint = h; }

private:
    struct Item
    {
        juce::String label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
        juce::Rectangle<int> labelArea;
    };
    juce::String title, hint;
    std::vector<std::unique_ptr<Item>> items;
    juce::TextButton close { "BACK" };
};

//==============================================================================
// Glowing piano keyboard for the tune screen: one octave of pitch classes,
// tap a key to enable/disable that note.
class GlowKeyboard : public juce::Component
{
public:
    std::function<int()> getMask;
    std::function<void (int)> setMask;
    std::function<void()> onTap;
    float listenSweep = -1.0f; // 0..1 while Auto Key is "listening", -1 = off

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    int noteAt (juce::Point<float>) const;
    juce::Rectangle<float> whiteKey (int i) const;
    juce::Rectangle<float> blackKey (int note) const;
};

//==============================================================================
// TUNE screen (UI for the phase-2 pitch module): key + scale, glowing
// keyboard, live pitch graph area, Speed / Humanize, Tune on/off, and the
// Auto Key "listening" animation (stub - detection lands in phase 2).
class TuneScreen : public juce::Component, private juce::Timer
{
public:
    TuneScreen (VocalEraProcessor&);
    ~TuneScreen() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    void startAutoKey();
    bool isAutoKeyBusy() const noexcept { return autoKeyStart > 0.0; }
    std::function<void()> onAutoKeyFinished;
    std::function<void()> onTick;

private:
    void timerCallback() override;

    VocalEraProcessor& proc;
    GlowKeyboard keyboard;
    juce::ComboBox keyBox, scaleBox;
    juce::ToggleButton tuneOn { "TUNE ON" };
    juce::Slider speed, humanize;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> speedAtt, humAtt;
    juce::Rectangle<int> graphArea;
    bool syncingCombos = true;
    double shownAt = 0.0, autoKeyStart = 0.0;
    float phase = 0.0f;
    static constexpr int kHistory = 150;
    std::array<float, kHistory> histIn {}, histOut {};
    int histPos = 0;
    float centreNote = 60.0f;
};
} // namespace cb::ui
