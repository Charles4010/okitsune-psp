#!/usr/bin/env bash
# Canonical engine build: source -> .obj -> ELF -> PRX -> EBOOT.PBP via CMake.
#
# Requirements: pspdev (psp-gcc + psp/pspdev.cmake), CMake >= 3.16 and Ninja.
# Usage:
#   bash build.sh                    # uses PSPDEV (default /opt/pspdev)
#   PSPDEV=/path/to/pspdev bash build.sh
#   PSPDEV=/path/to/pspdev bash build.sh --clean
#
# Any remaining arguments are passed to `cmake --build build`.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export PSPDEV="${PSPDEV:-/opt/pspdev}"

if [ ! -d "$PSPDEV" ]; then
    echo "error: PSPDEV directory not found: $PSPDEV" >&2
    echo "       set PSPDEV to your pspdev prefix, e.g. PSPDEV=/path/to/pspdev bash build.sh" >&2
    exit 1
fi
if [ ! -f "$PSPDEV/psp/share/pspdev.cmake" ]; then
    echo "error: $PSPDEV/psp/share/pspdev.cmake not found; is PSPDEV a pspdev installation?" >&2
    exit 1
fi
if [ ! -x "$PSPDEV/bin/psp-gcc" ] && [ ! -x "$PSPDEV/bin/psp-gcc.exe" ]; then
    echo "error: psp-gcc not found in $PSPDEV/bin" >&2
    exit 1
fi
# psp-gcc from an MSYS2-based pspdev needs the MSYS2 runtime DLLs.  If PSPDEV
# lives inside an MSYS2 root (<root>/opt/pspdev), add <root>/mingw64/bin only
# when that directory exists.  Linux/macOS and self-contained Windows pspdev
# installations skip this branch.
if MSYS_ROOT="$(cd "$PSPDEV/../.." 2>/dev/null && pwd)"; then
    if [ -d "$MSYS_ROOT/mingw64/bin" ]; then
        export PATH="$MSYS_ROOT/mingw64/bin:$PATH"
    fi
fi
# Prepend only pspdev; keep the caller's PATH so system cmake/ninja are found.
export PATH="$PSPDEV/bin:$PATH"

CLEAN=0
if [ "${1:-}" = "--clean" ]; then
    CLEAN=1
    shift
fi
if [ "${1:-}" = "--" ]; then
    shift
fi
if [ "$CLEAN" = "1" ]; then
    rm -rf "$HERE/build"
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "error: cmake not found on PATH (install CMake; on MSYS2 use the MSYS2 shell)" >&2
    exit 1
fi
if ! command -v ninja >/dev/null 2>&1; then
    echo "error: ninja not found on PATH (install Ninja, or add pspdev/msys2 bin to PATH)" >&2
    exit 1
fi

cd "$HERE"
cmake -S . -B build -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake" \
      -DCMAKE_BUILD_TYPE=Release
cmake --build build "$@"
echo "Built: $HERE/build/bin/okitsune (ELF), build/bin/okitsune.prx, build/bin/EBOOT.PBP"
