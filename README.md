# Cuzzi Box Vocal Era

An all-in-one vocal chain plug-in that moves through vocal eras, from 70s
Kingston dub to modern trap. Built for Isaacjacuzzi (Cuzzi Box), first target
DAW is Fender Studio Pro. C++ / JUCE 9, CMake.

![GUI](docs/vocal-era-gui.png)

**Phase 1 (this build):** full chain without pitch correction, chrome car-radio
GUI, era presets, VST3 (Linux verified), CI for macOS AU/VST3 and Windows VST3.
**Phase 2:** pitch correction (key/scale keyboard, live pitch graph, Speed +
Humanize, light-to-hard tune). The slot and GUI bay are already reserved.

## Signal chain

```
Input trim
 -> [Pitch correction slot - phase 2, pass-through now]
 -> Mic character model     (6 own designs: EQ voicing + proximity + harmonics)
 -> TAME       de-esser     (split-band, only the sibilant band is reduced)
 -> SMOOTH RES resonance tamer (12-band neighbour-comparison dynamic notches)
 -> SMOOTH     compressor   (Opto: RMS, soft knee, program-dependent release /
                             FET: peak, fast, tight knee, a touch of grit)
 -> DRIVE      saturation   (Tape / Tube / Console, 4x oversampled)
 -> Tone       Low cut, WARMTH shelf, PRESENCE bell, AIR shelf + 4-band EQ
 -> ECHO       tape echo    (tempo sync, glide, wow/flutter, filtered +
                             saturated feedback, auto-duck from dry vocal)
 -> SPACE      reverb       (Plate: diffused 8-line FDN / Spring: dispersive
                             allpass loop; auto-duck from dry vocal)
 -> WIDTH      doubler + M/S widener
 -> MIX (latency-aligned dry/wet) -> OUTPUT -> BYPASS (click-free crossfade)
```

### Macros vs Advanced
Each big knob is a macro. In the Advanced panel you set the destination
character of a stage, and the macro sweeps from "off" to that destination,
moving several internal values together:

| Macro | Moves |
| --- | --- |
| Drive | input drive, wet blend, output compensation |
| Smooth | threshold + ratio together, auto makeup (Advanced: mode, thresh, ratio, attack, release) |
| Tame | threshold + ratio of the de-esser (Advanced: freq, range) |
| Smooth Res | sensitivity + strength (Advanced: depth, speed, sharpness) |
| Warmth / Presence / Air | bipolar shelf/bell gains (Presence also cleans ~350 Hz when boosted) |
| Echo | return level + feedback scaling |
| Space | send level + decay scaling |
| Width | doubler level + side lift |

### Eras (load the full chain, tweak after)
70s Kingston Dub, 80s Soul, 90s R&B, 2000s (Neptunes/Timbaland lane), Modern
Trap (Yeat/Huncho lane). Artist names are internal style references only.
The tables are in `Source/Eras.cpp`.

### Mic models (our own voicings)
Vintage Tube Condenser, Ribbon, 70s Dynamic, Broadcast Dynamic, Modern
Bright Condenser, Phone. See `Source/dsp/MicModel.h`.

## Engineering notes
* Real-time safe: no allocations, locks or logging in `processBlock`. All
  buffers are sized in `prepareToPlay`. Parameters are read from APVTS atomics.
  Host blocks larger than the prepared size are split.
* Parameter smoothing: per-sample gain smoothing, plus filter coefficients
  recomputed every 32 samples from smoothed (log-frequency) values.
* Latency: oversampler latency (6 samples @ 48 kHz, integer) is reported via
  `setLatencySamples`. The dry path for Mix/Bypass is delayed to match, and
  the host-bypass path (`processBlockBypassed`) is delayed too.
* State: APVTS XML (+ current era) in `get/setStateInformation`.
* Layouts: mono->mono and stereo->stereo.
* Safety: any non-finite sample triggers a silent reset of the chain.
* Eras are not exposed as host programs on purpose. A VST3 program parameter
  could be automated and overwrite the whole chain mid-song.

## Build

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Options: `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE` to use a local JUCE
9.0.6 checkout. `-DCUZZI_BUILD_SNAPSHOT=ON` builds the dev tools
(`CuzziSnapshot` renders GUI PNGs into docs/, `CuzziDspCheck` runs offline
DSP checks). See `scripts/build-linux.sh` and `scripts/run-pluginval.sh`.

Artefacts: `build/CuzziBoxVocalEra_artefacts/Release/{VST3,AU,Standalone}`.
CI: `.github/workflows/build.yml` (macOS universal AU+VST3, Windows VST3,
Linux VST3, pluginval strictness 10 + auval on each).

## Verification (Linux dev box)
* Build: no errors, no warnings in project code.
* pluginval 1.0.4, strictness 10, VST3: **SUCCESS** (report in `docs/pluginval/`).
* CuzziDspCheck: latency alignment, every era x mono/stereo, mic/sat/comp/
  reverb sweeps, extreme + random parameter fuzz with odd block sizes, all
  finite and bounded. About 3% of one core for stereo 48 kHz (Modern Trap).

## Stubbed / rough in phase 1
* Pitch correction: slot + GUI bay only (phase 2). Dial "KEY" readout is a placeholder.
* Sound voicing (mic curves, era tables, macro curves, gain staging) is a
  first pass written from engineering targets, not yet tuned by ear on real
  vocals. Some eras run a few dB hotter than the input. Needs Ike's ears.
* Reverbs and tape echo are solid but basic (no tape hiss/age, the spring is
  a simplified model). Echo filter coefficients update per block, so very fast
  automation of echo filters can zipper slightly.
* Mic harmonic shaper runs at base rate (light amounts, some aliasing possible when Color is pushed).
* GUI: fixed size 1000x740 (no resize/zoom yet), system fonts (looks a bit
  different per OS), meters are peak-hold style. No preset save/browse beyond the host's own.
* No installer, no code signing/notarisation (CI does ad-hoc signing only).
* See LICENSE-NOTES.md before any commercial release.
