cmake_minimum_required(VERSION 3.16)
project(okitsune C)

# Standard PSPSDK/pspdev CMake build.
# Configure with the pspdev toolchain (see build.sh):
#   cmake -S . -B build -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake \
#         -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#
# Every src/*.c is compiled by psp-gcc into build/CMakeFiles/okitsune.dir/src/*.obj,
# then linked into build/bin/okitsune (ELF), fixed up and converted to
# build/bin/okitsune.prx and packed into build/bin/EBOOT.PBP by PSPSDK
# CreatePBP.cmake.  Finished binaries live in build/bin/; CMake's own files
# stay in build/.

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(OKITSUNE_SOURCES
    src/main.c
    src/gfx.c
    src/input.c
    src/font.c
    src/audio.c
    src/data.c
    src/game.c
    src/interp.c
    src/message.c
    src/mapscene.c
    src/battle.c
    src/menu.c
    src/itemui.c
    src/title.c
    src/standing.c
    src/anim.c
)

add_executable(okitsune ${OKITSUNE_SOURCES})
set_target_properties(okitsune PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
target_include_directories(okitsune PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(okitsune PRIVATE
    -O2 -G0 -Wall
    -Wno-unused-variable
    -Wno-unused-function
    -Wno-unused-but-set-variable
    -Wno-unused-parameter
)
target_link_libraries(okitsune PRIVATE
    pspgu pspctrl pspdisplay pspge pspaudio pspaudiolib
    psputility psppower pspsdk
    vorbisfile vorbis ogg m
)

# PSPSDK helper (included by pspdev.cmake): links the PRX, runs
# psp-fixup-imports + psp-prxgen, generates PARAM.SFO and packs EBOOT.PBP.
set(BUILD_PRX ON)
create_pbp_file(
    TARGET okitsune
    TITLE "古今东西狐狸物语"
    ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/ICON0.PNG"
    BACKGROUND_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/PIC1.PNG"
    OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin"
    MEMSIZE 1
    BUILD_PRX
)
