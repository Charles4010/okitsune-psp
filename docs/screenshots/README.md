# r10 运行画面（PPSSPP）

这些图片是 **r10 发布 EBOOT** 在 **PPSSPP（OpenGL 后端）** 上运行的画面（960×544 = PSP 原生 480×272 的 2×；
通过 PPSSPP 调试器 `gpu.buffer.renderColor` 抓取渲染缓冲）。

- 构建：`psp/build/EBOOT.PBP`，1,030,714 字节，SHA-256 `4BCC8B992E8DB62A968716D92E13B1676F56ACC7CD2DF38208A9F47ECED4D546`（2026-12-31 clean build，0 warning）
- 抓取时间：2027-01-01（r10 发布 EBOOT；验证日志在作者本机 `psp/work/logs/r10_show_*.log`，未入库）
- 输入注入：PPSSPP WebSocket 调试器（`input.buttons.press/send`），流程与 `psp/docs/r10_field_combat_anims_20261231.md` 的验证一致

| 文件 | 场景 | 画面内容 |
| --- | --- | --- |
| [map7_fields.png](map7_fields.png) | map7「田园」(15,4)，官方进度档 | 修复后的四块稻田（`$ta` 12 张 288×224 单格贴图）、地图名「田园」下移不压金币、心 HUD / 金币 HUD |
| [map7_fire.png](map7_fire.png) | map7 火事（switch 28 开启） | Show Animation 136「家燃える」（20 帧火焰/烟）+ 屏幕色调 223 `[85,0,0,0]`（世界与心 HUD 被染、金币文字保持原色）+ 火事狸猫与 balloon + 金色稻田 |
| [map14_onsen.png](map14_onsen.png) | map14「鹿之汤温泉」(18,8) | 温泉旅馆内景；`YUGE` 蒸汽按 12 格 156×167 单格贴图加载、地图名与 HUD |
| [map6_street.png](map6_street.png) | map6「参道」(40,3) | 商店街/鹿の湯街景：红伞红凳、こまち、橙狐 NPC、灯笼、鸟居与 HUD |
| [map16_hurt.png](map16_hurt.png) | map16 凭依峠教学战 (80,47) | 撞到 `<AreaEvent:2x2>` 金モニニ后玩家受伤：HP 5→4，心 HUD **4 红 + 1 灰**；`combat: actor 1 HP 5 -> 4`、受伤动画 134、无敌开关 SW6 |
| [map16_battle_clear.png](map16_battle_clear.png) | map16 击败 4 只金モニニ后 | □ 场地攻击 → `[対象者]` → `enemyDamage[]` 累计 → selfD 消失；4 只全灭（var20/var38=4）→ SW76 → 茶柱金时自动对白（立绘 + 名字框 + 文本） |
| [savepoint.png](savepoint.png) | map19 鸟居 (10,15)↑ 的「セーブポイント」 | 按 ○ 后弹出 CE132 选单「保存 / 返回标题 / 取消」；`ACTIONSTART ev=24 via=front` |
| [max_heart.png](max_heart.png) | map16「ハート最大値」事件 (25,42) | 体力最大值 +1：`317` MHP 5→6、`311` HP 5→6（`combat: actor 1 param 0 +1 -> maxhp=6`、`HP 5 -> 6`），心形特效与花朵动画 145 |

## 说明

- 这些画面包含原版游戏的角色、美术、文本与界面，**仅供展示**；版权归原作者/发行方所有，
  **不在本仓库的 MIT 许可范围内**（见根目录 [NOTICE.md](../../NOTICE.md)）。
- 测试使用作者本机从官方进度档派生的测试存档（例如 map16 战前档：SW75=1、SW76/77/78=0、var20/38=0）
  与 `devjump` 定位；正常游玩请使用自己的存档。
- 截图是 PPSSPP 上运行的结果。**实体机（PSP）运行记录**另见 [r10 实体机日志分析](../../psp/docs/r10_real_device_boot_20261231.md)：r10 已在实体机运行（启动/存档 v3/读档/动画正常），但仍有 `tex vram full` 与 11–19fps 的性能问题，且战斗/火事等场景尚未在真机覆盖。
- 更多验证记录与已知缺口见 [r10 修复记录](../../psp/docs/r10_field_combat_anims_20261231.md)
  与 [STATUS.md](../../psp/docs/STATUS.md)。
