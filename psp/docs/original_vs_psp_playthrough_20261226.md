# 原版实机游玩 vs PSP 最新构建：画面 / 人物动作 / 对话对照

日期：2026-12-26。对照截图放在 `psp/docs/compare/`。

> 2026-12-26 晚续：用户给的原版开场视频对照后，开场 7 条消息的立绘、对话框/名字框/打字机/箭头、字体缺字、HUD 隐藏与右上地图名已修（见 `opening_parity_20261226.md`）。下面关于开场立绘/对话框/名字框/字体的「PSP 当前」描述是修复前状态，部分已解决；白闪 fade 与后续场景问题仍见 STATUS。

## 怎么玩的

- **原版**：Edge + CDP 驱动 `www/index.html`，1024×576 真实画布；用 `Input.dispatchKeyEvent` 真实按 Enter/方向键。
  从标题新游戏开始，完整走到：map1 开场 → 本殿门 → map5 竹筒 → map5 长对话 → map7 火事 → 回 map5 → 回 map1 → ev43 吉成对话 → 自由行动。
  为节省时间，几段长走路直接用了 `$gamePlayer.locate`；所有对话、选项、触发仍是游戏自己的事件流程。
- **PSP**：当前 `psp/EBOOT.PBP`（SHA-256 `EA7B67E…091C`）的 autotest 完整流程，并抓了同场景截图。原版 1024×576 等比缩到 480×270、PSP 裁出游戏区到 480×272，再并排。
- 对话文本逐条比对：**新游戏 → ev43 结束共 49 条，文字/换行/控制码顺序一致**（见 `original_dialogue_sequence.txt`）。
  PSP 日志里多出的 6 条「明明是你擅自赖在俺家不走的…」是 autotest 自动走位后撞到 map1 ev28 的额外内容，不属于该段主线，文本本身也一致。

## 并排对照（最关键的两张）

![原版 vs PSP：狐白对话](cmp_dialogue_original_vs_psp.png)

![原版 vs PSP：map5 到达时的 HUD](cmp_map5_original_vs_psp.png)

左：原版；右：PSP。原版这张是「哈啊。那个可恶的阴阳师…」，PSP 这张是同一场对话里的「好闲啊莫……去捉弄一下伊弉荷好了」——两条都有 `\FF[A18]/\MM[...]` 立绘控制码。

## 对照结论

### 1. 立绘 / 表情 / 动作（最大的缺口，属于「CG 对话」）

| | 原版 | PSP 当前 |
|---|---|---|
| 表现 | 对话框左上出现 420×437 的大立绘（狐白/伊弉荷/吉成/？？？等），带 `\FF[A18]` 换表情、`\MM[yes/jump/shake/noslow/runright...]` 动作；名字框写着「狐白」 | **完全没有立绘**。只看得到地图上的 64px 小人 + 黑底文字条 |
| 名字 | 上方花形名字框内显示「狐白」，正文从「哈啊。」开始 | `name` 花形图显示了，但名字框是空的；正文里带 `狐白>哈啊。`，并多出 `<` 处理和全角空格方框 |
| 立绘动作 | 14 种：yes/yesyes/no/noslow/jump/jumpjump/jumploop/shake/shakeloop/runleft/runright/noslowloop/huwahuwa/… | 无实现 |

- 原版 `LL_StandingPictureMV.js` 已启用：`sPictures` 表有 **306 个 ID**（A1…ZY6 等），全游戏数据里约 **2,494 条消息**带 `\F[...]` / `\FF[...]` 等立绘控制码。
- PSP 侧的 `message.c` 目前把 `\F`、`\FF`、`\M`、`\MM` 全部在 `else if (c == 'S' || c == 'F' || c == 'M')` 分支里跳过（不显示立绘、不播动作）。
- 证据：`orig_0004.png`（原版 1024）、`psp_001_fox_dialogue.png`（PSP 976 窗口截图）、`cmp_dialogue_original_vs_psp.png`。

### 2. 对话框本身：窗口皮、尺寸、名字框

| | 原版 | PSP 当前 |
|---|---|---|
| 窗口 | 米色和纸花纹的 Window 皮肤，固定约 4 行高，几乎占屏幕底部 1/4 | 半透明纯黑条，高度跟着文本行数变；没有皮肤 |
| 名字框 | 原版 `picture name` + 名字文字「狐白」；名字在原话上方单独成框 | `picture name` 显示但名字文字没画；`狐白>` 混在正文里 |
| 选项窗 | 右侧的小独立窗口（2 行，如「打开 / 取消」） | 全屏宽蓝色横条，字号和位置都不对（见 `psp_map5_dialogue_480.png`、`orig_0011_map5_bamboo.png`） |
| 字体 | 「伊弉荷」正常 | 「弉」缺字显示方框；全角空格显示为方块（`■■■ 今天也…`） |

### 3. HUD / 图片跨地图持久化

- 原版：`$gameScreen` 的 picture 是全局的，**跨 map 转移不会清空**。map1→map5 到达截图里 5 颗心（`Hurt`×5）、金币条 `ul` 都还在，`kuro11/kuro12` 也保留着动画位置。
- PSP 当前：`mapscene_init()` 里 `memset(pics, 0, sizeof(pics))`（`psp/src/mapscene.c:480`）把每张图都清了 → map5 到达后 **5 颗心消失**，只剩自绘的「0 钱」；`ul`（带金币图标）也没了。并排图 `cmp_map5_original_vs_psp.png` 一眼可见。
- 原版金币窗口是 `ul` 图（1024×576 的 HUD 背景，金币在右端）+ 文字；由 YEP_MapGoldWindow 的 `Open/CloseMapGoldWindow` 控制。PSP 目前仍是 `sw_get(2) != 1` 的旧占位，且 `356 OpenMapGoldWindow/CloseMapGoldWindow` 没实现：开场「哈啊…」时 PSP 已显示 5 心+0 钱，原版不显示 0 钱（开场结束后才打开）。
- 地图名：原版在 **右上角、金币窗口下方**（map7「田园」、回 map1「伊弉荷神社」实拍）；PSP 画在左上角（map5「本殿」截图），位置不对。map5 到达时原版也没显示「本殿」→ 是否显示还受 MapNameExtend 条件控制。

### 4. 画面特效：map7「火事」、tint、fade

- 原版 map7 火事：**红橙色调（screen tint 85,0,0）** + 火焰/光芒粒子动画 + 屏幕震动 + 地图名「田园」；`orig_map7_01/06/09.png` 可见。
- PSP：`interp.c:712` 的 `case 223` **把参数全部 `(void)` 丢掉了**，没有调用 `set_tint`；即使调用，`gfx.c` 的 `gfx_apply_screen_effects` 也只用 `g_flash` / `g_fade`，从不读 `g_tint`。
- `fade_cur` 在 `mapscene.c:907` 更新，但全工程没有把 `fade_cur` 调 `set_fade`（`set_fade` 只有 title 的 `set_fade(0)` 一处）→ **PSP 的 221/222 淡入淡出对画面完全无效**。
- 原版 map7 用了 `356` 的 `weather : ...` / `animeLight ...` / `clear_all_weathers` 等插件指令；PSP 的 `script_try()` 白名单不认识，火焰和光效不会出现。
- `224 Flash` 只设置一次固定 alpha、持续 `dur` 帧；原版是随帧衰减（这次 map5 选择后原版有一次全屏白闪）。

### 5. 人物待机 / 行走动作

实测原版 `$gamePlayer.hasStepAnime()==false`、`hasWalkAnime()==true`；待机时 `pattern()` 恒为 1，不会自己动。
PSP `mapscene_init()` 对玩家写死 `pc->stepanim = 1`（`psp/src/mapscene.c:496`），所以 **站着不动也在循环 8 帧**（`MDBG ... pat=2/5/0/3...`）。
原版 `$kohaku%(8)` 行走时 pattern 大约每 70–100ms 换一帧（50ms 采样下每次 +1，偶尔停一拍）；PSP 是每 5 帧换一帧（约 90ms），大致接近；但 `char_move_start` 每次起步把 pattern 重置为 0，原版不会，是要留意的细节。
原版小人在对话时 `205` 会把图换 `$kohaHIMA`（96×96 大狐头）：PSP 现在角色贴图已经能正确显示 64×64，不再是碎片，**这一项已经和原版一致**（见 `after_map5_characters_20261226.png`）。

### 6. 其它验证结果（没有问题的部分）

- map1 开场镜头 上→左→下的 scroll 顺序与落点，原版/PSP 一致（修完 double 溢出后）。
- 地图 tile 构图、map5 本殿木地板/屏风/供桌、map7 田园的大致构图一致（map7 缺的只是 tint/粒子/光效）。
- 文本内容、选项文字（打开/取消）和 49 条对话顺序都一致；控制码内容也完全一致，问题只在于 PSP 渲染时跳过了立绘/名字等。
- 被玩家走近后 ev43 能正常触发：原版用 YEP_EventProxActivate（`<Activation Row:1>`），PSP 目前**不做 proximity 判断**，是从 (19,6) 就直接 `start_event id=43` 了；所以走到 17,13 之前原版不会开始 ev43。

## 建议的修复优先级

1. **LL_StandingPictureMV 立绘/动作系统**：解析 `\F/\FF/\FFF/\FFFF`、`\M/\MM...`、`\AA[focus]`；按插件 `sPictures` 的 x/y（原版 x=6,y=21）和 420×437 缩放到 PSP 坐标。这是「CG 对话」的主干，影响约 2500 条消息。
2. **名字框**：把 `<   狐白>` 解析为 speaker，使用已经显示的 `pictures/name` 框画名字；正文去掉 `<…>`；顺带补全角空格和「弉」的字体缺字。
3. **图片跨地图持久化**：把 `memset(pics,0)` 从 `mapscene_init` 移到 `run_game` 开头（新游戏才清），恢复 map5 的 5 颗心 + `ul` 金币条。
4. **screen 效果**：`223` 接 `set_tint` 并在 `gfx_apply_screen_effects` 应用；`fade_cur` 接 `set_fade`；`356 weather/animeLight` 至少部分实现（map7 火事）。
5. **窗口 / 选项 UI**：用 Window 皮肤/固定高度；选项窗改成原版右侧小窗；地图名改右上角，并核对 MapNameExtend 的显示条件。
6. **小动作**：玩家 `stepanim` 改 0；`char_move_start` 不重置 pattern；补全 proximity 触发判断。

## 证据文件

- 原版截图：`orig_0001_opening_line1.png`（开场旁白）、`orig_0004.png` / `orig_0005.png`（狐白立绘）、`orig_0008_freeroam.png`（自由行动 HUD）、`orig_0010_map5_arrive.png`（map5 HUD 保留）、`orig_0011_map5_bamboo.png`（竹筒对话+选项）、`orig_map7_01/06/09.png`（火事）、`orig_0047…0055.png`（ev43）。
- PSP 截图：`psp_001_fox_dialogue.png`、`psp_map5_dialogue_480.png`。
- 并排：`cmp_dialogue_original_vs_psp.png`、`cmp_map5_original_vs_psp.png`。
- 文本：`original_dialogue_sequence.txt`（49 条有序台词）、`original_dialogue_sequence.json`（含每条的 map/pos/立绘 ID 状态）。
- 日志：`psp/docs/logs/autotest_20261226_texturefix.log`（PSP 55 条 msg_show）也可以作为对照。
