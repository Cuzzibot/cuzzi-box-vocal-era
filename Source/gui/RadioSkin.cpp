#include "RadioSkin.h"
#include "Render.h"
#include <BinaryData.h>

namespace cb::ui::skin
{
using namespace cb::ui::render;

namespace
{
    juce::Typeface::Ptr typeface (const void* data, size_t size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, size);
    }
    float smooth (float e0, float e1, float x)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - e0) / (e1 - e0));
        return t * t * (3.0f - 2.0f * t);
    }
}

juce::Font ui (float height, bool bold)
{
    static auto semi = typeface (BinaryData::BarlowSemiCondensedSemiBold_ttf, BinaryData::BarlowSemiCondensedSemiBold_ttfSize);
    static auto boldTf = typeface (BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize);
    return juce::Font (juce::FontOptions (bold ? boldTf : semi).withHeight (height));
}

juce::Font script (float height)
{
    static auto tf = typeface (BinaryData::YellowtailRegular_ttf, BinaryData::YellowtailRegular_ttfSize);
    return juce::Font (juce::FontOptions (tf).withHeight (height));
}

//==============================================================================
namespace
{
    // chrome faceplate height field: rounded plate, deep machined grille ribs,
    // raised bezel around the recessed screen, polished escutcheons under the
    // big knobs, brushing / scratches / patina
    juce::Image renderFaceplate (float s)
    {
        using namespace layout;
        const int W = (int) std::ceil ((float) width * s), Hh = (int) std::ceil ((float) height * s);
        Surface sf (W, Hh, s);
        const auto pr = plate(), gl = grilleLeft(), gr = grilleRight(), sc = screenFrame();
        const float ribPitch = 12.5f;

        for (int y = 0; y < Hh; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float ux = ((float) x + 0.5f) / s, uy = ((float) y + 0.5f) / s;
                const auto i = sf.idx (x, y);
                const float dP = sdRoundRect (ux, uy, pr, 24.0f);
                sf.alpha[i] = juce::jlimit (0.0f, 1.0f, 0.5f - dP * s);
                if (sf.alpha[i] <= 0.0f) continue;
                sf.mat[i] = Chrome;

                // heavy rolled edge of the faceplate
                const float e = juce::jlimit (0.0f, 1.0f, -dP / 12.0f);
                float h = 12.0f * std::sqrt (1.0f - (1.0f - e) * (1.0f - e));

                // grille sections
                for (auto g : { gl, gr })
                {
                    const float dg = sdRoundRect (ux, uy, g, 14.0f);
                    if (dg > 0.0f && dg < 3.0f) h += 0.8f * std::sin (juce::MathConstants<float>::pi * dg / 3.0f);
                    if (dg >= 0.0f) continue;
                    const float depth = -dg;
                    const float lip = depth < 6.0f ? 1.8f * std::sin (juce::MathConstants<float>::pi * depth / 6.0f) : 0.0f;
                    const float inner = smooth (5.0f, 8.0f, depth);
                    const float v = std::fmod (uy - g.getY() - 7.0f + 100.0f * ribPitch, ribPitch) / ribPitch;
                    // fat rounded chrome tubes with narrow dark grooves
                    const float t = (v - 0.06f) / 0.88f;
                    const float prof = (t > 0.0f && t < 1.0f) ? std::pow (1.0f - std::pow (2.0f * t - 1.0f, 2.0f), 0.42f) : 0.0f;
                    float rib = -6.0f + 7.5f * prof;
                    h += lip * (1.0f - inner) + rib * inner;
                    sf.tint[i] += 0.22f * (1.0f - prof) * inner;
                }

                // screen bezel: raised rolled frame, then a deep recess
                const float dS = sdRoundRect (ux, uy, sc, 18.0f);
                if (dS < 3.0f)
                {
                    if (dS > -14.0f)
                        h += 5.0f * std::sin (juce::MathConstants<float>::pi * (dS + 14.0f) / 17.0f);
                    const float drop = smooth (-13.0f, -19.0f, dS);
                    h -= 9.0f * drop;
                    if (dS < -18.0f) sf.mat[i] = BlackMatte;
                }

                // deck: a fine machined groove line under the screen block
                const float gy = std::abs (uy - 330.0f);
                if (ux > 252.0f && ux < 748.0f && gy < 1.6f) h -= 0.8f * (1.0f - gy / 1.6f);

                sf.height[i] = h;
            }

        addBrushed (sf, 0.012f, 11);
        addScratches (sf, 450, 0.035f, 23);
        addPatina (sf, 0.12f, 5);

        ShadeOptions o;
        o.aoRadius = 5.0f;
        o.aoStrength = 1.0f;
        o.camera = { 0.5f, 0.30f };
        o.cameraDistance = 1.1f;
        return shade (sf, o);
    }

    void softShadow (juce::Graphics& g, juce::Point<float> c, float r, float alpha, float offY)
    {
        juce::ColourGradient sh (juce::Colours::black.withAlpha (alpha), c.x, c.y + offY,
                                 juce::Colours::black.withAlpha (0.0f), c.x + r * 1.25f, c.y + offY, true);
        g.setGradientFill (sh);
        g.fillEllipse (juce::Rectangle<float> (r * 2.5f, r * 2.5f).withCentre ({ c.x, c.y + offY }));
    }
}

juce::Image renderPanel (float scale)
{
    using namespace layout;
    auto img = renderFaceplate (scale);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (scale));

    // ---- nameplate bar with cast chrome script ------------------------------
    {
        auto np = nameplate();
        juce::ColourGradient bg (juce::Colour (0xff1a1c1f), np.getX(), np.getY(), juce::Colour (0xff050506), np.getX(), np.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (np, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillRoundedRectangle (np.withHeight (np.getHeight() * 0.45f).reduced (2.0f, 1.0f), 4.0f);
        g.setColour (juce::Colour (0xff8e959e));
        g.drawRoundedRectangle (np.reduced (0.5f), 5.0f, 1.0f);
        const auto f = script (42.0f);
        auto textBox = np.withSizeKeepingCentre (320.0f, 52.0f).translated (0.0f, -1.0f);
        auto chrome = chromeText ("Cuzzi Box", f, textBox, scale);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.setFont (f);
        g.drawText ("Cuzzi Box", textBox.translated (0.0f, 1.5f), juce::Justification::centred, false);
        g.setOpacity (1.0f);
        g.drawImage (chrome, textBox);
    }

    // ---- glass recess rim ----------------------------------------------------
    {
        auto gl = glass().expanded (3.0f);
        g.setColour (juce::Colour (0xff6d747c));
        g.drawRoundedRectangle (gl, 6.0f, 1.2f);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (glass().expanded (1.5f), 5.0f);
    }

    // ---- key tray --------------------------------------------------------------
    {
        auto kt = keyTray();
        juce::ColourGradient tg (juce::Colour (0xff020203), kt.getX(), kt.getY(), juce::Colour (0xff17191c), kt.getX(), kt.getBottom(), false);
        g.setGradientFill (tg);
        g.fillRoundedRectangle (kt, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (kt.reduced (0.5f), 6.0f, 1.0f);
        auto tb = tuneBlock();
        g.setColour (juce::Colour (0xff222428));
        g.fillRoundedRectangle (tb, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (tb, 4.0f, 1.0f);
        g.setColour (col::keyText.withAlpha (0.92f));
        g.setFont (ui (9.5f));
        g.drawText ("TUNE", juce::Rectangle<float> (tb.getX(), tb.getY() + 2.0f, tb.getWidth() * 0.5f, 11.0f), juce::Justification::centred, false);
        g.drawText ("AUTO KEY", juce::Rectangle<float> (tb.getCentreX(), tb.getY() + 2.0f, tb.getWidth() * 0.5f, 11.0f), juce::Justification::centred, false);
    }

    // ---- shadows under the knobs (cast down-right by the softbox) ----------
    for (int k = 0; k < 6; ++k)
        softShadow (g, bigKnobCentre (k), bigKnob * 0.5f, 0.55f, 7.0f);
    for (int k = 0; k < 5; ++k)
        softShadow (g, deckKnobCentre (k), smallKnob * 0.5f, 0.5f, 4.0f);
    softShadow (g, lampCentre(), 11.0f, 0.4f, 2.0f);
    softShadow (g, speakerCentre(), 14.0f, 0.45f, 3.0f);

    // jewel bezel + speaker bezel (chrome rings)
    for (auto c : { lampCentre(), speakerCentre() })
    {
        const float r = c == lampCentre() ? 11.0f : 14.5f;
        juce::ColourGradient rg (juce::Colour (0xfff5f7fa), c.x, c.y - r, juce::Colour (0xff4b5057), c.x, c.y + r, false);
        g.setGradientFill (rg);
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f + 4.0f, r * 2.0f + 4.0f).withCentre (c));
    }

    // tiny maker's mark under the deck
    drawEngravedText (g, juce::String ("VOCAL ERA  -  v") + CUZZI_VERSION_STRING, { 400.0f, 426.0f, 200.0f, 14.0f }, 9.5f, false);
    return img;
}

//==============================================================================
void drawGlass (juce::Graphics& g, juce::Rectangle<float> r)
{
    // deep green-black display with a soft backlight bloom
    g.setColour (juce::Colour (0xff020604));
    g.fillRoundedRectangle (r, 4.0f);
    juce::ColourGradient bloom (juce::Colour (0xff0d2c19), r.getCentreX(), r.getCentreY() + r.getHeight() * 0.1f,
                                juce::Colour (0xff020604), r.getX(), r.getY(), true);
    g.setGradientFill (bloom);
    g.fillRoundedRectangle (r, 4.0f);
    // faint pixel grid
    g.setColour (col::phosphor.withAlpha (0.035f));
    for (float y = r.getY() + 2.0f; y < r.getBottom(); y += 3.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
}

void drawGlassOverlay (juce::Graphics& g, juce::Rectangle<float> r)
{
    // inner shadow from the bezel lip
    juce::ColourGradient top (juce::Colours::black.withAlpha (0.75f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getY() + 16.0f, false);
    g.setGradientFill (top);
    g.fillRect (r.withHeight (16.0f));
    juce::ColourGradient left (juce::Colours::black.withAlpha (0.5f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX() + 12.0f, r.getY(), false);
    g.setGradientFill (left);
    g.fillRect (r.withWidth (12.0f));
    juce::ColourGradient right (juce::Colours::transparentBlack, r.getRight() - 12.0f, r.getY(), juce::Colours::black.withAlpha (0.5f), r.getRight(), r.getY(), false);
    g.setGradientFill (right);
    g.fillRect (r.withLeft (r.getRight() - 12.0f));

    // glass: broad diagonal sheen + a sharp curved highlight along the top
    juce::Path sheen;
    sheen.startNewSubPath (r.getX(), r.getY());
    sheen.lineTo (r.getX() + r.getWidth() * 0.58f, r.getY());
    sheen.lineTo (r.getX() + r.getWidth() * 0.34f, r.getBottom());
    sheen.lineTo (r.getX(), r.getBottom());
    sheen.closeSubPath();
    juce::ColourGradient sg (juce::Colours::white.withAlpha (0.075f), r.getX(), r.getY(),
                             juce::Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 0.5f, r.getBottom(), false);
    g.setGradientFill (sg);
    g.fillPath (sheen);
    juce::Path arc;
    arc.startNewSubPath (r.getX() + 10.0f, r.getY() + 7.0f);
    arc.quadraticTo (r.getCentreX(), r.getY() + 2.0f, r.getRight() - 10.0f, r.getY() + 7.0f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.strokePath (arc, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
}

void drawScreenTabs (juce::Graphics& g, juce::Rectangle<float> area, int active, std::array<juce::Rectangle<float>, 5>& hit)
{
    static const char* names[5] = { "EASY", "EQ", "METER", "ADV", "PRESETS" };
    g.setFont (ui (10.5f));
    float x = area.getX();
    for (int i = 0; i < 5; ++i)
    {
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), names[i]) + 12.0f;
        hit[(size_t) i] = { x, area.getY(), w, area.getHeight() };
        if (i == active)
        {
            g.setColour (col::phosphor.withAlpha (0.18f));
            g.fillRoundedRectangle (hit[(size_t) i], 3.0f);
        }
        g.setColour (i == active ? col::phosphor : col::phosphorDim);
        g.drawRoundedRectangle (hit[(size_t) i].reduced (0.5f), 3.0f, 1.0f);
        g.drawText (names[i], hit[(size_t) i], juce::Justification::centred, false);
        x += w + 4.0f;
    }
}

void drawPill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool lit)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), r.getHeight() * 0.5f);
    juce::ColourGradient pg (juce::Colour (0xfffafbfc), r.getX(), r.getY(), juce::Colour (0xffc9cdd2), r.getX(), r.getBottom(), false);
    g.setGradientFill (pg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (juce::Colour (0xff7d838b));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    if (lit)
    {
        g.setColour (col::phosphor.withAlpha (0.9f));
        g.drawRoundedRectangle (r.expanded (1.5f), r.getHeight() * 0.5f + 1.5f, 1.6f);
    }
    g.setColour (col::labelInk);
    g.setFont (ui (r.getHeight() * 0.74f).withExtraKerningFactor (0.04f));
    g.drawText (text, r.translated (0.0f, 0.5f), juce::Justification::centred, false);
}

void drawEngravedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float h, bool lit)
{
    g.setFont (ui (h).withExtraKerningFactor (0.05f));
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.drawText (text, r.translated (0.0f, 1.0f), juce::Justification::centred, false);
    g.setColour (lit ? juce::Colour (0xff0e5a2a) : col::labelInk);
    g.drawText (text, r, juce::Justification::centred, false);
}

void drawJewel (juce::Graphics& g, juce::Point<float> c, float rad, bool on)
{
    auto r = juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (c);
    if (on)
    {
        juce::ColourGradient glow (juce::Colour (0x90ff2010), c.x, c.y, juce::Colour (0x00ff2010), c.x + rad * 2.6f, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (r.expanded (rad * 1.6f));
    }
    juce::ColourGradient body (on ? juce::Colour (0xffff7a5a) : juce::Colour (0xff6e1a14), c.x - rad * 0.3f, c.y - rad * 0.4f,
                               on ? juce::Colour (0xff9a0c05) : juce::Colour (0xff2a0705), c.x + rad, c.y + rad, true);
    g.setGradientFill (body);
    g.fillEllipse (r);
    // faceted jewel: radial cuts
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    for (int k = 0; k < 8; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / 8.0f;
        g.drawLine (c.x, c.y, c.x + std::cos (a) * rad, c.y + std::sin (a) * rad, 0.6f);
    }
    g.setColour (juce::Colours::white.withAlpha (on ? 0.85f : 0.4f));
    g.fillEllipse (juce::Rectangle<float> (rad * 0.55f, rad * 0.4f).withCentre ({ c.x - rad * 0.3f, c.y - rad * 0.42f }));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (r, 0.8f);
}
} // namespace cb::ui::skin
