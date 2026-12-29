# PSP 操作按键调整（2026-12-26）

原版 PC 基本操作：方向键 / WASD 移动；Z / Space / Enter 确认；X / Esc 取消、打开物品栏；Shift 攻击。
下面是在 PSP 版与 PPSSPP 键盘上的落地方案。

## PSP 本体按键（EBOOT 内建）

| PSP 按键 | 功能 | 对应原版 PC |
|---|---|---|
| 十字键 / 左摇杆 | 移动 | 方向键 / WASD |
| ○ | 确认 / 继续对话 | Z / Space / Enter |
| × | 取消 / 返回；地图上打开物品栏 | X / Esc |
| □ | 攻击；按住 + 方向 = 冲刺 | Shift |
| △ 或 START | 系统菜单（物品 / 技能 / 装备 / 状态 / 存档 / 设置） | —（PSP 移植补充） |
| SELECT | 按键说明（地图、标题、设置界面都可打开） | — |
| L / R | 物品界面「物品 / 重要物品」标签切换 | — |

变化点：
- 以前 △ / START / × 三个键都调 `menu_open()`（原版公共事件 1 → 物品界面）；现在 **× 仍然是原版的「取消/物品栏」**，而 **△ / START 改开 PSP 系统菜单**，不再重复。
- **SELECT** 直接打开按键说明；标题画面也能按。
- **□** 现在真的可用：按住再移动会以 6 帧/格移动（平时 10 帧/格），即原版 Shift 的冲刺效果。
- 物品界面可按 L / R 切标签（与 ←/→ 等效）。
- 对话中 ○ / × 仍都可以推进（原版 MV 的 `Window_Message.isTriggered()` 本来同时接受 ok/cancel），选项里 × 仍是取消。
- 新按键说明卡：`psp/screenshots/psp_keyguide.png`（替换了原先的 PSP 示意图，文字按钮名用字体的原因显示 O/X/方块/三角）。

## PPSSPP 键盘映射（改成接近原版 PC 的键位）

本次还改了本机 PPSSPP 的实际配置文件 `E:\模拟器\PSP\SYSTEM\controls.ini`（备份 `controls.ini.pre_pc_remap.bak`）：

| 键盘 | 映射到的 PSP 键 | 功能 |
|---|---|---|
| 方向键 / **W A S D** | D-pad | 移动 |
| **Z / Space / Enter** | ○ | 确认 / 继续对话 |
| **X / Esc** | × | 取消 / 返回；地图上打开物品栏 |
| **左/右 Shift** | □ | 攻击 / 按住冲刺 |
| Tab | △ + START | 系统菜单 |
| V | SELECT | 按键说明 |
| Q / E | L / R | 切换物品标签 |

- PPSSPP 原来：X=○、Z=×、A=□、S=△、Space=START、W=R；和原版 PC 正好拧巴。现在已换过来。
- 为防止冲突，顺带移除了旧键盘绑定：Esc=Pause、Shift=RapidFire、Tab=Fast-forward、ShiftRight=Analog limiter（只保留手柄绑定）。所以在 PPSSPP 里 Esc 现在是游戏内「取消」，不再弹模拟器暂停菜单；要暂停可用窗口菜单/鼠标。
- 若想恢复原 PPSSPP 键位：把 `controls.ini.pre_pc_remap.bak` 复制回 `E:\模拟器\PSP\SYSTEM\controls.ini`。
- 新版完整配置备份在 `psp/docs/ppsspp_controls_original_pc.ini`。

## 验收（真实键盘输入 + 截图）

- 用真实的 Win32 `keybd_event` 送到 PPSSPP（`psp/tools/send_vk.ps1`），读 `boot.log` 的 `pad buttons`：W→0x0010（上），Z→0x2000（○），X→0x4000（×），Tab→0x1008（△+START），V→0x0001（SELECT），Shift→0x8000（□）。
- 标题：V 打开按键说明 → Esc 正常关闭（不会弹 PPSSPP 暂停菜单）；Z 打开标题菜单；Z 选「开始游戏」。
- 开场 7 条消息用 Z 推进到 map1 自由行动；之后 Tab 打开系统菜单（`psp_control_systemmenu2.png`）、X 关闭并再次 X 打开原版物品界面（`psp_control_item_newmap.png`）、V 打开按键说明（`psp_control_keyguide_map.png`）、W 实际移动 27,20→27,17（`psp_control_after_w.png`）。
- 按键改动后完整 autotest 回归：`docs/logs/autotest_controls_20261226.log`（跑满 map1→map5→map7→map5→map1 ev43，7,500 帧，0 FATAL）。
- 截图：`psp_keyguide_live.png`、`psp_control_titlemenu_z.png`、`psp_control_systemmenu2.png`、`psp_control_item_newmap.png`、`psp_control_keyguide_map.png`、`psp_control_after_w.png`。
