# License scope and third-party notices

Copyright (C) 2026 hello-myj and contributors.

Unless a file or component states otherwise, the original application code,
porting code, tools and documentation authored for this repository are licensed
under the GNU General Public License, version 3 or (at your option) any later
version (SPDX-License-Identifier: GPL-3.0-or-later). See LICENSE for the complete
license text.

This default does not replace any third-party copyright, license, attribution,
trademark or asset notice. Third-party components retain their original terms;
file-level notices take precedence for those files. Generated resources retain
the terms applicable to their source material. Inclusion in this repository does
not grant ownership of third-party names, characters, logos or other marks.

## XiaoZhi

The voice client links the fixed-point build of [libopus 1.5.2](https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz).
The [build script](XiaoZhi/tools/prepare_opus.py) verifies the upstream archive before compiling it.
The application package carries the [upstream copyright notices and license](XiaoZhi/OPUS-LICENSE.txt).
No service credentials or user recordings are included.

## OutRun

- Upstream: https://github.com/ZgzInfinity/OutRun
- Revision: 6882721c99bc79365f815f68d389bf5078129e68
- Upstream distribution includes GNU GPL version 3 in
  OutRun/vendor/upstream/LICENSE; preserve the upstream copyright and other
  notices, including those applicable to artwork and audio.
- Aster port code: GPL-3.0-or-later, as marked in its source files.
- Source and resource provenance: OutRun/vendor/UPSTREAM.md and the upstream
  README. This repository does not independently relicense upstream assets.

## Pixel Wheels

- Upstream: https://github.com/agateau/pixelwheels
- Revision: 0ed0376a6b1e4ba0f055b788fb84cb08d20cf8ea
- Author: Aurélien Gâteau and contributors.
- Original game code and Aster port: GPL-3.0-or-later.
- Original utility code: Apache-2.0, as identified by the upstream notices.
- Original and converted artwork/audio: CC-BY-SA-4.0, subject to any applicable
  file-specific notices supplied upstream.
- License texts: PixelWheels/vendor/upstream/LICENSE.*.
- Source and resource provenance: PixelWheels/vendor/UPSTREAM.md.

## TouchTest

The original Aster multitouch diagnostic application and its tools are licensed
under GPL-3.0-or-later. See TouchTest/LICENSE and the repository LICENSE.

## Other notices

Keep the third-party license files and individual source notices when copying
or redistributing these components. For dependencies, fonts and other files with
separate notices inside vendor directories, those supplied notices remain
applicable. The shared Aster SDK is installed separately and is not relicensed by
this repository.

## OpenOMF

OpenOMF upstream source is MIT; its icon is CC-BY-4.0. Original One Must Fall2097
game data retains its original terms and is fetched separately, not licensed by
this repository. Aster adapters and tools are GPL-3.0-or-later. See
OpenOMF/vendor/UPSTREAM.md and retained upstream license files for provenance.
The original-engine build also statically links wasi-libc and LLVM compiler
builtins, and uses declaration-only SDL2/ENet headers; preserve their applicable
component notices when distributing a build.


## GoldMiner

GoldMiner-Rebirth code is MIT, copyright Lazy_V. Original assets are described by upstream as sourced from the Internet and modified; the code licence does not establish asset redistribution rights. Aster C adapters and tools are GPL-3.0-or-later. See GoldMiner/vendor/UPSTREAM.md and vendor/upstream/LICENSE. WASI libc/compiler runtime dependency notices also apply to linked code.

GoldMiner small UI text uses DejaVu Sans. The font and its full licence notices are retained in GoldMiner/vendor/fonts/DejaVuSans.ttf and LICENSE-DejaVu.txt. Upstream Kurland titles remain unchanged in style.

## GoldMinerParty

GoldMinerParty uses the GoldMiner assets and upstream notices listed above. The
multiplayer client, game rules and room service are distributed under GPL-3.0-or-later.
The runtime module is built from `src/party.c` and `server/bridge.c`. The server
uses the MIT-licensed `ws` package. See `GoldMinerParty/assets/fonts/OFL.txt` and
`GoldMinerParty/assets/fonts/ASTER-UI-NOTICE.txt` for the two font subsets.
The two supplied recordings are documented in `GoldMinerParty/assets/music/README.md`.
Artwork, sound effects and recordings retain their separate terms. Distribution
with this application does not relicense those materials under the code license.

## PostalDrift

The game uses a Noto Sans SC glyph subset. The SIL Open Font License 1.1 and
font copyright notice accompany it in [PostalDrift/res/OFL.txt](PostalDrift/res/OFL.txt).
The project supplies the finished artwork, procedural instrumentals and sound
effects. The vocal track is the supplied in-game edition of
[把夏天寄出去](PostalDrift/docs/theme.md), created with Suno. See the
[audio credits](PostalDrift/docs/score.md) for the source tools and file layout.
The repository code license does not relicense these assets.

## OpenTyrian

OpenTyrian engine code is GPL-2.0-or-later; offline OPL synthesis retains its
LGPL-2.1-or-later notices. Aster adapters/tools are GPL-3.0-or-later. Original
Tyrian 2.1 data and converted audio retain their freeware terms, are downloaded
separately, and are not relicensed by the repository GPL. See
OpenTyrian/vendor/UPSTREAM.md, upstream/COPYING and
upstream/doc/tyrian-freeware-license.txt. SDL headers, wasi-libc, LLVM builtins
and Binaryen retain their own licenses.

OpenTyrian Chinese UI uses a bitmap subset of Noto Sans CJK SC 2.004,
licensed under SIL Open Font License 1.1. Preserve
OpenTyrian/vendor/licenses/Noto-OFL.txt with this font data.

## PAL / 仙剑奇侠传

`PAL/sdlpal-aster` 保存 sdlpal-embedded 的固定源码快照（`795fc8ae9133b020855f4ef5d44abef23b5f0fce`）及 Aster 兼容补丁，保留原许可证和作者记录。`PAL/pal-resources` 为用户旧项目所用 DOS 数据镜像的固定快照（`b6945a2a55717a76c7290fded90ad435acf598de`）；游戏数据来源与引擎代码许可分别处理。字体为 Fusion Pixel Font，OFL-1.1 文件和固定版本压缩包保存在项目内。详细来源及许可边界见 [PAL 来源说明](PAL/UPSTREAM.md)。
PAL 的 P4 原生 UI 字体由固定版本 Aster 18px cpfont 子集生成，基于 Droid Sans Fallback（Apache-2.0）与 DejaVu 拉丁字形（Bitstream Vera / DejaVu notices）。原始 bitmap 快照、摘要及许可保留在 `PAL/port/font-sources`。

## HiFiPlayer / Aster 音乐

动态歌词的视觉设计参考了 Folia。播放器随包分发 Noto Serif SC 和 Noto Sans SC 的字形子集及各自的 OFL-1.1 许可。设计参考、字库来源和版权声明见[播放器 README](HiFiPlayer/README.md#动态歌词的设计参考与字体)。

## Freedoom

DoomGeneric 按上游 GPL 条款编译。使用的 Freedoom Phase 1 0.13.0 IWAD 和桌面图标遵循上游 BSD 条款。中文界面使用 Fusion Pixel Font 的 OFL-1.1 字形子集。配乐使用上游 MIDI 与另行提供的 SoundFont 生成。保留各资源对应的版权与许可，见 [Freedoom 来源说明](Freedoom/README.md#第三方来源) 和 [图标许可](Freedoom/assets/COPYING-FREEDOOM.txt)。

## ChromaImpact / 極彩夜行·重击

游戏使用 Fusion Pixel Font 12px 中文点阵字形子集。保留随包的 [SIL OFL 1.1 许可](ChromaImpact/res/OFL.txt) 和[声音素材说明](ChromaImpact/res/efforts.txt)。[城市及人物插画](ChromaImpact/art/city)与游戏源码一起维护。

## TidalRecords / 潮汐唱片社

游戏使用 Noto Sans SC 字形子集，随包附带 [SIL OFL 1.1 许可](TidalRecords/res/OFL.txt)。插画、编曲和音效的制作过程见[制作笔记](TidalRecords/docs/制作笔记.md)。
