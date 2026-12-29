# 原版《古今东西狐狸物语》(RPG Maker MV) 界面操作逻辑 —— 实机游玩记录

> 用 Edge + CDP 跑原版 `www/index.html`，通过 `Input.dispatchKeyEvent` 真实按键
> （Enter/Z=确认，X/Esc=取消/菜单，方向键移动）一步步玩出来的。
> 驱动脚本：`psp/tools/origplay.mjs`（state / key / auto），`psp/tools/cdp.mjs`（eval/shot/key）。

## 1. 标题画面 (Scene_Title)

- 菜单三项：`开始游戏`(newGame) / `继续游戏`(continue) / `设置`(options)
- 没有存档时 `继续游戏` 是 **disabled**（灰）；存过一次档后变 enabled。
- 选 `继续游戏` → **直接读取唯一存档并进入地图**（没有读档列表界面！）
  - `UseOnlyOneSave` 插件 + `MNKR_ReplaceMenu` 把标题 continue 改成直接 Load。
- `设置` → Scene_Options（6 项：BGM 音量 / BGS 音量 / SE 音量 / 控制器设置 / 键位设置 / 滤镜效果 ON|OFF）
  （先前已抓过对比图并移植）

## 2. 新游戏开场

- `commandNewGame` → 黑屏淡入淡出 → Scene_Map，map1「伊弉荷神社」，玩家 (27,20) 朝下。
- 开场自动对话（先是旁白、再是狐白）：
  1. 「这里是伊弉荷神社，位于大和国那须比原」
  2. 「以五谷丰登之神伊弉荷为首，多种文化在此蓬勃发展」
  3. 「今天也一如既往平静的神社中出现了一只捣蛋鬼狐狸的身影…」
  4. 狐白：「哈啊。那个可恶的阴阳师… 竟然把我关到这种破地方那么多年」
  5. 「我不就是稍—微借了点团子，把温泉池子底开了个洞…」
  6. 「因为这些小事就把我行动范围限制在这神社境内，我又不是狗啊莫—！」
- 对话：Enter/Z 推进；`\SE` `\FF[..]` `\MM[..]` 等控制码是 YEP_MessageCore 的样式（名字框「< 狐白>」、动作/表情）。

## 3. 地图 HUD / 移动

- 左上：血（红心一排，5 颗）；右上：「钱」图标 + `0 钱`（YEP_MapGoldWindow）。
- 方向键（或 WASD）8 向/4 向移动（SAN_AnalogMove / wasdMove）。
  按住方向键持续走：500ms≈3 格。

## 4. 菜单键 = 直接开「物品」界面 (Scene_Item) —— 重点

- 菜单键（X / Escape）→ 插件 `MNKR_ReplaceMenu`：把菜单键替换成 **公共事件 1「アイテム直接飛び」**
  → 里面有一堆条件检查（变量 382/128 等，封印状态时显示「被封印了没法打开莫…」）
  → 最后 `SceneManager.push(Scene_Item);`
- **不是**标准的 Scene_Menu（没有 技能/装备/状态/存档/设置/结束游戏 那 7 项菜单）。
  全游戏数据里唯一出现的 Scene 引用就是 `Scene_Item`。
- Scene_Item 结构：
  - `_categoryWindow` (Window_ItemCategory)：**横向两个标签「物品」「重要物品」**（←→ 切换）
  - `_itemWindow` (Window_ItemList)：按 Enter 进列表（游戏刚开始时 0 个道具）
  - `_actorWindow`、`_helpWindow`、`_mcursor_data` 自定义爪子光标
  - Enter 选中标签 → 列表 active；取消一次 → 回标签；再取消一次 → 回地图

## 5. 存档 = 走到「セーブポイント」事件按确认 —— 重点

- map1 的事件 62「セーブポイント」@(26,24)，页面第一行是
  插件指令 `<AreaEvent:3x3>`（KMS_AreaEvent）→ **触发范围是以事件格为左上角的 3×3**：
  (26..28, 24..26)。站在 (26,23) 面朝下按确认**无效**；走进范围里按确认才行。
- 触发 → 公共事件 132「セーブポイント」：
  1. 「画面の一時停止」 hack（`Game_Map.prototype.updateEvents = function(){}` + snap 背景）
  2. 选项：**「　保存」 / 「返回标题」 / 「　取消」**（默认光标在 保存）
  3. 选 保存 → 播放 save 动画图片 → `$gameSystem.onBeforeSave(); DataManager.saveGame(1);`
     → 提示「**保存成功了。**」→（再存一次）→ 恢复画面
  4. 选 返回标题 → 二次确认「未保存的进度将会消失 / 确定要这么做吗莫？」→ 选项「是 / 否」（默认为 否）
     → 是 → 回标题
  5. 选 取消 → 恢复画面
- **只有一个存档槽（slot 1）**（UseOnlyOneSave / HTN_SaveMax）。
- 没有任何「读档列表」界面：标题继续游戏 = 直接读这个唯一存档。

## 6. 其它

- 某些键：`0` / `V` → 公共事件 33 (ワープ2通り)、`C` → 公共事件 48 (変化Cボタン) —— 剧情向（变身/传送），不是系统菜单。
- 原版 JS 里存在的 Scene：标准 MV 全套 + Scene_Glossary（图鉴）+ Scene_GamepadConfig / Scene_KeyConfig / Scene_Splash。
  但数据里只有 Scene_Item 被 push，其余在正常流程里进不去。
- 存档写入 DataManager.saveGame(1)（浏览器 localStorage/file 存储）。

## 7. 对照当前 PSP 移植的差异（待改）

| 项 | 原版 | PSP 现实现 |
|---|---|---|
| 地图开菜单 | X/Esc → 公共事件1 → Scene_Item | 三角/START → `menu_loop()` 7 项菜单：物品/技能/装备/状态/存档/设置/结束游戏 |
| 物品界面 | 顶部 2 标签「物品｜重要物品」+ 列表 + 说明窗 + 爪子光标 | 只有「物品」列表（无 重要物品 标签） |
| 存档 | セーブポイント事件 + `<AreaEvent:3x3>` → 选项 保存/返回标题/取消 → `DataManager.saveGame(1)` → 保存成功了。 | 菜单里「存档」→ 系统 savedata 对话框（之前按用户要求接的 sceUtilitySavedata） |
| 读档 | 标题 继续游戏 → 直接读唯一存档进地图 | 标题 继续游戏 → 系统「载入」对话框（sceUtilitySavedata） |
| 技能/装备/状态等 | 正常流程里没有入口 | PSP 菜单里有这 4 项 |

## 8. 要补的东西（下一步）

- interp `script_try()`：加 `DataManager.saveGame(1)` → `save_game(...)`；
  `SceneManager.push(Scene_Item)` → 打开物品界面（原版就是这条脚本打开的）
- `<AreaEvent:WxH>` 支持：解析页面注释 108、把触发范围扩成 W×H（存到 page 上，触发判定时用）
- 地图上的菜单键改为 ✕（原版的 Escape/X）→ 走公共事件 1（如果事件走不通再退回直接开 Scene_Item）
- 物品界面做成原版的两标签布局
- 去掉（或隐藏）原版没有的 7 项主菜单入口
