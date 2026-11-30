#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VocalChain.h"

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

    // GUI meters / readouts (written by audio thread, read by GUI)
    struct Meters
    {
        std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, compGrDb { 0.0f },
                           deessGrDb { 0.0f }, resCutDb { 0.0f }, bpm { 120.0f }, echoMs { 375.0f };
        std::atomic<bool> hostHasTempo { false };
    } meters;

private:
    void updateParams() noexcept;
    float getP (std::atomic<float>* p) const noexcept { return p->load (std::memory_order_relaxed); }

    cb::VocalChain chain;
    cb::ChainParams params;
    std::atomic<int> currentEra { 2 };
    juce::AudioProcessorParameter* bypassParam = nullptr;
    juce::AudioBuffer<float> bypassDelay; // latency-matched bypass
    int bypassWritePos = 0;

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
            *spaceType, *spaceDecay, *spacePreDelay, *spaceDamp, *spaceDuck,
            *dblDelay, *dblDetune, *widthMode, *widthLowCut;
    } raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalEraProcessor)
};
