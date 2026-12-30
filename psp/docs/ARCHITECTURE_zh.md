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

1. `src/*.c` 由 `psp-gcc` 编译为 `build/CMakeFiles/okitsune.dir/src/*.c.obj`（15 个对象，含 `itemui.c`）。
2. 链接为 `build/bin/okitsune`（ELF），随后 `psp-fixup-imports`、`psp-prxgen`。
3. 生成 `build/bin/okitsune.prx`、`build/bin/PARAM.SFO`，由 `pack-pbp` 打成 `build/bin/EBOOT.PBP`。
4. `build/compile_commands.json` 记录每条实际编译命令。

成品统一放在 `build/bin/`，`build/` 根目录只保留 CMake 生成文件；源码目录不再存放 `.o` / `.elf` / 预编译 PRX；旧 Makefile 与旧对象全部归档在 `work/legacy_make_20261229/`。
`tools/build_engine.sh` 只是调用 `build.sh` 的薄包装。

r5 最终构建（2026-12-29）：`EBOOT.PBP` 1,008,674 字节，SHA-256 `A7D064938F5DE03295D000AACF5732BF69DDEF769E216B11F37228701ADC964C`；`okitsune.prx` 720,102 字节，SHA-256 `B01149B93202F025009DFEDEF12589513745674D33A1C0281963FEE77677D21B`。历史验证见 `docs/r5_playthrough_20261229.md`。**r10 最新构建（2026-12-31）**：`EBOOT.PBP` 1,030,714 字节，SHA-256 `4BCC8B992E8DB62A968716D92E13B1676F56ACC7CD2DF38208A9F47ECED4D546`；`okitsune.prx` 742,142 字节，SHA-256 `C9BCEDF1C6AB8265634D5799D99AE37CE1BC6B51BD7488E737FD895CFF3E5FA5`；本轮为场地战斗/HP、动画与屏幕色调、$ta/YUGE 大图、地图名与存档点修复，见 `docs/r10_field_combat_anims_20261231.md`。**r9（2026-12-30，已被取代）**：EBOOT 1,010,194B `8DCC…B576`、PRX 721,622B `9F00…2DE8`，事件页朝向/原始视野/视差切片，见 `docs/r9_scene_fidelity_20261230.md`；r8（性能/OOM）见 `docs/r8_perf_memory_20261230.md`，二进制备份在 `work/r8_final_bin/`。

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
# r8：全部视差（含 !honden_0 等短哈希名）转 T8，保证 1.5MB VRAM 能装下
python tools/convert_parallax_t8.py
# r10：地图名改用 displayName（重编 map）；[対象者] 标记；动画表；$ta/YUGE 单格贴图（需在 convert_tex 之后、rechunk 之前）
python tools/compile_data.py
python tools/compile_target_flags.py
python tools/compile_animations.py
python tools/convert_big_characters.py --apply
# r9：事件页 image.direction/pattern → data/mapimg.bin
python tools/compile_map_images.py
# r9：T8 视差 512x512 → 512x128 切片并重写 imgidx（必须在 convert_parallax_t8.py 之后）
python tools/rechunk_parallax_t8.py --check
python tools/rechunk_parallax_t8.py --apply
```

4444 转换原件备份在 `work/tex_rgba_backup_20261229/`（692 个文件）；r8 视差 T8 原件备份在 `work/tex_parallax_t8_orig_20261230/`（290 个文件）；r10 超大角色图旧贴图/imgidx 备份在 `work/bigchar_backup_20261230/`。r8 的 333 块 512×512 T8 已切成 1122 片 512×128（59 个视差条目），旧件备份在 `work/tex_parallax_rechunk_orig_20261230/`。当前 `imgidx.bin` 87,043B（1143 条；`$ta`=12 片 288×224、`YUGE`=96 片 156×167）、`target.bin` 1,833B、`anim.bin` 91,904B、`mapimg.bin` 19,876B（54 maps）；数据共 6111 个文件。

**map16 视差内存修复（2026-12-29 r5）**：`tools/compress_touge_t8.py` 把 map16 的 30 张 `!TOUGE1` 视差（短哈希名 `_xxxxxxxx.tex`）从 fmt=1 RGBA4444 转为 T8，13,400,904 → 6,716,232 字节；原件备份在 `work/tex_touge_t8_orig_20261229/`。同时 `src/mapscene.c` 只对与镜头相交的视差块调用 `tex_get_piece()`，不再一次性读入全部 30 块。两处一起修复了 map16 进入时 `atlas_m016_2` 处 OOM 以及 HUD 字体页被挤占的问题；`psp/data/tex` 与 ms0 已同步。

## 渲染/VRAM 架构（2026-12-29 起，2026-12-30 r8/r9 扩展）

- 帧缓冲：5650 双缓冲（`fb0=0x00000000`, `fb1=0x00044000`），depth `0x00088000`（0x44000 字节，约 0.27MB）。**r8**：引擎是纯 2D，深度测试从未启用、depth 从未写入；故把 `VRAM_TEX_BASE` 从 `0x040CC000` 移到 `0x04088000`，复用 depth 区作为纹理区，纹理 VRAM 预算约 1.5MB（`0x04088000..0x04200000`）。`sceGuDepthBuffer()` 保留仅为满足 GU 初始化，不会被 GE 写入。
- `pictures_*` / `parallaxes_*` 的 4444/T8 贴图由 `tex_upload()` 直接上传到 VRAM（CPU 写 VRAM + `sceGuTexSync()`），带免费块分配与 LRU 驱逐；VRAM 不足时才回退主内存。`system_Window` / `system_Menu_Cursor` 为 4444 进 VRAM（32KB + 2KB）；`system_IconSet` 为 512×512 T8（256KB）。r8 所有视差为 T8，并把地图阶段仍加载的旧 16px 字库（`font0..9`）去掉：说话人名字改用原生 13.125px，地图阶段只加载 `font13_*`（9 页）。
- 地图 atlas、字体、角色小图仍为 8888 主内存贴图（实测这部分在真机上足够快；全屏图片在 RAM 中采样才会使 `sceGuSync` 达到 55–149ms）。r7 字体新增 9 页 `font13_*`（2.36MB RAM），旧 16px 10 页仍保留给非 13.125px 的旧 scale。
- **地图渲染（r7）**：图块/视差/角色 NEAREST、精确 32px、完整 cell UV、屏幕原点 `snap_px()` 整像素对齐。**r9**：世界层改为按原版 1024×576 取景（`VIEW_W=683, VIEW_H=384`，32px 图块下 21.33×12 tile），经 `gfx_world_begin()` 以 `480/683 × 272/384` 缩到屏幕；世界层用 LINEAR（避免 0.703 缩放丢像素/锯齿），仍用精确 32px 四边形和完整 cell UV；相机/剔除/图块范围/小地图居中均按 `VIEW_*`。pictures/立绘/名字框/文字/HUD 在世界层之后按原生 480×272 绘制，保持 LINEAR。相机 `cam_x/cam_y` 的 0.05 平滑插值未改。详见 `docs/r7_ui_render_20261230.md`、`docs/r9_scene_fidelity_20261230.md`。
- **r9 视差/事件图集**：视差 512×128 T8 切片（64KB+1KB palette/条）；`ImgEnt` 的 `pieces/pc0/pr0` 动态分配（最大 120 片），`mapscene.c` 以 `pr0*128` 定位；`data/mapimg.bin`（`OKMI` v1）载入 `MapEvent.page.img_dir/img_pat`，`refresh_char_page()` 在页面激活时应用 `image.direction/pattern`（之后允许 move route 改变），隐藏页清标志。这同时修复了 `$HUTON`（黄猫→茶柱老师）与 `$5`（第 3 行透明 → 竹筒前隐藏三恶灵）。
- **r9 性能**：PPSSPP 抽测六片视差 map2（21,10）frame 600/900/1200 fps=59、0 `tex vram full`（15 条切片全驻留 VRAM）；map16 frame 600 fps=59；map18/map7 稳态 59fps；map1/map3/map5 frame 300 fps=57。r8 的 1.5MB VRAM 基址/T8/去旧字库逻辑未改。详见 `docs/r9_scene_fidelity_20261230.md`。
- **r10 动画/色调（map7 火事）**：新增 `src/anim.c/.h` + `data/anim.bin`（`OKAN` v1）播放 MV `Show Animation`（code 212）：世界层内、角色与 upper 图块之后绘制；`anim_wait_frames()` 供 wait 使用；`mapscene.c` 每帧 `anim_update()`、地图切换 `anim_clear_all()`。`gfx.c` 新增 `set_tint()/gfx_apply_tint_overlay()`；`mapscene.c` 维护 tone 当前/目标/速率（每帧插值），在 pictures/weather 之后、standing/名字框/金币/消息之前叠加（世界+心 HUD 被染，窗口/文字/金币保持原色），地图切换时清零。SE/hue/部分 target flash 未做。
- **r10 多格角色**：`convert_big_characters.py` 把 `$ta`（1296×1344，3×4 格 → 288×224）与 `YUGE`（12×8 → 156×167）从整张 sheet 改为每格一张贴图，`imgidx` 条目满足 `npieces == ncols*nrows`；`draw_char_sprite()` 依 `(row,col)` 取 `tex_get_piece()`。`$ta` 12 格全生成（静态角色 pattern 会复位为 1，必须含 neutral 帧）；`YUGE` 生成事件块 12 格，其余回退首格。数据按需加载 + LRU，map7 两片约 1.0MB 主内存。
- **r10 场地战斗/HP**：`interp.c` 311/312/315/316/317/326 按 MV 参数布局；`GameState.param_plus[8][8]`（`317`，存档 v3 在 v2 自开关段后追加 128B，v2 读兼容）；`enemy_dmg[1000]`（`enemyDamage[]`，CE9/CE132 `new Array(999)` 清零，新游戏/读档清零）；CE7/CE8 原生（`target.bin` 的 `[対象者]` 位）；`122` kind5 Character；`285` infoType1；`cond_eval` type12 脚本表达式求值。全队 HP=0 → SW9 + HP=1（NoGameover2 等价）→ CE14。`update_triggers` touch 按 MV：撞上/走进事件（或 AreaEvent 矩形）才触发；`normal_event_at_tile` 支持 AreaEvent；`player` 固定速度 5（原版 alwaysDash；□ 不再冲刺）。页级 moveRoute、205 route code 13、动画 SE/hue 为已知缺口。
- **UI/存档（r7）**：`src/itemui.c` 实现原版 `Scene_Item` 布局（帮助窗/双标签类别窗/两列物品窗/图标/数量/两行说明/爪子光标），由 CE1 `SceneManager.push(Scene_Item)` 打开；START/Triangle/Cross 均进入该界面。旧 7 项系统菜单与全部 XMB `sceUtilitySavedata` 代码已删除；存档只在神社存档点写本地单档 `ms0:/PSP/GAME/OKITSUNE/save/save00.bin`，标题「继续游戏」仅在本地档存在时可用并直接读取。
- **r8 真机性能**：实机 r7 日志显示 VRAM 满时全屏 4444 视差/图片掉回主 RAM，`sceGuSync` 达 42–47ms（16–19fps），map3 随后加载 `atlas_m003_0` 时 OOM。r8 扩大 VRAM 预算 + 视差全 T8 + 去掉地图旧字库后，PPSSPP 抽测 map1/2/3/5/7/13/14/16/18/31 均无 `tex vram full`、无旧 `font0..9`、无 FATAL；有稳态帧日志的 map1/2/3/5/7/13 为 56–59fps（真机待测）。详见 `docs/r8_perf_memory_20261230.md`。
- 性能计数：`boot.log` 每 300 帧输出 `stats ... fin/sync/vbl/swap/...`；慢帧输出 `SLOW ...` 细分。

## 制作 ISO（UMDGenCLI，固定版）

staging 目录（例如本机脚本里的 `D:\测试\iso_build\iso_root`，可用任意路径）需包含 PSP_GAME/SYSDIR/EBOOT.BIN = `build/bin/okitsune.prx`、PARAM.SFO（CATEGORY 为 UG）与 USRDIR/data（= `psp/data`）。
调用 `tools/dotnet9/dotnet.exe tools/umdgencli_src/.../umdgen.dll create <staging> <out.iso> --label OKITSUNE_TALE --padding umd`。
UMDGenCLI 是维护者本地使用的第三方工具（不在仓库内，具体用法依你的版本而定）；发布物构建脚本与哈希记录见 `work/`。本机修改版把路径表按 BFS 输出、目录大小按排序后记录计算（否则真 PSP 只认前 11 个目录）。

旧构建（`work/legacy_make_20261229/`）仅供追溯，不参与当前构建。
