#include "PluginEditor.h"
#include "Parameters.h"
#include "Eras.h"

using namespace cb;
using namespace cb::ui;
using namespace cb::ui::colours;

//==============================================================================
MacroKnob::MacroKnob (juce::AudioProcessorValueTreeState& apvts, const char* paramId, const juce::String& l)
    : label (l)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, nullptr, 1200);
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
    if (auto* p = apvts.getParameter (paramId)) slider.setTooltip (p->getName (64));
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
}

void MacroKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (24);
    slider.setBounds (r);
}

juce::Rectangle<float> MacroKnob::plateBounds() const
{
    auto r = getLocalBounds().toFloat();
    return r.removeFromBottom (20.0f).withSizeKeepingCentre (juce::jmin (r.getWidth() - 4.0f, 104.0f), 20.0f);
}

void MacroKnob::paint (juce::Graphics& g)
{
    auto plate = plateBounds();
    if (detailOpen)
    {
        g.setColour (blueGlow.withAlpha (0.45f));
        g.fillRoundedRectangle (plate.expanded (3.0f), 5.0f);
    }
    drawNameplate (g, plate, label, 12.0f);
    if (onLabelClick)
    {
        // small blue chevron = "click for detail"
        juce::Path tri;
        const float cx = plate.getRight() - 10.0f, cy = plate.getCentreY();
        if (detailOpen) tri.addTriangle (cx - 4.0f, cy + 2.0f, cx + 4.0f, cy + 2.0f, cx, cy - 3.0f);
        else            tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (blue);
        g.fillPath (tri);
    }
}

void MacroKnob::mouseUp (const juce::MouseEvent& e)
{
    if (onLabelClick && plateBounds().expanded (2.0f).contains (e.position))
        onLabelClick();
}

//==============================================================================
WidthDetail::WidthDetail (juce::AudioProcessorValueTreeState& apvts)
{
    mode.addItemList (widthModeNames(), 1);
    addAndMakeVisible (mode);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pid::widthMode, mode);

    auto setup = [&] (juce::Slider& s, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
        s.setColour (juce::Slider::textBoxTextColourId, amber);
        s.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                               juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
        if (auto* p = apvts.getParameter (id)) s.setTooltip (p->getName (64));
        addAndMakeVisible (s);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, s);
    };
    setup (detune, pid::dblDetune, detuneAtt);
    setup (delay, pid::dblDelay, delayAtt);
    setup (tone, pid::widthLowCut, toneAtt);

    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void WidthDetail::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (24);
    close.setBounds (top.removeFromRight (28).reduced (0, 1));
    r.removeFromTop (6);
    auto modeCol = r.removeFromLeft (110);
    mode.setBounds (modeCol.withSizeKeepingCentre (104, 26).translated (0, -8));
    r.removeFromBottom (14);
    const int w = r.getWidth() / 3;
    detune.setBounds (r.removeFromLeft (w).reduced (4, 0));
    delay.setBounds (r.removeFromLeft (w).reduced (4, 0));
    tone.setBounds (r.reduced (4, 0));
}

void WidthDetail::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 10.0f);
    drawChromeBezel (g, r, 10.0f, 4.0f);
    auto glass = r.reduced (6.0f);
    juce::ColourGradient bg (juce::Colour (0xf41b1f26), glass.getX(), glass.getY(),
                             juce::Colour (0xf407080a), glass.getX(), glass.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (glass, 7.0f);

    g.setColour (blueGlow);
    g.setFont (font (13.0f));
    g.drawText ("WIDTH  -  DETAIL", glass.reduced (10.0f, 6.0f).removeFromTop (20.0f), juce::Justification::centredLeft, false);

    auto body = getLocalBounds().reduced (14, 10);
    body.removeFromTop (30);
    auto modeCol = body.removeFromLeft (110);
    g.setFont (font (10.5f));
    g.setColour (chromeLight.withAlpha (0.85f));
    g.drawText ("MODE", modeCol.withTrimmedTop (modeCol.getHeight() / 2 + 8).withHeight (14), juce::Justification::centred, false);
    auto labels = body.removeFromBottom (14);
    const int w = labels.getWidth() / 3;
    g.drawText ("DETUNE", labels.removeFromLeft (w), juce::Justification::centred, false);
    g.drawText ("DELAY", labels.removeFromLeft (w), juce::Justification::centred, false);
    g.drawText ("TONE (LOW CUT)", labels, juce::Justification::centred, false);
}

void TuneBay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawChromeBezel (g, r, 10.0f, 4.0f);
    auto glass = r.reduced (6.0f);
    juce::ColourGradient bg (juce::Colour (0xff161a20), glass.getX(), glass.getY(),
                             juce::Colour (0xff07080a), glass.getX(), glass.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (glass, 7.0f);

    // faint outline of the coming module: keyboard | pitch graph | speed/humanize
    auto inner = glass.reduced (14.0f, 12.0f);
    auto keys = inner.removeFromLeft (inner.getWidth() * 0.30f);
    auto knobsArea = inner.removeFromRight (inner.getWidth() * 0.24f);
    inner.reduce (14.0f, 0.0f);

    const auto ghost = juce::Colour (0xff2c3e5c);
    g.setColour (ghost);
    const int white = 14;
    const float kw = keys.getWidth() / (float) white;
    for (int k = 0; k < white; ++k)
        g.drawRect (juce::Rectangle<float> (keys.getX() + kw * (float) k, keys.getY(), kw, keys.getHeight()), 1.0f);
    for (int k = 0; k < white - 1; ++k)
    {
        const int n = k % 7;
        if (n == 2 || n == 6) continue;
        g.fillRect (juce::Rectangle<float> (keys.getX() + kw * ((float) k + 0.68f), keys.getY(), kw * 0.64f, keys.getHeight() * 0.58f));
    }

    g.setColour (ghost.withAlpha (0.6f));
    for (int i = 0; i <= 4; ++i)
        g.fillRect (inner.getX(), inner.getY() + inner.getHeight() * (float) i / 4.0f, inner.getWidth(), 1.0f);
    juce::Path curve;
    for (int i = 0; i <= 60; ++i)
    {
        const float t = (float) i / 60.0f;
        const float y = inner.getCentreY() + std::sin (t * 9.0f) * inner.getHeight() * 0.18f * (1.0f - t * 0.6f);
        if (i == 0) curve.startNewSubPath (inner.getX() + t * inner.getWidth(), y);
        else curve.lineTo (inner.getX() + t * inner.getWidth(), y);
    }
    g.setColour (ghost);
    g.strokePath (curve, juce::PathStrokeType (1.5f));

    const float kd = juce::jmin (knobsArea.getHeight() - 22.0f, knobsArea.getWidth() * 0.4f);
    for (int i = 0; i < 2; ++i)
    {
        auto kr = juce::Rectangle<float> (kd, kd).withCentre ({ knobsArea.getX() + knobsArea.getWidth() * (0.27f + 0.46f * (float) i),
                                                                knobsArea.getY() + kd * 0.5f + 2.0f });
        g.drawEllipse (kr, 1.2f);
        g.setFont (font (10.0f));
        g.drawText (i == 0 ? "SPEED" : "HUMANIZE", kr.withY (kr.getBottom() + 2.0f).withHeight (14.0f).expanded (20.0f, 0.0f),
                    juce::Justification::centred, false);
    }

    g.setColour (blueGlow.withAlpha (0.75f));
    g.setFont (font (12.0f));
    g.drawText ("TUNE MODULE  -  PHASE 2", glass.reduced (12.0f, 6.0f), juce::Justification::topRight, false);
}

//==============================================================================
VocalEraEditor::VocalEraEditor (VocalEraProcessor& p)
    : AudioProcessorEditor (p), proc (p), dial (p), advanced (p.apvts), widthDetail (p.apvts)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (dial);
    addAndMakeVisible (tuneBay);

    micBox.addItemList (micNames(), 1);
    micBox.setTooltip ("Mic character model");
    addAndMakeVisible (micBox);
    micAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::mic, micBox);

    const std::pair<const char*, const char*> macros[] = {
        { pid::drive, "DRIVE" }, { pid::smooth, "SMOOTH" }, { pid::tame, "TAME" }, { pid::smoothRes, "SMOOTH RES" },
        { pid::warmth, "WARMTH" }, { pid::presence, "PRESENCE" }, { pid::air, "AIR" }, { pid::echo, "ECHO" },
        { pid::space, "SPACE" }, { pid::width, "WIDTH" } };
    for (auto& [id, label] : macros)
    {
        knobs.push_back (std::make_unique<MacroKnob> (proc.apvts, id, label));
        addAndMakeVisible (*knobs.back());
    }
    widthKnob = knobs.back().get(); // WIDTH: nameplate opens the detail popover
    widthKnob->onLabelClick = [this] { setWidthDetailVisible (! widthDetail.isVisible()); };
    inputKnob = std::make_unique<MacroKnob> (proc.apvts, pid::inTrim, "INPUT");
    mixKnob = std::make_unique<MacroKnob> (proc.apvts, pid::mix, "MIX");
    outputKnob = std::make_unique<MacroKnob> (proc.apvts, pid::output, "OUTPUT");
    addAndMakeVisible (*inputKnob);
    addAndMakeVisible (*mixKnob);
    addAndMakeVisible (*outputKnob);

    for (int e = 0; e < getNumEras(); ++e)
    {
        auto* b = eraKeys.add (new juce::TextButton (getEra (e).keyLabel));
        b->getProperties().set ("cbKey", true);
        b->setClickingTogglesState (false);
        b->setTooltip (juce::String ("Load era: ") + getEra (e).name);
        b->onClick = [this, e] { proc.loadEra (e); };
        addAndMakeVisible (b);
    }

    addAndMakeVisible (bypassButton);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::bypass, bypassButton);

    advButton.setClickingTogglesState (true);
    advButton.onClick = [this] { setAdvancedVisible (advButton.getToggleState()); };
    addAndMakeVisible (advButton);

    addChildComponent (advanced);
    addChildComponent (widthDetail);
    widthDetail.onClose = [this] { setWidthDetailVisible (false); };

    setSize (kWidth, kHeight);
    timerCallback();
    startTimerHz (15);
}

VocalEraEditor::~VocalEraEditor()
{
    setLookAndFeel (nullptr);
}

void VocalEraEditor::setAdvancedVisible (bool show)
{
    advButton.setToggleState (show, juce::dontSendNotification);
    advanced.setVisible (show);
    if (show)
    {
        setWidthDetailVisible (false);
        advanced.toFront (false);
    }
}

void VocalEraEditor::setWidthDetailVisible (bool show)
{
    if (show && advanced.isVisible()) setAdvancedVisible (false);
    widthDetail.setVisible (show);
    if (widthKnob != nullptr) widthKnob->setDetailOpen (show);
    if (show) widthDetail.toFront (false);
}

void VocalEraEditor::timerCallback()
{
    const int era = proc.getCurrentEra();
    for (int i = 0; i < eraKeys.size(); ++i)
        eraKeys[i]->setToggleState (i == era, juce::dontSendNotification);
}

void VocalEraEditor::resized()
{
    // Layout map (1000 x 740):
    //  header 0..92 | mic+input / amber dial / mix+output 100..250 | era keys 262..314
    //  tune bay (phase 2) 326..436 | macro knobs 448..688 | bottom bar 696..728
    dial.setBounds (262, 100, 476, 152);

    micBox.setBounds (40, 122, 196, 28);
    inputKnob->setBounds (88, 156, 100, 96);
    mixKnob->setBounds (762, 132, 100, 112);
    outputKnob->setBounds (862, 132, 100, 112);

    const int keyW = 88, keyGap = 9, keysTotal = keyW * eraKeys.size() + keyGap * (eraKeys.size() - 1);
    int kx = 500 - keysTotal / 2;
    for (auto* k : eraKeys)
    {
        k->setBounds (kx, 262, keyW, 52);
        kx += keyW + keyGap;
    }

    tuneBay.setBounds (30, 326, 940, 110);

    const int cols = 5, kwid = 150, rowH = 120, x0 = 500 - (cols * kwid) / 2;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int row = (int) i / cols, col = (int) i % cols;
        knobs[i]->setBounds (x0 + col * kwid + 15, 448 + row * rowH, kwid - 30, rowH - 4);
    }

    bypassButton.setBounds (44, 698, 140, 28);
    advButton.setBounds (830, 22, 130, 30);
    advanced.setBounds (24, 258, 952, 432);
    widthDetail.setBounds (606, 404, 360, 160); // pops up just above the WIDTH knob

    renderBackground();
}

void VocalEraEditor::renderBackground()
{
    const float scale = 2.0f; // crisp on HiDPI
    background = juce::Image (juce::Image::ARGB, (int) (kWidth * scale), (int) (kHeight * scale), true);
    juce::Graphics g (background);
    g.addTransform (juce::AffineTransform::scale (scale));

    auto full = juce::Rectangle<float> (0, 0, (float) kWidth, (float) kHeight);
    g.fillAll (juce::Colour (0xff101215));

    // outer chrome frame + ribbed grille faceplate
    auto frame = full.reduced (4.0f);
    drawChromeBezel (g, frame, 18.0f, 6.0f);
    auto plate = frame.reduced (8.0f);
    drawRibbedChrome (g, plate, 12.0f, 4.0f);

    // screws
    drawScrew (g, { plate.getX() + 14.0f, plate.getY() + 14.0f }, 6.0f, 0.4f);
    drawScrew (g, { plate.getRight() - 14.0f, plate.getY() + 14.0f }, 6.0f, 1.1f);
    drawScrew (g, { plate.getX() + 14.0f, plate.getBottom() - 14.0f }, 6.0f, 0.9f);
    drawScrew (g, { plate.getRight() - 14.0f, plate.getBottom() - 14.0f }, 6.0f, 0.2f);

    // header: smooth polished badge strip
    auto header = juce::Rectangle<float> (220.0f, 14.0f, 560.0f, 74.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (header.translated (0.0f, 2.0f), 10.0f);
    drawSmoothChrome (g, header, 10.0f);
    g.setColour (chromeDeep);
    g.drawRoundedRectangle (header, 10.0f, 1.2f);
    {
        auto titleArea = header.withTrimmedBottom (24.0f).withTrimmedTop (4.0f);
        const auto big = juce::Font (juce::FontOptions (40.0f, juce::Font::bold | juce::Font::italic));
        juce::GlyphArrangement ga;
        const juce::String a = "CUZZI ", b = "BOX";
        const float wa = juce::GlyphArrangement::getStringWidth (big, a);
        const float wb = juce::GlyphArrangement::getStringWidth (big, b);
        const float x = titleArea.getCentreX() - (wa + wb) * 0.5f;
        auto ra = juce::Rectangle<float> (x, titleArea.getY(), wa + 4.0f, titleArea.getHeight());
        auto rb = juce::Rectangle<float> (x + wa, titleArea.getY(), wb + 6.0f, titleArea.getHeight());
        drawEngraved (g, a, ra, big, juce::Justification::centredLeft, ink);
        g.setFont (big);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawText (b, rb.translated (0.0f, 1.0f), juce::Justification::centredLeft, false);
        g.setColour (blue);
        g.drawText (b, rb, juce::Justification::centredLeft, false);
        auto sub = header.removeFromBottom (24.0f);
        auto f = font (14.0f).withExtraKerningFactor (0.45f);
        drawEngraved (g, "VOCAL ERA", sub.translated (0.0f, -3.0f), f, juce::Justification::centred, inkSoft);
    }

    // left column (mic) nameplate
    drawNameplate (g, { 40.0f, 100.0f, 70.0f, 18.0f }, "MIC", 11.0f);
    // ERA label next to keys
    drawNameplate (g, { 150.0f, 278.0f, 70.0f, 20.0f }, "ERA", 12.0f);

    // knob deck groove separators
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (30.0f, 442.0f, 940.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.fillRect (30.0f, 443.0f, 940.0f, 1.0f);

    // bottom bar badge
    auto badge = juce::Rectangle<float> (712.0f, 700.0f, 250.0f, 24.0f);
    drawNameplate (g, badge, juce::String ("CUZZI BOX  /  VOCAL ERA  v") + CUZZI_VERSION_STRING, 11.0f);
}

void VocalEraEditor::paint (juce::Graphics& g)
{
    if (background.isValid())
        g.drawImage (background, getLocalBounds().toFloat());
}
