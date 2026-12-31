# r10 实体机运行记录分析（2026-12-31）

> 运行环境：**实体 PSP**（记忆棒在 PC 上挂载为 `G:`，即原 `F:` 盘；同一张 SONY "PSP" MS 记忆棒）。
> 启动方式：**ms0 文件夹安装**（`ms0:/PSP/GAME/OKITSUNE/`：r10 `EBOOT.PBP` 1,030,714B / `4BCC8B99…D546` + r10 `data/` 6111 文件 + 同步的官方进度档）。
> 日志：`<记忆棒>\PSP\GAME\OKITSUNE\boot.log`，**340,391 字节 / 8,566 行**，最后写入 **2026-12-31 12:45:40**；快照保存在作者本机 `psp/work/logs/boot_real_r10_20261231_1245.log`（SHA-256 前缀 `c5d1b125efafc94f`）。旧 r7 实机日志原件另存为 `boot_before_r10.log`（114,212B）。

## 1. 日志结构

- **前 2,800 行是旧 r7 ISO 日志残留**（`data path: disc0:/PSP_GAME/USRDIR/data/`、`imgidx size=70426`，其中含 r7 时代的 `FATAL: out of memory (1049692 bytes)`）——**不是 r10 的输出**，不要与本轮混淆。
- 之后有 **6 段 `=== boot ===`**，全部是 r10（`data path: ms0:/PSP/GAME/OKITSUNE/data/`、`imgidx size=87043 count=1143`）：
  - **2 段长会话**：3,500 行与 1,864 行；
  - **4 段短启动**（83/147/83/83 行）：到达 splash（其中一段到标题，`title loop 300 fps=17`）后以按键结束，未进入地图；无 FATAL/OOM。

## 2. r10 真机实际做了什么

| 会话 | 内容 | 结果 |
| --- | --- | --- |
| 长会话 1（3,500 行） | 新游戏（map4 开场）→ map1 → map5 → map7（短暂路过）→ map5 → map1 → **map2**；在 map2 (26,7) 朝上存档点**保存** | 正常进入地图、切换、存档；无 FATAL / OOM / `tex_load missing` / `rd_file fail` |
| 长会话 2（1,864 行） | 标题 → `title continue: local save00 loaded`（读回实体机刚写的存档）→ map2 → map3 → map2 | 读档成功、地图切换正常；无 FATAL / OOM / missing |
| 4 段短启动 | splash / 标题（`title loop 300 fps=17`）后按键结束 | 无错误；未进地图 |

r10 新模块在真机日志中的证据：

- `imgidx size=87043 count=1143`（r10 数据；含 `$ta` 12 片 / `YUGE` 96 片）、`target: map 1 flags=1`、`target: map 5 flags=1` 等（`data/target.bin` 被读取）；
- `anim: loaded 152 animations (2896 frames, 7011 cells, 91904 bytes)`，并实际播放 `anim: play id=137 cid=0 frames=14 dur=57 pos=2`（137 =「雷/全体2」，Thunder3 sheet，14 帧）→ `data/anim.bin` 与 `anim.c` 在真机可用；
- `newgame p0 actor=1 class=1 lvl=1 maxhp=5 hp=5`；标题「继续游戏」直读本地档。

## 3. 真机存档（v3）验证

`<记忆棒>\PSP\GAME\OKITSUNE\save\SAVE00.BIN`：**7,684 字节**，magic `OSAK`，**ver 3**，玩家 `(map 2, x 26, y 7, dir 8)`——正对应 Map2 存档点 (26,7) 朝上。

- 大小拆分：固定头 4,350B + 自开关块 `2 + 2×1,602 = 3,206B`（本会话涉及 2 张有自开关的地图）+ v3 `param_plus` 128B = **7,684B**。模拟器验证档 12,490B 是因为当时有 5 张自开关地图，格式一致。
- 结论：**存档点保存、v3 写档（含 paramPlus）、标题继续读回在实体机上均成功**；`save/save00.bin` 在记忆棒的 FAT 上显示为 `SAVE00.BIN`。

## 4. 实机性能（问题仍在）

真机日志的 `frame`/`stats`（`end` 为每帧总耗时 µs，`sync` 为 GPU 同步耗时 µs）：

| 地图 | 帧率 | 备注 |
| --- | --- | --- |
| 标题画面 | **17 fps**（`title loop 300 fps=17`） | 与 issue #4 一致 |
| map1 | 起步 30–37 → 后续 **11–17 fps** | `end` 30–62ms、`sync` 32–51ms |
| map5 | **13–19 fps**（偶发 18–59） | 竹筒/恶灵等画面 |
| map2 | **11–17 fps**（读档后 22 → 11） | `end` 30–82ms |
| map3 | **15–26 fps** | — |

同时出现大量 **`tex vram full, pictures_*.tex stays in RAM`**：

- 长会话 1：**52 次**；长会话 2：**30 次**。
- 回退主内存的贴图主要包括 `pictures_A4/A6/A8/A9/A10/A11/A12/A14/A15/A16/A18/A19/A2/A3/A5`、`pictures_G1/G2/G4/G6`、`pictures_E1/E2/E4/E5/E7/E8`、`pictures_ul`、`pictures_name`、`pictures_T1/T2/T7`、`pictures_0`、`pictures_save3`、`system_IconSet`，以及部分视差切片（如 `_d5984d43_3`、`_773d744b_0` 等）。
- 与 r7 实机日志同类：全屏 4444/RGBA 大图被挤回主 RAM 后，真机从主内存采样导致 `sceGuSync` 每帧 30–51ms → 帧率只有 11–19fps。r8 的「VRAM 扩到 1.5MB + 视差 T8 + 地图阶段去旧字库」**没有完全解决真机的 VRAM 满载**：r9/r10 又增加了视野/视差切片、`anim.bin`、`$ta`/`YUGE` 等按需贴图与更多 UI 图片，当前 VRAM 预算对 512×256/512×512 的 `pictures_*` 4444 贴图仍不够。

（旧 r7 段里的 `FATAL: out of memory (1049692 bytes)` 是 r7 的 map3 问题；r10 的 6 段日志里 **0 次 FATAL、0 次 OOM、0 次 `tex_load missing` / `rd_file fail`**。）

## 5. 真机尚未覆盖的 r10 内容

- **map16 教学战**：受伤扣心（4 红 1 灰）、□ 攻击 4 只金モニニ、SW76→茶柱对白、全灭→CE14、最大体力 +1 事件；
- **map7 火事**：Show Animation 136「家燃える」+ 屏幕色调 223（日志未出现 `animations_Fire_0` / `anim: play id=136`）；
- **map7 田地 `$ta`**：本次长会话只是**短暂路过 map7**（`map_load 7` 后只有视差/图集加载，未出现 `characters_$ta_c*` 加载），未能验证 288×224 稻田在真机上的渲染；
- `YUGE` 蒸汽（map14）、存档点选单在真机的完整 UI 流程等。

这些在 PPSSPP 上均已验证（见 `r10_field_combat_anims_20261231.md`），但**真机表现仍需跑一遍**。

## 6. 结论与下一步

1. **r10 在实体机上可运行**：ms0 文件夹安装启动成功；新游戏、标题继续、地图切换、地图内保存点写档（v3）、读档、动画表（152 个动画）与目标表均正常；无内存/文件错误；存档写入 `<记忆棒>\PSP\GAME\OKITSUNE\save\SAVE00.BIN`（7,684B，OSAK v3）。
2. **实机帧率仍不满意（11–19fps，标题 17fps）**：根因仍是 `tex vram full` → 大图回退主 RAM（`sync` 30–51ms）。这是接下来最优先的优化方向：
   - 统计所有进 VRAM 的 `pictures_*`/`system_*` 尺寸与生命周期，把 UI 大图（512×256/512×512，4444 各 256KB）转 T8 或缩小/合并；
   - 只在当前画面需要时保留 UI 图片，进入地图常规画面后释放不用的 VRAM 贴图；
   - 标题/菜单的 512×512 RGBA8888 主内存大图（`BIG malloc 1049692`）考虑预载/转 4444/T8，改善标题 17fps（issue #4）；
   - 以真机 `boot.log` 的 `tex vram full` 计数、`frame fps`、`end`/`sync` 作为验收指标回归。
3. **建议在真机补测**：map16 教学战（受伤/击败/全灭）、map7 火事（switch 28）、map7 稻田（走到田地附近）、map14 蒸汽，并把新的 `boot.log` 留档。
