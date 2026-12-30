#!/usr/bin/env bash
# Thin wrapper: canonical build lives in psp/CMakeLists.txt + psp/build.sh.
# psp-gcc compiles every src/*.c into build/CMakeFiles/okitsune.dir/src/*.obj,
# then links build/bin/okitsune, runs psp-fixup-imports/psp-prxgen ->
# build/bin/okitsune.prx, and CreatePBP.cmake packs build/bin/EBOOT.PBP.
exec "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/build.sh" "$@"
