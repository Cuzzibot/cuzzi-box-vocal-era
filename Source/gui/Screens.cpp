#include "Screens.h"
#include "RadioSkin.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"
#include "../Eras.h"
#include "../dsp/Tone.h"
#include <cstring>

namespace cb::ui
{
using namespace skin;

namespace
{
    juce::String keyReadout (VocalEraProcessor& proc)
    {
        static const char* shortScale[9] = { "MAJ", "MIN", "HMIN", "MAJ PENT", "MIN PENT", "DOR", "PHR", "CHROM", "CUSTOM" };
        const int k = juce::roundToInt (proc.apvts.getRawParameterValue (pid::tuneKey)->load());
        const int s = juce::jlimit (0, 8, juce::roundToInt (proc.apvts.getRawParameterValue (pid::tuneScale)->load()));
        return "KEY " + tuneKeyNames()[juce::jlimit (0, 11, k)] + " " + shortScale[s];
    }
}

//==============================================================================
void TabbedGlass::paintOverChildren (juce::Graphics& g)
{
    drawGlassOverlay (g, getLocalBounds().toFloat());
}

void TabbedGlass::paintHeader (juce::Graphics& g, int activeTab, VocalEraProcessor& proc)
{
    auto r = getLocalBounds().toFloat().reduced (12.0f, 8.0f);
    auto row = r.removeFromTop (16.0f);
    drawScreenTabs (g, row, activeTab, tabHits);

    const float bpm = proc.meters.bpm.load();
    const juce::String read = "BPM " + juce::String (juce::roundToInt (bpm)) + "    " + keyReadout (proc);
    g.setFont (ui (13.0f, false));
    g.setColour (col::amber.withAlpha (0.25f));
    g.drawText (read, row.translated (0.0f, 0.5f).expanded (1.0f, 0.0f), juce::Justification::centredRight, false);
    g.setColour (col::amber);
    g.drawText (read, row, juce::Justification::centredRight, false);

    g.setFont (ui (11.0f, false));
    g.setColour (col::phosphorDim.brighter (0.3f));
    g.drawText (getEra (proc.getCurrentEra()).name, row.withTrimmedLeft (250.0f).withTrimmedRight (130.0f),
                juce::Justification::centred, false);
}

bool TabbedGlass::handleTabClick (juce::Point<float> p)
{
    for (int i = 0; i < 5; ++i)
        if (tabHits[(size_t) i].expanded (2.0f).contains (p))
        {
            if (onTab) onTab (i);
            return true;
        }
    return false;
}

//==============================================================================
const std::array<EqScreen::Band, 8>& EqScreen::bands()
{
    static const std::array<Band, 8> b { {
        { "LOW CUT",  pid::hpf,      nullptr,       nullptr,  0.0f,  juce::Colour (0xfff0f4ee) },
        { "WARMTH",   pid::warmFreq, pid::warmth,   nullptr,  0.06f, juce::Colour (0xffffb347) },
        { "EQ 1",     pid::eq1Freq,  pid::eq1Gain,  nullptr,  1.0f,  juce::Colour (0xffff7f50) },
        { "EQ 2",     pid::eq2Freq,  pid::eq2Gain,  pid::eq2Q, 1.0f, juce::Colour (0xfffff27a) },
        { "EQ 3",     pid::eq3Freq,  pid::eq3Gain,  pid::eq3Q, 1.0f, juce::Colour (0xff5ee6ff) },
        { "PRESENCE", pid::presFreq, pid::presence, nullptr,  0.07f, juce::Colour (0xffff74d4) },
        { "EQ 4",     pid::eq4Freq,  pid::eq4Gain,  nullptr,  1.0f,  juce::Colour (0xffff4a3d) },
        { "AIR",      pid::airFreq,  pid::air,      nullptr,  0.09f, juce::Colour (0xff9fb8ff) },
    } };
    return b;
}

EqScreen::EqScreen (VocalEraProcessor& p) : proc (p)
{
    setOpaque (true);
    startTimerHz (30);
}

float EqScreen::param (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

void EqScreen::setParam (const char* id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (prm->getNormalisableRange().snapToLegalValue (value)));
}

juce::Rectangle<float> EqScreen::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
}

float EqScreen::xForFreq (float hz) const
{
    auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f);
}
float EqScreen::freqForX (float x) const
{
    auto a = plotArea();
    return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
}
float EqScreen::yForDb (float db) const
{
    auto a = plotArea();
    return a.getCentreY() - db / 18.0f * a.getHeight() * 0.5f;
}
float EqScreen::dbForY (float y) const
{
    auto a = plotArea();
    return (a.getCentreY() - y) / (a.getHeight() * 0.5f) * 18.0f;
}

float EqScreen::bandFreq (int b) const { return param (bands()[(size_t) b].freqId); }
float EqScreen::bandDb (int b) const
{
    const auto& bd = bands()[(size_t) b];
    if (bd.gainId == nullptr)
    {
        auto a = plotArea();
        const int col = juce::jlimit (0, (int) curve.size() - 1, (int) (xForFreq (bandFreq (b)) - a.getX()));
        return curve.empty() ? 0.0f : curve[(size_t) col];
    }
    return param (bd.gainId) * bd.dbPerUnit;
}

juce::Point<float> EqScreen::nodePos (int b) const
{
    auto a = plotArea();
    return { xForFreq (bandFreq (b)), juce::jlimit (a.getY() + 2.0f, a.getBottom() - 2.0f, yForDb (bandDb (b))) };
}

int EqScreen::nodeAt (juce::Point<float> p) const
{
    int best = -1;
    float bestD = 11.0f;
    for (int b = 0; b < 8; ++b)
    {
        const float d = nodePos (b).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void EqScreen::timerCallback()
{
    using namespace pid;
    const char* ids[] = { hpf, warmth, presence, air, warmFreq, presFreq, airFreq, eq1Freq, eq1Gain, eq2Freq, eq2Gain, eq2Q,
                          eq3Freq, eq3Gain, eq3Q, eq4Freq, eq4Gain, toneTilt, tuneKey, tuneScale };
    juce::uint32 hsh = (juce::uint32) proc.getCurrentEra() * 7919U + (juce::uint32) juce::roundToInt (proc.meters.bpm.load());
    for (auto* id : ids)
    {
        const float v = param (id);
        juce::uint32 bits;
        std::memcpy (&bits, &v, 4);
        hsh = hsh * 16777619U ^ bits;
    }
    auto a = plotArea();
    if (hsh == lastHash && (int) curve.size() == (int) a.getWidth() + 1) return;
    lastHash = hsh;

    cb::dsp::ToneParams t;
    t.hpfHz = param (hpf);
    t.warmth = param (warmth) * 0.01f; t.presence = param (presence) * 0.01f; t.air = param (air) * 0.01f;
    t.warmHz = param (warmFreq); t.presHz = param (presFreq); t.airHz = param (airFreq);
    t.eq1Hz = param (eq1Freq); t.eq1Db = param (eq1Gain);
    t.eq2Hz = param (eq2Freq); t.eq2Db = param (eq2Gain); t.eq2Q = param (eq2Q);
    t.eq3Hz = param (eq3Freq); t.eq3Db = param (eq3Gain); t.eq3Q = param (eq3Q);
    t.eq4Hz = param (eq4Freq); t.eq4Db = param (eq4Gain);
    t.tilt = param (toneTilt) * 0.01f;
    curve.resize ((size_t) a.getWidth() + 1);
    for (size_t i = 0; i < curve.size(); ++i)
        curve[i] = cb::dsp::Tone::responseDb (t, 48000.0, freqForX (a.getX() + (float) i));
    repaint();
}

void EqScreen::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGlass (g, r);
    auto a = plotArea();

    // grid
    int gi = 0;
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const bool decade = gi == 1 || gi == 4 || gi == 7;
        ++gi;
        g.setColour (col::phosphorLow.withAlpha (decade ? 1.0f : 0.6f));
        g.fillRect (xForFreq (f), a.getY(), 1.0f, a.getHeight());
    }
    for (float db : { -12.0f, -6.0f, 6.0f, 12.0f })
    {
        g.setColour (col::phosphorLow.withAlpha (0.7f));
        g.fillRect (a.getX(), yForDb (db), a.getWidth(), 1.0f);
    }
    g.setColour (col::phosphorDim.withAlpha (0.8f));
    g.fillRect (a.getX(), yForDb (0.0f), a.getWidth(), 1.0f);

    // freq labels
    g.setFont (ui (10.0f, false));
    g.setColour (col::phosphor.withAlpha (0.75f));
    const std::pair<float, const char*> labels[] = { { 20.0f, "20" }, { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" },
        { 500.0f, "500" }, { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" }, { 20000.0f, "20k" } };
    for (auto& [f, s] : labels)
        g.drawText (s, juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ juce::jlimit (a.getX() + 8.0f, a.getRight() - 8.0f, xForFreq (f)), a.getBottom() + 9.0f }),
                    juce::Justification::centred, false);

    // response curve: hatched glow fill + bright trace
    if (! curve.empty())
    {
        juce::Path line, fill;
        for (size_t i = 0; i < curve.size(); ++i)
        {
            const float x = a.getX() + (float) i;
            const float y = juce::jlimit (a.getY(), a.getBottom(), yForDb (curve[i]));
            if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); }
            else { line.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (a.getRight(), a.getBottom());
        fill.closeSubPath();
        juce::ColourGradient fg (col::phosphor.withAlpha (0.38f), 0.0f, yForDb (8.0f), col::phosphor.withAlpha (0.03f), 0.0f, a.getBottom(), false);
        g.setGradientFill (fg);
        g.fillPath (fill);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (fill);
            g.setColour (col::phosphor.withAlpha (0.16f));
            for (float x = a.getX(); x < a.getRight(); x += 3.0f) g.fillRect (x, a.getY(), 1.0f, a.getHeight());
        }
        g.setColour (col::phosphor.withAlpha (0.18f));
        g.strokePath (line, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::phosphor.withAlpha (0.35f));
        g.strokePath (line, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colour (0xffe6ffe9));
        g.strokePath (line, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // nodes
    for (int b = 0; b < 8; ++b)
    {
        const auto& bd = bands()[(size_t) b];
        const auto p = nodePos (b);
        const bool sel = b == selected, hov = b == hover || b == dragging;
        g.setColour (bd.colour.withAlpha (sel ? 0.55f : 0.22f));
        g.fillRect (p.x - 0.5f, p.y, 1.0f, a.getBottom() - p.y);
        juce::ColourGradient glow (bd.colour.withAlpha (0.55f), p.x, p.y, bd.colour.withAlpha (0.0f), p.x + 11.0f, p.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (22.0f, 22.0f).withCentre (p));
        const float rad = sel || hov ? 5.5f : 4.5f;
        g.setColour (bd.colour);
        g.fillEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (p));
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (rad * 0.8f, rad * 0.8f).withCentre (p.translated (-rad * 0.3f, -rad * 0.3f)));
        if (sel)
        {
            g.setColour (bd.colour);
            g.drawEllipse (juce::Rectangle<float> (rad * 2.0f + 6.0f, rad * 2.0f + 6.0f).withCentre (p), 1.2f);
        }
    }

    paintHeader (g, 1, proc);

    // readout for the selected / hovered band
    const int show = dragging >= 0 ? dragging : (hover >= 0 ? hover : selected);
    if (show >= 0)
    {
        const auto& bd = bands()[(size_t) show];
        const float f = bandFreq (show);
        juce::String s = juce::String (bd.name) + "   " + (f >= 1000.0f ? juce::String (f / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz");
        if (bd.gainId != nullptr) s << "   " << (bandDb (show) >= 0 ? "+" : "") << juce::String (bandDb (show), 1) << " dB";
        if (bd.qId != nullptr) s << "   Q " << juce::String (param (bd.qId), 2);
        g.setFont (ui (11.5f));
        auto box = juce::Rectangle<float> (a.getX() + 4.0f, a.getY() + 2.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), s) + 14.0f, 17.0f);
        g.setColour (juce::Colour (0xd0020604));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (bd.colour.withAlpha (0.8f));
        g.drawRoundedRectangle (box, 3.0f, 1.0f);
        g.drawText (s, box, juce::Justification::centred, false);
    }
}

void EqScreen::mouseMove (const juce::MouseEvent& e)
{
    const int h = nodeAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void EqScreen::mouseDown (const juce::MouseEvent& e)
{
    if (handleTabClick (e.position)) return;
    dragging = nodeAt (e.position);
    if (dragging >= 0)
    {
        selected = dragging;
        const auto& bd = bands()[(size_t) dragging];
        if (auto* p = proc.apvts.getParameter (bd.freqId)) p->beginChangeGesture();
        if (bd.gainId != nullptr) if (auto* p = proc.apvts.getParameter (bd.gainId)) p->beginChangeGesture();
        if (onTick) onTick();
    }
    else selected = -1;
    repaint();
}

void EqScreen::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& bd = bands()[(size_t) dragging];
    const float fine = e.mods.isShiftDown() ? 0.25f : 1.0f;
    auto pos = e.position;
    if (fine < 1.0f) pos = e.mouseDownPosition + (e.position - e.mouseDownPosition) * fine;
    setParam (bd.freqId, freqForX (pos.x));
    if (bd.gainId != nullptr)
        setParam (bd.gainId, juce::jlimit (-18.0f, 18.0f, dbForY (pos.y)) / bd.dbPerUnit);
    lastHash = 0;
    timerCallback();
}

void EqScreen::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        const auto& bd = bands()[(size_t) dragging];
        if (auto* p = proc.apvts.getParameter (bd.freqId)) p->endChangeGesture();
        if (bd.gainId != nullptr) if (auto* p = proc.apvts.getParameter (bd.gainId)) p->endChangeGesture();
    }
    dragging = -1;
    repaint();
}

void EqScreen::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = nodeAt (e.position);
    if (b < 0) return;
    const auto& bd = bands()[(size_t) b];
    if (bd.gainId != nullptr)
        if (auto* p = proc.apvts.getParameter (bd.gainId))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
            p->endChangeGesture();
        }
}

void EqScreen::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int b = nodeAt (e.position) >= 0 ? nodeAt (e.position) : selected;
    if (b < 0 || bands()[(size_t) b].qId == nullptr) return;
    const char* id = bands()[(size_t) b].qId;
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        setParam (id, param (id) * std::pow (1.15f, w.deltaY * 4.0f));
        p->endChangeGesture();
    }
}

//==============================================================================
MeterScreen::MeterScreen (VocalEraProcessor& p) : proc (p)
{
    setOpaque (true);
    mono.setClickingTogglesState (true);
    mono.setTooltip ("MONO: listen to the output summed to mono (phone / club check). Not saved, does not affect the mix.");
    mono.onClick = [this] { proc.setMonoCheck (mono.getToggleState()); };
    lowCpu.setClickingTogglesState (true);
    lowCpu.setTooltip ("LOW CPU: turns off HARMONY and the resonance tamer and lightens the reverb modulation. Same latency.");
    lowAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::lowCpu, lowCpu);
    addAndMakeVisible (mono);
    addAndMakeVisible (lowCpu);
    needle = (float) proc.getCurrentEra();
    startTimerHz (30);
}

MeterScreen::~MeterScreen() = default;

void MeterScreen::resized()
{
    auto r = getLocalBounds().reduced (16, 6);
    auto row = r.removeFromBottom (12 + 22).removeFromTop (18);
    mono.setBounds (row.removeFromLeft (50));
    row.removeFromLeft (6);
    lowCpu.setBounds (row.removeFromLeft (66));
}

void MeterScreen::mouseDown (const juce::MouseEvent& e)
{
    if (handleTabClick (e.position)) return;
    if (clipHit.contains (e.position)) { proc.meters.inClip.store (false); proc.meters.outClip.store (false); repaint(); }
}

void MeterScreen::timerCallback()
{
    if (! isShowing()) return;
    mono.setToggleState (proc.getMonoCheck(), juce::dontSendNotification);
    cpu += (proc.meters.cpuLoad.load() - cpu) * 0.2f;
    corr = proc.meters.correlation.load();
    monoLoss = proc.meters.monoLossDb.load();
    auto decay = [] (float cur, float fresh, float fall) { return fresh > cur ? fresh : cur - fall; };
    auto& m = proc.meters;
    inDb = juce::jmax (-60.0f, decay (inDb, juce::Decibels::gainToDecibels (m.inPeak.exchange (0.0f), -60.0f), 1.5f));
    outDb = juce::jmax (-60.0f, decay (outDb, juce::Decibels::gainToDecibels (m.outPeak.exchange (0.0f), -60.0f), 1.5f));
    grDb = juce::jmax (0.0f, decay (grDb, m.compGrDb.exchange (0.0f), 0.6f));
    dsDb = juce::jmax (0.0f, decay (dsDb, m.deessGrDb.exchange (0.0f), 0.6f));
    resDb = juce::jmax (0.0f, decay (resDb, m.resCutDb.exchange (0.0f), 0.6f));
    rideDb += (m.rideDb.load() - rideDb) * 0.3f;
    const float target = (float) proc.getCurrentEra();
    needle += (target - needle) * 0.18f;
    repaint();
}

void MeterScreen::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGlass (g, r);
    paintHeader (g, 2, proc);
    auto inner = r.reduced (16.0f, 8.0f).withTrimmedTop (24.0f);

    // era scale with needle
    auto scale = inner.removeFromTop (40.0f);
    const int n = getNumEras();
    const float x0 = scale.getX() + 34.0f, x1 = scale.getRight() - 34.0f;
    auto ex = [&] (float e) { return x0 + (x1 - x0) * e / (float) (n - 1); };
    g.setColour (col::phosphorDim);
    g.fillRect (x0 - 20.0f, scale.getBottom() - 6.0f, x1 - x0 + 40.0f, 1.0f);
    for (int t = 0; t <= (n - 1) * 8; ++t)
    {
        const bool major = t % 8 == 0, mid = t % 4 == 0;
        g.setColour (major ? col::phosphor : col::phosphorDim);
        g.fillRect (ex ((float) t / 8.0f) - 0.5f, scale.getBottom() - (major ? 16.0f : (mid ? 11.0f : 8.0f)), major ? 1.5f : 1.0f, major ? 10.0f : (mid ? 5.0f : 2.0f));
    }
    g.setFont (ui (12.5f));
    for (int e = 0; e < n; ++e)
    {
        g.setColour (e == proc.getCurrentEra() ? col::amber : col::phosphor.withAlpha (0.7f));
        g.drawText (getEra (e).dialLabel, juce::Rectangle<float> (60.0f, 14.0f).withCentre ({ ex ((float) e), scale.getY() + 7.0f }), juce::Justification::centred, false);
    }
    const float nx = ex (needle);
    g.setColour (col::red.withAlpha (0.35f));
    g.fillRect (nx - 2.5f, scale.getY() + 14.0f, 5.0f, scale.getHeight() - 14.0f);
    g.setColour (col::red);
    g.fillRect (nx - 1.0f, scale.getY() + 14.0f, 2.0f, scale.getHeight() - 14.0f);

    // meters
    inner.removeFromTop (8.0f);
    auto bar = [&] (juce::Rectangle<float> row, const juce::String& name, float norm, const juce::String& val, juce::Colour c)
    {
        g.setFont (ui (10.5f));
        g.setColour (col::phosphor.withAlpha (0.8f));
        g.drawText (name, row.removeFromLeft (40.0f), juce::Justification::centredLeft, false);
        g.drawText (val, row.removeFromRight (52.0f), juce::Justification::centredRight, false);
        auto b = row.reduced (4.0f, 3.0f);
        g.setColour (col::phosphorLow);
        g.fillRect (b);
        const int segs = 28;
        const float sw = b.getWidth() / (float) segs;
        for (int s = 0; s < segs; ++s)
            if ((float) s / (float) segs < norm)
            {
                g.setColour (s > segs - 4 ? col::red : (s > segs - 9 ? col::amber : c));
                g.fillRect (b.getX() + (float) s * sw + 0.5f, b.getY(), sw - 1.5f, b.getHeight());
            }
    };
    const float rowH = 15.0f;
    auto left = inner.removeFromLeft (inner.getWidth() * 0.5f - 6.0f);
    inner.removeFromLeft (12.0f);
    auto dbs = [] (float d) { return d <= -59.0f ? juce::String ("-inf") : juce::String (d, 1); };
    const bool ic = proc.meters.inClip.load(), oc = proc.meters.outClip.load();
    clipHit = left.withHeight (rowH * 2.0f);
    bar (left.removeFromTop (rowH), "IN", (inDb + 60.0f) / 60.0f, ic ? juce::String ("CLIP") : dbs (inDb), col::phosphor);
    bar (left.removeFromTop (rowH), "OUT", (outDb + 60.0f) / 60.0f, oc ? juce::String ("CLIP") : dbs (outDb), col::phosphor);
    bar (left.removeFromTop (rowH), "RIDE", 0.5f + rideDb / 24.0f, (rideDb >= 0 ? "+" : "") + juce::String (rideDb, 1), col::cyan);
    bar (inner.removeFromTop (rowH), "GR", grDb / 24.0f, juce::String (grDb, 1), col::amber);
    bar (inner.removeFromTop (rowH), "TAME", dsDb / 18.0f, juce::String (dsDb, 1), col::amber);
    bar (inner.removeFromTop (rowH), "RES", resDb / 12.0f, juce::String (resDb, 1), col::amber);

    // MONO / LOW CPU row: correlation, mono-sum level change, CPU
    {
        auto row = getLocalBounds().toFloat().reduced (16.0f, 6.0f).removeFromBottom (34.0f).removeFromTop (18.0f);
        const float cr = proc.meters.correlation.load(), ml = proc.meters.monoLossDb.load();
        const float cl = cpu > 0.0f ? cpu : proc.meters.cpuLoad.load();
        row.removeFromLeft (128.0f);
        g.setFont (ui (10.5f));
        const bool phaseRisk = cr < 0.3f || ml < -3.0f;
        g.setColour (phaseRisk ? col::amber : col::phosphor.withAlpha (0.8f));
        g.drawText ("CORR " + juce::String (cr, 2) + "   MONO " + (ml >= 0.0f ? "+" : "") + juce::String (ml, 1) + " dB"
                        + (phaseRisk ? "  CHECK WIDTH" : "  MONO SAFE"),
                    row.removeFromLeft (190.0f), juce::Justification::centredLeft, false);
        g.setColour (cl > 0.5f ? col::amber : col::phosphor.withAlpha (0.8f));
        g.drawText ("CPU " + juce::String (cl * 100.0f, 1) + " %", row, juce::Justification::centredRight, false);
    }

    g.setFont (ui (10.5f, false));
    g.setColour (col::phosphor.withAlpha (0.65f));
    g.drawText ("ECHO " + juce::String (juce::roundToInt (proc.meters.echoMs.load())) + " ms"
                    + (proc.meters.hostHasTempo.load() ? "   HOST TEMPO" : "   NO HOST TEMPO"),
                getLocalBounds().toFloat().reduced (16.0f, 6.0f).removeFromBottom (12.0f), juce::Justification::centredLeft, false);
}

//==============================================================================
BootScreen::BootScreen() { setOpaque (true); }

void BootScreen::start()
{
    startMs = juce::Time::getMillisecondCounterHiRes();
    setAlpha (1.0f);
    setVisible (true);
    startTimerHz (60);
}

void BootScreen::finish()
{
    stopTimer();
    setVisible (false);
    if (onFinished) onFinished();
}

void BootScreen::timerCallback()
{
    const double t = (juce::Time::getMillisecondCounterHiRes() - startMs) / 1000.0;
    if (t >= kLength) { finish(); return; }
    repaint();
}

void BootScreen::paint (juce::Graphics& g)
{
    const double t = frozen >= 0.0 ? frozen : (juce::Time::getMillisecondCounterHiRes() - startMs) / 1000.0;
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff010302));
    g.fillRoundedRectangle (r, 4.0f);
    if (t < 0.12) return;

    // phosphor warm-up flicker, then steady
    float bright = t < 0.45 ? (float) (0.35 + 0.35 * std::sin (t * 90.0) * std::sin (t * 37.0) + (t - 0.12) * 1.2) : 1.0f;
    const float out = t > kLength - 0.35 ? (float) ((kLength - t) / 0.35) : 1.0f;
    bright = juce::jlimit (0.0f, 1.0f, bright) * juce::jlimit (0.0f, 1.0f, out);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.setOpacity (bright);
        drawGlass (g, r);
    }

    // logo
    const float logoIn = juce::jlimit (0.0f, 1.0f, (float) ((t - 0.3) / 0.6));
    const auto logoArea = r.withTrimmedBottom (r.getHeight() * 0.38f).withTrimmedTop (8.0f);
    g.setFont (script (54.0f));
    for (int k = 3; k >= 1; --k)
    {
        g.setColour (col::phosphor.withAlpha (0.10f * logoIn * bright));
        g.drawText ("Cuzzi Box", logoArea.translated (0.0f, 0.0f).expanded ((float) k * 1.5f, 0.0f), juce::Justification::centred, false);
    }
    g.setColour (juce::Colour (0xffd9ffe0).withAlpha (logoIn * bright));
    g.drawText ("Cuzzi Box", logoArea, juce::Justification::centred, false);

    // VOCAL ERA types on letter by letter
    const juce::String sub = "V O C A L   E R A";
    const int shown = juce::jlimit (0, sub.length(), (int) ((t - 0.75) * 30.0));
    g.setFont (ui (13.0f));
    g.setColour (col::amber.withAlpha (bright));
    g.drawText (sub.substring (0, shown), r.withTop (logoArea.getBottom() - 6.0f).withHeight (16.0f), juce::Justification::centred, false);

    // progress + status
    if (t > 1.1)
    {
        const float p = juce::jlimit (0.0f, 1.0f, (float) ((t - 1.1) / 0.9));
        auto bar = juce::Rectangle<float> (r.getCentreX() - 120.0f, r.getBottom() - 34.0f, 240.0f, 6.0f);
        g.setColour (col::phosphorLow.withAlpha (bright));
        g.fillRect (bar);
        g.setColour (col::phosphor.withAlpha (bright));
        g.fillRect (bar.withWidth (bar.getWidth() * p));
        static const char* steps[] = { "WARMING UP...", "MIC MODELS  6", "VOCAL CHAIN  OK", "READY" };
        const int st = juce::jlimit (0, 3, (int) (p * 4.0f));
        g.setFont (ui (10.5f, false));
        g.setColour (col::phosphor.withAlpha (0.85f * bright));
        g.drawText (steps[st], bar.translated (0.0f, 9.0f).withHeight (13.0f).expanded (60.0f, 0.0f), juce::Justification::centred, false);
    }
}

void BootScreen::paintOverChildren (juce::Graphics& g)
{
    drawGlassOverlay (g, getLocalBounds().toFloat());
}

//==============================================================================
void ScreenToast::show (const juce::String& text)
{
    message = text;
    shownAt = juce::Time::getMillisecondCounterHiRes();
    setVisible (true);
    toFront (false);
    startTimerHz (30);
    repaint();
}

void ScreenToast::timerCallback()
{
    if (juce::Time::getMillisecondCounterHiRes() - shownAt > 1600.0) { stopTimer(); setVisible (false); }
    repaint();
}

void ScreenToast::paint (juce::Graphics& g)
{
    const double age = juce::Time::getMillisecondCounterHiRes() - shownAt;
    const float a = age > 1200.0 ? (float) juce::jmax (0.0, 1.0 - (age - 1200.0) / 400.0) : 1.0f;
    g.setFont (ui (15.0f));
    const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), message) + 28.0f;
    auto box = juce::Rectangle<float> (w, 26.0f).withCentre (getLocalBounds().toFloat().getCentre());
    g.setColour (juce::Colour (0xf0020604).withMultipliedAlpha (a));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (col::phosphor.withAlpha (0.85f * a));
    g.drawRoundedRectangle (box, 4.0f, 1.2f);
    g.setColour (col::amber.withAlpha (a));
    g.drawText (message, box, juce::Justification::centred, false);
}
} // namespace cb::ui

//==============================================================================
namespace cb::ui
{
using namespace skin;

PresetScreen::PresetScreen (VocalEraProcessor& p) : proc (p)
{
    setOpaque (true);
    for (auto* l : { &catList, &presetList })
    {
        l->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::ListBox::outlineColourId, col::phosphorDim.withAlpha (0.5f));
        l->setOutlineThickness (1);
        l->setRowHeight (14);
        l->getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, col::phosphorDim);
        l->getVerticalScrollBar().setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);
        l->getVerticalScrollBar().setAutoHide (true);
        addAndMakeVisible (*l);
    }
    catList.setModel (&catModel);
    presetList.setModel (this);
    loadB.setTooltip ("Load the selected preset (or double-click it)");
    saveB.setTooltip ("Save the current sound as your own preset (pick a name and a category)");
    delB.setTooltip ("Delete the selected user preset (factory presets can't be deleted)");
    folderB.setTooltip ("Show your presets folder");
    loadB.onClick = [this] { loadSelected(); };
    saveB.onClick = [this] { save(); };
    delB.onClick = [this]
    {
        const int r = presetList.getSelectedRow();
        if (r < 0 || r >= (int) shown.size()) return;
        const auto& e = proc.getPresets().entries()[(size_t) shown[(size_t) r]];
        if (e.factory) { if (onToast) onToast ("FACTORY PRESETS STAY"); return; }
        const auto name = e.name;
        auto opts = juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle ("Delete preset")
                        .withMessage ("Delete \"" + name + "\"?").withButton ("Delete", 1).withButton ("Cancel", 0).withAssociatedComponent (this);
        juce::AlertWindow::showAsync (opts, [safe = juce::Component::SafePointer<PresetScreen> (this), idx = shown[(size_t) r], name] (int res)
        {
            if (res != 1 || safe == nullptr) return;
            safe->proc.getPresets().deleteUser (idx);
            safe->refresh();
            if (safe->onToast) safe->onToast ("DELETED  " + name.toUpperCase());
        });
    };
    folderB.onClick = [] { auto d = cb::PresetManager::userFolder(); d.createDirectory(); d.startAsProcess(); };
    for (auto* b : { &loadB, &saveB, &delB, &folderB }) addAndMakeVisible (*b);
    refresh();
}

PresetScreen::~PresetScreen() { presetList.setModel (nullptr); catList.setModel (nullptr); }

void PresetScreen::visibilityChanged()
{
    if (isVisible()) { proc.getPresets().rescan(); refresh(); startTimerHz (6); }
    else stopTimer();
}

void PresetScreen::timerCallback() { repaint (getLocalBounds().removeFromBottom (24)); }

void PresetScreen::refresh()
{
    auto& pm = proc.getPresets();
    cats = pm.categories();
    int c = cats.indexOf (pm.currentCategory());
    if (c < 0) c = juce::jmax (0, catList.getSelectedRow());
    catList.updateContent();
    catList.selectRow (c, true, true);
    selectCategory (c);
}

void PresetScreen::selectCategory (int row)
{
    shown.clear();
    const auto& es = proc.getPresets().entries();
    const auto cat = cats[row];
    for (int i = 0; i < (int) es.size(); ++i)
        if (es[(size_t) i].category == cat) shown.push_back (i);
    presetList.updateContent();
    presetList.deselectAllRows();
    for (int r = 0; r < (int) shown.size(); ++r)
        if (shown[(size_t) r] == proc.getPresets().currentIndex()) presetList.selectRow (r, true, true);
    presetList.repaint();
}

void PresetScreen::loadSelected()
{
    const int r = presetList.getSelectedRow();
    if (r < 0 || r >= (int) shown.size()) return;
    proc.getPresets().load (shown[(size_t) r]);
    proc.triggerUiSound (cb::dsp::UiSounds::Clunk);
    if (onToast) onToast ("PRESET:  " + proc.getPresets().currentName().toUpperCase());
    presetList.repaint();
}

void PresetScreen::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    presetList.selectRow (row);
    loadSelected();
}

void PresetScreen::save()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your sound. Presets are plain files in Documents/Cuzzi Box/Vocal Era Presets.",
                                     juce::MessageBoxIconType::NoIcon, this);
    auto cur = proc.getPresets().currentName();
    w->addTextEditor ("name", cur.isNotEmpty() ? cur + " (mine)" : juce::String ("My Vocal"), "Name");
    w->addTextEditor ("cat", "User", "Category");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetScreen> (this), w] (int res)
    {
        if (res == 1 && safe != nullptr)
        {
            const auto r = safe->proc.getPresets().saveUser (w->getTextEditorContents ("name"), w->getTextEditorContents ("cat"));
            safe->refresh();
            if (safe->onToast) safe->onToast (r.wasOk() ? "SAVED  " + safe->proc.getPresets().currentName().toUpperCase() : r.getErrorMessage().toUpperCase());
        }
    }), true);
}

void PresetScreen::CatModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (selected) { g.setColour (col::phosphor.withAlpha (0.2f)); g.fillRect (0, 0, w, h); }
    g.setFont (ui (10.5f));
    g.setColour (selected ? col::phosphor : col::phosphor.withAlpha (0.65f));
    g.drawText (o.cats[row].toUpperCase(), 6, 0, w - 8, h, juce::Justification::centredLeft, true);
}

void PresetScreen::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) shown.size()) return;
    const auto& e = proc.getPresets().entries()[(size_t) shown[(size_t) row]];
    const bool isCurrent = shown[(size_t) row] == proc.getPresets().currentIndex();
    if (selected) { g.setColour (col::phosphor.withAlpha (0.2f)); g.fillRect (0, 0, w, h); }
    g.setFont (ui (10.5f));
    g.setColour (isCurrent ? col::amber : (selected ? col::phosphor : col::phosphor.withAlpha (0.75f)));
    g.drawText (e.name.toUpperCase(), 6, 0, w - 50, h, juce::Justification::centredLeft, true);
    g.setColour (col::phosphorDim);
    g.drawText (e.factory ? "FACTORY" : "USER", w - 50, 0, 46, h, juce::Justification::centredRight, false);
}

void PresetScreen::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    r.removeFromTop (22);
    auto bottom = r.removeFromBottom (18);
    r.removeFromBottom (4);
    catList.setBounds (r.removeFromLeft (120));
    r.removeFromLeft (6);
    presetList.setBounds (r);
    for (auto* b : { &folderB, &delB, &saveB, &loadB })
    {
        b->setBounds (bottom.removeFromRight (b == &delB || b == &folderB ? 56 : 46));
        bottom.removeFromRight (4);
    }
}

void PresetScreen::paint (juce::Graphics& g)
{
    drawGlass (g, getLocalBounds().toFloat());
    paintHeader (g, 4, proc);
    auto& pm = proc.getPresets();
    auto bottom = getLocalBounds().toFloat().reduced (12.0f, 8.0f).removeFromBottom (18.0f);
    g.setFont (ui (11.0f));
    g.setColour (col::amber);
    const auto name = pm.currentName().isNotEmpty() ? pm.currentName().toUpperCase() : juce::String ("CUSTOM");
    g.drawText (name + (pm.isModified() ? " *" : "") + "   " + juce::String (pm.getActiveSlot() == 0 ? "A" : "B"),
                bottom.withTrimmedRight (230.0f), juce::Justification::centredLeft, true);
}
} // namespace cb::ui
