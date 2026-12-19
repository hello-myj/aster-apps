#!/usr/bin/env bash
# ChromaNightwalk - host build (headless, for fast iteration).
# Usage: bash tools/build_host.sh
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
mkdir -p build/host

# Every game source except the Aster device backend.
# src/data/*.c holds the generated content tables and must be compiled too.
SRCS=()
for file in src/*.c src/data/*.c; do
    if [[ $file != src/platform_aster.c ]]; then
        SRCS+=("$file")
    fi
done

cc -std=c11 -O2 -Wall -Wextra -Isrc \
  "${SRCS[@]}" host/host_main.c \
  -o build/host/chroma

echo "[host] built build/host/chroma"
