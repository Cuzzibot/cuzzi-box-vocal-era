#!/usr/bin/env bash
# Cuzzi Box Vocal Era - macOS installer (scaffolding: not run in this repo yet)
# usage: installer/macos/build-pkg.sh <artefacts-dir> <version>
#   <artefacts-dir> contains AU/, VST3/, Standalone/ (e.g. build/CuzziBoxVocalEra_artefacts/Release)
# Optional: DEV_ID_APP="Developer ID Application: ..." DEV_ID_INSTALLER="Developer ID Installer: ..."
set -euo pipefail
ART="${1:?artefacts dir}"; VER="${2:?version}"
NAME="Cuzzi Box Vocal Era"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"; OUT="$HERE/../../installer-out"; mkdir -p "$OUT"

stage() { # $1 id, $2 bundle path, $3 install location
    mkdir -p "$WORK/$1/root"
    cp -R "$2" "$WORK/$1/root/"
    if [ -n "${DEV_ID_APP:-}" ]; then
        codesign --force --deep --options runtime --timestamp --sign "$DEV_ID_APP" "$WORK/$1/root/$(basename "$2")"
    fi
    pkgbuild --root "$WORK/$1/root" --identifier "com.cuzzibox.vocalera.$1" --version "$VER" \
             --install-location "$3" "$WORK/$1.pkg"
}
stage au   "$ART/AU/$NAME.component"   "/Library/Audio/Plug-Ins/Components"
stage vst3 "$ART/VST3/$NAME.vst3"      "/Library/Audio/Plug-Ins/VST3"
stage app  "$ART/Standalone/$NAME.app" "/Applications"

cp "$HERE/../EULA-PLACEHOLDER.txt" "$WORK/"
PKG="$OUT/CuzziBox-VocalEra-$VER-macOS.pkg"
SIGN=(); [ -n "${DEV_ID_INSTALLER:-}" ] && SIGN=(--sign "$DEV_ID_INSTALLER")
productbuild --distribution "$HERE/distribution.xml" --package-path "$WORK" --resources "$WORK" "${SIGN[@]}" "$PKG"
echo "built $PKG"
[ -z "${DEV_ID_INSTALLER:-}" ] && echo "UNSIGNED: for testing only (see installer/README.md for notarisation)"
