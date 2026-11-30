// Headless GUI snapshot tool: renders the editor to PNGs for docs/.
// Usage: CuzziSnapshot <output-dir>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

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

    proc.loadEra (2);                  // 90s R&B
    settle (10);
    editor->getEqScreen().select (3);  // show a band readout
    settle (25);
    ok &= write (*editor, "vocal-era-gui.png", 1.0f);
    ok &= write (*editor, "vocal-era-gui@2x.png", 2.0f);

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

    editor->startAutoKey();
    settle (60);
    ok &= write (*editor, "vocal-era-gui-autokey.png", 1.0f);

    editor->showDialScreen (VocalEraEditor::kEq, false);
    editor->setAdvancedVisible (true);
    settle (3);
    ok &= write (*editor, "vocal-era-gui-advanced.png", 1.0f);
    editor->setAdvancedVisible (false);

    proc.loadEra (0);
    editor->getEqScreen().select (-1);
    settle (30);
    ok &= write (*editor, "vocal-era-gui-kingston.png", 1.0f);

    proc.editorBeingDeleted (editor);
    ed.reset();
    return ok ? 0 : 2;
}
