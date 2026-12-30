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

### 3. 编译 JSON 数据与地图图集

```bash
python psp/tools/compile_data.py
```

`www/data/*.json` → `psp/data/sys.bin`、`db.bin`、`common.bin`、`map/mapNNN.bin`，并生成地图图集（`atlas_*`）。

### 4. 字体

```bash
python psp/tools/build_font.py
```

`www/fonts/font_cn.ttf` + 回退字体 → `psp/data/font/font.bin` 与 `psp/data/tex/font*.tex`（16px/T8）。标题预渲染字可用 `python psp/tools/make_title_text.py` 重新生成。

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

### 8. 选定视差转 T8（内存优化，按需）

```bash
python psp/tools/compress_touge_t8.py
python psp/tools/compress_torii_t8.py
python psp/tools/compress_zyuku_t8.py
```

这些历史脚本假定特定的 `parallaxes_!TOUGE1_*` / `!torii_*` / `!zyuku_*` 贴图存在，且 `compress_touge_t8.py` 使用 FNV 短名；按当前数据实际文件名调整即可。可用环境变量 `OKITSUNE_MIRROR_TEX` 指定额外同步目录（如真机/PPSSPP 的 data/tex）。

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
