# 2026-12-30 网友代码审查反馈修复（构建脚本 / 硬编码路径 / 编译警告 / 署名）

> 反馈来源：网友查看 [GitHub 仓库](https://github.com/Charles4010/okitsune-psp) 后提出的意见，包括 `build.sh` 中多余的 `/mingw64/bin`、工具脚本中的个人机器绝对路径、成品混在构建目录根、GCC 15.2 编译警告，以及许可证/署名/AI 生成标识。
> 本轮在本地（Windows MSYS2 + pspdev，`psp-gcc (GCC) 15.2.0`）完成修复、重建与验证，并同步到 GitHub。
> 相关提交：`754eabe` — *Make build/tools portable, fix GCC 15 warnings, add notices*（main，2026-12-30）。

## 1. build.sh / make_pbp.sh：PATH、参数与成品位置

- `build.sh` 原先固定写 `PATH="$PSPDEV/bin:/mingw64/bin:/usr/bin:/bin:$PATH"`。`/mingw64/bin` 是 MSYS2 的 Windows 运行时目录，与交叉编译到 PSP 本身无关，Linux 上也没有意义。
- 现在的处理：
  - 先校验 `PSPDEV` 目录、`psp/share/pspdev.cmake` 与 `psp-gcc`，缺失时给出明确报错；
  - 只把 `$PSPDEV/bin` 前置到 `PATH`，保持调用者原有 PATH（cmake/ninja 照常可用）；
  - 仅当 `PSPDEV` 位于 MSYS2 根目录下（`<root>/opt/pspdev`）且 `<root>/mingw64/bin` 存在时，才动态加入该目录。原因是 MSYS2 版 `psp-gcc` 运行需要其中的 `libmpfr-6.dll` 等运行时 DLL；Linux、macOS 与自带 DLL 的 Windows pspdev 不会触发此分支。脚本里不再有硬编码的 `/mingw64/bin`。
  - 新增 `--clean`（清理 `build/` 后重建）；其余参数仍透传给 `cmake --build build`。
  - 成品从 `build/` 根目录移到 `build/bin/`：`build/bin/EBOOT.PBP`、`build/bin/okitsune.prx`、`build/bin/okitsune`（ELF）。`build/` 根目录只保留 CMake 生成文件。实现为 `CMakeLists.txt` 的 `RUNTIME_OUTPUT_DIRECTORY` 与 `create_pbp_file(OUTPUT_DIR ...)`。
  - `tools/make_pbp.sh` 同步清理 PATH 检查并适配 `build/bin/`。
- 验证：`PSPDEV=/d/测试/msys64/opt/pspdev bash build.sh --clean` 从零配置/编译成功，0 warning；UMDGenCLI 用新的 `build/bin/okitsune.prx` 重新打包 ISO 成功。
- 说明：`build.sh` 没有扩成“一条命令自动跑完数据管线”——数据转换步骤多、音频仍半自动，且每个使用者原版素材位置不同；现在各工具都可以通过环境变量独立调用，README/DATA_PIPELINE 已列出所需变量。欢迎后续用 PR 把它整理成真正的一键脚本。

## 2. 数据工具：去掉个人机器绝对路径

原先仓库里被点名的硬编码（全部已移除或改为参数/环境变量）：

| 文件 | 原硬编码 | 现在 |
|---|---|---|
| `check_all_glyphs.py` | `E:\Games\...\psp\tools`、`E:\Games\...\www\fonts\*.ttf/otf` | 基于 `__file__` 的 `paths.py`；字体 `OKITSUNE_GAME_FONT` 或 `<www>/fonts/font_cn.ttf`、`<www>/fonts/RiiT_F.otf` |
| `check_opening_glyphs.py` | `E:\Games\...\www\data\Map001.json` 与字体 | `paths.WWW`（可用 `OKITSUNE_WWW_DIR` 覆盖）与 `OKITSUNE_MAP_JSON` |
| `build_font.py` | `C:\Windows\Fonts\msyh.ttc/simsun.ttc/simhei.ttf` | `RiiT_F.otf` + `OKITSUNE_FALLBACK_FONTS` + 自动扫描系统字体目录（Windows `%WINDIR%\Fonts`、Linux `/usr/share/fonts` 等、macOS 字体目录） |
| `make_keyguide.py` | 同上及 Linux 绝对字体路径 | `OKITSUNE_FONT` 优先，其次自动发现；找不到时提示设置环境变量 |
| `patch_pspsdk.py` | `D:\msys64\opt\pspdev-src\...` | 命令行参数或 `PSPDEV_SRC`；并注明这是构建 pspdev 本身的离线一次性脚本 |
| `replace_float_literals.py` | `E:\Games\...\psp\src\*.[ch]` | 参数/默认 `<psp>/src`，可用 `OKITSUNE_SRC_DIR`；补充使用说明与安全性注释 |
| `pcm_server.py` | docstring 里的 `E:\模拟器\...` | 通用 `OKITSUNE_AUDIO_ROOT` 说明 |
| `tex2png.py` | `D:\测试\截图\coverprev_...` | `tex2png.py [-o OUT_DIR] file.tex ...`，默认输出到输入同目录；`OKITSUNE_PNG_OUT` 可覆盖；改用跨平台 basename |
| `compile_data.py` / `convert_tex.py` / `decrypt.py` / `make_title_text.py` 等 | 从 `__file__` 推导 `ROOT/www`、`psp/work`、`psp/data` | 统一导入 `psp/tools/paths.py`，支持环境变量覆盖 |

新增 `psp/tools/paths.py`：默认按仓库相对布局解析，支持以下变量：

- `OKITSUNE_WWW_DIR`、`OKITSUNE_DATA_DIR`、`OKITSUNE_WORK_DIR`、`OKITSUNE_PSP_DIR`
- `OKITSUNE_GAME_FONT`、`OKITSUNE_FONT`、`OKITSUNE_FALLBACK_FONTS`（`os.pathsep` 分隔）
- 既有 `OKITSUNE_MIRROR_TEX`、`OKITSUNE_AUDIO_ROOT`，以及新增 `OKITSUNE_PNG_OUT`

验证：在仓库目录不放置 `www/` 的情况下，通过 `OKITSUNE_WWW_DIR=E:\...\www` 成功运行 `check_all_glyphs.py`、`check_opening_glyphs.py`、`validate_data.py`（sys.bin 段）与模块导入；`tex2png.py -o` 正常输出；`make_keyguide.py` 字体自动发现在本机找到 `SourceHanSansCN-Regular.otf`、`msyh.ttc` 等候选。Windows/Linux/macOS 的系统字体发现逻辑均已写入 `paths.py`。

## 3. GCC 15.2.0 编译警告（9 个 → 0）

在干净构建中复现了网友截图中的全部警告，并额外发现 `battle.c`、`interp.c` 两处同类问题。所有修复都是正规代码修复，没有用 `-Wno-format-truncation` 之类选项静音：

| 位置 | 警告 | 修复 |
|---|---|---|
| `game.c:220/267/276` | `path[64]` 拼 `%ssave%02d.bin`（`g_save_path` 最长 159 字节）→ `-Wformat-truncation` | 路径扩大到 `path[256]`；`save_exists`/`load_game` 增加 slot 0–99 校验 |
| `menu.c:501/519` | `path[128]` 同样被截断警告 | 扩大到 `path[256]` |
| `gfx.c:351` | `u8 *pxbuf = data;` 丢弃 `const` | `tex_upload()` 明确接收可写 `u8 *data`（它接管并复用该缓冲，成功时成为 `Tex.pxraw`）；`free(data)` 不再强转 |
| `gfx.c:425` | `snprintf(fname, 256, "%s", logical)` 的输入长度不可控 | 先检查 `strlen`，超长直接拒绝并记录日志；用 `memcpy` 组装 `fname`；纹理完整路径缓冲从 256 扩大到 512；缓存键（`g_tcache/g_fcache/g_icache`、`miss_name`）仅在名字能完整放入时写入，避免静默截断造成缓存错配 |
| `battle.c:43` | `logbuf[8][128]` 复制最多 255 字节的 `tmp` | 日志缓冲扩大为 `logbuf[8][256]`，复制改用 `sizeof`；战斗状态行 `tmp[64]` → `tmp[128]` |
| `interp.c:430` | `char *lines[16]` 接收 `const char *` 返回值的 `const` 丢弃 | 改为 `const char *lines[16]` 并直接传给 `msg_show(const char **)`；选项数组 `cl` 同样改为 `const char *`，去掉 `(char *)` 强转 |
| 顺带加固 | `audio.c` 路径缓冲 256 对长音频名余量偏小 | `ogg_open` 的 `path` 扩大到 512 |

构建命令与结果：

```
PSPDEV=/d/测试/msys64/opt/pspdev bash build.sh --clean
# psp-gcc (GCC) 15.2.0 — warnings: 0, errors: 0
# Built: .../psp/build/bin/okitsune (ELF), build/bin/okitsune.prx, build/bin/EBOOT.PBP
```

本地日志保留在 `psp/work/build_layout.log`（UTF-16LE，PowerShell 重定向）。

## 4. 许可证、署名与 AI 声明

- 继续采用 **MIT License**（`LICENSE`）。未引入任何 GPL 许可代码；PPSSPP（GPL-2.0+）只在测试时作为外部模拟器运行，不链接、不分发；UMDGenCLI 只在维护者本机制作 ISO，不在仓库中。
- 新增 [THIRD_PARTY_NOTICES.md](../../THIRD_PARTY_NOTICES.md) 并在 [NOTICE.md](../../NOTICE.md)、README 中引用，列出：
  - **PSPSDK / pspdev**（BSD-3-Clause）：构建工具链与库；`main.c`/`gfx.c` 的 GU 帧缓冲/刷新流程参考了 PSPSDK GU 示例；附完整 BSD 许可文本与版权名单。
  - **Tremor (libvorbisidec) / libogg / libvorbis**（BSD-3-Clause，Xiph.Org）：`audio.c` 通过 pspdev 库解码 OGG；附 Tremor 许可全文并注明 libogg/libvorbis 版权年份。
  - **Python 3 / Pillow**（仅工具）、**PPSSPP**（仅外部测试）、本地 ISO 打包工具。
- **F-H-PSP**（https://github.com/Br1skyy/F-H-PSP ，MIT）：按网友提醒专门核对。2026-12-30 下载其公开源码，对本仓库 `psp/src/*.[ch]` 与其全部 C/H 文件做归一化空白、去注释后的 12-token shingle 比对：**0 个重合片段**；关键词 `fbits`、`msg_psp_keys`、`mapscene`、`g_save_path`、`draw_quad_tex`、`OKITSUNE` 在对方源码中均未出现。结论：当前未直接复制其代码；已在 README 与 THIRD_PARTY_NOTICES 中作为相关项目致谢，并承诺若以后借鉴具体代码会按 MIT 注明来源。
- **AI 协助声明**：README、NOTICE、THIRD_PARTY_NOTICES 均明确说明：本项目 C 代码、Python 工具与文档有相当部分由 AI 编程助手（DeepSeek）协助生成/修改，经维护者整合、测试和迭代；AI 输出可能有错误，欢迎审阅与 Issue/PR。

## 5. 构建、运行验证与最新发布物

- 干净构建：GCC 15.2.0，**0 warning / 0 error**。
- PPSSPP（OpenGL，隔离实例 + WebSocket 调试器注入按键）回归新 EBOOT：
  - 标题 → 继续（官方进度档）→ map1；从 (18,5) 按上：`start_event id=17 page=2 trig=1` → `map_load 5`，成功进入本殿。
  - 存档点：读入 map1 (26,25) 测试档 → 按 ○：`start_event id=62`，弹出「保存 / 返回标题 / 取消」选项窗（截图 `psp/work/r7_savepoint_choice.png`）；确认保存 → 画面显示「保存成功了」（`psp/work/r7_savepoint_after_save.png`），测试档 `test_ms0_2/.../save00.bin` 更新为 12,362 B。
  - 未改官方存档：`E:\模拟器\PSP\GAME\OKITSUNE\save\save00.bin` 仍为 `ED9B3AE4...`（12,362 B，2026-12-29 22:06）。
- 新发布物（均位于 `psp/dist/`）：

| 项目 | 大小 | SHA-256 |
|---|---|---|
| `psp/build/bin/EBOOT.PBP` | 1,010,906 B | `EE11168235A58A5ABB2109BCFFB1112E119FF4F1E4373D83B6B2FD3D948454FE` |
| `psp/build/bin/okitsune.prx`（ISO 内 EBOOT.BIN） | 722,334 B | `D932FFA694684CFBBD512A15634CE5880EEC1B32687CE07294EE82F4859D0AE0` |
| `psp/dist/OKITSUNE_TALE_PSP.iso` | 1,740,210,176 B | `49D8B11FBCC097D7D99315D7F367DB7789F4866F856A3943497EAF60AF133405` |
| `psp/dist/OKITSUNE_PSP_MEMSTICK_20261230_r6input.zip` | 803,914,558 B | `ADF57785BC896E0360C7F1D26B8DDD544E330C0ADF272A3CCD6C7D0D16F112CA` |
| `psp/dist/OKITSUNE_PSP_ISO_20261230_r6input.zip` | 805,889,372 B | `DB1A21776CC6BB2F496A5D529A84E1871AAFEA0EE06F56F9CA06A93D8DD98CED` |

- ISO：UMDGenCLI create/info 成功；5293 files / 14 folders，Title「古今东西狐狸物语」，Bootable Yes，build 2026-12-30 16:24:41。
- ISO 启动冒烟：PPSSPP（OpenGL，隔离 memstick）直接加载新 `OKITSUNE_TALE_PSP.iso`，标题→继续→map1 正常（该环境 ms0 存在 `data/`，实际资源仍从 ms0 读取；ISO 内的 data 布局仅由 UMDGenCLI info/list 校验，未单独做隐藏 ms0 的 disc0 全流程测试）。测试实例已关闭。
- 本机同步：`E:\模拟器\PSP\GAME\OKITSUNE\EBOOT.PBP` 已更新并核对哈希；`E:\模拟器\PSP\ISO\OKITSUNE_TALE_PSP.iso` 已更新并核对哈希；模拟器 data 地图保持 region 254 修复版。`F:\iso\OKITSUNE_TALE_PSP.iso` 已写入新 ISO（1,740,210,176 B，mtime 16:24:44）；该卷仍被 Windows 标记为 **Dirty**，未做完整回读哈希，建议备份存档并 `chkdsk F: /f` 后再复核。F: 上存档（当前 7,556 B，15:26:44）非本轮改写。
- 旧 r6input ZIP/ISO 哈希作废；`SHA256SUMS.txt`、`PSP_INSTALL_GUIDE.md`、`STATUS.md`、`r6_input_fix_20261230.md` 均已同步新值。

## 6. 尚未做 / 已知缺口

- 没有把整条数据管线合并进 `build.sh`（仍按 `DATA_PIPELINE.md` 分步；路径变量已就绪）。
- 未添加 CI；未做真机回归（仍待真 PSP 测试，且 F: 记忆棒需先修复）。
- 之前未完成的功能（□ 场地攻击、字体清晰度、金币字体、主菜单真机加载、场景素材、老师贴图等）不在本轮范围，仍记录在 ROADMAP/GitHub Issues。
