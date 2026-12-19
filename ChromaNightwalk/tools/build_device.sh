#!/usr/bin/env bash
# Usage: bash tools/build_device.sh
set -euo pipefail
project="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
sdk="${ASTER_SDK:-$project/../../aster-sdk}"
if [[ -x "$sdk/aster" ]]; then
    cli=("$(cd "$sdk" && pwd)/aster")
elif [[ -f "$sdk/tools/aster.py" ]]; then
    cli=(python3 "$(cd "$sdk" && pwd)/tools/aster.py")
elif [[ -n ${ASTER_SDK:-} ]]; then
    echo "ASTER_SDK must point to a directory containing aster or tools/aster.py." >&2
    exit 1
else
    cli=(aster)
fi
cd "$project"
"${cli[@]}" build . --target riscv --aot
"${cli[@]}" verify dist/riscv/aster.chromanightwalk.ast --target riscv
