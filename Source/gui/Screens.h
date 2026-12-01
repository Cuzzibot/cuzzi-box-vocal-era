#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

class VocalEraProcessor;

namespace cb::ui
{
// Home screens shown in the radio glass. EQ (default) and METER share the
// little tab strip (EQ / METER / ADV) in the top-left corner.
class TabbedGlass : public juce::Component
{
public:
    std::function<void (int)> onTab;   // 0 EASY, 1 EQ, 2 METER, 3 ADV, 4 PRESETS
    void paintOverChildren (juce::Graphics&) override;

protected:
    void paintHeader (juce::Graphics&, int activeTab, VocalEraProcessor&);
    bool handleTabClick (juce::Point<float>);
    std::array<juce::Rectangle<float>, 5> tabHits;
};

//==============================================================================
// Clickable 8-band EQ: the tone section's real response curve, with a
// draggable node per band (drag = freq/gain, wheel = Q on the bells,
// double-click = flat).
class EqScreen : public TabbedGlass, private juce::Timer
{
public:
    explicit EqScreen (VocalEraProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    std::function<void()> onTick;

    struct Band
    {
        const char* name;
        const char* freqId;
        const char* gainId;   // nullptr = no gain (low cut)
        const char* qId;      // nullptr = fixed Q
        float dbPerUnit;      // param units -> dB (macros are %, bands are dB)
        juce::Colour colour;
    };
    static const std::array<Band, 8>& bands();
    int getSelected() const noexcept { return selected; }
    void select (int b) { selected = b; repaint(); }

private:
    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    float xForFreq (float hz) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;
    float bandFreq (int b) const;
    float bandDb (int b) const;
    juce::Point<float> nodePos (int b) const;
    int nodeAt (juce::Point<float>) const;
    float param (const char* id) const;
    void setParam (const char* id, float value);

    VocalEraProcessor& proc;
    std::vector<float> curve;      // dB per plot column
    juce::uint32 lastHash = 0;
    int selected = -1, dragging = -1, hover = -1;
};

//==============================================================================
// METER screen: era scale + needle, IN / OUT / RIDE / GR / TAME / RES meters,
// BPM / KEY / ECHO readouts.
class MeterScreen : public TabbedGlass, private juce::Timer
{
public:
    explicit MeterScreen (VocalEraProcessor&);
    ~MeterScreen() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    VocalEraProcessor& proc;
    juce::TextButton mono { "MONO" }, lowCpu { "LOW CPU" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lowAtt;
    float cpu = 0.0f, corr = 1.0f, monoLoss = 0.0f;
    juce::Rectangle<float> clipHit;
    float needle = 0.0f, inDb = -60.0f, outDb = -60.0f, grDb = 0.0f, dsDb = 0.0f, resDb = 0.0f, rideDb = 0.0f;
};

//==============================================================================
// PRESETS screen: categories on the left, presets on the right (factory +
// the user's own files), SAVE / DELETE / FOLDER, and the current preset with
// a modified marker. Double-click (or LOAD) loads.
class PresetScreen : public TabbedGlass, private juce::Timer, private juce::ListBoxModel
{
public:
    explicit PresetScreen (VocalEraProcessor&);
    ~PresetScreen() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override { handleTabClick (e.position); }
    void visibilityChanged() override;
    void refresh();
    std::function<void (const juce::String&)> onToast;

private:
    struct CatModel : juce::ListBoxModel
    {
        PresetScreen& o; explicit CatModel (PresetScreen& s) : o (s) {}
        int getNumRows() override { return o.cats.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override { o.selectCategory (row); }
    } catModel { *this };
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectCategory (int row);
    void timerCallback() override;
    void loadSelected();
    void save();

    VocalEraProcessor& proc;
    juce::StringArray cats;
    std::vector<int> shown;       // entry indices in the selected category
    juce::ListBox catList { "categories" }, presetList { "presets" };
    juce::TextButton loadB { "LOAD" }, saveB { "SAVE" }, delB { "DELETE" }, folderB { "FOLDER" };
    juce::String lastHeader;
};

//==============================================================================
// Boot screen: plays once when the panel opens (with the warm-up hum).
class BootScreen : public juce::Component, private juce::Timer
{
public:
    BootScreen();
    void start();
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { finish(); }
    std::function<void()> onFinished;
    void setFrozenTime (double seconds) { frozen = seconds; repaint(); } // snapshots
    void finish();

    static constexpr double kLength = 2.4;

private:
    void timerCallback() override;
    double startMs = 0.0, frozen = -1.0;
};

//==============================================================================
// Transient message over the glass ("MIC: RIBBON", "ERA: 90s R&B" ...)
class ScreenToast : public juce::Component, private juce::Timer
{
public:
    ScreenToast() { setInterceptsMouseClicks (false, false); }
    void show (const juce::String& text);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    juce::String message;
    double shownAt = 0.0;
};
} // namespace cb::ui
