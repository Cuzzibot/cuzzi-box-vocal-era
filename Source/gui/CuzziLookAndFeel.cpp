#include "CuzziLookAndFeel.h"

namespace cb::ui
{
using namespace colours;

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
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

//==============================================================================
CuzziLookAndFeel::CuzziLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, ink);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::ComboBox::arrowColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, glassDark);
    setColour (juce::PopupMenu::textColourId, chromeLight);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, blue);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, ink);
    setColour (juce::BubbleComponent::backgroundColourId, glassDark);
    setColour (juce::BubbleComponent::outlineColourId, blue);
    setColour (juce::TooltipWindow::backgroundColourId, glassDark);
    setColour (juce::TooltipWindow::textColourId, chromeLight);
}

void CuzziLookAndFeel::drawBulbKnob (juce::Graphics& g, juce::Rectangle<float> bounds, float pos, float startAngle,
                                     float endAngle, bool bipolar, bool enabled, bool small)
{
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto r = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());
    const auto c = r.getCentre();
    const float outerR = size * 0.5f;
    const float arcR = outerR - (small ? 2.5f : 3.5f);
    const float collarR = outerR * (small ? 0.78f : 0.80f);
    const float bulbR = collarR * 0.80f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcW = small ? 2.5f : 3.5f;

    // LED arc track (recessed) + blue value arc
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (track, juce::PathStrokeType (arcW + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff0b1830));
    g.strokePath (track, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (enabled && std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (blueGlow.withAlpha (0.35f));
        g.strokePath (val, juce::PathStrokeType (arcW + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (blue.brighter (0.25f));
        g.strokePath (val, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // drop shadow
    auto collar = juce::Rectangle<float> (collarR * 2.0f, collarR * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (collar.translated (0.0f, size * 0.035f).expanded (size * 0.02f));

    // chrome collar (cone of polished metal)
    {
        juce::ColourGradient cg (chromeHi, collar.getX(), collar.getY(), chromeDeep, collar.getRight(), collar.getBottom(), false);
        cg.addColour (0.3, chromeLight);
        cg.addColour (0.55, chromeMid);
        cg.addColour (0.75, chromeHi.withAlpha (0.9f));
        g.setGradientFill (cg);
        g.fillEllipse (collar);
        // knurled ring
        const int teeth = small ? 28 : 48;
        for (int i = 0; i < teeth; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
            const auto p1 = c.getPointOnCircumference (collarR * 0.93f, a);
            const auto p2 = c.getPointOnCircumference (collarR * 0.995f, a);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawLine ({ p1, p2 }, 1.0f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (collar, 0.8f);
    }

    // glossy black bulb
    auto bulb = juce::Rectangle<float> (bulbR * 2.0f, bulbR * 2.0f).withCentre (c);
    {
        juce::ColourGradient bg (juce::Colour (0xff5a606a), bulb.getX() + bulb.getWidth() * 0.32f, bulb.getY() + bulb.getHeight() * 0.25f,
                                 juce::Colour (0xff050608), bulb.getRight(), bulb.getBottom(), true);
        bg.addColour (0.35, juce::Colour (0xff1c1f24));
        g.setGradientFill (bg);
        g.fillEllipse (bulb);
        g.setColour (juce::Colours::black);
        g.drawEllipse (bulb, 1.0f);

        // specular highlight
        auto spec = juce::Rectangle<float> (bulbR * 1.15f, bulbR * 0.7f)
                        .withCentre ({ c.x - bulbR * 0.18f, c.y - bulbR * 0.48f });
        juce::ColourGradient sg (juce::Colours::white.withAlpha (enabled ? 0.55f : 0.25f), spec.getCentreX(), spec.getY(),
                                 juce::Colours::white.withAlpha (0.0f), spec.getCentreX(), spec.getBottom(), false);
        g.setGradientFill (sg);
        g.fillEllipse (spec);
        // rim light bottom-right
        juce::Path rim;
        rim.addCentredArc (c.x, c.y, bulbR * 0.9f, bulbR * 0.9f, 0.0f, 1.9f, 3.0f, true);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.strokePath (rim, juce::PathStrokeType (bulbR * 0.08f));
    }

    // pointer
    const auto p1 = c.getPointOnCircumference (bulbR * 0.30f, angle);
    const auto p2 = c.getPointOnCircumference (bulbR * 0.88f, angle);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine ({ p1.translated (0.0f, 1.0f), p2.translated (0.0f, 1.0f) }, small ? 2.0f : 3.0f);
    g.setColour (enabled ? juce::Colour (0xfff2f4f7) : chromeDark);
    g.drawLine ({ p1, p2 }, small ? 1.6f : 2.4f);
}

void CuzziLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const bool small = juce::jmin (w, h) < 60;
    drawBulbKnob (g, juce::Rectangle<int> (x, y, w, h).toFloat().reduced (1.0f), pos, startAngle, endAngle,
                  bipolar, s.isEnabled(), small);
}

void CuzziLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    if (b.getProperties()["cbKey"])
    {
        // chunky black radio push-key in a chrome surround
        drawChromeBezel (g, r, 5.0f, 2.5f);
        auto key = r.reduced (4.0f);
        const float press = (on || down) ? 2.0f : 0.0f;
        auto face = key.withTrimmedBottom (4.0f - press).translated (0.0f, press);
        // key skirt
        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (key, 4.0f);
        juce::ColourGradient fg (juce::Colour (on ? 0xff1a1d22 : 0xff3a3f47), face.getX(), face.getY(),
                                 juce::Colour (0xff08090b), face.getX(), face.getBottom(), false);
        g.setGradientFill (fg);
        g.fillRoundedRectangle (face, 4.0f);
        // gloss
        g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.22f : 0.14f));
        g.fillRoundedRectangle (face.withHeight (face.getHeight() * 0.42f).reduced (2.0f, 1.0f), 3.0f);
        // blue LED strip when engaged
        auto led = face.removeFromTop (3.0f).reduced (face.getWidth() * 0.2f, 0.0f).translated (0.0f, 2.0f);
        if (on)
        {
            g.setColour (blueGlow.withAlpha (0.35f));
            g.fillRoundedRectangle (led.expanded (3.0f, 2.0f), 3.0f);
            g.setColour (blueGlow);
        }
        else g.setColour (juce::Colour (0xff10223c));
        g.fillRoundedRectangle (led, 1.5f);
        return;
    }

    // default: polished chrome pill
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), r.getHeight() * 0.5f);
    drawSmoothChrome (g, r, r.getHeight() * 0.5f);
    if (on)
    {
        g.setColour (blue.withAlpha (0.85f));
        g.fillRoundedRectangle (r.reduced (2.0f), r.getHeight() * 0.5f);
    }
    if (highlighted || down)
    {
        g.setColour (juce::Colours::white.withAlpha (down ? 0.1f : 0.2f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    g.setColour (chromeDeep);
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
}

void CuzziLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    if (b.getProperties()["cbKey"])
    {
        const float press = (b.getToggleState() || down) ? 2.0f : 0.0f;
        auto tr = r.reduced (6.0f).withTrimmedTop (6.0f).translated (0.0f, press);
        g.setFont (font (juce::jmin (14.0f, r.getHeight() * 0.32f)));
        g.setColour (b.getToggleState() ? juce::Colours::white : chromeLight.withAlpha (0.85f));
        g.drawText (b.getButtonText(), tr, juce::Justification::centred, false);
        return;
    }
    const bool on = b.getToggleState();
    if (on)
    {
        g.setFont (font (12.5f));
        g.setColour (juce::Colours::white);
        g.drawText (b.getButtonText(), r, juce::Justification::centred, false);
    }
    else
        drawEngraved (g, b.getButtonText(), r, font (12.5f), juce::Justification::centred);
}

void CuzziLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const float d = juce::jmin (14.0f, r.getHeight() - 4.0f);
    auto led = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + d * 0.5f + 3.0f, r.getCentreY() });
    // chrome ring
    juce::ColourGradient ring (chromeHi, led.getX(), led.getY(), chromeDeep, led.getRight(), led.getBottom(), false);
    g.setGradientFill (ring);
    g.fillEllipse (led.expanded (2.5f));
    const bool on = b.getToggleState();
    if (on)
    {
        g.setColour (blueGlow.withAlpha (0.35f));
        g.fillEllipse (led.expanded (5.0f));
    }
    juce::ColourGradient lg (on ? blueGlow.brighter (0.4f) : juce::Colour (0xff1b2a40), led.getX() + d * 0.3f, led.getY() + d * 0.3f,
                             on ? blue.darker (0.3f) : juce::Colour (0xff070b12), led.getRight(), led.getBottom(), true);
    g.setGradientFill (lg);
    g.fillEllipse (led);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillEllipse (led.reduced (d * 0.3f).translated (-d * 0.12f, -d * 0.14f).withHeight (d * 0.22f));

    auto tr = r.withTrimmedLeft (d + 10.0f);
    drawEngraved (g, b.getButtonText(), tr, font (juce::jmin (13.0f, r.getHeight() * 0.6f)),
                  juce::Justification::centredLeft, highlighted ? inkSoft : ink);
}

void CuzziLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
    drawSmoothChrome (g, r, 4.0f);
    g.setColour (chromeDeep);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    // blue arrow chip
    auto chip = r.removeFromRight (w < 90 ? 15.0f : juce::jmin (22.0f, r.getHeight())).reduced (w < 90 ? 2.0f : 3.0f, 3.0f);
    g.setColour (box.isPopupActive() ? blueGlow : blue);
    g.fillRoundedRectangle (chip, 3.0f);
    juce::Path tri;
    const auto cc = chip.getCentre();
    tri.addTriangle (cc.x - 4.0f, cc.y - 2.0f, cc.x + 4.0f, cc.y - 2.0f, cc.x, cc.y + 3.0f);
    g.setColour (juce::Colours::white);
    g.fillPath (tri);
}

void CuzziLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    const bool compact = box.getWidth() < 90;
    label.setBounds (compact ? 1 : 4, 1, box.getWidth() - (compact ? 16 : 26), box.getHeight() - 2);
    label.setFont (compact ? font (11.0f) : getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.7f);
    label.setJustificationType (juce::Justification::centredLeft);
}

void CuzziLookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent&, const juce::Point<float>&,
                                   const juce::Rectangle<float>& body)
{
    g.setColour (glassDark.withAlpha (0.95f));
    g.fillRoundedRectangle (body, 4.0f);
    g.setColour (blue);
    g.drawRoundedRectangle (body, 4.0f, 1.0f);
}

void CuzziLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (glassDark);
    g.setColour (blue.withAlpha (0.6f));
    g.drawRect (0, 0, w, h, 1);
}
} // namespace cb::ui
