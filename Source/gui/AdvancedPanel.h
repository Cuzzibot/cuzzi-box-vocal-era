#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace cb::ui
{
// Flip-open panel with the real per-stage controls behind the macro knobs.
// Controls are generated from the parameter types (float -> small knob,
// choice -> combo, bool -> LED toggle), grouped by stage.
class AdvancedPanel : public juce::Component
{
public:
    explicit AdvancedPanel (juce::AudioProcessorValueTreeState&);
    ~AdvancedPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    std::function<void()> onReport;    // BUG REPORT: diagnostics export

private:
    juce::TextButton closeButton { "CLOSE" }, reportButton { "BUG REPORT" };
    struct Control
    {
        juce::String paramId, label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
        juce::Rectangle<int> labelArea;
        juce::Component* comp() const;
    };

    struct Section
    {
        juce::String title;
        std::vector<std::unique_ptr<Control>> controls;
        juce::Rectangle<int> area;
    };

    void addSection (int row, const juce::String& title, std::initializer_list<std::pair<const char*, const char*>> items);

    juce::AudioProcessorValueTreeState& apvts;
    std::array<std::vector<std::unique_ptr<Section>>, 3> rows;
};
} // namespace cb::ui
