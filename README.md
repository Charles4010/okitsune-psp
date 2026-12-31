# 古今东西狐狸物语 · PSP 移植（非官方开源工程）

> 把 RPG Maker MV 游戏《古今东西狐狸物语》移植到 PSP 的 C11 + PSPSDK 工程。
> **非官方、非商业粉丝项目**，与原作者/发行方无关。
> **本仓库不包含任何原版游戏素材**（图片、字体、音频、文本数据、存档，或由它们生成的 `data/`、ISO/ZIP）。运行和测试需要你合法持有的原版游戏副本。详见 [NOTICE.md](NOTICE.md)。
> **AI 协助声明**：本项目的代码、转换工具和文档有相当部分由 AI 编程助手协助完成；详见 [第三方与 AI 协助声明](#第三方与-ai-协助声明)。

## 为什么开源 / 我们需要帮助

这个移植由个人在业余时间推进，已经做到可以正常进入游戏、看剧情、跑图，但仍有很多硬骨头（见 [ROADMAP.md](ROADMAP.md)）。欢迎任何人提 Issue、PR、补测试或文档——尤其是字体渲染、PSP 图形/性能、RPG Maker MV 插件语义和数据转换方向的朋友。

## 当前状态（2026-12-31，r10 场地战斗/HP、火灾动画、$ta 田地、存档点）

- **r10（2026-12-31，最新）已在 PPSSPP（OpenGL）验证**，针对用户 10 张截图与 4 条反馈：
  - **场地战斗 / HP**：本作原版没有回合制战斗；截图里的「战斗」是 Map16 教学战。修复 `interp.c` 的 `311`（HP 增减，旧代码扣 0）、`317`（MHP/paramPlus，存档升 v3 且兼容 v2）、`122` kind5 Character、`285` Get Location Info；CE7/CE8 原生（`[対象者]` 标记由新 `tools/compile_target_flags.py` → `data/target.bin`）；`script_try`/`cond_eval` 支持 `enemyDamage[]` 与 self-switch 脚本；□ 攻击命中金モニニ → 累计伤害 → 4 只击败 → SW76 → 茶柱对白；撞敌扣 HP（心 HUD 变灰：`work/r10_hurt1.png` 4红1灰、`r10_hurt2.png` 3红2灰）；全灭 → SW9 → CE14 → Map3 恢复；去掉 □ 冲刺；touch 改为撞上/走进才触发（支持 `<AreaEvent:2x2>`）。
  - **火灾动画**：新增 `tools/compile_animations.py` → `data/anim.bin`（`OKAN` v1，152 动画 / 2896 帧 / 7011 格）与 `src/anim.c/.h`，在世界层播放 MV Show Animation（212「家燃える」）；`223` 屏幕色调（tone 插值 + 世界/心 HUD 叠加，文字/金币不染）。验收 `work/r10_reg_fire_05.png`。
  - **贴图/地图名**：`tools/convert_big_characters.py` 把 `$ta`（3×4 格）拆为 12 张 288×224 单格贴图、`YUGE` 为 12 格 156×167（其余回退），修复 map7 稻田变褐；地图名改用原版 `MapNNN.displayName`（Map7=田园）并下移不压金币。
  - **专用存档点**：15 个「セーブポイント」（CE132）在自然站位可触发；修 `mapscene.c` 动作判定（隐藏「セーブ吹き出し」提示/空事件不再抢 ○，AreaEvent 覆盖玩家格/面前格可触发）；`ACTIONSTART ev=… via=here/front/area/prox`。Map2/Map7/Map19 实测 + v3 保存/读回。
  - **验证**：`build.sh --clean` 0 warning；数据 6111 文件（imgidx 87,043B、target.bin 1,833B、anim.bin 91,904B）；PPSSPP 下 0 FATAL/OOM/missing；**未做真机复测**；页级 moveRoute、动画 SE/hue、□ 按住连发为已知未做。详见 [psp/docs/r10_field_combat_anims_20261231.md](psp/docs/r10_field_combat_anims_20261231.md)。
  - **实机与安装同步（2026-12-31）**：r10 已同步到本机 `E:\模拟器`（PPSSPP 文件夹安装 + ISO）与 F 盘记忆棒（ISO `F:\iso\OKITSUNE_TALE_PSP.iso`；文件夹安装 `F:\PSP\GAME\OKITSUNE` = r10 EBOOT + 6111 个 data 文件 + 官方进度档 `save/save00.bin`，逐文件 SHA-256 校验 **6111/6111 一致**；旧实机 r7 `boot.log` 保留并备份为 `boot_before_r10.log`）。**r10 尚未在真 PSP 运行**，欢迎提供实机 `boot.log`。
  - **发布包**：`psp/dist/OKITSUNE_PSP_MEMSTICK_20261231_r10.zip`（803,057,657B）与 `OKITSUNE_PSP_ISO_20261231_r10.zip`（805,122,545B）；EBOOT `4BCC8B99…D546`、PRX `C9BCEDF1…5FA5`、ISO `17830586…CF2C`；完整 SHA-256 见 `psp/docs/STATUS.md` 与 `psp/dist/SHA256SUMS.txt`。按 [NOTICE.md](NOTICE.md)，发布包与 `data/` 不随仓库分发。
  - **已知未做 / 下一步**：页级 `moveRoute`、205 route code 13、动画 SE/hue/target flash、tone gray/负通道近似、□ 按住连发、NearEventSensor 头顶提示气泡、真机复测；详见 [ROADMAP.md](ROADMAP.md) 与 r10 文档 §9。欢迎对 P2 条目认领或提 PR。

- **r9（2026-12-30）已在 PPSSPP（OpenGL）验证**，针对用户反馈：
  - **事件页 `image.direction/pattern`**：新增 `data/mapimg.bin`（`OKMI` v1，由 `tools/compile_map_images.py` 生成）、`MapEvent.page.img_dir/img_pat` 与 `refresh_char_page()` 应用逻辑。修复 `$HUTON` 多行 sheet 错取第 0 行：map3 茶柱塾恢复绿色茶柱老师+白狐（不再是黄猫/被褥）；`$5` 第 3 行为全透明，map5 本殿在竹筒打开前不再出现三只恶灵，事件 37 打开后 move route 才显示黑狐/白狗/狸。
  - **原始 1024×576 取景**：地图世界层按 683×384 逻辑像素（32px 图块下 21.33×12 tile）经 `gfx_world_begin()` 缩到 480×272；相机/剔除/图块范围/小地图居中改用 `VIEW_*`；UI/立绘/文字/HUD 仍按原生像素绘制。对照图见 `psp/docs/compare/r9_map3_teacher_original_vs_psp.png`。
  - **512×128 视差切片**：333 块 512×512 T8 → 1122 片（59 条视差、最大 120 片），`imgidx.bin` 83,756B（1143 条），`ImgEnt` 的 `pieces/pc0/pr0` 改为动态分配，`mapscene.c` 以 `pr0*128` 定位；视野扩大后 6 片老视差区域仍全部驻留 1.5MB VRAM。数据共 **6087** 个文件（+`mapimg.bin`，旧 333 T8 → 1122 切片）。
  - **验证**：`build.sh --clean` 0 warning；map2（21,10）15 条切片、frame 600/900/1200 **fps=59**、0 `tex vram full`/missing/FATAL；map16 frame600 fps=59；map18/map7 稳态 59fps；map3 茶柱塾 frame300 fps=57；map5 竹筒前后截图与日志；新游戏首段对白完整；ISO `disc0:` 直启（`imgidx size=83756 count=1143`、map_load 4→1、0 `rd_file fail`）到开场正常。仅 PPSSPP 验证，**未做真机复测**。详见 [psp/docs/r9_scene_fidelity_20261230.md](psp/docs/r9_scene_fidelity_20261230.md)。
  - **说明**：r9 原型阶段曾疑“对话缺字”，查明为截图工具在帧中途暂停（`renderColor` +1ms）的伪影，游戏内文本完整；`message.c`/`font.c` 未改。验收截图用等 `msg_ready` + `renderColor` 默认 +8ms。map18 的 `EV215` 并行事件每帧重跑为既有 `script_try()` 不支持 `$gameSelfSwitches.value()` 条件的限制（r8 前已存在），本轮未改。
  - 详细哈希/同步见 [psp/docs/STATUS.md](psp/docs/STATUS.md)、[psp/docs/r9_scene_fidelity_20261230.md](psp/docs/r9_scene_fidelity_20261230.md)；r8 二进制备份 `psp/work/r8_final_bin/`。

- **r8（2026-12-30，上一版）已在 PPSSPP（OpenGL）验证**，针对实机 r7 `boot.log`：
  - **根因**：1.2MB 纹理 VRAM 满载后，map5 的 `!honden_0`、map2 的 `!torii_*`、map3 的 `!teragaya_*` 与若干 UI 图片被迫从主内存采样，真机 `sceGuSync`≈42ms、帧率 16–19fps；map3 继续加载 `atlas_m003_0` 时 `FATAL: out of memory`（arena=20,120,064、free=5,305,576 仍无法 malloc 1,049,692B）。地图/对话阶段还叠加加载旧 16px 字库页，进一步耗尽主 RAM。
  - **代码/数据**：`gfx.c` 复用从未启用的 depth 区（约 0.27MB），纹理 VRAM 预算约 1.2MB→1.5MB；新增 `tools/convert_parallax_t8.py` 把全部视差（含短哈希名）转 T8，转换 290 块 105,979,832→53,142,456 字节，当前 333 块全为 fmt=0；`message.c` 说话人名字改用原生 13.125px 字模，地图阶段不再加载 `font0..9`。
  - **PPSSPP 回归**：抽取 map1/2/3/5/7/13/14/16/18/31（最坏 4 块视差）均无 `tex vram full`、无旧 16px 字库加载、无 FATAL；有稳态帧日志的 map1/2/3/5/7/13 为 56–59fps。新游戏开场「狐白」名字框、官方进度物品界面（IconSet 进 VRAM）、神社存档点选单/保存成功均正常。仅 PPSSPP 验证，真机待测。详见 [psp/docs/r8_perf_memory_20261230.md](psp/docs/r8_perf_memory_20261230.md)。
  - 构建/发布物哈希见 [psp/docs/STATUS.md](psp/docs/STATUS.md)；r8 为 clean build（GCC 15.2.0，0 warning）。

- **r7（2026-12-30）已在 PPSSPP（OpenGL）验证**，在 r6 基础上完成：
  - **地图图块拼接缝/采样**：地图图块/角色/视差改 NEAREST；删除 33px 重叠与半像素 UV 内缩，精确 32px 绘制；屏幕原点整像素对齐（相机 0.05 平滑插值未动）。map1 树冠/地面与 atlas 逐像素一致率 31.4%→100%，行走无 1px 空洞/邻格渗色。详见 [psp/docs/r7_ui_render_20261230.md](psp/docs/r7_ui_render_20261230.md)、`psp/work/tiles_report.md`。
  - **字体**：新增原生 13.125px strike（`font13_0..8.tex` + `OKF13` 表，9 页/2.36MB RAM），`FONT_SCALE=13.125/16` 自动 1:1 绘制；旧 16px 图集/旧表保留给其他 scale。对话/HUD/选项/物品界面/目标提示清晰；`❤`/`∞` 由符号字体正确显示。白芯像素：L4 698(原版)/150(旧)/**694**；L5 1048/222/**1079**；L6 735/181/**772**；HUD 40/9/**67**。详见 `psp/work/font_report.md`。
  - **去 XMB 存档**：删除 7 项系统菜单与全部 `sceUtilitySavedata` 界面；START/△ 与 × 一样打开物品界面；标题「继续游戏」仅在本地 `save/save00.bin` 存在时可用并直接读取；保存只在神社存档点（CE132）→ 写本地单档并显示「保存成功了」。旧存档路径不变。
  - **物品界面**：新增 `psp/src/itemui.c`，按原版 `Scene_Item` 还原帮助窗、双标签（物品/重要物品）、两列物品（图标/名称/`: 数量`）、两行说明、类别高亮+爪子光标、10 行滚动；严格按 `itypeId 1/2` 过滤。`tools/convert_ui_tex.py` 重建 Window/Menu_Cursor（4444）与 IconSet（原生 512×512）。
  - 发布物：EBOOT/ISO/MEMSTICK/ISO ZIP 重新构建；哈希见 `psp/docs/STATUS.md`、`psp/docs/r7_ui_render_20261230.md`。仅 PPSSPP 验证，真机待测。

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
- ~~游戏内对话/UI 字体模糊~~（r7 主路径已修；说话人/旧菜单/战斗仍用旧字模）
- ~~金币数量字体在 PSP 上难以辨认~~（r7 主路径已修；真机观感待测）
- 主菜单在真 PSP 上加载非常慢
- ~~图块拼接缝/纹理地面闪烁~~（r7 已修）；~~场景视口与原版不符~~（r9 已改为原版 1024×576 取景；逐地图全量对拍仍待做）
- ~~部分 NPC（尤其老师）贴图不完整~~（r9 已修：事件页 `image.direction/pattern`；其他未点名 NPC 如仍有问题请附地图/事件/截图）
- r9 世界层用 LINEAR（0.703 缩放），画面略柔；真机帧率待测
- map18 `EV215` 并行事件循环（既有解释器不支持 `$gameSelfSwitches.value()` 条件，PPSSPP 下仍 59fps）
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
