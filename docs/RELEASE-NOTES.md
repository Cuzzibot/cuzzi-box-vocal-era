# Release notes

## 0.1.0 (pre-release, private) - Nov 30, 2026
- NOISE: one-knob suppressor at the start of the chain (0 = off, default a light amount). Fast attack, hold and a smooth release so breaths and tails are not chopped.
- TUNE: one TIGHTNESS knob (light ~100 ms, middle ≈ pop ~16 ms, far right = hard snap at 0 ms). Older sessions that stored retune speed in milliseconds (or the earlier 0-100 amount) are converted. A440 is the default reference; AUTO no longer treats a singer who is simply ~13 cents off as a new concert pitch.

First complete build of Cuzzi Box Vocal Era. Not for public distribution yet (see LICENSE-NOTES.md).

**Formats:** VST3 (Windows x64, macOS universal, Linux x64), AU (macOS universal), Standalone.

### Sound
* Full vocal chain: rider, 6 mic characters, TAME de-esser (S tracking, AUTO frequency, LISTEN,
  S-PROTECT for the effect sends), resonance tamer, compressor (Opto / FET / Vox), 8x oversampled DRIVE
  (Tube / Tape / Console), tone + 8-band EQ, tape echo (wow, THROW, TAP), Plate / Spring / Room reverb,
  doubler / width, true-peak FINAL limiter (-1 dBTP).
* Eras: 70s roots dub, 80s soul, 90s R&B, 2000s, modern trap. 10 factory presets.
* TUNE pitch correction with a TIGHTNESS knob (light to hard snap), REF (A440 by default), AUTO KEY,
  FIX MY TUNE, AUTO-FIX, custom scale, MIDI notes / MIDI scale.
* HARMONY: +3rd, +5th, both, octave up / down; follows the key, keeps the voice's tone.
* Echo and reverb duck while you sing.

### Workflow
* EASY screen: presets, CLEAN / WARM / BIG / SPACE / TUNE macros, MAKE IT SOUND GOOD (with UNDO).
* GUIDE mode and a first-run walkthrough.
* PRESETS browser with user presets (plain files), A/B compare, undo/redo (Ctrl/Cmd+Z).
* Resizable window (70-200 %), clip lamps, per-section bypass, METER screen with MONO check,
  correlation, CPU meter and LOW CPU mode.
* TRACK mode for recording: 4.96 ms latency at 48 kHz (MIX: 17.7 ms).
* BUG REPORT: diagnostics text file (no audio, nothing personal).

### Verified
* pluginval strictness 10 (Linux locally; macOS / Windows / Linux in CI), auval on macOS (CI).
* Stability matrix: 44.1 / 48 / 96 kHz x block sizes 32-2048 + random sizes, automation fuzz, silence
  and denormals, host bypass alignment, state round trip; about 5 % of one core at 48 kHz.

### Known limits
* Not code-signed / notarised: on macOS remove the quarantine flag once
  (`xattr -dr com.apple.quarantine <plug-in>`), on Windows SmartScreen may warn for the installer.
* Voicings need more listening on real vocals; octave-down harmony is light.
* Installers are scaffolding only (not built yet).
