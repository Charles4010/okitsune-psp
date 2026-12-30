# r8：真机性能与 OOM 修复（2026-12-30）

本轮完全基于用户提供的 **r7 实机 `boot.log`**（`F:\PSP\GAME\OKITSUNE\boot.log`，114,212 B / 2,800 行，20:21:48），目标是把地图 1/2/3/5/7 的帧率从 14–24fps 拉回 60fps 水平，并消除 map3 的 `FATAL: out of memory`。以下均为 PPSSPP 回归，**真机复测仍待用户完成**。

## 1. 实机日志结论

- 日志共 49 条 `frame`、40 条 `SLOW`、1 条 `FATAL`。
- 结束时正在进入 map3：
  - `map_load 3` 后读 `parallaxes_!teragoya_1/2/4/5`；`!teragaya_1/2` 因 `tex vram full` 留在主 RAM。
  - `MEM after transfer init arena=20120064 used=14290120 free=5829944`，加载 teragoya 后 used≈14,814,488、free≈5,305,576。
  - `tex_load start atlas_m003_0.tex` → `BIG malloc 1049692` → **`FATAL: out of memory (1049692 bytes)`**。
- VRAM 回退（`tex vram full, ... stays in RAM`）共 **12 处**：

| 地图 | 回退贴图 |
|---|---|
| map5 | `parallaxes_!honden_0`（512×512 4444）、`pictures_name`、`pictures_ul` |
| map7 | `parallaxes_!dennenn_0` |
| map2 | `parallaxes_!torii_1/2/4/5/0` |
| map3 | `parallaxes_!teragaya_1/2` |
| map1 | `system_IconSet` |

- 回退后的真机 GE 等待（全屏贴图从主 RAM 采样）：
  - map5 `frame 2400`: `fps=16 upd=5205 draw=8983 end=47391`；同一时刻 `stats ... sync=43526 vbl=3833`，即约 **43.5ms 是 GE 同步等待**。
  - map1 `frame 13500`: `fps=15 upd=5702 draw=10198 end=47262`；`stats ... sync=36304 vbl=10926`。
  - map2 `frame 14400`: `fps=22 upd=7792 draw=3414 end=32631`；`stats ... sync=32108 vbl=3898`。
- 另外 r7 在地图/对话阶段仍加载了旧 16px 字库页（日志出现 `font1..9`，地图阶段约 8–10 页×256KB），与 r7 新增的 9 页 `font13_*`（2.36MB）叠加。地图阶段唯一仍走旧字库的可见文字是**说话人名字**（`message.c` 的 0.625×10px 路径）。

## 2. 根因

1. **纹理 VRAM 预算太小**：r7 布局 fb0=0x00000000、fb1=0x00044000、depth=0x00088000，纹理从 `0x040CC000` 起，约 1.2MB。该引擎是纯 2D，深度测试从未启用，depth 区实际闲置。地图 2/3/5/7 同时可见 2–4 块 512×512 视差，加上 `pictures_*`、Window、IconSet 等，1.2MB 不足，导致整屏视差/图片回退主 RAM，GE 采样极慢。
2. **视差格式不统一**：r7 只有 !torii/!zyuku/!TOUGE1 等部分视差为 T8；!honden、!dennenn、!teragaya 等仍是 4444，512×512 一块 512KB。地图 2/3/5 的大块视差在 1.2MB 内无法全部放下。
3. **双字库叠加**：地图/对话阶段为了说话人名字仍加载旧 16px 字库，额外占用约 2MB 主 RAM；map3 在 teragoya 与 atlas 之间只剩 5.3MB 碎片空间，最终 `atlas_m003_0` 的 1.05MB 分配失败。

## 3. 代码与数据改动

- `src/gfx.c`
  - `VRAM_TEX_BASE`：`0x040CC000` → `0x04088000`，复用未使用的 depth 区；纹理 VRAM 域变为 `0x04088000..0x04200000`，约 **1.5MB**（1,540,096 B）。`sceGuDepthBuffer((void *)0x00088000, ...)` 保留仅为满足 GU 初始化，引擎没有深度测试/深度写入。
- `tools/convert_parallax_t8.py`（新增）
  - 扫描 `imgidx.bin` 中所有 `parallaxes/` 条目，定位经 UMD 安全短名改名后的物理文件；把 fmt=1 RGBA4444 / fmt=2 RGBA8888 转 fmt=0 T8（512×512：512KB→256KB）。
  - 调色板 alpha 取映射到该调色板项的全部像素均值（旧 `convert_tex.quantize_t8` 的 64×64 采样对云雾/光效太粗）。
  - 实际转换 **290 块**：105,979,832 → 53,142,456 字节（节省 52,837,376 B）。其余 43 块原本已是 T8。当前 `imgidx` 的 **333 块视差全部为 fmt=0**，合计 61,985,900 字节；原件备份在 `work/tex_parallax_t8_orig_20261230/`。
- `src/message.c`
  - 说话人名字：`ns` 由 `fbits(0x3F200000u)`（10px）改为 `FONT_SCALE`（13.125px 原生字模），`ny` 由 `win_y - 18` 改为 `win_y - 20`。截图确认名字完整落在名字框内。
  - 副作用（正向）：地图/对话阶段不再触发旧 `font0..9` 加载；r8 全部测试日志 `legacy font pages = 0`。
- `tools/tex2png.py`
  - 修正 fmt=0 T8 的调色板/像素偏移（+28 / +1052），并补上 fmt=1 RGBA4444 解码；此前工具会把 T8 解成错位颜色，仅影响离线预览，不影响游戏。
- 未改 `data/font/font.bin`（SHA-256 `73BB5F33…A34F`，72,588B，9 页 font13 + 旧字库表），r7 的字体/物品 UI/存档逻辑保持不变。

## 4. PPSSPP 回归

环境：PPSSPP v2.0 OpenGL、隔离 memstick `work/test_ms0_2`、EBOOT = 最终 r8 构建；除特别说明外使用官方进度档 `dist/progress_20261229/save00.bin`（`ED9B…`）。坐标由 `devjump.txt` 指定（测试后已删除）。

### 4.1 截图方法说明（重要）

本轮发现 PPSSPP 的 `gpu.buffer.screenshot`（最终输出帧缓冲）会在部分时刻返回全黑（地图统计仍为正常的 32 flushes / 1513 verts；游戏 fps 仍 59）。这不是游戏黑屏。改用调试器 `gpu.buffer.renderColor` 直接读取真实 GPU 渲染缓冲后，同一状态得到完整画面；例如 `work/r8_renderbuf_now.png` 与早先可见帧逐像素一致（同为 27,877 色）。r7 记录里“`dbg_shot.mjs` 始终可靠”的说法应视为历史信息；**r8 起以 `work/font_exp/dbg_shot_render.mjs` 为准**。全黑抽帧只保留 `r8_renderbuf_now.png` 作对照，不用于验收。

### 4.2 VRAM / 字体 / 内存与帧日志

以下均为最终构建的 PPSSPP 日志（`work/logs/r8_*.log`）。`VRAM回退` 指 `tex vram full` 次数；`旧字库` 指 `tex_load start font0..9` 的不同页数；`内存峰值` 为日志中 `arena=` / `used=` 最大值。

| 场景（起点） | VRAM 回退 | 旧字库 | 视差在 VRAM | 内存峰值 arena / used | PPSSPP 帧日志 |
|---|---:|---:|---:|---|---|
| map1 官方继续（26,25） | 0 | 0 | — | 12,231,168 / 12,071,336 | 57fps, end≈15.7ms |
| map2（9,12，4 块视差） | 0 | 0 | 4 | 11,747,840 / 11,460,264 | 57fps, end≈15.8ms |
| map3（27,5，原 OOM 图） | 0 | 0 | 2 | 10,985,984 / 10,850,264 | 57fps, end≈15.8ms；**无 FATAL** |
| map5（10,11） | 0 | 0 | 2 | 12,055,040 / 11,739,912 | 56–59fps, end 14.0–15.2ms |
| map7（9,12，4 块） | 0 | 0 | 4 | 11,489,792 / 11,061,944 | 57fps, end≈15.1ms |
| map13（9,12，4 块） | 0 | 0 | 4 | 10,723,840 / 10,439,400 | 57fps, end≈15.8ms |
| map16（9,12，30 块中 4 块） | 0 | 0 | 4 | 14,303,744 / 13,760,680 | 仅 frame1；devjump 下既有 autorun 事件循环，未见稳态日志 |
| map14（9,12，4 块） | 0 | 0 | 4 | 11,051,520 / 10,904,744 | 仅 frame1/4；湯気等 autorun 循环刷日志 |
| map18（9,12，4 块） | 0 | 0 | 4 | 14,094,848 / 13,582,968 | 仅 frame1；event215 反复触发（devjump 缺剧情开关） |
| map31（9,12，4 块） | 0 | 0 | 4 | 13,144,576 / 12,829,688 | 仅 frame1；event 40/114/116/118 反复触发 |
| 新游戏开场（标题→开始→map4→map1） | 0 | 0 | — | 14,787,072 / 14,047,976 | 稳态 54–59fps；9 页 font13 全载，无旧字库 |
| 官方档物品界面（START→重要物品） | 0 | 0 | — | 13,263,360 / 13,203,752 | 57fps；`system_IconSet` 进 VRAM（0x4113040，262144B） |
| 神社存档点（26,25 朝上 → ○ → 保存） | 0 | 0 | — | 13,234,688 / 13,143,144 | 选单/保存成功正常；测试档 `save00.bin` 哈希由 `ED9B…` 变为 `B9BF…` |

说明：
- `map16/map14/map18/map31` 的 `frame` 日志缺失是 **事件循环** 所致（尤其 map18/31 的 event215 等依赖未满足的剧情开关，只在 devjump 跳关时每帧重触发），**本轮未改事件解释器**；这些地图的 VRAM/字体/内存指标仍全部正常，且 `map16` 画面正常（`work/r8_map16.png`）。实机正常剧情流程下的帧率需用户复测。
- 关键截图为真实渲染缓冲：map3 `work/r8_map3_final.png`；map1 `work/r8_map1_render.png`；map2 `work/r8_map2_render.png`；map5 `work/r8_map5_t8.png`；map7 `work/r8_map7.png`；map13 `work/r8_map13_render.png`；map16 `work/r8_map16.png`；map14/18/31 `work/r8_map14.png` / `r8_map18.png` / `r8_map31.png`。
- 新游戏开场说话人截图 `work/r8_newgame_4.png`（「狐白」13.125px 名字框，无溢出）；物品界面 `work/r8_itemui_official_keytab.png`；存档选单 `work/r8_savepoint_choice2.png`、保存成功 `work/r8_savepoint_success2.png`。

### 4.3 功能回归

- **新游戏**：标题 → 开始游戏 → map4 → map1 开场；`狐白` 说话人名字用新原生字模正常显示；日志 9 页 `font13_*`、0 旧字库、0 回退、0 FATAL。
- **官方进度档**：标题 → 继续 → map1（5 心/147 钱）；物品界面正常，切「重要物品」显示「迷之纸片」与图标，`system_IconSet` 成功进 VRAM 且无回退；START 不再出现 XMB。
- **神社存档点**：map1 (26,25) 朝上按 ○ 触发 ev62/CE132 → 选单 → ○ 保存 → 显示「保存成功了」→ 本地 `save00.bin` 更新。`dist/progress_20261229/save00.bin` 未改。
- **截图假象排除**：输出帧缓冲偶发全黑；`gpu.buffer.renderColor` 显示真实画面；用 `cpu.status`/帧统计交叉确认游戏仍在 59fps 运行。

## 5. 构建与发布物

- 构建：`build.sh --clean`（GCC 15.2.0）**0 warning / 0 error**（`work/build_r8.log`）；EBOOT/PRX 来自 `build/bin/`。
- 数据：5297 文件；`imgidx` 视差 333/333 为 T8；`font.bin` 与 r7 相同（`73BB5F33…A34F`）。
- 产物（大小与 SHA-256）：

| 文件 | 字节数 | SHA-256 |
|---|---:|---|
| `build/bin/EBOOT.PBP` | 1,009,034 | `3CE2E4F609E222F5F45A132D857BDAE717617DF46E3978D57544384D80E5EFAC` |
| `build/bin/okitsune.prx` | 720,462 | `AA336D9B0C04C0296A8F7FC4034A86E8FFF88E49535F2BFFD6DA6F188FFA9020` |
| `dist/OKITSUNE_TALE_PSP.iso` | 1,688,731,648 | `61003AEAD2060C8170C3BB1FF9D552A00D22293FE88C991A7D4D571E16502CC7` |
| `dist/OKITSUNE_PSP_MEMSTICK_20261230_r8perf.zip` | 801,757,856 | `F0CAEDD96CC16915B37C07AA49E8BB22C64346F90EC89BEC6D92C0C00A0969E7` |
| `dist/OKITSUNE_PSP_ISO_20261230_r8perf.zip` | 803,619,795 | `ABA5221BED9CBB0476D152180C41587C2B93B94AD1A21CE2BAFE7E1A5CF00756` |

- ISO staging：`SYSDIR/EBOOT.BIN` = r8 PRX（`AA336D9B…`）；`USRDIR/data` 与 `psp/data` 镜像（5297 文件）。UMDGenCLI info 见 `work/umdgen_r8.log`。
- 本机同步：`E:\模拟器\PSP`（EBOOT/data/ISO）已更新并核对哈希，E 盘官方存档保持 `ED9B…` 未改；`F:\iso\OKITSUNE_TALE_PSP.iso` 已覆盖 r8 并回读 SHA-256 `61003AEA…2CC7` 一致。`F:\PSP\GAME\OKITSUNE` 当前只有 `boot.log`（20:21:48 实机日志原件），没有 `save` 目录和旧日志；本轮未改动该目录。F: 卷仍为 Warning / Full Repair Needed，未格式化。
- r7 的 MEMSTICK/ISO ZIP 已移入 `dist/old/`；r7 ISO 内容已包含在 r7 ISO ZIP 中，canonical ISO 已被 r8 覆盖。

## 6. 回归边界与下一步

1. **真机待测**：本轮所有性能与画面证据来自 PPSSPP；r8 的预期收益（VRAM 回退归零、sync 从 40ms 级降到正常）必须在真实 PSP 上复测。请重点看 map1/2/3/5/7 的 `frame`/`SLOW` 行。
2. **后期地图 autorun 循环**：map14/18/31 的既有事件循环不是本次日志中的问题，本轮未改；若真机到达这些地图后掉帧，应另开一轮事件解释器/剧情开关排查。
3. **未改项**：标题/菜单的 512×512 RGBA8888 主内存大图仍可能使 P1-3 的主菜单加载偏慢；战斗仍用旧 16px 字库（地图阶段不再加载）；物品效果 CE44 未执行；□ 场攻未移植。真实 PSP 上若仍有个别全屏图片回退，可继续观察 `boot.log` 的 `tex vram full`。
4. `devjump.txt` 仅用于测试，已从 `test_ms0_2` 删除；`work/test_ms0_nosave` 也包含测试用 EBOOT。
