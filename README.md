# 古今东西狐狸物语 · PSP 移植（非官方开源工程）

> 把 RPG Maker MV 游戏《古今东西狐狸物语》移植到 PSP 的 C11 + PSPSDK 工程。
> **非官方、非商业粉丝项目**，与原作者/发行方无关。
> **本仓库不包含任何原版游戏素材**（图片、字体、音频、文本数据、存档，或由它们生成的 `data/`、ISO/ZIP）。运行和测试需要你合法持有的原版游戏副本。详见 [NOTICE.md](NOTICE.md)。
> **AI 协助声明**：本项目的代码、转换工具和文档有相当部分由 AI 编程助手协助完成；详见 [第三方与 AI 协助声明](#第三方与-ai-协助声明)。

## 为什么开源 / 我们需要帮助

这个移植由个人在业余时间推进，已经做到可以正常进入游戏、看剧情、跑图，但仍有很多硬骨头（见 [ROADMAP.md](ROADMAP.md)）。欢迎任何人提 Issue、PR、补测试或文档——尤其是字体渲染、PSP 图形/性能、RPG Maker MV 插件语义和数据转换方向的朋友。

## 当前状态（2026-12-30，r6 输入修正 + 构建清理版）

- **r6（2026-12-30）已在 PPSSPP（OpenGL）通过验证**，在 r5（进度档 v2、标题继续直读、目标提示、map16 视差 T8、HUD 修复、AreaEvent）基础上完成：
  - 方向键/摇杆只移动/转向，不再触发对话、调查、存档点等动作事件（○ 才会触发；接触型事件仍按原版处理）；
  - 运行时把事件文本中的 PC 按键提示改为 PSP 按键（shift键/控制键→□键、确定键→○键、X键/C键→×键、V键→R键），选项文本也做同样替换并去除控制码；
  - 对话中 □ 隐藏/显示消息窗；长按 ○ 快进对话；地图上 R 触发传送魔石（CE33）；按键说明卡 v9（只显示 PSP 按键）；
  - 修复神社存档点按 ○ 后的卡死：GCC 15 PSP 将选择窗布局里的十进制浮点字面量错误编译成 +Inf（窗口高度 `INT_MAX`、无限绘制）。已将 `message.c`/`mapscene.c`/`standing.c` 全部 22 处十进制浮点字面量改为 `fbits()` 位转换。详见 [psp/docs/r6_input_fix_20261230.md](psp/docs/r6_input_fix_20261230.md)。
  - 修复本殿门无法进入：数据编译曾把 region 254 误当成不可通行（原版 TMMoveEx 只将 247 设为不可通行、255 强制可通行；254 只是 YEP_SmartJump 的禁止跳跃落点）。已修正 `psp/tools/compile_data.py` 并重编 50 张受影响地图的通行位；map1 门口向上可正常触发转移进入本殿（新游戏/当前进度两种事件页状态均验证）。
- **2026-12-30 构建/许可清理（回应网友代码审查，详见 [psp/docs/review_fixes_20261230.md](psp/docs/review_fixes_20261230.md)）**：
  - `build.sh` / `make_pbp.sh` 去掉写死的 `/mingw64/bin`；仅当 `PSPDEV` 位于 MSYS2 根目录下且存在 `<root>/mingw64/bin` 时动态加入运行时 DLL 目录。`build.sh` 增加工具链校验与 `--clean`，成品从 `build/` 根目录移到 `psp/build/bin/`。
  - 数据工具移除个人机器绝对路径：统一经 `psp/tools/paths.py` 解析 `www/`、`data/`、`work/`，可用 `OKITSUNE_*` 环境变量覆盖（见下文）；字体改为 `OKITSUNE_FONT`/`OKITSUNE_FALLBACK_FONTS` 或自动扫描 Windows/Linux/macOS 系统字体目录。
  - 修复 GCC 15.2.0 下剩余 9 个编译警告（`game.c`/`menu.c` 路径缓冲、`gfx.c` 的 `const` 与文件名拼接、`battle.c` 日志缓冲、`interp.c` 的 `const`）；干净构建 **0 warning**。
  - 新增 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)：PSPSDK / Tremor / libogg / libvorbis（均为 BSD-3-Clause 兼容许可）的版权与许可；不含 GPL 代码；F-H-PSP 作为相关 MIT 项目致谢（经源码比对未直接复制）。
- 发布二进制（EBOOT/ISO/ZIP）和原版素材不在仓库内；最新构建哈希与验证记录见 [psp/docs/STATUS.md](psp/docs/STATUS.md) 和 [psp/docs/review_fixes_20261230.md](psp/docs/review_fixes_20261230.md)。
- 以上验证基于 PPSSPP 隔离实例 + 调试器注入按键，**尚未经真机复测**。

## 已知问题 / 招募方向

- ~~P0：存档点按 ○ 卡死回归~~（已于 2026-12-30 r6 修复，见上）
- 游戏内对话/UI 字体模糊、排版不如主菜单清晰
- 金币数量字体在 PSP 上难以辨认
- 主菜单在真 PSP 上加载非常慢
- 场景显示范围/构图与 1024×576 原版不一致、部分场景元素缺失
- 部分 NPC（尤其老师）贴图不完整
- 尚未移植的系统：□ 场地攻击/清怪、天气/滤镜插件、MWP 气泡、跟随角色外观等

详见 [ROADMAP.md](ROADMAP.md) 与 [GitHub Issues](https://github.com/Charles4010/okitsune-psp/issues)。

## 目录结构

```
psp/
  CMakeLists.txt   PSPSDK/CMake 工程（src/*.c → build/bin/okitsune.prx → build/bin/EBOOT.PBP）
  build.sh         配置 + 构建（需要 PSPDEV；--clean 可清理重建）
  src/             全部 C 源码（C11，不依赖原版 JS 运行时）
  resources/       PBP 图标/背景——仓库里是自制占位图（原版美术未提交）
  tools/           素材解密、数据编译、贴图/字体/音频转换、ISO 辅助脚本；paths.py 统一路径
  docs/            历史开发记录、架构、操作、数据管线（部分为历史文档）
README.md / ROADMAP.md / CONTRIBUTING.md / NOTICE.md / THIRD_PARTY_NOTICES.md / LICENSE
```

## 构建 EBOOT

准备：

- PSPSDK（[pspdev](https://github.com/pspdev/pspdev)）工具链（`psp-gcc`、`psp/pspdev.cmake`、`pack-pbp` 等）。脚本默认 `PSPDEV=/opt/pspdev`，可用环境变量指定任意安装位置
- CMake ≥ 3.16、Ninja
- Python 3 + Pillow（只在生成数据/运行辅助脚本时需要）

Linux / macOS：

```bash
cd psp
PSPDEV=/path/to/pspdev bash build.sh          # 加 --clean 清理后重建
# 产物：psp/build/bin/EBOOT.PBP、psp/build/bin/okitsune.prx、psp/build/bin/okitsune (ELF)
```

Windows（MSYS2 bash；注意使用 MSYS2 的 `/d/...` 路径）：

```bash
cd psp
PSPDEV=/d/msys64/opt/pspdev bash build.sh --clean
```

`build.sh` 会把 `$PSPDEV/bin` 加到 `PATH`，**不再写死 `/mingw64/bin`**；仅当 pspdev 位于 MSYS2 根目录下且存在 `<msys-root>/mingw64/bin`（psp-gcc 需要其中的 MSYS2 运行时 DLL）时，才动态加入该目录。当前源码在 GCC 15.2.0 下干净构建为 **0 warning**。如需手动重打 PBP，可用 `tools/make_pbp.sh`（同样读取 `PSPDEV`）。

> 历史文档里的绝对路径（`E:\...`、`D:\...`）是作者本机记录，仅用于追溯；克隆本仓库后请以本 README 与脚本为准。仓库中的 `resources/*.PNG` 为无版权占位图，可自行替换。

## 数据（psp/data）不在仓库内

引擎运行需要 `psp/data/`（`sys.bin`、`db.bin`、`common.bin`、`map/*.bin`、`font/*`、`tex/*`、`audio/pcm/*` 等），全部由原版游戏 `www/` 转换而来，**不随仓库分发**。生成流程与依赖见 [psp/docs/DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md)；管线目前尚未完全自动化（尤其音频），欢迎帮忙整理成一条命令。

工具默认按仓库相对位置查找 `www/`、`psp/data/`、`psp/work/`，与当前工作目录无关；原版游戏在别处时用环境变量指定即可（Linux/macOS 用 `export`，Windows PowerShell 用 `$env:NAME='...'`）：

| 环境变量 | 作用 | 默认值 |
|---|---|---|
| `OKITSUNE_WWW_DIR` | 原版游戏 `www/`（输入） | `<repo>/www` |
| `OKITSUNE_DATA_DIR` | 生成的 `psp/data/`（输出） | `<repo>/psp/data` |
| `OKITSUNE_WORK_DIR` | 中间产物目录 | `<repo>/psp/work` |
| `OKITSUNE_PSP_DIR` | `psp/` 项目目录 | 脚本所在目录的上一级 |
| `OKITSUNE_GAME_FONT` | 正文字体 `font_cn.ttf` | `<www>/fonts/font_cn.ttf` |
| `OKITSUNE_FONT` | `make_keyguide.py` 首选字体 | 自动扫描系统字体 |
| `OKITSUNE_FALLBACK_FONTS` | 缺字回退字体（`os.pathsep` 分隔） | 自动扫描系统字体 |
| `OKITSUNE_MIRROR_TEX` | 额外同步的 `data/tex`（如记忆棒/模拟器） | 无 |
| `OKITSUNE_AUDIO_ROOT` | `pcm_server.py` 的音频根目录 | 必填 |
| `OKITSUNE_PNG_OUT` | `tex2png.py` 输出 PNG 目录 | 输入文件所在目录 |

例如原版游戏放在 `D:\Games\FoxTale\www`：

```bash
export OKITSUNE_WWW_DIR=/d/Games/FoxTale/www
python psp/tools/decrypt.py
python psp/tools/convert_tex.py
python psp/tools/compile_data.py
python psp/tools/build_font.py
```

脚本里不再包含任何个人机器绝对路径；`check_all_glyphs.py`、`make_keyguide.py` 等也已改用同一路径/字体发现逻辑。

## 还没有数据时能做什么？

- 编译/静态检查、审阅 C 代码、修 TODO；
- 用自备原版素材生成数据后，用 PPSSPP 运行 `EBOOT.PBP` 并提交 `boot.log`/复现步骤；
- 帮忙复现、定位、修复 [ROADMAP.md](ROADMAP.md) 里的问题并提 PR。

## PSP 按键（r6 已实现）

| PSP 按键 | 功能 | 对应原版 PC |
|---|---|---|
| 十字键 / 摇杆 | 移动、转向（不触发对话/调查/存档点） | 方向键 / WASD |
| ○ | 确认、调查、对话、推进文本；长按快进 | Z / Space / Enter |
| × | 取消/返回；地图上打开物品/变化界面 | X / Esc / C |
| □ | 移动时冲刺；对话中隐藏/显示窗口；场地攻击（未移植） | Shift |
| R | 传送魔石快捷键（CE33；需先获得传送魔石） | V |
| △ / START | PSP 系统菜单 | — |
| SELECT | 按键说明卡 | — |
| L / R | 物品界面标签切换 | — |

（r5 及更早版本的按键不同：方向键撞入可触发事件，文本仍显示 PC 键名；r6 起以本表为准。验证状态见 [psp/docs/CONTROLS_WIP.md](psp/docs/CONTROLS_WIP.md)。）

## 许可

- 本仓库中的原创源代码、转换脚本与文档采用 **MIT License**（见 [LICENSE](LICENSE)）。
- **原版游戏及其素材不在 MIT 许可范围内**，请勿将其提交到本仓库。见 [NOTICE.md](NOTICE.md)。

## 第三方与 AI 协助声明

- **第三方构建/运行组件**：本项目链接 PSPSDK / pspdev（BSD-3-Clause；`main.c`、`gfx.c` 的 GU 帧缓冲/刷新流程参考了 PSPSDK GU 示例）、Tremor（libvorbisidec）、libogg、libvorbis（BSD-3-Clause，Xiph.Org；`audio.c` 用它们解码/播放音频）。完整版权与许可见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
- **GPL**：本仓库不包含 GPL 许可的源码；PPSSPP（GPL）只在测试时作为外部模拟器运行，不链接、不随仓库分发。
- **相关项目 F-H-PSP**：[Br1skyy/F-H-PSP](https://github.com/Br1skyy/F-H-PSP) 是另一个 RPG Maker MV → PSP 原生移植（Fear & Hunger，MIT）。2026-12-30 对本仓库 C 源码与它的公开源码做过比对，未发现直接复制；在此感谢其开源参考价值。若以后借鉴具体代码，会在源码注释、README 和 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 中注明。
- **AI 协助**：本项目的 C 代码、Python 工具和文档有相当部分由 AI 编程助手（DeepSeek）协助生成/修改，经维护者整合、测试与迭代。AI 输出可能有错误或遗漏，欢迎审阅、提 Issue 或 PR。
- **致谢**：感谢网友对 `build.sh`、硬编码路径、编译警告和许可证/署名提出的审阅意见；也感谢所有测试者与贡献者。
