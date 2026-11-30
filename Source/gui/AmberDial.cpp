#include "AmberDial.h"
#include "CuzziLookAndFeel.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"
#include "../Eras.h"

namespace cb::ui
{
using namespace colours;

AmberDial::AmberDial (VocalEraProcessor& p) : proc (p)
{
    setOpaque (false);
    needle = (float) proc.getCurrentEra();
    startTimerHz (30);
}

void AmberDial::timerCallback()
{
    auto decay = [] (float current, float fresh, float fall) { return fresh > current ? fresh : current - fall; };
    auto& m = proc.meters;
    const float inPk = juce::Decibels::gainToDecibels (m.inPeak.exchange (0.0f), -60.0f);
    const float outPk = juce::Decibels::gainToDecibels (m.outPeak.exchange (0.0f), -60.0f);
    inDb = juce::jmax (-60.0f, decay (inDb, inPk, 1.5f));
    outDb = juce::jmax (-60.0f, decay (outDb, outPk, 1.5f));
    grDb = juce::jmax (0.0f, decay (grDb, m.compGrDb.exchange (0.0f), 0.6f));
    dsDb = juce::jmax (0.0f, decay (dsDb, m.deessGrDb.exchange (0.0f), 0.6f));
    resDb = juce::jmax (0.0f, decay (resDb, m.resCutDb.exchange (0.0f), 0.6f));
    bpm = m.bpm.load();
    echoMs = m.echoMs.load();
    hostTempo = m.hostHasTempo.load();

    const float target = (float) proc.getCurrentEra();
    needle += (target - needle) * 0.18f;
    if (std::abs (target - needle) < 0.002f) needle = target;
    repaint();
}

void AmberDial::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawChromeBezel (g, r, 10.0f, 5.0f);
    auto glass = r.reduced (7.0f);

    // backlit glass
    {
        juce::ColourGradient bg (juce::Colour (0xff2a1a08), glass.getCentreX(), glass.getCentreY(),
                                 juce::Colour (0xff0d0905), glass.getX(), glass.getY(), true);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (glass, 6.0f);
        juce::ColourGradient glow (amber.withAlpha (0.32f), glass.getCentreX(), glass.getCentreY() + glass.getHeight() * 0.1f,
                                   amber.withAlpha (0.0f), glass.getCentreX(), glass.getY() - glass.getHeight() * 0.3f, true);
        g.setGradientFill (glow);
        g.fillRoundedRectangle (glass, 6.0f);
    }

    auto inner = glass.reduced (14.0f, 8.0f);
    const auto amberText = amber.brighter (0.15f);

    // ---- era scale -----------------------------------------------------------
    auto scale = inner.removeFromTop (34.0f);
    const int numEras = getNumEras();
    const float x0 = scale.getX() + 30.0f, x1 = scale.getRight() - 30.0f;
    auto eraX = [&] (float e) { return x0 + (x1 - x0) * e / (float) (numEras - 1); };
    g.setColour (amberDim);
    g.fillRect (x0 - 18.0f, scale.getBottom() - 6.0f, (x1 - x0) + 36.0f, 1.0f);
    for (int t = 0; t <= (numEras - 1) * 8; ++t)
    {
        const float x = eraX ((float) t / 8.0f);
        const bool major = t % 8 == 0;
        const bool mid = t % 4 == 0;
        g.setColour (major ? amberText : amberDim);
        g.fillRect (x - 0.5f, scale.getBottom() - (major ? 16.0f : (mid ? 11.0f : 8.0f)), major ? 1.5f : 1.0f, major ? 10.0f : (mid ? 5.0f : 2.0f));
    }
    g.setFont (font (13.0f));
    for (int e = 0; e < numEras; ++e)
    {
        const bool active = e == proc.getCurrentEra();
        g.setColour (active ? amberText : amberText.withAlpha (0.55f));
        g.drawText (getEra (e).dialLabel, juce::Rectangle<float> (60.0f, 14.0f).withCentre ({ eraX ((float) e), scale.getY() + 7.0f }),
                    juce::Justification::centred, false);
    }

    // ---- readouts --------------------------------------------------------------
    inner.removeFromTop (6.0f);
    auto readRow = inner.removeFromTop (26.0f);
    {
        const auto& era = getEra (proc.getCurrentEra());
        auto left = readRow.removeFromLeft (readRow.getWidth() * 0.28f);
        auto right = readRow.removeFromRight (left.getWidth());
        g.setColour (amberText);
        g.setFont (font (18.0f));
        g.drawFittedText (era.name, readRow.toNearestInt(), juce::Justification::centred, 1, 0.6f);

        g.setFont (font (12.0f));
        g.setColour (amberText.withAlpha (0.65f));
        g.drawText ("BPM", left.removeFromLeft (30.0f), juce::Justification::centredLeft, false);
        g.setColour (amberText);
        g.setFont (font (16.0f));
        g.drawText (juce::String (bpm, 1) + (hostTempo ? "" : "*"), left, juce::Justification::centredLeft, false);

        // KEY: reserved for the phase-2 pitch module
        g.setFont (font (12.0f));
        g.setColour (amberText.withAlpha (0.65f));
        g.drawText ("KEY", right.removeFromLeft (30.0f), juce::Justification::centredLeft, false);
        g.setFont (font (16.0f));
        g.setColour (amberText.withAlpha (0.45f));
        g.drawText ("-- --", right, juce::Justification::centredLeft, false);
    }

    // ---- meters ----------------------------------------------------------------
    inner.removeFromTop (6.0f);
    auto meterArea = inner;
    auto drawMeter = [&] (juce::Rectangle<float> row, const juce::String& label, float norm, bool reverse)
    {
        g.setFont (font (11.0f));
        g.setColour (amberText.withAlpha (0.7f));
        g.drawText (label, row.removeFromLeft (30.0f), juce::Justification::centredLeft, false);
        const int segs = 28;
        const float sw = row.getWidth() / (float) segs;
        for (int s = 0; s < segs; ++s)
        {
            const float f = (float) (s + 1) / (float) segs;
            const bool lit = reverse ? (f <= norm) : (f <= norm);
            auto seg = juce::Rectangle<float> (row.getX() + sw * (float) s, row.getY() + 2.0f, sw - 2.0f, row.getHeight() - 4.0f);
            juce::Colour col = amberText;
            if (! reverse && f > 0.86f) col = juce::Colour (0xffff5a2a);
            g.setColour (lit ? col : amberDim.withAlpha (0.35f));
            g.fillRoundedRectangle (seg, 1.0f);
        }
    };

    const float rowH = juce::jmin (13.0f, meterArea.getHeight() / 3.0f);
    auto leftCol = meterArea.removeFromLeft (meterArea.getWidth() * 0.5f).reduced (0.0f, 0.0f);
    auto rightCol = meterArea.withTrimmedLeft (14.0f);
    auto dbNorm = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 51.0f); };
    drawMeter (leftCol.removeFromTop (rowH), "IN", dbNorm (inDb), false);
    leftCol.removeFromTop (3.0f);
    drawMeter (leftCol.removeFromTop (rowH), "OUT", dbNorm (outDb), false);
    leftCol.removeFromTop (3.0f);
    {
        g.setFont (font (11.0f));
        g.setColour (amberText.withAlpha (0.7f));
        const int noteIdx = juce::roundToInt (proc.apvts.getRawParameterValue (pid::echoNote)->load());
        const bool sync = proc.apvts.getRawParameterValue (pid::echoSync)->load() > 0.5f;
        g.drawText ("ECHO  " + (sync ? echoNoteNames()[noteIdx] + "  " : juce::String()) + juce::String (juce::roundToInt (echoMs)) + " ms",
                    leftCol.removeFromTop (rowH), juce::Justification::centredLeft, false);
    }
    drawMeter (rightCol.removeFromTop (rowH), "GR", juce::jlimit (0.0f, 1.0f, grDb / 20.0f), true);
    rightCol.removeFromTop (3.0f);
    drawMeter (rightCol.removeFromTop (rowH), "S", juce::jlimit (0.0f, 1.0f, dsDb / 15.0f), true);
    rightCol.removeFromTop (3.0f);
    drawMeter (rightCol.removeFromTop (rowH), "RES", juce::jlimit (0.0f, 1.0f, resDb / 12.0f), true);

    // ---- needle --------------------------------------------------------------
    {
        const float nx = eraX (needle);
        auto nr = juce::Rectangle<float> (3.0f, glass.getHeight() - 10.0f).withCentre ({ nx, glass.getCentreY() });
        nr = nr.withY (scale.getY() + 15.0f).withHeight (scale.getHeight() - 9.0f);
        g.setColour (juce::Colour (0x66ff3b1a));
        g.fillRoundedRectangle (nr.expanded (2.0f, 0.0f), 2.0f);
        g.setColour (juce::Colour (0xffff4a20));
        g.fillRoundedRectangle (nr, 1.5f);
    }

    // glass reflection
    {
        juce::Path refl;
        refl.addRoundedRectangle (glass.withHeight (glass.getHeight() * 0.42f).reduced (2.0f), 5.0f);
        juce::ColourGradient rg (juce::Colours::white.withAlpha (0.12f), glass.getX(), glass.getY(),
                                 juce::Colours::white.withAlpha (0.0f), glass.getX(), glass.getY() + glass.getHeight() * 0.42f, false);
        g.setGradientFill (rg);
        g.fillPath (refl);
    }
}
} // namespace cb::ui
