#pragma once

#include "DspUtil.h"
#include <atomic>

namespace cb::dsp
{
// Procedural UI sounds (no samples): knob detent ticks, chunky key clunks and
// a soft warm-up hum when the panel opens. The GUI calls trigger() (lock-free
// atomics); the audio thread renders and mixes them into the plug-in output.
// The processor only calls render() while the host transport is stopped and
// the user hasn't muted UI sounds.
class UiSounds
{
public:
    enum Type { Tick = 0, Clunk = 1, Hum = 2 };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        tickBp.set (FType::BandPass, sr, 3200.0, 2.5);
        clunkLp.set (FType::LowPass, sr, 900.0, 0.8);
        humLp.set (FType::LowPass, sr, 700.0, 0.7);
        reset();
    }

    void reset() noexcept
    {
        tickEnv = clunkEnv = clunkClick = 0.0f;
        humPos = -1;
        tickBp.reset(); clunkLp.reset(); humLp.reset();
        samplesSinceTick = 100000;
    }

    // any thread (GUI)
    void trigger (Type t) noexcept { pending[(size_t) t].fetch_add (1, std::memory_order_relaxed); }

    // drop queued sounds without playing them (e.g. transport running)
    void discardPending() noexcept { for (auto& p : pending) p.store (0, std::memory_order_relaxed); }

    // audio thread: adds the UI sounds into the buffer (mono -> all channels)
    void render (float* const* ch, int numCh, int n) noexcept
    {
        if (pending[Tick].exchange (0) > 0 && samplesSinceTick > (int) (0.015f * sr))
        {
            tickEnv = 1.0f; samplesSinceTick = 0;
            tickPitch = 2600.0f + 900.0f * rand01();
        }
        if (pending[Clunk].exchange (0) > 0)
        {
            clunkEnv = 1.0f; clunkClick = 1.0f; clunkPhase = 0.0f; clunkTime = 0;
        }
        if (pending[Hum].exchange (0) > 0) humPos = 0;

        const bool idle = tickEnv < 1.0e-4f && clunkEnv < 1.0e-4f && clunkClick < 1.0e-4f && humPos < 0;
        if (idle) { samplesSinceTick += n; return; }

        const float tickDecay = std::exp (-1.0f / (0.0035f * sr));
        const float clunkDecay = std::exp (-1.0f / (0.045f * sr));
        const float clickDecay = std::exp (-1.0f / (0.004f * sr));
        const int humLen = (int) (1.6f * sr);
        tickBp.set (FType::BandPass, sr, tickPitch, 2.5);

        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;

            // detent tick: tiny band-passed noise burst (~ -34 dBFS)
            if (tickEnv > 1.0e-4f)
            {
                s += tickBp.process ((rand01() * 2.0f - 1.0f) * tickEnv, 0) * 0.09f;
                tickEnv *= tickDecay;
            }

            // mechanical clunk: pitch-dropping low thump + latch click (~ -22 dBFS)
            if (clunkEnv > 1.0e-4f || clunkClick > 1.0e-4f)
            {
                const float t = (float) clunkTime++ / sr;
                const float f = 70.0f + 120.0f * std::exp (-t * 60.0f);
                clunkPhase += 2.0f * kPi * f / sr;
                if (clunkPhase > 2.0f * kPi) clunkPhase -= 2.0f * kPi;
                const float body = std::sin (clunkPhase) * clunkEnv;
                const float click = clunkLp.process ((rand01() * 2.0f - 1.0f) * clunkClick, 0);
                s += 0.06f * body + 0.10f * click;
                clunkEnv *= clunkDecay;
                clunkClick *= clickDecay;
            }

            // warm-up hum: valve-radio style 50/100/150 Hz rising then fading (~ -38 dBFS)
            if (humPos >= 0)
            {
                const float t = (float) humPos / sr;
                const float rise = 1.0f - std::exp (-t * 3.0f);
                const float fall = humPos > humLen - (int) (0.6f * sr) ? (float) (humLen - humPos) / (0.6f * sr) : 1.0f;
                const float env = rise * std::max (0.0f, fall);
                const float w = 2.0f * kPi * t;
                const float tone = std::sin (w * 50.0f) + 0.5f * std::sin (w * 100.0f + 0.3f) + 0.25f * std::sin (w * 150.0f + 1.1f);
                const float hiss = humLp.process ((rand01() * 2.0f - 1.0f), 0) * 0.15f;
                s += 0.012f * env * (tone + hiss);
                if (++humPos >= humLen) humPos = -1;
            }

            for (int c = 0; c < numCh; ++c) ch[c][i] += s;
        }
        samplesSinceTick += n;
    }

private:
    float rand01() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (seed >> 8) * (1.0f / 16777216.0f);
    }

    float sr = 44100.0f;
    std::array<std::atomic<int>, 3> pending {};
    float tickEnv = 0.0f, tickPitch = 3000.0f, clunkEnv = 0.0f, clunkClick = 0.0f, clunkPhase = 0.0f;
    int clunkTime = 0, humPos = -1, samplesSinceTick = 100000;
    unsigned int seed = 22222u;
    Biquad tickBp, clunkLp, humLp;
};
} // namespace cb::dsp
