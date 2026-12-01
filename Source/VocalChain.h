#pragma once
#include <array>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/DspUtil.h"
#include "dsp/PitchSlot.h"
#include "dsp/NoiseGate.h"
#include "dsp/MicModel.h"
#include "dsp/Dynamics.h"
#include "dsp/Saturation.h"
#include "dsp/Tone.h"
#include "dsp/Ducker.h"
#include "dsp/TapeEcho.h"
#include "dsp/Space.h"
#include "dsp/Width.h"
#include "dsp/Rider.h"
#include "dsp/Limiter.h"
#include "dsp/Harmony.h"
#include "dsp/SectionBypass.h"

namespace cb
{
// Per-block snapshot of every control the chain needs (already in DSP units).
struct ChainParams
{
    float inTrimDb = 0.0f;
    float noise = 0.18f; // 0 = off, 1 = max threshold
    float ride = 0.35f, rideTarget = -18.0f, rideSpeed = 0.5f;
    bool tuneOn = false; int tuneMask = 0xFFF; float tuneSpeed = 8.8f, tuneHumanize = 0.10f; // retune ms, humanize 0-1 (from tightness)
    int tuneRefMode = 0; float tuneRefCents = 0.0f; // 0 A440, 1 auto (from the singer), 2 manual
    int   mic = 0;      float micProx = 0.5f, micColor = 0.5f;
    bool limitOn = true, echoThrow = false; float limitCeilingDb = -1.0f;
    float harmony = 0.0f; int harmMode = 0;
    enum Sec { sMic = 0, sTame, sSmooth, sDrive, sTone, sEcho, sSpace, sWidth, numSecs };
    std::array<bool, numSecs> secBypass {};
    bool lowCpu = false;   // LOW CPU: no harmony / resonance tamer, control-rate reverb modulation
    float tame = 0.3f,  deessFreq = 6500.0f, deessRange = 10.0f, deessSens = 0.5f;
    bool deessAuto = true, deessNarrow = false, deessListen = false, sProtect = true;
    float smoothRes = 0.25f, resDepth = 8.0f, resSpeed = 0.5f, resSharp = 0.5f;
    float smooth = 0.4f; int compMode = 0; // 0 Opto, 1 FET, 2 Vox
    float compThresh = -24.0f, compRatio = 4.0f, compAttack = 10.0f, compRelease = 150.0f;
    float drive = 0.25f; int satMode = 0; float satMaxDrive = 24.0f, satBias = 0.3f;
    dsp::ToneParams tone;
    float echo = 0.15f, echoMs = 375.0f, echoFeedback = 0.35f, echoLowCut = 200.0f, echoHighCut = 4500.0f,
          echoWow = 0.25f, echoDuck = 0.35f;
    float space = 0.25f; int spaceType = 0;
    float spaceDecay = 1.8f, spacePreDelay = 20.0f, spaceDamp = 0.4f, spaceDuck = 0.35f, spaceLowCut = 120.0f, duckReleaseMs = 250.0f;
    float width = 0.35f, dblDelay = 12.0f, dblDetune = 9.0f, widthLowCut = 250.0f; int widthMode = 0;
    float mix = 1.0f, outputDb = 0.0f;
    bool bypass = false;
};

struct ChainMeters
{
    float inPeak = 0.0f, outPeak = 0.0f, compGrDb = 0.0f, deessGrDb = 0.0f, resCutDb = 0.0f, rideDb = 0.0f;
    float pitchIn = -1.0f, pitchOut = -1.0f;   // MIDI note numbers, -1 = unvoiced
    float tuneRefCents = 0.0f, tuneAutoRefCents = 0.0f, tuneAutoRefConf = 0.0f;
    float echoDuckDb = 0.0f, spaceDuckDb = 0.0f; // return gain reduction (<= 0)
    float limGrDb = 0.0f;                        // final limiter (>= 0)
};

// The whole Vocal Era signal path. Order (phase 1):
//  input trim -> NOISE (one-knob suppressor) -> TUNE (pitch correction) -> Ride -> mic model -> Tame (de-ess)
//  -> Smooth Res (resonance tamer) -> Smooth (comp) -> Drive (4x OS sat)
//  -> Tone/EQ -> Echo (ducked) -> Space (ducked) -> Width (micro-shift /
//  doubler / wide) -> Mix -> Output
class VocalChain
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    int getLatencySamples() const noexcept { return latency; }
    dsp::PitchSlot& getPitch() noexcept { return pitch; }
    const dsp::PitchSlot& getPitch() const noexcept { return pitch; }
    int getLatencySamples (bool track) const noexcept { return track ? latencyLow : latencyFull; }
    int getMaxLatencySamples() const noexcept { return std::max (latencyLow, latencyFull); }
    // TRACK (low-latency) mode: TUNE uses its 4.5 ms variant and DRIVE 2x
    // oversampling; everything else is already latency-free. Audio thread only,
    // between blocks (no allocation). The caller fades around the switch.
    void setTrackMode (bool track) noexcept;
    bool isTrackMode() const noexcept { return trackMode; }
    int getMaxBlockSize() const noexcept { return maxBlock; }

    // numSamples must be <= maxBlockSize (the processor splits larger blocks)
    void process (float* const* channels, int numChannels, int numSamples, const ChainParams& p, ChainMeters& meters) noexcept;

private:
    double sr = 44100.0;
    int maxBlock = 512, numCh = 2, latency = 0, latencyFull = 0, latencyLow = 0, chainLatency = 0, chainFull = 0, chainLow = 0;
    dsp::TruePeakLimiter limiter;
    dsp::Harmony harm;
    std::array<dsp::SectionBypass, ChainParams::numSecs> byp;
    juce::AudioBuffer<float> harmBuf;
    std::vector<float> harmIn;
    bool trackMode = false;

    dsp::NoiseSuppressor noise;
    dsp::PitchSlot pitch;
    dsp::Rider rider;
    dsp::MicModel mic;
    dsp::DeEsser deesser;
    dsp::ResonanceTamer res;
    dsp::Compressor comp;
    dsp::Saturation sat;
    dsp::Tone tone;
    dsp::DuckKey duckKey;
    dsp::TapeEcho echo;
    dsp::Space space;
    dsp::Width width;

    std::array<dsp::DelayLine, 2> dryLine;
    juce::AudioBuffer<float> dryBuf, fxIn, echoBuf;
    std::vector<float> key, sibEvent, sibKey;
    dsp::DelayLine preTune; // mono pre-TUNE copy -> TAME lookahead key

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> trimSm { 1.0f }, outSm { 1.0f };
    juce::SmoothedValue<float> mixSm, bypassSm;
};
} // namespace cb
