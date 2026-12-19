#!/usr/bin/env bash
# Probe packaged audio assets with ffmpeg and ffprobe.
# Usage: bash tools/audio/probe_audio.sh
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"

probe() {
  local f="$1"
  if [ ! -f "$f" ]; then
    printf '%-24s MISSING\n' "$(basename "$f")"
    return
  fi
  local info
  info=$(ffprobe -v error \
      -show_entries stream=codec_name,sample_rate,channels \
      -show_entries format=duration,bit_rate,size \
      -of default=noprint_wrappers=1 "$f" 2>&1 | tr '\n' ' ')
  printf '%-24s %s\n' "$(basename "$f")" "$info"
}

echo "---- BGM (res/audio/*.mp3) ----"
for n in title hub district1 district2 district3 district4 district5 boss ending; do
  probe "$ROOT/res/audio/$n.mp3"
done

echo "---- LOUDNESS (res/audio/*.mp3, volumedetect) ----"
for n in title hub district1 district2 district3 district4 district5 boss ending; do
  f="$ROOT/res/audio/$n.mp3"
  [ -f "$f" ] || { printf '%-16s MISSING\n' "$n"; continue; }
  v=$(ffmpeg -hide_banner -nostats -i "$f" -af volumedetect -f null - 2>&1 \
      | grep -E 'mean_volume|max_volume' | tr '\n' ' ')
  printf '%-16s %s\n' "$n" "$v"
done

echo "---- SFX (res/audio/*.wav) ----"
for n in select move shoot hit break dash pickup error door explode skill victory defeat; do
  probe "$ROOT/res/audio/sfx_$n.wav"
done
