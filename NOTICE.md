# 版权与素材声明 / NOTICE

本项目是《古今东西狐狸物语》（Steam 英文名 **Nine-Tailed Okitsune Tale**）的**非官方、非商业粉丝移植尝试**，与原作者、发行方没有任何关联，也未获得其认可或授权。

原版游戏：**Nine-Tailed Okitsune Tale / 古今东西狐狸物语** — [Steam 页面](https://store.steampowered.com/app/2348650/)（App 2348650；发行：ChaoGames；作者/版权：©2023 BAYACHAO）。请支持原版。

本仓库**不包含**以下内容，它们**不在** MIT 许可范围内，版权归各自权利人所有：

- 原版游戏程序与数据（`www/`、`Game.exe`、NW.js 运行时等）
- 原版图片、字体、音频、地图、文本及其他美术/文本素材
- 由上述素材解密/转换生成的 `psp/data/`、`psp/work/img/` 等中间产物
- 由上述素材构建的 EBOOT/ISO/ZIP 发布物、存档
- 原版的商标、Logo 与角色形象

`RPG Maker MV`、`PSP`、`PlayStation`、`PPSSPP` 等名称与商标归各自权利人所有。

要构建可运行的数据，请使用你**合法持有的原版游戏副本**。请勿在本仓库的 Issue、PR、Release 或 Wiki 中上传原版素材或其转换产物。若你是权利人并认为本仓库有不妥之处，请通过 Issue 联系维护者。

## 截图与 Logo 说明

`docs/images/logo.png` 是原版游戏内的 Logo 图（取自原版 `img/pictures/title`，缩小裁剪后用于 README 展示，仅作识别/展示用途）；`docs/screenshots/` 中的图片是 r10 在 PPSSPP 上运行的画面，仅用于展示移植效果。以上图片中出现的原版角色、Logo、美术、文本与界面版权归原作者/发行方（©2023 BAYACHAO）所有，**不在 MIT 许可范围内**；这不代表本仓库包含原版素材或获得授权。若你是权利人并希望撤下相关图片，请通过 Issue 联系维护者。

## 第三方组件与许可

本仓库不包含任何 GPL 许可的源代码。以下第三方组件在构建或运行时会用到/被链接，但源码不在本仓库内，版权归各自作者所有：

- **PSPSDK / pspdev**（BSD-3-Clause）：PSP 头文件、库与构建工具链；`psp/src/main.c`、`psp/src/gfx.c` 的 GU 帧缓冲/刷新流程参考了 PSPSDK 的 GU 示例。
- **Tremor (libvorbisidec) / libogg / libvorbis**（BSD-3-Clause，Xiph.Org Foundation）：`psp/src/audio.c` 用它们解码 OGG 并播放音频。
- **Python / Pillow**（PSF License / MIT-CMU）：只用于 `psp/tools/` 的数据转换脚本，不随游戏分发。
- **PPSSPP**（GPL-2.0-or-later）：仅作为外部模拟器测试，不链接、不随本仓库分发。
- **F-H-PSP**（https://github.com/Br1skyy/F-H-PSP ，MIT）：另一个 Fear & Hunger 的 RPG Maker MV → PSP 原生移植。本项目与它没有代码复制关系（2026-12-30 源码比对未发现重合片段）；在此作为同类开源项目致谢。如未来借鉴其具体代码，会在源码、README 与本文件中注明。

完整的版权声明、BSD 许可文本与相关项目说明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

## AI 协助声明

本项目的 C 代码、转换工具和文档有相当部分由 AI 编程助手（DeepSeek）协助生成/修改，由维护者整合、测试和迭代。AI 输出可能存在错误或遗漏，欢迎审阅代码、提 Issue 或 PR。第三方许可与署名不因 AI 协助而改变。
