# 極彩夜行·破色 · Chroma Rush

零偷来一管青，够点亮灰港的第一盏灯。接下来的一笔，得穿过整条街。

这是为鱼鹰光电 P4C5 和 Aster 模拟器制作的单指划线战斗游戏。6 个街区各有 5 场战斗，途中可解锁 6 名搭档，挑选芯片，挑战街区首领。通关的街区可切换到「逆光」难度。

## 试试第一笔

点「开始夜行」，在灰港选苍崎零，点「出发」再轻触剧情画面。按住下方的青色敌人，向上划过红色敌人，再向右划过黄色敌人，松手清场。

- 按青、红、黄的顺序连击会追加伤害。一笔凑齐三色，顺序任意，都能引爆全场。
- 敌人倒数到 1 时会在你松手后反击。把线延伸到红纹外的空地再松手，搭档就会停在那里。
- 划过白色墨罐能补墨。回划到上一个目标可撤销一段，拖到底栏松手可取消整笔。蓄满 8 格电后点「爆彩」，下一笔不受墨量限制。
- 点右上角暂停，选「保存并返回标题」可留到下次继续。「放弃本区」会清掉本次进度，保留最高分和已解锁内容。

## 构建

[清单](app.toml) 中的应用 ID 为 `aster.chromarush`，版本 1.0.0，最低 ABI 4.6。屏幕为 480×480，需要触控、文件系统、音乐和音效支持。资源随包安装，可与《極彩夜行》和《極彩夜行·重击》独立运行。

以下命令从本目录执行。使用已配置 RV32 AOT 工具链的 Aster SDK。若使用与 `aster-apps` 并列的源码版 SDK，可将 `aster` 换成 `python ../../aster-sdk/tools/aster.py`。

```sh
aster build . --target riscv --hardware osptek-p4 --aot
aster verify dist/riscv/osptek-p4/aster.chromarush.ast --target riscv
```

## 回放测试

先构建上面的安装包。将源码版 `aster-sim` 和 `aster-sdk` 放在 `aster-apps` 旁边，使用 Node.js 22 或更新版本，在 `aster-sim` 中运行一次 `npm ci`。路线测试还需要能编译 WASM 的 Clang，可通过 `ASTER_WASI_SDK` 指定含 `bin/clang` 的工具链根目录。

```sh
node tests/play.cjs
node tests/routes.cjs
node tests/tour.cjs
```

1. `play.cjs` 用模拟器打开安装包，对照[首战触摸记录](tests/opening.json)，检查过关和存档恢复。
2. `routes.cjs` 用战斗逻辑生成触摸序列。加 `--hard` 会在标准路线后追加逆光路线。
3. `tour.cjs` 把上一步的序列送入模拟器，检查街区成绩、战斗场次、爆彩和内存峰值。截图和报告写入 `build/`。

## 素材与许可

普通构建直接使用 `res/`。仅在更换素材或增补文字时重新生成资源。

- `node tools/art.cjs` 使用 `aster-sim` 的 `pngjs`，从[《極彩夜行》的 27 张插画](../ChromaNightwalk/res/illus)和[战斗原图](art/cast.png)生成城市图集、战斗图集和图标。[战斗原图制作记录](art/PROMPT.md)列出各角色的排列顺序。
- 安装包中的 9 首配乐和 8 个音效来自[《極彩夜行》的音频资源](../ChromaNightwalk/res/audio)。
- `python tools/make_font.py` 扫描 `src/`，从[仓库中的 Fusion Pixel 12px 字体包](../PAL/port/font-sources)生成 `res/font.bin`。字体遵循 [SIL OFL 1.1](res/OFL.txt)。项目代码遵循[仓库的 GPL-3.0-or-later 许可](../LICENSE)。
