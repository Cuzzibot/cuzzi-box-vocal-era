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
class SectionDetail : public juce::Component, private juce::Timer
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
    // small gain-reduction bars next to the title (e.g. the return ducking);
    // read() returns dB <= 0 since the last call (peak-held by the processor)
    void addMeter (const juce::String& label, std::function<float()> read);
    // section bypass switch(es) in the bottom-left corner
    void addBypass (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& label);
    void visibilityChanged() override;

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
    void timerCallback() override;
    struct Meter { juce::String label; std::function<float()> read; float db = 0.0f; };
    juce::String title, hint;
    std::vector<std::unique_ptr<Item>> items;
    std::vector<Meter> meters;
    juce::TextButton close { "BACK" };
    std::vector<std::unique_ptr<juce::ToggleButton>> bypasses;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bypassAtts;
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
// A clickable key candidate on the VFD ("F MIN 41%").
class KeyChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    juce::String text, sub;
    bool selected = false;
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
};

// REF readout: A440 = "0c", AUTO = live estimate, MANUAL = drag to set.
class RefCents : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RefCents (VocalEraProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    VocalEraProcessor& proc;
    float dragStart = 0.0f;
    bool dragging = false;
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
    void refreshChips();
    std::function<void()> onAutoKeyFinished;
    std::function<void()> onTick;

private:
    void timerCallback() override;

    VocalEraProcessor& proc;
    GlowKeyboard keyboard;
    juce::ComboBox keyBox, scaleBox;
    juce::ToggleButton tuneOn { "TUNE ON" }, autoFix { "AUTO-FIX" };
    KeyChip fixBtn, fixUndo;
    juce::String fixStatus;
    double fixShownAt = 0.0;
    bool wasFixing = false;
    juce::Slider speed, humanize;
    std::array<KeyChip, 3> styles;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, fixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> speedAtt, humAtt;
    juce::ComboBox refBox;
    RefCents refCents { proc };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> refAtt;
    std::array<KeyChip, 4> chips;
    KeyChip relisten;
    juce::String keyStatus;
    int seenKeyVersion = -1;
    juce::Rectangle<int> graphArea, chipRow;
    bool syncingCombos = true;
    double shownAt = 0.0, autoKeyStart = 0.0;
    float phase = 0.0f;
    static constexpr int kHistory = 150;
    std::array<float, kHistory> histIn {}, histOut {};
    int histPos = 0;
    float centreNote = 60.0f;
};
} // namespace cb::ui
