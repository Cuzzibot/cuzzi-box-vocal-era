#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "gui/CuzziLookAndFeel.h"
#include "gui/AdvancedPanel.h"
#include "gui/DialScreens.h"
#include "gui/Screens.h"
#include "gui/EasyScreen.h"
#include "gui/Layout.h"

namespace cb::ui
{
// A hardware knob with its label. Big macros get an enamel pill label,
// deck knobs an engraved one. Clicking the label opens that section's
// detail in the screen.
class MacroKnob : public juce::Component
{
public:
    enum class Style { Big, Deck };
    MacroKnob (juce::AudioProcessorValueTreeState&, const char* paramId, const juce::String& label, Style);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::Slider slider;

    std::function<void()> onLabelClick;
    std::function<void()> onDetent;        // fired when the knob crosses a detent step (user drags only)
    void setDetailOpen (bool open) { detailOpen = open; repaint(); }
    void setBypassed (bool b) { if (b != bypassed) { bypassed = b; slider.setAlpha (b ? 0.45f : 1.0f); repaint(); } }
    juce::Rectangle<float> labelBounds() const;

private:
    juce::String label;
    Style style;
    bool detailOpen = false, bypassed = false;
    int lastDetent = -1, detents = 24;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Round black speaker key with a chrome bezel (UI sounds on/off)
class SpeakerButton : public juce::Button
{
public:
    SpeakerButton() : juce::Button ("UI sounds") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// Small red clip lamp next to INPUT / OUTPUT (latched; click to clear)
class ClipLamp : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setLit (bool l) { if (l != lit) { lit = l; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override { if (onClear) onClear(); }
    std::function<void()> onClear;
private:
    bool lit = false;
};

// Red jewel lamp = power/bypass (lit = plugin active)
class JewelButton : public juce::Button
{
public:
    JewelButton() : juce::Button ("Power") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};
} // namespace cb::ui

class VocalEraEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalEraEditor (VocalEraProcessor&);
    ~VocalEraEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // screens in the glass: kEq (home), kMeter, kTune, or a section detail 0..N-1
    static constexpr int kEq = -1, kEasy = -2, kMeter = 200, kTuneScreen = 100, kPresets = 300;
    enum Section { secMic = 0, secDrive, secSmooth, secTone, secEcho, secSpace, secWidth, secRide, numSections };
    void showDialScreen (int screen, bool animate = true);
    void setAdvancedVisible (bool shouldShow);
    void startAutoKey();
    void skipBoot();
    cb::ui::BootScreen& getBootScreen() { return boot; }
    cb::ui::EqScreen& getEqScreen() { return eqScreen; }
    cb::ui::EasyScreen& getEasyScreen() { return easyScreen; }
    cb::ui::FirstRunGuide& getFirstRunGuide() { return firstRun; }
    cb::ui::GuideStrip& getGuideStrip() { return guideStrip; }
    void showFirstRunGuide (bool show);
    void setGuideVisible (bool on);
    cb::ui::TuneScreen& getTuneScreen() { return tuneScreen; }
    cb::ui::PresetScreen& getPresetScreen() { return presetScreen; }
    void setUiScale (float scale);    // 0.7 .. 2.0 of the 1000 x 460 design size

    static constexpr int kWidth = cb::ui::layout::width, kHeight = cb::ui::layout::height;

private:
    void timerCallback() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void hoverHelp (const juce::MouseEvent&);
    void renderBackground();
    juce::Component* screenComponent (int screen);
    void toast (const juce::String&);

    VocalEraProcessor& proc;
    cb::ui::CuzziLookAndFeel lnf;
    juce::Image background;
    float backgroundScale = 0.0f;

    cb::ui::EqScreen eqScreen;
    cb::ui::EasyScreen easyScreen;
    cb::ui::GuideStrip guideStrip;
    cb::ui::FirstRunGuide firstRun;
    cb::ui::MeterScreen meterScreen;
    cb::ui::TuneScreen tuneScreen;
    cb::ui::PresetScreen presetScreen;
    juce::TextButton abA { "A" }, abB { "B" }, abCopy { "COPY" }, undoKey { "UNDO" }, redoKey { "REDO" };
    cb::ui::ClipLamp inClip, outClip;
    void refreshWorkflowKeys();
    void exportDiagnostics();
    std::unique_ptr<juce::FileChooser> reportChooser;
    cb::ui::BootScreen boot;
    cb::ui::ScreenToast toastView;
    std::vector<std::unique_ptr<cb::ui::SectionDetail>> details;
    int currentScreen = kEasy, homeScreen = kEasy;

    std::vector<std::unique_ptr<cb::ui::MacroKnob>> bigKnobs;   // MIC DRIVE SMOOTH | TONE ECHO SPACE
    std::vector<std::unique_ptr<cb::ui::MacroKnob>> deckKnobs;  // NOISE INPUT RIDE WIDTH MIX OUTPUT
    std::vector<int> bigSection, deckSection;
    juce::OwnedArray<juce::TextButton> eraKeys;
    juce::TextButton tuneKey { "TUNE" }, autoKey { "AUTO KEY" };
    juce::TextButton trackKey { "TRACK" };   // latching: low-latency TRACK mode
    juce::TextButton throwKey { "THROW" }, tapKey { "TAP" }; // dub throw (momentary) + tap tempo
    bool throwDown = false;
    juce::TextButton guideKey { "GUIDE" };   // latching: GUIDE mode (plain-words help + live tips)
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> trackAttachment;
    cb::ui::JewelButton powerLamp;
    cb::ui::SpeakerButton soundButton;
    cb::ui::AdvancedPanel advanced;
    juce::TooltipWindow tooltips { this, 600 };
    int lastMic = -1, lastEra = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalEraEditor)
};
