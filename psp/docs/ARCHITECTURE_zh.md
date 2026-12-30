# 古今东西狐狸物语 PSP 移植工程

## 目录结构（清理后）

```
psp/
  CMakeLists.txt        # 标准 PSPSDK/CMake 工程定义（14 个 src/*.c -> 对象 -> PRX -> EBOOT）
  build.sh              # 配置并调用 CMake 构建（薄脚本，不含手写编译/链接规则）
  src/                  # 全部 .c / .h 源码
  resources/            # ICON0.PNG / PIC1.PNG（PBP 资源）
  data/                 # 运行时资源（5288 个文件；短哈希安全名 + 4444 贴图）
  tools/                # 数据转换脚本、诊断/自动化工具、paths.py 路径与字体发现
  docs/                 # 对照记录/截图/STATUS
  build/                # CMake 生成：对象/配置 + bin/（ELF、PRX、EBOOT）
  dist/                 # 发布 ISO/ZIP/安装指南（old/ 为历史包）
  work/                 # 中间产物、日志、备份（legacy_make_20261229 为旧 Makefile/.o）
```

## 引擎构建（CMake + PSPSDK）

环境：pspdev 工具链（默认 `PSPDEV=/opt/pspdev`，可用环境变量覆盖）与 CMake ≥ 3.16、Ninja。Windows 下请用 MSYS2 bash 并把 `PSPDEV` 指向 pspdev 前缀（如 `/d/msys64/opt/pspdev`）。

```bash
cd psp
PSPDEV=/opt/pspdev bash build.sh          # 加 --clean 清理后重建
# 等价于：
# export PSPDEV=/opt/pspdev
# export PATH=$PSPDEV/bin:$PATH            # 仅 MSYS2 下且存在 <msys-root>/mingw64/bin 时自动补运行时目录
# cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DCMAKE_BUILD_TYPE=Release
# cmake --build build
```

构建流程（由 CMake/pspdev.cmake + CreatePBP.cmake 驱动，全部从源码开始）：

1. `src/*.c` 由 `psp-gcc` 编译为 `build/CMakeFiles/okitsune.dir/src/*.c.obj`（14 个对象）。
2. 链接为 `build/bin/okitsune`（ELF），随后 `psp-fixup-imports`、`psp-prxgen`。
3. 生成 `build/bin/okitsune.prx`、`build/bin/PARAM.SFO`，由 `pack-pbp` 打成 `build/bin/EBOOT.PBP`。
4. `build/compile_commands.json` 记录每条实际编译命令。

成品统一放在 `build/bin/`，`build/` 根目录只保留 CMake 生成文件；源码目录不再存放 `.o` / `.elf` / 预编译 PRX；旧 Makefile 与旧对象全部归档在 `work/legacy_make_20261229/`。
`tools/build_engine.sh` 只是调用 `build.sh` 的薄包装。

r5 最终构建（2026-12-29）：`EBOOT.PBP` 1,008,674 字节，SHA-256 `A7D064938F5DE03295D000AACF5732BF69DDEF769E216B11F37228701ADC964C`；`okitsune.prx` 720,102 字节，SHA-256 `B01149B93202F025009DFEDEF12589513745674D33A1C0281963FEE77677D21B`。历史验证见 `docs/r5_playthrough_20261229.md`。最新构建见 `docs/review_fixes_20261230.md`。

## 数据准备流程

从原始 `www/` 生成 `psp/data` 后（文本/贴图/音频转换脚本见 `tools/`；路径与字体由 `tools/paths.py` 解析，可用 `OKITSUNE_WWW_DIR`、`OKITSUNE_DATA_DIR`、`OKITSUNE_WORK_DIR` 等覆盖），需按顺序执行：

```bash
# 全新生成的 data：
python tools/sanitize_asset_names.py data --apply --out-map work/asset_short_map.json
# 当前这棵树若已是 r2 的 _XX 名字，再加 --orig-map work/asset_rename_r2_map.json，
# 并照常输出 work/asset_short_map.json。该步骤把含 $ % ! ( ) [ ] , 空格 - 或
# >30 字节的文件名改为 _<8位FNV1a>.<ext>（真 PSP 只接受 ≤30 字节安全名）。
python tools/convert_tex_4444.py data --apply --orig-map work/asset_short_map.json \
       --backup-dir work/tex_rgba_backup
# 把 pictures_* / parallaxes_* 的 fmt=2 RGBA8888 转成 fmt=1 RGBA4444（体积/带宽减半，可放入 VRAM）。
```

本轮的 4444 转换原件备份在 `work/tex_rgba_backup_20261229/`（692 个文件）；已有 72 个 fmt=0 T8 视差/界面贴图保持 T8。

**map16 视差内存修复（2026-12-29 r5）**：`tools/compress_touge_t8.py` 把 map16 的 30 张 `!TOUGE1` 视差（短哈希名 `_xxxxxxxx.tex`）从 fmt=1 RGBA4444 转为 T8，13,400,904 → 6,716,232 字节；原件备份在 `work/tex_touge_t8_orig_20261229/`。同时 `src/mapscene.c` 只对与镜头相交的视差块调用 `tex_get_piece()`，不再一次性读入全部 30 块。两处一起修复了 map16 进入时 `atlas_m016_2` 处 OOM 以及 HUD 字体页被挤占的问题；`psp/data/tex` 与 ms0 已同步。

## 渲染/VRAM 架构（2026-12-29 性能修复）

- 帧缓冲：5650 双缓冲（`fb0=0x00000000`, `fb1=0x00044000`），depth `0x00088000`，纹理 VRAM 区 `0x040CC000..0x04200000`（约 1.2MB）。
- `pictures_*` / `parallaxes_*` 的 4444/T8 贴图由 `tex_upload()` 直接上传到 VRAM（CPU 写 VRAM + `sceGuTexSync()`），带免费块分配与 LRU 驱逐；VRAM 不足时才回退主内存。
- 地图 atlas、字体、角色小图仍为 8888 主内存贴图（实测这部分在真机上足够快；全屏图片在 RAM 中采样才会使 `sceGuSync` 达到 55–149ms）。
- 性能计数：`boot.log` 每 300 帧输出 `stats ... fin/sync/vbl/swap/...`；慢帧输出 `SLOW ...` 细分。

## 制作 ISO（UMDGenCLI，固定版）

staging 目录（例如本机脚本里的 `D:\测试\iso_build\iso_root`，可用任意路径）需包含 PSP_GAME/SYSDIR/EBOOT.BIN = `build/bin/okitsune.prx`、PARAM.SFO（CATEGORY 为 UG）与 USRDIR/data（= `psp/data`）。
调用 `tools/dotnet9/dotnet.exe tools/umdgencli_src/.../umdgen.dll create <staging> <out.iso> --label OKITSUNE_TALE --padding umd`。
UMDGenCLI 是维护者本地使用的第三方工具（不在仓库内，具体用法依你的版本而定）；发布物构建脚本与哈希记录见 `work/`。本机修改版把路径表按 BFS 输出、目录大小按排序后记录计算（否则真 PSP 只认前 11 个目录）。

旧构建（`work/legacy_make_20261229/`）仅供追溯，不参与当前构建。
