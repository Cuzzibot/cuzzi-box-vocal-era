#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "gui/CuzziLookAndFeel.h"
#include "gui/AmberDial.h"
#include "gui/AdvancedPanel.h"

namespace cb::ui
{
// One macro knob: bulb knob + engraved chrome nameplate.
class MacroKnob : public juce::Component
{
public:
    MacroKnob (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& label);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Slider slider;

    // Optional: clicking the nameplate opens a detail popover
    std::function<void()> onLabelClick;
    void setDetailOpen (bool open) { detailOpen = open; repaint(); }

private:
    juce::Rectangle<float> plateBounds() const;
    juce::String label;
    bool detailOpen = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Popover opened from the WIDTH nameplate: Mode, Detune, Delay, Tone (low-cut).
class WidthDetail : public juce::Component
{
public:
    explicit WidthDetail (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;

private:
    juce::ComboBox mode;
    juce::Slider detune, delay, tone;
    juce::TextButton close { "X" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> detuneAtt, delayAtt, toneAtt;
};

// Placeholder bay where the phase-2 pitch module (keyboard, pitch graph,
// Speed + Humanize) will drop in.
class TuneBay : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
};
} // namespace cb::ui

class VocalEraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalEraEditor (VocalEraProcessor&);
    ~VocalEraEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setAdvancedVisible (bool shouldShow);
    void setWidthDetailVisible (bool shouldShow);

    static constexpr int kWidth = 1000, kHeight = 740;

private:
    void timerCallback() override;
    void renderBackground();

    VocalEraProcessor& proc;
    cb::ui::CuzziLookAndFeel lnf;
    juce::Image background;

    cb::ui::AmberDial dial;
    cb::ui::TuneBay tuneBay;
    juce::ComboBox micBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> micAtt;
    std::vector<std::unique_ptr<cb::ui::MacroKnob>> knobs; // the 10 big macros
    std::unique_ptr<cb::ui::MacroKnob> inputKnob, mixKnob, outputKnob;
    juce::OwnedArray<juce::TextButton> eraKeys;
    juce::ToggleButton bypassButton { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
    juce::TextButton advButton { "ADVANCED" };
    cb::ui::AdvancedPanel advanced;
    cb::ui::WidthDetail widthDetail;
    cb::ui::MacroKnob* widthKnob = nullptr;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalEraEditor)
};
