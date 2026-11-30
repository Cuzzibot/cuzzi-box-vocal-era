# Cuzzi Box Vocal Era - offline listening tests

All clips: 10 s, 48 kHz, 24-bit stereo WAV, rendered offline through the same
`VocalEraProcessor` the VST3 loads (tool: `tools/render`, script:
`tools/audio-tests/render_all.sh`, measurements: `tools/audio-tests/analyze.py`).
Every "after" clip is latency-compensated (774 samples) and starts at the same
moment as its "before" clip, with 2 s of pre-roll so compressors/riders are
settled. Eras are loaded exactly as the era keys load them, at their default
settings (Mix 100 %, Output as stored in the era).

## Clips

| file | what it is |
|---|---|
| 00_before_sung-vocal_dry.wav | dry female vocal (source 1, 0:31-0:41) |
| 01_after_era-70s-dub.wav | 00 through 70s Kingston Dub |
| 02_after_era-80s-soul.wav | 00 through 80s Soul |
| 03_after_era-90s-rnb.wav | 00 through 90s R&B (TUNE off) |
| 04_after_era-2000s.wav | 00 through 2000s |
| 05_after_era-trap.wav | 00 through Modern Trap |
| 06_after_90s-rnb_tune-natural.wav | as 03, TUNE on: natural (Speed 60, Humanize 30), A chromatic |
| 07_after_90s-rnb_tune-hard-snap.wav | as 03, TUNE on: hard snap (Speed 100, Humanize 0), A chromatic |
| 08_before_rap-vocal_dry.wav | dry male rap vocal (source 2, 0:23-0:33) |
| 09_after_rap_era-trap.wav | 08 through Modern Trap |
| 10_after_rap_era-trap_tune-hard-snap.wav | 09 with hard snap (the "T-Pain on a rap" check) |
| 11_before_sung-vocal_detuned+40c.wav | source 1 pitch-shifted +40 cents (deliberately off-pitch take) |
| 12_after_detuned_90s-rnb_tune-natural.wav | 11 through 90s R&B + TUNE natural |
| 13_after_detuned_90s-rnb_tune-hard-snap.wav | 11 through 90s R&B + TUNE hard snap |

Suggested A/B listening: 00 vs 01-05 (era character), 03 vs 06 vs 07 (tune on
an in-tune singer), 11 vs 12 vs 13 (tune on an off-pitch take), 08 vs 09 vs 10.

The singer in source 1 moves through A minor/A major colours (C and C# both
appear), so the tune renders use the chromatic scale to avoid snapping to a
wrong key; with a correct key/scale the result is the same on in-key notes.

## Levels, peaks, clipping

| clip | sample peak dBFS | true peak dBTP (4x) | LUFS-I | short-term spread P95-P10 (LU) | samples at/over 0 dBFS |
|---|---|---|---|---|---|
| 00_before_sung-vocal_dry.wav | -3.71 | -3.68 | -16.5 | 6.6 | 0 |
| 01_after_era-70s-dub.wav | -2.12 | -2.11 | -13.0 | 3.8 | 0 |
| 02_after_era-80s-soul.wav | -2.45 | -2.19 | -13.1 | 3.4 | 0 |
| 03_after_era-90s-rnb.wav | -1.32 | -1.18 | -13.1 | 2.9 | 0 |
| 04_after_era-2000s.wav | -0.21 | 0.16 | -15.1 | 4.1 | 0 |
| 05_after_era-trap.wav | -1.86 | -1.85 | -15.4 | 3.6 | 0 |
| 06_after_90s-rnb_tune-natural.wav | -1.37 | -1.23 | -13.3 | 3.0 | 0 |
| 07_after_90s-rnb_tune-hard-snap.wav | -1.35 | -1.18 | -13.2 | 2.7 | 0 |
| 08_before_rap-vocal_dry.wav | -0.02 | 0.06 | -8.9 | 0.9 | 0 |
| 09_after_rap_era-trap.wav | -0.12 | -0.12 | -12.1 | 0.6 | 0 |
| 10_after_rap_era-trap_tune-hard-snap.wav | -0.19 | -0.01 | -12.7 | 0.7 | 0 |
| 11_before_sung-vocal_detuned+40c.wav | -5.40 | -5.13 | -17.1 | 6.4 | 0 |
| 12_after_detuned_90s-rnb_tune-natural.wav | -1.81 | -1.73 | -13.5 | 2.5 | 0 |
| 13_after_detuned_90s-rnb_tune-hard-snap.wav | -1.96 | -1.81 | -13.5 | 2.6 | 0 |

* No clip reaches or exceeds 0 dBFS (sample peak). The new output safety
  ceiling (soft knee above -1 dBFS, never over 0 dBFS) is on the processed
  path only. 2000s shows a +0.16 dBTP inter-sample peak (sample peak -0.21);
  the ceiling works on samples, not true peak, so a mastering limiter should
  still sit on the mix bus.
* Eras land around -13 LUFS (Dub/Soul/R&B) and -15 LUFS (2000s/Trap) from a
  -16.5 LUFS input. The era output trims were lowered by 1 to 1.5 dB in this
  pass after the first renders peaked at 0 dBFS (90s R&B).
* The dry rap stem itself already peaks at 0 dBFS (+0.06 dBTP).

## Aliasing

Stepped sine tones (1, 2.5, 4, 6, 8, 11, 15 kHz at -6 dBFS, 1.6 s each) were
rendered through every era with Echo/Space/Width off (time effects would
smear the spectrum), once at the era's Drive and once with DRIVE at 100 %.
Numbers are the energy that is *not* a harmonic of the test tone (= aliasing
plus other junk) relative to the tone. Lower is better; -80 dB and below is
inaudible in practice.

Inharmonic energy (20 Hz-20 kHz, excluding the tone's own harmonics) relative to the tone, dB:

| render | 1 kHz | 2.5 kHz | 4 kHz | 6 kHz | 8 kHz | 11 kHz | 15 kHz | worst spur <=20 kHz | worst spur full band |
|---|---|---|---|---|---|---|---|---|---|
| dry (reference) | -158 | -141 | -158 | -158 | -158 | -141 | -143 | -144 dBc | -144 dBc |
| 70s Dub | -88 | -89 | -90 | -87 | -83 | -73 | -76 | -87 dBc | -87 dBc |
| 80s Soul | -87 | -89 | -89 | -90 | -88 | -83 | -83 | -93 dBc | -93 dBc |
| 90s R&B | -89 | -90 | -91 | -92 | -84 | -87 | -90 | -98 dBc | -98 dBc |
| 2000s | -91 | -92 | -85 | -73 | -84 | -87 | -93 | -90 dBc | -90 dBc |
| Trap | -91 | -92 | -86 | -75 | -86 | -84 | -95 | -94 dBc | -94 dBc |
| 70s Dub + DRIVE 100 | -86 | -88 | -90 | -88 | -85 | -81 | -79 | -85 dBc | -76 dBc |
| 80s Soul + DRIVE 100 | -85 | -87 | -88 | -89 | -88 | -86 | -87 | -95 dBc | -62 dBc |
| 90s R&B + DRIVE 100 | -84 | -85 | -87 | -91 | -87 | -77 | -66 | -66 dBc | -65 dBc |
| 2000s + DRIVE 100 | -88 | -87 | -83 | -78 | -83 | -86 | -76 | -76 dBc | -74 dBc |
| Trap + DRIVE 100 | -84 | -85 | -81 | -76 | -86 | -83 | -91 | -92 dBc | -57 dBc |

What this pass fixed (first renders, before the fixes): the mic models'
"harmonic flavour" shaper ran at base rate and folded the 2nd harmonic of
high notes back down (15 kHz tone -> 18 kHz spur at -32 dBc in 80s Soul).
It now only processes a copy band-limited below fs/6, so its harmonics can't
fold back (no latency). Drive went from 4x to 8x oversampling. At normal era
settings the worst audible-band spur is now -87 dBc or lower. With DRIVE
cranked to 100 % on a 15 kHz tone the worst audible spur is -66 dBc (90s
R&B); the larger full-band figures (-57 dBc) sit at 21-23 kHz, above hearing.

## Pitch correction (TUNE)

Pitch error vs the nearest equal-tempered note (A=440), tune stage only (90s R&B chain, echo/space/width off).
'Held notes' = frames where the uncorrected pitch moves < 1.5 cents per 5 ms (sustains, not slides).

| source | TUNE | all voiced frames, median | held notes, median | held notes within 5 ct |
|---|---|---|---|---|
| sung vocal (as recorded) | off | 10.5 ct | 7.4 ct | 32% |
| sung vocal (as recorded) | natural (speed 60, humanize 30) | 10.4 ct | 5.1 ct | 49% |
| sung vocal (as recorded) | hard snap (speed 100, humanize 0) | 5.6 ct | 3.7 ct | 65% |
| same vocal +40 cents | off | 39.6 ct | 42.3 ct | 1% |
| same vocal +40 cents | natural (speed 60, humanize 30) | 11.3 ct | 6.5 ct | 38% |
| same vocal +40 cents | hard snap (speed 100, humanize 0) | 7.8 ct | 4.1 ct | 56% |


Pitch measured with librosa pYIN (voicing) + YIN (pitch), 43 ms frames. The
"all voiced frames" number includes slides and vibrato, which natural mode is
supposed to keep, so held notes are the fairer test for natural mode. The
remaining 3-4 cents on held notes at hard snap is about how far two different
pitch trackers disagree on the same take.

What this pass fixed in TUNE: the detector looked ~25 ms into the past while
the audio was only delayed 12 ms, so the correction lagged vibrato and barely
helped (first measurement, all voiced frames: hard snap 8.0 cents vs 10.3 with TUNE off; now 5.6 vs 10.5). The detector now
uses a 20 ms window anchored at the newest samples, the audio delay is 16 ms
(so they line up), Speed now smooths the note centre instead of the raw
correction, short unvoiced dropouts hold the correction, and consonants,
breaths and plosives bypass the shifter so transients aren't doubled.

## Known issues / for Ike's ears

* Sources are Freesound HQ previews (128 kbps MP3 decoded to WAV); there may be
  faint codec artifacts in "before" and "after" alike. Aliasing was therefore
  measured with synthetic lossless tones, not the vocals.
* TUNE is a first version. A simple onset scan still finds a few short
  high-frequency bursts versus TUNE off (natural on source 1: 6 of ~1860 5 ms
  frames, up to +16 dB above 9 kHz; hard snap: 1 frame). They sit on voiced
  consonants inside phrases. Listen at ~0:02.3, 0:08.7 and 0:09.1 in 06.
* TUNE adds 16 ms of constant latency (reported to the host, so playback is
  compensated; live monitoring through the plug-in will feel it).
* Era voicing is still engineering-target voicing; these clips are the first
  real check by ear.

## Sources (both CC0 / public domain dedication)

1. "Female Vocals (Stars)" by Ehved - https://freesound.org/people/Ehved/sounds/726747/ - CC0 1.0
2. Rapper vocal stem by _alyxr - https://freesound.org/people/_alyxr/sounds/584036/ - CC0 1.0

CC0 needs no attribution; credited anyway. The +40 cent version (clip 11) was
made with ffmpeg's rubberband filter (formants preserved).

## Reproduce

```
cmake -S . -B build -DCUZZI_BUILD_SNAPSHOT=ON && cmake --build build --target CuzziRender
SRC=/path/to/sources WORK=/tmp/cuzzi-audio PY=/path/to/venv/python tools/audio-tests/render_all.sh
python tools/audio-tests/analyze.py docs/audio-tests /tmp/cuzzi-audio
```
