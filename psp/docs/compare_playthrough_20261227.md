# 原版 vs PSP：逐段对照游玩记录（2026-12-27 第 1 轮）

方法：原版在用户启动的 Edge（CDP 9333）里用真实按键/手柄输入事件游玩，画面按 1024×576 canvas 截图；PSP 用 PPSSPP 实机窗口（480×272，截图含窗口后按 960×540→1024×576 对齐比较）。PSP 场景保持 TILEF32 掌机比例，所以地图视口里能看到的范围比原版（21×12格）少，只比较内容/UI/动作，不要求背景构图逐像素一致。

## 已完成的第一轮：新游戏 → 开场7句 → 自由行动 → 事件15 NPC 对话

### 1. 原版数据/输入基线
- 原版启动时标题菜单 `开始游戏/继续游戏/设置`，光标应 ← 上移一次到 `开始游戏`。
- 存档配置 `ConfigManager.alwaysDash = true` → `$gamePlayer.realMoveSpeed() = 5`，`distancePerFrame = 0.125`，即走路 **8帧/格**（约133ms/格）；按 Shift 解除 dash 才是速度4(16帧/格)。
- 原版逐帧记录：从27,20 按住 ← 900ms，走到20,23，共7格；pattern 1→2→3……约每80ms换一次。

### 2. 开场 7 句
- 对照文件：`cmp_orig_001_msg1.png`、`cmp_psp_001_msg1.png`、`cmp_001_pair.png`；`cmp_00{2..7}_pair.png`（003/005/006/007 正常；004 原版抓早了，见下）。
- 文本宽度：例如 msg5 line1 原版 612px / PSP 619px；line2 558 / 552；msg6 815 / 827（1024 尺度）。**行宽、字距基本一致**。
- 字体高度/字重明显不一致：原版 msg6 亮文字像素(>180) 8618、PSP 1098（1024 尺度）；下采样到480后原版 1760 / PSP 785、暗像素<60 原版27 / PSP653。PSP 的字形明显偏细、偏暗，这是下一步要重做字体烘焙的点。
- 立绘 A18/A3/A9/A6、米色窗口、名字框「狐白」、旁白 dim 带、居中、▼ 位置大致对齐（见 pair）。
- 小瑕疵：原版 msg4 抓图时机在 #28 wait(120) 之后、message4 出现前，所以 `cmp_orig_004_msg4.png` 是空画面；用上一轮 `orig_0004.png` 作对照。

### 3. 开场结束后（自由行动）
- 原版 5 心 + 0钱 HUD、主角 `$kohaku%(8)` 在27,20、HUD 在画面左上/右上；PSP 均已恢复。
- **已修 HUD**：旧版自绘了一个 68×26 的白框灰底文字框，原版并没有。`YEP_MapGoldWindow` 实际是 `Window_Gold(784,0,240,72)` opacity=0，只画 `drawCurrencyValue` 文本；`ul` 图片自带渐变条+铜钱。按原版几何（value 右对齐到 x=784+164，unit x=784+170，y=18）重画后见 `cmp_psp_008_newhud2.png`（配对 `cmp_008_pair_newhud.png`），白框已消失。

### 4. 主角走路动画 / 速度
- **已修**：原版现在 `alwaysDash=true` 是8帧/格；PSP 旧默认速度4的10帧/格太慢。改 `pc->speed` 默认5、玩家 `frames=256>>speed`（5=8 frame，6=4 frame），并去掉 idle stepanim 之前已做。
- 验证：对照目标原版 27,20→20,23 的7格/900ms 与逐帧 pattern；PSP 走法用 tap 到22,26（5左+6下）成功。

### 5. 玩家触碰事件（玩家走到事件上触发）——本次新发现并修复
- 原版走到22,27 的 event15「イザナリ神社前移動」触发器会弹出 `狐白 A17 jumpjump` 的立绘对话「快点去本殿吧莫！」（`cmp_orig_ev15_dialogue.png`）。
- PSP 到22,26 后按↓没有任何反应：`mapscene.c` 的碰撞分支只处理 `trigger==0`（确认键），漏了 `trigger==1`（player touch）。已改为 trigger0/1 都触发，重新走到22,26后按↓成功出现同段 `cmp_psp_ev15_dialogue2.png`，配对 `cmp_ev15_pair.png`。
- 尚未核对：触碰触发瞬间原版把玩家留在22,26而仍触发了事件（截图时 y=26），触发后的移动/switch状态是否完全相同，需要下一轮关闭对话后继续比。

## 当前构建
- `psp/EBOOT.PBP`：986,086 字节，2026-12-27 01:09:20，SHA-256 `1B6AB51379AB54D60B2C1A2AE3237CA80845BED2CE7CE32A24310ABB7469C2DE`；memstick hash 相同。
- 最新全量 autotest：`docs/logs/autotest_compare_pass1_20261227.log`，到 frame 5700、49 条 msg_show、0 FATAL。
- 当前状态：PSP 已回普通标题（autotest.flag 删除、autotest mode=0）；原版停在 event15 对话（busy=true, 狐白 A17）。

## 下一轮待办（按原版→PSP 顺序）
1. 先完成/关闭 event15 对话，核对原版 event15 的 205 走位、switch、黑边/地图名变化与 PSP 是否一致。
2. 重做对话字体烘焙/描边（当前偏细偏暗）；顺带比较 ▼ 箭头尺寸、名字框字重、选项窗与战斗/菜单 UI。
3. map1 可触发 NPC：先从当前位置的下一个（事件15/18/19/21 等）开始，再查当前开关为66/166等的其他 NPC（此时未激活，需推进剧情）。
4. 继续到本殿 map5 / map7 的 CG、剧情、战斗与全部 NPC 立绘对话。


## 第 2 段（goal round 1）：event15 之后 → 本殿 map5 → 三つの竹筒 event37
- **event15 收尾**：原版按 Enter 关闭后 `x=22,y=25,dir=8,busy=false`——event15 的 #8 `205 code4` 把玩家向上推一格；之后原版没有新自动事件。
- **去本殿**：原版 `$gamePlayer.locate(19,5)` 朝上按 ↑，触发 event16 进入 map5 `x=8,y=12`（`cmp_orig_enter_honden.png`，右上角地图名「本殿」）。
- **PSP 重放**：从标题重走开场7句→event15→按↑离开→左+上。PSP 的路线终点落在了 x=18 那扇门（event17），进入 map5 后落点 `x=9,y=12`（`cmp_psp_enter_honden.png`）。两条入口都到同一个 map5，但入口/落点不同；原版走 event16 的 8,12，PSP 这轮走 event17 的9,12。后面在同一位置右侧就是 event37。
- **map5 第一处人物对话**：原版在10,4面向10,3的「はじめイザナリ様」按 Enter，得到的不是立绘对话，而是狐白 A11 的一句「切，看来他们在聊什么严肃的事情。先等等吧」(`cmp_orig_map5_izanari1.png`，allText `\n<   狐白>\SE[1]\FF[A11]...`）。
- **三つの竹筒 event37（重要差异）**：
  - 原版触发后第一屏（`cmp_orig_map5_bamboo1.png`）：狐白 A3 立绘 +「这是啥玩意莫。竹筒……？还贴了符纸……」 **同时** 画面右侧弹出原版选择窗（打开/取消，Window 皮 + 爪印光标，约 x=892,y=288, 132×108 于1024）。state: `busy=true, hasChoice=true, choices=["打开","取消"], choiceIdx=0`。
  - PSP 同一句（`cmp_psp_map5_bamboo1.png`）**没有选择窗**；必须再按一次 Z 让消息关闭后，才出现 `cmp_psp_map5_bamboo_afterZ.png` 的**全宽深蓝条、白框、旧自绘选择窗**（没有 Window 皮/爪印，尺寸位置都不对）。
  - 即两大差：①选择窗只有消息结束后才出现，原版是**与第一条消息同时**出现；②选择窗样式完全是旧的简化 UI，不是原版 Window_ChoiceList。
- 当前状态（可直接续）：原版和 PSP 都停在 event37 的「打开/取消」选择窗（原版第一句还在屏上；PSP 只有选择窗），尚未选择。

### 下一轮最优先修的 2 项
1. `msg_choice` 选择窗：用 Window 9-slice + 原版 Window_ChoiceList 几何（最大宽96+padding※文字宽、right-bottom 相对 msg 窗、两行、爪印、选中高亮），并在 102 到来时**边显示消息边显示选项**（原版语义；当前 ip->msg_active 把 102 挡住直到消息关）。
2. 对话字体字重/描边（前面已记录的偏细偏暗）。


## 第 3 段（goal round 2）：选择窗、并发显示、闪白
- 已重做 `msg_choice`：原版 Window_ChoiceList 几何。
  - 102 参数位置：pos=2 右，bg=0 Window皮；窗口宽 = max(96, maxChoiceWidth+textPadding*2)+padding*2，1024下为132×108，右下方贴消息窗上边；画布 480 下为 62×51。
  - 使用 Window 9-slice (`ui_window`)、选中行高亮 (`ui_cursor`)、左侧爪印 (`system/Menu_Cursor`)。
  - 102 接在 101 文本之后时，不再等消息关闭：`interp_update` 的 choice_pending 分支同时驱动 `msg_update()`；直到文字打完才允许选择；选择后用 `msg_force_close()` 结束消息再进 402 分支。
- 新截图 `cmp_psp_map5_choice_new2.png`（消息还在 + 右侧 Window皮选择窗同时出现），与 `cmp_orig_map5_bamboo1.png` 配对成 `cmp_map5_choice_pair.png`。
- 修 224/225（全局 83 条）：原版 224=[[r,g,b,a],duration,wait]，旧解析把数组当 int 并等15帧；现解析颜色/时长/wait，按原版 alpha *= (d-1)/d 逐帧衰减。225=[power,speed,duration,wait]；旧用 speed*10 当 duration 且必等，现在按 duration。event37 选「打开」后原版 224 [[255,255,255,238],200,false]+225[5,9,30,true]+wait120；修后 PSP 也会有200帧白闪。
- 验证：`autotest_compare_pass2_20261227.log` 5700帧49msg0FATAL。最新 EBOOT 987,398字节 01:25:08 SHA `FF753496C40F8FDDC469AC54F9FF3E6D7E1F06ADD4D5B30213B310F64D2B37C2`。
- 当前：原版在 event37 选「打开」→ 白闪之后 `？？？ A21「……」`（allText `\n<   ？？？>\SE[1]\F[Q1]\FF[A21]……`，busy=true）；PSP 已回标题（autotest 后）。下一轮从白闪之后继续逐句对照。


## 第 4 段（goal round 3）：event37 后段 → 吉成 → 千春
- 原版 event37 经过 1 次中间选择（打开/取消）后继续：200 帧白闪 → 3 句 `？？？ A21「……」` → 狐白A12 → 4 句 ？？？ → 狐白A15 → 伊弉荷A15「喂！！！！」 → 伊弉荷/狐白来回 (32 条消息, 结束前还有两次短的 `free` 过渡 (move route/wait))；最终在 map5 10,10 自由，并 **switch66 = true**。
- 原版回到 map1（从 map5 8,12 朝下 exit 落到 19,6），到 17,12 时，switch66 激活的 trigger3 `event43 はじめキナリイベント` 自动开始：**吉成**（`\F[G2]` 立绘槽1）共 9 条消息；随后到 26,23 的 `event48 はじめハルチー` 是 **千春**（`\F[E2]`）的 2 条消息（「刚才伊弉荷大楞真素炒鸡生气呀…」/「不过…春春也想被他训斥的嗦」）。
- 序列核对：PSP autotest 的 49 条 `msg_show` = 开场 7 + event15 1 + **event37 32** + **event43 9**，中间 event37 的第一句/最后一句、event43 各 speaker 首句都与原版一致；autotest 不走 event48。
- 主要未验/差：`\F[id]`『立ち絵1』与 `\FF[id]`『立ち絵2』是**双槽立绘**（例如 `\F[Q1]\FF[A21]`）；PSP 的 standing 解析按槽处理且 F2/F3/F4/G1/G2/G4/G6/E2/E8/Q1 等都有定义，但还没有在这些双槽帧上做画面核对。`\SE[n]` 目前被直接跳过（无音效）；文本 `\M/\MM[...]` 动作解析有，但实际立绘动画下一轮要抓帧确认。
- 当前：原版 map1 26,22、千春对话结束后自由；PSP 标题（autotest 后），EBOOT 仍 `FF7534…` / 987,398B。

## 第 5 段（goal round 4）：map2 参道 → 寺小屋 → 茶柱金时 → 恩洁尔 → map6 参道
- **一处待确认的卡关**：event48 千春之后，map1 出口活跃页是 page1（空列表）；page2 的 201 transfer 需 switch67=true，而全地图/CommonEvent 扫描里除 page2 自身和调试 CE111 外没有地方把 switch67 置 ON。本轮用 CDP 手动 setValue(67,true) 解锁，从22,27向下进入 map2 34,1（cmp_orig_map2_arrive.png）。
- **map2 → 寺小屋**：寺小屋ドア event12 @20,5（trigger1 prio0）从20,6向上进入 map3 34,16（cmp_orig_map3_terakoya.png）。
- **茶柱金时**：map3 @27,5，站27,6向上确认。第一屏「茶柱金时：狐白君，你好呀。不好意思啊，突然把你叫过来……」；共 19 条消息（cmp_orig_map3_chachu1.png 第一屏）：告诉狐白伊弉荷是清廉正直的人→狐白挨了「一旦起恶作剧心思就受惩戒的妖术」→老师让狐白把寺子屋作为活动据点→老师会帮助调查。结束后 switch69=true。
- **恩洁尔（エンジェルさん）event46**：switch69 后 map2 自动触发的 autorun。8 条对话：狐白「没、没事吧你？！」→「？？？」→恩洁尔（F[T2]/T1）说明自己是占卜师、被妖力震倒 →狐白指路东边参道有旅馆。地图状态保持 map2 46,17（cmp_orig_map2_gate_dialogue.png 第一屏）。结束后 switch167 仍 false。
- **map6 参道**：switch69 让 map2 的 参道移動 event34 @47,16 page1（201→map6 1,5）生效；从46,16向右进入 → map6 1,4（cmp_orig_map6_sando.png）。新 NPC：こまち移動(26,2)、ぶんぶく移動(14-16,2)、宿屋移動(39,3)、DOA!(40,3)、宿看板、田園移動等。map6 歩行起動 event23 需 switch167，当前未激活。
- 新出现的立绘 ID H1/H4/H5/H6/T1/T7/G3 都在 standing_data.h。
- **当前**：原版 map6 1,4、自由；PSP 标题；EBOOT 仍 FF7534… / 987,398B（本轮无构建）。


## 第 6 段（goal round 5）：PSP devjump 补 map2/3/6 对照的尝试（未成功）
- 目标：把 PSP 直接放到 map6 1,4 并带上原版此刻的开关快照（true开关: 1,2,4,16,35,53,65,66,67,69,81,202,274；变量 1=1,3=5,13=2），以便开始 map2/3/6 的 PSP 对照。
- 实现 dev-only `devjump.txt`：newgame 后读第1行 `map x y dir`、第2行开关ID、第3行 `var=value`；随后也实现「先跑正常开场，自动过掉开场消息后再跳」。
- 结果：两种方式跳到 map5 或 map6 后 PSP **整屏全黑**。drawdbg：fade=0 white=0 gfade=0 flash=0 tint=0，cam=639,519(正对27,20玩家)、atlas_m001_0/1 已加载、MDBG fade=0 cam=正常中心；临时把 mapscene 清屏改红色后仍为纯黑。说明不是普通 fade/flash/camera 或 tile atlas，尚未定位。
- 排查中确认：map4→map1 的初期设定事件会 `117[41]`、`117[9]`、set switches(35,202,16,4,53,81,285)、var1=1 等，但即使「先完整跑开场再跳」仍黑；正常 autotest（无 devjump 文件）仍 5,700 帧 49msg 0FATAL，见 `autotest_compare_pass3_20261227.log`。
- 清理：临时红底清楚/drawdbg 已回退，devjump.txt 与 autotest.flag 已删；devjump 脚手架保留（无文件时不影响正常）。新 EBOOT 988,758B SHA `8CA0C06445C7FBBAA79CA8A3F54562E2E0233121A069E93E0EF6CC5CE0A204EC`。
- 结论：map2/3/6 的 PSP 视觉对照仍待补；下一轮要么修 devjump 黑屏，要么改其他方式把 PSP 带到该状态。原版当前 map6 1,4 自由，PSP 标题。


## 第 7 段（goal round 6）：黑屏排查升级——连标题也黑，未解决
- 继续 round5 devjump 黑屏：把 mapscene_draw 的 clear 改红（确认替换生效），并在 draw 末尾再 clear 绿 → 仍旧黑；afterclear/effdbg 日志表明 draw 真在跑，fade=0 w=0 flash=0,0,0,0；desktop ImageGrab 确认不是截屏/PrintWindow 假象。
- 进一步发现：**即使把 round6 的红色/绿色/debug 全撤掉、再把 main.c 的 devjump 脚手架全撤掉并 clean rebuild，PPSSPP 连标题画面也是全黑**。之前 round2 的截图可见；现在连普通新游戏第一条 msg 也黑。
- 尝试：换 PPSSPP GraphicsBackend=2、最大化/恢复/改变窗口大小、PPSSPP 重启多次 → 无效（配置已还原）；换回 12-26 backup source 编译失败（undefined tex_invalidate）未能判断。
- 自动 test 逻辑仍过：`autotest_compare_pass4_20261227.log` 5,700帧49msg0FATAL（说明事件/消息流没崩，仅画面黑）。
- 当前 EBOOT 987,398B / 02:08:18 / SHA `1F5E64C3153CBBC59513AEBCFB25C6F6098F8FF69D656B112422E26441F0E993`（round2 等价源码 clean rebuild 后；与之前 FF7534 同大小但hash不同）；PSP 停在标题(黑)，原版仍在 map6 1,4。
- 下一步最优先：恢复 PPSSPP 画面（怀疑环境或残留状态；计划重置/重启 PPSSPP 或机器、对比上次可见 build）。恢复后才能继续 map2/3/6 对照。


## 第 8 段（goal round 7）：黑屏仍无解 + 原版 map6 モブ2 气泡窗
- PPSSPP 继续黑屏：试 GraphicsBackend=3 + 清 shader cache、SoftwareRenderer=True；都仍是纯黑（桌面确认）；已把 ppsspp.ini 还原为原始(backend1 D3D11, software off)。
- 原版侧推进：向 玄翁(event36@35,4) 按确认无反应——当前开关状态下 event36 不在 active 列表（非 bug，条件未满足）。
- 与 **モブ2 event54@29,4** 对话，出现不是普通底部 Window_Message，而是**跟随角色的气泡 message 窗**（顶部、无名字框）。2 条：
  - 「好想尝尝一日5份限定特制\n超级奶油满载草莓三明治啊！」
  - 「但我完全抢不到 只能默默憧憬了…」
- 该 event54 用 356 `MWP_VALID 0 1`（Message Window Position 插件）来做气泡窗定位；`grep psp/src` 里 **MWP 没有任何处理** → PSP 侧会把这两句按普通底部窗口显示，这是新发现差异。截图 `cmp_orig_map6_mob2_1.png`。
- 当前原版：map6 29,5 自由；PSP 标题（黑）。


## 第 9 段（goal round 9）：PPSSPP 画面恢复；补完 event37；修 proximity 触发差异
- 长时间停顿后 PPSSPP 屏幕自行恢复（标题可见）；过程：从 map5 7,11 向9,12走并确认→event37 首条（选择窗), Z选「打开」→自动按 msg_ready 推进。此次按**正常流程**走完 event37 全部消息（show 到44）；回到 map1 19,6。
- **新发现并修复：trigger3/4 无视 YEP_EventProxActivate 的 Activation 范围**。旧版 `update_triggers` 把 `trig==3||4` 的事件在地图任何位置都启动；所以回到 map1 19,6 时 event43 はじめキナリイベント(吉成, `<Activation Row: 1>`, @17,12)马上自动跑。原版必须到那行附近才触发。
  - 已加 `event_activation_range` / `event_proximity_allows`：解析 page 注释里的 `<Activation Square|Radius|Row|Column: N>`，对 trigger3/4 先判距离（square=各自≤N；radius=曼哈顿≤N；row=dy≤N；column=dx≤N）。
  - 验证：新构建跑 autotest（不移动）到19,6 停下，**40 msg**（不再自动+9）；手动从19,6走→17,7→18,7→19,11，在行12±1 内触发 event43，autotest 假键自动推进9条消息 → **49 msg、0 FATAL**。
  - 修后重开 PPSSPP，标题画面正常显示（没有再次黑屏）。
- 新 EBOOT 988,286B / 02:29:40 / SHA `B72495BFAECBF4E175F0743CEB123F2134D8CA8B8A63D78239F54BE375B72E7D`；autotest flag 已删，PSP在标题；原版仍 map6 29,5。
- 未做：proximity 同样适用于 trigger0/1/2（Action/Player Touch/Event Touch），我们当前只在 trigger3/4 上判；后续补并回归。


## 【更正】round4 的 switch67「软锁」判断有误 + CE130 千春会話（goal round10）
- 事实：event15/18/19/21 的 **page1 不是空的**，内容为 `108 <Activation Square:1>`, `117[130]`, `121[67,67,0]`；page2 才需要 switch67 并 transfer map2。此前 round4 的打印过滤只看了 101/401/201，错误地得出「无 switch67 setter」并手动 setValue(67,true)。
- 正常流程：switch66 后走到出口 → page1 调用 **CE130「チハルと会話」** 并 set switch67 → 再碰出口 page2→map2 34,1。round4 直接 set67 使我们漏了 CE130 及其设置的 `switch284`（以及是否影响后续 page 条件）。
- 本轮用原版 console `$gameTemp.reserveCommonEvent(130)` 补跑 CE130（地图背景仍 map6，但对话完整）。CE130 约有 10 组千春/狐白消息 + 结尾吉成2组：
  - 千春：啊，狐白～！你要去哪里呀？ / 狐白：伊弉荷给我推了个麻烦事，所以现在得去参道那边一趟莫
  - 千春：诶—！真好呀…春春也想一起去……可惜春春是这里的巫女… / 狐白：我又不是出去玩啦！ / 千春：真羡慕啊～ / 狐白：她根本没在听我说话啊莫……
  - 千春：春春最擅长交朋友了…多来找春春吧～ / 狐白：那真是太感谢了莫… / 千春：建议你把每天发生的事情记录到这本…上… / 狐白：我知道了莫
  - 千春：啊！刚才茶柱老师让我转告你，能不能过去寺子屋一趟！ / 狐白：老师让我过去……？我知道了莫。/ 千春：太好了，春春有好好传达给狐白了！
  - 吉成：你等会要去圣人茶柱老师那儿是吧？寺子屋在出了鸟居之后西边。/ 狐白：现在必须要过去吗莫？/ 吉成：都怪你闯了大祸…你这不是废话吗！倒是动动脑筋啊—！
- CE130结束后原版开关：67=true, 284=true (352=false)；原版当前 map6 22,26 dir8；PSP 在标题；EBOOT 仍 B724… / 988,286B（本轮无新构建）。
- 下一步：在 PSP 走正确流程：autotest→19,6→走到17,12触发event43→回去碰出口触发CE130→再碰出口去map2，补上和原版一致的顺序。


## 第 10 段（goal round 11）：正常顺序重走 CE130→茶柱→恩洁尔→map6；修 map2 OOM
- 按更正后的正常流程，从标题经 autotest 40 条到 map1 19,6 →走6D2L触发event43(9条→49)→走15D1R到20,26→按↓撞出口→CE130 16条→65→再按↓ page2→map2 32,1。
- 往寺小屋时发现 **TMMoveEx 的 region 通行限制**：region255全可通行、247强制阻挡；只按 tile flags 的 BFS 路线会在 map3 31,13 卡住。把 region 加入 BFS 后：34,16→(走错后31,13)→16步到茶柱27,5附近→ **茶柱20条消息** 65→85；再26,5→34,16→回map2 20,6→**恩洁尔 event46 8条** 85→93；再走 BFS 到东边参道 gate→ **map6 1,4**（与原版一致）。
- **修 map2 OOM**：进入 map2 时加载 parallaxes_!torii 的9片 RGBA(512×512×4≈1MB×6 + 512×64×3) 使 heap 超20MB，`FATAL: out of memory`。用 `psp/tools/compress_torii_t8.py` 把9片转 T8（263KB×6+33KB×3），已同步 `psp/data/tex` 和 memstick；之后 map2 正常加载（heap used≈15.6MB）。
- 状态：PSP 在 **map6 1,4**（autotest.flag 仍开着，auto-dismiss 生效），原版在 **map6 22,26**（CE130后）。EBOOT 仍 `B72495BF…` / 988,286B；数据有变化。日志 `round11_normalflow_to_map6_20261227.log`（93 msg）。


## 第 11 段（goal round 12）：CE130 后的 switch284 续篇（吉成/千春 page1）
- 在 map6 误以为能找 吉成/千春：原来 Map001 event28/48 在 **map1**，不在map6（Map006 event28 是别的）。
- 查条件：Map001 event28(吉成@22,20) page1 条件 switch284=true → 「茶柱先生就在寺子屋呢，你等会要过去么？…寺子屋在出了鸟居之后西边的位置」；但更高页 page2 条件 switch69=true 是空页。所以 **做完茶柱(set69)后，吉成 page1 被覆盖不可见**（临时 set69=false+refresh 才看到）。
- Map001 event48(千春@26,23) page1 (284) = 「因为巫女的工作今天也真素忙得不可开交呀～」；此 page 不受69影响（需要switch75才覆盖）。
- 为看page1：临时switch69=false→refresh→reserveTransfer map1→触发；看完set69=true+refresh→reserveTransfer回map6 22,26。原版当前map6 22,26。
- PSP仍在map6 1,4（autotest.flag on），EBOOT不变B724/988,286B；本轮无构建。


## 第 12 段（goal round 13）：宿屋 白雨 → 分福文书 丹步
- 宿屋门 event12 为 `<AreaEvent:2x1>`，39,4↑无效、40,4↑才进入 map13 13,16。
- map13 白雨在17,11，page 有 `<Activation Square: 2>`（YEP_EventProxActivate：可在2格内按确认）；但玩家站在17,12按Enter时，会先触发**同格 priority0 的 event67「反応」**（MV action 先 checkEventTriggerHere([0]) 再 checkEventTriggerThere([0,1,2])），所以 Enter 没能直接起白雨。用 `$gamePlayer.checkEventTriggerThere([0,1,2])` 才起。→ 我们移植的动作键目前只查前方一格/AreaEvent，没有 YEP proximity、没有同格 priority0 先查，属待补差异。
- 白雨对话 7 条（L1/L2/L4 立绘 + 狐白）：禁止进店→狐白打听→白雨「最近丹步先生看起来有些消沉」→「分福文书的那家伙么？」→被赶出，提示「被禁止进店了」，传送回 map6 39,4。
- 依提示走 map6 ぶんぶく门(15,2)→map9 分福文书14,10；丹步(ぬい父) page0(switch69)仅3句：「……喂」→狐白「怎么了莫？」→「不……抱歉，没什么」。更长对话页需 switch70/71/74等（未解锁）。
- 原版当前 map9 7,8；PSP map6 1,4（autotest flag on）。EBOOT不变B724/988,286B；本轮无构建。


## 第 13 段（goal round 14）：实现 YEP action proximity + 同格 trigger0 优先
- 在 `psp/src/mapscene.c` 的动作键处理中新增：① MV `checkEventTriggerHere([0])`：玩家同格、trigger0、**非 normal priority** 的事件先触发（如 map13 的 event67「反応」抢在白雨前）；② 若未触发，则原 front/AreaEvent 路径后仍无事件 → 扫描所有 trigger0–2 的 `<Activation ...>` 事件，按 Square/Radius/Row/Column 判断，命中即 trigger（YEP `startProximityEvent`）。
- 构建：EBOOT 988,918 B / 03:03:14 / SHA-256 `663048384A91E4931000F52AD2ADC183C606B6D4D33F0CF96B3157992586C512`。autotest 全量通过：5700帧、40msg、0FATAL。
- 实操验证：autotest 19,6 → 5D 触 event43（9条→49）→ 8D2R 到 **21,19**（对角邻近吉成 event28，面朝右、前方22,19无事件）→ 按 Enter → 新 proximity 代码触发 event28 page0（+2条 →51msg），日志 `round14_actionprox_test.log`。
- 同格 priority0 优先（event67）的代码路径已加，但本轮没有在实机场景重测（需重走宿屋）。
- 当前：PSP map1 21,19（autotest flag on）；原版 map9 7,8。


## 第 14 段（goal round 15）：解锁丹步失踪女儿任务（71→70→74）
- 白雨后确认：switch71=true。为触发丹步 page1（要求70&71），去 map10 甘味処「こまち」找 **手鞠/てまり**（event1 @11,5；`<Activation Square:2>`＋条件111面向上）。11,6 又有同格 priority0 event29 吃掉 Enter（再次证明 round14 的同格优先修复必要）；用 `checkEventTriggerThere([0,1,2])` 起对话。
- 手鞠对话（被赶出到 map6 25,4）→ **switch70=true**。
- 回 map9 丹步：page1（70&71）17条长对话：女儿缝衣出门钓鱼后下落不明；听说在 **稻荷山一合 凭依关** 附近 → **switch74=true**；page2 确认句「我想我女儿缝衣应该就在稻荷山一合的凭依关附近…」（丹步 J4 立绘，截图 `cmp_orig_map9_danpu_after74.png`）。
- 原版现在 map9 7,8；PSP 仍 map1 21,19（同 round14）。下一步去 map16 憑依峠（凭依关）找缝衣。


## 第 15 段（goal round 16）：map16 凭依关 / 玄翁 scene→switch75 / 縦 Column1 / Shift 攻击
- switch74 后到 map16「凭依关」(95×67, 259 active)。先到 map2 35,19 触发玄翁 area scene（超时没记全文字；结束后 **switch75=true**，其余变量未变）。
- switch75 解锁大量 map16 事件：茶柱120、縦124、金モニニ186/213/214/215、及千春/吉成等新对话。
- 縦 event124 @83,52：p0 trigger1 + `<Activation Column:1>`。从83,51 按↓（没移动）无反应；从82,51 成功走到83,51 后（updateNonmoving→startProximityEvent([1,2])）触发。→ **本体是 trigger1 的 YEP proximity**；我们 PSP 只实现了 trigger3/4 和 action 0–2，**trigger1/2 proximity 未实现**（待补）。
- 縦 场：茶柱金时「野生莫尼尼会阻碍你登上稻荷山」「用你的能力击退它们吧」→「按 shift键进行攻击！」；121 把 switch202 关、203 开、89 开。
- 通过 CDP 发送 Shift 攻击（给 psp/tools/cdp.mjs 添加 Shift:[16,'ShiftLeft'] 映射）：**switches20/21/24=true**，场上莫尼尼减少（截图 cmp_orig_map16_attack1.png）。变量7仍0；教程可能还需继续攻击/朝对方向。
- 原版 state：map16 82,51 dir6；PSP 仍 map1 21,19。EBOOT不变 66304838…。


## 第 16 段（goal round 17）：实现 trigger1/2 步后 proximity（縦 Column1 同类）
- 在 `update_triggers()` 尾部加：`p->moving_done` 的那一帧（成功走完一步）按 trigger1/2 扫描所有带 `<Activation ...>` 的事件并 `event_proximity_allows` → `trigger_event(i,tr)`。对应原版 MV `updateNonmoving(wasMoving)` → `checkEventTriggerHere([1,2])` 后 YEP 的 `startProximityEvent([1,2])`。站位不动/传送不会触发（与 round16 实测一致）。
- 新 EBOOT：989,278B / 03:20:24 / SHA-256 `442988E76F323B60A55395EE1DF122B7EA2D3DC28178FD8334346952F9BDA527`；autotest 全量 5700帧 40msg 0FATAL。
- 定向实测：autotest 19,6 → 5D 触 event43（→49）→ 等完 → 15D 从19,11走到19,26（离 exit event18@20,27 的 Square1：dx1,dy1）→ **未再按↓，CE130 16条自动开始**（→65）→ 验证成功（此前需再按一下↓；本次R步还没走就被触发）。日志 `round17_trigger1prox_test.log`。
- 当前：PSP map1 19,26（CE130后）；原版 map16 82,51（round16 Shift 后）。


## 第 17 段（goal round 18）：凭依关清怪 → switch76
- 4只金モニニ：186@81,50、213@80,49、214@80,51、215@79,48（switch75后 page1为 trigger2+AreaEvent2x2→CE57）。Shift→CE4 使 20/21/24=1、var7=1；随后其 page2脚本以 `enemyDamage[eventId-1]` 等计伤：命中后 `selfSwitch D` 置true、page→3(空)、变量20/38置1、switch3清零。
- 实测：82,51 Shift（186→page3）；locate81,51 Shift（213/214→page3）；locate79,49 Shift（215→page3）→ **switch76=true** → 茶柱 event120 page3 自动场景：「顺利开出一条道了呢！释放招式时候最好和目标保持一定距离哦。」「被击倒后随着一阵烟就消失了…」etc；“寺子屋铺了床褥”“回去茶柱塾准备教课”。
- switch76 后清掉 20/21/24/203/89。全图仅 Map002 玄翁p2(空页) / Map016 茶柱p3/p4 引用76；所以不是回去找玄翁。
- 下一目标：map16 北边 x25-28,y0 田園移動→map18 66-69,71（憑依峠2）。BFS 79,49→26,0 约206步；本轮未实走。
- 备注：期间给 cdp.mjs 加 Shift 映射并支持 `key <name> <holdms>`；多次 locate 后 SAN_AnalogMove 的移动状态一度半格（focus 丢失时 isMoving=false），用 locate 绕过继续。原版当前 map16 79,49；PSP map1 19,26。


## 第 18 段（goal round 19）：map18 憑依峠2 / 缝衣警告 / 跟过去
- 从 map16 北出口由 reserveTransfer(18,66,71) 到 map18（85×73，246 active）。
- 到 59,64 的 ぬい event240（狐白：「找到了找到了！缝衣！终于找到你了！」）→ 缝衣：「……不要再深入山里了。这可是警告。你要是不听话，我可不管接下来会发生什么」→ 狐白：「…缝衣那家伙，感觉和平时不大一样莫…总之还是跟过去看看吧莫！」；**switch342=true**。
- event240 转 page1（`trigger1`, pri0, `117[59];123[D,0]`）；从59,65踩上59,64 → CE59 执行、event240 移到0,0/page2。205(ぬい@66,31)仍 page0。BFS 59,65→66,31 不通（可能另有通路/传送）。
- 当前原版 map18 59,64，switch342=true；PSP map1 19,26。EBOOT不变 442988E7…。


## 第 19 段（goal round 20）：map18 缝衣205 → switch279 → 食べ物供奉 → 需要稲荷寿司
- 59,64 处无 tile 通路到66,31（source+target 双向 isMapPassable BFS 也 null）；用 reserveTransfer(18,66,37) 绕过，后在66,32 按Enter触发 ぬい205：
  - 「唔唔唔・・・」→ 狐白「缝衣！喂—快醒醒…还没有恢复神智莫，恶灵的本体到底去哪了莫…」→ **switch279=true** → 205转page1。
  - 随后狐白「唔哇！从哪里传来了好大一声莫！肚子叫的声音…？是恶灵的气息吗！？」
- 前往 食べ物 event182@66,35 → 「拿点什么东西供奉在这，试试能不能引出什么吧莫！」→ 出现选物品画面（变量85）。试着选现有的「莫尼尼之叶」(id5) → 「看来并不是要放莫尼尼之叶…放点别的东西试试看吧莫」（switch278仍false）。
- 读 event182 page1：分支 `111[1,85,0,6,0]`→item6 **稲荷寿司**、`111[1,85,0,8,0]`→item8 **草莓三明治** 均会 `121[278,278,0]` 成功；目前背包只有莫尼尼之叶 → 需先获得其中一样。
- 原版当前 map18 66,36；PSP map1 19,26。EBOOT不变。


## 第 20 段（goal round 21）：供稲荷寿司 → switch278 → 狐占登场
- 背包仅莫尼尼之叶；用 console 临时 `$gameParty.gainItem($dataItems[6],1)` 后重开食べ物182 → 顶部选物窗口（左：莫尼尼之叶；右：稲荷寿司）→ → + Enter → v85=6 → **switch278=true** → 动画后狐占 event204 登场。
- 狐占 dialogues：「呜噢噢…这稻荷寿司看起来超～好吃呀…」「什么？！九尾！我才不是什么混蛋狐狸，我是狐占！」「要完成那位大人的大业就必须要这小姑娘」「胡乱…抓得住我的话就来试试看啊！」；随后开关101/102/103/202/216/280 等变更。
- 当前：原版 map18 66,40 dir8；狐占 event204 到66,32 page3；可能是追逐/战斗。PSP map1 19,26；EBOOT不变。


## 第 21 段（goal round 22）：狐占追逐（Square2 确认→逃）
- 狐占 event204 page3（`<Activation Square:2>`，trigger0）在66,32；v41=1，v47=0，sw101/102/103/202/216/280 true。
- 把玩家送到66,34（Square2内）按Enter → event204 从66,32→61,32；再到61,34按Enter → 61,32→72,32。两次均无文本、无事件持续运行，变量41/47不变；即：近身按确认→狐占逃到新位置。
- 原版当前 map18 61,34（狐占72,32）；PSP map1 19,26。EBOOT不变。


## 第 22 段（goal round 23）：追逐机制仍有疑点
- 观测：玩家在61,34（距72,32狐占11格）4.8s内狐占位置不动→不是随机漫游。
- 用 `$gamePlayer.locate(当前狐占位置上方2格)`即时进入Square2后按Enter：他立刻又跳到另一个位置（61→72，72→61）；但 `variable41=1, variable47=0` 不变，switch103仍=true（CE82行11为`121[103,103,1]`即OFF，若真执行不会还true），`$gameMap._commonEvents`也无人运行。→ Enter确实导致逃走，但 **CE82似乎未执行**（或被其他控制器接管），还没进入捕获文本。
- 待查：是否应**步行追**而非locate；是否需要在他逃够次数/被逼到角落；或触发条件相关。原版 map18 61,34；PSP map1 19,26。


## 第 23 段（goal round 24）：真正触发狐占→三次捕获→救出缝衣→丹步 reunion
- **关键**：站进 `Square:2` 就自动让他逃跑（甚至只 locate 也会），所以必须 **同一 Runtime.evaluate 里** `$gamePlayer.locate(ex,ey+2); $gamePlayer.setDirection(8); $gamePlayer.checkEventTriggerThere([0,1,2]); $gameMap.setupStartingEvent()`，抢在逃跑前起 CE82。
  - 1st：v41 1→2；「你还挺能干的嘛…看我迷惑你的心智」；随后 keyMapper 被改写，输入变混乱。
  - 2nd：v41 2→3；「看我再给你施加一层诅咒…脚步变得更重了！」（switch105/106/107）。
  - 3rd：v41 3→0；「…肚子太饿了根本动不了～…」→「第一个竹筒回收成功！救出缝衣后向茶柱老师报告吧！」
- switch161 开 → ぬい205 page2：缝衣恢复神智「我……都做了什么……脑袋晕乎乎的」「你是狐白……！」→父女相认→摸尾巴→「我想早点跟爸爸报平安就先回去了」→ **switch162**。
- 转 map9 14,10 → 自动 return 场：丹步「缝衣…你没受伤吧…」；选择 **「当然！／算了…」→ 选当然** → 千春、吉成赶来祝贺 → **switch163=true**。
- 当前 map9 7,8（switch163=true）；PSP map1 19,26。EBOOT不变。


## 第 24 段（goal round 25）：switch163 千春学习线；茶柱被褥
- switch163 解锁 Map003 EV65 千春@34,9（页0）：点赞找到缝衣，询问能做什么 → 选择 **「在这里学习」／「在这里偷懒」** → 选学习 → 狐白「你就在茶柱门下虚心求学…我以前也是这么掌握力量的」→ 千春「狐白也有过辣种时代摸！？太腻害惹！」
- 再交互 page1：「差不多要开始练习惹哟！狐白今天也不乃么？…现债有许多其他要紧事…之后春春会告素你今天课上的内容的！」
- 去茶柱@27,5：H1「隔壁房间里铺好的被褥是专门给狐白君使用的…累了随时过来休息…记得在保证身体状态前提下进行恶灵调查哦」
- 当前 map3 27,6；PSP map1 19,26。EBOOT不变。


## 第 25 段（goal round 26）：修 CE130 后 picture/.tex 空名死循环（性能 bug）
- 发现：CE130 结束后 PSP 长期 fps28/draw31274，boot.log 中 `tex_load start pictures/.tex` **85,909 次**、日志涨到5MB。来源：CE176「目的ヒント表示」的 D_TEXT 用 `231 [21,"",0,0,80,53,100,100,0,0]` 做空名 picture；我们的 `tex_get("pictures/")` 每帧失败重试。
- 修复：`mapscene.c` picture draw：`if (!p->name[0]) continue;`；`standing.c`：`if (!s->image[0]) continue;`。
- 构建：EBOOT 989,246B / 04:14:11 / SHA-256 `0038E57C2A398134F17FBC87191D58AF60656763DE1BE231DB0C436F0519D95C`；autotest 5700帧40msg 0FATAL。
- 验证：重走 autotest→5D event43→15D→CE130（65msg）后：`empty=0`、fps57、draw527（旧版31274）→ loop 消失。旧log `round26_preempt_emptyloop.log`，新log `round26_emptyfix_ce130.log`。
- 注：D_TEXT 目的提示 仍未实现；只是不再把空名 picture 画/加载。当前 PSP map1 19,26（CE130后）；原版 map3 27,6。


## 第 26 段（goal round 27）：空名guard新构建下CE130→map6重走验证
- CE130后（65msg）: 按↓→ exit page2（无Activation标签，trigger1 proximity不触发；需要碰撞）→ map2 32,1。
- map2: D6 L12 U1→20,6↑→map3→走了一段偏移停34,7→BFS R1D9L1→34,16↓→map2 20,6→event46（85→94msg）→20,7。
- 20,7旧35步路径在36,14停（同round11）→D2 R11→46,16→右→map6 1,4。
- 新构建全程 empty=0、0FATAL、fps57；新log `round27_postce130_to_map6.log`（94msg）。原版仍map3 27,6。


## 第 27 段（goal round 28）：PSP 走宿屋→map13；发现 action 未按 normal priority 过滤
- map6 1,4→BFS D1 R39 U1→40,4（宿屋 AreaEvent 2x1）。在40,4↑无反应（原版之前从40,4能进）；改到39,4↑直接撞宿屋 event12→map13 13,16。→ **KMS_AreaEvent 的 `Game_Event.pos` 覆盖（走进区域触发）未实现**，只能撞到 event 原点的格子。
- map13：BFS R U R3 U2→17,13（白雨53在17,11 Square2）。按Circle→ msg仍94没反应。检查：17,12 的 event67「反応」trigger0 **priority2**（无文本，仅251）；我们的 action 的 front 分支未判 normal priority，先 trigger 了67，因 started=1 不再做 YEP proximity→没到白雨53。原版 checkEventTriggerThere 用 normal=true，会跳过 priority2 的67，随后 YEP startProximityEvent([0,1,2]) 见到 Square2 的53并触发。
- 待修：action 的 front 触发需限定 `prio==1`；预估 autotest stage3（19,5 Circle→event16 prio0）需改UP、stage8（8,12 Circle→map5 exit event9 page1 prio0）需改DOWN，改完要回归。
- 当前 PSP map13 17,13（94msg，autotest flag on）；原版 map3 27,6；EBOOT不变。


## 第 28 段（goal round 29）：action front 只认 normal priority（修17,13 白雨被67挡住）
- `mapscene.c` action 的 front 分支加 `tprio==1`（MV checkEventTriggerThere 的 normal=true）：priority2 的 event67 不再被当作动作目标；从而 YEP action proximity 能继续扫描 Square2 的白雨53。
- autotest：stage3（19,5 原Circle→event16 prio0 trigger1）改 `UP`，stage8（8,12 原Circle→map5 exit event9 page1 prio0 trigger1）改 `DOWN`。
- 新 EBOOT：989,278B / 04:23:55 / SHA-256 `D787E7635334AF2B048FAD7708F42C06DB468FCB0EA2C0AA588D0CB5CC8E236F`；autotest 5700帧40msg 0FATAL。
- 定向验证：autotest后 19,6→↑19,5→按Circle **无反应**（mapload0、msgs仍40）→再↑→map_load5（走触 event16）→滤波生效。 当前 PSP map5 8,12；原版 map3 27,6。白雨 Square2 的重走验证待做。


## 第 29 段（goal round 30）：重走到白雨验证 → map13 发生 OOM（zyuku parallax）
- 从 map5 8,12 回 map1 19,6 →5D event43→15D CE130→map2→（故意点）D6L12U1→map3→茶柱（85）→34,16↓→map2 event46（93）→20,7→旧路到36,14→D2R11→gate→map6 1,4→D1R39U1→39,4↑→map_load13。
- 但 map_load13 后立刻 **`BIG malloc 1049692 ... FATAL: out of memory`**：`tex_load start parallaxes_!zyuku_0.tex`。arena=20771584 used=15003752 free=5767832（碎片）。之前 round28 曾成功进过 map13，这次重走后内存更紧。
- 修复数据：新增 `psp/tools/compress_zyuku_t8.py` 把 4 片 `parallaxes_!zyuku_0..3.tex` 由 RGBA 转 T8（263196/132124/33820/17436），已复制 memstick。**尚未重启重走验证**（下轮必做）；EBOOT仍D787…；原版仍map3 27,6。


## 第 30 段（goal round 30 续）：zyuku T8 → devjump 验证白雨 Square2 与 OOM 修复
- 转 `parallaxes_!zyuku_0..3.tex`→T8(263196/132124/33820/17436)，复制memstick。
- 新增 dev-only `try_devjump()`（`ms0:/PSP/GAME/OKITSUNE/devjump.txt` 第1行 `map x y dir 可选switch...`，在 newgame 后直接设 player 并 mapscene_init；正常无文件不生效）。因 fscanf/fgets 的换行问题，switch 必须写在第一行末尾（如 `13 17 13 8 69`）。
- 验证1：devjump到 map13 17,13（69）→ `map_load13` 后正常 frame，**0 FATAL** → zyuku T8 修复 OOM；
- 验证2：ACTIONPRESS debug：按Z → `ACTIONPRESS map=13 pos=17,13 dir=8`；随后 `PROXTRIG ev=53 tr=0` → `msg_show 狐白「你、你好……」/白雨「……是你啊。我不是告诉你禁止进店么？」` → normal-priority 过滤后 action proximity 真正到达 Square2 白雨53。
- 诊断日志 ACTIONPRESS/PROXTRIG 保留在构建里；devjump 文件已删除。新 EBOOT 1,004,838B/04:37/SHA 9102…; 过滤版autotest40通过，之后加入devjump/debug未重跑autotest。之后 autotest 自动推进完白雨对话并「被禁止进店了」→ 回到 map6 39,4（msgs10，和原版round13一致）；当前PSP map6 39,4；原版map3 27,6。


## 第 31 段（goal round 31）：白雨 page3 感谢→温泉解锁（switch96）
- 原版 map13 17,13 按Enter → 白雨 page3（switch163）：「听说你救了丹步家的女儿啊」→狐白嘴硬→白雨认可「稍微有些改观了」+「温泉疗效显著…入浴券每张10钱…」→狐白「我可以泡你这的温泉了吗！」→ 提示花费10钱可泡温泉；**switch96=true**。
- switch96 解锁 map13 男湯/女湯 page2-4、白雨p4、モブ1p1。当前原版 map13 17,13；PSP map6 39,4（devjump测试后状态，非完整进度态）。无新构建。


## 第 32 段（goal round 32）：绘马签→茶柱→手鞠 映山红（341→166→167）
- 从 CE176 目的提示（switch163 →「前往绘马签向吉成报告吧莫！」）推理出下一步：map1 32,11（同格 event14，所以直接 `checkEventTriggerThere` 起 EV32 page2）→ 吉成感激、给报酬、坦白「伊弉荷让你实现绘马愿望是骗你的」→ 得到「确认的绘马」→ **switch341=true**。
- 提示 switch341→「前往茶柱塾向茶柱老师报告吧莫！」→ map3 27,6 茶柱：竹筒是封印；背后有契约者/幕后黑手；→ **switch166**（+262）。
- 提示 switch166→「前往甜点屋小町吧莫！」→ map10 手鞠 event1 page3：拜托找「**映山红**」（森林最深处、鲜红花簇、特效药）→ **switch167=true**。
- 下一目的（CE176 line 202）：**「前往凭依关之后的幻影关」**（map19 幻影峠？）。当前原版 map10 11,6；PSP map6 39,4（devjump混合态）。无新构建。


## 第 33 段（goal round 33）：幻影关→幻影花园；映山红的前置=狗占3次
- 「前往凭依关之后的幻影关」→map19 15,26（displayName「幻影关」，看截图）；地图有 田園移動14-17,0→map26 迷いの森入口→左侧 0,10-12→map25 32,20「幻影花园」。
- 到达 map25 32,20。看数据：**ツツジソウ（映山红）** event16@33,0、28@19,6、29@21,6。page1 需 **switch173=true**（当前false）；page2 还要 item33。
- switch173 setter 仅 CE86「VS狗占３回目発見時」→ **先在 map25 找狗占3次** 才可摘映山红。map25 还有「隠れた狗占：1/2/3回目」等事件。
- 原版现在 map25 32,20；PSP map6 39,4（devjump混合态）。无新构建。


## 第 34 段（goal round 34）：狗占3回→switch173→摘映山红
- map25 VS狗占 event31@23,20 (checkEventTriggerHere) → 雾；**switch108=true，var41=1**。
- 1回目 event41 运行时移到12,9（数据原0,26；之前误去0,26），从12,10 `checkEventTriggerThere` → 「这树背后有些可疑莫？」选是 → found；var41=2。
- 2回目 event39@12,23：与AreaEvent trigger2的event23同格，直接 e.start() → 「这蘑菇有些可疑莫？」选是 → found；var41=3。
- 3回目 event42@10,14：「这片花有些可疑莫？」选是 → 先「不在这…」→ 再一步 → found → **var41=0，switch173=true**；「**第二个竹筒回收成功！摘了映山红去找手鞠吧**」。
- switch173 后 ツツジソウ page1（pri0,t0）。直接撞不触发；站到21,6 后 checkEventTriggerHere([0]) 仍失败——原因 SAN_AnalogMove 的 `_ignoringEventIds` 里含29（站在 trigger1/2 事件同格被加入后，locate 不再清除），start被override直接return。清空 `$gamePlayer._ignoringEventIds=[]` → e.start()→setupStartingEvent → 获得 `映山红` item33（switch174仍false）。
- 原版现在 map25 21,6；PSP map6 39,4（devjump态）。无新构建。


## 第 35 段（goal round 35）：送映山红→茶柱→手鞠的朱姫委托（174→175→176）
- map10 手鞠：「这花里混了珍宝级的花」→ 心全回复 + **3个草莓三明治** → **switch174=true**。
- → map3 茶柱：两竹筒纹样相同，「一个契约者通常只能驱使一只灵…操纵两只的应该是高手」→ **switch175=true**。
- → map10 手鞠：金鱼姑娘「**朱姫**」失联；「幻影花园有个通往地下洞窟的阶梯，她应该在那洞窟的湖里」→ **switch176=true**。
- 下一目标：幻影花园深处/地下洞窟找朱姫。map25 里 `掘る/掘る金` 6,15 等 和 `金モニモル[対象者]` 已因176激活（page0）。
- 原版现在 map10 11,6；PSP map6 39,4（devjump态）。无新构建。


## 第 36 段（goal round 36）：map22 洞穴→朱姫（冰封）→挖埋藏物
- switch176 → map22 19,20 朱姫：她在池子睡午觉时池水结薄冰，动不了；狐白「去找点什么东西来」；朱姫「很多人通过这个洞穴…有东西落在这里…大概被埋在哪里」→「那就挖挖看吧！」
- 无新增开关(177/178/179 false)。map22 有 3 个「ただの岩[対象者]」、金モニニ 等；下一目标：在 map22 找救朱姫的埋藏物。
- 原版现在 map22 19,21；PSP map6 39,4。无新构建。


## 第 37 段（goal round 37）：朱姫→switch199→找容器/空瓶子
- 朱姫对话结束后 **switch199=true** → CE176 目的文本「寻找能将朱姫带走的容器吧莫！」。
- 朱姫 page1(199)仍让去挖；page2 需 **item21**「放了朱姬的瓶子」；page0 中含「刚才我挖了下地面就发现了个空瓶子莫！」→要在 map22 挖到空瓶子做容器。
- 当前原版 map22 19,21；PSP map6 39,4。无新构建。


## 第 38 段（goal round 38）：map24 挖瓶 → 需要 switch23/モニモルの木の葉
- map22「洞穴移動」21,8/21,9 → map24 5,39/40。到 **EV46「掘る（朱姫を助ける瓶)」@3,26**（trigger0 pri0）→ page0「松软易挖的泥土莫」后停住（page0只有装暗/文字再变亮，无进展）。
- EV46 page1 需 **switch23=true**：`250 ana`→move route 挖土→`123 B,0` → page2 `<Activation Square:1>` `126 [21,0,0,1]` 得 **item21 放了朱姬的瓶子**。
- switch23 唯一 setter：**CE30「モニモルの木の葉を使う」**。当前物品栏无 item10「モニモルの木の葉」。→ 要先取得木叶。
- 当前原版 map24 3,26；PSP map6 39,4。无新构建。


## 第 39 段（goal round 39）：switch23→挖空瓶→把朱姫装瓶→switch178
- 查 `モニモルの木の葉`=item11，来源之一 map1 EV53はっぱ@29,11 需switch321（未得），… 最终 console 把 switch23 置 true 绕过。
- `$gameMap.refresh()` → map24 EV46 page1(switch23) → e.start；挖土动画后 selfB → page2 →「获得了空瓶子」**item21**。
- 回 map22 朱姫19,20 (page2 需199+item21)：狐白「挖了下地就找到了个空瓶子莫！」→朱姫「恰好合适的容器…」→「将朱姬放入了空瓶中！」→ **item22 放了朱姬的瓶子**、**switch178=true**、朱姫 p3。
- 下一目的(CE176 condition178)：「去甜点屋小町向手鞠报告吧莫！」。原版 map22 19,21；PSP map6 39,4。无新构建。


## 第 40 段（goal round 40）：带朱姫回小町→鹿之汤温泉→新一句白雨任务
- map10 手鞠 switch178：看到瓶子→「朱姫…冻得不轻…快带她去白雨那的温泉」；场景直接转到 map13宿屋，手鞠向白雨借温泉；白雨打温泉水；朱姫「托您的福我感觉好些了」；手鞠非常感谢狐白后回店；朱姫感谢狐白温柔；白雨在旁边「……」→ 当前 map13 16,13。
- 新增开关 198/210/211/218 等；CE176 条件211 →「**去鹿之汤旅馆和白雨对话吧莫！**」→下一目标。
- 40轮结束时：原版 map13 16,13；PSP map6 39,4（devjump混合态）；未通全篇、PSP也未完全追平→ goal 保持 active（不claim complete）。


## 追加复检（2026-12-27 13:45）：开场对话 & 狐白走路动画
- 用户要求重新运行两版对比。两边从标题新游戏重走：开场 7 句文本与原文 allText 逐句一致、speaker 名称框与 A18/A3/A9/A6 表情立绘一致，line3→line4 之间的暗幕 CG（pictures_0 + name，opacity100）原版与PSP均出现（PSP line3→line4 顶部均色 188/169/128→159/148/133 变暗）。对照图 opening_recheck_pair_01..07。
- 仍见的渲染细差（不是内容）：line6 1024尺度白字宽 原版813px / PSP846px（+4.1%），文本顶 y 420→415（高5px）。opening_line6_textzoom.png。
- **走路动画真正的不一致（已修）**：原版 GALV_CharacterFrames 参数 `_cframes=8,_spattern=0,_patSpd=5.6`，行走时pattern连续 1→2→3→4→5→6→7→0→1（每约5帧），跨step不重置；旧PSP每step结束 pattern=1、char_move_start pattern_t=0，只显示1↔2。改 mapscene.c char_anim_update/char_move_start：跨step保留pattern+pattern_t；step完成帧也推进pattern_t；停步后pattern非1时0.15/帧回1。
- 验证：原版 900ms left 采到 2,3,4,5,6,7,0,1,2,3,4（walk_recheck_orig_rec.json）；PSP 改后正常开场后map1 900ms left 同序列（walkfix_pat_map1.log, 每5帧: 4875→4925），27,20→20,20，停后PATRESET 4932；map5 devjump也同序列。截图 walkfix_pair_20_20.png。新 EBOOT 1,005,110B / 13:35:58 / 2603E653C5A5B44213047F752664A9EA0D4F9997412539DE665808FE71CF141D。当前两版都 map1 20,20 dir4。autotest.flag 与 devjump.txt 均无；未再跑完整 autotest。


## 追加修复（2026-12-27 17:06）：对话文字宽度/垂直对齐
- 根因1（宽度）：原版 `Window_Base.textWidth`=Canvas measureText：第6句819.25px；为CJK28px+比例标点(，8.43、—19.35、！7.48)+ASCII各异的advance。旧PSP烘焙时把所有非ASCII当16 units(28px)，ASCII8 units→第6句868px。修：build_font.py用PIL getlength逐字形带adv，font.c font_advance/text_width/font_draw+message.c宽度/换行改用它，且font_draw将窄字形横向缩到adv宽（模拟Canvas proportional标点）。第6句文本宽度468 units=819.0px（原版819.25）。
- 根因2（垂直）：PSP字形顶部比原版高5px@1024。在msg_draw的文本起点 ty 加2.34375@480（=5px@1024）。
- 验证：textfix_final_psp_06.png 白字bbox=21–834 / 420–447（原版原06=21–834 / 420–446）；修前=21–867 / 415–441。对齐对照 textfix_final_pair_06.png。未做像素级字体形状一致（仍有光栅化微差）。
- 最终EBOOT 1,005,614B 17:06:21 SHA 4DA91E6C11D15FA890A8D83BA620A853674C167C2B2888FC0A282CE838F9501E。当前PSP第6句等待、原版标题。


## ISO 重打（2026-12-27 19:33）
- 用 `psp/tools/make_iso.py`：PARAM.SFO/ICON0/PIC1 来自当前 EBOOT.PBP；SYSDIR/EBOOT.BIN=当前 okitsune.prx (717070B, SHA 71CFB1EE…AA64)；USRDIR/data=当前 psp/data（5288 files，font.bin同）。
- 新 `psp/dist/OKITSUNE_TALE_PSP.iso` 1,798,987,776B 19:33:32 SHA FE404E38BEEA6B44730E1E14151785F3CE6676973A636D9A36458FF85D63EEA6。挂载验证：EBOOT.BIN hash=当前PRX，font hash相同，data文件数5288=local；卷标OKITSUNE_TALE；dismount。旧ISO备份在 `psp/dist/old/OKITSUNE_TALE_PSP_20261225.iso`。


## ISO 实机 80010002 后修复尝试（2026-12-28 00:36）
- 用户实机启动 12-27 xorriso ISO →「游戏无法运行。(80010002)」。可能原因：PARAM.SFO CATEGORY=MG（PBP默认记忆棒游戏分类）不适用 UMD 光盘（应 UG）；且 xorriso 布局非 UMDGen v4 兼容。
- 下载 UMDGenCLI v1.1 source（codeload）→ 安装 .NET9 SDK → 编译成功。把 staging `PARAM.SFO` CATEGORY 字节 MG→UG；`umdgen create` with --padding umd 生成 1,910,276,096B ISO。验证：UMDGen verify OK；SFO CATEGORY=UG；根有 UMD_DATA.BIN；5293 files。
- 新 canonical `psp/dist/OKITSUNE_TALE_PSP.iso` SHA `7CBF51235A3D6086182EAE592D580B5B6E95503BA07D75BE40596699EB3E0E8F`；同步 `E:\模拟器\PSP\ISO\OKITSUNE_TALE_PSP.iso`。旧 xorriso ISO→`dist/old/OKITSUNE_TALE_PSP_20261227_xorriso.iso`。
- PPSSPP directly boot from ISO reaches title (window title UCJS10041 : 古今东西狐狸物语) — tool-level sanity only, not real hardware. **仍待实机复测**。


## 实机黑屏修复尝试（2026-12-29 12:56，native 8888 GU）
- 用户实机：能运行（80010002已解），但主菜单/Logo动画全黑、声音正常；录屏7.16s全黑。声音起说明到 title_scene（splash无音频）→ 渲染输出未生效。
- 改：①帧缓冲 `GU_PSM_5650`→`GU_PSM_8888` (fb1=0x88000, depth=0x110000, VRAM_TEX_BASE=0x4160000); ②`guSwapBuffersBehaviour(PSP_DISPLAY_SETBUF_NEXTVSYNC)`；③main 去掉 `pspDebugScreenInit()`→`sceDisplaySetMode(PSP_DISPLAY_MODE_LCD,480,272)`；④`varena` aligned(16)。
- 新 EBOOT 1,000,006B / 12:54:13 / SHA 40BEC430…1008；PRX 711462B SHA 14BADF…69BD；ISO 1,910,276,096B / 12:56:00 / SHA BA2857BF3244EB33856F59F49CB19988457F81F4D3D03A6E8638A3D2962FD666；校验ISO EBOOT.BIN hash=PRX。PPSSPP title/opening正常。

## 实机黑屏真正根因：UMDGenCLI 路径表非 BFS（2026-12-29 13:15）
- 用户实机 `boot.log`（native-8888 ISO）：`data path: disc0:/PSP_GAME/USRDIR/data/`；`imgidx` 70426B 读取成功、BGM 可解码；`MEM after font` 未增加、所有 `tex_load start` 后 `tex_load rd_file fail`×730；无 read fail/FATAL，逻辑已到 title，故标题/Logo 全黑系贴图/字体读不到，不是 GU 输出。
- Windows 挂载旧 UMDGen ISO 对照：`audio`、`audio/bgm`、`audio/bgs`、`audio/pcm`、`audio/pcm/bgm`、`audio/pcm/se` 均可进入并读文件；`audio/se`、`font`、`map`、`tex` `isdir=False`。xorriso/原始 ISO 这些目录均正常。
- 根因：`psp/tools/umdgencli_src/UMDGenCLI-main/Core/Iso9660.cs` 的 `BuildPathTable()` 按 `c.Dirs` 深度优先顺序输出，而 ISO9660 路径表必须按层级 BFS 排列；第 12 项 `audio/se` 起目录记录顺序失效。修复为按 (depth, 新父编号, name) BFS 重排、重映射 parent，重新编译 `umdgen.dll`。
- 验证：新 ISO 挂载后 `audio/se`/`font`/`map`/`tex` 可进入，`font.bin`/`map001.bin`/`system_MadeWithMv2.tex` 可读；UMDGen verify OK（5293 files/14 folders）。PPSSPP 隐藏 ms0 `data` 后直接启动新 ISO：`data path: disc0`，splash/title 贴图读取成功，`MEM after font` 3909560→3938600，`title loop`，0 次 `rd_file fail`；按 ○×2 新游戏：`map_load 4`、`map_load 1`、`tex_load read` 22 次、`msg_show`、0 次 `rd_file fail`。证据 `docs/compare/pathfix8888_disc0_title.png`、`pathfix8888_disc0_opening.png`、`psp/work/boot_disc0_pathfix.log`。
- 最终 ISO：`psp/dist/OKITSUNE_TALE_PSP.iso` 1,910,276,096B，2026-12-29 13:13:40，SHA `FA3A297CB40423D266F8CD159E47CEF5938677D46286C91654A75BFB30E60FC5`（同步 `E:\模拟器\PSP\ISO\OKITSUNE_TALE_PSP.iso`）；EBOOT.BIN hash=PRX `14BADF…69BD`，PARAM.SFO CATEGORY=UG，含 `UMD_DATA.BIN`；旧 12:56 黑屏 ISO 备份 `dist/old/OKITSUNE_TALE_PSP_20261229_umdgen_badpathtable.iso`。**待实机复测**。

## 实机卡顿/闪屏修复：特殊字符文件名 + NEXTVSYNC（2026-12-29 13:52）
- 用户新 `boot.log`（194,007B / 6,397 行，追加写入 3 次运行）：前两次旧 ISO 全失败；第 3 次（3867 行起）为新 ISO，`MEM after font` 增加、标题/开场立绘/atlas/字体均加载成功；仅 `characters_$kohaku%(8).tex`（176 次）和 `characters_$kohaHIMA.tex`（887 次）失败，虽文件存在且 Windows/PPSSPP 可读。真 PSP UMD 文件系统不接受 `$ % ! ( ) [ ] , 空格 -` 等字符文件名；每帧重复 UMD 打开失败（每次约 10~12ms）使 fps 从 55 掉到 35/25/19。`NEXTVSYNC` 还会让翻页晚一整帧，绘制尚未退出扫描的前台缓冲 → 画面闪烁/撕裂。
- 修：①987 个含特殊字符的 data 文件改名为 `[A-Za-z0-9_./]` 安全名（字节→`_XX`；含 55 个音频）；②引擎 `ok_io_open()` 对 `g_data_path` 路径做相同编码（数据文件里的逻辑名不变）；③缺失贴图负缓存，只尝试一次、只记一行 `tex_load missing (cached)`；④`guSwapBuffersBehaviour` 恢复 PSPSDK 默认 `NEXTHSYNC`，`sceDisplayWaitVblankStart()` 后 `sceGuSwapBuffers()`；⑤UMDGenCLI `DirectoryRecordsSize()` 按排序后记录顺序计算，修复改名后构建 IndexOutOfRange。
- 验证：PPSSPP 强制 disc0 启动最终 ISO，新游戏→推进对话，`$kohaku%(8)` 与 `$kohaHIMA` 安全路径均读取成功，0 missing/rd_file fail；ms0 文件夹模式同样通过；日志 `psp/work/boot_disc0_safefix.log`、`boot_ms0_safefix.log`，截图 `docs/compare/safefix_ms0_map1.png`。
- 最终：EBOOT 1,000,838B / 13:43:06 / SHA `E7AFAA4A078A8C8EF8C0933DCC5213A28A2DD1E8EB9E62FAD867AA3F619DF45A`；PRX 712,294B SHA `8C328E6B375EE3A816CAA9A3882473D6AA3B10FAC365F1111FDE77C15ACF786D`；ISO 1,910,276,096B / 13:44:36 / SHA `C7880350D3A20AFCFAFB1654C61E107C454A9608D9AF27116241D4FB46FA87E2`（同步 emulator ISO）；旧 13:13 ISO 备份 `dist/old/OKITSUNE_TALE_PSP_20261229_pathfix_only.iso`；发布包 `OKITSUNE_PSP_ISO_20261229_r2.zip`、`OKITSUNE_PSP_MEMSTICK_20261229_r2.zip`；旧 20261229 包移至 old。**待真机确认闪屏消失与帧率恢复**。

## 实机 r2 卡顿定位与 r3diag 诊断/优化（2026-12-29 14:30）
- 用户 PSP-3000 实机 r2 日志（17,609B/468行，单次运行）：路径表修复与安全文件名大部分生效，标题/开场立绘/地图/字体/`characters_$kohaHIMA.tex` 全部加载成功；只有 `characters_$kohaku%(8).tex` 仍 missing——其 r2 安全名 34 字节，真 PSP 仍拒绝长文件名（26 字节 `characters__24kohaHIMA.tex` 可读；抽测商业 UMD 文件名最长 30 字节）。帧统计：frame 300 30fps，600 54fps，900 30fps，**1200 5fps (upd 36.4ms / draw 7.8ms / end 145.4ms)**；用户期间按过 Square/Triangle/D-pad 并打开系统菜单（阻塞式菜单循环会放大 upd 统计）。`end` 异常等待是主嫌疑。
- r3diag 改动：①短哈希安全名（任意组件含非 `[A-Za-z0-9_.]` 或 >30 字节 → `_`+8位FNV-1a+扩展名），改名 992 文件；引擎同一映射；ISO 所有名称 ≤30 字节且仅安全字符。②`flush_quads` 改为 `sceKernelDcacheWritebackRange` 仅回写本批顶点（之前每批整 cache writeback+invalidate）。③性能计数：`stats flushes texsw verts flushu dcache drawarr fin sync vbl swap menu flogCalls flogu` / 每300帧；慢帧 `SLOW f=... upd=... draw=... end=... menu=... flog=... flushes=... texsw=... verts=... flushu=... dcache=... drawarr=... fin=... sync=... vbl=... swap=...`（最多40条）。④`menu_loop` 计入 `menu`。
- PPSSPP 验证：新 EBOOT+短名数据在 ms0/disc0 加载均正常（`characters_$kohaku%(8).tex` 经 `_33919376.tex` 成功读取，0 missing）；主机 C 映射测试 5288 路径与 Python 0 差异；ISO verify OK（5293 files/14 folders），BFS path table，EBOOT hash=PRX，SFO UG。r3diag ISO：`psp/dist/OKITSUNE_TALE_PSP_r3diag.iso` 1,910,243,328B，SHA `CB5AB2BDB54FCDDCA373F6F42C79388A20D42B0546579F4CF806272F18C5B2D7`；EBOOT 1,003,678B SHA `FE2D3C667F026CB002B9555CF4B5F118A4F6650685370987B651A836851B6713`；PRX 715,134B SHA `98F86C726FA29FE837B2D6877B58A2CDA3CDE5D80C7CEB79E092BF268EF4D643`。F: 记忆棒在写入时断开，需重新同步；**待实机 r3diag 的 `stats`/`SLOW` 日志定位 end=145ms 细分来源**。


## r3diag 真机日志：GPU 瓶颈确认 + VRAM 4444 贴图优化（2026-12-29 17:55）
- 用户 PSP-3000 r3diag 日志 `psp/work/boot_real_20261229_1717_r3diag.log`（91,059B / 2184 行，含旧 r2 一次运行 + r3diag 两次运行）。r3diag 有效运行：开场前段（frames 600–2400，地图+文字+角色，HUD 隐藏）`fps=59, sync=6.3ms, vbl=7.0ms`；出现全屏图片/立绘后及地图5：`sync=99–217ms, vblank=5–14ms, swap≈7µs, fin≈5µs, draw=2–9ms, verts≈1400–2000, flushes≈18–35`；只有按 △ 时 `menu` 才 71ms。结论：**卡顿来自 GE 从主内存采样全屏 RGBA 图片/HUD/视差贴图**（单张全屏 512x256 RGBA8888 quad 约 50ms），不是 CPU、翻页或日志 I/O。
- 优化：①`tools/convert_tex_4444.py` 将 692 个 `pictures_*`/`parallaxes_*` 转 fmt1 RGBA4444（327.5MB→164.1MB；备份 `work/tex_rgba_backup_20261229/`），72 个已有 fmt0 T8 保留；②`gfx.c` 帧缓冲改 5650 双缓冲（fb0=0, fb1=0x44000, depth=0x88000），VRAM 纹理区 `0x040CC000..0x04200000`（约1.2MB），fmt0/1 贴图直接上传 VRAM（T8 CLUT 一并放 VRAM），空闲块+LRU 驱逐，满时回退堆；`set_common_state` 支持 `GU_PSM_4444`；`white_tex` 预留在 VRAM。
- PPSSPP 验证（强制 disc0 新 ISO）：标题→开场→HUD 正常（`docs/compare/vram4444_opening_A6.png`、`vram4444_disc0_hud.png`）；9 张贴图全部 `tex vram`，`tex vram full=0`、`missing=0`，HUD 场景 `fps=59`；ISO verify OK（5293 files/14 folders），文件名全部 ≤30，SFO UG，EBOOT.BIN 与 CMake 构建 PRX 一致。
- 最终（CMake clean build，17:39）：`psp/build/EBOOT.PBP` 1,004,738B SHA `ABB9FFEE226AC643D0FCA2A618FD0A61FDD2413A51D1CA413B69F7812600DFE9`；`psp/build/okitsune.prx` 716,166B SHA `348AA7DFC461680D357D2A6C703DA883D742C95940946600B92B92D6E590855E`；`psp/dist/OKITSUNE_TALE_PSP.iso` 1,746,862,080B SHA `E7F1EB7A22485F5BF13479DE55B4DC86FF48AEFAB05F7346D57953A3F9245B62`；发布包 `OKITSUNE_PSP_ISO_20261229_vram.zip`（SHA `8086AEE9…A45F`）、`OKITSUNE_PSP_MEMSTICK_20261229_vram.zip`（SHA `B9E1918B…BA1B`）。**待真机确认帧率。**

## 构建系统重构：标准 PSPSDK CMake（2026-12-29 17:45）
- 旧问题：`psp/tools/build_engine.sh` 调 Makefile；根目录预编译 `.o` 多为 12/27 旧产物，仅有几个文件被重新编译；Makefile 标题乱码且依赖 SDK 隐式规则，源码/头文件→对象的编译关系不可见。
- 新结构：`psp/CMakeLists.txt` 显式列出 14 个 `src/*.c`；`psp/build.sh` 以 `pspdev.cmake` 工具链配置，Ninja 调 `psp-gcc` 逐个生成 `build/CMakeFiles/okitsune.dir/src/*.c.obj`→链接 `build/okitsune`→`psp-fixup-imports`/`psp-prxgen`→`build/okitsune.prx`→`create_pbp_file()`/`mksfoex`/`pack-pbp`→`build/EBOOT.PBP`；`compile_commands.json` 含 14 条编译命令。旧 Makefile/.o/.elf/旧 PRX/EBOOT 移至 `work/legacy_make_20261229/`；图标移至 `resources/`；`tools/build_engine.sh` 只调用 `build.sh`；`psp/README.md` 记录流程。
- clean rebuild（删除 `build/`）从源码生成 14 个对象、ELF、PRX、EBOOT 成功；PPSSPP 启动验证通过。
