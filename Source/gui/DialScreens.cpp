#include "DialScreens.h"
#include <map>
#include "CuzziLookAndFeel.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"

namespace cb::ui
{
using namespace colours;

namespace
{
    void setupSmallKnob (juce::Slider& s, juce::RangedAudioParameter* p)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 13);
        s.setColour (juce::Slider::textBoxTextColourId, green);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                               juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
        if (p != nullptr) s.setTooltip (p->getName (64));
    }
}

//==============================================================================
SectionDetail::SectionDetail (juce::AudioProcessorValueTreeState& apvts, const juce::String& t,
                              std::initializer_list<std::pair<const char*, const char*>> list)
    : title (t)
{
    for (auto& [id, label] : list)
    {
        auto it = std::make_unique<Item>();
        it->label = label;
        auto* p = apvts.getParameter (id);
        jassert (p != nullptr);
        if (dynamic_cast<juce::AudioParameterChoice*> (p) != nullptr)
        {
            it->combo = std::make_unique<juce::ComboBox>();
            it->combo->addItemList (p->getAllValueStrings(), 1);
            addAndMakeVisible (*it->combo);
            it->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, *it->combo);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
        {
            it->toggle = std::make_unique<juce::ToggleButton> ("");
            addAndMakeVisible (*it->toggle);
            it->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, *it->toggle);
        }
        else
        {
            it->slider = std::make_unique<juce::Slider>();
            setupSmallKnob (*it->slider, p);
            addAndMakeVisible (*it->slider);
            it->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, *it->slider);
        }
        items.push_back (std::move (it));
    }
    setOpaque (true);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

SectionDetail::~SectionDetail() = default;

void SectionDetail::paintOverChildren (juce::Graphics& g)
{
    drawDialGlassReflection (g, getLocalBounds().toFloat());
}

void TuneScreen::paintOverChildren (juce::Graphics& g)
{
    drawDialGlassReflection (g, getLocalBounds().toFloat());
}

void SectionDetail::resized()
{
    auto r = getLocalBounds().reduced (14, 8);
    auto top = r.removeFromTop (18);
    close.setBounds (top.removeFromRight (54));
    r.removeFromTop (6);
    if (hint.isNotEmpty()) r.removeFromBottom (12);

    float units = 0.0f;
    for (auto& it : items) units += it->combo ? 1.7f : 1.0f;
    const float uw = (float) r.getWidth() / units;
    const float maxCell = 78.0f;
    const float total = std::min ((float) r.getWidth(), units * maxCell);
    auto row = r.withSizeKeepingCentre ((int) total, r.getHeight());
    const float cellUnit = std::min (uw, maxCell);
    for (auto& it : items)
    {
        auto cell = row.removeFromLeft ((int) (cellUnit * (it->combo ? 1.7f : 1.0f)));
        it->labelArea = cell.removeFromBottom (13);
        if (it->slider) it->slider->setBounds (cell.reduced (3, 0));
        else if (it->combo) it->combo->setBounds (cell.withSizeKeepingCentre (cell.getWidth() - 6, 26));
        else it->toggle->setBounds (cell.withSizeKeepingCentre (26, 26));
    }
}

void SectionDetail::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    auto glass = drawDialWindow (g, getLocalBounds().toFloat());
    g.setColour (green);
    g.setFont (font (14.0f));
    g.drawText (title, glass.reduced (14.0f, 8.0f).removeFromTop (18.0f), juce::Justification::centredLeft, false);
    g.setColour (greenDim);
    g.fillRect (glass.getX() + 14.0f, glass.getY() + 28.0f, glass.getWidth() - 90.0f, 1.0f);
    if (hint.isNotEmpty())
    {
        g.setFont (font (10.0f, false));
        g.setColour (amber.withAlpha (0.8f));
        g.drawText (hint, glass.reduced (14.0f, 6.0f).removeFromBottom (12.0f), juce::Justification::centredRight, false);
    }
    g.setFont (font (10.5f));
    g.setColour (green.withAlpha (0.85f));
    for (auto& it : items)
        g.drawText (it->label, it->labelArea, juce::Justification::centred, false);
}


//==============================================================================
juce::Rectangle<float> GlowKeyboard::whiteKey (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float w = r.getWidth() / 7.0f;
    return { r.getX() + w * (float) i, r.getY(), w, r.getHeight() };
}

juce::Rectangle<float> GlowKeyboard::blackKey (int note) const
{
    // black keys sit between whites: C#(after C) D#(after D) F# G# A#
    static const std::map<int, int> afterWhite { { 1, 0 }, { 3, 1 }, { 6, 3 }, { 8, 4 }, { 10, 5 } };
    const auto w = whiteKey (afterWhite.at (note));
    return { w.getRight() - w.getWidth() * 0.32f, w.getY(), w.getWidth() * 0.64f, w.getHeight() * 0.6f };
}

int GlowKeyboard::noteAt (juce::Point<float> p) const
{
    for (int n : { 1, 3, 6, 8, 10 })
        if (blackKey (n).contains (p)) return n;
    static const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int i = 0; i < 7; ++i)
        if (whiteKey (i).contains (p)) return whites[i];
    return -1;
}

void GlowKeyboard::mouseDown (const juce::MouseEvent& e)
{
    const int n = noteAt (e.position);
    if (n >= 0 && getMask && setMask)
    {
        setMask (getMask() ^ (1 << n));
        if (onTap) onTap();
        repaint();
    }
}

void GlowKeyboard::paint (juce::Graphics& g)
{
    const int mask = getMask ? getMask() : 0;
    static const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    auto sweepGlow = [this] (juce::Rectangle<float> k)
    {
        if (listenSweep < 0.0f) return 0.0f;
        const float x = getLocalBounds().toFloat().getX() + listenSweep * (float) getWidth();
        return juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (k.getCentreX() - x) / 40.0f);
    };

    for (int i = 0; i < 7; ++i)
    {
        auto k = whiteKey (i).reduced (1.0f, 0.0f);
        const bool lit = (mask >> whites[i]) & 1;
        const float sg = sweepGlow (k);
        juce::Colour fill = lit ? amber.withAlpha (0.85f) : juce::Colour (0xff1d2a22);
        if (sg > 0.0f) fill = fill.interpolatedWith (green, sg * 0.7f);
        if (lit)
        {
            g.setColour (amber.withAlpha (0.25f));
            g.fillRoundedRectangle (k.expanded (2.0f), 4.0f);
        }
        juce::ColourGradient kg (fill.brighter (0.25f), k.getX(), k.getY(), fill.darker (0.35f), k.getX(), k.getBottom(), false);
        g.setGradientFill (kg);
        g.fillRoundedRectangle (k, 3.0f);
        g.setColour (green.withAlpha (0.35f));
        g.drawRoundedRectangle (k, 3.0f, 1.0f);
        g.setColour (lit ? juce::Colour (0xff201205) : green.withAlpha (0.7f));
        g.setFont (font (11.0f));
        g.drawText (names[whites[i]], k.removeFromBottom (16.0f), juce::Justification::centred, false);
    }
    for (int n : { 1, 3, 6, 8, 10 })
    {
        auto k = blackKey (n);
        const bool lit = (mask >> n) & 1;
        const float sg = sweepGlow (k);
        juce::Colour fill = lit ? amber : juce::Colour (0xff0a0e0b);
        if (sg > 0.0f) fill = fill.interpolatedWith (green, sg * 0.7f);
        if (lit)
        {
            g.setColour (amber.withAlpha (0.35f));
            g.fillRoundedRectangle (k.expanded (2.0f), 3.0f);
        }
        juce::ColourGradient kg (fill.brighter (0.2f), k.getX(), k.getY(), fill.darker (0.5f), k.getX(), k.getBottom(), false);
        g.setGradientFill (kg);
        g.fillRoundedRectangle (k, 2.5f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (k, 2.5f, 1.0f);
    }
}

//==============================================================================
TuneScreen::TuneScreen (VocalEraProcessor& p) : proc (p)
{
    histIn.fill (-1.0f);
    histOut.fill (-1.0f);
    setOpaque (true);
    keyboard.getMask = [this] { return proc.getTuneNoteMask(); };
    keyboard.setMask = [this] (int m) { proc.setTuneNoteMask (m); };
    keyboard.onTap = [this] { if (onTick) onTick(); };
    addAndMakeVisible (keyboard);

    keyBox.addItemList (tuneKeyNames(), 1);
    scaleBox.addItemList (tuneScaleNames(), 1);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::tuneKey, keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::tuneScale, scaleBox);
    auto applyScale = [this]
    {
        if (syncingCombos) return;
        proc.setTuneNoteMask (tuneScaleMask (keyBox.getSelectedItemIndex(), scaleBox.getSelectedItemIndex()));
        keyboard.repaint();
    };
    keyBox.onChange = applyScale;
    scaleBox.onChange = applyScale;

    tuneOn.setColour (juce::ToggleButton::textColourId, green);
    addAndMakeVisible (tuneOn);
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::tuneOn, tuneOn);

    setupSmallKnob (speed, proc.apvts.getParameter (pid::tuneSpeed));
    setupSmallKnob (humanize, proc.apvts.getParameter (pid::tuneHumanize));
    addAndMakeVisible (speed);
    addAndMakeVisible (humanize);
    speedAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pid::tuneSpeed, speed);
    humAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pid::tuneHumanize, humanize);

    syncingCombos = false;
}

TuneScreen::~TuneScreen() = default;

void TuneScreen::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    auto top = r.removeFromTop (20);
    top.removeFromLeft (50); // "TUNE" title
    keyBox.setBounds (top.removeFromLeft (56));
    top.removeFromLeft (6);
    scaleBox.setBounds (top.removeFromLeft (124));
    top.removeFromLeft (10);
    tuneOn.setBounds (top.removeFromLeft (92));
    r.removeFromTop (6);

    auto knobs = r.removeFromRight (120);
    auto kRow = knobs.withTrimmedBottom (13);
    speed.setBounds (kRow.removeFromLeft (60).reduced (1, 2));
    humanize.setBounds (kRow.reduced (1, 2));

    r.removeFromRight (8);
    graphArea = r.removeFromTop (r.getHeight() * 42 / 100);
    r.removeFromTop (5);
    keyboard.setBounds (r);
}

void TuneScreen::visibilityChanged()
{
    if (isVisible())
    {
        shownAt = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }
    else if (autoKeyStart <= 0.0)
        stopTimer();
}

void TuneScreen::startAutoKey()
{
    autoKeyStart = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

void TuneScreen::timerCallback()
{
    phase += 0.04f;
    const float pin = proc.meters.pitchIn.load(), pout = proc.meters.pitchOut.load();
    histIn[(size_t) histPos] = pin;
    histOut[(size_t) histPos] = pout;
    histPos = (histPos + 1) % kHistory;
    if (pin > 0.0f) centreNote += (std::round (pin) - centreNote) * 0.08f;
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (autoKeyStart > 0.0)
    {
        const double t = (now - autoKeyStart) / 1000.0;
        keyboard.listenSweep = t < 4.0 ? (float) std::fmod (t / 1.2, 1.0) : -1.0f;
        if (t > 7.0)
        {
            autoKeyStart = 0.0;
            keyboard.listenSweep = -1.0f;
            if (onAutoKeyFinished) onAutoKeyFinished();
            if (! isVisible()) stopTimer();
        }
        keyboard.repaint();
    }
    repaint (graphArea);
    if (now - shownAt < 600.0) repaint();
}

void TuneScreen::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    auto glass = drawDialWindow (g, getLocalBounds().toFloat());
    auto r = getLocalBounds().reduced (12, 8);
    g.setColour (green);
    g.setFont (font (16.0f));
    g.drawText ("TUNE", r.removeFromTop (20).removeFromLeft (50), juce::Justification::centredLeft, false);

    // knob labels
    auto knobs = getLocalBounds().reduced (12, 8).withTrimmedTop (26).removeFromRight (120);
    auto labels = knobs.removeFromBottom (13);
    g.setFont (font (11.0f));
    g.setColour (green.withAlpha (0.85f));
    g.drawText ("SPEED", labels.removeFromLeft (60), juce::Justification::centred, false);
    g.drawText ("HUMANIZE", labels, juce::Justification::centred, false);

    // live pitch graph: +/-4 semitones around the sung note, lit lanes = enabled
    // notes, dim trace = detected input, bright trace = corrected output
    auto ga = graphArea.toFloat();
    g.setColour (juce::Colour (0x66050806));
    g.fillRoundedRectangle (ga, 4.0f);
    const int mask = proc.getTuneNoteMask();
    const float lo = centreNote - 4.5f, hi = centreNote + 4.5f;
    auto yFor = [&] (float m) { return ga.getBottom() - ga.getHeight() * (m - lo) / (hi - lo); };
    for (int nn = (int) std::ceil (lo); nn <= (int) std::floor (hi); ++nn)
    {
        const bool lit = (mask >> (((nn % 12) + 12) % 12)) & 1;
        g.setColour (lit ? amber.withAlpha (0.30f) : greenDim.withAlpha (0.30f));
        g.fillRect (ga.getX() + 2.0f, yFor ((float) nn), ga.getWidth() - 4.0f, 1.0f);
    }
    auto trace = [&] (const std::array<float, kHistory>& h, juce::Colour c, float width)
    {
        juce::Path line;
        bool pen = false;
        for (int i = 0; i < kHistory; ++i)
        {
            const float v = h[(size_t) ((histPos + i) % kHistory)];
            const float x = ga.getX() + ga.getWidth() * (float) i / (float) (kHistory - 1);
            if (v < 0.0f || v < lo - 2.0f || v > hi + 2.0f) { pen = false; continue; }
            const float y = juce::jlimit (ga.getY(), ga.getBottom(), yFor (v));
            if (! pen) { line.startNewSubPath (x, y); pen = true; } else line.lineTo (x, y);
        }
        g.setColour (c.withAlpha (0.25f));
        g.strokePath (line, juce::PathStrokeType (width * 2.5f));
        g.setColour (c);
        g.strokePath (line, juce::PathStrokeType (width));
    };
    trace (histIn, greenDim.brighter (0.4f), 1.2f);
    trace (histOut, green, 1.6f);
    g.setFont (font (10.5f));
    g.setColour (green.withAlpha (0.6f));
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int cn = (int) std::lround (centreNote);
    g.drawText (juce::String ("LIVE PITCH   ") + names[((cn % 12) + 12) % 12] + juce::String (cn / 12 - 1)
                    + (proc.apvts.getRawParameterValue (pid::tuneOn)->load() > 0.5f ? "" : "   (TUNE OFF)"),
                ga.reduced (6.0f, 2.0f), juce::Justification::topLeft, false);

    // auto key status
    if (autoKeyStart > 0.0)
    {
        const double t = (juce::Time::getMillisecondCounterHiRes() - autoKeyStart) / 1000.0;
        juce::String msg;
        if (t < 4.0)
        {
            msg = "LISTENING";
            for (int d = 0; d < 1 + ((int) (t * 3.0) % 3); ++d) msg << ".";
        }
        else msg = "AUTO KEY: DETECTION COMING IN PHASE 2";
        g.setColour (amber);
        g.setFont (font (12.0f));
        g.drawText (msg, ga.reduced (6.0f, 2.0f), juce::Justification::topRight, false);
    }

    // power-on sweep when the screen opens
    const double since = juce::Time::getMillisecondCounterHiRes() - shownAt;
    if (since < 600.0)
    {
        const float p = (float) (since / 600.0);
        const float y = glass.getY() + glass.getHeight() * p;
        juce::ColourGradient sg (green.withAlpha (0.0f), glass.getX(), y - 30.0f, green.withAlpha (0.35f * (1.0f - p)), glass.getX(), y, false);
        g.setGradientFill (sg);
        g.fillRect (glass.getX(), y - 30.0f, glass.getWidth(), 30.0f);
    }
}
} // namespace cb::ui
