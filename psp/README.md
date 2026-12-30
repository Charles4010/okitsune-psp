# 古今东西狐狸物语 PSP 移植工程

## 目录结构（清理后）

```
psp/
  CMakeLists.txt        # 标准 PSPSDK/CMake 工程定义（15 个 src/*.c -> 对象 -> PRX -> EBOOT）
  build.sh              # 配置并调用 CMake 构建（薄脚本，不含手写编译/链接规则）
  src/                  # 全部 .c / .h 源码
  resources/            # ICON0.PNG / PIC1.PNG（PBP 资源）
  data/                 # 运行时资源（6111 个文件；短哈希安全名 + 4444/T8 贴图 + mapimg.bin + anim.bin + target.bin + $ta/YUGE 单格贴图）
  tools/                # 数据转换脚本、诊断/自动化工具、paths.py 路径与字体发现
  docs/                 # 对照记录/截图/STATUS
  build/                # CMake 生成：对象/配置 + bin/（ELF、PRX、EBOOT）
  dist/                 # 发布 ISO/ZIP/安装指南（old/ 为历史包）
  work/                 # 中间产物、日志、备份（legacy_make_20261229 为旧 Makefile/.o）
```

## 引擎构建（CMake + PSPSDK）

环境：pspdev 工具链（默认 `PSPDEV=/opt/pspdev`，可用环境变量覆盖）与 CMake ≥ 3.16、Ninja。Windows 下请用 MSYS2 bash 并把 `PSPDEV` 指向 pspdev 前缀（如 `/d/msys64/opt/pspdev`）。

```bash
cd psp
PSPDEV=/opt/pspdev bash build.sh          # 加 --clean 清理后重建
# 等价于：
# export PSPDEV=/opt/pspdev
# export PATH=$PSPDEV/bin:$PATH            # 仅 MSYS2 下且存在 <msys-root>/mingw64/bin 时自动补运行时目录
# cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake -DCMAKE_BUILD_TYPE=Release
# cmake --build build
```

构建流程（由 CMake/pspdev.cmake + CreatePBP.cmake 驱动，全部从源码开始）：

1. `src/*.c` 由 `psp-gcc` 编译为 `build/CMakeFiles/okitsune.dir/src/*.c.obj`（15 个对象）。
2. 链接为 `build/bin/okitsune`（ELF），随后 `psp-fixup-imports`、`psp-prxgen`。
3. 生成 `build/bin/okitsune.prx`、`build/bin/PARAM.SFO`，由 `pack-pbp` 打成 `build/bin/EBOOT.PBP`。
4. `build/compile_commands.json` 记录每条实际编译命令。

成品统一放在 `build/bin/`，`build/` 根目录只保留 CMake 生成文件；源码目录不再存放 `.o` / `.elf` / 预编译 PRX；旧 Makefile 与旧对象全部归档在 `work/legacy_make_20261229/`。
`tools/build_engine.sh` 只是调用 `build.sh` 的薄包装。

r5 最终构建（2026-12-29）：`EBOOT.PBP` 1,008,674 字节，SHA-256 `A7D064938F5DE03295D000AACF5732BF69DDEF769E216B11F37228701ADC964C`；`okitsune.prx` 720,102 字节，SHA-256 `B01149B93202F025009DFEDEF12589513745674D33A1C0281963FEE77677D21B`。历史验证见 `docs/r5_playthrough_20261229.md`。r6 见 `docs/review_fixes_20261230.md`。

**r10 最终构建（2026-12-31，当前最新）**：`build/bin/EBOOT.PBP` 1,030,714 字节，SHA-256 `4BCC8B992E8DB62A968716D92E13B1676F56ACC7CD2DF38208A9F47ECED4D546`；`build/bin/okitsune.prx` 742,142 字节，SHA-256 `C9BCEDF1C6AB8265634D5799D99AE37CE1BC6B51BD7488E737FD895CFF3E5FA5`。本轮（用户 10 张截图 + 4 条反馈）：①**场地战斗/HP**：原版没有回合制；修 `311` 参数布局（受伤真扣 HP，心 HUD 变灰）、`317` MHP/paramPlus（存档升 v3，v2 兼容）、`122` kind5、`285`、CE7/CE8 原生化 + `target.bin`（`[対象者]`）、`script_try`/`cond_eval` 支持 `enemyDamage[]`/self-switch 脚本；□ 攻击命中 4 只金モニニ → 击败 → SW76 → 茶柱对白；全灭 → SW9 → CE14；去掉 □ 冲刺；touch 改为撞上/走进才触发（AreaEvent 2×2）。②**P1 火灾**：`compile_animations.py` + `anim.c`（OKAN，152 动画/7011 格）+ `anim_draw_world`，`212` 等待动画时长，`223` 屏幕色调（tone 插值 + 世界/心 HUD 叠加，文字/金币不染）。③**地图**：`$ta` 田地（288×224 单格贴图、12 格全生成，修复 pattern 复位选中空格变褐）、`YUGE` 蒸汽（12 格+回退）、地图名用原版 displayName（Map7=田园）并下移不压金币。④**存档点**：15 个「セーブポイント」在自然站位可触发（Map2 here / Map19 front / Map7 选单）；v3 保存 12,490B 并读回。详见 `docs/r10_field_combat_anims_20261231.md`。

**r9 构建（2026-12-30，已被 r10 取代）**：`build/bin/EBOOT.PBP` 1,010,194 字节，SHA-256 `8DCC6B69CE5B2A7E613074A8A72B60142DA7655260BBD427BD2632466374B576`；`build/bin/okitsune.prx` 721,622 字节，SHA-256 `9F00C8E8171C385B134E6C6DD886862975A16DCF2715AF7408AE5B2929082DE8`。本轮修复：①事件页 `image.direction/pattern`（`data/mapimg.bin`）——map3 茶柱老师恢复为绿色老师行、黄猫/被褥消失，map5 竹筒打开前不再出现三只恶灵；②地图世界层按原版 1024×576 取景（683×384 逻辑像素，21.33×12 tile）缩到 480×272，UI/文字/HUD 保持原生像素；③视差 512×512 T8 → 512×128 切片（333→1122 片，`imgidx` 83,756B）+ `ImgEnt` 动态数组，视野扩大后仍全部驻留 1.5MB VRAM。PPSSPP 稳态与 r8 持平（六片视差 map2 frame 600/900/1200 为 59fps）；详见 `docs/r9_scene_fidelity_20261230.md`。

r8 最终构建（2026-12-30，上一版）：`EBOOT.PBP` 1,009,034 字节，SHA-256 `3CE2E4F609E222F5F45A132D857BDAE717617DF46E3978D57544384D80E5EFAC`；`okitsune.prx` 720,462 字节，SHA-256 `AA336D9B0C04C0296A8F7FC4034A86E8FFF88E49535F2BFFD6DA6F188FFA9020`。修复真机日志中的 VRAM 满→全屏贴图回主 RAM（`sceGuSync`≈42ms）与 map3 OOM：复用未用 depth 区扩大纹理 VRAM 到约 1.5MB、全部视差转 T8、说话人名字改用原生 13.125px 使地图阶段不再加载旧 16px 字库；详见 `docs/r8_perf_memory_20261230.md`。r8 EBOOT/PRX 备份在 `work/r8_final_bin/`。

r7 构建（2026-12-30）：`EBOOT.PBP` 1,009,050 字节，SHA-256 `D59FF43F1B36E72302FA2E646CFBBB47251C9A1A85BE45BABFB54FCE11EB61E2`；`okitsune.prx` 720,478 字节，SHA-256 `D7BC33C0CED54EEBEAF323F9BFE5AA0006AD05EDC194F3C7FF9F7EA3E2F43795`。包含图块邻取样/拼接缝修复、原生 13.125px 字体、移除 XMB 存档界面、原版 `Scene_Item` 风格物品界面；详见 `docs/r7_ui_render_20261230.md`。

## 数据准备流程

从原始 `www/` 生成 `psp/data` 后（文本/贴图/音频转换脚本见 `tools/`；路径与字体由 `tools/paths.py` 解析，可用 `OKITSUNE_WWW_DIR`、`OKITSUNE_DATA_DIR`、`OKITSUNE_WORK_DIR` 等覆盖），需按顺序执行：

```bash
# 全新生成的 data：
python tools/sanitize_asset_names.py data --apply --out-map work/asset_short_map.json
# 当前这棵树若已是 r2 的 _XX 名字，再加 --orig-map work/asset_rename_r2_map.json，
# 并照常输出 work/asset_short_map.json。该步骤把含 $ % ! ( ) [ ] , 空格 - 或
# >30 字节的文件名改为 _<8位FNV1a>.<ext>（真 PSP 只接受 ≤30 字节安全名）。
python tools/convert_tex_4444.py data --apply --orig-map work/asset_short_map.json \
       --backup-dir work/tex_rgba_backup
# 把 pictures_* / parallaxes_* 的 fmt=2 RGBA8888 转成 fmt=1 RGBA4444（体积/带宽减半，可放入 VRAM）。
# 重建 UI 皮肤（Window/Menu_Cursor 为 4444 保留 alpha；IconSet 裁为原生 512x512）
python tools/convert_ui_tex.py
# r8：全部视差（含 imgidx 中的短哈希物理名）转 T8（1.5MB VRAM 内可容纳全屏层）
python tools/convert_parallax_t8.py
# r10：地图名改用 MapNNN.displayName（重编 map；sys/db/common 不变）
python tools/compile_data.py
# r10：事件 [対象者]/[非対象者] 标记 → data/target.bin（OKTG v1，365 事件）
python tools/compile_target_flags.py
# r10：动画数据库 → data/anim.bin（OKAN v1：152 animations / 2896 frames / 7011 cells）
python tools/compile_animations.py
# r10：超大角色图拆成单格贴图（$ta 12 格 288x224；YUGE 12 格 156x167 + 回退；必须在 convert_tex 之后、rechunk 之前）
python tools/convert_big_characters.py --apply
# r9：事件页 image.direction/pattern → data/mapimg.bin（OKMI v1；独立于贴图步骤）
python tools/compile_map_images.py
# r9：T8 视差 512x512 → 512x128 切片，重写 imgidx（必须在 convert_parallax_t8.py 之后）
python tools/rechunk_parallax_t8.py --check
python tools/rechunk_parallax_t8.py --apply
# 重新烘焙字体：旧 16px 图集（10 页）+ 原生 13.125px strike（9 页）+ font.bin(OKFNT+OKF13)
python tools/build_font.py
# 按键说明卡 v10（START→物品栏，无系统存档菜单）
python tools/make_keyguide.py
```

4444 转换原件备份在 `work/tex_rgba_backup_20261229/`（692 个文件）；r8 视差 T8 原件备份在 `work/tex_parallax_t8_orig_20261230/`（290 个文件）；r10 超大角色图旧贴图/imgidx 备份在 `work/bigchar_backup_20261230/`。r8 的 333 块 512×512 T8 视差（61,985,900 字节）已切成 **1122 片 512×128**（59 个视差条目）；旧 333 块与旧 `imgidx` 备份在 `work/tex_parallax_rechunk_orig_20261230/`。当前 `data/imgidx.bin` **87,043** 字节（1143 条；`$ta`=12 片 288×224、`YUGE`=96 片 156×167）、`data/target.bin` 1,833 字节、`data/anim.bin` 91,904 字节、`data/mapimg.bin` 19,876 字节；数据共 **6111** 个文件。

**map16 视差内存修复（2026-12-29 r5）**：`tools/compress_touge_t8.py` 把 map16 的 30 张 `!TOUGE1` 视差（短哈希名 `_xxxxxxxx.tex`）从 fmt=1 RGBA4444 转为 T8，13,400,904 → 6,716,232 字节；原件备份在 `work/tex_touge_t8_orig_20261229/`。同时 `src/mapscene.c` 只对与镜头相交的视差块调用 `tex_get_piece()`，不再一次性读入全部 30 块。两处一起修复了 map16 进入时 `atlas_m016_2` 处 OOM 以及 HUD 字体页被挤占的问题；`psp/data/tex` 与 ms0 已同步。

## 渲染/VRAM 架构（2026-12-29 性能修复；2026-12-30 r8/r9 扩展）

- 帧缓冲：5650 双缓冲（`fb0=0x00000000`, `fb1=0x00044000`），depth `0x00088000`（0x44000 字节，约 0.27MB）。**r8**：纯 2D 引擎从未启用深度测试/写入 depth，故复用 depth 区作纹理，`VRAM_TEX_BASE=0x04088000`，纹理 VRAM 预算约 1.5MB（`0x04088000..0x04200000`）。
- `pictures_*` / `parallaxes_*` 的 4444/T8 贴图由 `tex_upload()` 直接上传到 VRAM（CPU 写 VRAM + `sceGuTexSync()`），带免费块分配与 LRU 驱逐；VRAM 不足时才回退主内存。`system_Window` / `system_Menu_Cursor` 也是 4444 进 VRAM（32KB + 2KB）；r8 起所有视差为 T8，物品界面 `system_IconSet` 也进 VRAM（256KB）。
- 地图 atlas、字体、角色小图仍为 8888 主内存贴图（实测这部分在真机上足够快；全屏图片在 RAM 中采样才会使 `sceGuSync` 达到 55–149ms）。
- **r9 取景**：`mapscene.c` 的 `VIEW_W=683, VIEW_H=384`（=原版 1024×576 按 2/3），世界层经 `gfx_world_begin(480/683, 272/384)` 缩放后绘制；相机/剔除/图块范围用 `VIEW_*`，小地图居中。世界层用 **LINEAR**（0.703 缩放避免丢像素/锯齿），仍保留精确 32px 四边形与完整 cell UV；pictures/立绘/名字框/文字/HUD 在 `gfx_world_end()` 后按原生 480×272 绘制，保持 LINEAR。
- 地图图块/视差/角色在 r7 为 NEAREST；r9 起世界层统一 LINEAR（见上）。地图 atlas、字体、角色小图仍为 8888 主内存贴图。字体：`FONT_SCALE=13.125/16` 自动使用原生 13.125px strike（`font13_*` + `OKF13`），其他 scale 走旧 16px 图集（`font0..9` + `OKFNT`）。**r8**：说话人名字改用原生 13.125px，地图/对话阶段不再加载旧 `font0..9`（PPSSPP 抽测日志 `legacy=0`）。
- **r9 视差与事件图集**：视差切成 512×128 T8（每片 64KB+1KB palette），可见 6 块老 512 视差 → 最多 3×4=12 条，约 0.8MB VRAM；`ImgEnt` 的 `pieces/pc0/pr0` 改为按 `npieces` 动态分配（最大 120 片）。`data/mapimg.bin`（`OKMI` v1）在 `map_load()` 后由 `mapimg_apply()` 读入 `MapEvent.page.img_dir/img_pat`；`refresh_char_page()` 在页面首次激活/切换时应用朝向/帧，之后允许 move route 覆盖，隐藏页清标志。
- 存档：无 XMB。游戏内神社存档点（CE132）写单一本地档 `save/save00.bin`；标题「继续游戏」仅在本地档存在时可用并直接读取。7 项系统菜单已删除，START/Triangle 与 Cross 一样打开原版物品界面（`src/itemui.c`）。
- 性能计数：`boot.log` 每 300 帧输出 `stats ... fin/sync/vbl/swap/...`；慢帧输出 `SLOW ...` 细分。

## 制作 ISO（UMDGenCLI，固定版）

staging 目录（例如本机脚本里的 `D:\测试\iso_build\iso_root`，可用任意路径）需包含 PSP_GAME/SYSDIR/EBOOT.BIN = `build/bin/okitsune.prx`、PARAM.SFO（CATEGORY 为 UG）与 USRDIR/data（= `psp/data`）。
调用 `tools/dotnet9/dotnet.exe tools/umdgencli_src/.../umdgen.dll create <staging> <out.iso> --label OKITSUNE_TALE --padding umd`。
UMDGenCLI 是维护者本地使用的第三方工具（不在仓库内，具体用法依你的版本而定）；发布物构建脚本与哈希记录见 `work/`。本机修改版把路径表按 BFS 输出、目录大小按排序后记录计算（否则真 PSP 只认前 11 个目录）。

旧构建（`work/legacy_make_20261229/`）仅供追溯，不参与当前构建。
