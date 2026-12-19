#!/usr/bin/env bash
# Usage: bash tools/tour.sh
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
if [[ -z ${CHROMA_HOST:-} ]]; then
    bash tools/build_host.sh
fi
host=${CHROMA_HOST:-build/host/chroma}
out=build/host/tour
mkdir -p "$out"
work=$(mktemp -d "$out/.capture.XXXXXX")
trap 'rm -f -- "$work/"*; rmdir -- "$work"' EXIT

capture() {
    local name=$1
    shift
    "$host" --save "$work" --snapshot "$work/$name" --quiet "$@"
}

for scene in title hub loadout upgrade codex story ending; do
    frames=40
    # A fresh profile leaves the hub for its introduction after the first frame.
    if [[ $scene == hub ]]; then
        frames=1
    fi
    capture "$scene" --scene "$scene" --frames "$frames"
    test -s "$work/$scene.ppm"
done

# Seed 1 puts a battle in the right-hand map card in districts 1 and 4.
# Walk to the portal, choose that card, and hold fire through both shots.
cat > "$work/fight.replay" <<'EOF'
0 down 120 280
33 move 120 200
2079 up 120 200
2145 tap 370 225
3510 down 414 384 1
7920 up 414 384 1
EOF

for district in 1 4; do
    name=run_district$district
    capture "$name" --scene run --district "$district" --seed 1 --frames 300 \
        --replay "$work/fight.replay" --snap-every 120
    test -s "$work/${name}_000.ppm"
    test -s "$work/${name}_001.ppm"
    mv -- "$work/${name}_000.ppm" "$work/${name}_120.ppm"
    mv -- "$work/${name}_001.ppm" "$work/${name}_240.ppm"
done

# Reach the result through the game's pause menu after fighting in district 1.
cp -- "$work/fight.replay" "$work/result.replay"
cat >> "$work/result.replay" <<'EOF'
7986 tap 458 14
8052 tap 240 301
EOF
capture result --scene run --district 1 --seed 1 --frames 270 --replay "$work/result.replay"
test -s "$work/result.ppm"

mv -- "$work/"*.ppm "$out/"
printf '[tour] snapshots in %s\n' "$out"
