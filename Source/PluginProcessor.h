#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VocalChain.h"
#include "dsp/UiSounds.h"
#include "dsp/KeyDetector.h"

class VocalEraProcessor : public juce::AudioProcessor
{
public:
    VocalEraProcessor();
    ~VocalEraProcessor() override = default;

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
    bool acceptsMidi() const override { return false; }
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
                           echoDuckDb { 0.0f }, spaceDuckDb { 0.0f }; // return ducking (<= 0 dB, GUI decays)
        std::atomic<bool> hostHasTempo { false }, hostPlaying { false };
    } meters;

private:
    void updateParams() noexcept;
    float getP (std::atomic<float>* p) const noexcept { return p->load (std::memory_order_relaxed); }

    cb::VocalChain chain;
    cb::dsp::KeyDetector keyDetector;
    cb::dsp::KeyResult keyResult;
    int keyCandidateIndex = -1, keyVersion = 0;
    cb::dsp::UiSounds uiSounds;
    std::atomic<bool> uiSoundsEnabled { true };
    std::atomic<int> tuneMaskAtomic { 0xFFF };
    std::unique_ptr<juce::PropertiesFile> globalSettings;
    cb::ChainParams params;
    std::atomic<int> currentEra { 2 };
    juce::AudioProcessorParameter* bypassParam = nullptr;
    juce::AudioBuffer<float> bypassDelay; // latency-matched bypass
    int bypassWritePos = 0;
    // TRACK/MIX switch: fade out (old mode), switch + report latency, fade in
    int modeFade = 0;            // 0 idle, 1 = fading in after a switch
    static constexpr int kModeFadeLen = 256;
    void applyTrackModeSwitch (float* const* ch, int nc, int n) noexcept;

    // cached raw parameter pointers (lock-free reads on the audio thread)
    struct Raw
    {
        std::atomic<float> *inTrim, *mic, *bypass, *mix, *output,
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
            *trackMode, *duckRelease;
    } raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalEraProcessor)
};
