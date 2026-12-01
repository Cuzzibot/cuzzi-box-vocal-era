#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VocalChain.h"
#include "dsp/UiSounds.h"
#include "dsp/KeyDetector.h"
#include "dsp/VocalAnalyzer.h"
#include "dsp/SmartTune.h"
#include "PresetManager.h"

class VocalEraProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VocalEraProcessor();
    ~VocalEraProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Cuzzi Box Vocal Era"; }
    bool acceptsMidi() const override { return true; } // TUNE: MIDI notes set the target / scale
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // Eras are loaded from the GUI keys, not as host programs: exposing them as
    // programs adds a hidden VST3 "program" parameter that hosts can automate,
    // which would silently overwrite the whole chain mid-song.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // Loads an era (whole chain). Message thread.
    void loadEra (int index);
    int getCurrentEra() const noexcept { return currentEra.load(); }

    juce::AudioProcessorValueTreeState apvts;

    // UI sounds (procedural). Played into the output only while the host
    // transport is stopped. The on/off switch is a global user setting.
    void triggerUiSound (cb::dsp::UiSounds::Type t) noexcept { if (uiSoundsEnabled.load()) uiSounds.trigger (t); }
    bool getUiSoundsEnabled() const noexcept { return uiSoundsEnabled.load(); }
    void setUiSoundsEnabled (bool shouldBeOn); // message thread, persists globally

    // Tune note mask (12 bits, bit 0 = C) - stored with the session. Message thread.
    int getTuneNoteMask() const;
    int getCustomNotes() const;          // the user's own scale (Custom)
    void setCustomNotes (int mask);
    // TAP tempo (used for synced echo when the host has no tempo)
    void tapTempo (double nowMs = -1.0);
    float getTapBpm() const noexcept { return tapBpm.load(); }
    int getMidiMask() const noexcept { return midiMaskAtomic.load(); } // 0 = no MIDI notes held
    void setTuneNoteMask (int mask);

    // AUTO KEY (message thread). Listens to the sidechain bus (the beat); with no
    // sidechain signal it falls back to the vocal input.
    void startKeyListening();
    bool isKeyListening() const noexcept { return keyDetector.isListening(); }
    float keySecondsCollected() const noexcept { return keyDetector.secondsCollected(); }
    float keySecondsWithSignal() const noexcept { return keyDetector.secondsWithSignal(); }
    int keySourceUsed() const noexcept { return keyDetector.sourceUsed(); } // 0 vocal, 1 sidechain
    const cb::dsp::KeyResult& finishKeyListening();     // analyses, stores, applies the best candidate
    const cb::dsp::KeyResult& getKeyResult() const noexcept { return keyResult; }
    void setKeyResult (const cb::dsp::KeyResult& r);    // tests / previews
    int getKeyCandidateIndex() const noexcept { return keyCandidateIndex; }
    // ANALYZE / "Make my vocal sound good" (message thread). Listens to the raw
    // vocal input, then sets gain staging, de-ess, low cut, tone, dynamics,
    // tune key and ducked space in one step that can be undone.
    void startAnalyze();
    bool isAnalyzing() const noexcept { return analyzer.isListening(); }
    float analyzeSecondsCollected() const noexcept { return analyzer.secondsCollected(); }
    float analyzeSecondsWithSignal() const noexcept { return analyzer.secondsWithSignal(); }
    const cb::dsp::AnalyzeStats& finishAnalyze();       // analyses + applies (if ok)
    void applyAnalyze (const cb::dsp::AnalyzeStats&);   // tests / previews
    bool canUndoAnalyze() const noexcept { return preAnalyzeState.isValid(); }
    void undoAnalyze();
    const cb::dsp::AnalyzeStats& getLastAnalyze() const noexcept { return lastAnalyze; }
    juce::String analyzeSummary() const;

    // SMART TUNE / AUTO-FIX (message thread). smartTuneTick() is driven by an
    // internal timer; tests call it directly.
    void smartTuneTick();
    const cb::dsp::SmartTune& getSmartTune() const noexcept { return smartTune; }
    void startTuneFix();                       // LISTEN & FIX: collect a take
    bool isTuneFixing() const noexcept { return smartTune.isCollecting(); }
    float tuneFixProgress() const noexcept;    // 0..1
    const cb::dsp::SmartTune::TakeResult& finishTuneFix(); // analyse + apply (if ok)
    bool canUndoTuneFix() const noexcept { return preTuneFixState.isValid(); }
    void undoTuneFix();
    const cb::dsp::SmartTune::TakeResult& getLastTuneFix() const noexcept { return lastTuneFix; }
    juce::String tuneFixSummary() const;
    juce::String autoFixStatus() const;        // indicator text, empty when idle

    // MONO check: sums the output to mono for listening (not saved, not automatable)
    void setMonoCheck (bool on) noexcept { monoCheck.store (on); }
    bool getMonoCheck() const noexcept { return monoCheck.load(); }

    // preset browser, A/B, undo/redo (message thread)
    cb::PresetManager& getPresets() noexcept { return *presets; }
    void restoreExtraState (const juce::ValueTree&);   // era, tune notes, custom scale from a snapshot
    juce::String diagnosticsReport() const;            // plain-text bug-report bundle

    // Starter presets (message thread)
    void loadStarterPreset (int index);
    int getCurrentPreset() const noexcept { return currentPreset.load(); }

    // GUIDE mode + first-run walkthrough. Guide state is saved with the
    // session; "first run done" is a global user setting.
    bool isGuideOn() const noexcept { return guideOn.load(); }
    void setGuideOn (bool on);
    bool isFirstRunDone() const;
    void setFirstRunDone (bool done);

    // live input stats for GUIDE suggestions (written by the audio thread)
    struct InputStats { std::atomic<float> peakDb { -100.0f }, rmsDb { -100.0f }, sibDb { -40.0f }; } inputStats;

    // latency the chain reports in MIX (false) or TRACK (true) mode at the current rate
    int getLatencyForMode (bool track) const noexcept { return chain.getLatencySamples (track); }
    void applyKeyCandidate (int index);                 // sets tuner key + scale (+ note mask)
    void cycleKeyCandidate();                           // AUTO KEY pressed again
    int keyResultVersion() const noexcept { return keyVersion; }

    // GUI meters / readouts (written by audio thread, read by GUI)
    struct Meters
    {
        std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, compGrDb { 0.0f },
                           deessGrDb { 0.0f }, resCutDb { 0.0f }, rideDb { 0.0f }, pitchIn { -1.0f }, pitchOut { -1.0f }, bpm { 120.0f }, echoMs { 375.0f },
                           tuneRefCents { 0.0f }, tuneAutoRefCents { 0.0f }, tuneAutoRefConf { 0.0f },
                           echoDuckDb { 0.0f }, spaceDuckDb { 0.0f }, // return ducking (<= 0 dB, GUI decays)
                           deessUiDb { 0.0f }, compUiDb { 0.0f }, limGrDb { 0.0f },     // detail-screen copies (>= 0 dB)
                           cpuLoad { 0.0f }, cpuPeak { 0.0f },      // share of the real-time budget (0..1+), smoothed / held
                           correlation { 1.0f }, monoLossDb { 0.0f }; // output L/R correlation, level change when summed to mono
        std::atomic<bool> inClip { false }, outClip { false };       // latched until the GUI clears them
        std::atomic<bool> hostHasTempo { false }, hostPlaying { false };
    } meters;

private:
    void updateParams() noexcept;
    void applyEasyMacros (cb::ChainParams&) const noexcept;
    float getP (std::atomic<float>* p) const noexcept { return p->load (std::memory_order_relaxed); }

    cb::VocalChain chain;
    cb::dsp::KeyDetector keyDetector;
    cb::dsp::KeyResult keyResult;
    int keyCandidateIndex = -1, keyVersion = 0;
    cb::dsp::UiSounds uiSounds;
    std::atomic<bool> uiSoundsEnabled { true };
    std::atomic<int> tuneMaskAtomic { 0xFFF }, midiMaskAtomic { 0 };
    std::atomic<float> tapBpm { 120.0f };
    std::array<double, 5> taps {};
    int numTaps = 0;
    std::array<bool, 128> midiHeld {};
    int midiLast = -1;
    void handleMidi (const juce::MidiBuffer&) noexcept;
    std::unique_ptr<juce::PropertiesFile> globalSettings;
    cb::ChainParams params;
    std::atomic<int> currentEra { 2 };
    juce::AudioProcessorParameter* bypassParam = nullptr;
    juce::AudioBuffer<float> bypassDelay; // latency-matched bypass
    int bypassWritePos = 0;
    cb::dsp::VocalAnalyzer analyzer;
    cb::dsp::AnalyzeStats lastAnalyze;
    void timerCallback() override;
    void setParamValue (const char* id, float value);
    cb::dsp::SmartTune smartTune;
    cb::dsp::SmartTune::TakeResult lastTuneFix;
    juce::ValueTree preTuneFixState;
    int preTuneFixMask = 0xFFF, smartTicks = 0;
    std::atomic<bool> smartReady { false };
    std::atomic<float> asSpeed { 0.0f }, asHuman { 0.0f }, asHyst { 0.62f }, asTrans { 0.0f };
    std::atomic<int> asMask { 0 };
    std::atomic<bool> asBreath { false };
    juce::ValueTree preAnalyzeState;
    int preAnalyzeMask = 0xFFF;
    std::atomic<int> currentPreset { -1 };
    std::atomic<bool> guideOn { false };
    std::atomic<bool> monoCheck { false };
    double preparedRate = 0.0; int preparedBlock = 0;
    std::unique_ptr<cb::PresetManager> presets;
    double sLL = 0.0, sRR = 0.0, sLR = 0.0, sM = 0.0; // correlation accumulators (audio thread)
    int corrCount = 0;
    void measureOutput (float* const* ch, int nc, int n) noexcept;
    cb::dsp::Biquad sibHp;
    float sibE = 0.0f, allE = 0.0f, rmsE = 0.0f, peakHold = 0.0f;
    void updateInputStats (const float* x, int n) noexcept;
    // TRACK/MIX switch: fade out (old mode), switch + report latency, fade in
    int modeFade = 0;            // 0 idle, 1 = fading in after a switch
    static constexpr int kModeFadeLen = 256;
    void applyTrackModeSwitch (float* const* ch, int nc, int n) noexcept;

    // cached raw parameter pointers (lock-free reads on the audio thread)
    struct Raw
    {
        std::atomic<float> *inTrim, *noise, *mic, *bypass, *mix, *output,
            *drive, *smooth, *tame, *smoothRes, *warmth, *presence, *air, *echo, *space, *width,
            *micProx, *micColor, *deessFreq, *deessRange, *resDepth, *resSpeed, *resSharp,
            *compMode, *compThresh, *compRatio, *compAttack, *compRelease,
            *satMode, *satMaxDrive, *satBias,
            *hpf, *warmFreq, *presFreq, *airFreq,
            *eq1Freq, *eq1Gain, *eq2Freq, *eq2Gain, *eq2Q, *eq3Freq, *eq3Gain, *eq3Q, *eq4Freq, *eq4Gain,
            *echoSync, *echoNote, *echoTime, *echoFeedback, *echoLowCut, *echoHighCut, *echoWow, *echoDuck,
            *spaceType, *spaceDecay, *spacePreDelay, *spaceDamp, *spaceDuck, *spaceLowCut,
            *dblDelay, *dblDetune, *widthMode, *widthLowCut,
            *ride, *rideTarget, *rideSpeed, *toneTilt,
            *tuneOn, *tuneSpeed, *tuneHumanize, *tuneRefMode, *tuneRefCents,
            *trackMode, *tuneAutoFix, *tuneMidi, *echoThrow, *harmony, *harmMode, *lowCpu, *byp[8], *limitOn, *limitCeiling, *duckRelease, *deessAuto, *deessSens, *deessMode, *deessListen, *sProtect, *easyClean, *easyWarm, *easyBig, *easySpace, *easyTune;
    } raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalEraProcessor)
};
