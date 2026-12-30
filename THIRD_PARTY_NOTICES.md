# 第三方组件与许可 / Third-Party Notices

本仓库的原创源代码、转换脚本与文档采用 MIT License（见 [LICENSE](LICENSE)）。
下列第三方组件在构建或运行时被链接/使用，但源码不在本仓库内；其版权归各自作者所有，许可如下。

本项目**不包含任何 GPL 许可的源码**。PPSSPP 仅作为外部模拟器用于测试，不链接也不随仓库分发。

## 1. PSPSDK / pspdev（BSD-3-Clause）

- 用途：PSP 头文件、运行时库和构建工具链；`psp/src/main.c`、`psp/src/gfx.c` 中的帧缓冲、纹理刷新流程参考了 PSPSDK 自带的 GU 示例（源码注释已注明 "PSPSDK GU samples"）。
- 项目：https://github.com/pspdev/pspdev
- 许可文件：pspdev 安装目录下的 `psp/share/licenses/pspsdk/LICENSE`。

```text
Copyright (c) 2005  adresd
Copyright (c) 2005  Marcus R. Brown
Copyright (c) 2005  James Forshaw
Copyright (c) 2005  John Kelley
Copyright (c) 2005  Jesper Svennevid
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The names of the authors may not be used to endorse or promote products
   derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## 2. Tremor (libvorbisidec) / libogg / libvorbis（BSD-3-Clause, Xiph.Org）

- 用途：`psp/src/audio.c` 通过 pspdev 提供的 Tremor（libvorbisidec）/libogg/libvorbis 解码 OGG、播放 BGM/SE。
- 许可：BSD 3-Clause（Xiph.Org Foundation）。
- 版权：Tremor 与 libogg 为 Copyright (c) 2002, Xiph.org Foundation；libvorbis 为 Copyright (c) 2002-2020, Xiph.org Foundation。
- 许可文件：pspdev 安装目录下的 `psp/share/licenses/tremor/COPYING`、`libogg/COPYING`、`libvorbis/COPYING`。

```text
Copyright (c) 2002, Xiph.org Foundation

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

- Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

- Neither the name of the Xiph.org Foundation nor the names of its
contributors may be used to endorse or promote products derived from
this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION
OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

（libogg 的许可文本与 Tremor 相同，版权年份为 2002；libvorbis 的版权年份为 2002-2020，其余条款相同。）

## 3. 仅用于工具/测试的第三方软件（不随本仓库分发）

- **Python 3**（PSF License）与 **Pillow**（MIT-CMU License）：仅 `psp/tools/*.py` 在生成数据时使用。
- **PPSSPP**（GPL-2.0-or-later）：仅作为外部模拟器测试。本项目不链接、不修改、不分发 PPSSPP 的代码或二进制。
- **UMDGenCLI 等 ISO 打包工具**：维护者在本地手工用于制作发布 ISO，不在本仓库内，也不参与 EBOOT 构建。

## 4. 相关项目：F-H-PSP（MIT）

- 项目：https://github.com/Br1skyy/F-H-PSP （Fear & Hunger 的 RPG Maker MV → PSP 原生 C 移植，MIT License）。
- 与本项目的关系：两者都是独立的 RPG Maker MV → PSP 移植，结构与实现不同。2026-12-30 将本仓库 `psp/src/*.[ch]` 与 F-H-PSP 公开源码（C/H）做归一化空白后的 12-token shingle 比对（忽略注释），未发现重合片段；也未发现 `fbits`、`msg_psp_keys`、`mapscene`、`g_save_path` 等本项目符号出现在对方源码中。因此本仓库当前**未直接引用或复制** F-H-PSP 代码。
- 在此感谢 F-H-PSP 的开源工作作为同类项目的参考。若未来本项目借鉴或复制其任何具体代码，我们会按 MIT 许可在源码注释、README 和本文件中注明原作者与来源。

## 5. 原版游戏与插件

- 《古今东西狐狸物语》原作、素材及其使用的 RPG Maker MV 插件（包括 TMMoveEx、YEP_SmartJump 等）版权归各自权利人所有；本仓库不分发它们的代码或素材。`compile_data.py` 等工具只在本地读取你合法持有的原版游戏数据，并按插件公开的行为实现对应逻辑（例如 region 247/255 的通行规则）。
- 详见 [NOTICE.md](NOTICE.md)。

## 6. AI 协助声明

本项目代码、转换工具和文档有相当部分由 AI 编程助手（DeepSeek）协助生成/修改，由维护者整合、测试和迭代。AI 输出可能存在错误或遗漏；欢迎审阅代码、提 Issue 或 PR。上述第三方许可与署名不因 AI 协助而改变。
