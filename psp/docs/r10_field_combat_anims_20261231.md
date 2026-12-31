# r10：用户 10 张截图逐项修复 / 场地战斗与 HP / 专用存档点（2026-12-31）

> 运行画面见仓库 `docs/screenshots/`（r10 发布 EBOOT 在 PPSSPP 上运行的画面，960×544）；**实体机运行记录**见 [r10 实体机日志分析](r10_real_device_boot_20261231.md)。

本轮针对用户发来的 10 张 PPSSPP 截图与 4 条反馈：
①截图里的场景问题（后续澄清 P1/01 主要是「房子被烧毁的贴图/动画过程」）；
②战斗击败怪物/敌人、HP 不是摆设、受伤要扣血；
③某些场景贴图错误、各场景问题；
④原版有专门的「位置存档点」。

结论：**原版没有回合制战斗**。全地图/公共事件中不存在 code 301/340（战斗处理/战斗中止），
所有地图 `encounterList` 为空，Troops 1–4 为空、Enemies 为占位。截图 09/10 的「战斗」是
Map16 凭依峠教学战：□（shift）触发的场地攻击 → 命中目标 `[対象者]` 事件 → 目标自动扣
`enemyDamage[]`、达到阈值后消失；玩家被敌人碰到扣 HP（心 HUD 变灰）。`src/battle.c` 是
从未被事件调用的死代码，本轮**没有**为它加回合制，也未修它的输入/伤害公式。

## 1. map7 田地变棕色（`$ta` 超大角色图）

- 原版田地是 4 个 9×7 大格的角色事件（Map7 ev5–8 稲穂，`$ta`）；`$ta.png` 1296×1344 =
  3×4 大格，每格 432×336 MV px → 2/3 后应为 **288×224**。`convert_tex.py` 把超过 512px 的
  整张 sheet 压到 ≤512，`$ta` 每格变成 165×128，只覆盖小块，露出下面的褐色 A2 土块。
- 新增 `tools/convert_big_characters.py`（`--apply` 写入；旧文件备份 `work/bigchar_backup_20261230/`）：
  - `$ta`（3×4=12 格）全部生成单格贴图 `characters_$ta_c{col}_r{row}.tex`（288×224）；
  - `YUGE`（12×8=96 格，map14 湯気蒸汽）生成 map 事件块所用 12 格（col0..2 × row0..3，
    156×167），其余 84 格回退指向 `c0_r0`（不存空占位/不浪费 UMD）；
  - `imgidx.bin`：`characters/$ta` cellw/cellh=288/224、12 pieces；`characters/YUGE`=156/167、
    96 pieces；`imgidx` 83,756→**87,043B**（1143 条不变），数据 6087→**6111** 文件。
- `src/mapscene.c draw_char_sprite`：当 `ImgEnt` 的 `npieces == ncols*nrows` 且格尺寸 >128 时，
  按 `(row, col)` 取 `tex_get_piece()`（`cell_piece_mode`），不再采样整张 sheet；不影响
  `!$Gate`/`!$HATA2` 等普通 sheet。
- **关键坑**：只生成页面里写的 pattern 0 不够。运行时的静止角色会在约 0.4s 后把 pattern 复位
  为 1（MV 的 neutral frame），于是 `$ta` 选到未生成的格 → 回退为空 → 田地又变褐。现在 `$ta`
  12 格全部生成；`YUGE` 生成 12 格并把其余格指回首个已生成格。验收图
  `work/r10_map7_fields_fixed2.png`（四块田恢复金黄色稻田，`$ta_c0_r0`/`$ta_c1_r0` 正常加载）、
  `work/r10_reg_map14.png`（map14 汤屋，YUGE 蒸汽格按需加载）。

## 2. P1 房子燃烧：动画（code 212）+ 屏幕色调（code 223）

- 原版 map7 火事：switch 28 ON → ev11/12/13/14 进入 parallel page，`212 [0,136,false]` 播放
  动画 136「家燃える」（Fire，20 frames），ev14 还 `223 [[85,0,0,0],1,false]` 把屏幕染橙；
  ev12 的 `$kinari2` 狸猫带 balloon 213；ev27–29 为煙。
- 此前 `interp.c case 212` 只画一个 32px 白方块并硬等 20 帧；`case 223` 完全忽略参数。
- 新增 `tools/compile_animations.py` + `data/anim.bin`（`OKAN` v1，**91,904B**，152 animations /
  2896 frames / 7011 可绘制格；124 张 animations 贴图全部已注册）。编译器与 `src/anim.c` 的
  字符串布局已对齐（3 个长度连续 + 数据），解析校验 152/152 记录、表尾正好 91,904B。
  SHA-256 `53FDB91F6FE22FA1DA132E778123F479FB643B6231D85CC00994E39E1DE070B5`。
- 新增 `src/anim.c/.h`：MV Sprite_Animation 的 position 0–3（头/中心/脚/屏幕）、frames 每 4
  帧推进、scale/rotation/mirror/opacity/blend、screen flash；SE/hue/部分 target flash 未做。
  `mapscene.c` 在 `char_show_animation()` 调 `anim_play_char()`，世界层（角色与 upper 图块之后）
  调 `anim_draw_world()`，每帧 `anim_update()`；`interp.c case 212` 的 wait 改用
  `anim_wait_frames(anim)`（帧数×4+1，136 号=81 ticks）。
- 屏幕色调：`gfx.c` 增加 `set_tint()/gfx_apply_tint_overlay()`（正通道 GU_ADD 叠加，负通道
  近似压暗）；`mapscene.c` 维护 tone 当前/目标/速度，每帧插值，并在 **pictures/weather 之后、
  standing/名字框/金币/消息之前** 绘制叠加层（世界+心 HUD 被染、窗口/文字/金币保持原色），
  地图切换/释放时清零。`interp.c case 223` 正确解析 `[[r,g,b,gray], duration, wait]`。
- 验收：`work/r10_fire_tint_06.png`、`work/r10_reg_fire_05.png` —— 大火覆盖房屋、橙色屏幕、
  绿色/金色稻田、火事狸猫与 balloon，59fps，`anim: loaded 152 animations` /
  `anim: play id=136 ... dur=81`，无 OOM/FATAL。原版对照 `docs/compare/orig_map7_21.png`。

## 3. 场地战斗 / HP（原版机制，非回合制）

### 3.1 玩家被敌人碰到扣 HP

- 原版：金モニニ page1（SW75，trigger 2 event touch，`<AreaEvent:2x2>`）→ CE57「モニニ」→
  `311 [0,1,1,0,1,true]` 扣 Actor1 1 HP，受伤图 `$DMZ1`，无敌开关 SW6，CE10 60 帧后恢复图。
- 修复 `interp.c` code 311/312/315/316/317/326 的参数布局：MV 为
  `[target, actorId, operation, operandType, operand, allowDeath]`；`target=0` 时 actorId 为
  固定角色（0=全队）、`target=1` 时 actorId 是变量号；`operation 0=加/1=减`；`operandType
  0=常量/1=变量`。旧代码把 params[1] 当 operation、params[3] 当数值，导致 `311 [0,1,1,0,1,true]`
  实际扣 0，这是「HP 是摆设」的直接原因。`allowDeath=false` 时最低留 1 HP；只作用于存活角色。
- `317` 实现 `paramPlus`：`GameState.param_plus[MAX_PARTY][8]`，`party_apply_params()` 把
  MHP/MMP/ATK/DEF/MAT/MDF/AGI/LUK 永久加成计入；`317 [0,1,0,0,0,1]` = Actor1 MHP +1。
  存档升 **v3**（在 v2 的 self-switch 段之后追加 `param_plus` 128B），v2 旧档照常读取（加成
  视为 0）；r10 保存的文件 12,490B（旧 12,362B），v3 读回正常。
- `update_triggers` 的 touch 语义按 MV 改正：trigger 2 只在玩家**撞上**被其占据/覆盖的格子
  （`normal_event_at_tile` 扩展 AreaEvent 矩形；玩家移动被挡时分派 trigger 1/2）或玩家走进
  其格子时触发；**站在旁边不再每帧触发**（旧逻辑每帧重跑 CE57，无敌一结束就无限掉血）。
- 验收：`work/r10_hurt1.png`（5 心 → **4 红 + 1 灰**，`combat: actor 1 HP 5 -> 4`）、
  `work/r10_hurt2.png`（无敌期过后再撞 → **3 红 + 2 灰**，`HP 4 -> 3`），
  `start_event id=215 page=1`、`anim: play id=134`。CE3 并行事件用 `122` 读 Actor1 HP 并显示
  `Hurt`/`Hurt2` 心图，HP 变化即时反映到 HUD。
- 最大体力事件：Map16 ev288（ハート最大値 @25,42，trigger 1）`var82+1` → `317` MHP +1 →
  `311` HP +1。验收日志 `combat: actor 1 param 0 +1 -> maxhp=6`、
  `combat: actor 1 HP 5 -> 6 (max 6, allowDeath=0)`、`msg_show ... 体力最大值上升了`；
  截图 `work/r10_maxheart.png`。CE3 依 `var82` 追加第 6 颗心。

### 3.2 □ 场地攻击 → 命中目标 → 击败

- 入口（原版已有、r9 已能跑一半）：CE4 parallel（SW1）`111 [11,"shift"]` + SW202 OFF + var7==0
  → 置 SW21/SW3/SW20/SW24、var7=1；SW3 拉起 CE5「毒パンチ攻撃」。CE5：
  `122 [9,9,0,3,5,-1,0]` / `[10,10,0,3,5,-1,1]` 把玩家坐标写入 var9/var10 → 播放攻击图集
  `$kougeki*` → 依次 `122` 平移 var9/var10 并 `117 [7]`（CE7 対象者取得）/`117 [8]`
  （CE8 非対象者取得）扫描**面朝下方 3 宽 × 3 深**的格子（偏移写死在 CE5）。
- r10 补齐的缺口：
  1. `122` kind 5 **Game Data Character**：`-1` 玩家、`0` 本事件、`>0` 事件号；sub 0/1/2 =
     x/y/dir。此前 kind 5 未实现，var9/var10 恒 0。
  2. `285 Get Location Info`（至少 infoType 1 event id at (var_x, var_y)，本作布局
     `[dst,1,?,xVar,yVar]`）。
  3. **CE7/CE8 原生化**（`interp.c case 117`）：在 (var9,var10) 找事件 → 查 note 标记
     （`[対象者]`/`[非対象者]`，由新 `tools/compile_target_flags.py` 写入 `data/target.bin`：
     `OKTG` v1，**365** 个 `[対象者]` 事件、0 个 `[非対象者]`、1,833B）→ `[対象者]` 且
     selfB 未置 → selfA=ON；`[非対象者]` → SW5 ON。
  4. `script_try()` 扩展：`enemyDamage = new Array(999)`（清空）、`enemyDamage[i] = 0`、
     `enemyDamage[N] = V`、`enemyDamage[this.character(0)._eventId - 1] += N`（当前事件 id）、
     `key = [map,event,"A"]` + `$gameSelfSwitches.setValue(key, true/false)`、
     `$gameSelfSwitches.clear()`；`this.character(0).unlock()` 等忽略。
     新增 `enemy_dmg[1000]`（新游戏/读档/CE9/CE132 归零）。
  5. `cond_eval` type 12 真正求值脚本文本：`enemyDamage[this.character(0)._eventId-1] >= N`、
     `$gameSelfSwitches.value([m,e,"A"])` 及其 `||` 链、`[..].contains($gameVariables.value(N))`、
     `~$dataMap.events[$gameVariables.value(N)].note.indexOf("[非対象者]")`。此前 type 12 返回
     「脚本是否执行了语句」，表达式恒假 → 目标永不吃伤害/不死亡。
  6. 去掉 □ 冲刺：原版 alwaysDash=ON（玩家速度 5 ≈ 8 帧/格），□ 是攻击键；r9 的
     `dash_held ? 6 : 5` 删除，固定 speed=5。□ 在对话中隐藏窗口的行为保留。
  7. 失败后保护/全灭：`interp_update_all()` 每帧检查全队 HP；全部为 0 时置 **SW9 ON** 并把
     0 HP 成员复活为 1（NoGameover2.js 的 `checkGameover`/`reviveBattleMembers` 等价），
     CE14「ゲームオーバー」（trigger 1，SW9）接管。不是 `battle.c` 的 `pending_gameover`。
- 目标事件流程（以 Map16 ev186 金モニニ为例）：CE7 置 selfA → 该事件 page2（SW75+selfA，
  trigger 4 parallel）开始 → `355 enemyDamage[eventId-1] += 1` → `111 [12, "... >= 1"]` 为真 →
  var20+1、var38+1、selfD=ON、SW3 OFF；page3（selfD）图象为空 → 怪物消失。
  4 只全灭后 var38=4 → ev257（スイッチ @81,47，trigger 3）`char+` 激活 → SW76 ON、selfD →
  ev120 茶柱（trigger 3，SW76/SW27 OFF）自动对白「顺利开出一条道了呢！」。
- 验收（`work/logs/r10_combat_seq5.log`，截图 `work/r10_combat_clear2.png`）：
  `combat: target ev=215 armed` / `ev=213` / `ev=186` / `ev=214`；
  `start_event id=213/215/186/214 page=2 trig=4`；`enemyDamage[212/214/185/213] += 1 -> 1`；
  `char+ ev=257 page=0` → `start_event id=257 page=0 trig=3` → `start_event id=120 page=3 trig=3`
  → `msg_show ... 茶柱金时`，画面为茶柱立绘+名字框+对白；4 只敌人全部消失、无软锁。
  `work/r10_combat_seq3.log` 另证 var20/var38 逐只 0→2→3→4。
- 测试存档：`work/testsaves/r10_prebattle_map16.bin`（由旧测试档改回战前：SW75=1、SW76/77/78=0、
  var20/38=0、清 186/213/214/215/257/120 自开关；SW2=1、SW16=1；玩家 (80,47)）。
  `r10_lowhp_map16.bin`（HP=1）用于全灭测试。
- **全灭/游戏结束**：低血量档撞敌 → `HP 1 -> 0` → `all party dead -> SW9 ON, revive at 1 HP`
  → CE14 运行（HP 恢复、黑场/角色图、转到 Map3 寺子屋 10,10），`frame 600 map 3 pos 10,10`，
  截图 `work/r10_go_4.png`（Map3 室内、5 心已恢复）。CE14 内部分 SE/立绘/淡入淡出命令可能
  仍有未支持的细节，但流程可走通、无软锁。
- 说明：金モニニ page2 的页级 moveRoute（受击转向/透明）目前**仍未应用**（r9 以来页级
  moveRoute 均未应用，只应用事件命令 205 的 route）；不影响伤害/死亡/剧情进度。掉血后
  CE57 的 205 route code 13（后退）也未实现（玩家原地受击），属表现层小差异。

## 4. 专用存档点（位置存档）

- 全游戏 15 个「セーブポイント」事件都是 `117 → CE132`；CE132 在当前解释器已能完整运行
  （保存/返回标题/取消/再次保存/回标题确认/图片 save1..7/DataManager.saveGame）。
- 根因：提示事件「セーブ吹き出し」（隐藏空事件，priority 1，仅注释）挡在牌前抢 ○；另有
  AreaEvent 覆盖、空事件（Map19 花 ev8）、YEP Activation Square 顺序问题。
- r10 已重写 `mapscene.c` 动作键判定：①自身/AreaEvent 覆盖玩家格且 trigger0、prio≠1 的事件
  先触发；②面前格/AreaEvent 覆盖面前格的 prio1 trigger0/1/2（跳过吹き出し与空事件）；③
  AreaEvent 兜底；④YEP 邻近兜底；日志 `ACTIONSTART ev=N via=here/front/area/prox`。
- 存档点（坐标/朝向为自然站位）：Map1 ev62 (26,24)、Map2 ev53 (25,5, 3×3)、Map7 ev9 (15,1,
  2×3)、Map16 ev191/ev271、Map18 ev212、Map19 ev24 (10,13, 3×2)、Map20 ev33、Map22 ev9、
  Map27 ev17、Map28 ev129/ev144、Map30 ev107、Map31 ev109、Map35 ev11。Map15 同款红牌图块无
  存档事件，不要加；Map3 无存档点；红顶牌是 B 层图块，不给存点事件加图片。
- r10 复测：Map2 (26,7)↑ → `ACTIONPRESS` → `start_event id=53` → `ACTIONSTART ev=53 via=here`
  （3×3 覆盖玩家格）；Map19 (10,15)↑ → `start_event id=24` → `ACTIONSTART ev=24 via=front`；
  Map7 (15,3)↑ → `start_event id=9` → 选单（`work/r10_save_v3_menu.png`）。
- **v3 存档验证**：在 Map7 存档点选择「保存」→ `test_ms0_2/.../save00.bin` 12,362 → **12,490B**，
  `ver=3`、玩家 (7,15,3,8)；删 devjump 后从标题「继续游戏」读回 v3 档 → `title continue: local
  save00 loaded`、`frame 1 map 7 pos 15,3`、`work/r10_save_v3_reload.png`。旧 v2 官方档
  （12,362B，`ED9B…73B1`）仍正常读取。
- 未做：NearEventSensor 玩家头顶 13 号存档提示气泡（原版靠近存点显示，当前无）。

## 5. 其他 10 张截图核对（避免误修）

| 截图 | 结论 |
|---|---|
| 01 家燃える | 见 §2：火焰动画 + 橙色调 + 稻田修复后与原版一致 |
| 02 map5 祭坛 | 白色生物是玩家正面精灵；祭坛架/三竹筒显示正常，不是错误事件图 |
| 03 红顶木牌 | 存档点外观图块，不是缺失精灵；见 §4 |
| 04 寺子屋外景 | 实际是 Map2（鸟居前，地图名空），r10 在 (15,7)/(20,6) 与原版 `cmp_orig_map3_terakoya_arrive.png` 对得上；镜头偏左，正常 |
| 05 室内 | 对照后无异常（见 r9/r10 验证） |
| 06/07 商店街 | Map6 参道；r10 (26,3)/(40,3) 与原版 `orig_map6_street2/3.png` 一致（こまち/甘味、红伞红凳、鹿の湯、橙狐、白猫）；未发现缺陷 |
| 08 红框横带 | Map2 石板事件 20/30 @(39,6)/(38,6) 的「伊弉荷神社…」对话；r9/r10 显示完整全宽 dim 背景 + 完整文字（`work/r10_map2_slab_msg.png`），当前代码未复现横带错误，可能来自用户所用其它构建 |
| 09/10 战斗 | 金モニニ教学战：本次完成目标/伤害/死亡/全灭/茶柱剧情；见 §3 |

## 6. 验证与性能

- `build.sh --clean`：**0 warning / 0 error**（`work/build_r10.log`）。
  EBOOT **1,030,714B** SHA-256 `4BCC8B992E8DB62A968716D92E13B1676F56ACC7CD2DF38208A9F47ECED4D546`；
  PRX **742,142B** SHA-256 `C9BCEDF1C6AB8265634D5799D99AE37CE1BC6B51BD7488E737FD895CFF3E5FA5`。
- 数据 **6111** 文件 / 1,578,192,895B；`imgidx.bin` 87,043B（1143 条）；`target.bin` 1,833B；
  `anim.bin` 91,904B；`font.bin` 未变（`73BB5F33…A34F`）；官方进度档未改（`ED9B…73B1`）。
- 关键回归（发布 EBOOT `build/bin/EBOOT.PBP` 与同源 build_lead，PPSSPP OpenGL）：
  - map7 (15,4) 稻田：`work/r10_release_map7.png` / `work/r10_map7_fields_fixed2.png`；0 missing/FATAL。
  - map7 火事（SW28）：`work/r10_reg_fire_05.png`，59fps，火焰/橙色调/狸猫。
  - map14 (18,8)：YUGE 蒸汽片加载、`work/r10_reg_map14.png`；0 missing/FATAL。
  - Map16 教学战：受伤心 HUD（4红1灰→3红2灰）、4 只击败→茶柱对白、全灭→CE14→Map3。
  - 存档点：Map2(26,7)、Map19(10,15)、Map7(15,3)；v3 保存+读回。
  - 未发现 `FATAL`/`OOM`/`tex_load missing`/`tex vram full`。map16 战斗阶段 upd≈3–5ms、
    稳态 56–59fps；`$ta` 两片约 1.0MB、YUGE 多片约 0.8MB（主内存 RGBA8888，按需加载/LRU）。
- 说明：以上 PPSSPP 验证的截图均为 960×544 抓帧；**实体机 r10 运行记录见 §10 与
  [r10_real_device_boot_20261231.md](r10_real_device_boot_20261231.md)**（已运行：启动/存档 v3/读档/动画正常，
  0 FATAL/OOM/missing；但 11–19fps、tex vram full 频繁；map16 战斗/火事等尚未真机覆盖）。
  测试工具的抓图时序伪影（+1ms 半帧）同 r9，结论以 `renderColor + 日志` 为准。

## 7. 数据管线（r10 更新顺序）

在 r9 流程之后增加/调整：

```bash
# 1) compile_data.py：地图名改用 MapNNN.data.displayName（MapNameExtend），忽略 MapInfos 日文名
python tools/compile_data.py
# 2) 事件 [対象者]/[非対象者] 标记 → data/target.bin（OKTG）
python tools/compile_target_flags.py
# 3) 动画数据库 → data/anim.bin（OKAN；152 动画/2896 帧/7011 格）
python tools/compile_animations.py
# 4) 超大角色图拆片（必须在 convert_tex.py 之后、rechunk_parallax_t8.py 之前）
python tools/convert_big_characters.py --apply
# 5) r8 T8 视差切片（同 r9）
python tools/convert_parallax_t8.py
python tools/rechunk_parallax_t8.py --apply
```

- `compile_target_flags.py` 输出 `data/target.bin`（1,833B）；`data.c map_load()` 末尾
  `tgt_apply()` 读取并填 `MapEvent.tgt`（bit0 対象者 / bit1 非対象者）。
- `compile_animations.py` 输出 `data/anim.bin`（91,904B；编译时校验 124 张 sheet 均在 imgidx）。
- `convert_big_characters.py --apply` 重写 `imgidx.bin` 中 `characters/$ta`、`characters/YUGE`
  两条；备份在 `work/bigchar_backup_20261230/`；不再保留透明占位 `characters_zz_cell.tex`。
- r10 后数据 6111 文件；`compile_data.py` 重编了全部 55 个 map（仅地图名变化；sys/db/common
  hash 未变）。构建/验证工具：`work/build_release_r10.sh`、`work/make_iso_zip_r10.py`、
  `work/make_memstick_zip_r10.py`；`r10_*` 日志/截图见 `work/logs/r10_*.log`、`work/r10_*.png`。

## 8. 发布物（r10）

- ISO `dist/OKITSUNE_TALE_PSP.iso`：1,722,777,600 字节；UMDGen info/verify：6116 files / 14
  folders，Bootable Yes，build 2026-12-31 00:12:19（`work/umdgen_r10.log`）；SHA-256 见
  `dist/SHA256SUMS.txt`。
- `dist/OKITSUNE_PSP_MEMSTICK_20261231_r10.zip`（EBOOT.PBP + save/save00.bin + 6111 data
  = 6113 项）与 `dist/OKITSUNE_PSP_ISO_20261231_r10.zip`（解压得 `OKITSUNE_TALE_PSP.iso`），
  大小/哈希见 `dist/SHA256SUMS.txt`。
- r9 的 ISO 备份 `dist/old/OKITSUNE_TALE_PSP_20261230_r9.iso` 与 MEMSTICK/ISO ZIP 已移入
  `dist/old/`；官方进度档 `dist/progress_20261229/save00.bin`（12,362B，`ED9B…73B1`）未改。
- 本机同步：`E:\模拟器\PSP\GAME\OKITSUNE\EBOOT.PBP`（`4BCC…D546`）+ `data/`（6111 文件）、
  `E:\模拟器\PSP\ISO\OKITSUNE_TALE_PSP.iso`（`1783…CF2C`）更新为 r10 并回读哈希一致；
  E 盘官方存档保持 `ED9B…73B1` 未改。实体机记忆棒（F 盘）的 `F:\iso\OKITSUNE_TALE_PSP.iso` 已覆盖为 r10
  （1,722,777,600B，00:14:06）；写入后 F: 卷曾短暂从系统消失，恢复后回读 SHA-256
  `178305861F2C63E46DB9110EA21A8CAF4181B7227330AC170412AFDFD0C6CF2C` 与发布一致。
  **实体机记忆棒（F 盘）文件夹安装也已补同步**（2026-12-31 00:47–01:00）：`F:\PSP\GAME\OKITSUNE\EBOOT.PBP`
  （`4BCC…D546`）、`data/`（6111 文件；逐文件 SHA-256 比对 6111/6111 一致、0 missing/0 extra/0 bad；
  复制中 F 曾瞬时掉盘，robocopy 重试后完成，最终全量哈希复核通过）、`save\save00.bin`（官方
  进度档 `ED9B…73B1`）；旧实机 `boot.log`（114,212B，`00B495A4…367A`）原件保留并备份为
  `boot_before_r10.log`。F 卷仍 Warning / Full Repair Needed，未格式化。

## 9. 已知问题 / 未做

- **实体机 r10 已运行（2026-12-31；ms0 文件夹安装，记忆棒 F 盘）**：启动、标题继续、地图切换、
  存档点写 v3 档（`SAVE00.BIN` 7,684B，map2 26,7 朝上）并读回、`anim.bin`（152 动画）加载/播放
  137 正常，r10 段 0 FATAL/OOM/missing；但**实机地图 11–19fps、标题 17fps、`tex vram full` 52/30 次**
  （`pictures_*`/部分视差片回退主 RAM，`sync` 30–51ms）→ VRAM/性能待优化。**真机尚未覆盖**：
  map16 教学战（受伤/击败/全灭/最大体力）、map7 火事（136/色调 223）、map7 `$ta` 田地（仅短暂路过）、
  map14 蒸汽。详见 §10 与 [r10_real_device_boot_20261231.md](r10_real_device_boot_20261231.md)。
- 页级 `moveRoute` 未应用（金モニニ受击转向/透明、部分 NPC 自定义动作、敌人 `unlock()` 的
  朝向恢复等表现缺失）；205 route 的 code 13（backward）未实现。
- CE5 的 □ 只在按下瞬间触发一次攻击（原版 `Input.isPressed` 按住可连发）；按住 □ 不会连续
  攻击，也不冲刺。若需「按住连发」，把 `cond_eval` type 11 的 `"shift"` 改为 `input_held`
  并回归 CE79/CE93/Map14 ev275 的按钮条件。
- 动画未实现：SE、hue（色相偏移）、部分 target flash；仅重现 screen flash。
- 屏幕色调的灰色（gray）分量未参与混合；负通道用 alpha 近似（本作火事为 `[85,0,0,0]`，
  正通道精确 GU_ADD）。
- 金色/其它 4 只敌人的受击 `$E6` 页级 route 与 `SE` 未播放（脚本中的 `250` 等已支持）。
- `tools/validate_data.py` 与当前 `db.bin` 布局不一致（r9 前既有问题），仍不作为验收。
- 未实现 NearEventSensor 的头顶存档提示气泡；Map15 等「有同款红牌但无存点事件」保持原样。
- 原版非回合制；`src/battle.c` 及 Troops/Enemies 数据保持原样（未调用）。

## 10. 实体机运行记录（2026-12-31，记忆棒 F 盘）

用户把同步好的记忆棒插入实体 PSP 运行 r10（ms0 文件夹安装）。记忆棒当前在 PC 上挂载为 `G:`（同一张
SONY "PSP" MS，即原 `F:`）。`<记忆棒>\PSP\GAME\OKITSUNE\boot.log`：340,391B / 8,566 行，最后写入
2026-12-31 12:45:40（快照 `work/logs/boot_real_r10_20261231_1245.log`）。前 2,800 行是旧 r7 ISO 日志
残留（`disc0:`、`imgidx 70426`，含旧 `FATAL: out of memory`），**r10 段为之后 6 段 `=== boot ===`**
（全部 `ms0:/PSP/GAME/OKITSUNE/data/`、`imgidx size=87043 count=1143`）：

- 2 段长会话：①新游戏 map4→1→5→7（短暂路过）→5→1→2，并在 **map2 (26,7) 朝上存档点保存**；②标题
  「继续游戏」读回实体机写的档 → map2→3→2。另 4 段短启动只到 splash/标题（其中一段 `title loop 300 fps=17`）。
- **正常项**：无 FATAL/OOM/`tex_load missing`/`rd_file fail`；`target.bin` 被读取（`target: map 1 flags=1` 等）；
  `anim: loaded 152 animations (2896 frames, 7011 cells, 91904 bytes)` 且实际 `anim: play id=137`
  （雷/全体2，Thunder3，14 帧）；真机写出 **`SAVE00.BIN` 7,684B / OSAK ver 3 / 玩家 (map2,26,7,dir8)**，
  标题「继续游戏」读回成功（7,684B = 固定头 4,350 + 自开关块 2+2×1,602 + v3 paramPlus 128）。
- **性能问题（仍未解决）**：标题 17fps；map1 起步 30–37 → 后续 11–17fps；map5 13–19fps；map2 11–17fps；
  map3 15–26fps；`end` 30–82ms、`sync` 30–51ms。两段长会话分别出现 **52 / 30 次 `tex vram full`**：
  `pictures_A*/G*/E*/T*`、`ul`、`name`、`pictures_0`、`pictures_save3`、`system_IconSet` 及部分视差切片
  回退主 RAM。r8 的 1.5MB VRAM 方案在 r10 场景下仍不足。
- **真机尚未覆盖**：map16 教学战（受伤扣心/击败 4 只/茶柱/全灭/最大体力）、map7 火事（136/色调 223）、
  map7 田地 `$ta`（本次仅路过，日志未出现 `characters_$ta_c*` 加载）、map14 蒸汽。

结论：r10 在实体机**可运行、可存档/读档、动画/目标表可用、无内存/文件错误**；但实机帧率与 VRAM
管理仍需下一轮优化（见 ROADMAP P1-6 / issue #4）。详细时间线、贴图清单与建议见
[r10_real_device_boot_20261231.md](r10_real_device_boot_20261231.md)。
