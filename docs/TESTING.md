# Testing Cuzzi Box Vocal Era (phase 1)

## Important: which build runs where

The VST3 built on the Linux dev box **will not load on a Mac or Windows
machine**. Plug-ins are compiled per operating system. Mac and Windows builds
come from the GitHub Actions workflow (`.github/workflows/build.yml`) once the
repo is pushed to a GitHub remote. Each run uploads zips under
**Actions -> (latest run) -> Artifacts**:

* `CuzziBoxVocalEra-macOS`: `Cuzzi Box Vocal Era.vst3`, `.component` (AU), and a
  Standalone `.app`. Universal (Apple silicon + Intel).
* `CuzziBoxVocalEra-Windows`: `Cuzzi Box Vocal Era.vst3` plus a Standalone `.exe`.

## Install

### macOS
1. Unzip the artifact.
2. Copy `Cuzzi Box Vocal Era.vst3` to `~/Library/Audio/Plug-Ins/VST3/`.
   (Optional AU: copy the `.component` to `~/Library/Audio/Plug-Ins/Components/`.)
3. These test builds are ad-hoc signed, not notarised. macOS will block them
   until you clear the download quarantine. In Terminal:
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Cuzzi Box Vocal Era.vst3"
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Cuzzi Box Vocal Era.component"
   ```
4. Restart Fender Studio Pro and rescan plug-ins if it doesn't show up.

### Windows
1. Unzip the artifact.
2. Copy the whole `Cuzzi Box Vocal Era.vst3` folder to
   `C:\Program Files\Common Files\VST3\`.
3. Restart Fender Studio Pro and rescan if needed.

Quick check without a DAW: run the Standalone app, pick your audio interface
under Options, and sing into it (use headphones).

## What to try (and tell me how it feels)

1. Put it on a lead vocal (mono or stereo track both work).
2. Click each **ERA** key (70s DUB, 80s SOUL, 90s R&B, 2000s, TRAP). Each one
   loads the whole chain. The amber dial needle slides to the era.
3. Switch the **MIC** models on the same take and listen for the character change.
4. Ride the big knobs one at a time:
   * **DRIVE**: saturation (Tape / Tube / Console under Advanced)
   * **SMOOTH**: compression (Opto smooth / FET aggressive under Advanced)
   * **TAME**: de-esser
   * **SMOOTH RES**: automatic harsh-resonance tamer
   * **WARMTH / PRESENCE / AIR**: tone (centre = flat, left = cut, right = boost)
   * **ECHO**: tape echo, synced to the session tempo, auto-ducks under the words
   * **SPACE**: plate or spring reverb, also auto-ducked
   * **WIDTH**: doubler + stereo widening
   * **MIX / OUTPUT**
5. Open **ADVANCED** for the real per-stage controls (threshold/ratio/attack/
   release, EQ bands, echo note/feedback/filters/wow/duck, reverb type/decay etc.).
   Macros sweep from "off" up to the Advanced settings, so Advanced sets the
   character and the big knob sets how much of it you get.
6. Check **BYPASS** (click-free, latency-matched) and that a saved session
   reopens with the same settings.

Feedback that helps most: which era sounds closest/farthest from the
reference sound you hear in your head, any knob that does too much or too
little across its range, harshness, level jumps when switching eras, and CPU
use in a full session.

## Known limits of this test build
See the "Stubbed / rough" section of README.md.

## Recording through the plug-in (TRACK key)
Latch **TRACK** (bottom right) while recording so the monitoring delay is
small: 4.96 ms (238 samples) instead of 17.7 ms at 48 kHz. TUNE still works on notes above
~105 Hz; DRIVE is slightly less clean at high drive. Release TRACK for mixing.
