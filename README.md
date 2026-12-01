# Cuzzi Box Vocal Era

An all-in-one vocal chain plug-in that moves through vocal eras, from 70s
Kingston dub to modern trap. Built for Isaacjacuzzi (Cuzzi Box), first target
DAW is Fender Studio Pro. C++ / JUCE 9, CMake.

![GUI](docs/vocal-era-gui.png)

**This build:** full chain including a first real pitch corrector (TUNE),
"car radio v2" chrome GUI with screen modes (boot, clickable 8-band EQ,
meters, section details, TUNE with live pitch trace), era presets, VST3
(Linux verified), CI for macOS AU/VST3 and Windows VST3.
Auto Key with ranked candidate chips, a tuning-reference (REF) control, a
reverb low cut, a low-latency TRACK mode for recording through the plug-in,
and auto-ducking with a RELEASE control and GR meters on the echo/reverb
returns. Since then: Smart Tune / FIX MY TUNE, TAME v2 de-esser, MIDI tune + custom scale, true-peak limiter,
reverb + tape echo upgrades with THROW / TAP, HARMONY, a preset browser with user presets, A/B, undo/redo,
resizable window, clip lamps, per-section bypass, MONO check, CPU meter + LOW CPU, BUG REPORT export.
**User manual:** [`docs/MANUAL.md`](docs/MANUAL.md) (PDF: `docs/CuzziBox-VocalEra-Manual.pdf`).
**Release notes:** `docs/RELEASE-NOTES.md`. **Roadmap:** `docs/ROADMAP.md`. Offline listening-test renders live in `docs/audio-tests/`.

### Beginner-first: EASY screen (default)
* Opens on **EASY**: starter presets (`<` `>`: Roots Dub, Roots Dub Throws,
  80s Soul, 90s R&B, Clean Lead, 2000s, Modern Trap, Rap Upfront, Dreamy,
  Ike Sound) and five plain macros: **CLEAN** (less S + harshness), **WARM**
  (body + colour), **BIG** (wide + upfront), **SPACE** (reverb + echo),
  **TUNE** (0 = off, low = natural, high = hard snap). The macros are offsets
  on top of the full chain (centre = no change), automatable and saved.
* **MAKE IT SOUND GOOD**: listens to ~8 s of the playing vocal, then sets
  input gain staging (active level to ~-20 dBFS, peaks under -3 dBFS), rider,
  smoothing, de-ess (TAME), low cut, presence/air, tune key + REF (Auto Key on
  the same audio), natural TUNE, and ducked space. One **UNDO** restores
  everything. Analysis runs off the audio thread.
* **GUIDE** key (bottom): a plain-words line in the screen explains whatever
  you hover, otherwise gives live tips from the input (peaking hot, too quiet,
  lots of S, output at the ceiling, key found but TUNE off, reverb muddying the
  low end). Saved with the session.
* **First-run walkthrough** (6 steps: record, Make it sound good, pick an
  era, shape with 3 macros, add space, export). Non-blocking, SKIP any time;
  GUIDE turns off after it (global setting).
* Every chain stage is inside: EQ (low cut, warmth, presence, air, 4 bands),
  de-ess, resonance tamer, compressor, saturation, tune, echo, reverb,
  doubler/width, rider, and an output safety ceiling, so no other plug-in is
  needed. ADV / the tabs open the full controls.

![EASY](docs/vocal-era-gui.png) ![Guide](docs/vocal-era-gui-guide.png)

### The panel
* **6 big knobs:** MIC (steps through the 6 mic models), DRIVE, SMOOTH |
  TONE (dark/bright tilt), ECHO, SPACE. **Deck row:** INPUT, RIDE (vocal
  rider), WIDTH, MIX, OUTPUT, red jewel = power/bypass, speaker = UI sounds.
* Click a knob's label to open its detail in the screen (MIC, DRIVE, SMOOTH
  incl. mode Opto/FET/Vox + Tame + Res, TONE, ECHO, SPACE, RIDE, WIDTH). BACK or
  ESC returns.
* **Screen modes:** boot screen on open, EASY (home), EQ, METER, TUNE, ADV
  (full Advanced panel). Tabs sit top-left in the screen.
* **EQ screen:** the real response curve of the tone section with 8 draggable
  nodes (Low Cut, Warmth, EQ1-4, Presence, Air). Drag = freq/gain, Shift =
  fine, wheel = Q on EQ2/EQ3, double-click = flat.
* **Era keys** latch (the active era stays pressed down). TUNE / AUTO KEY are
  the two round chrome buttons beside them.
* **AUTO KEY:** listens for ~8 s (from the **sidechain** if it carries signal,
  e.g. route the beat to it; otherwise from the vocal input), then shows the
  top 3-4 keys as chips on the TUNE screen with a confidence each. The
  relative major/minor of the winner is always included (e.g. F MIN / Ab MAJ).
  The best key is applied; click a chip to switch, press AUTO KEY again to
  cycle to the next candidate, NEW re-listens. Key names follow the REF offset.
  Confidences are relative (softmax over all 24 keys), not absolute certainty.
* **REF (TUNE screen):** A440 (default), AUTO (estimates the singer's own
  reference from held notes, e.g. a consistent +46 c, and snaps to the scale
  relative to it so a detuned take stays in tune with itself) or MANUAL (drag
  the cents box, -50..+50 c, double-click = 0). AUTO needs a few seconds of
  sustained singing to settle.
* **TRACK key** (bottom right, latching): low-latency mode for recording
  through the plug-in. Reported latency drops from 850 samples (17.7 ms, incl. the 1.6 ms true-peak limiter lookahead) to
  238 samples (4.96 ms) at 48 kHz. TUNE switches to a short-window single-tap
  variant (notes below ~105 Hz pass uncorrected in TRACK), DRIVE keeps its 8x
  IIR oversampling (only 2 extra samples), the limiter runs without lookahead
  and HARMONY is muted. Echo/reverb and all dynamics are unchanged
  (none of them use lookahead). Switching is faded (~5 ms) and the new
  latency is reported to the host. Release the key for full MIX quality.
* **Auto-duck:** the echo and reverb returns dip while you sing and bloom back
  in the gaps (keyed from the plug-in's own dry vocal, no lookahead, no
  latency). DUCK amount per return (ECHO and SPACE screens, default 35%),
  RELEASE (40-2000 ms, ~95% recovered after the set time) and VERB/ECHO GR
  meters on the SPACE screen.
* **SPACE detail:** LOW CUT (20-500 Hz) high-passes the plate/spring return
  (default 120 Hz, the previous fixed value; the spring keeps its own 180 Hz HP).
* **UI sounds:** detent ticks, key clunks, warm-up hum (procedural, only while
  the transport is stopped; speaker key mutes them globally).
* The skin is a separate layer (`Source/gui/RadioSkin.*`, `Render.*`,
  `Layout.h`): a procedural renderer lights height fields of every chrome /
  bakelite part against an HDR studio environment (reflection vectors,
  Fresnel, AO, brushing, micro-scratches, patina). Rendered once per scale.

## Signal chain

```
Input trim
 -> TUNE       pitch correction (YIN detection, key/scale snap relative to REF, Speed = how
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
                             allpass loop; auto-duck from dry vocal; low cut 20-500 Hz)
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
  width + limiter latency = 850 samples @ 48 kHz (17.7 ms), constant whether TUNE is on or off,
  reported via `setLatencySamples`. TRACK mode: 4.83 ms TUNE + 8x IIR DRIVE
  oversampler, zero-lookahead limiter = 238 samples @ 48 kHz (4.96 ms); 219 @ 44.1 kHz, 470 @ 96 kHz.
  MIX: 782 @ 44.1 kHz, 850 @ 48 kHz, 1690 @ 96 kHz (all ~17.7 ms). The dry path for Mix/Bypass is delayed to match, and
  the host-bypass path (`processBlockBypassed`) is delayed too.
* State: APVTS XML (+ current era) in `get/setStateInformation`.
* Layouts: mono->mono and stereo->stereo, plus an optional (disabled by
  default) mono/stereo sidechain input used only for Auto Key listening.
* Auto Key: the audio thread only copies decimated samples into a preallocated
  buffer; analysis (peak chroma, Krumhansl-Kessler profiles) runs on the
  message thread.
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
  reverb sweeps, Auto Key (F minor progression -> F MIN / Ab MAJ in the top
  chips, same at +46 c with the tuning estimated, C major progression), Tune
  REF (a +46 c detuned melody stays in tune with itself under AUTO and
  MANUAL 46 instead of being shifted ~46 c), Space low cut (80 Hz cut
  >18 dB at 400 Hz, 2 kHz unchanged), TRACK mode (latency < 5 ms, dry path
  aligned in both modes, click-free live switching, short-window TUNE lands
  within ~1 ct at 440 Hz and 110 Hz), auto-duck (wet -10 dB while singing,
  back within ~1.6 dB in the gaps, RELEASE audibly changes the recovery), Analyze (a -38 dBFS and a -10 dBFS
  take land within 2 dB of each other after MAKE IT SOUND GOOD, sibilant takes
  get more TAME, key found, +46 ct take gets REF AUTO, UNDO restores), starter
  presets + EASY macro extremes finite, CLEAN reduces the >5 kHz share, extreme + random parameter fuzz with odd block sizes, all
  finite and bounded. About 3% of one core for stereo 48 kHz (Modern Trap).

## Stubbed / rough in phase 1
* Pitch correction is a first version: held notes land within ~4-7 cents,
  but note transitions at hard snap and very breathy/low notes need listening.
  Auto REF briefly guesses wrong for the first few seconds of a take.
* Sound voicing (mic curves, era tables, macro curves, gain staging) is a
  first pass written from engineering targets, not yet tuned by ear on real
  vocals. Some eras run a few dB hotter than the input. Needs Ike's ears.
* Reverbs and tape echo are solid but basic (no tape hiss/age, the spring is
  a simplified model). Echo filter coefficients update per block, so very fast
  automation of echo filters can zipper slightly.
* Mic harmonic shaper runs at base rate but only on a copy band-limited below
  fs/6, so its 2nd/3rd harmonics never fold back (no aliasing, no latency).
* GUI: resizable 70-200 % (fixed aspect). Fonts are embedded (Barlow
  Semi Condensed, Yellowtail) so it looks the same on every OS.
* Installers are scaffolding only (`installer/`, not run); no code
  signing/notarisation (CI does ad-hoc signing only).
* See LICENSE-NOTES.md before any commercial release.
