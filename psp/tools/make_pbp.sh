#!/usr/bin/env bash
# Fallback: convert the CMake-linked ELF to PRX and pack EBOOT.PBP explicitly.
# (CMake's generated post-build.sh can mangle non-ASCII workspace paths.)
# Normally `build.sh` already produces build/bin/EBOOT.PBP; this script is
# kept for users who need to repack after a manual link.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PSPDEV="${PSPDEV:-/opt/pspdev}"
if MSYS_ROOT="$(cd "$PSPDEV/../.." 2>/dev/null && pwd)"; then
    if [ -d "$MSYS_ROOT/mingw64/bin" ]; then
        export PATH="$MSYS_ROOT/mingw64/bin:$PATH"
    fi
fi
export PATH="$PSPDEV/bin:$PATH"
if [ ! -x "$PSPDEV/bin/psp-fixup-imports" ] && [ ! -x "$PSPDEV/bin/psp-fixup-imports.exe" ]; then
    echo "error: pspdev tools not found under $PSPDEV/bin; set PSPDEV=/path/to/pspdev" >&2
    exit 1
fi
cd "$HERE/build/bin"
TITLE="$(printf '\u53e4\u4eca\u4e1c\u897f\u72d0\u72f8\u7269\u8bed')"
"$PSPDEV/bin/psp-fixup-imports" okitsune
"$PSPDEV/bin/psp-prxgen" okitsune okitsune.prx
"$PSPDEV/bin/mksfoex" -d MEMSIZE=1 -s APP_VER= "$TITLE" PARAM.SFO
"$PSPDEV/bin/pack-pbp" EBOOT.PBP PARAM.SFO ../../resources/ICON0.PNG NULL NULL ../../resources/PIC1.PNG NULL okitsune.prx NULL
rm -f PARAM.SFO
echo "PRX: $(sha256sum okitsune.prx | cut -d' ' -f1)"
echo "PBP: $(sha256sum EBOOT.PBP | cut -d' ' -f1)"
