#pragma once

#include "Screens.h"

namespace cb::ui
{
//==============================================================================
// EASY (default home): starter preset picker, five plain-language macros
// (CLEAN WARM BIG SPACE TUNE) and one "MAKE IT SOUND GOOD" button that
// listens to the vocal and sets everything (undoable).
class VfdBar : public juce::Slider
{
public:
    VfdBar() : juce::Slider (juce::Slider::LinearBarVertical, juce::Slider::NoTextBox) {}
    void paint (juce::Graphics&) override;
    bool bipolar = true; // 50 = neutral
};

class EasyScreen : public TabbedGlass, private juce::Timer
{
public:
    explicit EasyScreen (VocalEraProcessor&);
    ~EasyScreen() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { handleTabClick (e.position); }

    void startAnalyze();
    bool isAnalyzing() const noexcept { return analyzing; }
    std::function<void (const juce::String&)> onToast;
    std::function<void()> onTick;

    struct Macro { const char* id; const char* label; const char* plain; };
    static const std::array<Macro, 5>& macros();

private:
    void timerCallback() override;
    void stepPreset (int delta);

    VocalEraProcessor& proc;
    std::array<VfdBar, 5> bars;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    juce::TextButton prev { "<" }, next { ">" }, magic { "MAKE IT SOUND GOOD" }, undo { "UNDO" };
    juce::String status;
    bool analyzing = false;
    double analyzeStart = 0.0;
};

//==============================================================================
// GUIDE strip: one plain-words line at the bottom of the glass. Shows what the
// hovered control does, otherwise a live suggestion from the input stats and
// current settings (read from atomics on the message thread).
class GuideStrip : public juce::Component, private juce::Timer
{
public:
    explicit GuideStrip (VocalEraProcessor&);
    void paint (juce::Graphics&) override;
    void setHoverText (const juce::String& t);
    static juce::String suggestion (VocalEraProcessor&); // also used by tests

private:
    void timerCallback() override;
    VocalEraProcessor& proc;
    juce::String hover, text;
    double hoverAt = 0.0;
};

//==============================================================================
// First-run walkthrough (6 steps) over the glass. Non-blocking: the panel
// stays usable; SKIP or DONE marks the first run as done.
class FirstRunGuide : public juce::Component
{
public:
    FirstRunGuide();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onFinished;
    std::function<void (int)> onStep; // lets the editor highlight / switch screens
    void setStep (int s);
    int getStep() const noexcept { return step; }
    static constexpr int kSteps = 6;

private:
    int step = 0;
    juce::TextButton back { "BACK" }, next { "NEXT" }, skip { "SKIP" };
};
} // namespace cb::ui
