# Cuzzi Box Vocal Era: roadmap to a $100-class product

Private project. Nothing here is published, sold or paid for. Cross-platform
CI builds (`.github/workflows/build.yml`) run **manually only** and are held
until the roadmap is done and Ike approves.

Status: [x] shipped, [~] partly, [ ] open. Order = value / cost, cheap
high-impact first.

## Milestone 1 (shipped)
- [x] TRACK low-latency mode: latching key, 774 -> 236 samples @ 48 kHz (now 850 -> 238, 4.96 ms)
      (16.1 -> 4.9 ms), reported to the host, faded switch
- [x] Auto-duck on echo + reverb returns: DUCK per return (default 35%),
      RELEASE, VERB/ECHO GR meters on the SPACE screen
- [x] Auto Key chips, Tune REF (A440/AUTO/MANUAL), reverb low cut (earlier)

## Milestone 2: beginner-first (EASY mode default) - shipped
- [x] EASY view (default): era keys + big plain-language macros (CLEAN, WARM,
      BIG, SPACE, TUNE) + one ANALYZE / "Make my vocal sound good" button;
      ADVANCED opens the full controls
- [x] Analyze: listen to a section -> input gain staging to a target level,
      de-ess amount, tune key (Auto Key + REF), era/macro suggestions, space
      with auto-duck; applied as one undoable step
- [x] Automatic input gain staging (target level, slow, freezes in silence)
- [x] First-run guide (record, Analyze, pick an era, 3 macros, add space,
      export), off after first run, state-saved
- [x] GUIDE / tutorial toggle: plain-words info line in the VFD on hover,
      live suggestions from a background analysis (peaking hot, sibilance
      high, Auto Key result, low-end reverb), messages via atomics
- [x] Hover tips + plain labels everywhere
- [x] Starter presets by style (Roots Dub, 80s Soul, 90s R&B, 2000s, Modern
      Trap, "Ike sound"); artist names stay internal style references only

## Milestone 3: core sound upgrades
- [x] De-esser v2: sibilance event detector (4 kHz+ vs 200 Hz-3 kHz body,
      adaptive baseline, voicing-aware), split-band reduction; ~2 ms lookahead
      in BOTH modes at zero added latency (key read from the pre-TUNE signal);
      AUTO FREQ, RANGE, SENS, WIDE/NARROW, LISTEN, S GR meter, S-PROTECT on the
      echo/reverb sends. Synthetic test: S band -3.7/-5.9/-6.8 dB at TAME
      30/60/100 %, vowel body change < 0.001 dB; S-protect -1.4 dB in the return
- [x] Smart Tune / AUTO-FIX: message-thread monitor (decimated tap, YIN on
      dry + tuned) for residual error, warble, robotic steps, flip-flops,
      wrong-degree snaps, tuned breaths; bounded nudges (speed, humanize,
      hysteresis, transition glide, breath guard, up to 2 kept notes) with an
      indicator on the TUNE screen; FIX MY TUNE (listen to this take: key,
      reference, speed, humanize) with UNDO. Synthetic: wrong key -> fixed,
      33 -> 6 ct held-note error; sung E in G minor kept
- [x] Tune: breath/consonant handling (breath guard), smoother retune (glide);, less robotic at soft
      MIDI note input (SCALE = held notes are the scale, NOTES = the held note;
      445 Hz + held A#4 -> 69.998, C-E-G held -> 66.991) and a Custom scale
      (tap the keyboard; saved with the session). AU is now a music effect (aumf)
      so it can take MIDI
- [x] Reverb: Plate now has a modulated read + allpass diffuser in every FDN
      line (early echo density NED 0.86 -> 0.96, RT60 1.78 s for DECAY 2.0);
      new ROOM (early reflections + room-size network, NED 1.03, RT60 1.40 s
      capped); Spring kept. Rap Upfront preset uses ROOM
- [x] Tape echo: emphasis -> asymmetric saturation -> de-emphasis + DC blocker
      in the loop, wow = sine + random drift; bounded at 95 % feedback (peak
      0.98). THROW key (momentary, host-synced, TAP tempo when no host tempo):
      thrown tail -20 dBFS, un-thrown phrase -62 dBFS; TAP 4x500 ms = 120 BPM
- [x] Aliasing sweep (3/7/11/15 kHz at 0.5 FS, DRIVE 100, all sat modes,
      MIX + TRACK, 44.1/48/96 kHz): TRACK was 2x oversampled -> alias -17 dB;
      now 8x IIR in both modes (+2 smp TRACK latency, 238 smp = 4.96 ms):
      worst -53.7 dB @44.1k, -57.9 @48k, -75.0 @96k (15 kHz full drive)
- [x] Compressor voicings measured (+20 dB step, thresh -24, ratio 4):
      Opto 5.5 dB GR / 21 ms / 149 ms, FET 4.9 dB / 8 ms / 120 ms, Vox
      leveller 9.2 dB / 21 ms / 283 ms; TAME WIDE/NARROW (see de-esser)
- [x] FINAL true-peak limiter (4x interpolated peak, 1.5 ms lookahead in MIX,
      zero-latency in TRACK), CEILING default -1 dBTP: +6 dB inter-sample-over
      test +2.8 dBTP -> -1.0 dBTP; bit-identical below the ceiling. MIX latency
      now 850 smp (17.7 ms); TRACK 238 smp (4.96 ms) after the 8x DRIVE change
- [ ] Clean low-cut + air shelf (exist; voicing pass)
- [x] Harmony stack (+3rd/+5th/octave, formant-safe): Advanced > HARMONY (LEVEL, VOICES: +3rd, +5th, +3rd & +5th, Oct Up, Oct Down).
  Own streaming TD-PSOLA fed from the pre-TUNE vocal, using TUNE's period; voices follow the key (diatonic 3rd/5th from the
  scale mask, chromatic 4/7 fallback) and land on the corrected note; aligned with TUNE's MIX latency (no extra delay);
  muted in TRACK (latency stays 238). Test (A3 vowel in A major): 100% of voice energy on the C#4 / E4 / A4 / A2 harmonics,
  spectral centroid 846-1022 Hz vs lead 912 Hz (formants stay put; a resampling shifter would move it by the interval).
  Octave down is the weak case (only 10% energy on the odd 110 Hz harmonics, so it reads as thickening). Below ~125 Hz no harmony.

## Milestone 4: workflow - shipped
- [x] Preset browser: PRESETS tab (categories + list, LOAD / SAVE / DELETE / FOLDER), 10 factory presets in
      8 categories plus user presets as plain files in Documents/Cuzzi Box/Vocal Era Presets/<category>/*.cbvpreset;
      the EASY < > arrows step through factory then user presets; "*" marks an edited preset.
- [x] A/B compare (A, B, COPY in the nameplate) and undo/redo (UNDO / REDO, Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z or Ctrl+Y).
      Only the user's own gestures are recorded (64 steps); host automation never fills the history.
      Test: 2 edits + an automation move = 2 steps; undo/undo/redo exact; A/B slots keep their settings.
- [x] Resizable window, high-DPI: 70-200 % with fixed aspect, size saved with the session; panel art is
      re-rendered at the physical pixel scale (screenshot at 140 %).
- [x] Input/output clip lamps next to INPUT / OUTPUT (latched, click to clear) + CLIP on the METER screen.
- [x] Per-section bypass (MIC, TAME, SMOOTH, DRIVE, TONE, ECHO, SPACE, WIDTH; automatable): BYPASS switch on each
      detail screen, OFF tag on the knob. 20 ms crossfade, DRIVE's dry copy delayed to match its oversampling.
      Test: everything bypassed nulls against the input delayed by the reported 850 samples (-300 dB);
      worst step while switching 1.09x the steady-state step (no click).
- [x] METER screen: MONO (listen in mono), correlation + mono-sum level ("MONO SAFE" / "CHECK WIDTH"),
      CPU meter (share of the real-time budget), LOW CPU (no harmony / resonance tamer, control-rate reverb
      modulation; same latency). Test: LOW CPU 17 % less time on Ike Sound + harmony; resonance tamer now skips
      itself entirely when off (a CPU win for every preset).

## Milestone 5: stability + release prep
- [x] Tests at 44.1/48/96 kHz x block sizes 32, 64, 128, 256, 441, 512, 1024, 2048 (+ random sizes up to
      the prepared one) with automation fuzz: dry alignment exact, finite, bounded; silence after signal:
      tails reach -200 dBFS within 20 s, no denormal slow-down (silence 3.8 / 4.2 / 9.2 % vs signal
      5.0 / 5.2 / 10.8 % of one core at 44.1 / 48 / 96 kHz, with harmony); host bypass aligned at every rate;
      state round trip of all 101 parameters + tune notes / custom scale.
- [x] pluginval 10 on every platform in CI (workflow ready, manual trigger)
- [x] Diagnostics / bug-report export: ADV > BUG REPORT (text file + clipboard; version, host, OS, rate,
      block, latency, CPU, changed settings; no audio, nothing personal).
- [x] User manual (`docs/MANUAL.md` + `docs/CuzziBox-VocalEra-Manual.pdf`, 6 pages,
      `scripts/make-manual-pdf.sh`), release notes (`docs/RELEASE-NOTES.md`), README latency fixed
      (TRACK 238 smp / 4.96 ms).
- [x] Installer scaffolding: `installer/windows/CuzziBoxVocalEra.iss` (Inno Setup 6),
      `installer/macos/build-pkg.sh` + `distribution.xml` (pkgbuild/productbuild); not run, not signed.
- [x] License-key / trial design doc (`docs/LICENSING-DESIGN.md`, design only)
- [ ] JUCE commercial licence: required before any paid release; needs
      Ike's explicit go-ahead (see LICENSE-NOTES.md). Nothing bought.
