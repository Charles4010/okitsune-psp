# 数据管线：从原版 `www/` 生成 `psp/data`（需要自备原版游戏）

> 本仓库不包含原版游戏或其转换产物。以下命令均在仓库根目录运行，默认原版资源位于 `./www`（`www/data/*.json`、`www/fonts/font_cn.ttf`、`www/audio/*.ogg`、`www/img/*` 等）。
> ⚠️ 管线由多轮迭代累积，**尚未完全自动化**；部分脚本有历史假设（文件名/中间产物）。欢迎提 PR 把它整理成一键脚本。

> **路径与字体**：工具不再写死个人机器路径。默认按仓库布局解析（`www/`、`psp/data/`、`psp/work/`），可用环境变量覆盖：`OKITSUNE_WWW_DIR`（原版 `www/`）、`OKITSUNE_DATA_DIR`、`OKITSUNE_WORK_DIR`、`OKITSUNE_PSP_DIR`、`OKITSUNE_GAME_FONT`（默认 `www/fonts/font_cn.ttf`）、`OKITSUNE_FALLBACK_FONTS`（`os.pathsep` 分隔）、`OKITSUNE_FONT`（`make_keyguide.py` 首选字体；不设时自动扫描 Windows/Linux/macOS 系统字体目录）、`OKITSUNE_MIRROR_TEX`（额外同步的 `data/tex`）。详见 `psp/tools/paths.py` 与根目录 README。

## 依赖

- Python 3（建议 3.10+）
- Pillow（`pip install pillow`）；部分历史脚本可能还用到标准库以外的包，报错时请补上
- Node/Edge 仅在音频转换的旧工具中需要

## 步骤（已知顺序，供参考）

### 1. 解密原版资源

```bash
python psp/tools/decrypt.py
```

读取 `www/data/System.json` 里的 `encryptionKey`，解密 `.rpgmvp` / `.rpgmvo` 到 `psp/work/img`（以及音频等）。如果原版素材本来就没有加密，此步可跳过/自行复制到 `psp/work/img`。

### 2. 图片转 PSP 贴图

```bash
python psp/tools/convert_tex.py
```

`psp/work/img/*` → `psp/data/tex/*.tex` + `psp/data/imgidx.bin`（characters 拆 4 个方向 piece、tilesets 48→32、pictures 按比例缩放等）。

随后重建界面专用贴图（**r7 起必需**，通用 `convert_tex` 会覆盖成旧结果）：

```bash
python psp/tools/convert_ui_tex.py
```

`system_Window` / `system_Menu_Cursor` 改 RGBA4444（保 alpha），`system_IconSet` 从原版 512×640 裁成原生 512×512（不再压扁图标）。旧件备份 `psp/work/ui_tex_backup_20261230/`。

### 3. 编译 JSON 数据与地图图集

```bash
python psp/tools/compile_data.py
```

`www/data/*.json` → `psp/data/sys.bin`、`db.bin`、`common.bin`、`map/mapNNN.bin`，并生成地图图集（`atlas_*`）。

### 4. 字体

```bash
python psp/tools/build_font.py
```

`www/fonts/font_cn.ttf` + 回退字体 → `psp/data/font/font.bin` 与 `psp/data/tex/font*.tex`。r7 起同时生成两套 strike：

- 旧 16px 图集 `font0..9.tex`（10 页，RGBA8888 fmt=2，给说话人/菜单/战斗等非 13.125px scale）；
- 原生 13.125px strike `font13_0..8.tex`（9 页，RGBA8888 fmt=2，逐字 bbox+MaxRects）+ `font.bin` 追加 `OKF13` 表；
- `font.bin` = `OKFNT` v1 表（2419 条×10B）+ `OKF13`（2419 条×20B），共 72,588 字节；`❤`/`∞` 由符号回退字体绘制；`font13_*.tex` 必须与 `font.bin` 同批生成。

标题预渲染字可用 `python psp/tools/make_title_text.py` 重新生成；按键说明卡用 `python psp/tools/make_keyguide.py`（r7 = v10，START→物品栏，无系统存档菜单）。注意 `build_font.py` 依赖字体发现顺序（`font_cn.ttf`→RiiT_F→系统 CJK/符号字体），换机器时以 `work/font_report.md` 的页数/hash 核对。

### 5. 立绘瘦身（如报 OOM）

```bash
python psp/tools/shrink_standing_tex.py
```

把 `standing_data.h` 列出的立绘缩到 ≤256×256。

### 6. 文件名安全化（真 PSP 必需）

```bash
python psp/tools/sanitize_asset_names.py psp/data --apply --out-map psp/work/asset_short_map.json
```

把含 `$ % ! ( ) [ ] ,`、空格、`-` 或超过 30 字节的文件名改为 `_<8位FNV1a>.<ext>`；引擎侧 `asset_short_name()` 做同样的映射。

### 7. 全屏贴图转 RGBA4444（VRAM 优化）

```bash
python psp/tools/convert_tex_4444.py psp/data --apply --orig-map psp/work/asset_short_map.json --backup-dir psp/work/tex_rgba_backup
```

`pictures_*` / `parallaxes_*` 的 fmt=2 RGBA8888 → fmt=1 RGBA4444（减半，可进 VRAM）。

### 8. 全部视差转 T8（r8 性能修复，必需）

```bash
python psp/tools/convert_parallax_t8.py          # 先 --check 可干跑
```

扫描 `imgidx.bin` 的所有 `parallaxes/` 条目（含 `!honden_0` 等经短哈希改名的物理文件），把 fmt=1 RGBA4444 / fmt=2 RGBA8888 转成 fmt=0 T8（512×512：512KB→256KB）。调色板 alpha 取映射到该调色板项的全部像素的均值，避免半透明云雾/光效只靠粗采样丢 alpha。r8 共转换 290 块：105,979,832 → 53,142,456 字节（43 块原本已是 T8）；当前 333 块视差全部为 fmt=0，合计 61,985,900 字节。原件备份在 `psp/work/tex_parallax_t8_orig_20261230/`。

### 8a. 事件页 `image.direction` / `image.pattern` → `mapimg.bin`（r9 必需）

```bash
python psp/tools/compile_map_images.py
```

从原版 `www/data/MapNNN.json` 的每个事件页读取 `image.direction` / `image.pattern`，写 `psp/data/mapimg.bin`（`OKMI` v1，54 maps，19,876 字节）。旧 `OKMAP` 事件块没有这两个字段；引擎在 `data.c: mapimg_apply()` 中叠加到 `MapEvent.page.img_dir/img_pat`。没有它，`$HUTON` 会把茶柱老师画成第 0 行黄猫/被褥、`$5` 会在竹筒打开前显示第 0 行黑狐（应为第 3 行全透明）。本脚本只读 JSON，独立于贴图步骤，可在任意时点重跑。

### 8b. 视差 512×128 切片（r9 必需，**必须在第 8 步之后**）

```bash
python psp/tools/rechunk_parallax_t8.py --check
python psp/tools/rechunk_parallax_t8.py --apply
```

r9 采用原版 1024×576 取景后，一帧最多可与 3×2 块 512×512 T8 相交（约 1.5MB），超过 1.5MB 纹理 VRAM 预算。脚本把 333 块 512×512 T8 纵向切成 1122 片 512×128（59 个视差条目），新物理名 `_<8位FNV1a>_<s>.tex`，并重写 `imgidx.bin`：`pr0` 改为 128px 行号、`pc0` 仍为 512px 列号（`imgidx` 70,426→83,756 字节，1143 条）。旧 333 文件 + 旧 `imgidx` 备份在 `psp/work/tex_parallax_rechunk_orig_20261230/`。顺序不能反：先 T8 再切片，否则切片仍是 4444/8888；`--check` 干跑可核对片数再 `--apply`。引擎侧 `ImgEnt` 已改为按 `npieces` 动态分配 `pieces/pc0/pr0`（最大 120 片），`mapscene.c` 以 `pr0*128` 定位切片。

### 8c. r10：地图名 / 対象者标记 / 动画表 / 超大角色图

```bash
python psp/tools/compile_data.py            # 地图名改用 MapNNN.displayName（重编 55 个 map）
python psp/tools/compile_target_flags.py    # [対象者]/[非対象者] → data/target.bin（OKTG v1）
python psp/tools/compile_animations.py      # MV Animations.json → data/anim.bin（OKAN v1）
python psp/tools/convert_big_characters.py --apply   # $ta / YUGE 单格贴图（在 convert_tex 之后、rechunk 之前）
```

- `compile_data.py`：地图名由 `MapInfos.json` 日文名改为 `MapNNN.json.displayName`（MapNameExtend；Map7=田园，Map2/18 为空，空名不回退）。只重编 map；sys/db/common hash 不变。
- `compile_target_flags.py`：`[対象者]` 365 个事件、`[非対象者]` 0 个 → `data/target.bin`（`OKTG` v1，1,833 字节）；`data.c map_load()` 末尾 `tgt_apply()` 填 `MapEvent.tgt`（bit0/bit1）。
- `compile_animations.py`：152 动画 / 2896 帧 / 7011 可绘制格，124 张贴图全部已在 imgidx；输出 `data/anim.bin` **91,904 字节**（SHA-256 `53FDB91F6FE22FA1DA132E778123F479FB643B6231D85CC00994E39E1DE070B5`）。注意布局为「3 个字符串长度连续 + 数据」，与 `src/anim.c` 对齐。
- `convert_big_characters.py --apply`：`$ta.png`（1296×1344，3×4 格 → 288×224）全部 12 格 → `characters_$ta_c{col}_r{row}.tex`；`YUGE.png`（2800×2000，12×8 → 156×167）生成 map14 事件块 12 格（col0..2×row0..3），其余 84 格回退指向 `c0_r0`。重写 imgidx 两条（`$ta` 12 片、`YUGE` 96 片）；旧 imgidx/旧贴图备份在 `work/bigchar_backup_20261230/`。必须在 `convert_tex.py` 之后、`rechunk_parallax_t8.py` 之前执行（脚本会重写 imgidx）；不留下透明占位文件。

管线执行完 r10 后的当前数据：`imgidx.bin` **87,043** 字节（1143 条）、`target.bin` 1,833 字节、`anim.bin` 91,904 字节、`mapimg.bin` 19,876 字节、1122 个视差切片、`$ta` 12 片 + `YUGE` 12 片新贴图，数据共 **6111** 个文件；`font.bin` 不变（72,588 字节，`73BB5F33…A34F`）。r10 前（r9）数据为 6087 个文件。

历史按需脚本仍保留（只处理特定地图；当前数据已全部 T8，不必重跑）：

```bash
python psp/tools/compress_touge_t8.py
python psp/tools/compress_torii_t8.py
python psp/tools/compress_zyuku_t8.py
```

这些历史脚本假定特定的 `parallaxes_!TOUGE1_*` / `!torii_*` / `!zyuku_*` 贴图存在，且 `compress_touge_t8.py` 使用 FNV 短名。可用环境变量 `OKITSUNE_MIRROR_TEX` 指定额外同步目录（如真机/PPSSPP 的 data/tex）。`tools/tex2png.py` 已修正 T8/RGBA4444 解码（调色板在文件头 +28，像素在 +1052），可用于核对转换后的观感。

### 9. 音频（尚未完全自动化）

引擎读取 `psp/data/audio/bgm|bgs|se/**/*.pcm` 与 `psp/data/audio/pcm/**`（s16le、立体声、44100Hz），原版是 `www/audio/**/*.ogg`。

- 现有半手工工具 `psp/tools/pcm_server.py`：设置 `OKITSUNE_AUDIO_ROOT` 指向你的 `data/audio`，用 Edge 浏览器以 WebAudio 解码 OGG → PCM（命令行传入 `bgm/xxx.ogg se/xxx.ogg ...`）。
- 欢迎贡献：用 ffmpeg 一键批量转换（`ffmpeg -i x.ogg -f s16le -ac 2 -ar 44100 x.pcm` 后按游戏读取的路径放置），并整理出文件名映射（游戏内 BGM/SE 名来自数据，如 BGM '1'、SE 'ka'）。

### 10. 校验与构建

```bash
python psp/tools/validate_data.py
cd psp && PSPDEV=/path/to/pspdev bash build.sh
```

把 `psp/build/bin/EBOOT.PBP` 与 `psp/data/` 放进 memstick 的 `PSP/GAME/OKITSUNE/` 下，用 PPSSPP 或真机运行。日志在 `ms0:/PSP/GAME/OKITSUNE/boot.log`。

## 调试小工具

- `tools/tex2png.py [-o OUT_DIR] file.tex ...`：查看 `.tex` 内容（默认输出到输入文件同目录；也可用 `OKITSUNE_PNG_OUT` 指定）
- `tools/patch_psp_save.py`：改 v2 存档（mapId/x/y/dir/switches/vars/items/selfswitches），用于做最小复现
- `tools/ppsspp_controls_original_pc.ini`：作者使用的 PPSSPP 键位参考（在 `psp/docs/` 也有一份）
