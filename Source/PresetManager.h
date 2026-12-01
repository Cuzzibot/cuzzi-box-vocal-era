#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

class VocalEraProcessor;

namespace cb
{
// Message-thread workflow state: the preset browser list (factory + user
// files), A/B slots and the undo/redo history.
//
// Undo only records the user's own edits: a change is committed when a
// parameter gesture (knob drag, key press, preset load) ends and things have
// settled for 250 ms. Changes with no gesture (host automation) just move the
// baseline, so playing back automation never fills the history.
class PresetManager : private juce::AudioProcessorListener
{
public:
    explicit PresetManager (VocalEraProcessor&);
    ~PresetManager() override;

    // ---- browser ---------------------------------------------------------
    struct Entry
    {
        juce::String name, category;
        bool factory = true;
        int factoryIndex = -1;      // starter preset index
        juce::File file;            // user preset file
    };
    void rescan();                                   // re-read the user folder
    const std::vector<Entry>& entries() const noexcept { return list; }
    juce::StringArray categories() const;            // in list order, unique
    int currentIndex() const noexcept { return current; }  // -1 = custom
    juce::String currentName() const;
    juce::String currentCategory() const;
    bool isModified() const;                         // edited since the preset was loaded
    void load (int entryIndex);
    void step (int delta);                           // next / previous across the whole list
    juce::Result saveUser (const juce::String& name, const juce::String& category);
    bool deleteUser (int entryIndex);
    static juce::File userFolder();
    static constexpr const char* kExtension = ".cbvpreset";

    // ---- A/B ------------------------------------------------------------
    int getActiveSlot() const noexcept { return slot; }      // 0 = A, 1 = B
    void selectSlot (int which);
    void copyToOtherSlot();

    // ---- undo / redo ------------------------------------------------------
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }
    void undo();
    void redo();
    int undoDepth() const noexcept { return (int) undoStack.size(); }

    void tick();                 // called at ~20 Hz on the message thread
    void noteStateRestored();    // after setStateInformation: new baseline, no history

    // snapshot helpers (also used by tests)
    juce::ValueTree capture() const;
    void restore (const juce::ValueTree&);

private:
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override;
    std::vector<float> values() const;
    static bool same (const std::vector<float>&, const std::vector<float>&);
    void pushUndo (juce::ValueTree t);

    VocalEraProcessor& proc;
    std::vector<Entry> list;
    int current = -1;
    std::vector<float> loadedValues;   // values right after the current preset loaded
    juce::ValueTree slots[2];
    int slot = 0;

    std::vector<juce::ValueTree> undoStack, redoStack;
    static constexpr size_t kMaxUndo = 64;
    juce::ValueTree baseline;
    std::vector<float> baselineValues;
    int gestures = 0;
    bool pending = false, restoring = false;
    double lastGestureEnd = 0.0;
};
} // namespace cb
