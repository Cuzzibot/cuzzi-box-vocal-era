# Licensing notes (read before selling Cuzzi Box Vocal Era)

**Status right now:** personal / pre-release development. Nothing has been
distributed. This file lists what has to be sorted out before a commercial
release. It is a practical checklist, not legal advice.

## 1. JUCE (the framework) - the big one

This project builds against **JUCE 9.0.6**, fetched at configure time.

JUCE 8 and later are dual-licensed:

| Option | What it means for us |
| --- | --- |
| **AGPLv3** (what we are effectively using today) | Fine for private development. If we *distribute* the plug-in (sell it, give it away), the **entire plug-in source code must be released under AGPLv3** to everyone who receives it. Not compatible with a normal closed-source commercial plug-in. |
| **Commercial JUCE licence** (JUCE 9 EULA) | Lets us ship closed-source. JUCE offers tiers (historically a free "Starter" tier for small revenue, then paid Indie / Pro tiers based on annual revenue). Check the current tiers and revenue caps at <https://juce.com/get-juce/> before release. |

**Status:** no JUCE licence has been bought. Buying one needs Ike's explicit
go-ahead (it is a purchase); until then the project stays private and
nothing is distributed.

**Action before selling:** get the right commercial JUCE licence for Cuzzi
Box's revenue level (or decide deliberately to release the code under
AGPLv3). Re-read the JUCE 9 EULA at <https://juce.com/legal/juce-9-licence/>
when doing so: splash-screen and attribution rules have changed between
versions. This build already sets `JUCE_DISPLAY_SPLASH_SCREEN=0`, which is
only allowed under a licence that permits it (AGPL use does not show a
splash anyway; double-check this for the tier you buy).

JUCE also bundles third-party code (listed in JUCE's `JUCE.spdx.json`). We
only link `juce_audio_utils` + `juce_dsp` and their dependencies; review the
SPDX list for any notices that must ship with the product (e.g. in an
"About / Credits" page or the installer).

## 2. VST3 SDK (Steinberg)

The VST3 SDK comes bundled inside JUCE. Since VST3 SDK 3.8 it is MIT
licensed; older versions were dual GPLv3 / proprietary Steinberg licence.
Using the "VST" name and logo on the product/box/website requires agreeing to
Steinberg's VST usage guidelines / trademark terms (free). Do this before
marketing.

## 3. Audio Unit (Apple)

AU builds use Apple's SDK through Xcode; no extra licence, but distributing a
Mac plug-in that loads without warnings needs an **Apple Developer Program**
membership (USD 99/yr) for Developer ID signing + notarisation.

## 4. Windows code signing

Optional but strongly recommended (SmartScreen warnings otherwise): an
OV/EV code-signing certificate for the installer.

## 5. Our own code, names, sounds

* All DSP (mic character models, de-esser, resonance tamer, compressors,
  saturation, tape echo, plate/spring reverbs, doubler) is written from
  scratch for this project. No third-party plug-in code is used.
* "Soothe" and "Gullfoss" were only mentioned as *concept* references. Our
  resonance tamer uses its own neighbour-band comparison algorithm. Do not
  use those product names in marketing or the UI.
* Mic models are our own voicings with generic names (no manufacturer or
  model names). Keep it that way; do not claim to emulate a specific brand
  model in marketing.
* Era presets are named after decades/genres. Artist names (Dennis Brown,
  Neptunes, Timbaland, Yeat, Quavo/Huncho) appear only in internal comments
  / docs as style references. **Do not use artist names in the product UI,
  preset names or ads** without permission (right of publicity / endorsement
  issues).
* The GUI is drawn entirely in code. No images or assets were copied.
  The design takes cues from a generic 1960s car-radio look (ribbed chrome,
  push keys, amber dial). No third-party logos or text are reproduced.
* "Cuzzi Box" name/logo: consider a trademark search before launch.

## 6. Decide the project's own licence

Until a commercial JUCE licence is in place, any distributed binary must be
AGPLv3 with source. Once licensed commercially, add a proprietary EULA for
customers.

## Fonts (embedded)
* Barlow Semi Condensed (SemiBold, Bold) - SIL Open Font License 1.1,
  `Resources/fonts/OFL-Barlow.txt`. Embedding in a commercial plug-in is fine;
  the font may not be sold on its own.
* Yellowtail - Apache License 2.0, `Resources/fonts/LICENSE-Yellowtail.txt`.
  Keep the license text with distributions.
* The "Cuzzi Box" nameplate is that font rendered through our own chrome
  shader; it is not copied from any mockup or third-party logo.
