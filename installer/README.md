# Installer scaffolding (not run, not signed)

Nothing in this folder has been executed or published. These are starting points for the release step,
which also needs code signing (Windows certificate, Apple Developer ID + notarisation) and the JUCE
commercial licence decision in `LICENSE-NOTES.md`.

| File | Tool | Output |
| --- | --- | --- |
| `windows/CuzziBoxVocalEra.iss` | Inno Setup 6 (`iscc`) | `CuzziBox-VocalEra-<ver>-Windows-Setup.exe` (VST3 to Common Files\VST3, optional Standalone, manual) |
| `macos/build-pkg.sh` + `macos/distribution.xml` | `pkgbuild` / `productbuild` (Xcode CLT) | `CuzziBox-VocalEra-<ver>-macOS.pkg` with AU, VST3 and Standalone as choosable components |

## Windows
1. Build (CI artifact or `cmake --build build --config Release`), then from the repo root:
   `iscc /DSourceDir="build\CuzziBoxVocalEra_artefacts\Release" /DAppVersion=0.1.0 installer\windows\CuzziBoxVocalEra.iss`
2. Sign the resulting .exe (`signtool sign /fd sha256 /tr <timestamp-url> /td sha256 ...`) - needs a certificate.

## macOS
1. Build universal (CI artifact), then: `installer/macos/build-pkg.sh <artefacts-dir> 0.1.0`
2. For distribution: set `DEV_ID_APP` / `DEV_ID_INSTALLER` (Developer ID identities) so the script signs
   the bundles and the pkg, then notarise: `xcrun notarytool submit <pkg> --keychain-profile <profile> --wait`
   and `xcrun stapler staple <pkg>`. Without them the script builds an unsigned pkg for testing only.
