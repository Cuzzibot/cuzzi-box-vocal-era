#!/usr/bin/env bash
# Runs pluginval (strictness 10) on the Linux VST3. Pass the pluginval binary path.
set -euo pipefail
cd "$(dirname "$0")/.."
PV="${1:-pluginval}"
mkdir -p docs/pluginval
xvfb-run -a "$PV" --strictness-level 10 --validate-in-process --output-dir docs/pluginval \
  --validate "build/CuzziBoxVocalEra_artefacts/Release/VST3/Cuzzi Box Vocal Era.vst3"
