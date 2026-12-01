#include "PluginEditor.h"
#include "gui/HelpText.h"
#include "Parameters.h"
#include "Eras.h"
#include "gui/RadioSkin.h"
#include "gui/Render.h"

using namespace cb;
using namespace cb::ui;
using UiSound = cb::dsp::UiSounds;
namespace L = cb::ui::layout;

//==============================================================================
MacroKnob::MacroKnob (juce::AudioProcessorValueTreeState& apvts, const char* paramId, const juce::String& l, Style st)
    : label (l), style (st)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, nullptr, 1200);
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
    slider.getProperties().set ("cbKnob", style == Style::Big ? "big" : "small");
    slider.setMouseDragSensitivity (style == Style::Big ? 260 : 200);
    if (auto* p = apvts.getParameter (paramId)) slider.setTooltip (cb::ui::plainHelp (paramId, p->getName (64)));
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);

    // stepped params (mic model) click once per step
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (paramId)))
        detents = c->choices.size() - 1;

    slider.onValueChange = [this]
    {
        const int d = (int) std::floor (slider.valueToProportionOfLength (slider.getValue()) * (double) detents + 0.5);
        if (lastDetent >= 0 && d != lastDetent && slider.isMouseButtonDown() && onDetent) onDetent();
        lastDetent = d;
    };
    lastDetent = (int) std::floor (slider.valueToProportionOfLength (slider.getValue()) * (double) detents + 0.5);
}

juce::Rectangle<float> MacroKnob::labelBounds() const
{
    auto r = getLocalBounds().toFloat();
    return style == Style::Big ? r.removeFromTop (20.0f).withSizeKeepingCentre (90.0f, 20.0f)
                               : r.removeFromTop (16.0f);
}

void MacroKnob::resized()
{
    auto r = getLocalBounds();
    if (style == Style::Big) { r.removeFromTop (24); slider.setBounds (r.withSizeKeepingCentre ((int) L::bigKnob + 4, (int) L::bigKnob + 4)); }
    else { r.removeFromTop (20); slider.setBounds (r.withSizeKeepingCentre ((int) L::smallKnob + 4, (int) L::smallKnob + 4)); }
}

void MacroKnob::paint (juce::Graphics& g)
{
    auto lb = labelBounds();
    if (style == Style::Big)
    {
        skin::drawPill (g, lb, label, detailOpen);
        if (bypassed)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (lb, lb.getHeight() * 0.5f);
            g.setFont (skin::ui (9.0f));
            g.setColour (juce::Colour (0xffff5a3c));
            g.drawText ("OFF", lb.withTrimmedRight (8.0f), juce::Justification::centredRight, false);
        }
    }
    else
    {
        if (detailOpen)
        {
            g.setColour (skin::col::phosphor.withAlpha (0.5f));
            g.fillRoundedRectangle (lb.withSizeKeepingCentre (62.0f, 15.0f), 7.0f);
        }
        skin::drawEngravedText (g, label, lb, 12.5f, false);
    }
}

void ClipLamp::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (lit)
    {
        g.setColour (juce::Colour (0xffff2a1a).withAlpha (0.35f));
        g.fillEllipse (r);
    }
    auto d = r.reduced (1.5f);
    g.setColour (lit ? juce::Colour (0xffff3b26) : juce::Colour (0xff3a0d0a));
    g.fillEllipse (d);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (d, 0.8f);
    if (lit) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (d.reduced (d.getWidth() * 0.3f).translated (-0.8f, -0.8f)); }
}

void MacroKnob::mouseUp (const juce::MouseEvent& e)
{
    if (onLabelClick && labelBounds().expanded (3.0f).contains (e.position))
        onLabelClick();
}

void SpeakerButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    juce::ColourGradient body (juce::Colour (0xff3a3d42), c.x, c.y - rad, juce::Colour (0xff050506), c.x, c.y + rad, false);
    g.setGradientFill (body);
    g.fillEllipse (r.translated (0.0f, down ? 0.8f : 0.0f));
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.32f : 0.22f));
    g.fillEllipse (r.reduced (rad * 0.3f, rad * 0.55f).withY (r.getY() + rad * 0.12f));

    const float h = rad * 0.9f, x = c.x - h * 0.55f, cy = c.y + (down ? 0.8f : 0.0f);
    juce::Path spk;
    spk.addRectangle (x, cy - h * 0.18f, h * 0.24f, h * 0.36f);
    spk.startNewSubPath (x + h * 0.24f, cy - h * 0.18f);
    spk.lineTo (x + h * 0.52f, cy - h * 0.42f);
    spk.lineTo (x + h * 0.52f, cy + h * 0.42f);
    spk.lineTo (x + h * 0.24f, cy + h * 0.18f);
    spk.closeSubPath();
    g.setColour (juce::Colour (0xffeeeeea));
    g.fillPath (spk);
    const float wx = x + h * 0.62f;
    if (getToggleState())
    {
        for (int i = 0; i < 2; ++i)
        {
            juce::Path arc;
            const float rr = h * (0.22f + 0.2f * (float) i);
            arc.addCentredArc (wx, cy, rr, rr, 0.0f, 0.6f, 2.55f, true);
            g.strokePath (arc, juce::PathStrokeType (1.4f));
        }
    }
    else
    {
        g.setColour (skin::col::red);
        g.drawLine (wx, cy - h * 0.2f, wx + h * 0.38f, cy + h * 0.2f, 1.6f);
        g.drawLine (wx, cy + h * 0.2f, wx + h * 0.38f, cy - h * 0.2f, 1.6f);
    }
}

void JewelButton::paintButton (juce::Graphics& g, bool, bool)
{
    auto r = getLocalBounds().toFloat();
    skin::drawJewel (g, r.getCentre(), 8.5f, getToggleState());
}

//==============================================================================
VocalEraEditor::VocalEraEditor (VocalEraProcessor& p)
    : AudioProcessorEditor (p), proc (p), eqScreen (p), easyScreen (p), guideStrip (p), meterScreen (p), tuneScreen (p), presetScreen (p), advanced (p.apvts)
{
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);
    using namespace pid;

    // glass screens
    auto tabs = [this] (int t)
    {
        proc.triggerUiSound (UiSound::Tick);
        if (t == 0) { homeScreen = kEasy; showDialScreen (kEasy); }
        else if (t == 1) { homeScreen = kEq; showDialScreen (kEq); }
        else if (t == 2) { homeScreen = kMeter; showDialScreen (kMeter); }
        else if (t == 4) showDialScreen (kPresets);
        else setAdvancedVisible (true);
    };
    presetScreen.onTab = tabs;
    presetScreen.onToast = [this] (const juce::String& t) { toast (t); };
    addChildComponent (presetScreen);
    eqScreen.onTab = tabs;
    meterScreen.onTab = tabs;
    easyScreen.onTab = tabs;
    easyScreen.onTick = [this] { proc.triggerUiSound (UiSound::Tick); };
    easyScreen.onToast = [this] (const juce::String& t) { toast (t); };
    addAndMakeVisible (easyScreen);
    eqScreen.onTick = [this] { proc.triggerUiSound (UiSound::Tick); };
    addChildComponent (eqScreen);
    addChildComponent (meterScreen);
    addChildComponent (tuneScreen);
    tuneScreen.onTick = [this] { proc.triggerUiSound (UiSound::Tick); };
    tuneScreen.onAutoKeyFinished = [this] { autoKey.setToggleState (false, juce::dontSendNotification); };

    using Items = std::initializer_list<std::pair<const char*, const char*>>;
    auto addDetail = [this] (const char* title, Items items, const char* hint = "")
    {
        auto d = std::make_unique<SectionDetail> (proc.apvts, title, items);
        d->setHint (hint);
        d->onClose = [this] { showDialScreen (homeScreen); };
        addChildComponent (*d);
        details.push_back (std::move (d));
    };
    // order == Section enum
    addDetail ("MIC", Items { { mic, "MODEL" }, { micProx, "PROXIMITY" }, { micColor, "COLOR" } });
    addDetail ("DRIVE", Items { { satMode, "MODE" }, { satMaxDrive, "MAX DRIVE" }, { satBias, "BIAS" } });
    addDetail ("SMOOTH", Items { { compMode, "MODE" }, { compThresh, "THRESH" }, { compRatio, "RATIO" }, { compAttack, "ATTACK" },
                                 { compRelease, "RELEASE" }, { tame, "TAME" }, { smoothRes, "RES" } },
               "VOX = ONE-KNOB LEVELLER. TAME = DE-ESS (MORE IN ADV)");
    details.back()->addMeter ("S GR", [this] { return -proc.meters.deessUiDb.exchange (0.0f); });
    details.back()->addMeter ("COMP", [this] { return -proc.meters.compUiDb.exchange (0.0f); });
    addDetail ("TONE", Items { { toneTilt, "TILT" }, { warmth, "WARMTH" }, { presence, "PRESENCE" }, { air, "AIR" }, { hpf, "LOW CUT" } },
               "FULL 8-BAND EQ ON THE EQ SCREEN");
    addDetail ("ECHO", Items { { echoSync, "SYNC" }, { echoNote, "NOTE" }, { echoTime, "TIME" }, { echoFeedback, "FDBK" },
                               { echoLowCut, "LO CUT" }, { echoHighCut, "HI CUT" }, { echoWow, "WOW" }, { echoDuck, "DUCK" } });
    addDetail ("SPACE", Items { { spaceType, "TYPE" }, { spaceDecay, "DECAY" }, { spacePreDelay, "PRE-DELAY" }, { spaceDamp, "DAMP" }, { spaceDuck, "DUCK" }, { duckRelease, "RELEASE" }, { spaceLowCut, "LOW CUT" } },
               "DUCK: WET DIPS WHILE YOU SING, BLOOMS IN THE GAPS");
    details.back()->addMeter ("VERB GR", [this] { return proc.meters.spaceDuckDb.exchange (0.0f); });
    details.back()->addMeter ("ECHO GR", [this] { return proc.meters.echoDuckDb.exchange (0.0f); });
    addDetail ("WIDTH", Items { { widthMode, "MODE" }, { dblDetune, "DETUNE" }, { dblDelay, "DELAY" }, { widthLowCut, "TONE (LOW CUT)" } });
    addDetail ("RIDE", Items { { ride, "AMOUNT" }, { rideTarget, "TARGET" }, { rideSpeed, "SPEED" } },
               "VOCAL RIDER: RIDES LEVEL BEFORE THE MIC STAGE");

    // section bypass switches (bottom-left of each detail screen)
    details[secMic]->addBypass (proc.apvts, bypMic, "BYPASS");
    details[secDrive]->addBypass (proc.apvts, bypDrive, "BYPASS");
    details[secSmooth]->addBypass (proc.apvts, bypSmooth, "BYPASS");
    details[secSmooth]->addBypass (proc.apvts, bypTame, "TAME OFF");
    details[secTone]->addBypass (proc.apvts, bypTone, "BYPASS");
    details[secEcho]->addBypass (proc.apvts, bypEcho, "BYPASS");
    details[secSpace]->addBypass (proc.apvts, bypSpace, "BYPASS");
    details[secWidth]->addBypass (proc.apvts, bypWidth, "BYPASS");

    // big knobs: MIC DRIVE SMOOTH | TONE ECHO SPACE
    const std::tuple<const char*, const char*, int> bigs[] = {
        { mic, "MIC", secMic }, { drive, "DRIVE", secDrive }, { smooth, "SMOOTH", secSmooth },
        { toneTilt, "TONE", secTone }, { echo, "ECHO", secEcho }, { space, "SPACE", secSpace } };
    for (auto& [id, label, sec] : bigs)
    {
        auto k = std::make_unique<MacroKnob> (proc.apvts, id, label, MacroKnob::Style::Big);
        const int s = sec;
        k->onLabelClick = [this, s] { proc.triggerUiSound (UiSound::Tick); showDialScreen (currentScreen == s ? homeScreen : s); };
        k->onDetent = [this] { proc.triggerUiSound (UiSound::Tick); };
        addAndMakeVisible (*k);
        bigKnobs.push_back (std::move (k));
        bigSection.push_back (s);
    }
    const std::tuple<const char*, const char*, int> decks[] = {
        { noise, "NOISE", -1 }, { inTrim, "INPUT", -1 }, { ride, "RIDE", secRide }, { width, "WIDTH", secWidth }, { mix, "MIX", -1 }, { output, "OUTPUT", -1 } };
    for (auto& [id, label, sec] : decks)
    {
        auto k = std::make_unique<MacroKnob> (proc.apvts, id, label, MacroKnob::Style::Deck);
        const int s = sec;
        if (s >= 0) k->onLabelClick = [this, s] { proc.triggerUiSound (UiSound::Tick); showDialScreen (currentScreen == s ? homeScreen : s); };
        k->onDetent = [this] { proc.triggerUiSound (UiSound::Tick); };
        addAndMakeVisible (*k);
        deckKnobs.push_back (std::move (k));
        deckSection.push_back (s);
    }

    // era keys (latching: the active era stays pressed down)
    static const char* keyNames[] = { "DUB", "SOUL", "R&B", "2000s", "TRAP" };
    for (int e = 0; e < getNumEras(); ++e)
    {
        auto* b = eraKeys.add (new juce::TextButton (e < 5 ? keyNames[e] : getEra (e).keyLabel));
        b->getProperties().set ("cbKey", true);
        b->setTooltip (juce::String ("Load era: ") + getEra (e).name);
        b->onClick = [this, e] { proc.triggerUiSound (UiSound::Clunk); proc.loadEra (e); timerCallback(); };
        addAndMakeVisible (b);
    }

    tuneKey.getProperties().set ("cbDome", true);
    tuneKey.setTooltip ("TUNE screen: pitch correction, key/scale, REF. ESC to return.");
    tuneKey.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Clunk);
        showDialScreen (currentScreen == kTuneScreen ? homeScreen : kTuneScreen);
    };
    addAndMakeVisible (tuneKey);
    autoKey.getProperties().set ("cbDome", true);
    autoKey.setTooltip ("AUTO KEY: listen to the sidechain (beat) and suggest keys. Press again to cycle the suggestions");
    autoKey.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Clunk);
        if (tuneScreen.isAutoKeyBusy()) { autoKey.setToggleState (true, juce::dontSendNotification); return; }
        if (proc.getKeyResult().ok)
        {
            proc.cycleKeyCandidate();
            showDialScreen (kTuneScreen);
            tuneScreen.refreshChips();
            autoKey.setToggleState (false, juce::dontSendNotification);
            const auto& r = proc.getKeyResult();
            const int i = proc.getKeyCandidateIndex();
            if (i >= 0) toast ("KEY  " + cb::dsp::KeyDetector::name (r.candidates[(size_t) i], false).toUpperCase());
            return;
        }
        startAutoKey();
    };
    addAndMakeVisible (autoKey);

    // TRACK: low-latency mode for recording through the plug-in (latching key)
    trackKey.getProperties().set ("cbKey", true);
    trackKey.setClickingTogglesState (true);
    trackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pid::trackMode, trackKey);
    trackKey.setTooltip ("TRACK: low-latency mode for recording through the plug-in (TUNE uses a short "
                         "window, DRIVE 2x oversampling). Release it for full MIX quality.");
    trackKey.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Clunk);
        const bool t = trackKey.getToggleState();
        const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
        const double ms = 1000.0 * proc.getLatencyForMode (t) / sr;
        toast ((t ? "TRACK MODE  " : "MIX MODE  ") + juce::String (ms, 1) + " MS LATENCY");
    };
    addAndMakeVisible (trackKey);

    powerLamp.setTooltip ("Power: lamp lit = active, click to bypass");
    powerLamp.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Clunk);
        if (auto* prm = proc.apvts.getParameter (pid::bypass))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (powerLamp.getToggleState() ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
    };
    addAndMakeVisible (powerLamp);

    soundButton.setToggleState (proc.getUiSoundsEnabled(), juce::dontSendNotification);
    soundButton.setTooltip ("UI sounds on/off (only heard while the transport is stopped)");
    soundButton.onClick = [this] { proc.setUiSoundsEnabled (soundButton.getToggleState()); };
    addAndMakeVisible (soundButton);

    // GUIDE key + strip, first-run walkthrough
    guideKey.getProperties().set ("cbKey", true);
    guideKey.setClickingTogglesState (true);
    guideKey.setTooltip ("GUIDE: explains every control in plain words when you hover it, and gives live tips about your vocal.");
    guideKey.setToggleState (proc.isGuideOn(), juce::dontSendNotification);
    guideKey.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Clunk);
        setGuideVisible (guideKey.getToggleState());
    };
    addAndMakeVisible (guideKey);

    throwKey.getProperties().set ("cbKey", true);
    throwKey.setTooltip ("THROW: hold to send the vocal into a long echo (dub throw). Let go and the echo rings out. Synced to the song tempo (or TAP).");
    throwKey.onStateChange = [this]
    {
        const bool down = throwKey.isDown();
        if (down == throwDown) return;
        throwDown = down;
        if (auto* prm = proc.apvts.getParameter (pid::echoThrow))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (down ? 1.0f : 0.0f);
            prm->endChangeGesture();
        }
    };
    addAndMakeVisible (throwKey);
    tapKey.getProperties().set ("cbKey", true);
    tapKey.setTooltip ("TAP: tap the beat to set the echo tempo when the song has no tempo (standalone, or a host that sends none).");
    tapKey.onClick = [this]
    {
        proc.tapTempo();
        tapKey.setButtonText ("TAP " + juce::String (juce::roundToInt (proc.getTapBpm())));
    };
    addAndMakeVisible (tapKey);
    addChildComponent (guideStrip);
    guideStrip.setVisible (proc.isGuideOn());
    addChildComponent (firstRun);
    firstRun.onStep = [this] (int s) { if (s == 1 || s == 3 || s == 4) showDialScreen (kEasy, false); };
    firstRun.onFinished = [this]
    {
        proc.setFirstRunDone (true);
        showFirstRunGuide (false);
        setGuideVisible (false); // off by default after the first run
        toast ("GUIDE OFF - PRESS GUIDE ANY TIME FOR HELP");
    };
    addMouseListener (this, true); // hover help for GUIDE

    addChildComponent (advanced);
    addChildComponent (toastView);
    addChildComponent (boot);
    boot.onFinished = [this]
    {
        showDialScreen (homeScreen, true);
        if (! proc.isFirstRunDone()) showFirstRunGuide (true);
    };

    // A/B compare + undo/redo in the nameplate
    abA.setTooltip ("A/B: settings slot A. Switch to compare two versions of your sound.");
    abB.setTooltip ("A/B: settings slot B (starts as a copy of A).");
    abCopy.setTooltip ("COPY: copy the current slot into the other one");
    undoKey.setTooltip ("UNDO (Ctrl/Cmd+Z): step back through your changes");
    redoKey.setTooltip ("REDO (Ctrl/Cmd+Shift+Z)");
    abA.onClick = [this] { proc.triggerUiSound (UiSound::Tick); proc.getPresets().selectSlot (0); toast ("SLOT A"); refreshWorkflowKeys(); };
    abB.onClick = [this] { proc.triggerUiSound (UiSound::Tick); proc.getPresets().selectSlot (1); toast ("SLOT B"); refreshWorkflowKeys(); };
    abCopy.onClick = [this]
    {
        proc.triggerUiSound (UiSound::Tick);
        proc.getPresets().copyToOtherSlot();
        toast (proc.getPresets().getActiveSlot() == 0 ? "COPIED A TO B" : "COPIED B TO A");
    };
    undoKey.onClick = [this] { proc.triggerUiSound (UiSound::Tick); proc.getPresets().undo(); toast ("UNDO"); refreshWorkflowKeys(); };
    redoKey.onClick = [this] { proc.triggerUiSound (UiSound::Tick); proc.getPresets().redo(); toast ("REDO"); refreshWorkflowKeys(); };
    for (auto* b : { &abA, &abB, &abCopy, &undoKey, &redoKey }) addAndMakeVisible (*b);

    for (auto* c : { &inClip, &outClip })
    {
        c->setTooltip ("CLIP: lights when the signal hit full scale (0 dBFS). Click to clear.");
        c->onClear = [this] { proc.meters.inClip.store (false); proc.meters.outClip.store (false); refreshWorkflowKeys(); };
        addAndMakeVisible (*c);
    }

    lastMic = juce::roundToInt (proc.apvts.getRawParameterValue (pid::mic)->load());
    lastEra = proc.getCurrentEra();
    // resizable (fixed aspect); the size is kept with the session
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (kWidth * 0.7f), juce::roundToInt (kHeight * 0.7f), kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kWidth / (double) kHeight);
    const float savedScale = (float) proc.apvts.state.getProperty ("uiScale", 1.0f);
    setSize (juce::roundToInt (kWidth * juce::jlimit (0.7f, 2.0f, savedScale)), juce::roundToInt (kHeight * juce::jlimit (0.7f, 2.0f, savedScale)));
    timerCallback();
    startTimerHz (15);

    // power-on: boot screen + valve warm-up hum
    boot.start();
    boot.toFront (false);
    proc.triggerUiSound (UiSound::Hum);
}

VocalEraEditor::~VocalEraEditor()
{
    juce::Desktop::getInstance().getAnimator().cancelAllAnimations (false);
    setLookAndFeel (nullptr);
}

void VocalEraEditor::skipBoot()
{
    if (boot.isVisible()) boot.finish();
}

juce::Component* VocalEraEditor::screenComponent (int screen)
{
    if (screen == kEq) return &eqScreen;
    if (screen == kEasy) return &easyScreen;
    if (screen == kMeter) return &meterScreen;
    if (screen == kTuneScreen) return &tuneScreen;
    if (screen == kPresets) return &presetScreen;
    if (screen >= 0 && screen < (int) details.size()) return details[(size_t) screen].get();
    return nullptr;
}

void VocalEraEditor::showDialScreen (int screen, bool animate)
{
    if (screen != currentScreen)
    {
        auto& anim = juce::Desktop::getInstance().getAnimator();
        if (auto* old = screenComponent (currentScreen))
        {
            anim.cancelAnimation (old, false);
            if (animate) anim.fadeOut (old, 160);
            else old->setVisible (false);
        }
        currentScreen = screen;
    }
    if (auto* now = screenComponent (screen))
    {
        auto& anim = juce::Desktop::getInstance().getAnimator();
        anim.cancelAnimation (now, false);
        now->toFront (false);
        if (animate) { now->setAlpha (0.0f); now->setVisible (true); anim.animateComponent (now, now->getBounds(), 1.0f, 240, false, 1.0, 0.0); }
        else { now->setAlpha (1.0f); now->setVisible (true); }
    }
    if (guideStrip.isVisible()) guideStrip.toFront (false);
    if (firstRun.isVisible()) firstRun.toFront (false);
    if (boot.isVisible()) boot.toFront (false);
    if (toastView.isVisible()) toastView.toFront (false);

    for (size_t i = 0; i < bigKnobs.size(); ++i) bigKnobs[i]->setDetailOpen (bigSection[i] >= 0 && bigSection[i] == screen);
    for (size_t i = 0; i < deckKnobs.size(); ++i) deckKnobs[i]->setDetailOpen (deckSection[i] >= 0 && deckSection[i] == screen);
    tuneKey.setToggleState (screen == kTuneScreen, juce::dontSendNotification);
    if (screen != homeScreen) grabKeyboardFocus();
}

void VocalEraEditor::startAutoKey()
{
    showDialScreen (kTuneScreen);
    autoKey.setToggleState (true, juce::dontSendNotification);
    tuneScreen.startAutoKey();
}

bool VocalEraEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
    {
        if (mods.isShiftDown()) proc.getPresets().redo(); else proc.getPresets().undo();
        refreshWorkflowKeys();
        return true;
    }
    if (mods.isCommandDown() && (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y')) { proc.getPresets().redo(); refreshWorkflowKeys(); return true; }
    if (key == juce::KeyPress::escapeKey)
    {
        if (advanced.isVisible()) { setAdvancedVisible (false); return true; }
        if (currentScreen != homeScreen) { showDialScreen (homeScreen); return true; }
    }
    return false;
}

void VocalEraEditor::setAdvancedVisible (bool show)
{
    advanced.setVisible (show);
    if (show) { advanced.toFront (false); grabKeyboardFocus(); }
}

void VocalEraEditor::showFirstRunGuide (bool show)
{
    if (show) { firstRun.setStep (0); firstRun.setVisible (true); firstRun.toFront (false); }
    else firstRun.setVisible (false);
}

void VocalEraEditor::setGuideVisible (bool on)
{
    proc.setGuideOn (on);
    guideKey.setToggleState (on, juce::dontSendNotification);
    guideStrip.setVisible (on);
    if (on) guideStrip.toFront (false);
}

void VocalEraEditor::mouseMove (const juce::MouseEvent& e) { hoverHelp (e); }
void VocalEraEditor::mouseEnter (const juce::MouseEvent& e) { hoverHelp (e); }

// GUIDE: the hovered control's tooltip becomes the plain-words info line
void VocalEraEditor::hoverHelp (const juce::MouseEvent& e)
{
    if (! guideStrip.isVisible()) return;
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        if (auto* tc = dynamic_cast<juce::TooltipClient*> (c))
        {
            const auto t = tc->getTooltip();
            if (t.isNotEmpty()) { guideStrip.setHoverText (t); return; }
        }
}

void VocalEraEditor::toast (const juce::String& text)
{
    if (boot.isVisible()) return;
    toastView.show (text);
}

void VocalEraEditor::timerCallback()
{
    const int era = proc.getCurrentEra();
    for (int i = 0; i < eraKeys.size(); ++i)
        eraKeys[i]->setToggleState (i == era, juce::dontSendNotification);
    if (era != lastEra) { if (era >= 0) toast (juce::String ("ERA:  ") + getEra (era).name); lastEra = era; }

    const int m = juce::roundToInt (proc.apvts.getRawParameterValue (pid::mic)->load());
    if (m != lastMic) { toast ("MIC:  " + micNames()[m].toUpperCase()); lastMic = m; }

    powerLamp.setToggleState (proc.apvts.getRawParameterValue (pid::bypass)->load() < 0.5f, juce::dontSendNotification);
    refreshWorkflowKeys();
}

void VocalEraEditor::refreshWorkflowKeys()
{
    auto& pm = proc.getPresets();
    abA.setToggleState (pm.getActiveSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (pm.getActiveSlot() == 1, juce::dontSendNotification);
    undoKey.setEnabled (pm.canUndo());
    redoKey.setEnabled (pm.canRedo());
    undoKey.setAlpha (pm.canUndo() ? 1.0f : 0.4f);
    redoKey.setAlpha (pm.canRedo() ? 1.0f : 0.4f);
    inClip.setLit (proc.meters.inClip.load());
    outClip.setLit (proc.meters.outClip.load());
    // big knobs + WIDTH show their section bypass
    const char* bigByp[6] = { pid::bypMic, pid::bypDrive, pid::bypSmooth, pid::bypTone, pid::bypEcho, pid::bypSpace };
    for (size_t i = 0; i < bigKnobs.size() && i < 6; ++i)
        bigKnobs[i]->setBypassed (proc.apvts.getRawParameterValue (bigByp[i])->load() > 0.5f);
    if (deckKnobs.size() > (size_t) L::deckWidth) deckKnobs[(size_t) L::deckWidth]->setBypassed (proc.apvts.getRawParameterValue (pid::bypWidth)->load() > 0.5f);
}

void VocalEraEditor::setUiScale (float s)
{
    s = juce::jlimit (0.7f, 2.0f, s);
    setSize (juce::roundToInt (kWidth * s), juce::roundToInt (kHeight * s));
}

void VocalEraEditor::resized()
{
    // lay out in design units (1000 x 460), then scale every child
    const float s = (float) getWidth() / (float) kWidth;
    if (std::abs (s - 1.0f) > 0.001f || proc.apvts.state.hasProperty ("uiScale"))
        proc.apvts.state.setProperty ("uiScale", s, nullptr);
    const auto gl = L::glass().toNearestInt();
    presetScreen.setBounds (gl);
    {
        const auto np = L::nameplate();
        const int y = (int) np.getCentreY() - 9;
        int x = (int) np.getX() + 8;
        abA.setBounds (x, y, 22, 18); x += 25;
        abB.setBounds (x, y, 22, 18); x += 25;
        abCopy.setBounds (x, y, 40, 18);
        x = (int) np.getRight() - 8 - 40;
        redoKey.setBounds (x, y, 40, 18); x -= 43;
        undoKey.setBounds (x, y, 40, 18);
        const auto in = L::deckLabel (L::deckInput), out = L::deckLabel (L::deckOutput);
        inClip.setBounds ((int) in.getCentreX() + 22, (int) in.getY() + 3, 10, 10);
        outClip.setBounds ((int) out.getCentreX() + 28, (int) out.getY() + 3, 10, 10);
    }
    eqScreen.setBounds (gl);
    meterScreen.setBounds (gl);
    tuneScreen.setBounds (gl);
    boot.setBounds (gl);
    toastView.setBounds (gl);
    easyScreen.setBounds (gl);
    firstRun.setBounds (gl.reduced (6, 6));
    guideStrip.setBounds (gl.getX() + 10, gl.getBottom() - 21, gl.getWidth() - 20, 15);
    guideKey.setBounds (L::guideKey().toNearestInt());
    throwKey.setBounds (L::throwKey().toNearestInt());
    tapKey.setBounds (L::tapKey().toNearestInt());
    for (auto& d : details) d->setBounds (gl);

    for (size_t i = 0; i < bigKnobs.size(); ++i)
    {
        const auto c = L::bigKnobCentre ((int) i);
        bigKnobs[i]->setBounds (juce::Rectangle<int> ((int) c.x - 52, (int) c.y - 76, 104, 76 + 52));
    }
    for (size_t i = 0; i < deckKnobs.size(); ++i)
    {
        const auto c = L::deckKnobCentre ((int) i);
        deckKnobs[i]->setBounds (juce::Rectangle<int> ((int) c.x - 35, 340, 70, (int) c.y - 340 + 24));
    }

    const auto tray = L::keyTray();
    const int keyW = 66, gap = 5;
    int kx = (int) tray.getX() + 6;
    for (auto* k : eraKeys)
    {
        k->setBounds (kx, (int) tray.getY() + 5, keyW, (int) tray.getHeight() - 10);
        kx += keyW + gap;
    }
    const auto tb = L::tuneBlock();
    tuneKey.setBounds (juce::Rectangle<int> (26, 26).withCentre ({ (int) (tb.getX() + tb.getWidth() * 0.25f), (int) tb.getY() + 30 }));
    autoKey.setBounds (juce::Rectangle<int> (26, 26).withCentre ({ (int) (tb.getX() + tb.getWidth() * 0.75f), (int) tb.getY() + 30 }));

    powerLamp.setBounds (juce::Rectangle<int> (24, 24).withCentre (L::lampCentre().toInt()));
    soundButton.setBounds (juce::Rectangle<int> (29, 29).withCentre (L::speakerCentre().toInt()));
    trackKey.setBounds (L::trackKey().toNearestInt());
    advanced.setBounds (juce::Rectangle<int> (kWidth, kHeight).reduced (14));
    advanced.onClose = [this] { proc.triggerUiSound (UiSound::Tick); setAdvancedVisible (false); };
    advanced.onReport = [this] { exportDiagnostics(); };
    for (auto* c : getChildren())
        if (c != &tooltips && dynamic_cast<juce::ResizableCornerComponent*> (c) == nullptr
            && dynamic_cast<juce::ResizableBorderComponent*> (c) == nullptr)
            c->setTransform (juce::AffineTransform::scale (s));
}

void VocalEraEditor::renderBackground()
{
    background = cb::ui::skin::renderPanel (backgroundScale);
}

void VocalEraEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff060607));
    const float sc = juce::jlimit (1.0f, 3.0f, std::ceil (g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    const float want = juce::jlimit (1.5f, 4.0f, std::ceil (sc * (float) getWidth() / (float) kWidth * 2.0f) / 2.0f);
    if (! background.isValid() || std::abs (want - backgroundScale) > 0.01f)
    {
        backgroundScale = want;
        renderBackground();
    }
    g.drawImage (background, getLocalBounds().toFloat());
}

// BUG REPORT: diagnostics text to the clipboard and (if the user picks a place) a file
void VocalEraEditor::exportDiagnostics()
{
    const auto text = proc.diagnosticsReport();
    juce::SystemClipboard::copyTextToClipboard (text);
    toast ("REPORT COPIED - CHOOSE WHERE TO SAVE");
    const auto name = "CuzziBox-VocalEra-report-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M") + ".txt";
    reportChooser = std::make_unique<juce::FileChooser> ("Save bug report",
        juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (name), "*.txt");
    reportChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<VocalEraEditor> (this), text] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (safe == nullptr || f == juce::File()) return;
            safe->toast (f.replaceWithText (text) ? "REPORT SAVED" : "COULD NOT SAVE REPORT");
        });
}
