# 贡献指南（CONTRIBUTING）

先谢谢你愿意一起做！这是一个非官方粉丝移植工程，欢迎任何规模的贡献：修 bug、补数据管线、写文档、真机测试、对照原版截图都很有帮助。

## 先读这些

- [README.md](README.md)：项目概况与构建
- [ROADMAP.md](ROADMAP.md)：待解决的问题与优先级
- [NOTICE.md](NOTICE.md)：**不要提交原版游戏素材或转换产物**

## 参与方式

1. 在 Issues 里找感兴趣的问题；没有对应 Issue 可以先开一个说明。
2. Fork 本仓库，新建分支（如 `fix/savepoint-freeze`、`feat/gold-font`）。
3. 提交 PR，说明改了什么、怎么验证的（PPSSPP/真机、截图、日志片段）。

## 开发环境

- PSPSDK：[pspdev](https://github.com/pspdev/pspdev)（含 psp-gcc、CMake 工具链文件、pack-pbp）
- CMake ≥ 3.16、Ninja
- Python 3 + Pillow（数据工具）
- 运行：PPSSPP（本机用 OpenGL 后端验证；DirectX11 偶尔窗口不呈现，先切 `--graphics=opengl` 试）

构建：

```bash
cd psp
PSPDEV=/path/to/pspdev bash build.sh      # 加 --clean 清理后重建
# Windows（MSYS2 bash）：PSPDEV=/d/msys64/opt/pspdev bash build.sh
```

产物在 `psp/build/bin/`：`EBOOT.PBP`、`okitsune.prx` 与 ELF `okitsune`（CMake 自己的文件留在 `psp/build/`）。在 PPSSPP 中运行需要：

```
<memstick>/PSP/GAME/OKITSUNE/EBOOT.PBP
<memstick>/PSP/GAME/OKITSUNE/data/      # 由原版游戏生成，见 psp/docs/DATA_PIPELINE.md
<memstick>/PSP/GAME/OKITSUNE/save/save00.bin  # 可选，自己的存档
```

## 代码地图（先看这里）

| 文件 | 主要职责 |
|---|---|
| `src/main.c` | 入口、场景切换、主循环、日志 `flog`、资源路径（含 UMD 短文件名映射） |
| `src/mapscene.c` | 地图、角色/事件查找与绘制、相机与视差、行走/朝向、动作触发 |
| `src/interp.c` | RPG Maker MV 命令解释器（101/102/401/402…），公共事件、脚本命令的降级处理 |
| `src/message.c` | 消息窗、选项、数字输入、按键提示本地化、隐藏窗/快进 |
| `src/font.c` + `tools/build_font.py` | 位图 CJK 字体 |
| `src/gfx.c` | PSP GU 渲染、贴图缓存、VRAM 分配、性能计数 |
| `src/audio.c` | BGM 线程、SE、OGG/PCM 读取、PCM 混音 |
| `src/data.c` | `data/*.bin` 读取（sys/db/common/map/imgidx） |
| `src/menu.c` / `src/title.c` | 标题、系统菜单/物品栏、HUD |
| `src/standing.c` + `standing_data.h` | 对话立绘 |
| `src/battle.c` | 战斗（当前移植范围内） |
| `src/game.c`、`src/input.c` | 状态/存档结构、输入 |

## 调试与验证

- 游戏运行日志写到 `ms0:/PSP/GAME/OKITSUNE/boot.log`；每 300 帧输出一次 `frame/stats`，慢帧输出 `SLOW`（细分 upd/draw/end/flushes 等）。
- 提交 bug 时请附：PSP 型号或 PPSSPP 版本 + 图形后端、复现步骤、存档位置/朝向（不要提交含真实进度的存档文件，可描述或使用修改工具生成最小复现）、`boot.log` 相关片段、截图。
- 存档是 v2 二进制（`OSAK` 头，见 `src/game.c` 与 `tools/patch_psp_save.py`），需要自备进度档才能测存档点/剧情。

## 不要提交 / 注意

- **任何原版游戏素材或其转换产物**：`www/`、`Game.exe`、`psp/data/`、`psp/work/`、`psp/dist/`、`*.iso`、`*.pcm`、字体、存档、截图（包含原版美术时）。`.gitignore` 已做基本拦截，请留意 `git status`。
- 大文件（>10MB）请先开 Issue 讨论；不要提交构建产物（`psp/build/`）。
- 不要新增写死的个人机器绝对路径（`E:\...`、`C:\Users\...` 等）。数据工具统一通过 `psp/tools/paths.py` 解析路径，可用 `OKITSUNE_WWW_DIR`/`OKITSUNE_DATA_DIR`/`OKITSUNE_WORK_DIR` 等环境变量覆盖；构建只依赖 `PSPDEV` 与 PATH 中的 cmake/ninja。历史文档中的旧路径仅作记录，请勿照抄。

## 代码 / 数据注意事项

- C11，PSP 端内存非常紧张（曾多次 OOM）。新增缓存/贴图前先估算内存，注意贴图格式（T8/4444/8888）与 VRAM 区（1.2MB）。
- 渲染/布局沿用现有辅助函数（`fbits` 定点、字体/窗口/菜单绘制）。PSP GCC 对部分浮点字面量会报 `floating constant exceeds range of float`，现有代码用 `fbits()` 规避；新增代码请关注编译警告。
- 改动 `tools/compile_data.py` 的数据格式时，请同时更新 `src/data.c` 的读取逻辑与 `tools/validate_data.py`。
- 不要用修改原版 `www/` 文件的方式解决问题；应改 PSP 端解释/渲染逻辑，或在数据转换阶段处理。
- 提交前尽量：`bash build.sh --clean` 完整重建，在 GCC 15.2.0 下保持 **0 warning**（当前基线）；在 PPSSPP 里至少跑过一次相关流程；更新相关文档（ROADMAP/README）。
- 项目有 AI 协助开发背景与第三方组件（PSPSDK/Tremor 等）；提交代码时请确保来源与许可兼容（不要引入 GPL 代码），署名与许可说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 与 [README.md](README.md)。

## 沟通

Issue/PR 里用中文或英文都可以。请尽量附可复现步骤与日志。对版权/素材有疑问请先看 [NOTICE.md](NOTICE.md)。
