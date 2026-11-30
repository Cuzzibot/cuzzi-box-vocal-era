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

    bool ok = write (*editor, "vocal-era-gui.png", 1.0f);
    ok &= write (*editor, "vocal-era-gui@2x.png", 2.0f);
    editor->setAdvancedVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    ok &= write (*editor, "vocal-era-gui-advanced.png", 1.0f);

    editor->setAdvancedVisible (false);
    editor->setWidthDetailVisible (true);
    for (int i = 0; i < 5; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    ok &= write (*editor, "vocal-era-gui-width-detail.png", 1.0f);
    editor->setWidthDetailVisible (false);

    proc.loadEra (0);
    editor->setAdvancedVisible (false);
    for (int i = 0; i < 20; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    ok &= write (*editor, "vocal-era-gui-kingston.png", 1.0f);

    proc.editorBeingDeleted (editor);
    ed.reset();
    return ok ? 0 : 2;
}
