// Headless GUI snapshot tool: renders the editor to PNGs for docs/.
// Usage: CuzziSnapshot <output-dir>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "gui/HelpText.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                      : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();

    VocalEraProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    // feed a little signal so the meters show something
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    for (int b = 0; b < 40; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float s = 0.3f * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) (b * 512 + i) / 48000.0f);
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
    }

    auto write = [&] (juce::Component& c, const juce::String& name, float scale)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
        auto f = outDir.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat png;
        const bool ok = os.openedOk() && png.writeImageToStream (img, os);
        std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << std::endl;
        return ok;
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorAndMakeActive());
    auto* editor = dynamic_cast<VocalEraEditor*> (ed.get());
    if (editor == nullptr) return 1;

    // let timers/animations settle a few frames
    for (int i = 0; i < 20; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

    auto settle = [] (int frames) { for (int i = 0; i < frames; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20); };

    bool ok = true;
    // boot screen frames
    editor->getBootScreen().setFrozenTime (1.0);
    settle (2);
    ok &= write (*editor, "vocal-era-gui-boot.png", 1.0f);
    editor->getBootScreen().setFrozenTime (1.7);
    settle (2);
    ok &= write (*editor, "vocal-era-gui-boot2.png", 1.0f);
    editor->skipBoot();
    settle (20);

    // first-run walkthrough (step 2) over the EASY screen
    editor->showFirstRunGuide (true);
    editor->getFirstRunGuide().setStep (1);
    settle (10);
    ok &= write (*editor, "vocal-era-gui-firstrun.png", 1.0f);
    editor->showFirstRunGuide (false);
    editor->setGuideVisible (false);

    // EASY home: a starter preset + macros
    proc.loadStarterPreset (3);        // 90s R&B
    if (auto* prm = proc.apvts.getParameter (cb::pid::easyWarm)) prm->setValueNotifyingHost (prm->convertTo0to1 (65.0f));
    if (auto* prm = proc.apvts.getParameter (cb::pid::easySpace)) prm->setValueNotifyingHost (prm->convertTo0to1 (70.0f));
    if (auto* prm = proc.apvts.getParameter (cb::pid::easyTune)) prm->setValueNotifyingHost (prm->convertTo0to1 (30.0f));
    editor->showDialScreen (VocalEraEditor::kEasy, false);
    settle (100); // let the toasts fade
    ok &= write (*editor, "vocal-era-gui.png", 1.0f);
    ok &= write (*editor, "vocal-era-gui@2x.png", 2.0f);

    // GUIDE on, hovering SPACE
    editor->setGuideVisible (true);
    editor->getGuideStrip().setHoverText (cb::ui::plainHelp ("space"));
    settle (5);
    ok &= write (*editor, "vocal-era-gui-guide.png", 1.0f);
    editor->setGuideVisible (false);

    proc.loadEra (2);                  // 90s R&B
    editor->showDialScreen (VocalEraEditor::kEq, false);
    settle (10);
    editor->getEqScreen().select (3);  // show a band readout
    settle (25);
    ok &= write (*editor, "vocal-era-gui-eq.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::kMeter, false);
    settle (10);
    ok &= write (*editor, "vocal-era-gui-meter.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::secWidth, false);
    settle (5);
    ok &= write (*editor, "vocal-era-gui-width-detail.png", 1.0f);

    proc.loadEra (4);                  // Modern Trap -> Vox compressor
    editor->showDialScreen (VocalEraEditor::secSmooth, false);
    settle (100); // let the era/mic toast fade
    ok &= write (*editor, "vocal-era-gui-smooth-vox.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::secRide, false);
    settle (5);
    ok &= write (*editor, "vocal-era-gui-ride.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::kTuneScreen, false);
    settle (40);
    ok &= write (*editor, "vocal-era-gui-tune.png", 1.0f);

    // AUTO KEY result: chips from a real analysis of a synthetic F minor
    // progression played 46 cents sharp, REF on AUTO (singer +46 ct)
    {
        std::vector<float> y;
        const int chords[4][3] = { { 65, 68, 72 }, { 61, 65, 68 }, { 68, 72, 75 }, { 63, 67, 70 } };
        for (int rep = 0; rep < 2; ++rep)
            for (auto& ch : chords)
                for (int i = 0; i < 48000; ++i)
                {
                    float v = 0.0f;
                    for (int k = 0; k < 3; ++k)
                    {
                        const float f0 = 440.0f * std::pow (2.0f, ((float) (ch[k] - (k == 0 ? 12 : 0)) - 69.0f + 0.46f) / 12.0f);
                        for (int h = 1; h <= 5; ++h)
                            v += 0.08f / (float) h * std::sin (2.0f * juce::MathConstants<float>::pi * f0 * (float) h * (float) i / 48000.0f);
                    }
                    y.push_back (v);
                }
        auto r = cb::dsp::KeyDetector::analyse (y.data(), (int) y.size(), 48000.0f, 46.0f);
        if (auto* prm = proc.apvts.getParameter ("tuneRefMode")) prm->setValueNotifyingHost (prm->convertTo0to1 (1.0f));
        if (auto* prm = proc.apvts.getParameter ("tuneOn")) prm->setValueNotifyingHost (1.0f);
        proc.meters.tuneAutoRefCents.store (46.0f);
        proc.meters.tuneAutoRefConf.store (0.6f);
        proc.meters.tuneRefCents.store (46.0f);
        proc.setKeyResult (r);
        editor->getTuneScreen().refreshChips();
        settle (20);
        ok &= write (*editor, "vocal-era-gui-autokey-chips.png", 1.0f);
        proc.cycleKeyCandidate(); // AUTO KEY pressed again -> next candidate
        editor->getTuneScreen().refreshChips();
        settle (5);
        ok &= write (*editor, "vocal-era-gui-autokey-cycle.png", 1.0f);
    }

    editor->startAutoKey();
    settle (60);
    ok &= write (*editor, "vocal-era-gui-autokey.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::secSpace, false);
    proc.meters.spaceDuckDb.store (-8.0f); // what the duck meters show while singing
    proc.meters.echoDuckDb.store (-5.5f);
    settle (2);
    ok &= write (*editor, "vocal-era-gui-space-detail.png", 1.0f);

    // TRACK (low-latency) key latched
    if (auto* tm = proc.apvts.getParameter (cb::pid::trackMode)) tm->setValueNotifyingHost (1.0f);
    editor->showDialScreen (VocalEraEditor::kEq, false);
    settle (5);
    ok &= write (*editor, "vocal-era-gui-track.png", 1.0f);
    if (auto* tm = proc.apvts.getParameter (cb::pid::trackMode)) tm->setValueNotifyingHost (0.0f);

    editor->showDialScreen (VocalEraEditor::kEq, false);
    editor->setAdvancedVisible (true);
    settle (3);
    ok &= write (*editor, "vocal-era-gui-advanced.png", 1.0f);
    editor->setAdvancedVisible (false);

    // ---- workflow (item 4): presets, A/B + undo keys, clip lamps, section bypass, MONO / CPU, resizing
    {
        auto& pm = proc.getPresets();
        proc.loadStarterPreset (1);
        pm.saveUser ("Snapshot Demo Lead", "My Vocals");    // temporary user preset (deleted below)
        pm.rescan();
        for (int i = 0; i < (int) pm.entries().size(); ++i)
            if (pm.entries()[(size_t) i].name == "80s Soul") pm.load (i);
        if (auto* prm = proc.apvts.getParameter (cb::pid::drive)) prm->setValueNotifyingHost (prm->convertTo0to1 (55.0f)); // modified *
        editor->showDialScreen (VocalEraEditor::kPresets, false);
        settle (100);
        ok &= write (*editor, "vocal-era-gui-presets.png", 1.0f);

        for (auto* id : { cb::pid::bypDrive, cb::pid::bypSmooth })
            if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (1.0f);
        editor->showDialScreen (VocalEraEditor::secSmooth, false);
        settle (10);
        ok &= write (*editor, "vocal-era-gui-bypass.png", 1.0f);

        proc.meters.inClip.store (true);
        proc.meters.cpuLoad.store (0.058f);
        proc.meters.correlation.store (0.86f);
        proc.meters.monoLossDb.store (-0.7f);
        editor->showDialScreen (VocalEraEditor::kMeter, false);
        settle (20);
        proc.meters.inClip.store (true);
        settle (3);
        ok &= write (*editor, "vocal-era-gui-meter.png", 1.0f);

        for (auto* id : { cb::pid::bypDrive, cb::pid::bypSmooth })
            if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
        proc.meters.inClip.store (false);
        editor->setUiScale (1.4f);
        editor->showDialScreen (VocalEraEditor::kEasy, false);
        settle (30);
        ok &= write (*editor, "vocal-era-gui-resized-140.png", 1.0f);
        editor->setUiScale (1.0f);
        settle (5);
        cb::PresetManager::userFolder().getChildFile ("My Vocals").deleteRecursively();
        pm.rescan();
    }

    proc.loadEra (0);
    editor->getEqScreen().select (-1);
    settle (30);
    ok &= write (*editor, "vocal-era-gui-kingston.png", 1.0f);

    proc.editorBeingDeleted (editor);
    ed.reset();
    return ok ? 0 : 2;
}
