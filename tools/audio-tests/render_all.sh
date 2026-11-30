#!/usr/bin/env bash
# Renders the listening-test clips into docs/audio-tests/ and the aliasing
# test renders into $WORK. Needs build/CuzziRender (CUZZI_BUILD_SNAPSHOT=ON).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
R="$(ls "$ROOT"/build/CuzziRender_artefacts/*/CuzziRender | head -1)"
SRC="${SRC:-/workspace/audio-src}"
WORK="${WORK:-/workspace/audio-work}"
OUT="$ROOT/docs/audio-tests"
mkdir -p "$OUT" "$WORK"
SING="$SRC/726747_12708796-hq.wav"; SS=31
RAP="$SRC/584036_10085250-hq.wav";  RS=23
PY="${PY:-python3}"   # needs numpy + soundfile
[ -f "$WORK/tones.wav" ] || "$PY" "$ROOT/tools/audio-tests/make_tones.py" "$WORK/tones.wav"
eras=(70s-dub 80s-soul 90s-rnb 2000s trap)

"$R" "$SING" "$OUT/00_before_sung-vocal_dry.wav" --start $SS --dur 10 --dry
for i in 0 1 2 3 4; do
  "$R" "$SING" "$OUT/0$((i+1))_after_era-${eras[$i]}.wav" --era $i --start $SS --dur 10
done
# tune A/B on the 90s R&B chain (compare with 03, same chain with tune off); chromatic snap
"$R" "$SING" "$OUT/06_after_90s-rnb_tune-natural.wav"  --era 2 --tune natural --key 9 --scale 7 --start $SS --dur 10
"$R" "$SING" "$OUT/07_after_90s-rnb_tune-hard-snap.wav" --era 2 --tune hard   --key 9 --scale 7 --start $SS --dur 10
# rap stem through Trap (with and without hard snap)
"$R" "$RAP" "$OUT/08_before_rap-vocal_dry.wav" --start $RS --dur 10 --dry
"$R" "$RAP" "$OUT/09_after_rap_era-trap.wav" --era 4 --start $RS --dur 10
"$R" "$RAP" "$OUT/10_after_rap_era-trap_tune-hard-snap.wav" --era 4 --tune hard --key 9 --scale 7 --start $RS --dur 10

# deliberately off-pitch take: the same singer pitch-shifted +40 cents (ffmpeg
# rubberband, formants kept), then natural vs hard snap on the 90s R&B chain
DET="$WORK/sung_detuned+40c.wav"
[ -f "$DET" ] || ffmpeg -v error -y -ss $((SS-3)) -t 14 -i "$SING" \
    -af "rubberband=pitch=1.02337:formant=preserved:pitchq=quality" -c:a pcm_f32le "$DET"
"$R" "$DET" "$OUT/11_before_sung-vocal_detuned+40c.wav" --start 3 --dur 10 --dry
"$R" "$DET" "$OUT/12_after_detuned_90s-rnb_tune-natural.wav"  --era 2 --tune natural --key 9 --scale 7 --start 3 --dur 10
"$R" "$DET" "$OUT/13_after_detuned_90s-rnb_tune-hard-snap.wav" --era 2 --tune hard    --key 9 --scale 7 --start 3 --dur 10

# pitch-accuracy renders: tune stage only (echo/space/width off so the pitch
# tracker isn't fooled by the doubler or reverb tails)
for t in off natural hard; do
  "$R" "$SING" "$WORK/pitch_sung_$t.wav" --era 2 --nofx --tune $t --key 9 --scale 7 --start $SS --dur 10
  "$R" "$DET"  "$WORK/pitch_detuned_$t.wav" --era 2 --nofx --tune $t --key 9 --scale 7 --start 3 --dur 10
done

# aliasing: stepped sines through each era (time effects off so spurs aren't smeared)
for i in 0 1 2 3 4; do
  "$R" "$WORK/tones.wav" "$WORK/alias_era$i.wav" --era $i --nofx --start 0 --dur 14 --preroll 0
  "$R" "$WORK/tones.wav" "$WORK/alias_era${i}_drive100.wav" --era $i --nofx --set drive=100 --start 0 --dur 14 --preroll 0
done
"$R" "$WORK/tones.wav" "$WORK/alias_dry.wav" --dry --start 0 --dur 14 --preroll 0
