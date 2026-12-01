#pragma once

#include "DspUtil.h"
#include <juce_dsp/juce_dsp.h>
#include <memory>

namespace cb::dsp
{
// DRIVE: oversampled (8x polyphase IIR in both MIX and TRACK - the IIR's
// latency is only a few samples; worst alias at DRIVE 100 is -58 dB @48 kHz)
// saturation with
// three flavours:
//   Tape    - symmetric soft compression with a pre/de-emphasis tilt
//   Tube    - biased (asymmetric) curve for even harmonics
//   Console - firmer cubic clipper, odd harmonics, stays tight
// The Drive macro raises input drive, blends the stage in from zero and
// compensates output level so turning it up adds colour, not just volume.
class Saturation
{
public:
    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        numCh = std::max (1, numChannels);
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numCh, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler->initProcessing ((size_t) maxBlock);
        oversamplerLow = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numCh, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplerLow->initProcessing ((size_t) maxBlock);
        const float osRate = (float) sampleRate * 8.0f; // both modes: 8x polyphase IIR (low latency)
        driveSm.reset (osRate, 0.03);
        wetSm.reset (osRate, 0.03);
        compSm.reset (osRate, 0.03);
        biasSm.reset (osRate, 0.05);
        emphasis.set (FType::HighShelf, sampleRate, 3000.0, 0.7, 4.0);
        deemphasis.set (FType::HighShelf, sampleRate, 3000.0, 0.7, -4.0);
        dc.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        if (oversampler) oversampler->reset();
        if (oversamplerLow) oversamplerLow->reset();
        emphasis.reset(); deemphasis.reset(); dc.reset();
        driveSm.setCurrentAndTargetValue (driveSm.getTargetValue());
        wetSm.setCurrentAndTargetValue (wetSm.getTargetValue());
        compSm.setCurrentAndTargetValue (compSm.getTargetValue());
        biasSm.setCurrentAndTargetValue (biasSm.getTargetValue());
    }

    int getLatencySamples() const noexcept { return getLatencySamples (lowLatency); }
    int getLatencySamples (bool low) const noexcept
    {
        auto* os = low ? oversamplerLow.get() : oversampler.get();
        return os ? (int) std::lround (os->getLatencyInSamples()) : 0;
    }
    // audio thread, between blocks; no allocation
    void setLowLatency (bool low) noexcept
    {
        if (low == lowLatency) return;
        lowLatency = low;
        if (auto* os = low ? oversamplerLow.get() : oversampler.get()) os->reset();
    }

    void process (juce::dsp::AudioBlock<float>& block, float amount01, int mode, float maxDriveDb, float bias01) noexcept
    {
        const int n = (int) block.getNumSamples();
        const int chs = std::min ((int) block.getNumChannels(), numCh);
        const float driveDb = amount01 * maxDriveDb;
        driveSm.setTargetValue (dbToGain (driveDb));
        wetSm.setTargetValue (clamp01 (amount01 * 4.0f));
        compSm.setTargetValue (dbToGain (-driveDb * (mode == 1 ? 0.7f : 0.78f)));
        biasSm.setTargetValue (bias01 * 0.35f);

        // tape: pre-emphasis so highs saturate a little earlier, undone after
        if (mode == 0)
            for (int c = 0; c < chs; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                for (int i = 0; i < n; ++i) d[i] = emphasis.process (d[i], c);
            }

        auto sub = block.getSubsetChannelBlock (0, (size_t) chs);
        auto& os = lowLatency ? *oversamplerLow : *oversampler;
        auto up = os.processSamplesUp (sub);
        const int un = (int) up.getNumSamples();

        for (int i = 0; i < un; ++i)
        {
            const float drive = driveSm.getNextValue();
            const float wet = wetSm.getNextValue();
            const float comp = compSm.getNextValue();
            const float b = biasSm.getNextValue();
            const float tb = fastTanh (b);
            for (int c = 0; c < chs; ++c)
            {
                float* d = up.getChannelPointer ((size_t) c);
                const float x = d[i];
                const float p = x * drive;
                float y;
                switch (mode)
                {
                    case 1:  y = fastTanh (p + b) - tb; break;                 // tube
                    case 2:  { const float q = std::clamp (p, -1.5f, 1.5f);   // console
                               y = q - (4.0f / 27.0f) * q * q * q; } break;
                    default: y = fastTanh (p * 0.9f) * 1.1f; break;            // tape
                }
                d[i] = x + wet * (y * comp - x);
            }
        }

        os.processSamplesDown (sub);

        for (int c = 0; c < chs; ++c)
        {
            auto* d = block.getChannelPointer ((size_t) c);
            for (int i = 0; i < n; ++i)
            {
                float y = d[i];
                if (mode == 0) y = deemphasis.process (y, c);
                d[i] = dc.process (y, c);
            }
        }
    }

private:
    int numCh = 2;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler, oversamplerLow;
    bool lowLatency = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> driveSm { 1.0f }, compSm { 1.0f };
    juce::SmoothedValue<float> wetSm, biasSm;
    Biquad emphasis, deemphasis;
    DcBlocker dc;
};
} // namespace cb::dsp
