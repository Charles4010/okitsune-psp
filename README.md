<div align="center">

<img src="docs/images/logo.png" alt="Nine-Tailed Okitsune Tale — PSP port" width="168">

# 古今东西狐狸物语 · PSP 移植

**简体中文** | [English](README.en.md)

把 RPG Maker MV 游戏《古今东西狐狸物语》（Steam 英文名 [*Nine-Tailed Okitsune Tale*](https://store.steampowered.com/app/2348650/)）原生移植到 **PSP**（也可在 **PPSSPP** 运行）的非官方 C11 + PSPSDK 工程。

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP-b01c28)
![Engine](https://img.shields.io/badge/engine-C11%20%2F%20PSPSDK-00599C)
![Status](https://img.shields.io/badge/status-r10%20%C2%B7%20in%20development-orange)
![Game files](https://img.shields.io/badge/game%20files-not%20included-green)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

</div>

> [!WARNING]
> **本项目尚未完成，也不是完整通关版。** r10 已在 PPSSPP（OpenGL）与**实体 PSP** 上运行：实体机（ms0 文件夹安装，记忆棒 F 盘）可启动、新游戏/标题继续、地图切换、存档点写档（v3）/读档、动画播放均正常（无 FATAL/OOM/missing）；但**实体机帧率仍只有约 11–19fps（标题 17fps），`tex vram full` 大图回退主内存仍频繁**，VRAM/性能待继续优化；map16 教学战、map7 火事等场景尚未在实体机覆盖。页级 moveRoute、动画 SE/hue、□ 按住连发、NearEventSensor 头顶提示气泡等表现层细节未做，见 [#11](https://github.com/Charles4010/okitsune-psp/issues/11)、[r10 实体机日志分析](psp/docs/r10_real_device_boot_20261231.md) 与 [ROADMAP.md](ROADMAP.md)。

> [!IMPORTANT]
> **你需要自己合法持有的原版游戏。** 原版《古今东西狐狸物语》（Steam 英文名 *Nine-Tailed Okitsune Tale*，[Steam 页面](https://store.steampowered.com/app/2348650/)，发行 ChaoGames，©2023 BAYACHAO）不随本仓库提供；本仓库**不包含**原版素材、由它们生成的 `psp/data/`、EBOOT/ISO/ZIP 发布物或存档；请勿把 `data/`、ISO/ZIP 或转换产物上传/分享到本仓库的 Issue、PR、Release。本项目为非官方、非商业粉丝项目，与原作者/发行方无关，未获其认可或授权（详见 [NOTICE.md](NOTICE.md)）。请支持原版。
> **请不要分享 `psp/data/` 或发布包**：它们包含转换后的原版美术/音频/文本。

> **AI 协助声明**：本项目的 C 代码、转换工具与文档有相当部分由 AI 编程助手协助完成；见 [第三方与 AI 协助声明](#第三方与-ai-协助声明)。

---

## 截图

下列画面均为 **r10 发布 EBOOT 在 PPSSPP 上运行时的画面**（960×544）。说明见 [docs/screenshots/README.md](docs/screenshots/README.md)；实体机运行记录见 [r10 实体机日志分析](psp/docs/r10_real_device_boot_20261231.md)。

<p align="center">
  <img src="docs/screenshots/map7_fields.png" width="48%" alt="map7 田园：修复后的稻田、地图名与 HUD">
  <img src="docs/screenshots/map7_fire.png" width="48%" alt="map7 家燃える：Show Animation 136 与屏幕色调 223">
</p>
<p align="center">
  <img src="docs/screenshots/map16_hurt.png" width="48%" alt="map16：撞到金モニニ受伤，心 HUD 4 红 1 灰">
  <img src="docs/screenshots/map16_battle_clear.png" width="48%" alt="map16：击败 4 只金モニニ后的茶柱金时对白">
</p>
<p align="center">
  <img src="docs/screenshots/savepoint.png" width="48%" alt="map19 鸟居存档点：保存 / 返回标题 / 取消">
  <img src="docs/screenshots/max_heart.png" width="48%" alt="map16 体力最大值 +1 事件">
</p>
<p align="center">
  <img src="docs/screenshots/map14_onsen.png" width="48%" alt="map14 鹿之汤温泉">
  <img src="docs/screenshots/map6_street.png" width="48%" alt="map6 参道商店街">
</p>

---

## 进度

| 部分 | 状态 |
| --- | --- |
| 标题 / 继续游戏 / 物品界面 / 单档存档 v3 | 可用（PPSSPP 验证） |
| 地图、剧情、视差、图块、字体（r5–r9） | 可用；r9 改回原版 1024×576 取景 + 1122 片视差，r7 原生 13.125px 字体与精确 32px 图块采样 |
| 场地战斗 / HP（r10） | 已实现并在 PPSSPP 验证：Map16 教学战（□ 攻击 → 4 只金モニニ → 茶柱对白；撞敌扣心、全灭复活） |
| 火灾动画 / 屏幕色调（r10） | 已实现（map7「家燃える」动画 136 + 色调 223） |
| 专用存档点（15 个「セーブポイント」） | 可用（自然站位触发；保存 / 返回标题 / 取消；v3 档 12,490B 验证） |
| 真 PSP 实机（r10） | **已运行（2026-12-31）**：实体机记忆棒（F 盘，ms0 文件夹安装）启动成功；新游戏/标题继续、地图切换、存档点写 v3 档（7,684B）并读回、`anim.bin`（152 动画）加载与播放正常；r10 段 0 FATAL/OOM/missing。**仍待优化**：11–19fps、大量 `tex vram full`、标题 17fps；map16 战斗/火事等场景尚未在真机覆盖 |
| 页级 moveRoute、动画 SE/hue、□ 按住连发、NearEventSensor 气泡等 | 未做，见 [#11](https://github.com/Charles4010/okitsune-psp/issues/11) |
| 全篇通关 / 逐地图全量对拍 | 未验证 |

## 特性

- **原生 PSP 程序，不是模拟器**：C11 + PSPSDK/libgu 直接写 GU；不依赖原版 JS 运行时。
- **原版取景**：地图世界层按原版 1024×576（683×384 逻辑像素）缩到 480×272，UI/文字/HUD 保持原生像素；视差切 512×128 T8 片，全部驻留约 1.5MB 纹理 VRAM。
- **场地战斗与 HP**：按原版 MV 事件语义实现 `311/317`、`122` kind5、`285`、CE7/CE8 `[対象者]`、`enemyDamage[]`、自开关脚本条件、全灭 → SW9 → CE14；□ = 原版 Shift（不再冲刺）。
- **MV Show Animation + 屏幕色调**：`data/anim.bin`（152 动画 / 2896 帧 / 7011 格）与 `anim.c`，支持 position / 缩放 / 旋转 / 镜像 / 透明度 / 混合 / screen flash；223 色调叠加（世界与心 HUD 被染，窗口/文字/金币不染）。
- **专用存档点**：15 个「セーブポイント」按原版 CE132 流程（保存 / 返回标题 / 取消）；本地单档 `save/save00.bin`（v3 含 paramPlus，兼容 v2 旧档）。
- **清晰的中文字体**：原生 13.125px strike（对话 / 选项 / 物品 / 目标提示 / HUD / 说话人名字 1:1）；`$ta` / `YUGE` 超大角色图拆成单格贴图（288×224 / 156×167）。
- **可复现的数据管线**：`psp/tools/` 解密、贴图 / 字体 / 动画 / 地图 / 存档转换脚本，路径统一由 `OKITSUNE_*` 环境变量控制（[DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md)）。

## 按键

| PSP 按键 | 地图 / 游戏 | 菜单 / 对话 |
| --- | --- | --- |
| 十字键 / 左摇杆 | 移动、转向（不会触发对话/调查/存档点） | 选择 |
| ○ | 确认、调查、对话、推进文本；长按快进 | 确认 |
| × | 取消 / 返回；地图上打开物品/变化界面 | 返回 |
| □ | 场地攻击（原版 Shift）；对话中隐藏/显示窗口 | 隐藏/显示窗口 |
| △ / START | 打开物品界面（同 ×） | — |
| SELECT | 按键说明卡 | — |
| R | 传送魔石快捷键（需先获得传送魔石；原版 V 键） | 物品界面标签切换 |
| L / R | 物品界面「物品 / 重要物品」标签切换 | — |

（r6 起方向键只移动、文本显示 PSP 按键名；r10 起 □ 不再冲刺、改为场地攻击。详见 [psp/docs/CONTROLS_WIP.md](psp/docs/CONTROLS_WIP.md)。）

## 测试情况

| 环境 | 结果 |
| --- | --- |
| PPSSPP（OpenGL，960×544 抓帧） | r10：Map16 教学战（受伤心 HUD 5→4→3、4 只金モニニ击败→SW76→茶柱对白、全灭→CE14→Map3、最大体力 MHP/HP 5→6）、map7 火事 59fps、map7 稻田、map14 蒸汽、Map2/7/19 存档点、v3 存档保存/读回；`build.sh --clean` 0 warning；0 FATAL/OOM/missing；稳态 56–59fps |
| PSP 实机（r10，2026-12-31） | **ms0 文件夹安装运行成功**（记忆棒 F 盘；r10 EBOOT 1,030,714B + data 6111 文件）：6 段启动中 2 段长会话（新游戏 map4→1→5→7→5→1→2；标题继续 map2→3→2），`imgidx 87043`、`target.bin` 读取、`anim.bin` 152 动画加载+播放 137 正常，**0 FATAL/OOM/missing**；真机写出 v3 存档 `SAVE00.BIN`（7,684B，map2 26,7 朝上）并读回。**问题**：帧率 11–19fps（标题 17fps），`tex vram full` 52 次/30 次（pictures_*/视差片回退主 RAM，`sync` 30–51ms）；map16 教学战、map7 火事、map7 `$ta` 田地（仅路过）、map14 蒸汽尚未在真机覆盖 |
| 自动测试 | 尚无 CI；回归使用 PPSSPP 隔离实例 + 调试器注入按键（`input.buttons.press/send`）+ 日志/抓图，脚本在作者本机 `psp/work/`，未入库；真机日志分析见 [r10 实体机记录](psp/docs/r10_real_device_boot_20261231.md) |

欢迎在真机上跑 r10 并贴 `ms0:/PSP/GAME/OKITSUNE/boot.log`（尤其标题加载时间、帧率、`tex vram full`/OOM、动画性能）；也欢迎 PSP-1000/2000/3000 的反馈。[新建 Issue →](https://github.com/Charles4010/okitsune-psp/issues/new)

## 现在就想试？

仓库不含可运行数据与发布包，需要自己构建：

1. 按 [psp/docs/DATA_PIPELINE.md](psp/docs/DATA_PIPELINE.md) 从你合法持有的原版 `www/` 生成 `psp/data/`（音频部分目前半手工）。
2. 按 [psp/README.md](psp/README.md) 或下方[构建 EBOOT](#构建-eboot) 用 pspdev + CMake/Ninja 构建 `psp/build/bin/EBOOT.PBP`。
3. 把 `EBOOT.PBP`、`data/` 放到记忆棒 `ms0:/PSP/GAME/OKITSUNE/`（需要 CFW）；ISO 制作见 `psp/dist` 指南。存档写入 `ms0:/PSP/GAME/OKITSUNE/save/save00.bin`。
4. **请不要分享 `data/`、EBOOT、ISO/ZIP**：其中包含转换后的原版素材。

维护者本机 r10 发布物（不在仓库）：`OKITSUNE_PSP_MEMSTICK_20261231_r10.zip`（803,057,657B，SHA-256 `5c572d3e…240d`）与 `OKITSUNE_PSP_ISO_20261231_r10.zip`（805,122,545B，`f2e71f16…3285`）；EBOOT `4BCC8B99…D546`、PRX `C9BCEDF1…5FA5`、ISO `17830586…CF2C`。完整哈希见 [psp/docs/STATUS.md](psp/docs/STATUS.md)、`psp/dist/SHA256SUMS.txt`。

## 已知问题 / 下一步 / 参与方式

- **r10 表现层缺口**（[#11](https://github.com/Charles4010/okitsune-psp/issues/11)）：页级 moveRoute、205 route code 13（受击后退）、动画 SE/hue/target flash、屏幕色调的 gray/负通道近似、□ 按住连发、NearEventSensor 头顶存档提示气泡。
- **实体机性能（r10 实测）**：r10 已在实体机运行（ms0 文件夹安装，记忆棒 F 盘）；地图约 11–19fps、标题 17fps，`tex vram full` 仍频繁（map1 52 次/第二会话 30 次），`sync` 30–51ms → **VRAM/图片贴图优化是下一优先项**（见 [r10 实体机日志分析](psp/docs/r10_real_device_boot_20261231.md)、[#4](https://github.com/Charles4010/okitsune-psp/issues/4)）。map16 教学战/火事等场景待真机补测。
- **仍待做**：主菜单真机加载慢（[#4](https://github.com/Charles4010/okitsune-psp/issues/4)）、数据管线一键化/音频自动化（[#8](https://github.com/Charles4010/okitsune-psp/issues/8)）、GitHub Actions 编译检查（[#9](https://github.com/Charles4010/okitsune-psp/issues/9)）。
- **未验证**：逐地图全量对拍、全篇通关；世界层 LINEAR 略柔；map18 EV215 并行事件循环（既有解释器限制，PPSSPP 下 59fps）。
- **我们需要帮助**：这个移植由个人在业余时间推进，已经能进游戏、看剧情、跑图和场地战斗，但仍有很多硬骨头（见 [ROADMAP.md](ROADMAP.md)）。欢迎任何人提 Issue、PR、补测试或文档——尤其是 PSP 图形/性能、RPG Maker MV 插件语义、音频管线与真机测试方向的朋友。先看 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 更新记录

| 版本 | 日期 | 主要内容 | 详情 |
| --- | --- | --- | --- |
| r10 | 2026-12-31 | 场地战斗/HP、火灾动画与屏幕色调、`$ta`/`YUGE` 单格贴图、地图名 displayName、专用存档点判定、存档 v3、□ 去冲刺 | [r10 记录](psp/docs/r10_field_combat_anims_20261231.md) |
| r9 | 2026-12-30 | 事件页 `image.direction/pattern`（map3 老师、map5 恶灵）、原版 1024×576 取景、视差 512×128 切片 | [r9 记录](psp/docs/r9_scene_fidelity_20261230.md) |
| r8 | 2026-12-30 | 纹理 VRAM 扩至约 1.5MB（复用 depth 区）、视差全 T8、地图阶段去旧字库；修复真机 16–19fps 与 map3 OOM | [r8 记录](psp/docs/r8_perf_memory_20261230.md) |
| r7 | 2026-12-30 | 图块精确 32px / 整像素采样、原生 13.125px 字体、移除 XMB 存档、原版 `Scene_Item` 物品界面 | [r7 记录](psp/docs/r7_ui_render_20261230.md) |
| r6 | 2026-12-30 | 方向键只移动、PSP 按键提示、存档选单卡死（float→`fbits`）、region 254 通行修复 | [r6 记录](psp/docs/r6_input_fix_20261230.md) |
| r5 | 2026-12-29 | 今日进度档 v2、标题「继续游戏」直读、目标提示、map16 视差 T8、HUD 修复 | [r5 记录](psp/docs/r5_playthrough_20261229.md) |

更完整的逐版本记录（哈希、验证日志、同步状态）见 [psp/docs/STATUS.md](psp/docs/STATUS.md)；构建/许可清理见 [psp/docs/review_fixes_20261230.md](psp/docs/review_fixes_20261230.md)。

---

## 目录结构

```
psp/
  CMakeLists.txt   PSPSDK/CMake 工程（src/*.c → build/bin/okitsune.prx → build/bin/EBOOT.PBP）
  build.sh         配置 + 构建（需要 PSPDEV；--clean 可清理重建）
  src/             全部 C 源码（C11，不依赖原版 JS 运行时）
  resources/       PBP 图标/背景——仓库里是自制占位图（原版美术未提交）
  tools/           素材解密、数据编译、贴图/字体/动画转换、ISO 辅助脚本；paths.py 统一路径
  docs/            架构、数据管线、各版本开发记录与截图（部分为历史文档）
docs/screenshots/  r10 在 PPSSPP 上运行的画面（960×544）
docs/images/       游戏 Logo（展示用，版权归原作者）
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

`build.sh` 会把 `$PSPDEV/bin` 加到 `PATH`，**不写死 `/mingw64/bin`**；仅当 pspdev 位于 MSYS2 根目录下且存在 `<msys-root>/mingw64/bin`（psp-gcc 需要其中的 MSYS2 运行时 DLL）时，才动态加入该目录。当前源码在 GCC 15.2.0 下干净构建为 **0 warning**（r10：PRX 742,142B，EBOOT 1,030,714B）。如需手动重打 PBP，可用 `tools/make_pbp.sh`（同样读取 `PSPDEV`）。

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

## 许可与致谢

- **原版游戏**：《古今东西狐狸物语》/ *Nine-Tailed Okitsune Tale*（[Steam App 2348650](https://store.steampowered.com/app/2348650/)，发行 ChaoGames，©2023 BAYACHAO）。游戏角色、美术、音乐、文本与商标版权归原作者/发行方所有；本仓库不包含这些素材。`docs/images/logo.png`（原版游戏内 Logo，缩小后用于展示）与 `docs/screenshots/`（r10 运行画面）含原版美术/文本，仅供展示，**不在 MIT 许可范围内**。[NOTICE.md](NOTICE.md)
- **本仓库原创源代码、转换脚本与文档**：**MIT License**（见 [LICENSE](LICENSE)）。
- **PSP 移植**：okitsune-psp contributors（维护者 Charles4010）。
- **第三方组件**：PSPSDK / pspdev（BSD-3-Clause）、Tremor (libvorbisidec) / libogg / libvorbis（BSD-3-Clause，Xiph.Org）、Python / Pillow（工具用）。完整版权与许可见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
- **相关项目**：[Br1skyy/F-H-PSP](https://github.com/Br1skyy/F-H-PSP)（另一个 RPG Maker MV → PSP 原生移植，MIT）作为同类开源项目致谢；2026-12-30 源码比对未发现直接复制。
- **AI 协助声明**：本项目的 C 代码、转换工具和文档有相当部分由 AI 编程助手协助完成，经维护者整合、测试与迭代。AI 输出可能有错误或遗漏；第三方许可与署名不因 AI 协助而改变。详见 [第三方与 AI 协助声明](#第三方与-ai-协助声明) 与 [NOTICE.md](NOTICE.md)。

## 第三方与 AI 协助声明

- **第三方构建/运行组件**：本项目链接 PSPSDK / pspdev（BSD-3-Clause；`main.c`、`gfx.c` 的 GU 帧缓冲/刷新流程参考了 PSPSDK GU 示例）、Tremor（libvorbisidec）、libogg、libvorbis（BSD-3-Clause，Xiph.Org；`audio.c` 用它们解码/播放音频）。完整版权与许可见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
- **GPL**：本仓库不包含 GPL 许可的源码；PPSSPP（GPL）只在测试时作为外部模拟器运行，不链接、不随仓库分发。
- **相关项目 F-H-PSP**：[Br1skyy/F-H-PSP](https://github.com/Br1skyy/F-H-PSP) 是另一个 RPG Maker MV → PSP 原生移植（Fear & Hunger，MIT）。2026-12-30 对本仓库 C 源码与它的公开源码做过比对，未发现直接复制；在此感谢其开源参考价值。若以后借鉴具体代码，会在源码注释、README 和 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) 中注明。
- **AI 协助**：本项目的 C 代码、Python 工具和文档有相当部分由 AI 编程助手（DeepSeek）协助生成/修改，经维护者整合、测试与迭代。AI 输出可能有错误或遗漏，欢迎审阅、提 Issue 或 PR。
- **致谢**：感谢网友对 `build.sh`、硬编码路径、编译警告和许可证/署名提出的审阅意见；也感谢所有测试者与贡献者。
