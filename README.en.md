<div align="center">

<img src="docs/images/logo.png" alt="Nine-Tailed Okitsune Tale — PSP port" width="168">

# Nine-Tailed Okitsune Tale · PSP Port

**English** | [简体中文](README.md)

An unofficial C11 + PSPSDK port of the RPG Maker MV game *Nine-Tailed Okitsune Tale* ([古今东西狐狸物语 on Steam](https://store.steampowered.com/app/2348650/)) to the **PSP** (also runs on **PPSSPP**).

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP-b01c28)
![Engine](https://img.shields.io/badge/engine-C11%20%2F%20PSPSDK-00599C)
![Status](https://img.shields.io/badge/status-r10%20%C2%B7%20in%20development-orange)
![Game files](https://img.shields.io/badge/game%20files-not%20included-green)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

</div>

> [!WARNING]
> **This port is not finished, and it is not a complete playthrough yet.** r10 has been run on both PPSSPP (OpenGL) and a **real PSP**: on hardware (ms0 folder install, memory stick F:) boot, new game / Continue, map changes, save-point save (v3) / load and animation playback work (no FATAL/OOM/missing). **However, real-hardware performance is still poor: about 11–19 fps in maps (17 fps on the title screen), and large `tex vram full` fallbacks to main RAM are still frequent** — VRAM/performance optimisation is the next priority. The map16 tutorial battle, the map7 fire scene and other scenes have not yet been exercised on real hardware. Presentation details such as page-level moveRoute, animation SE/hue, hold-□ auto-repeat and the NearEventSensor save-point hint balloon are not done — see [#11](https://github.com/Charles4010/okitsune-psp/issues/11), the [r10 real-device log analysis](psp/docs/r10_real_device_boot_20261231.md) and [ROADMAP.md](ROADMAP.md).

> [!IMPORTANT]
> **You need your own legally obtained copy of the original game.** *Nine-Tailed Okitsune Tale* ([Steam page](https://store.steampowered.com/app/2348650/), publisher ChaoGames, ©2023 BAYACHAO) is not provided here. This repository **does not contain** original assets, the generated `psp/data/`, EBOOT/ISO/ZIP builds or save files; please do not upload or share `data/`, ISO/ZIP files or converted assets in this repository's issues, pull requests or releases. This is an unofficial, non-commercial fan project, not affiliated with or endorsed by the original author or publisher (see [NOTICE.md](NOTICE.md)). Please support the original game.
> **Please do not share `psp/data/` or release packages**: they contain converted original art, audio and text.

> **AI assistance**: a significant part of this project's C code, conversion tools and documentation was produced with the help of an AI coding assistant; see [Third-party components and AI disclosure](#third-party-components-and-ai-disclosure).

---

## Screenshots

All screenshots below are **the r10 release EBOOT running on PPSSPP** (960×544). See [docs/screenshots/README.md](docs/screenshots/README.md); for real-hardware runs see the [r10 real-device log analysis](psp/docs/r10_real_device_boot_20261231.md).

<p align="center">
  <img src="docs/screenshots/map7_fields.png" width="48%" alt="map7 田园: restored rice fields, map name and HUD">
  <img src="docs/screenshots/map7_fire.png" width="48%" alt="map7 家燃える: Show Animation 136 and screen colour tone 223">
</p>
<p align="center">
  <img src="docs/screenshots/map16_hurt.png" width="48%" alt="map16: hurt by a Kin-monini — 4 red hearts and 1 grey heart">
  <img src="docs/screenshots/map16_battle_clear.png" width="48%" alt="map16: Chabashira Kaneshige's dialogue after defeating all four Kin-monini">
</p>
<p align="center">
  <img src="docs/screenshots/savepoint.png" width="48%" alt="map19 torii save point: Save / Return to title / Cancel">
  <img src="docs/screenshots/max_heart.png" width="48%" alt="map16 max-heart +1 event">
</p>
<p align="center">
  <img src="docs/screenshots/map14_onsen.png" width="48%" alt="map14 Shikanoyu Onsen">
  <img src="docs/screenshots/map6_street.png" width="48%" alt="map6 Sando shopping street">
</p>

---

## Progress

| Part | Status |
| --- | --- |
| Title / Continue / item screen / single-slot save v3 | Working (verified on PPSSPP) |
| Maps, story, parallax, tiles, fonts (r5–r9) | Working; r9 restored the original 1024×576 framing + 1122 parallax strips; r7 added native 13.125px fonts and exact 32px tile sampling |
| Field combat / HP (r10) | Implemented and verified on PPSSPP: map16 tutorial battle (□ attack → 4 Kin-monini → Chabashira dialogue; contact hurts the player's hearts, all-dead revives) |
| Fire animation / screen colour tone (r10) | Implemented (map7 “家燃える” animation 136 + tone 223) |
| Dedicated save points (15 “セーブポイント” events) | Working (natural-position activation; Save / Return to title / Cancel; v3 save 12,490B verified) |
| Real PSP hardware (r10) | **Ran on 2026-12-31**: starts from the real memory stick (F:, ms0 folder install); new game / Continue, map changes, save-point v3 save (7,684B) and reload, `anim.bin` (152 animations) load + play all work; 0 FATAL/OOM/missing in the r10 sections. **Still to fix**: 11–19 fps, frequent `tex vram full`, 17 fps title; map16 battle, fire scene etc. not yet covered on hardware |
| Page-level moveRoute, animation SE/hue, hold-□ auto-repeat, NearEventSensor balloon, etc. | Not done — see [#11](https://github.com/Charles4010/okitsune-psp/issues/11) |
| Full-game playthrough / full map-by-map comparison | Not verified |

## Features

- **A native PSP program, not an emulator**: C11 + PSPSDK/libgu, drawing directly through GU; no original JS runtime.
- **Original framing**: the map world layer follows the original 1024×576 framing (683×384 logical pixels) scaled to 480×272, while UI/text/HUD stay at native pixel size; parallaxes are cut into 512×128 T8 strips that fit in about 1.5MB of texture VRAM.
- **Field combat and HP**: implements the original MV event semantics — `311/317`, `122` kind5, `285`, CE7/CE8 `[対象者]`, `enemyDamage[]`, self-switch script conditions, all-dead → SW9 → CE14; □ is the original Shift key (no longer a dash key).
- **MV Show Animation + screen colour tone**: `data/anim.bin` (152 animations / 2896 frames / 7011 cells) with `anim.c`, supporting position / scale / rotation / mirror / opacity / blend / screen flash; tone 223 overlays the world and heart HUD (windows, text and gold stay untinted).
- **Dedicated save points**: 15 “セーブポイント” events follow the original CE132 flow (Save / Return to title / Cancel); a single local save `save/save00.bin` (v3 includes paramPlus and stays compatible with v2 saves).
- **Clear Chinese/Japanese fonts**: native 13.125px bitmap strikes (dialogue / choices / items / objective hints / HUD / speaker names at 1:1); oversized `$ta` / `YUGE` character sheets are split into per-cell textures (288×224 / 156×167).
- **Reproducible data pipeline**: `psp/tools/` contains decryption, texture / font / animation / map / save converters, with paths controlled by `OKITSUNE_*` environment variables ([DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md)).

## Controls

| PSP button | Map / gameplay | Menus / dialogue |
| --- | --- | --- |
| D-pad / analog stick | Move, turn (does not trigger talk/examine/save points) | Choose |
| ○ | Confirm, examine, talk, advance text; hold to fast-forward | Confirm |
| × | Cancel / back; on the map opens the item/change screen | Back |
| □ | Field attack (original Shift); hide/show the message window in dialogue | Hide/show message window |
| △ / START | Open the item screen (same as ×) | — |
| SELECT | Key guide card | — |
| R | Warp-jewel shortcut (requires obtaining the warp jewel first; original V key) | Item-screen tab switch |
| L / R | Item screen “Items / Key items” tab switch | — |

(Since r6 the direction keys only move and text shows PSP button names; since r10 □ no longer dashes and triggers the field attack. See [psp/docs/CONTROLS_WIP.md](psp/docs/CONTROLS_WIP.md).)

## What was tested

| Environment | Result |
| --- | --- |
| PPSSPP (OpenGL, 960×544 captures) | r10: map16 tutorial battle (hurt hearts 5→4→3, 4 Kin-monini defeated→SW76→Chabashira dialogue, all-dead→CE14→map3, max hearts MHP/HP 5→6), map7 fire 59 fps, map7 rice fields, map14 steam, map2/7/19 save points, v3 save save/load; `build.sh --clean` 0 warnings; 0 FATAL/OOM/missing; steady 56–59 fps |
| Real PSP (r10, 2026-12-31) | **ms0 folder install ran successfully** (memory stick F:; r10 EBOOT 1,030,714B + 6111 data files): among 6 boots there were 2 long sessions (new game map4→1→5→7→5→1→2; Continue map2→3→2) — `imgidx 87043`, `target.bin` loaded, `anim.bin` 152 animations loaded + played 137, **0 FATAL/OOM/missing**; the device wrote a v3 save `SAVE00.BIN` (7,684B, map2 26,7 facing up) and loaded it back. **Issues**: 11–19 fps (17 fps title), `tex vram full` 52 / 30 times (`pictures_*`/parallax strips falling back to main RAM, `sync` 30–51ms); map16 tutorial battle, map7 fire, map7 `$ta` fields (only passed through), map14 steam not yet covered on hardware |
| Automated tests | No CI yet; regressions use an isolated PPSSPP instance + debugger-injected buttons (`input.buttons.press/send`) + logs/captures; scripts live in the author's `psp/work/` (not committed). Real-device log analysis: [r10 real-device record](psp/docs/r10_real_device_boot_20261231.md) |

Feedback from running r10 on a real PSP (especially title loading time, frame rate, `tex vram full`/OOM, animation performance) and from PSP-1000/2000/3000 users is welcome. [Open a new issue →](https://github.com/Charles4010/okitsune-psp/issues/new)

## Try it now

The repository does not contain runnable data or release packages; build them yourself:

1. Generate `psp/data/` from your own legally obtained copy of the original `www/` following [psp/docs/DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md) (the audio part is currently semi-manual).
2. Build `psp/build/bin/EBOOT.PBP` with pspdev + CMake/Ninja following [psp/README.md](psp/README.md) or [Building the EBOOT](#building-the-eboot) below.
3. Copy `EBOOT.PBP` and `data/` to `ms0:/PSP/GAME/OKITSUNE/` on a memory stick (CFW required); see the `psp/dist` guide for ISO creation. Saves are written to `ms0:/PSP/GAME/OKITSUNE/save/save00.bin`.
4. **Please do not share `data/`, EBOOT, ISO/ZIP**: they contain converted original assets.

The maintainer's local r10 release artifacts (not in the repository): `OKITSUNE_PSP_MEMSTICK_20261231_r10.zip` (803,057,657B, SHA-256 `5c572d3e…240d`) and `OKITSUNE_PSP_ISO_20261231_r10.zip` (805,122,545B, `f2e71f16…3285`); EBOOT `4BCC8B99…D546`, PRX `C9BCEDF1…5FA5`, ISO `17830586…CF2C`. Full hashes are in [psp/docs/STATUS.md](psp/docs/STATUS.md) and `psp/dist/SHA256SUMS.txt`.

## Known issues / next steps / how to help

- **r10 presentation gaps** ([#11](https://github.com/Charles4010/okitsune-psp/issues/11)): page-level moveRoute, 205 route code 13 (knock-back), animation SE/hue/target flash, approximate grey/negative channels of the screen tone, hold-□ auto-repeat, NearEventSensor save-point hint balloon.
- **Real-hardware performance (r10 measured)**: r10 has been run on a real PSP (ms0 folder install, memory stick F:); maps run at about 11–19 fps and the title at 17 fps, `tex vram full` is still frequent (52 times in the first session / 30 times in the second), `sync` 30–51ms → **VRAM / picture-texture optimisation is the next priority** (see the [r10 real-device log analysis](psp/docs/r10_real_device_boot_20261231.md) and [#4](https://github.com/Charles4010/okitsune-psp/issues/4), [#12](https://github.com/Charles4010/okitsune-psp/issues/12)). Map16 tutorial battle / fire scene etc. still need a real-device pass.
- **Still to do**: slow title/menu loading on real hardware ([#4](https://github.com/Charles4010/okitsune-psp/issues/4)), one-command data pipeline / audio automation ([#8](https://github.com/Charles4010/okitsune-psp/issues/8)), GitHub Actions build check ([#9](https://github.com/Charles4010/okitsune-psp/issues/9)).
- **Not verified**: full map-by-map comparison, full-game playthrough; the LINEAR world layer looks slightly soft; map18 EV215 parallel-event loop (an existing interpreter limitation; 59 fps on PPSSPP).
- **We need help**: this port is developed by one person in their spare time. It can already boot, show the story, walk around maps and do field combat, but many hard parts remain (see [ROADMAP.md](ROADMAP.md)). Issues, pull requests, tests and documentation are all welcome — especially PSP graphics/performance, RPG Maker MV plugin semantics, audio pipeline and real-hardware testing. Start with [CONTRIBUTING.md](CONTRIBUTING.md).

## Changelog

| Version | Date | Main changes | Details |
| --- | --- | --- | --- |
| r10 | 2026-12-31 | Field combat/HP, fire animation & screen tone, `$ta`/`YUGE` per-cell textures, map displayName, dedicated save-point selection, save v3, □ no longer dashes | [r10 notes](psp/docs/r10_field_combat_anims_20261231.md) |
| r9 | 2026-12-30 | Event-page `image.direction/pattern` (map3 teacher, map5 ghosts), original 1024×576 framing, 512×128 parallax strips | [r9 notes](psp/docs/r9_scene_fidelity_20261230.md) |
| r8 | 2026-12-30 | Texture VRAM extended to ~1.5MB (reusing the depth area), all parallaxes T8, drop legacy font pages on maps; fixed real-device 16–19 fps and map3 OOM | [r8 notes](psp/docs/r8_perf_memory_20261230.md) |
| r7 | 2026-12-30 | Exact 32px tiles / pixel-snapped sampling, native 13.125px fonts, removal of XMB save UI, original `Scene_Item` item screen | [r7 notes](psp/docs/r7_ui_render_20261230.md) |
| r6 | 2026-12-30 | Direction keys only move, PSP button prompts, save-menu freeze fix (float→`fbits`), region 254 passability fix | [r6 notes](psp/docs/r6_input_fix_20261230.md) |
| r5 | 2026-12-29 | Progress save v2, direct title Continue, objective hints, map16 parallax T8, HUD fixes | [r5 notes](psp/docs/r5_playthrough_20261229.md) |

More detailed per-version records (hashes, validation logs, sync status) are in [psp/docs/STATUS.md](psp/docs/STATUS.md); build/licence cleanup notes are in [psp/docs/review_fixes_20261230.md](psp/docs/review_fixes_20261230.md).

---

## Directory layout

```
psp/
  CMakeLists.txt   PSPSDK/CMake project (src/*.c → build/bin/okitsune.prx → build/bin/EBOOT.PBP)
  build.sh         configure + build (needs PSPDEV; --clean for a clean rebuild)
  src/             all C sources (C11, no original JS runtime)
  resources/       PBP icon/background — self-made placeholder art in the repo (no original art committed)
  tools/           asset decryption, data compiling, texture/font/animation converters, ISO helpers; paths.py
  docs/            architecture, data pipeline, per-version dev notes and screenshots (some historical)
docs/screenshots/  r10 screenshots running on PPSSPP (960×544)
docs/images/       game logo (for display only; copyright the original author)
README.md / README.en.md / ROADMAP.md / CONTRIBUTING.md / NOTICE.md / THIRD_PARTY_NOTICES.md / LICENSE
```

## Building the EBOOT

Requirements:

- PSPSDK ([pspdev](https://github.com/pspdev/pspdev)) toolchain (`psp-gcc`, `psp/pspdev.cmake`, `pack-pbp`, etc.). The scripts default to `PSPDEV=/opt/pspdev`; point the environment variable to any installation.
- CMake ≥ 3.16, Ninja
- Python 3 + Pillow (only needed for generating data / running helper scripts)

Linux / macOS:

```bash
cd psp
PSPDEV=/path/to/pspdev bash build.sh          # add --clean for a clean rebuild
# outputs: psp/build/bin/EBOOT.PBP, psp/build/bin/okitsune.prx, psp/build/bin/okitsune (ELF)
```

Windows (MSYS2 bash; note MSYS2 `/d/...` paths):

```bash
cd psp
PSPDEV=/d/msys64/opt/pspdev bash build.sh --clean
```

`build.sh` adds `$PSPDEV/bin` to `PATH` and does **not** hard-code `/mingw64/bin`; it only adds `<msys-root>/mingw64/bin` when pspdev lives inside an MSYS2 root and that directory exists (psp-gcc needs the MSYS2 runtime DLLs there). The current source builds cleanly with **0 warnings** under GCC 15.2.0 (r10: PRX 742,142B, EBOOT 1,030,714B). To repack the PBP manually, use `tools/make_pbp.sh` (also reads `PSPDEV`).

> Absolute paths in historical documents (`E:\...`, `D:\...`) are the author's local notes, kept for traceability only; after cloning, follow this README and the scripts. `resources/*.PNG` in the repository are copyright-free placeholders and can be replaced.

## Data (`psp/data`) is not in this repository

The engine needs `psp/data/` (`sys.bin`, `db.bin`, `common.bin`, `map/*.bin`, `font/*`, `tex/*`, `audio/pcm/*`, etc.), all converted from the original game's `www/`, and **not distributed with this repository**. See [psp/docs/DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md) for the pipeline and dependencies; it is not fully automated yet (especially audio) — help turning it into one command is welcome.

The tools resolve `www/`, `psp/data/` and `psp/work/` relative to the repository, independent of the current working directory; if the original game lives elsewhere, override them with environment variables (`export` on Linux/macOS, `$env:NAME='...'` in Windows PowerShell):

| Environment variable | Purpose | Default |
|---|---|---|
| `OKITSUNE_WWW_DIR` | original game `www/` (input) | `<repo>/www` |
| `OKITSUNE_DATA_DIR` | generated `psp/data/` (output) | `<repo>/psp/data` |
| `OKITSUNE_WORK_DIR` | intermediate work directory | `<repo>/psp/work` |
| `OKITSUNE_PSP_DIR` | `psp/` project directory | parent of the scripts directory |
| `OKITSUNE_GAME_FONT` | body font `font_cn.ttf` | `<www>/fonts/font_cn.ttf` |
| `OKITSUNE_FONT` | preferred font for `make_keyguide.py` | auto-scanned system fonts |
| `OKITSUNE_FALLBACK_FONTS` | fallback fonts for missing glyphs (`os.pathsep`-separated) | auto-scanned system fonts |
| `OKITSUNE_MIRROR_TEX` | extra `data/tex` to sync (e.g. memory stick / emulator) | none |
| `OKITSUNE_AUDIO_ROOT` | audio root for `pcm_server.py` | required |
| `OKITSUNE_PNG_OUT` | PNG output directory for `tex2png.py` | directory of the input file |

For example, with the original game at `D:\Games\FoxTale\www`:

```bash
export OKITSUNE_WWW_DIR=/d/Games/FoxTale/www
python psp/tools/decrypt.py
python psp/tools/convert_tex.py
python psp/tools/compile_data.py
python psp/tools/build_font.py
```

The scripts no longer contain any machine-specific absolute paths; `check_all_glyphs.py`, `make_keyguide.py` and others share the same path/font discovery logic.

## What can I do without data?

- Compile / static-check, review the C code, fix TODOs;
- Generate data from your own copy of the original assets, run `EBOOT.PBP` on PPSSPP and report `boot.log` / reproduction steps;
- Help reproduce, diagnose and fix items in [ROADMAP.md](ROADMAP.md) and send pull requests.

## License & credits

- **Original game**: *Nine-Tailed Okitsune Tale* / 《古今东西狐狸物语》 ([Steam App 2348650](https://store.steampowered.com/app/2348650/), published by ChaoGames, ©2023 BAYACHAO). Its characters, art, music, text and trademarks belong to the original author/publisher; this repository does not contain those assets. `docs/images/logo.png` (the in-game logo, resized for display) and `docs/screenshots/` (r10 gameplay frames) contain original art/text for demonstration only and are **not covered by the MIT licence**. See [NOTICE.md](NOTICE.md).
- **Original source code, conversion scripts and documentation in this repository**: **MIT License** (see [LICENSE](LICENSE)).
- **PSP port**: okitsune-psp contributors (maintainer: Charles4010).
- **Third-party components**: PSPSDK / pspdev (BSD-3-Clause), Tremor (libvorbisidec) / libogg / libvorbis (BSD-3-Clause, Xiph.Org), Python / Pillow (for tools). Full notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- **Related project**: [Br1skyy/F-H-PSP](https://github.com/Br1skyy/F-H-PSP) (another RPG Maker MV → PSP native port, MIT) is acknowledged as a related open-source project; a source comparison on 2026-12-30 found no direct copying.
- **AI assistance**: much of this project's C code, conversion tools and documentation was produced or modified with the help of an AI coding assistant, integrated, tested and iterated by the maintainer. AI output may contain mistakes or omissions; third-party licences and credits are unaffected by AI assistance. See [NOTICE.md](NOTICE.md) and [Third-party components and AI disclosure](#third-party-components-and-ai-disclosure).

## Third-party components and AI disclosure

- **Third-party build/runtime components**: this project links PSPSDK / pspdev (BSD-3-Clause; the GU framebuffer/present flow in `main.c` and `gfx.c` follows PSPSDK GU samples), Tremor (libvorbisidec), libogg and libvorbis (BSD-3-Clause, Xiph.Org; `audio.c` uses them to decode/play audio). Full copyrights and licences: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- **GPL**: this repository contains no GPL-licensed source code; PPSSPP (GPL) is only used as an external emulator for testing, not linked or distributed here.
- **Related project F-H-PSP**: [Br1skyy/F-H-PSP](https://github.com/Br1skyy/F-H-PSP) is another RPG Maker MV → PSP native port (Fear & Hunger, MIT). A comparison of this repository's C source with its public source on 2026-12-30 found no direct copying; its open-source reference value is gratefully acknowledged. If specific code is borrowed later, it will be noted in source comments, this README and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- **AI assistance**: much of this project's C code, Python tools and documentation was generated/modified with the help of an AI coding assistant (DeepSeek), then integrated, tested and iterated by the maintainer. AI output may contain mistakes or omissions; code review, issues and pull requests are welcome.
- **Thanks**: to the reviewers who commented on `build.sh`, hard-coded paths, compiler warnings and licence/attribution, and to all testers and contributors.
