# 路线图 / 已知问题（2026-12-31）

> 本清单同时是 Issue 池：欢迎对任一条目开 Issue 认领，或在对应 Issue 下留言。优先级：**P0** 阻塞可玩/发布；**P1** 明显的体验问题；**P2** 功能补全与工程化。

## P0 — 阻塞

目前没有已知 P0。

### 已解决（2026-12-31 r10）：场地战斗不扣血/敌不死、map7 田地变褐、家燃える无火焰、专用存档点不触发

- **场地战斗 / HP**：原版无回合制；修 `311` 参数布局、`317` paramPlus（存档 v3，v2 兼容）、`122` kind5、`285`、CE7/CE8 原生（`data/target.bin`，365 个 `[対象者]`）、`script_try`/`cond_eval`（`enemyDamage[]`、self-switch 条件）。验收：撞敌 HP 5→4→3（心 4红1灰→3红2灰）；□ 击败 4 只金モニニ（`enemyDamage` 1、var20/38→4、selfD）；SW76→茶柱对白；全灭→SW9→CE14→Map3；最大体力 +1（MHP 5→6）。□ 不再冲刺；touch 只在撞上/走进时触发（AreaEvent 2×2）。详见 `psp/docs/r10_field_combat_anims_20261231.md`。
- **火灾**：`data/anim.bin`（152 动画）+ `anim.c`（212）+ 屏幕色调（223）；map7 SW28 下火焰/橙色调/狸猫 balloon 恢复。
- **田地/贴图**：`$ta` 12 格 288×224 单格贴图修复 map7 稻田；`YUGE` 蒸汽 12 格+回退；地图名用 `displayName` 并下移。
- **存档点**：修动作键判定（吹き出し/空事件/AreaEvent）；Map2/7/19 自然站位触发；v3 档 12,490B 保存+读回。
- **真机 r10 已运行（2026-12-31，实体机 ms0 文件夹安装，记忆棒 F 盘）**：启动、新游戏/标题继续、地图切换、存档点写 v3 档（`SAVE00.BIN` 7,684B，map2 26,7）并读回、`anim.bin`（152 动画）加载/播放 137 均正常，0 FATAL/OOM/missing。**实测问题**：地图 11–19fps、标题 17fps，`tex vram full` 52/30 次（pictures_*/视差片回退主 RAM）。详见 [r10 实体机日志分析](psp/docs/r10_real_device_boot_20261231.md)。**仍未在真机覆盖**：map16 教学战（受伤/击败/全灭/最大体力）、map7 火事（136/色调 223）、map7 `$ta` 田地（仅短暂路过）、map14 蒸汽。
- **仍未做**：页级 moveRoute（受击转向/透明、部分 NPC 动作）；205 route code 13（后退）；动画 SE/hue/部分 target flash；tone gray 与负通道近似；□ 按住连发；存档点头顶提示气泡（NearEventSensor）。

### 已解决（2026-12-30 r9）：map3 茶柱老师错显示黄猫/被褥、map5 竹筒前三恶灵提前出现、场景取景与原版不符

- **事件页 `image.direction/pattern`**：原版事件页有图集初始行/帧，`$HUTON` 第 0 行=黄猫/被褥、第 2 行=绿色茶柱老师；`$5` 第 0/1/2 行=黑狐/白狗/狸、第 3 行 alpha 全透明。旧引擎忽略 direction，map3 ev54 与 map5 ev36/38/39 都取了第 0 行。r9 新增 `data/mapimg.bin`（`OKMI` v1，由 `tools/compile_map_images.py` 从原版 JSON 生成）+ `data.c mapimg_apply()` + `mapscene.c refresh_char_page()` 应用，页面激活时生效、后续 move route 可覆盖。验证：map3 (28,6) 绿色茶柱老师+白狐、无黄猫；map5 竹筒前祭坛无恶灵，事件 37 对白+选项后打开，三只恶灵（黑狐/白狗/狸）出现。
- **原版取景**：地图世界层按原版 1024×576（683×384 逻辑像素，32px 图块下 21.33×12 tile）渲染，经 `gfx_world_begin()` 缩到 480×272；相机/剔除/图块范围/小地图居中改用 `VIEW_*`；UI/立绘/文字/HUD 仍按原生像素绘制，世界层用 LINEAR。对照图 `psp/docs/compare/r9_map3_teacher_original_vs_psp.png` 与原版同框（黑板、老师+白狐、四排课桌、挂钟等）。
- **视差 VRAM**：取景变大后 6 块 512×512 T8 装不进 1.5MB VRAM，改为 512×128 切片（333→1122 片），`ImgEnt` 动态数组；PPSSPP 六片视差 map2 稳态 frame 600/900/1200 fps=59、0 `tex vram full`；map16 frame600 fps=59；map18/map7 稳态 59fps。
- **说明**：仅在 PPSSPP 验证，未做真机复测；map18 EV215 并行事件循环（既有 `script_try()` 不支持 `$gameSelfSwitches.value()` 条件）未改。详见 [psp/docs/r9_scene_fidelity_20261230.md](psp/docs/r9_scene_fidelity_20261230.md)。

### 已解决（2026-12-30 r8）：真机帧率 16–19fps / map3 OOM

- **实机日志根因**：r7 的 1.2MB 纹理 VRAM 满载后，map5 `!honden_0`、map2 `!torii_*`、map3 `!teragoya_*`、`pictures_name`/`pictures_ul`、map7 `!dennenn_0`、map1 `system_IconSet` 共 12 处回退主内存；真机 GE 从主 RAM 采样全屏贴图使 `sceGuSync`≈42ms（fps 16–19）。同时地图/对话阶段仍加载旧 16px 字库页，与 9 页原生字库叠加；map3 加载 `atlas_m003_0` 时 `FATAL: out of memory (1049692 bytes)`。
- **r8 修复**：`src/gfx.c` 复用从未启用的 depth 区（约 0.27MB），纹理 VRAM 从约 1.2MB 扩到约 1.5MB；新增 `tools/convert_parallax_t8.py`，全部 333 块视差为 T8（转换 290 块 105,979,832→53,142,456B）；`src/message.c` 说话人名字改用原生 13.125px，地图阶段不再加载 `font0..9`。
- **验证**：PPSSPP 抽测 map1/2/3/5/7/13/14/16/18/31，均无 `tex vram full`、无旧字库、无 FATAL；有稳态帧日志的 map1/2/3/5/7/13 为 56–59fps。真机待复测。详见 [psp/docs/r8_perf_memory_20261230.md](psp/docs/r8_perf_memory_20261230.md)。
- **残留**：部分后期地图的 autorun 事件在 devjump 跳关状态（剧情开关未满足）下会每帧重复，属既有事件解释器问题；不在本次实机日志中，未改。

### 已解决（2026-12-30 r7）：XMB 存档界面 / 原版物品界面

- **去 XMB**：删除 7 项系统菜单、`sceUtilitySavedata` 存档/读档对话框和 XMB 回退；START/Triangle 与 Cross 一样打开物品界面。标题「继续游戏」仅在本地 `save/save00.bin` 存在时可用并直接读取；保存只在神社存档点（CE132）写本地单档。旧存档/进度包路径不变；XMB 的“无法保存存档”不再出现。存档未迁移到 `SAVEDATA/`（如需可另做，含旧档迁移）。
- **物品界面**：新增 `psp/src/itemui.c`，按原版 `Scene_Item` 还原帮助窗、双标签类别窗（物品/重要物品）、两列图标列表（15px 图标、名称、`: 数量`）、两行帮助、类别高亮与爪子光标、10 行滚动；类别严格按 `itypeId 1/2` 过滤。`convert_ui_tex.py` 重做 Window/Menu_Cursor（RGBA4444）与 IconSet（原生 512×512 裁剪）。详见 `psp/docs/r7_ui_render_20261230.md`。

### 已解决（2026-12-30）：存档点按 ○ 后卡死（WIP 回归，原 Issue #1）

- **根因**：GCC 15 PSP 把选择窗布局里的十进制浮点字面量（`96.0f`、`12.0f`、`36.0f`、`2.0f`、`18.0f` 等）错误编译成 +Inf；`mv_window()` 收到 `h = INT_MAX`、`y = INT_MIN`，开始按约 5.3 亿行绘制图块，主线程永远回不到主循环。r5 只是碰巧编译正确（该错误是非确定性的，项目 `common.h` 早有记录，之前只修了 HUD）。
- **定位**：隔离 PPSSPP + WebSocket 调试器复现；`hle.thread.list` 显示 `user_main` 仍在运行，暂停 CPU 后 `hle.backtrace` 为 `draw_quad_tex ← mv_window ← msg_draw ← mapscene_draw ← main`，栈参数 w=480、h=0x7FFFFFFF、y=0x80000000。
- **修复**：把 `message.c`、`mapscene.c`、`standing.c` 中全部 22 处十进制浮点字面量改为 `fbits()` IEEE 位转换；重新构建后 0 warning。
- **验证**：神社存档点按 ○ 正常弹出「保存 / 返回标题 / 取消」并完成保存，帧日志继续；详见 [psp/docs/r6_input_fix_20261230.md](psp/docs/r6_input_fix_20261230.md)。

### 已解决（2026-12-30）：网友代码审查反馈（构建脚本、硬编码路径、编译警告、署名）

- `build.sh` / `make_pbp.sh` 不再写死 `/mingw64/bin`；仅当 `PSPDEV` 位于 MSYS2 根目录下且存在 `<root>/mingw64/bin` 时按需加入运行时 DLL 目录。成品移到 `psp/build/bin/`，`build/` 根目录只留 CMake 文件。
- 数据工具的个人机器绝对路径全部移除；新增 `psp/tools/paths.py`，统一支持 `OKITSUNE_WWW_DIR`/`OKITSUNE_DATA_DIR`/`OKITSUNE_WORK_DIR`/`OKITSUNE_FONT`/`OKITSUNE_FALLBACK_FONTS` 等环境变量，并自动发现系统字体。
- GCC 15.2.0 下剩余 9 个编译警告全部修复（路径缓冲、`const` 丢弃、文件名拼接、战斗日志缓冲等）；`bash build.sh --clean` 干净构建 **0 warning**。
- 新增 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)：PSPSDK、Tremor/libogg/libvorbis 为 BSD-3-Clause 兼容许可；仓库不含 GPL 代码；F-H-PSP（MIT）作为相关项目列出（源码比对未发现直接复制）；补充 AI 协助声明。
- 详单、验证与最新哈希见 [psp/docs/review_fixes_20261230.md](psp/docs/review_fixes_20261230.md)。

## P1 — 体验问题

### P1-1 游戏内对话/UI 字体模糊、排版不如主菜单

> **已解决（2026-12-30 r7/r8，主路径）**：新增原生 13.125px strike（`font13_0..8.tex` + `OKF13` 表，`font.c` 自动识别 `FONT_SCALE=13.125/16`）并保留旧 16px 图集给其他 scale；对话/HUD/选项/物品界面/目标提示 1x 清晰，白芯像素数与原版 480 基本一致（L4 694 vs 698，L5 1079 vs 1048，L6 772 vs 735，HUD 67 vs 40）。**r8 起说话人名字也走原生 13.125px**，地图/对话阶段不再加载旧字库；旧菜单/战斗仍走旧路径。详见 `psp/docs/r7_ui_render_20261230.md`、`psp/docs/r8_perf_memory_20261230.md`、`psp/work/font_report.md`。

用户反馈：主菜单里的字很清楚，但进入游戏后的对话字显示/排版不好。
- 主菜单文字多用预渲染贴图（`tools/make_title_text.py`）或原生尺寸；游戏内消息走 `src/font.c` 的 16px 位图字体（`tools/build_font.py` 生成），在 `src/message.c` 里以 `FONT_SCALE = 13.125px` 缩放并换行（`LINE_H = 17`）。疑似非整数缩放 + 线性过滤导致发虚/字距行距不均。
- 方向：改成原生 1:1 采样或整数倍缩放、为对话框单独烘焙字号、修正换行与行距、对照原版 1024×576 的观感。
- 文件：`message.c`、`font.c`、`tools/build_font.py`、`tools/convert_tex.py`。

### P1-2 金币/数量字体在 PSP 上难以辨认

> **已解决（2026-12-30 r7，主路径）**：HUD「147 钱」改走原生 13.125px strike，数字按自然宽度（不再压扁）、与「钱」同高同粗；白芯像素 9→67，1x 截图可清晰辨认（PPSSPP）。真 PSP 屏幕观感待实机确认。

用户反馈：HUD 右上角的钱币图标与「147 钱」等数字/文字需要做到 PSP 上基本能看清。
- 现状：同样使用缩放后的位图字体；需要让数字与「钱」更大、更清楚。
- 方向：给数字/货币单独准备高对比度、整数缩放或预渲染字模；检查 `menu.c`/`mapscene.c` 的 HUD 绘制与图集页；在真机 480×272 上验证。

### P1-3 主菜单在真 PSP 上加载非常慢

> **部分缓解（2026-12-30 r8）**：纹理 VRAM 扩到约 1.5MB、视差全 T8，减少了全屏贴图回退主内存的概率；但标题/菜单的 512×512 RGBA8888 主内存大图未改。
>
> **真机 r10 数据（2026-12-31）**：实体机标题 `title loop 300 fps=17`（仍慢）；日志中有多次 `BIG malloc 1049692`（`system_MadeWithMv2` 等 512×512 RGBA8888 主内存图）。标题/菜单大图转 4444/T8 或预载仍是待办。

用户反馈：PSP 实机进入主菜单/标题界面时加载非常非常卡。
- 需要真机时间数据（`boot.log` 的 `SLOW`、`stats`、`frame`），定位是贴图加载、字体页加载、`sceGuSync` 还是读盘。
- 已知线条：`pictures_*`/`parallaxes_*` 已转 4444/T8 并进 VRAM；但标题/菜单的大图仍是 512×512 RGBA8888 主内存贴图，主 RAM 采样在真机上很慢（一次全屏约 55–149ms `sceGuSync`）。
- 方向：标题/菜单贴图预载、转 VRAM/4444/T8、减少字体页反复换入换出、避免进入菜单时扫描/加载整个 data。文件：`title.c`、`menu.c`、`gfx.c`、`main.c`。

### P1-4 场景显示范围/视觉大小与原版不一致、场景素材不完整

> **已解决（2026-12-30 r9，取景）**：视口改为原版 1024×576 取景（683×384 逻辑像素 → 480×272），相机/剔除/小地图居中同步；UI/文字/HUD 保持原生；map3 老师场景与原版同框。世界层用 LINEAR（0.703 缩放避免丢像素），仍保留精确 32px 四边形与完整 cell UV。逐地图全量对拍仍未做。详见 `psp/docs/r9_scene_fidelity_20261230.md`。
>
> **部分解决（2026-12-30 r7）**：网友反馈的图块“拼接缝/纹理地面闪烁”已修：map1 树冠/地面与 atlas 逐像素一致率 31.4%→100%；`system_IconSet` 已改为原生 512×512 裁剪（图标不再压扁）。详见 `psp/docs/r7_ui_render_20261230.md`、`psp/work/tiles_report.md`。

用户反馈：游戏里显示的场景素材不完整；希望要么把场景显示调整到适合 PSP 屏的大小，要么把原版素材二次加工到 PSP 上能正常显示。
- 原版逻辑分辨率 1024×576；PSP 480×272。`tools/compile_data.py` 用 `SCALE = 2/3`（48→32px 图块），`tools/convert_tex.py` 另有缩放与裁切；`mapscene.c` 负责相机/地图层/视差。
- 需要逐地图对照（原版 vs PSP）找出是视口/相机数学、图块图集烘焙、图片缩放还是素材缺失（`!TOUGE1` 之类视差、tileset 层、天气等）。
- 方向：统一场景坐标系与缩放策略；对确实不适配的原版图片做二次加工（缩放/裁切/重采样），但不要提交原版素材到仓库。请附地图 ID 与截图。

### P1-5 NPC 贴图错误（尤其老师显示不完整）

> **已解决（2026-12-30 r9）**：根因是事件页 `image.direction/pattern` 未被使用，`$HUTON` 等「多行角色选择器」sheet 错取第 0 行。r9 用 `data/mapimg.bin` + `refresh_char_page()` 按页面应用方向/图案：map3 事件 54 恢复绿色茶柱老师（第 2 行）、第 0 行黄猫/被褥不再出现，`_hana` 等错误物件也修正。若仍有其他 NPC 贴图问题，请附地图 ID、事件名/截图。详见 `psp/docs/r9_scene_fidelity_20261230.md`。

用户反馈：部分 NPC 贴图错误，尤其「老师」的贴图没有显示完整。
- 角色行走图是 RPG Maker MV 的 12×8 格（48px）sheet；`convert_tex.py` 的 `process_character` 会拆成 4 个方向的 128×64 piece 并缩放到 32px 格；`mapscene.c` 按方向/步进图案选帧，`standing.c` 处理对话立绘。
- 可能原因：非标准 sheet 布局、方向/图案索引越界、拆分 piece 的 UV/格子计算、缩放裁边、透明色/调色板。
- 请求：提供具体地图/事件名（如「先生」「老师」）与截图，或直接指出对应 `characters_*.png` 素材；欢迎提交修复 PR。

### P1-6 实体机 r10 帧率 11–19fps、`tex vram full` 仍频繁（2026-12-31 实测）

> 真机日志（实体机 ms0 文件夹安装，r10 EBOOT 1,030,714B + data 6111 文件）显示：`title loop 300 fps=17`；map1 起步 30–37 → 后续 11–17fps，map5 13–19fps，map2 11–17fps，map3 15–26fps；`end` 30–82ms、`sync` 30–51ms。两段长会话分别出现 **52 次 / 30 次 `tex vram full`**：`pictures_A*`、`G*`、`E*`、`pictures_T*`、`ul`、`name`、`pictures_0`、`pictures_save3`、`system_IconSet` 及部分视差切片（`_d5984d43_3` 等）回退主 RAM。r10 真机段 **0 FATAL/OOM/missing**；存档 v3 写读、动画 137 播放正常。详见 [psp/docs/r10_real_device_boot_20261231.md](psp/docs/r10_real_device_boot_20261231.md)。

- **方向**：统计进 VRAM 的 `pictures_*` / `system_*`（512×256/512×512 4444 各 256KB）与生命周期 → 转 T8/缩小/合并；离开 UI 画面后及时释放不用的 VRAM 贴图；标题/菜单 512×512 RGBA8888 大图转 4444/T8 或预载；以真机 `boot.log` 的 `tex vram full` 计数、`frame fps`、`end`/`sync` 为验收指标。
- **真机补测**：map16 教学战（受伤扣心/击败 4 只/茶柱/全灭）、map7 火事（switch 28）、map7 稻田 `$ta`、map14 蒸汽；欢迎贴新的 `boot.log`。

## P2 — 功能补全与工程化

### 已解决（2026-12-31 r10）：□ 场地攻击 / 清怪（原版 Shift）

> **已解决（2026-12-31 r10）**：确认原版无回合制战斗，截图里的「战斗」是 Map16 教学战。已实现并验证：`311/317` 参数与 paramPlus（存档 v3，v2 兼容）、`122` kind5 Character、`285`、CE7/CE8 原生（`data/target.bin`，365 个 `[対象者]`）、`script_try`/`cond_eval`（`enemyDamage[]`、self-switch 条件）、全灭 SW9/CE14、MV touch（含 `<AreaEvent:2x2>`）；□ 不再冲刺。验收：撞敌 5→4→3 心（HUD 红→灰）、4 只金モニニ击败 → SW76 → 茶柱对白、HP=1 全灭 → CE14 → Map3、最大体力 5→6。详见 [psp/docs/r10_field_combat_anims_20261231.md](psp/docs/r10_field_combat_anims_20261231.md)。

### 仍未做 / 欢迎认领

- **r10 表现层缺口**：页级 `moveRoute` 未应用（金モニニ受击转向/透明、部分 NPC 自定义动作、`unlock()` 朝向恢复）；205 route code 13（受击后退）未实现（玩家原地受击）；MV Show Animation 的 SE/hue/target flash 未做；屏幕色调（223）的 gray 分量未参与、负通道为近似；□ 只在按下瞬间触发一次攻击（原版 `Input.isPressed` 按住可连发）；NearEventSensor 的头顶存档提示气泡（「セーブ吹き出し」13 号气球）未做。
- **插件差异**：天气（雨/雪/落叶）与屏幕色调（223）已支持；MWP 气泡、NearEventSensor 头顶提示、恩洁尔跟随外观等尚未完全复刻。
- **数据管线自动化**：音频 OGG→PCM 目前是半手工（`tools/pcm_server.py` + Edge WebAudio），欢迎用 ffmpeg 写成一键脚本；r10 已补 `compile_animations.py`、`compile_target_flags.py`、`convert_big_characters.py` 并更新 `docs/DATA_PIPELINE.md`（含执行顺序），但把 decrypt → data → 贴图优化 → sanitize 串成一条命令仍待办（路径已由 `tools/paths.py` + `OKITSUNE_*` 环境变量统一）。
- **CI**：添加 GitHub Actions（如 pspdev 容器）自动编译，PR 必须过编译（当前 0 个 PR，欢迎首个 PR）。
- **自动化回归**：把关键流程（标题→继续、存档点、地图切换、选单、场地战斗）做成 PPSSPP 自动测试。r6 起用隔离实例 + PPSSPP WebSocket 调试器（`--debugger=PORT`）注入按键；r10 新增受击/击败/全灭/存档 v3 回归（脚本与日志在 `psp/work/`，未入库）；把脚本整理进仓库仍是待办。
- **真机测试**：r10 已在**实体机**运行（2026-12-31，记忆棒 F 盘，ms0 文件夹安装：r10 EBOOT + 6111 个 data 文件逐文件 SHA-256 校验 + 官方进度档；旧实机 r7 `boot.log` 保留并备份为 `boot_before_r10.log`）：启动/新游戏/标题继续/地图切换/存档点 v3 写读/动画正常，0 FATAL/OOM/missing；**地图 11–19fps、标题 17fps、`tex vram full` 仍频繁（见 P1-6）**。map16 教学战、map7 火事、map14 蒸汽等场景尚未在真机覆盖，欢迎提供 PSP-2000/3000 的新 `boot.log`。
- **文档**：补英文 README、统一旧文档里的历史路径/说法（例如 r5 文档里「存档点可撞入触发」已被 r6 取消）。
