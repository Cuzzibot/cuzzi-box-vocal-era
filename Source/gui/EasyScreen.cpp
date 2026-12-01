#include "EasyScreen.h"
#include "RadioSkin.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"
#include "../Presets.h"

namespace cb::ui
{
using namespace skin;

//==============================================================================
void VfdBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
    const float v = (float) valueToProportionOfLength (getValue()); // 0..1
    constexpr int segs = 16;
    const float sh = r.getHeight() / (float) segs;
    const int lit = juce::roundToInt (v * segs);
    const int mid = segs / 2;
    for (int i = 0; i < segs; ++i)
    {
        auto seg = juce::Rectangle<float> (r.getX(), r.getBottom() - sh * (float) (i + 1), r.getWidth(), sh).reduced (0.0f, 1.0f);
        bool on = i < lit;
        if (bipolar) on = lit >= mid ? (i >= mid && i < lit) : (i >= lit && i < mid);
        g.setColour (on ? col::phosphor.withAlpha (isMouseOverOrDragging() ? 1.0f : 0.85f) : col::phosphorLow);
        g.fillRoundedRectangle (seg, 1.5f);
    }
    if (bipolar)
    {
        g.setColour (col::amber.withAlpha (0.7f));
        g.fillRect (r.getX() - 2.0f, r.getBottom() - sh * (float) mid - 0.5f, r.getWidth() + 4.0f, 1.0f);
    }
}

//==============================================================================
const std::array<EasyScreen::Macro, 5>& EasyScreen::macros()
{
    static const std::array<Macro, 5> m { {
        { pid::easyClean, "CLEAN", "LESS S + HARSH" },
        { pid::easyWarm,  "WARM",  "BODY + COLOUR" },
        { pid::easyBig,   "BIG",   "WIDE + UPFRONT" },
        { pid::easySpace, "SPACE", "REVERB + ECHO" },
        { pid::easyTune,  "TUNE",  "PITCH FIX" } } };
    return m;
}

EasyScreen::EasyScreen (VocalEraProcessor& p) : proc (p)
{
    static const char* tips[5] = {
        "CLEAN: up = fewer harsh S sounds and resonances, a little more low cut. Down = rawer.",
        "WARM: up = more body, tape/tube colour and a softer top. Down = thinner, cleaner.",
        "BIG: up = wider, denser and more upfront. Down = smaller, more natural.",
        "SPACE: reverb and echo together. They dip while you sing and bloom in the gaps.",
        "TUNE: 0 = off (or as set on the TUNE screen). Low = natural correction, high = hard snap." };
    for (size_t i = 0; i < bars.size(); ++i)
    {
        auto& b = bars[i];
        b.bipolar = i < 4;
        b.setTooltip (tips[i]);
        b.setVelocityBasedMode (false);
        b.onDragStart = [this] { if (onTick) onTick(); };
        addAndMakeVisible (b);
        attachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, macros()[i].id, b));
        b.setDoubleClickReturnValue (true, i < 4 ? 50.0 : 0.0);
    }
    prev.setTooltip ("Previous starter preset");
    next.setTooltip ("Next starter preset");
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    magic.setTooltip ("Play or sing ~8 seconds, then it sets level, de-ess, low cut, tone, dynamics, "
                      "tune key and space for you. UNDO puts everything back.");
    magic.getProperties().set ("cbAmber", true);
    magic.onClick = [this] { if (onTick) onTick(); startAnalyze(); };
    undo.setTooltip ("Undo the last MAKE IT SOUND GOOD");
    undo.onClick = [this]
    {
        proc.undoAnalyze();
        status = "UNDONE - BACK TO YOUR SETTINGS";
        repaint();
    };
    for (auto* b : { &prev, &next, &magic, &undo }) addAndMakeVisible (*b);
    startTimerHz (15);
}

EasyScreen::~EasyScreen() = default;

void EasyScreen::stepPreset (int delta)
{
    if (onTick) onTick();
    const int n = getNumStarterPresets();
    int cur = proc.getCurrentPreset();
    cur = cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n;
    proc.loadStarterPreset (cur);
    if (onToast) onToast ("PRESET:  " + juce::String (getStarterPreset (cur).name).toUpperCase());
    repaint();
}

void EasyScreen::startAnalyze()
{
    if (analyzing) return;
    proc.startAnalyze();
    analyzing = true;
    analyzeStart = juce::Time::getMillisecondCounterHiRes();
    status = "LISTENING - PLAY OR SING YOUR VOCAL";
    repaint();
}

void EasyScreen::timerCallback()
{
    undo.setEnabled (proc.canUndoAnalyze() && ! analyzing);
    if (! analyzing) { repaint (getLocalBounds().removeFromTop (60)); return; }
    const float got = proc.analyzeSecondsCollected(), sig = proc.analyzeSecondsWithSignal();
    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - analyzeStart) * 0.001;
    status = "LISTENING  " + juce::String (juce::jmin (100, juce::roundToInt (sig / 6.0f * 100.0f))) + "%";
    if (sig >= 6.0f || got >= cb::dsp::VocalAnalyzer::kSeconds - 0.05f || elapsed > 16.0)
    {
        analyzing = false;
        if (sig < 2.0f)
        {
            proc.finishAnalyze(); // stops listening
            status = "NO VOCAL HEARD - PRESS PLAY (OR SING) AND TRY AGAIN";
        }
        else
        {
            proc.finishAnalyze();
            status = proc.analyzeSummary();
            if (onToast) onToast (proc.getLastAnalyze().ok ? "DONE - SOUNDS GOOD?  UNDO TO COMPARE" : "TRY A LONGER SUNG SECTION");
        }
    }
    repaint();
}

void EasyScreen::resized()
{
    auto r = getLocalBounds().reduced (12, 8);
    r.removeFromTop (20);
    auto top = r.removeFromTop (22);
    prev.setBounds (top.removeFromLeft (22));
    top.removeFromLeft (150);
    next.setBounds (top.removeFromLeft (22));
    top.removeFromLeft (8);
    undo.setBounds (top.removeFromRight (46));
    top.removeFromRight (4);
    magic.setBounds (top);
    r.removeFromTop (6);
    auto bottom = r.removeFromBottom (14); juce::ignoreUnused (bottom); // status line / guide strip
    auto barsArea = r.removeFromLeft (r.getWidth()).reduced (4, 0);
    const int w = barsArea.getWidth() / 5;
    for (size_t i = 0; i < bars.size(); ++i)
    {
        auto cell = barsArea.removeFromLeft (w);
        cell.removeFromBottom (20);
        bars[i].setBounds (cell.withSizeKeepingCentre (26, cell.getHeight()));
    }
}

void EasyScreen::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawGlass (g, r);
    paintHeader (g, 0, proc);

    // preset name between the arrows
    auto pr = juce::Rectangle<float> ((float) prev.getRight() + 4.0f, (float) prev.getY(), (float) (next.getX() - prev.getRight()) - 8.0f, (float) prev.getHeight());
    const int cur = proc.getCurrentPreset();
    g.setColour (col::amber);
    g.setFont (ui (12.5f));
    g.drawText (cur >= 0 ? juce::String (getStarterPreset (cur).name).toUpperCase() : juce::String ("CUSTOM"), pr.removeFromTop (13.0f), juce::Justification::centred, false);
    g.setColour (col::phosphorDim.brighter (0.4f));
    g.setFont (ui (8.5f, false));
    g.drawText (cur >= 0 ? juce::String (getStarterPreset (cur).category).toUpperCase() : juce::String ("YOUR SETTINGS"), pr, juce::Justification::centred, false);

    // macro labels
    for (size_t i = 0; i < bars.size(); ++i)
    {
        auto b = bars[i].getBounds().toFloat();
        auto lab = juce::Rectangle<float> (b.getCentreX() - 42.0f, b.getBottom() + 1.0f, 84.0f, 11.0f);
        g.setColour (col::phosphor);
        g.setFont (ui (10.5f));
        g.drawText (macros()[i].label, lab, juce::Justification::centred, false);
        g.setColour (col::phosphorDim.brighter (0.3f));
        g.setFont (ui (7.5f, false));
        g.drawText (macros()[i].plain, lab.translated (0.0f, 10.0f), juce::Justification::centred, false);
        // value readout next to the bar
        const float v = (float) bars[i].getValue();
        const juce::String txt = i < 4 ? ((v >= 50.0f ? "+" : "") + juce::String (juce::roundToInt ((v - 50.0f) * 2.0f)))
                                       : (v < 0.5f ? juce::String ("OFF") : juce::String (juce::roundToInt (v)));
        g.setColour (col::amber.withAlpha (0.85f));
        g.setFont (ui (9.0f, false));
        g.drawText (txt, juce::Rectangle<float> (b.getRight() + 2.0f, b.getCentreY() - 6.0f, 30.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    // status line (analysis progress / result)
    auto st = getLocalBounds().toFloat().reduced (12.0f, 8.0f).removeFromBottom (13.0f);
    g.setFont (ui (9.5f, false));
    g.setColour (analyzing ? col::amber : col::phosphor.withAlpha (0.8f));
    g.drawText (status.isEmpty() ? juce::String ("PICK A PRESET, THEN PRESS MAKE IT SOUND GOOD WHILE YOUR VOCAL PLAYS") : status,
                st, juce::Justification::centred, true);
}

//==============================================================================
GuideStrip::GuideStrip (VocalEraProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (4);
}

void GuideStrip::setHoverText (const juce::String& t)
{
    if (t.isEmpty()) return;
    hover = t;
    hoverAt = juce::Time::getMillisecondCounterHiRes();
    text = t;
    repaint();
}

juce::String GuideStrip::suggestion (VocalEraProcessor& proc)
{
    auto v = [&proc] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float peak = proc.inputStats.peakDb.load(), rms = proc.inputStats.rmsDb.load(), sib = proc.inputStats.sibDb.load();
    const bool signal = rms > -60.0f;
    const float trim = v (pid::inTrim);
    if (signal && peak + trim > -0.5f) return "TIP: YOUR VOCAL IS PEAKING HOT - PULL INPUT DOWN (OR PRESS MAKE IT SOUND GOOD)";
    if (signal && rms + trim < -38.0f) return "TIP: THE VOCAL IS QUIET - RAISE INPUT (OR PRESS MAKE IT SOUND GOOD)";
    if (signal && sib > -9.0f && v (pid::tame) < 45.0f && v (pid::easyClean) < 65.0f) return "TIP: LOTS OF S SOUNDS - RAISE CLEAN (OR TAME ON THE SMOOTH SCREEN)";
    if (proc.meters.outPeak.load() > 0.97f) return "TIP: THE OUTPUT IS HITTING THE CEILING - PULL OUTPUT DOWN A LITTLE";
    const auto& k = proc.getKeyResult();
    if (k.ok && ! k.candidates.empty() && v (pid::tuneOn) < 0.5f && v (pid::easyTune) < 0.5f)
        return "TIP: AUTO KEY FOUND " + cb::dsp::KeyDetector::name (k.candidates[0], false).toUpperCase() + " - TURN TUNE UP ON THE EASY SCREEN";
    if (v (pid::space) > 45.0f && v (pid::spaceLowCut) < 150.0f) return "TIP: LOTS OF REVERB - RAISE LOW CUT ON THE SPACE SCREEN TO KEEP THE LOW END CLEAR";
    if (! signal) return "GUIDE: HOVER ANY KNOB OR KEY TO SEE WHAT IT DOES. PLAY YOUR VOCAL FOR LIVE TIPS";
    return "LOOKING GOOD. HOVER ANY CONTROL TO LEARN WHAT IT DOES";
}

void GuideStrip::timerCallback()
{
    if (! isVisible()) return;
    const bool hovering = hover.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() - hoverAt < 2500.0;
    const auto t = hovering ? hover : suggestion (proc);
    if (t != text) { text = t; repaint(); }
}

void GuideStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff050806));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (col::amber.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (col::amber);
    g.setFont (ui (9.5f, false));
    g.drawFittedText (text.toUpperCase(), getLocalBounds().reduced (6, 0), juce::Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
namespace
{
    struct Step { const char* title; const char* body; };
    const Step kWalk[FirstRunGuide::kSteps] = {
        { "1  RECORD", "Put Cuzzi Box on your vocal track and record a take. Latch TRACK (bottom right) while recording so you hear yourself with almost no delay." },
        { "2  MAKE IT SOUND GOOD", "Play the take and press MAKE IT SOUND GOOD on the EASY screen. It listens for ~8 seconds and sets level, de-ess, low cut, tune key and space. UNDO puts it back." },
        { "3  PICK AN ERA", "Choose a sound: the era keys (DUB, SOUL, R&B, 2000s, TRAP) or the < > starter presets on the EASY screen." },
        { "4  SHAPE IT", "Use three macros: CLEAN (less harsh S), WARM (body and colour), BIG (wide and upfront). Double-click a bar to reset it." },
        { "5  ADD SPACE", "Raise SPACE for reverb and echo. They duck under your words automatically and bloom in the gaps. TUNE adds pitch correction." },
        { "6  EXPORT", "Release TRACK, then bounce or export from your DAW as usual. ADV opens every control. GUIDE (bottom) explains anything you hover." } };
}

FirstRunGuide::FirstRunGuide()
{
    back.onClick = [this] { setStep (step - 1); };
    next.onClick = [this] { if (step + 1 >= kSteps) { if (onFinished) onFinished(); } else setStep (step + 1); };
    skip.onClick = [this] { if (onFinished) onFinished(); };
    for (auto* b : { &back, &next, &skip }) addAndMakeVisible (*b);
    setStep (0);
}

void FirstRunGuide::setStep (int s)
{
    step = juce::jlimit (0, kSteps - 1, s);
    back.setEnabled (step > 0);
    next.setButtonText (step == kSteps - 1 ? "DONE" : "NEXT");
    if (onStep) onStep (step);
    repaint();
}

void FirstRunGuide::resized()
{
    auto r = getLocalBounds().reduced (16, 10).removeFromBottom (22);
    skip.setBounds (r.removeFromLeft (54));
    next.setBounds (r.removeFromRight (64));
    r.removeFromRight (6);
    back.setBounds (r.removeFromRight (54));
}

void FirstRunGuide::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf7030504));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::phosphorDim);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    auto in = r.reduced (16.0f, 10.0f);
    auto head = in.removeFromTop (18.0f);
    g.setColour (col::phosphorDim.brighter (0.4f));
    g.setFont (ui (9.5f, false));
    g.drawText ("WELCOME TO CUZZI BOX  -  QUICK START  " + juce::String (step + 1) + "/" + juce::String (kSteps), head, juce::Justification::centredRight, false);
    g.setColour (col::amber);
    g.setFont (ui (15.0f));
    g.drawText (kWalk[step].title, head, juce::Justification::centredLeft, false);
    in.removeFromTop (8.0f);
    in.removeFromBottom (26.0f);
    g.setColour (col::phosphor);
    g.setFont (ui (12.5f, false));
    g.drawFittedText (kWalk[step].body, in.toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
}
} // namespace cb::ui
