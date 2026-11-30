#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class VocalEraProcessor;

namespace cb::ui
{
// The backlit amber "tuning dial" window: an era scale with a sliding needle
// (like a radio band scale), plus BPM / KEY / echo readouts and IN / OUT /
// GR meters. KEY is reserved for the phase-2 pitch module.
class AmberDial : public juce::Component, private juce::Timer
{
public:
    explicit AmberDial (VocalEraProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    VocalEraProcessor& proc;
    float needle = -1.0f;      // animated needle position (era units)
    float inDb = -60.0f, outDb = -60.0f, grDb = 0.0f, dsDb = 0.0f, resDb = 0.0f;
    float bpm = 120.0f, echoMs = 375.0f;
    bool hostTempo = false;
};
} // namespace cb::ui
