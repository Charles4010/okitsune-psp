# r9：事件页朝向 / 原始视野 / 视差切片（2026-12-30）

本版针对用户反馈的三点：

1. r8 的 map3（茶柱塾）截图红框里出现的是「黄猫/被褥」图块，**不是**另一个 NPC；
2. map3 场景与 PC 原版对照严重不符（视野过窄）；
3. 本殿 map5 在竹筒打开前就刷新出三只恶灵。

三处均已修复，且保留 r8 的真机性能/VRAM 修复（纹理 VRAM 预算 1.5MB、视差 T8、地图阶段不加载旧 16px 字库）。本版仅在 PPSSPP（OpenGL，隔离 memstick）验证，**未做真机复测**；PPSSPP 稳态帧率与 r8 持平（详情见下）。

---

## 1. 事件页 `image.direction` / `image.pattern`（NPC 错位 + 恶灵提前出现）

**根因**：RPG Maker MV 的事件页带有初始图集行/帧（`page.image.direction` / `.pattern`）。部分角色表被当作「多行角色选择器」使用：

- `$HUTON`：第 0 行是黄猫/绿被褥；第 2 行才是绿色茶柱老师。
- `$5`：第 0/1/2 行是黑狐/白狗/狸三只恶灵；**第 3 行 alpha 全透明**。
- map3 的 `_hana` 等事件也依赖该字段，忽略后会出现错误物件。

旧引擎只用了 `page.image.characterName`，direction 未使用，因此默认取第 0 行：map3 事件 54 显示成黄猫；map5 事件 36/38/39（位于祭坛前 (10,9)/(9,9)/(11,9)）在竹筒未打开时就显示成三只恶灵。map5 事件 37 的逻辑本身是对的：竹筒打开时通过 move route 16/17/18 分别把 36/38/39 转向 2/4/6，届时三只恶灵才从空白行切到对应行。

**实现**：

- 新增 `tools/compile_map_images.py`：从原版 `MapNNN.json` 的每个事件页提取 `image.direction` / `image.pattern`，写 `data/mapimg.bin`（`OKMI` v1；54 maps，19,876 字节）。格式：`"OKMI" u8 ver=1 u16 nmap`，每图 `u16 map_id,u16 nev`，每事件 `u16 ev_id,u8 npages`，每页 `u8 dir,u8 pattern`。
- `src/data.h`：`MapEvent.page` 增加 `img_dir, img_pat`；`src/data.c`：新增 `mapimg_apply(Map*)`，在 `map_load()` 末尾加载并填充。
- `src/mapscene.h`：`Char` 增加 `page_img_init`；`src/mapscene.c`：`refresh_char_page()` 在页面首次激活/切换时应用 `img_dir`（仅 2/4/6/8）与 `img_pat`，之后允许 move route 和行走改变朝向；页面隐藏时清 `page_img_init`，下次激活重新应用。
- 修复了页面切换判断顺序：先在更新 `page_index` 前捕获 `page_changed`，避免切页首帧把新方向覆盖掉。

**验证**（发布 EBOOT `build/bin/EBOOT.PBP`）：

- map3 玩家 (28,6)：黑板前显示绿色茶柱老师 + 白狐学生，黄猫/被褥消失；`_hana` 错误粉色物件也不再见。对照图 `docs/compare/r9_map3_teacher_original_vs_psp.png`（原版 1024×576 缩到 480×270 与 r9 960×544 缩到 480×272）；证据 `work/r9_release_map3_teacher.png`、日志 `work/logs/r9_release_map3_teacher.log`。
- map5 前置存档 `work/testsaves/r9_prebamboo_map5.bin`（map5, 10,11, dir2；`switches[285]=0,[65]=1,[66]=0`）：
  - 未开竹筒：`work/r9_release_map5_prebamboo.png`，祭坛前无三只恶灵；
  - 面向竹筒按 ○：事件 37 触发，`msg_show`「这是啥玩意莫。竹筒……？还贴了符纸……」+ 选项「打开/取消」，正文/选项完整（`work/r9_release_bamboo_dialogue.png`）；
  - 选择「打开」后：`work/r9_release_bamboo_opened.png`，祭坛前三只恶灵（黑狐/白狗/狸）出现，黑狐立绘与「???」对白开始。
  - 日志：`work/logs/r9_release_map5_prebamboo.log`、`work/logs/r9_release_map5_flow.log`。

---

## 2. 原始 1024×576 视野（场景严重不符）

**根因**：r8 用 32px 图块 + 480×272 原生像素，实际视野只有 15×8.5 tile；原版是 1024×576 / 48px = 21.33×12 tile。两边的「画面装进多少场景」确实不同，地图缩到 2/3 却只保留了 2/3 的视野。

**实现**：

- `src/mapscene.c`：`VIEW_W=683`、`VIEW_H=384`（= 原版 1024×576 按 2/3 换算，32px 图块下 21.33×12 tile）；`WORLD_SX=480/683`、`WORLD_SY=272/384`（约 0.703/0.708）。相机初始化/跟随/夹紧、视差剔除、图块范围、角色剔除全部改用 `VIEW_*`；小地图（宽/高小于视野）仍居中。
- `src/gfx.h` / `src/gfx.c`：新增 `gfx_world_begin(sx,sy)` / `gfx_world_end()`。仅世界层（视差→下层图块→角色→上层图块）在 `quad_v()` 中按系数缩放；UV 不变。UI/立绘/名字框/消息/HUD 在 `gfx_world_end()` 之后按原生 480×272 绘制，字号、行距、HUD 位置都不受影响。
- 世界层从 NEAREST 改为 LINEAR（0.703 缩小时避免丢像素/锯齿）；UI 仍为 LINEAR。地图图块仍用精确 32px 四边形与完整 cell UV，没有 r7 之前的 33px 重叠。
- map4（初期設定纯黑）分支未改。

**验证**：对照图见 `docs/compare/r9_map3_teacher_original_vs_psp.png`——黑板、绿色茶柱老师+白狐、四排课桌、挂钟、鞋柜/花盆均与原版同框；r9 下地图 1/2/3/5/7/16/18 的画面见 `work/r9_release_map1.png`、`work/r9_release_map2_6pieces.png`、`work/r9_release_map3_teacher.png`、`work/r9_final_map7_parallax.png`、`work/r9_final_map16_parallax.png`、`work/r9_final_map18_parallax.png`。代价是世界层略柔（0.703 缩放+LINEAR）；UI/字体保持像素级清晰。

---

## 3. 512×128 视差切片 + 动态 ImgEnt（保住 1.5MB VRAM 预算）

**为什么需要**：视野从 21×12 tile 之后，一帧可与 3 列 × 2 行 = 6 块老的 512×512 T8 视差相交（6×258KB≈1.5MB），再加上 `system_Window`/`IconSet`/pictures，1.5MB 纹理 VRAM 装不下，实测 map2 (21,10) 出现 2 次 `tex vram full`（`!torii_4/5` 回退主 RAM，真机会变成 `sceGuSync` 慢帧/掉帧）。

**实现**：

- 新增 `tools/rechunk_parallax_t8.py`（`--check` 干跑 / `--apply`）：把 r8 的 333 块 512×512 T8 视差每块纵向切成 4 条 512×128；新物理文件名 `_<8位FNV1a>_<s>.tex`（UMD 安全 ≤30B）；新 `imgidx.bin` 的 `pr0` 改为 128px 行号，`pc0` 仍为 512px 列号，其余字段不变。59 个视差条目共 333→**1122** 片；最大 `!hyoui2` 120 片、`!TOUGE1` 102 片。
- 备份：`work/tex_parallax_rechunk_orig_20261230/`（333 个旧 T8 + 旧 imgidx）。旧 512 视差原件（r8 T8 之前）仍在 `work/tex_parallax_t8_orig_20261230/`。
- `src/gfx.h` / `src/gfx.c`：`ImgEnt` 由固定 `pieces[32]/pc0[32]/pr0[32]` 改为动态分配（`char **pieces; u16 *pc0,*pr0`，按 `npieces` 分配），支持 120 片；`imgidx` 数据从 70,426 字节变为 **83,756 字节**（1143 条）。
- `src/mapscene.c`：视差 `py0 = pr0[k] * 128`。渲染仍只对与镜头相交的切片取纹理（LRU 自动管理）。
- 效果：同样 3×2 区域改由 3 列 × 4 行 = 12 条 512×128（每条 64KB+1KB palettes≈65KB）覆盖，约 0.8MB，能全部驻留 VRAM。map2/map3/map16/map18 实测各 15 条、map7 10 条，**0 次 `tex vram full`，0 次 `tex_load missing`，0 FATAL**。
- 数据文件总数：5297 → **6087**（-333 旧 T8 +1122 新切片 +1 mapimg.bin；`imgidx.bin` 替换不计入数量差）。r8 的 T8 转换器 `convert_parallax_t8.py` 仍在，管线顺序为先 T8 后切片。

---

## 4. 关于「对话正文缺字」的排查（截图伪影，不是游戏回归）

r9 原型阶段曾观察到开场「狐白」对白只显示到「…可恶的阴阳」、map5 竹筒对白正文空白。排查结论：**是截图工具在帧中途暂停导致的伪影**，游戏内文本完整。

- `work/font_exp/dbg_shot_render.mjs` 原用 `cpu.runUntilTime relativeUs=1000` 后立刻读 `gpu.buffer.renderColor`；r9 世界层（21×12 tile、更多四边形/切片）使一帧的绘制阶段变长，+1ms 常落在正文绘制中途，于是画面看起来「只打到一半」且缺选项框。
- 证据：
  - 同一等待画面在不同暂停偏移（2/4/6/8/10/12/14/16ms）下得到完全相同的完整帧（正文和「打开/取消」都在）；`+8ms` 多次得到完整帧（`work/sweep_8000.png`、`work/front_flip_*.png` 等）。
  - 日志：`msg_show nlines=1 ...`、`msg_ready reveal=19/19 wait_input=1 nlines=1`，`MSGDBG` 曾证实 19 个字全部送入 `font_draw`、名称与正文同一路径。
  - r8 基线（r8 EBOOT + 旧 imgidx）首段对白完整（`work/r8_baseline_firstspeaker.png`）；用 `+8ms` 重抓 r9 发布版，首段「哈啊。那个可恶的阴阳师… / 竟然把我关到这种破地方那么多年」完整（`work/r9_release_newgame_speaker.png`）。
  - `gpu.buffer.screenshot` 输出上下翻转且会返回旧帧（`work/front_flip_1.png` 反翻转后仍是打字中状态），不作为验收依据。
- 因此没有修改 `src/message.c` / `src/font.c`（二者与 r8 相同，SHA-256 与仓库一致）。验收截图改为：事件触发后**等 `msg_ready` 或更长的等待**，再用 `renderColor` 捕获（默认偏移 +8ms）。

---

## 5. 验证与性能

**构建**：`build.sh --clean`（GCC 15.2.0）**0 warning / 0 error**，日志 `work/build_r9.log`。
- `build/bin/EBOOT.PBP` 1,010,194 字节，SHA-256 `8DCC6B69CE5B2A7E613074A8A72B60142DA7655260BBD427BD2632466374B576`
- `build/bin/okitsune.prx` 721,622 字节，SHA-256 `9F00C8E8171C385B134E6C6DD886862975A16DCF2715AF7408AE5B2929082DE8`
- r8 最终二进制备份在 `work/r8_final_bin/`（EBOOT `3CE2…EFAC`、PRX `AA33…9020`）。

**PPSSPP（OpenGL，隔离 memstick，发布 EBOOT）抽测**：

| 场景 | 结果 |
|---|---|
| map3 (28,6) 茶柱塾 | 绿色茶柱老师、无黄猫/被褥；frame 300 fps=57，draw≈1.03ms |
| map5 竹筒前置 | 无三恶灵；frame 300 fps=57；事件 37 对话→选项→打开后三恶灵出现 |
| map5 竹筒流程 | frame 300 fps=57；事件 37 对白/立绘/选项重绘期间 frame 600=51、frame 900=56fps（发布版 `r9_release_map5_flow.log`）；空闲态原型日志 `r9_map5_bamboo_choice.log` 为 frame 600/900 fps=59 |
| map1 官方档 (27,20) | `r9_release_map1.png`；frame 300 fps=57；HUD/地图名原生位置正常 |
| 新游戏开场 | 旁白 + 首段「狐白」对白完整，`r9_release_newgame_speaker.png`；`r9_release_newgame.log` |
| map2 (21,10) 6 片视差 | 15 条切片全部 VRAM；frame 300 54fps（加载/预热），**frame 600/900/1200 fps=59**，draw≈0.65ms、end≈15.66ms；0 vram full/missing/FATAL |
| map3 (21,10) 6 片 | 15 条切片；frame 300 fps=54（预热），0 错误 |
| map16 (21,10) 6 片 | 15 条切片；frame 600 fps=59（upd≈2.75ms, draw≈2.03ms, end≈11.89ms）；0 错误 |
| map18 (21,10) 6 片（!hyoui2，120 片条目） | 15 条可见切片；frame 900 fps=59；0 错误（详见已知问题：既有 EV215 并行事件循环） |
| map7 (10,10) 4 片 | 10 条切片；frame 300 fps=57、frame 600 fps=59（发布版 `r9_release_map7.log`）；0 错误 |
| ISO `disc0:` 直启（干净 memstick） | `data path: disc0:/PSP_GAME/USRDIR/data/`，`imgidx size=83756 count=1143`，`map_load 4→1`，开场对白完整；0 `rd_file fail`/`tex_load missing`/FATAL；`work/r9_release_disc0_opening.png`、`work/logs/r9_release_disc0.log` |

与 r8 稳态（57–59fps）相比无回退；六片视差场景在 PPSSPP 加载后回到 59fps。注意：r9 的「稳态」是在地图加载约 5–7 秒后（frame≥600）；frame 300 的 54fps 是加载/预热期。真机帧率/内存仍需用户实测；r9 未修改 r8 的 VRAM 基址/T8/字体预算逻辑。

> 证据来源：map2 稳态（`r9_release_map2_6pieces.log`）、map7（`r9_release_map7.log`）、map1/map3/map5/新游戏/ISO 直启均为发布 EBOOT；map16/map18 及 map2 的切片计数来自同一源码的 `build_lead` clean 构建（`r9_final_map16_parallax.log`、`r9_final_map18_parallax.log`）。

**菜单/物品界面**：物品界面在 r8 已验收；r9 只在 map1 打开过一次（`work/r9_final_menu.png`，当时捕获的构建仍带临时日志，但界面布局正常），世界缩放不参与菜单绘制，`itemui.c`/`menu.c` 未改。r9 未重跑完整物品/存档点流程。

---

## 6. 已知问题 / 未做

- **map18 EV215 并行事件循环**：`Map018` 事件 215（`EV215`）的 page0 用脚本条件 `$gameSelfSwitches.value([18,131,"A"])` 判断；当前解释器的 `script_try()` 不支持读取 `$gameSelfSwitches.value()`，条件恒为假，其 `Control Self Switch A` 永远不执行，page1 永不激活，于是该并行事件每帧重跑。这是 **r8 之前就存在** 的解释器限制（`interp.c` 未被 r9 修改）；PPSSPP 下 fps 仍为 59（update 较重约 12.8ms）。不阻塞输入（trigger 4 在引擎中按 nonblocking 处理），但会占用真机 CPU；如需彻底修复，应补全 `script_try()` 的 self-switch/switch 条件读取并回归所有脚本事件。本轮未改，避免扩大 r9 范围。
- **未做真机复测**：r9 的世界缩放使每帧四边形/视差切片增多，真机 GE 负载可能不同于 r8；虽然 VRAM 切片方案已把视差压到约 0.8MB、PPSSPP 稳态 59fps，仍需真机 `boot.log` 确认帧率与 `tex vram full`/OOM 是否消失。
- **世界层略柔**：为保证 0.703 缩放下的采样连续，地图/角色/视差世界层用 LINEAR；若更在意图块锐度，可改回 NEAREST 但会出现丢像素/锯齿，本轮选择线性。
- **原版逐场景对拍仅覆盖重点**：map3 老师场景已对照原版；其余以画面/日志抽测为主，未做全地图逐像素/逐事件对拍；map5 三恶灵仅验证了「前置隐藏 + 打开后出现」。
- **disc0 仅验证到开场**：ISO 直启验证了标题→新游戏→开场对白；未在 disc0 下重跑物品界面/存档点。ms0 路径下这些沿用 r8 验收。
- **测试工具伪影**：见第 4 节；验收时请用「等 `msg_ready` + renderColor +8ms」，不要以 +1ms 的半帧截图判定缺字。
- **既有 `tools/validate_data.py` 与当前 `db.bin` 布局不一致**：`check_db()` 的物品段在 r9 之前就已按旧布局解析，运行会在 `struct.error` 处中止（r9 未改 `db.bin` 或该工具）。r9 的发布校验改用 SHA-256 清单、两个 ZIP 的 `testzip()`、UMDGen info/verify、完整构建日志与运行日志（`msg_ready`/帧统计/无 missing/FATAL）。

---

## 7. 数据管线（r9 更新顺序）

在 r8 流程（sanitize → 4444 → UI → **convert_parallax_t8.py** → build_font → keyguide）之后增加：

```bash
# 事件页 image.direction / pattern → data/mapimg.bin（OKMI v1）
python tools/compile_map_images.py
# r8 T8 视差 → 512x128 切片（需要先跑 convert_parallax_t8.py；--check 干跑，--apply 写入）
python tools/rechunk_parallax_t8.py --check
python tools/rechunk_parallax_t8.py --apply
```

- `compile_map_images.py` 读取 `paths.WWW/data/MapNNN.json`（可用 `OKITSUNE_WWW_DIR` 覆盖），输出 `data/mapimg.bin`；独立于 T8/切片步骤，可随时重跑。
- `rechunk_parallax_t8.py` 读取/重写 `data/imgidx.bin`，备份旧文件到 `work/tex_parallax_rechunk_orig_20261230/`；**必须在 `convert_parallax_t8.py` 之后**，否则新切片仍可能是 4444/8888、无法装入 VRAM 预算。
- 当前数据：`imgidx.bin` 83,756 B（1143 条）；`mapimg.bin` 19,876 B；视差 59 条目 / 1122 片；总文件 **6087**；`font.bin` 未变（`73BB5F33…A34F`）。

---

## 8. 发布物（r9）

- ISO `dist/OKITSUNE_TALE_PSP.iso`：1,714,585,600 字节，SHA-256 `5346C5D22D1B8F573B692A9427F0592BE6437F9787A01D8664FEE94CE4BBFEEC`。UMDGen info/verify：6092 files / 14 folders，Bootable Yes，build 2026-12-30 22:06:28（`work/umdgen_r9.log`）。
- `dist/OKITSUNE_PSP_MEMSTICK_20261230_r9.zip`：802,267,510 字节，SHA-256 `55C74859E2DB383CC35A3187CD51B7037E2FDAE24628A15D54064657F480A897`（6089 项：EBOOT.PBP + save/save00.bin + 6087 个 data 文件）。
- `dist/OKITSUNE_PSP_ISO_20261230_r9.zip`：804,315,677 字节，SHA-256 `D6888B036E8634F24F9270AC8EA365720F337BAC48C83EB285A3FCCC0F25DEBE`。
- r8 的 MEMSTICK/ISO ZIP 已移入 `dist/old/`；官方进度档 `dist/progress_20261229/save00.bin` 未改（`ED9B…73B1`）。
- 本机同步状态见 `dist/PSP_INSTALL_GUIDE.md` 与 `docs/STATUS.md` 的 r9 段（E:\模拟器、F:\iso；保留 E 盘存档）。
