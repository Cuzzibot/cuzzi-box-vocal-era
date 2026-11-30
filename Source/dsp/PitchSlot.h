#pragma once

#include "DspUtil.h"

namespace cb::dsp
{
// PHASE 2 SLOT: pitch correction (key/scale, Speed, Humanize, hard-tune).
// It sits right after the input trim so everything downstream (mic model,
// dynamics, saturation, FX) hears the corrected voice. For phase 1 it is a
// transparent pass-through with zero latency; when the real tuner lands it
// reports its own latency here and VocalChain adds it to the total.
class PitchSlot
{
public:
    void prepare (double /*sampleRate*/, int /*maxBlock*/) {}
    void reset() noexcept {}
    int getLatencySamples() const noexcept { return 0; }
    void process (float* const* /*ch*/, int /*numCh*/, int /*n*/) noexcept {}

    // Pitch readout for the GUI dial (phase 2). -1 = no pitch detected.
    float getDetectedMidiNote() const noexcept { return -1.0f; }
};
} // namespace cb::dsp
