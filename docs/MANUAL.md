# Cuzzi Box Vocal Era - User Manual

Version 0.1.0 (pre-release)

Cuzzi Box Vocal Era is a complete vocal chain in one plug-in: mic character, de-esser, compressor,
saturation, EQ, pitch correction, harmony, echo, reverb, doubler and a final limiter. It moves through
vocal "eras", from 70s roots dub to modern trap. You can get a finished sound with one click and three
macros, or open every stage when you want to fine-tune.

![Main panel](vocal-era-gui.png)

---

## 1. Install

| System | Format | Where it goes |
| --- | --- | --- |
| Windows 10/11 (64-bit) | VST3 | `C:\Program Files\Common Files\VST3\Cuzzi Box Vocal Era.vst3` |
| macOS 11+ (Intel and Apple silicon) | AU + VST3 | `/Library/Audio/Plug-Ins/Components/` and `/Library/Audio/Plug-Ins/VST3/` (or the same folders under your user `~/Library`) |
| Linux (x64) | VST3 | `~/.vst3/` |

Then rescan plug-ins in your DAW and insert **Cuzzi Box Vocal Era** on a vocal track (mono or stereo).

**macOS, first run of a build that is not notarised yet:** macOS may say the plug-in "can't be opened" or
"is damaged". The fix is to remove the download quarantine flag once, in Terminal:

```
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/Cuzzi Box Vocal Era.component"
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Cuzzi Box Vocal Era.vst3"
```

(use `~/Library/...` if you installed per user). Alternatively, for the Standalone app, right-click it and
choose **Open** the first time. Then restart the DAW and rescan.

**Fender Studio Pro:** if the plug-in does not show up after copying, check that the standard VST3
folder is in the DAW's VST plug-in locations and rescan (if the DAW blocked it after a failed scan,
clear its blocklist and rescan).

## 2. Quick start (2 minutes)

1. Insert the plug-in on your vocal. It opens on the **EASY** screen with the 90s R&B era.
2. Pick a starting sound with the **< >** arrows (or an era key: DUB, SOUL, R&B, 2000s, TRAP).
3. Play your vocal and press **MAKE IT SOUND GOOD**. It listens for about 8 seconds, then sets gain
   staging, de-essing, low cut, tone, compression, the song key for TUNE and a ducked reverb. **UNDO**
   (next to it) puts everything back.
4. Shape it with the five EASY macros: **CLEAN** (less S and harshness), **WARM** (body and colour),
   **BIG** (wider and more upfront), **SPACE** (reverb and echo), **TUNE** (0 = off, low = natural,
   high = hard snap). The middle of each macro means "no change".
5. Press **GUIDE** any time: whatever you hover is explained in plain words in the screen, and it gives
   live tips about your vocal (too hot, too quiet, lots of S ...).

## 3. The panel

* **Six big knobs:** MIC, DRIVE, SMOOTH (left) and TONE, ECHO, SPACE (right). Click a knob's label to open
  that section's detail screen with its real controls and a **BYPASS** switch. A bypassed section shows
  **OFF** on its label.
* **Deck row:** NOISE, INPUT, RIDE (vocal rider), WIDTH, MIX (dry/wet), OUTPUT. The small red lamps next to INPUT
  and OUTPUT are **clip lamps**: they latch when the signal hits full scale. Click to clear.
* **Red jewel:** power (lit = on, click to bypass the whole plug-in; timing stays the same).
* **Speaker:** UI sounds on/off (only heard while the transport is stopped).
* **Era keys** and the two round buttons **TUNE** (tune screen) and **AUTO KEY** (find the song key).
* **Nameplate:** **A / B / COPY** to compare two versions of your sound, **UNDO / REDO** for your changes
  (also Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z or Ctrl+Y).
* **Bottom keys:** THROW, TAP, GUIDE, TRACK (see below).
* **Resize:** drag the bottom-right corner (70 % to 200 %). The size is saved with your session.

### Screen tabs
EASY (home), EQ (drag the 8 EQ nodes), METER, ADV (every control), PRESETS.

![Presets](vocal-era-gui-presets.png)

## 4. Presets

* **PRESETS tab:** categories on the left, presets on the right. Double-click or **LOAD** to load.
  **SAVE** stores the current sound under a name and category. **DELETE** removes one of your presets.
  **FOLDER** opens your presets folder.
* Your presets are plain files (`.cbvpreset`) in `Documents/Cuzzi Box/Vocal Era Presets/<category>/`, so
  you can back them up or share them by copying files.
* A `*` after the preset name means you changed something since loading it.
* Factory presets: Roots Dub, Roots Dub Throws, 80s Soul, 90s R&B, Clean Lead, 2000s, Modern Trap,
  Rap Upfront, Dreamy, Ike Sound.

## 5. The chain, stage by stage

Signal order: INPUT > NOISE > TUNE (+ HARMONY) > RIDE > MIC > TAME (de-ess) > SMOOTH (resonance tamer +
compressor) > DRIVE > TONE / EQ > ECHO > SPACE > WIDTH > MIX > OUTPUT > FINAL limiter.

| Stage | What it does | Main controls |
| --- | --- | --- |
| NOISE | One-knob suppressor at the very start of the chain. 0 is off. A light default tucks hiss and room between phrases; fast attack, a short hold and a smooth release so breaths and tails are not chopped. Adds no latency. | Amount (0 = off) |
| RIDE | Rides the level before everything else, like a fader hand | AMOUNT, TARGET, SPEED |
| MIC | Six mic characters (our own voicings) | MODEL, PROXIMITY, COLOR |
| TAME | De-esser that follows your S sounds | AMOUNT, FREQ (or AUTO), RANGE, SENS, BAND, LISTEN, S-PROTECT |
| SMOOTH | Compressor: Opto (smooth), FET (punchy), Vox (one-knob leveller) + resonance tamer | MODE, THRESH, RATIO, ATTACK, RELEASE, RES |
| DRIVE | Oversampled saturation: Tube, Tape, Console | MODE, MAX DRIVE, BIAS |
| TONE | Tilt, low cut, warmth, presence, air + 4 EQ bands | EQ screen or ADV |
| ECHO | Tape echo with wow, filters, ducking | SYNC, NOTE, TIME, FDBK, LO/HI CUT, WOW, DUCK |
| SPACE | Plate, Spring or Room reverb, ducked while you sing | TYPE, DECAY, PRE, DAMP, DUCK, RELEASE, LOW CUT |
| WIDTH | Doubler / widener | MODE, DETUNE, DELAY, TONE |
| FINAL | True-peak limiter (on by default, -1 dBTP) | LIMIT, CEILING |

**Ducking:** echo and reverb dip while you sing and bloom in the gaps (DUCK amount, RELEASE time).

**THROW:** hold it to send the vocal into a long echo (dub throw); let go and the echo rings out.
**TAP:** tap the beat to set the echo tempo when the song sends no tempo.

## 6. TUNE (pitch correction)

* Open with the round **TUNE** button. Set the key and scale, or press **AUTO KEY** while the beat plays
  (route the beat to the plug-in's sidechain for best results; without it, it listens to the vocal).
* **TIGHTNESS** (one knob: left = light / natural, about 100 ms; middle ≈ pop; right = hard snap at 0 ms), **REF** (A440 by default; AUTO
  follows a singer who is consistently sharp or flat, e.g. +46 cents, so the take stays in tune with
  itself).
* **FIX MY TUNE:** sing for about 8 seconds; it finds key, reference, speed and humanize for your take.
  **UNDO** puts back your settings.
* **AUTO-FIX** (on by default) watches the result and gently fixes typical problems (warble, flipping
  between notes, breaths being tuned, a wrong scale note). It never moves more than a small amount.
* **Custom scale:** tap notes on the glowing keyboard; the scale switches to Custom.
* **MIDI:** in ADV > TUNE > MIDI choose *Notes* (the held MIDI note is the target) or *Scale* (held notes
  become the scale). Send MIDI from a track to the plug-in.

## 7. HARMONY

ADV > HARMONY: **LEVEL** and **VOICES** (+3rd, +5th, +3rd & +5th, Oct Up, Oct Down). The voices follow
the key and land on the tuned note. The tone of your voice is kept (no chipmunk effect). Octave down is
lighter (more of a thickener). Harmony is off in TRACK mode and in LOW CPU mode.

## 8. Recording through the plug-in: TRACK

Press **TRACK** while recording. Latency drops from 17.7 ms (850 samples at 48 kHz) to **4.96 ms
(238 samples)**. TUNE uses a short window (very low notes below about 105 Hz pass uncorrected), the
limiter runs without look-ahead and HARMONY is muted. Release TRACK for mixing. The host is told about the
new latency automatically.

| Sample rate | MIX latency | TRACK latency |
| --- | --- | --- |
| 44.1 kHz | 782 samples (17.7 ms) | 219 samples (4.97 ms) |
| 48 kHz | 850 samples (17.7 ms) | 238 samples (4.96 ms) |
| 96 kHz | 1690 samples (17.6 ms) | 470 samples (4.90 ms) |

## 9. METER screen: mono check, CPU

![Meter](vocal-era-gui-meter.png)

* IN / OUT / RIDE / GR / TAME / RES meters; **CLIP** replaces the number when a clip was caught
  (click the meters to clear).
* **MONO:** listen in mono (phone / club check). This is a listening switch only: it is not saved and not
  automatable. Next to it: **CORR** (output correlation, +1 = mono, 0 = very wide, negative = phase
  problems) and **MONO** (how much quieter the mix gets when summed to mono). "CHECK WIDTH" appears when
  the width costs more than 3 dB in mono.
* **CPU:** share of the real-time budget the plug-in uses. **LOW CPU** turns off HARMONY and the
  resonance tamer and lightens the reverb modulation (about 17 % less CPU on a heavy preset). Latency
  does not change.

## 10. A/B and undo

* **A** and **B** are two complete settings slots. B starts as a copy of A. **COPY** copies the current
  slot into the other one.
* **UNDO / REDO** go back and forth through your own changes (64 steps). Host automation does not fill
  the history.

## 11. Bug reports

ADV > **BUG REPORT** saves a text file and copies it to the clipboard. It contains the plug-in version,
host, operating system, sample rate, block size, latency, CPU load and the settings you changed. It does
not contain audio, file names or anything personal. Attach it when reporting a problem.

## 12. Tips

* MAKE IT SOUND GOOD sets INPUT so the singing sits around -20 dBFS with peaks under -3 dBFS; record with some headroom and let it do the rest.
* Use one instance per vocal track. For stacks, try WIDTH or HARMONY before duplicating tracks.
* If a host shows the plug-in as "MusicEffect" (Logic): that is expected, it accepts MIDI for TUNE.

## 13. Known limits (pre-release)

* Not code-signed or notarised yet (see the macOS note in section 1).
* Sound voicings still need more listening on real vocals.
* Octave-down harmony is light; very low notes are not tuned in TRACK mode.

---
Cuzzi Box Vocal Era - all DSP, GUI and presets are original work. Fonts: Barlow Semi Condensed (SIL OFL
1.1), Yellowtail (Apache 2.0).
