#!/usr/bin/env bash
# Convert the CMake-linked ELF to PRX and pack EBOOT.PBP explicitly.
# (CMake's generated post-build.sh mangles non-ASCII workspace paths.)
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export PSPDEV="${PSPDEV:-/opt/pspdev}"
export PATH="$PSPDEV/bin:/mingw64/bin:/usr/bin:/bin:$PATH"
cd "$HERE/build"
TITLE="$(printf '\u53e4\u4eca\u4e1c\u897f\u72d0\u72f8\u7269\u8bed')"
"$PSPDEV/bin/psp-fixup-imports" okitsune
"$PSPDEV/bin/psp-prxgen" okitsune okitsune.prx
"$PSPDEV/bin/mksfoex" -d MEMSIZE=1 -s APP_VER= "$TITLE" PARAM.SFO
"$PSPDEV/bin/pack-pbp" EBOOT.PBP PARAM.SFO ../resources/ICON0.PNG NULL NULL ../resources/PIC1.PNG NULL okitsune.prx NULL
rm -f PARAM.SFO
echo "PRX: $(sha256sum okitsune.prx | cut -d' ' -f1)"
echo "PBP: $(sha256sum EBOOT.PBP | cut -d' ' -f1)"
