#include "CuzziLookAndFeel.h"
#include "RadioSkin.h"
#include "Render.h"

namespace cb::ui
{
using namespace colours;

juce::Font font (float height, bool bold)
{
    return skin::ui (height, bold);
}

void drawSmoothChrome (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    juce::ColourGradient grad (chromeHi, r.getX(), r.getY(), chromeDark, r.getX(), r.getBottom(), false);
    grad.addColour (0.18, chromeLight);
    grad.addColour (0.48, chromeMid);
    grad.addColour (0.52, chromeLight.darker (0.05f));
    grad.addColour (0.85, chromeMid.darker (0.15f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
    // diagonal gloss sweep
    juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.0f), r.getX(), r.getBottom(),
                                juce::Colours::white.withAlpha (0.0f), r.getRight(), r.getY(), false);
    gloss.addColour (0.42, juce::Colours::white.withAlpha (0.0f));
    gloss.addColour (0.5, juce::Colours::white.withAlpha (0.22f));
    gloss.addColour (0.58, juce::Colours::white.withAlpha (0.0f));
    g.setGradientFill (gloss);
    g.fillRoundedRectangle (r, corner);
}

void drawRibbedChrome (juce::Graphics& g, juce::Rectangle<float> r, float corner, float pitch)
{
    juce::Graphics::ScopedSaveState s (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, corner);
    g.reduceClipRegion (clip);

    // base: horizontal chrome sheen
    juce::ColourGradient base (chromeMid, r.getX(), r.getY(), chromeMid, r.getRight(), r.getY(), false);
    base.addColour (0.15, chromeLight);
    base.addColour (0.35, chromeHi);
    base.addColour (0.55, chromeMid);
    base.addColour (0.75, chromeLight);
    base.addColour (0.92, chromeHi.darker (0.05f));
    g.setGradientFill (base);
    g.fillRect (r);

    // grooves: each rib = dark line, bright line, soft fill
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += pitch)
    {
        g.setColour (juce::Colour (0x5a000000));
        g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
        g.setColour (juce::Colour (0x80ffffff));
        g.fillRect (r.getX(), y + 1.0f, r.getWidth(), 1.0f);
        g.setColour (juce::Colour (0x10000000));
        g.fillRect (r.getX(), y + pitch * 0.6f, r.getWidth(), 1.0f);
    }

    // vertical light falloff top/bottom for curvature
    juce::ColourGradient vert (juce::Colours::white.withAlpha (0.18f), r.getX(), r.getY(),
                               juce::Colours::black.withAlpha (0.22f), r.getX(), r.getBottom(), false);
    vert.addColour (0.4, juce::Colours::transparentWhite);
    g.setGradientFill (vert);
    g.fillRect (r);
}

void drawChromeBezel (juce::Graphics& g, juce::Rectangle<float> r, float corner, float t)
{
    juce::ColourGradient outer (chromeHi, r.getX(), r.getY(), chromeDeep, r.getRight(), r.getBottom(), false);
    outer.addColour (0.5, chromeMid);
    g.setGradientFill (outer);
    g.fillRoundedRectangle (r, corner);
    auto inner = r.reduced (t);
    juce::ColourGradient in (chromeDeep, inner.getX(), inner.getY(), chromeHi, inner.getRight(), inner.getBottom(), false);
    in.addColour (0.5, chromeMid);
    g.setGradientFill (in);
    g.fillRoundedRectangle (inner.expanded (t * 0.35f), juce::jmax (1.0f, corner - t * 0.6f));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float rad, float angle)
{
    auto r = juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (r.translated (0.6f, 1.0f).expanded (0.6f));
    juce::ColourGradient grad (chromeHi, r.getX(), r.getY(), chromeDeep, r.getRight(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillEllipse (r);
    g.setColour (chromeDeep);
    g.drawEllipse (r, 0.8f);
    juce::Path slot;
    slot.addRectangle (-rad * 0.75f, -rad * 0.12f, rad * 1.5f, rad * 0.24f);
    slot.addRectangle (-rad * 0.12f, -rad * 0.75f, rad * 0.24f, rad * 1.5f);
    g.setColour (chromeDeep.darker (0.4f));
    g.fillPath (slot, juce::AffineTransform::rotation (angle).translated (c));
}

void drawEngraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                   const juce::Font& f, juce::Justification j, juce::Colour inkCol)
{
    g.setFont (f);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.drawText (text, area.translated (0.0f, 1.0f), j, false);
    g.setColour (inkCol);
    g.drawText (text, area, j, false);
}

void drawNameplate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float th)
{
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 3.0f);
    drawSmoothChrome (g, r, 3.0f);
    g.setColour (chromeDeep.withAlpha (0.7f));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 0.8f);
    drawEngraved (g, text, r, font (th), juce::Justification::centred);
}

juce::Rectangle<float> drawDialWindow (juce::Graphics& g, juce::Rectangle<float> r)
{
    skin::drawGlass (g, r);
    return r;
}

void drawDialGlassReflection (juce::Graphics& g, juce::Rectangle<float> glass)
{
    skin::drawGlassOverlay (g, glass);
}
void drawRecessedChannel (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    drawChromeBezel (g, r, corner, 3.0f);
    auto in = r.reduced (4.0f);
    juce::ColourGradient cg (juce::Colour (0xff050506), in.getX(), in.getY(), juce::Colour (0xff2a2e34), in.getX(), in.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRoundedRectangle (in, juce::jmax (1.0f, corner - 3.0f));
}

//==============================================================================
using namespace skin;

CuzziLookAndFeel::CuzziLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::phosphor);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, col::phosphorDim);
    setColour (juce::TextEditor::textColourId, col::phosphor);
    setColour (juce::TextEditor::highlightColourId, col::phosphorDim);
    setColour (juce::CaretComponent::caretColourId, col::phosphor);
    setColour (juce::Label::textColourId, col::phosphor);
    setColour (juce::ComboBox::textColourId, col::phosphor);
    setColour (juce::ComboBox::arrowColourId, col::phosphor);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff030a06));
    setColour (juce::PopupMenu::textColourId, col::phosphor);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::phosphorDim);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, col::phosphor);
    setColour (juce::TextButton::textColourOnId, col::phosphor);
    setColour (juce::ToggleButton::textColourId, col::phosphor);
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xf0030a06));
    setColour (juce::BubbleComponent::outlineColourId, col::phosphorDim);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf0030a06));
    setColour (juce::TooltipWindow::textColourId, col::phosphor);
    setColour (juce::TooltipWindow::outlineColourId, col::phosphorDim);
}

namespace
{
    float uiScale (juce::Graphics& g)
    {
        return juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    }
}

// rendered hardware knob (big bakelite macro or small deck knob)
void CuzziLookAndFeel::drawBulbKnob (juce::Graphics& g, juce::Rectangle<float> bounds, float pos, float startAngle,
                                     float endAngle, bool, bool enabled, bool small)
{
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 4.0f;
    const auto kc = bounds.getCentre();
    const float sc = juce::jmax (2.0f, uiScale (g));
    const auto& img = render::knob (d, ! small, sc);
    const float drawD = (float) img.getWidth() / sc;
    g.setOpacity (enabled ? 1.0f : 0.5f);
    g.drawImage (img, juce::Rectangle<float> (drawD, drawD).withCentre (kc));
    g.setOpacity (1.0f);

    // pointer: cream index line on the cap
    const float ang = startAngle + pos * (endAngle - startAngle);
    const float capR = d * 0.5f * (small ? 0.82f : 0.84f);
    const auto c = kc.translated (-d * 0.03f, -d * 0.025f);
    const juce::Point<float> a { c.x + std::sin (ang) * capR * 0.30f, c.y - std::cos (ang) * capR * 0.30f };
    const juce::Point<float> b { c.x + std::sin (ang) * capR * 0.86f, c.y - std::cos (ang) * capR * 0.86f };
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine ({ a.translated (0.0f, 1.0f), b.translated (0.0f, 1.0f) }, small ? 2.4f : 3.2f);
    g.setColour (juce::Colour (0xfff1ede2));
    g.drawLine ({ a, b }, small ? 1.7f : 2.4f);
}

void CuzziLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto style = s.getProperties()["cbKnob"].toString();
    if (style == "big" || style == "small")
    {
        drawBulbKnob (g, bounds, pos, startAngle, endAngle, false, s.isEnabled(), style == "small");
        return;
    }

    // on-screen knob: glowing phosphor ring
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight()) - 6.0f;
    auto r = juce::Rectangle<float> (d, d).withCentre (bounds.getCentre());
    const auto c = r.getCentre();
    const float rad = d * 0.5f;
    const float ang = startAngle + pos * (endAngle - startAngle);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    juce::Path track;
    track.addCentredArc (c.x, c.y, rad - 2.0f, rad - 2.0f, 0.0f, startAngle, endAngle, true);
    g.setColour (col::phosphorLow);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val;
    val.addCentredArc (c.x, c.y, rad - 2.0f, rad - 2.0f, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
    g.setColour (col::phosphor.withAlpha (0.25f));
    g.strokePath (val, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::phosphor);
    g.strokePath (val, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff06120a));
    g.fillEllipse (r.reduced (6.0f));
    g.setColour (col::phosphorDim);
    g.drawEllipse (r.reduced (6.0f), 1.0f);
    g.setColour (col::phosphor);
    g.drawLine (c.x + std::sin (ang) * rad * 0.2f, c.y - std::cos (ang) * rad * 0.2f,
                c.x + std::sin (ang) * (rad - 8.0f), c.y - std::cos (ang) * (rad - 8.0f), 1.8f);
}

void CuzziLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const float sc = juce::jmax (2.0f, uiScale (g));
    if (b.getProperties()["cbKey"])
    {
        // latching black push key: pressed key sits lower in the tray
        const bool pressed = b.getToggleState() || down;
        auto kr = pressed ? r.withTrimmedTop (3.0f) : r.withTrimmedBottom (3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (kr.translated (0.0f, pressed ? 0.5f : 2.5f).expanded (0.5f), 6.0f);
        const auto& img = render::pushKey (kr.getWidth(), kr.getHeight(), pressed, sc);
        g.drawImage (img, kr);
        if (highlighted && ! pressed)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (kr, 6.0f);
        }
        if (b.getToggleState())
        {
            // backlit underglow of the engaged key
            g.setColour (col::amber.withAlpha (0.55f));
            g.fillRoundedRectangle (kr.removeFromBottom (2.5f).reduced (8.0f, 0.0f), 1.2f);
        }
        return;
    }
    if (b.getProperties()["cbDome"])
    {
        const bool pressed = b.getToggleState() || down;
        const float d = juce::jmin (r.getWidth(), r.getHeight()) - 2.0f;
        auto c = r.getCentre().translated (0.0f, pressed ? 1.0f : 0.0f);
        const auto& img = render::domeButton (d, pressed, sc);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (juce::Rectangle<float> (d + 2.0f, d + 2.0f).withCentre (r.getCentre().translated (0.0f, 1.5f)));
        g.drawImage (img, juce::Rectangle<float> ((float) img.getWidth() / sc, (float) img.getHeight() / sc).withCentre (c));
        if (pressed)
        {
            g.setColour (col::amber.withAlpha (0.35f));
            g.drawEllipse (juce::Rectangle<float> (d + 3.0f, d + 3.0f).withCentre (r.getCentre()), 1.5f);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
        }
        if (highlighted) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c)); }
        return;
    }
    // on-screen button
    const bool on = b.getToggleState() || down;
    g.setColour (on ? col::phosphor.withAlpha (0.25f) : juce::Colour (0x40020604));
    g.fillRoundedRectangle (r.reduced (1.0f), 3.0f);
    g.setColour (highlighted || on ? col::phosphor : col::phosphorDim);
    g.drawRoundedRectangle (r.reduced (1.0f), 3.0f, 1.0f);
}

void CuzziLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    if (b.getProperties()["cbDome"]) return;
    auto r = b.getLocalBounds().toFloat();
    if (b.getProperties()["cbKey"])
    {
        const bool pressed = b.getToggleState() || down;
        auto kr = pressed ? r.withTrimmedTop (3.0f) : r.withTrimmedBottom (3.0f);
        g.setFont (ui (juce::jmin (19.0f, kr.getHeight() * 0.46f)));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawText (b.getButtonText(), kr.translated (0.0f, -1.0f), juce::Justification::centred, false);
        g.setColour (b.getToggleState() ? juce::Colour (0xffffe2a8) : col::keyText.withAlpha (pressed ? 0.8f : 0.95f));
        g.drawText (b.getButtonText(), kr, juce::Justification::centred, false);
        return;
    }
    g.setFont (ui (11.0f));
    g.setColour (col::phosphor);
    g.drawText (b.getButtonText(), r, juce::Justification::centred, false);
}

void CuzziLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto led = r.removeFromLeft (juce::jmin (r.getHeight(), 22.0f)).reduced (4.0f);
    const bool on = b.getToggleState();
    if (on)
    {
        g.setColour (col::phosphor.withAlpha (0.3f));
        g.fillRoundedRectangle (led.expanded (3.0f), 4.0f);
    }
    g.setColour (on ? col::phosphor : juce::Colour (0xff06120a));
    g.fillRoundedRectangle (led, 2.5f);
    g.setColour (highlighted ? col::phosphor : col::phosphorDim);
    g.drawRoundedRectangle (led, 2.5f, 1.0f);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (col::phosphor);
        g.setFont (ui (12.0f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (4.0f), juce::Justification::centredLeft, false);
    }
}

void CuzziLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colour (0xc0020604));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.isMouseOver (true) ? col::phosphor : col::phosphorDim);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    const float ax = r.getRight() - 10.0f, ay = r.getCentreY();
    juce::Path tri;
    tri.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (col::phosphor);
    g.fillPath (tri);
}

void CuzziLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
    label.setColour (juce::Label::textColourId, col::phosphor);
}

void CuzziLookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&,
                                   const juce::Rectangle<float>& body)
{
    g.setColour (juce::Colour (0xf0030a06));
    g.fillRoundedRectangle (body, 4.0f);
    g.setColour (col::phosphorDim);
    g.drawRoundedRectangle (body, 4.0f, 1.0f);
}

juce::Label* CuzziLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::outlineColourId, col::phosphorDim);
    l->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff020604));
    l->setFont (ui (12.0f));
    return l;
}

void CuzziLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (juce::Colour (0xff030a06));
    g.setColour (col::phosphorDim);
    g.drawRect (0, 0, w, h);
}
} // namespace cb::ui
