#!/bin/bash
# Cuzzi Box Vocal Era - per-user installer (no password).
# Right-click this file and choose Open the first time; after that, double-click is fine.

set -e
HERE="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$HERE"

NAME="Cuzzi Box Vocal Era"
VST3_SRC="$HERE/${NAME}.vst3"
AU_SRC="$HERE/${NAME}.component"
APP_SRC="$HERE/${NAME}.app"

VST3_DST="$HOME/Library/Audio/Plug-Ins/VST3/${NAME}.vst3"
AU_DST="$HOME/Library/Audio/Plug-Ins/Components/${NAME}.component"
APP_DST="$HOME/Applications/${NAME}.app"

echo "Cuzzi Box Vocal Era installer"
echo "Installing for this user (no password)..."
echo

copy_bundle() {
  src=$1
  dst=$2
  label=$3
  if [ ! -e "$src" ]; then
    echo "Could not find \"$label\" next to this installer."
    echo "Run it from the unzipped folder (the file should sit next to the plug-ins)."
    exit 1
  fi
  mkdir -p "$(dirname "$dst")"
  rm -rf "$dst"
  if command -v ditto >/dev/null 2>&1; then
    ditto "$src" "$dst"
  else
    cp -R "$src" "$dst"
  fi
  if [ "$(uname -s)" = Darwin ] && command -v xattr >/dev/null 2>&1; then
    xattr -cr "$dst" || true
  fi
  echo "Installed $label"
  echo "  -> $dst"
}

copy_bundle "$VST3_SRC" "$VST3_DST" "${NAME}.vst3"
copy_bundle "$AU_SRC"   "$AU_DST"   "${NAME}.component"
copy_bundle "$APP_SRC"  "$APP_DST"  "${NAME}.app"

echo
echo "Done, now rescan plugins in your DAW."
echo "You can close this window."
