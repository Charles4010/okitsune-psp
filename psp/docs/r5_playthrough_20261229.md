# 2026-12-29 r5：把今天的原版进度制作进 PSP 版本

> 用户今天（2026-12-29）的原版游玩暂停，要求把今天玩到的进度内容制作到 PSP 版本中。本轮没有继续游玩原版；原版窗口仍停在伊弉荷神社存档点。

## 1. 今日原版进度（已暂停）

### 1.1 最终状态

- 位置：`map1 伊弉荷神社 (26,25)`，朝向 `dir=6`（右），已在神社存档点（`Map001 ev62 @26,24` → `CE132`）保存。
- 生命 5/5，**147 钱**，`steps=2756`，`playtime=34569` 秒。
- 道具：`item13 愿缝衣姑娘平安无事 ×1`、`item34 迷之纸片 ×1`。
- 队伍：仅 `actor1 コハク Lv1 HP5/5 MP90/90`。
- 开关（39 个）：`1,2,4,16,20,21,24,35,38,52,53,65,66,67,69,70,71,74,75,76,77,78,80,81,274,275,276,284,291,292,304,340,349,362,364,388,389,390,391`。
- 变量：`1=1,2=1,3=5,9=83,10=11,13=2,20=4,21=26,22=25,25=6,38=4,39=2,75=254,86=4`。
- 自开关：**52 项**（map1×3、map2×2、map3×2、map9×1、map16×44），完整见 `psp/work/orig_selfswitches_end_20261229.json`；其中 map16 的 `186D/213D/214D/215D/257D/120D/124D` 以及大量植被/目标事件 B/C 均已保存。
- 原始导出：`psp/work/orig_progress_end_20261229.json`、`psp/work/orig_selfswitches_end_20261229.json`。
- 最终画面目标提示：**「前往凭依关寻找缝衣吧莫!」**（lightbulb 图标 + 文字；由 `switch 352` 触发 `CE176`，显示后自动关闭 352）。

### 1.2 今日玩到的内容（摘要）

1. 茶柱塾与茶柱金时对话 → 参道 → 甘味処 / 鹿の湯（被禁入）。
2. 分福文书找丹步，接下寻找女儿缝衣的委托（`switch 74`）。
3. 玄翁剧情（`switch 75`），解锁凭依峠。
4. 在凭依峠用场地攻击（原版 Shift）清理 4 只金莫尼尼（`186@81,50`、`213@80,49`、`214@80,51`、`215@79,48`），`switch 76` 打开，并留下对应 `selfSwitch D`。
5. 茶柱后续剧情、饲养莫尼尼挡路、返回茶柱塾；被褥休息 / 梦境选择 / 恩洁尔赠礼。
6. 带恩洁尔参观：伊弉荷神社、分福文书、甘味処、鹿の湯。
7. 回茶柱塾完成向导委托：获得 **100 钱**（金 47→147），`switch 291`；随后得到莫尼尼牧场线索（`switch 80`），并被提醒先去绘马。
8. 伊弉荷神社绘马找吉成：说明绘马、接受祈愿，获得 `item13 愿缝衣姑娘平安无事`，`switch 38`，目标变为「前往凭依关寻找缝衣吧莫!」。

截图见 `psp/work/orig_*.png`（今日流程）、`orig_shrine_current.png`（原版当前画面）。

## 2. 本轮 PSP 实现内容

### 2.1 进度存档（v2）与自开关持久化

- 新增地图自开关持久化：按 map 保存 `self_sw[400][4]`（`MAX_SELF_EVENTS 400`、`MAX_SELF_MAPS 64`），不再只记当前地图的 256 个事件。
- 存档格式升为 **v2**：原 4350 字节结构不变，末尾追加 `u16 map_count`，随后每个地图 `u16 map_id + 400×4` 自开关；旧 v1 存档可读取（自开关为空）。
- `psp/src/title.c`：「继续游戏」优先直接读取本地 `save00.bin`（`save_exists(0) && load_game(0)==0`），缺失时才回退到 PSP 系统存档对话框。
- 生成工具：`psp/tools/make_progress_save.py`（从原版导出 JSON + 模板生成正式进度档）、`psp/tools/patch_psp_save.py`（v2 存档字段修改，供测试/检查点使用）。
- 正式进度档：`psp/dist/progress_20261229/save00.bin`，**12,362 字节**，SHA-256 `ED9B3AE4EF55E00E79CBB217ACABEF5B5DF7BD9E03C59C5D433EF315663973B1`。

### 2.2 目标提示条（CE176 / D_TEXT）

- 实现 `DTextPicture.js` 的 `D_TEXT <文字> <字号>` 插件命令；用空名 picture 21 的透明度/位移（`231/232/230`）驱动显示。
- 在 `mapscene.c` 绘制提示文字与 `IconSet` 图标（`\I[33]` 灯泡），支持 `\V[n]` 变量展开；提示 200 帧后自动滑出，`CE176` 关闭 `switch 352`。
- 修复 `IconSet` UV 行数（512×512 为 16×16 格，原代码按 20 行取图，导致图标错位/缺失）；此修复同时改善对话中的 `\I[n]` 内联图标。
- 清掉 HUD 金窗口等处的浮点字面量，改用 `fbits()`；消除了 `mapscene.c`/`font.c` 的 `floating constant exceeds range of float` 警告，并修复了 HUD 数字/“钱”在某些地图因编译器错误常量而不显示的问题。

### 2.3 凭依峠（map16）内存与性能修复

- 现象：载入 map16 时 `parallaxes_!TOUGE1_*` 30 张 4444 视差共 13.4 MB，叠加 3 张地图 atlas 后在 `atlas_m016_2` 处 `FATAL: out of memory`。
- 修复 ①：`psp/tools/compress_touge_t8.py` 将 30 张 TOUGE1 转 T8（`fmt=0`），**13,400,904 → 6,716,232 字节**（省 6,684,672 字节）；对应 ms0 短哈希文件名不变。原文件备份 `psp/work/tex_touge_t8_orig_20261229/`。
- 修复 ②：视差绘制只 `tex_get_piece()` 与当前镜头相交的块（`mapscene.c`），不再一次读入 30 块；map16 首帧耗时由约 300 万 µs 降到约 3,300 µs，空出大量内存给字体页，HUD 147 钱稳定显示。
- 最终 map16 验证：`map_load 16` 成功，`frame 1 map 16 pos 82,52 fps=272`，无 FATAL；金莫尼尼位置无怪（自开关 186D/213D/214D/215D 生效）。

### 2.4 存档点交互

- 修复 `AreaEvent` 动作检测：前格存在非 normal 优先级事件时，仍会继续检查 `AreaEvent`（`move` 撞入也可触发）。
- 神社存档点（CE132）菜单「保存 / 返回标题 / 取消」可用；保存会走 `DataManager.saveGame(1)` → 本地 `save_game(0)`，写出 v2 `save00.bin`；取消不改存档。

### 2.5 构建与发布物

- 引擎：标准 PSPSDK CMake 构建（`psp/build.sh`）。
- 最终 `EBOOT.PBP`：**1,008,674 字节**，SHA-256 `A7D064938F5DE03295D000AACF5732BF69DDEF769E216B11F37228701ADC964C`。
- 最终 `okitsune.prx`：**720,102 字节**，SHA-256 `B01149B93202F025009DFEDEF12589513745674D33A1C0281963FEE77677D21B`。
- 新 ISO：`psp/dist/OKITSUNE_TALE_PSP.iso`，1,740,177,408 字节，SHA-256 `C8314AF7309DC1EB7F7531FAB9A17FA11568947642E95F5E79016210AD805A84`；UMDGen verify OK（5293 files / 14 folders）。
- 新发布包（含进度存档）与 SHA-256 见 `psp/dist/SHA256SUMS.txt` 和 `psp/dist/PSP_INSTALL_GUIDE.md`。

## 3. 验证记录

所有测试均在 PPSSPP v2.0（OpenGL 后端；见备注）读取 ms0 存档进行；测试存档位于 `psp/work/testsaves/`。

| 场景 | 方法 | 结果 / 证据 |
|---|---|---|
| 正式进度档读入 | 标题 → 继续游戏 | map1 (26,25)，5 心、147 钱、神社地图名；`work/final_r5_progress_shrine.png`，`boot.log`：`title continue: local save00 loaded` / `frame 1 map 1 pos 26,25`。 |
| 绘马（吉成）p0→p1 | 测试档 `test_ema_p0.bin`；面朝上按 ○ 触发 | 选项、立绘、多段对话正常；p0 结束后 p1 立绘对话继续；`work/ema_dlg2.png`、`ema_p1_end.png`。 |
| 目标提示（CE176/D_TEXT） | 测试档 `test_hint.bin`（仅打开 352） | 左上出现灯泡 +「前往凭依关寻找缝衣吧莫!」，约 3.7 秒后淡出且不循环；`work/psp_hint_test.png`、`psp_hint_gone.png`。 |
| 茶柱向导完成 p3 | 测试档 `test_teach_p3.bin` | 对话/立绘正常；获得 100 钱，HUD 由 147→**247 钱**；`switch 291` 置位，随后继续触发 p4 页；`work/teach_p3_dlg1.png`、`teach_p3_reward.png`、`teach_p3_after.png`。 |
| 茶柱牧场线索 p4 | p3 完成后直接 ○ | 「牧场」「绘马」对话；结束置 `switch 80` 与 `352`；`work/teach_p4_dlg.png`、`teach_p4_done.png`。 |
| 存档点 | 正式进度档；面向神社存档点 | 菜单「保存/返回标题/取消」显示；选择保存后出现「保存成功了。」，写出 v2 `save00.bin`（`work/testsaves/savepoint_final_20261229.bin`：map1 26,25 dir8、147 钱、步骤 2756、全部 52 自开关保留）；`work/final_savepoint_choice.png`、`final_savepoint_success.png`。 |
| 凭依峠与已清金莫尼尼 | 测试档 `test_map16_cleared.bin` | map16 载入成功；HUD 5 心 + 147 钱；(79~81,48~51) 四只金莫尼尼不再出现；`work/final_map16_clean.png`；日志 `frame 1 map 16 pos 82,52 fps=272`、无 FATAL。 |
| 取消存档点 | 菜单选取消 | 存档文件 SHA-256 保持不变（ED9B…）；角色留在原位置。 |

备注：测试中途 PPSSPP 的 DirectX11 窗口曾出现不呈现画面（切换 `--graphics=opengl` 后正常），这是模拟器/窗口层现象，不是游戏逻辑问题；最终截图均为 OpenGL 后端。实机测试仍需用户执行。

## 4. 未移植 / 已知差异（继续游玩前请知悉）

1. **场地攻击（Shift 清怪）尚未移植。** 原版今日清理 4 只金莫尼尼所用的 Shift 攻击、CE4/CE5/CE23/CE28/CE31、CE7 `対象者取得`、`code 285` 等没有实现；本进度存档通过 `switch 76` + map16 自开关跳过该段。**从今天进度继续往后的剧情可以接着玩；但若要重放今天前半段的清怪，需要后续补做场地攻击。**
2. MWP 气泡窗、`CE176` 的滤镜/天气类插件命令、恩洁尔跟随的视觉效果等为已知差异；本次未做逐项补齐。
3. 地图视差在 PSP 上是 T8 量化近似（TOUGE1）；与原版真彩视差会有色阶差异。
4. 本次仅在 PPSSPP 验证，不等于真实 PSP 通过；建议先在模拟器确认，再上实机。

## 5. 使用方式

- PPSSPP / 记忆棒安装：见 `psp/dist/PSP_INSTALL_GUIDE.md`；本机 ms0 已安装最终 EBOOT 与正式进度档。
- 本机直接启动 PPSSPP（OpenGL 后端）→ 标题画面按 ○ 打开菜单 → 选择「继续游戏」→ 即回到伊弉荷神社 (26,25)，147 钱。
- 真 PSP 记忆棒（F:）已同步：`F:\iso\OKITSUNE_TALE_PSP.iso`（新 ISO，SHA 已核对）与 `F:\PSP\GAME\OKITSUNE\save\save00.bin`（正式进度档）；模拟器 `E:\模拟器\PSP\ISO\OKITSUNE_TALE_PSP.iso` 同步为同一 ISO。
- 进度档：`psp/dist/progress_20261229/save00.bin`；复制到 `ms0:/PSP/GAME/OKITSUNE/save/save00.bin` 即可。
- 存档点或系统菜单保存会覆盖同一 `save00.bin`；标题「继续游戏」优先读取它。

## 6. 相关文件

- 原版导出：`psp/work/orig_progress_end_20261229.json`、`psp/work/orig_selfswitches_end_20261229.json`
- 进度档：`psp/dist/progress_20261229/save00.bin`、`psp/dist/progress_20261229/README.md`
- 工具：`psp/tools/make_progress_save.py`、`patch_psp_save.py`、`compress_touge_t8.py`
- 关键截图：`psp/work/final_r5_progress_shrine.png`、`final_map16_clean.png`、`ema_dlg2.png`、`ema_p1_end.png`、`teach_p3_dlg1.png`、`teach_p3_reward.png`、`teach_p3_after.png`、`teach_p4_dlg.png`、`psp_hint_test.png`、`final_savepoint_choice.png`、`final_savepoint_success.png`
