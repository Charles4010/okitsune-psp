# 开场动画对齐原版（2026-12-26 晚）

对照视频：`D:\Video\屏幕录制\bandicam 2026-12-25 16-04-20-812.mp4`（原版 1024×576，60fps）。
按视频中 new game → map1 开场的 7 条消息逐项对齐；场景像素比例仍采用上一轮确定的掌机 32px/tile（不是 PC 1:1）。

## 已改

### 1) LL_StandingPictureMV 立绘（最大缺口）
- 新增 `psp/src/standing.c / standing.h`，并从 `www/js/plugins.js` 的 `sPictures` 生成 `psp/src/standing_data.h`（305 个 ID，含 x/x2/x3/x4 坐标）。
- 解析 `\F[..]` / `\FF[..]` / `\FFF[..]` / `\FFFF[..]`、`\M[..]` / `\MM[..]`… 和 `\AA/focus`、`\FH` 的基本语义；支持 `yes`、`yesyes`、`no`、`noslow`、`jump`、`jumpjump`、`jumploop`、`noslowloop`、`breathing`、`huwahuwa` 等动作的位移公式（公式照插件逐帧）。
- 按原版 x=6,y=21（1024×576 坐标）→×480/1024 放在 480×272 画面；A18/A3/A9/A6 开场分别出现。
- 消息结束 15 帧淡出；立绘在画面图层中位于 HUD 之上、窗口/名字框之下。
- **内存**：原 512×512 RGBA 立绘每张 1MB，几个立绘进入缓存后与地图 atlas 一起把 20MB heap 挤爆（map5→map1 处 OOM）。把全部 305 张立绘预缩到 ≤256×256（`psp/tools/shrink_standing_tex.py`），并在淡出后 `tex_invalidate` 释放；完整 autotest 恢复通过。

### 2) 对话窗口 / 文字排版（与视频一致）
- `bg=0` 的狐白对话：不再画黑条，使用 `system/Window.png` 的米色和纸 9-slice 窗口（复用 `ui_window`），固定 4 行高 480×84，y=188。
- `bg=1` 的 3 条旁白：不画窗皮，画 `Window_Base.showBackgroundDimmer` 同款 60% 黑渐变带（同上 480×84）。
- 字号/行距按原版 28px@1024：13.125px@480 → 改 `FONT_SCALE=0.8203125`、`LINE_H=17`、`WIN_PAD=8`；文本区域基本按原版断行。
- 实现 aligncenter.js 的 `\#` 居中 / `\_` 右对齐；旁白成为居中行，去掉全角空格 tofu。
- 实现原版 Window_Message 的**逐字打字机**（1 字符/帧），按确认键可立即显示本页全部；`\.`/`\|` 等待帧保留；等待输入时底部中央画奶油色 ▼ 指示。
- `msg_draw` 里把名字框文字/箭头放在正文绘制**之前**（实测放正文后不显示；PSP 上此路径如此），位置/字号匹配原版「狐白」花形名字条（名字在 x=39,y=170 左右，约 0.625× 缩放）。
- 名字 picture 在立绘之后绘制（原版截图名字框压在立绘上）；对话框期间隐藏 `Hurt`/`ul*` 心/金币 HUD（原版对话时 HUD 不显示），结束后恢复。
- 逐字符解析 `\n<   狐白>`：从正文去掉 speaker 前缀，`mw.speaker` 存「狐白」；这是此前正文出现「狐白>」的原因。

### 3) 字体缺字
- 重建 `font.bin`/`font*.tex`：`font_cn.ttf` 有 445 个缺字（含「弉」）原来烘成方框；用 `RiiT_F.otf`/msyh/simsun/simhei 为 441 个补齐真实字形。
- `font_draw` 对 U+3000 全角空格不再画缺字方框，只推进游标。现在「伊弉荷神社」/「伊弉荷」显示正常。

### 4) 地图名 & 26x命令语义
- `interp.c` 的 281 原来把参数语义弄反（MV：0=允许、1=禁止）。修正后 map1「伊弉荷神社」会在开场出现。
- 按 MapNameExtend 参数：700,40 / width 360 居中 / 每帧 +2px 移动 / 20 每帧淡入淡出 / 163 帧总长，右上角纯文字（无底框）。

### 5) 其它
- 对话框期间心/金币 HUD 隐藏（未实现 `$gameScreen` 跨地图修正之前已有的状态）；`ul` 金币条的硬币图标也一起隐藏。
- 旧 22.5px 一格（PC 1:1）的注释修正为 32px 掌机比例。

## 验证
- 手动从标题「开始游戏」真实按键走完 7 条开场消息，逐条抓图：`docs/compare/psp_mapname_final.png`、`psp_open_final_1.png` ~ `psp_open_final_7.png`、`psp_after_opening_final.png`；另 `psp_open_fixed_4.png` 是 4 号消息。
- 最终清理过的构建完整 autotest：`docs/logs/autotest_opening_parity_20261226.log`，5,700→6,000 帧、49 条 msg_show、0 FATAL。
- 最终 EBOOT：`983,790` 字节，2026-12-26 20:10:08，SHA-256 `2777144FE45310279100920A0994C304F3128EF769A8823899086B7E50CE4BAE`；memstick hash 相同。
- 当前 PPSSPP 恢复普通标题，`autotest.flag` 已删。

> 下面四条是 2026-12-26 时点的缺口；其中白闪、5 心 HUD、主角透明已在 12-27 更新中修复，见文末。

## 仍未像素级一致（如实）
- 原版开场的白闪/淡入（`fadeSprite.setColor(255,255,255)` + 222）没有接进全局 fade 路径，这部分还是直接切场景（旧 round 已记录 fade_cur 未接 screen effect）。
- 立绘动作为按插件公式的近似实现，14 种动作只做了开场用到的几种及部分常见项；4 slot 的 `\AA` focus 调暗没有实现。
- 开场结束后的 5 颗心 HUD 在当前构建的部分时刻仍未恢复（`Hurt` 跨图/开关状态仍待下一轮）；金币条/0钱文字正常。
- 选项窗（map5，不在开场视频里）还是旧样式。


## 2026-12-27 追加修复
- **黑屏/白光**：map4「初期設定」改为 `cur_map->id==4` 纯黑（不再画地图名/HUD/主角），`221`→白后 map1 用 45 帧 `set_fade_white` 淡入；实现 355 `fadeSprite.setColor(255,255,255)`→`fade_set_white(1)`。
- **开场小狐狸图标**：修 `211` 透明语义反转（MV 0=ON、1=OFF——map4 event1 过场后 `211[1]` 原被当透明 ON），`$kohaHIMA` 在消息2起显示；修 `compile_data.py` 负整数被 varint 锁成 0（`205` target -1 等），重编译全部 map/common 数据。
- **主角移动动画**：玩家 `stepanim=0`，`char_move_start` 不再重置 `pattern=0`，停步时 `pattern=1, pattern_t=0`。
- **对话文字**：`\C[n]` 32 色调色板（Window.png 取色）、`\I[n]` 行内 IconSet 图标、修控制码尾部 `]` 漏画出来；分页用 `msg_visible_width`（不把 `\SE/\FF/\MM` 算进换行）按物理行断页。
- **UI**：去掉 switch2 的 HUD 隐藏条件（CE12 开场结束置 switch2 ON 导致 5 颗心退场）；只在 `msg_busy()` 时隐藏，开场后 5 心 + 0钱恢复。
- **内存**：`tex_upload` 改用 `.tex` 读取缓冲做像素存储，砍掉每张 1MB 额外 staging；`rd_file` +64B 对齐余量，修 map7 parallax→atlas OOM。
- 当前 EBOOT：`986,094` 字节，2026-12-27 00:35:49，SHA-256 `8A793594A8BDCEFFE26C8C5994FFA5045F2CE8EBEDBD329BABA8ADBD890E313B`。
- 验证：`docs/logs/autotest_opening_whitefade_211fix_20261227.log`（6,000+帧，49 msg，0 FATAL）；截图 `docs/compare/newfix_msg2_211.png`（开场消息2小狐狸出现）、`autotest_end_211fix.png`（5心+0钱+主角）。
- 仍未做：立绘动作只覆盖部分模板/`\AA` focus 调暗、选项窗旧样式。
