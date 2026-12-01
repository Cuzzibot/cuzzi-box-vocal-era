#include "AdvancedPanel.h"
#include "CuzziLookAndFeel.h"
#include "../Parameters.h"

namespace cb::ui
{
using namespace colours;

juce::Component* AdvancedPanel::Control::comp() const
{
    if (slider) return slider.get();
    if (combo) return combo.get();
    return toggle.get();
}

AdvancedPanel::AdvancedPanel (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    using namespace pid;
    addSection (0, "RIDE",       { { rideTarget, "TARGET" }, { rideSpeed, "SPEED" } });
    addSection (0, "MIC",        { { micProx, "PROX" }, { micColor, "COLOR" } });
    addSection (0, "TAME",       { { deessAuto, "AUTO" }, { deessFreq, "FREQ" }, { deessRange, "RANGE" }, { deessSens, "SENS" },
                                   { deessMode, "BAND" }, { deessListen, "LISTEN" }, { sProtect, "S-PROT" } });
    addSection (0, "SMOOTH RES", { { resDepth, "DEPTH" }, { resSpeed, "SPEED" }, { resSharp, "SHARP" } });
    addSection (0, "SMOOTH",     { { compMode, "MODE" }, { compThresh, "THRESH" }, { compRatio, "RATIO" },
                                   { compAttack, "ATTACK" }, { compRelease, "RELEASE" } });
    addSection (0, "DRIVE",      { { satMode, "MODE" }, { satMaxDrive, "MAX" }, { satBias, "BIAS" } });

    addSection (1, "TONE",       { { hpf, "LOW CUT" }, { warmFreq, "WARM HZ" }, { presFreq, "PRES HZ" }, { airFreq, "AIR HZ" } });
    addSection (1, "EQ 1",       { { eq1Freq, "FREQ" }, { eq1Gain, "GAIN" } });
    addSection (1, "EQ 2",       { { eq2Freq, "FREQ" }, { eq2Gain, "GAIN" }, { eq2Q, "Q" } });
    addSection (1, "EQ 3",       { { eq3Freq, "FREQ" }, { eq3Gain, "GAIN" }, { eq3Q, "Q" } });
    addSection (1, "EQ 4",       { { eq4Freq, "FREQ" }, { eq4Gain, "GAIN" } });
    addSection (1, "FINAL",      { { limitOn, "LIMIT" }, { limitCeiling, "CEILING" } });

    addSection (2, "ECHO",       { { echoSync, "SYNC" }, { echoNote, "NOTE" }, { echoTime, "TIME" }, { echoFeedback, "FDBK" },
                                   { echoLowCut, "LO CUT" }, { echoHighCut, "HI CUT" }, { echoWow, "WOW" }, { echoDuck, "DUCK" } });
    addSection (2, "SPACE",      { { spaceType, "TYPE" }, { spaceDecay, "DECAY" }, { spacePreDelay, "PRE" },
                                   { spaceDamp, "DAMP" }, { spaceDuck, "DUCK" } });
    addSection (2, "TUNE",       { { tuneMidi, "MIDI" }, { tuneAutoFix, "AUTO-FIX" } });
    addSection (2, "HARMONY",    { { harmony, "LEVEL" }, { harmMode, "VOICES" } });
    addSection (2, "WIDTH",      { { widthMode, "MODE" }, { dblDetune, "DETUNE" }, { dblDelay, "DELAY" }, { widthLowCut, "TONE" } });

    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
    reportButton.setTooltip ("BUG REPORT: saves a plain-text diagnostics file (version, host, sample rate, latency, CPU, "
                             "changed settings; no audio, nothing personal) and copies it to the clipboard");
    reportButton.onClick = [this] { if (onReport) onReport(); };
    addAndMakeVisible (reportButton);
}

AdvancedPanel::~AdvancedPanel() = default;


void AdvancedPanel::addSection (int row, const juce::String& title,
                                std::initializer_list<std::pair<const char*, const char*>> items)
{
    auto sec = std::make_unique<Section>();
    sec->title = title;
    for (auto& [id, label] : items)
    {
        auto c = std::make_unique<Control>();
        c->paramId = id;
        c->label = label;
        auto* param = apvts.getParameter (id);
        jassert (param != nullptr);

        if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr)
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (param->getAllValueStrings(), 1);
            addAndMakeVisible (*c->combo);
            c->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, *c->combo);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            c->toggle = std::make_unique<juce::ToggleButton> ("");
            c->toggle->setColour (juce::ToggleButton::textColourId, chromeLight);
            addAndMakeVisible (*c->toggle);
            c->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, *c->toggle);
        }
        else
        {
            c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
            c->slider->setColour (juce::Slider::textBoxTextColourId, green);
            c->slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            c->slider->setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                            juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
            c->slider->setTooltip (param->getName (64));
            addAndMakeVisible (*c->slider);
            c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, *c->slider);
        }
        sec->controls.push_back (std::move (c));
    }
    rows[(size_t) row].push_back (std::move (sec));
}

void AdvancedPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 10);
    closeButton.setBounds (area.getRight() - 60, area.getY(), 60, 18);
    reportButton.setBounds (area.getRight() - 60 - 6 - 84, area.getY(), 84, 18);
    area.removeFromTop (22); // title bar
    const int rowH = area.getHeight() / 3;
    for (auto& row : rows)
    {
        auto rowArea = area.removeFromTop (rowH).reduced (0, 3);
        // combos get a wider cell so names like "Micro Shift" fit
        auto units = [] (const Control& c) { return c.combo ? 1.6f : 1.0f; };
        float totalUnits = 0.0f;
        std::vector<float> secUnits;
        for (auto& s : row)
        {
            float u = 0.0f;
            for (auto& c : s->controls) u += units (*c);
            secUnits.push_back (u);
            totalUnits += u;
        }
        const int gap = 10;
        const int usable = rowArea.getWidth() - gap * ((int) row.size() - 1);
        for (size_t si = 0; si < row.size(); ++si)
        {
            auto& s = row[si];
            const int w = (si + 1 == row.size()) ? rowArea.getWidth()
                                                 : (int) ((float) usable * secUnits[si] / totalUnits);
            s->area = rowArea.removeFromLeft (w);
            rowArea.removeFromLeft (gap);

            auto inner = s->area.reduced (4, 2);
            inner.removeFromTop (16); // section title
            const float unitW = (float) inner.getWidth() / secUnits[si];
            for (auto& c : s->controls)
            {
                auto cell = inner.removeFromLeft ((int) (unitW * units (*c)));
                c->labelArea = cell.removeFromBottom (14);
                if (c->slider)
                    c->slider->setBounds (cell.reduced (2, 0));
                else if (c->combo)
                    c->combo->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 2, 84), 24));
                else
                    c->toggle->setBounds (cell.withSizeKeepingCentre (24, 24));
            }
        }
    }
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // the screen glass "expands" over the whole panel
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 12.0f);
    g.setColour (juce::Colour (0xff8e959e));
    g.fillRoundedRectangle (r, 12.0f);
    auto glass = r.reduced (4.0f);
    g.setColour (juce::Colour (0xf5020604));
    g.fillRoundedRectangle (glass, 9.0f);
    juce::ColourGradient bloom (juce::Colour (0x400d2c19), glass.getCentreX(), glass.getCentreY(), juce::Colour (0x00020604), glass.getX(), glass.getY(), true);
    g.setGradientFill (bloom);
    g.fillRoundedRectangle (glass, 9.0f);

    g.setFont (font (13.0f));
    g.setColour (green);
    g.drawText ("ADVANCED  -  THE REAL CONTROLS BEHIND THE KNOBS   (ESC TO CLOSE)", glass.reduced (12.0f, 6.0f).removeFromTop (18.0f),
                juce::Justification::centredLeft, false);

    for (auto& row : rows)
        for (auto& s : row)
        {
            auto a = s->area.toFloat();
            g.setColour (green.withAlpha (0.04f));
            g.fillRoundedRectangle (a, 5.0f);
            g.setColour (greenDim);
            g.drawRoundedRectangle (a, 5.0f, 1.0f);
            g.setColour (amber);
            g.setFont (font (11.5f));
            g.drawText (s->title, a.reduced (8.0f, 2.0f).removeFromTop (16.0f), juce::Justification::centredLeft, false);
            g.setFont (font (10.5f));
            g.setColour (green.withAlpha (0.85f));
            for (auto& c : s->controls)
                g.drawText (c->label, c->labelArea, juce::Justification::centred, false);
        }
    drawDialGlassReflection (g, glass);
}
} // namespace cb::ui
