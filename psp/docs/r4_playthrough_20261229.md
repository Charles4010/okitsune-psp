# 原版 vs PSP 版实机游玩对照（第 4 轮 · 2026-12-29）

> 本轮用真实输入从标题开始把两边实际玩到地图 1 自由行动，并测试了菜单/物品/存档对话框。**结论先行：内容与流程基本能对上，但最新 VRAM/4444 构建（交付 ISO 内的 ABB9 EBOOT）出现严重文字渲染回归——开场旁白和 HUD『0 钱』等 font_draw 文本会稳定或间歇缺失。** 这是移植回归，不是原版差异；该构建先不要当作可交付版本。

![总览对照](compare/r4_20261229/contact_sheet.png)

## 1. 测试对象与环境

| 项 | 原版 | PSP 移植版 |
| --- | --- | --- |
| 运行方式 | Edge（CDP 驱动）+ 本地 HTTP 8787 跑 `www/index.html` | PPSSPP v2.0，ms0 目录 `E:\模拟器\PSP\GAME\OKITSUNE` |
| 画面 | 游戏画布 1024×576（约 21×12 格视口） | 480×272 原生（窗口 960×544，约 14–15×8–9 格视口） |
| 版本 | 原版 RPG Maker MV 数据（2026-12-29 无改动） | 交付版 EBOOT `ABB9FFEE…DFE9`（与最终 ISO `E7F1EB7A…5B62` 内 EBOOT.BIN 同源）；data=4444 贴图 + 5650 帧缓冲 |
| 存档初始状态 | `www/save/` 无正常存档（仅 `.bak`）；PSP 侧 ms0 `save00.bin` 先被移走再启动，标题截图时为空存档 | 同左 |
| 视频/截图 | 原版用 CDP `Page.captureScreenshot` 裁剪 1024×576；PSP 用窗口 PrintWindow 截图（含窗口边框/菜单栏） | 同左 |

**关于 6ADC 重建版：** 交付版 ABB9 的文本渲染异常，为核对对白内容，我们另用同源重建的 `6ADC…` EBOOT（`CC9B8EAF…108B`；工作副本 `psp/work/current6adc_EBOOT.PBP`）补拍了部分对白和移动计时。文中文件名带 `rebuild6adc` 的都是这个重建版；交付版 ABB9 的标题、菜单、物品、存档、旁白/HUD 回归截图单独保留。

## 2. 实际游玩路径

原版：标题 → 新游戏 → map4 过渡 → map1 开场旁白 3 句 → 狐白 A18/A3/A9/A6 四句 → 地图 1 自由行动 → X 打开物品界面 → 关闭后向下走 500ms。

PSP：标题（Press START）→ 三菜单 → 新游戏 → map4 → map1 开场旁白 3 句 → 狐白 A18/A3/A9/A6 → 地图 1 HUD → Tab(Start/Triangle) 打开 7 项菜单 → 物品界面 → 存档对话框 → 取消后从标题继续 → 载入界面；另做向下走 500ms 的计时。

## 3. 逐段对照

### 3.1 标题画面

| 原版 | PSP 交付版 |
| --- | --- |
| ![原版标题](compare/r4_20261229/orig_title.png) | ![PSP标题提示](compare/r4_20261229/psp_title_prompt.png) |
| 美术同一张标题图；菜单直接出现：开始游戏 / 继续游戏 / 设置。无存档时『继续游戏』为**灰色禁用**。 | 同一标题图；先显示闪烁的『Press START Button』，按 ○/START 后才展开同样三项的窗口（窗口位置/纸张皮肤与原版接近）。 |

- 已有截图还显示：PSP 的『继续游戏』在空存档时外观与其他项相同、未置灰；原版无存档时是禁用态（见 [psp_title_menu_no_save.png](compare/r4_20261229/psp_title_menu_no_save.png)）。有存档后 PSP 仍停在 Press START，只是可进入『载入』。
- 结论：标题资源一致；**进入菜单的步骤**和**继续游戏的可用性判断**不一致。

### 3.2 开场流程与文本

两边新游戏都会先经过 map4（7,5）的短过渡，再进入 map1（27,20 朝下）。文本顺序和内容逐句核对一致：

| # | 说话人/类型 | 原版 `$gameMessage.allText`（去控制码） | PSP |
| --- | --- | --- | --- |
| 1 | 旁白（bg=1 暗底） | 这里是伊弉荷神社，位于大和国那须比原 | 同文；旧 r2 构建正常显示，交付版 ABB9 **空白** |
| 2 | 旁白（bg=1 暗底） | 以五谷丰登之神伊弉荷为首，多种文化在此蓬勃发展 | 同文；交付版 ABB9 **空白**（6ADC 重建版可见） |
| 3 | 旁白（bg=1 暗底） | 今天也一如既往平静的神社中出现了一只捣蛋鬼狐狸的身影… | 同文；交付版 ABB9 **空白**（6ADC 重建版可见） |
| 4 | 狐白 A18 | 哈啊。那个可恶的阴阳师… / 竟然把我关到这种破地方那么多年 | 同文；6ADC 重建版显示正常 |
| 5 | 狐白 A3 | 我不就是稍—微借了点团子，把温泉池子底开了个洞 / 把别人家屋顶掀翻让他们视野开阔一些而已嘛 | 同文；6ADC 重建版显示正常 |
| 6 | 狐白 A9 | 因为这些小事就把我行动范围限制在这神社境内，我又不是狗啊莫—！ | 同文；6ADC 重建版显示正常 |
| 7 | 狐白 A6 | 好闲啊莫……去捉弄一下伊弉荷好了 | 同文；6ADC 重建版显示正常；省略号在 PSP 画面里显示成『...』 |

证据：
- 原版第 1 句：[orig_open1.png](compare/r4_20261229/orig_open1.png)；第 2/3 句：[orig_open2.png](compare/r4_20261229/orig_open2.png)、[orig_open3.png](compare/r4_20261229/orig_open3.png)。原版狐白对白：[orig_dialogue_A18.png](compare/r4_20261229/orig_dialogue_A18.png)、[orig_dialogue_A3.png](compare/r4_20261229/orig_dialogue_A3.png)、[orig_dialogue_A6.png](compare/r4_20261229/orig_dialogue_A6.png)。
- 旧 r2 构建第 1 句正常显示：[psp_opening_oldr2.png](compare/r4_20261229/psp_opening_oldr2.png)。
- 交付版 ABB9 第 1/2/3 句空白：[psp_open1_blank.png](compare/r4_20261229/psp_open1_blank.png)、[psp_open2_blank.png](compare/r4_20261229/psp_open2_blank.png)、[psp_open3_blank.png](compare/r4_20261229/psp_open3_blank.png)。日志均记录 `msg_show` 与 `msg_ready reveal=... wait_input=1`。
- 6ADC 重建版对白：[psp_dialogue_A18_rebuild6adc.png](compare/r4_20261229/psp_dialogue_A18_rebuild6adc.png)、[psp_dialogue_A3_rebuild6adc.png](compare/r4_20261229/psp_dialogue_A3_rebuild6adc.png)、[psp_dialogue_A9_rebuild6adc.png](compare/r4_20261229/psp_dialogue_A9_rebuild6adc.png)、[psp_dialogue_A6_rebuild6adc.png](compare/r4_20261229/psp_dialogue_A6_rebuild6adc.png)。

画面结构上两边一致：旁白用全宽 60% 暗底、狐白对白用带花饰的名字条 + 米色窗口 + 大立绘，头像动作（A18 闭眼、A3 睁眼、A9 怒气、A6 闭眼微笑）也对应。PSP 因为 480×272 分辨率，文字字号/行距按约 0.47 缩放，行宽换行位置与原版基本一致。

### 3.3 地图 1 / HUD / 移动

| 原版 | PSP 交付版 |
| --- | --- |
| ![原版 HUD](compare/r4_20261229/orig_hud_start.png) | ![PSP HUD](compare/r4_20261229/psp_hud_delivered.png) |
| 5 颗红心 + 右上金币条 + `0 钱`；金币文字清晰。 | 5 颗红心、金币条和金币图标在；**『0 钱』文字缺失**（交付版 ABB9，多次截图一致）。 |

- 旧 VRAM 构建（clean 重建前的截图）里 `0 钱` 是能显示的：[psp_hud_old_vram_with_money.png](compare/r4_20261229/psp_hud_old_vram_with_money.png)；旧非 VRAM r2 构建的开场也正常显示文字。因此 HUD 缺字同样是 VRAM 构建的文本回归，而不是移植本来就不画金币数字。
- 玩家起点都是 (27,20) 朝下。原版视口约 21×12 格；PSP 视口约 14–15×8–9 格，因此同一地点看不到原版那么宽的周围环境（这不是 bug，是 480×272 + 移植 TILEF 的取舍）。
- 移动：原版从 (27,20) 按住 ↓ 500ms 到 (27,23)，共 3 格；PSP（6ADC 重建版）从 (27,14) 按住 ↓ 500ms 到 (27,18)，共 4 格。两边都有行走动画、方向与碰撞响应；PSP 步速略快 1 格（受按键时序/帧率影响，建议再测）。证据：[orig_walk_down.png](compare/r4_20261229/orig_walk_down.png)、[psp_walk_down_rebuild6adc.png](compare/r4_20261229/psp_walk_down_rebuild6adc.png)。
- PPSSPP 日志在 HUD 场景约 57–59fps；这不代表真机（真机新 VRAM 构建还没有新的 `boot.log` 反馈）。

### 3.4 菜单与物品界面

| 原版（X/Esc） | PSP（Start/Triangle） |
| --- | --- |
| ![原版物品界面](compare/r4_20261229/orig_item_menu.png) | ![PSP 系统菜单](compare/r4_20261229/psp_system_menu.png) |
| 直接进入 **Scene_Item**：顶部『物品 / 重要物品』两标签 + 米色羊皮纸界面，无 7 项系统菜单。 | 进入 7 项菜单：物品 / 技能 / 装备 / 状态 / 存档 / 设置 / 结束游戏；右侧显示 `コハク Lv1 HP 5/5 MP 90/90`。 |

- PSP 在 7 项菜单里选『物品』进入自己的物品界面（[psp_item_screen.png](compare/r4_20261229/psp_item_screen.png)）：深色半透明面板 + 左上『物品』标题，左侧列表区；**没有『重要物品』标签栏**（安装说明提到 L/R 切换，但本轮界面里没有原版那样的双标签）。
- 结论：菜单是**有意的移植重构**，不是原版行为；但与原版差异很大，需确认是否接受为最终设计，并补上原版的两标签/重要物品入口或明确说明。

### 3.5 存档/读档

- PSP 已实际走通 UI 路径：7 项菜单移到『存档』→○ → 弹出系统保存对话框（标题『保存』、『您要保存到这个存档吗？』、是/否、OKITSUNE、日期、4 KB、×返回/○确定），见 [psp_save_dialog.png](compare/r4_20261229/psp_save_dialog.png)。
- 该对话框按 × 取消后，日志 `savedata: done result=1 size=4350`，但本地 `ms0/.../save/save00.bin` 已经生成（`save_open()` 先调用 `save_game(0)` 写本地，再弹系统存档）。随后从标题选择『继续游戏』→ 载入界面报『存档不存在』（[psp_load_no_save.png](compare/r4_20261229/psp_load_no_save.png)）。这暴露一个**存档取消/一致性问题**：取消系统对话框会留下本地 `save00.bin`，而标题读档依赖系统 savedata。需要确认成功确认时能否正常回读，并修掉取消后的孤儿文件或读档路径。
- 原版是地图存档点（本轮原版会话靠近存档区域时被推进到地图 5 的另一段剧情，未完成存档点的受控验证）；原版『继续游戏』只在有存档时可用、唯一存档直接读取，这是前几轮记录。PSP 的 7 项菜单存档和原版存档点机制不同。

## 4. 阻塞项：交付 VRAM 构建的文字渲染回归

这是本轮游玩暴露出的最大问题，必须单列：

1. **交付版 ABB9** 在两次开场重放中，旁白第 1 句均为空白；第二次重放第 2、3 句也空白，底条/箭头出现但文字不出现；日志明确 `msg_ready reveal=18/18..27/27 wait_input=1`。
2. 交付版 ABB9 的 A6 狐白对白窗口曾出现空白（名字、正文空，立绘/窗口在）：`msg_ready` 日志正常。
3. 交付版 ABB9 的地图 1 HUD 持续缺少 `0 钱`；旧非 VRAM r2 构建和 clean 前的 VRAM 截图都显示过该文字。
4. 6ADC 重建版能显示旁白 2/3 与四句狐白，但仍出现首句旁白空白和 HUD 缺 `0 钱`。因此并非单一版本偶发，而是 4444/VRAM 改造后 `font_draw` 文字不稳定；旧 r2 非 VRAM 构建在当前测试中未复现首句缺失。
5. 初步排查（在交付源码上分别试过：8888 帧缓冲、关闭 VRAM 贴图回退主存、把 T8 CLUT 放回主内存）都没能稳定恢复首句文字；不是某一个配置开关，建议后续从字体页上传/缓存、文字批次提交顺序、VRAM 合成器状态切换方向继续定位。

**影响：** 文字是这个游戏的核心内容；不能用这个 VRAM 版本做剧情验收，也不建议把当前交付 ISO 当作最终版继续推进。性能优化（真机 sync 55–217ms → VRAM 4444/5650）方向是对的，但需要先把这个回归修掉，再重新上机测帧率。

## 5. 结论与建议

- 已核对一致：标题图与菜单外观、新游戏→map4→map1 流程、7 句开场文本的顺序和内容、狐白立绘/名字条/对白框风格、地图 1 起点与 HUD 结构、行走动画/碰撞。
- 已知设计差异：标题 Press START 门槛、『继续游戏』无存档未置灰、X 键直接物品界面 vs PSP 7 项菜单、物品界面缺原版双标签、存档用 PSP 系统对话框而非地图存档点。
- 新发现并建议优先处理：**VRAM 构建的文字渲染回归**（见第 4 节）；**取消存档后本地 save00.bin 残留/读档显示存档不存在**。
- 下一步建议顺序：① 修文字渲染并加自动文字存在性截图测试（开场旁白 + HUD 金币 + 存档对话框）；② 修存档取消/成功回读一致性；③ 明确菜单/物品界面是否保留原版结构；④ 修好后重新打 ISO，上真机并收集新 `boot.log`，再复测帧率与开场/地图 5。

## 6. 本轮证据文件

- 入口总览：[contact_sheet.png](compare/r4_20261229/contact_sheet.png)
- 截图目录：[compare/r4_20261229/](compare/r4_20261229/)
- 旧 r2 构建对照：[psp_opening_oldr2.png](compare/r4_20261229/psp_opening_oldr2.png)
- clean 前 VRAM HUD（带 `0 钱`）：[psp_hud_old_vram_with_money.png](compare/r4_20261229/psp_hud_old_vram_with_money.png)
- 本轮结束时 ms0 EBOOT 已恢复为交付 `ABB9…`；测试存档移至 `psp/work/ms0_test_save00_20261229.bin`，原 ms0 存档已恢复；最终 ISO / F: 盘 ISO 未修改。

### 已知测试局限

- 本轮是 PPSSPP v2.0，不是真机 PSP；真机表现（尤其 VRAM 贴图/5650 和帧率）仍需真机复测。
- 测试期间 PPSSPP 窗口被其他桌面窗口抢占焦点/最小化过几次，个别按键丢失；所有结论都用日志和截图复核，但移动计时（3 格 vs 4 格）受此影响，只能作为参考。
- 交付版 ABB9 的文本回归使部分对白/菜单无法完整截图；对白内容用 6ADC 重建版补拍，其二进制与交付版有差异（PRX 6ADC vs 348A），已在文中标注。
