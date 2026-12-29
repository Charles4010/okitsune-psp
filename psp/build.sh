#!/usr/bin/env bash
# Canonical engine build: source -> .obj -> ELF -> PRX -> EBOOT.PBP via CMake.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export PSPDEV="${PSPDEV:-/opt/pspdev}"
export PATH="$PSPDEV/bin:/mingw64/bin:/usr/bin:/bin:$PATH"
cd "$HERE"
cmake -S . -B build -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake" \
      -DCMAKE_BUILD_TYPE=Release
cmake --build build "$@"
echo "Built: $HERE/build/okitsune (ELF), build/okitsune.prx, build/EBOOT.PBP"
