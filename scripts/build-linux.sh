#!/usr/bin/env bash
# Local Linux build + checks (what was used on the dev box).
# Usage: scripts/build-linux.sh [path-to-local-JUCE-checkout]
set -euo pipefail
cd "$(dirname "$0")/.."
EXTRA=()
if [ $# -ge 1 ]; then EXTRA+=("-DFETCHCONTENT_SOURCE_DIR_JUCE=$1"); fi
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCUZZI_BUILD_SNAPSHOT=ON "${EXTRA[@]}"
cmake --build build -j"$(nproc)"
xvfb-run -a ./build/CuzziDspCheck_artefacts/Release/CuzziDspCheck
xvfb-run -a ./build/CuzziSnapshot_artefacts/Release/CuzziSnapshot docs
