# Cuzzi Box Vocal Era

An all-in-one vocal chain plug-in that moves through vocal eras, from 70s
Kingston dub to modern trap. Built for Isaacjacuzzi (Cuzzi Box), first target
DAW is Fender Studio Pro. C++ / JUCE 9, CMake.

![GUI](docs/vocal-era-gui.png)

**This build:** full chain including a first real pitch corrector (TUNE),
"car radio v2" chrome GUI with screen modes (boot, clickable 8-band EQ,
meters, section details, TUNE with live pitch trace), era presets, VST3
(Linux verified), CI for macOS AU/VST3 and Windows VST3.
**Next:** Auto Key detection (the AUTO KEY key is UI-only for now), tune
voicing by ear. Offline listening-test renders live in `docs/audio-tests/`.

### The panel
* **6 big knobs:** MIC (steps through the 6 mic models), DRIVE, SMOOTH |
  TONE (dark/bright tilt), ECHO, SPACE. **Deck row:** INPUT, RIDE (vocal
  rider), WIDTH, MIX, OUTPUT, red jewel = power/bypass, speaker = UI sounds.
* Click a knob's label to open its detail in the screen (MIC, DRIVE, SMOOTH
  incl. mode Opto/FET/Vox + Tame + Res, TONE, ECHO, SPACE, RIDE, WIDTH). BACK or
  ESC returns.
* **Screen modes:** boot screen on open, EQ (home), METER, TUNE, ADV
  (full Advanced panel). Tabs sit top-left in the screen.
* **EQ screen:** the real response curve of the tone section with 8 draggable
  nodes (Low Cut, Warmth, EQ1-4, Presence, Air). Drag = freq/gain, Shift =
  fine, wheel = Q on EQ2/EQ3, double-click = flat.
* **Era keys** latch (the active era stays pressed down). TUNE / AUTO KEY are
  the two round chrome buttons beside them.
* **UI sounds:** detent ticks, key clunks, warm-up hum (procedural, only while
  the transport is stopped; speaker key mutes them globally).
* The skin is a separate layer (`Source/gui/RadioSkin.*`, `Render.*`,
  `Layout.h`): a procedural renderer lights height fields of every chrome /
  bakelite part against an HDR studio environment (reflection vectors,
  Fresnel, AO, brushing, micro-scratches, patina). Rendered once per scale.

## Signal chain

```
Input trim
 -> TUNE       pitch correction (YIN detection, key/scale snap, Speed = how
                             fast the note centre is pulled in, Humanize = spare
                             small drift; pitch-synchronous delay-line shifter)
 -> RIDE       vocal rider  (slow gain riding toward a target, +/- range,
                             frozen in silence so it never pumps the room up)
 -> Mic character model     (6 own designs: EQ voicing + proximity + harmonics)
 -> TAME       de-esser     (split-band, only the sibilant band is reduced)
 -> SMOOTH RES resonance tamer (12-band neighbour-comparison dynamic notches)
 -> SMOOTH     compressor   (Opto: RMS, soft knee, program-dependent release /
                             FET: peak, fast, tight knee, a touch of grit /
                             VOX: one-knob leveller, auto makeup, gated
                             release, downward expander, soft-knee limiter)
 -> DRIVE      saturation   (Tape / Tube / Console, 8x oversampled)
 -> Tone       TONE tilt + Low cut, WARMTH shelf, PRESENCE bell, AIR shelf + 4-band EQ
 -> ECHO       tape echo    (tempo sync, glide, wow/flutter, filtered +
                             saturated feedback, auto-duck from dry vocal)
 -> SPACE      reverb       (Plate: diffused 8-line FDN / Spring: dispersive
                             allpass loop; auto-duck from dry vocal)
 -> WIDTH      Micro Shift (dual +/- cents voices) / Doubler / Wide (M/S)
 -> MIX (latency-aligned dry/wet) -> OUTPUT -> safety ceiling (soft knee
    above -1 dBFS, never over 0 dBFS) -> BYPASS (click-free crossfade)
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
| Width | Micro Shift / Doubler / Wide amount (Advanced: mode, detune, delay, tone) |
| Ride | rider range + follow speed (Advanced: target, speed) |
| Tone | tilt: low shelf down + high shelf up (or the reverse) around ~1 kHz |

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
* Latency: 16 ms TUNE look-behind (768 samples @ 48 kHz) + oversampler and
  width latency = 774 samples @ 48 kHz (16.1 ms), constant whether TUNE is on or off,
  reported via `setLatencySamples`. The dry path for Mix/Bypass is delayed to match, and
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
* CuzziDspCheck: TUNE (20-cent-sharp A4 lands on 440 Hz at hard and medium
  speed, no discontinuities; tune-off path is a pure delay), Vox level-hold / limiter / expander, rider range, micro-shift
  pitch accuracy + mono compatibility, latency alignment, every era x mono/stereo, mic/sat/comp/
  reverb sweeps, extreme + random parameter fuzz with odd block sizes, all
  finite and bounded. About 3% of one core for stereo 48 kHz (Modern Trap).

## Stubbed / rough in phase 1
* Pitch correction is a first version: held notes land within ~4-7 cents,
  but note transitions at hard snap and very breathy/low notes need listening.
  Auto Key is not implemented yet. The KEY readout shows the TUNE key/scale setting.
* Sound voicing (mic curves, era tables, macro curves, gain staging) is a
  first pass written from engineering targets, not yet tuned by ear on real
  vocals. Some eras run a few dB hotter than the input. Needs Ike's ears.
* Reverbs and tape echo are solid but basic (no tape hiss/age, the spring is
  a simplified model). Echo filter coefficients update per block, so very fast
  automation of echo filters can zipper slightly.
* Mic harmonic shaper runs at base rate but only on a copy band-limited below
  fs/6, so its 2nd/3rd harmonics never fold back (no aliasing, no latency).
* GUI: fixed size 1000x460 (no resize/zoom yet). Fonts are embedded (Barlow
  Semi Condensed, Yellowtail) so it looks the same on every OS. No preset
  save/browse beyond the host's own. Auto Key is an animation stub.
* No installer, no code signing/notarisation (CI does ad-hoc signing only).
* See LICENSE-NOTES.md before any commercial release.
