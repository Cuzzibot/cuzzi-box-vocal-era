#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

namespace cb::dsp
{
// Click-free per-section bypass. begin() keeps a copy of the section input
// (optionally delayed to match the section's own latency, e.g. DRIVE's
// oversampling filters); end() crossfades processed -> kept over 20 ms.
// When fully bypassed the caller may skip the section to save CPU.
class SectionBypass
{
public:
    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        sm.reset (sampleRate, 0.02);
        sm.setCurrentAndTargetValue (0.0f);
        keep.setSize (numChannels, maxBlock, false, true, false);
        for (auto& d : dl) d.assign (kDelay, 0.0f);
        pos = 0;
    }
    void reset() { for (auto& d : dl) std::fill (d.begin(), d.end(), 0.0f); sm.setCurrentAndTargetValue (sm.getTargetValue()); }

    // true = the section can be skipped this block (fully bypassed, not fading)
    bool begin (const float* const* ch, int nc, int n, bool bypassed, int delay = 0) noexcept
    {
        sm.setTargetValue (bypassed ? 1.0f : 0.0f);
        delay = juce::jlimit (0, kDelay - 1, delay);
        const int p0 = pos;
        for (int c = 0; c < nc; ++c)
        {
            auto* k = keep.getWritePointer (c);
            if (delay == 0) { juce::FloatVectorOperations::copy (k, ch[c], n); continue; }
            auto& d = dl[(size_t) c];
            int p = p0;
            for (int i = 0; i < n; ++i)
            {
                d[(size_t) p] = ch[c][i];
                k[i] = d[(size_t) ((p - delay + kDelay) & (kDelay - 1))];
                p = (p + 1) & (kDelay - 1);
            }
        }
        if (delay > 0) pos = (p0 + n) & (kDelay - 1);
        return bypassed && ! sm.isSmoothing() && delay == 0;
    }

    void end (float* const* ch, int nc, int n) noexcept
    {
        if (! sm.isSmoothing())
        {
            if (sm.getTargetValue() < 0.5f) return;
            for (int c = 0; c < nc; ++c) juce::FloatVectorOperations::copy (ch[c], keep.getReadPointer (c), n);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float b = sm.getNextValue();
            for (int c = 0; c < nc; ++c) ch[c][i] += b * (keep.getSample (c, i) - ch[c][i]);
        }
    }

private:
    static constexpr int kDelay = 256; // power of two, > any section latency
    juce::SmoothedValue<float> sm;
    juce::AudioBuffer<float> keep;
    std::array<std::vector<float>, 2> dl;
    int pos = 0;
};
} // namespace cb::dsp
