# 自由毁灭 · Freedoom

鱼鹰 P4C5 的 Freedoom Phase 1 单人移植。通过 Aster SDK 生成 RISC-V AOT，从 SD 卡按需读取官方 IWAD。启动后显示标题画面。点「菜单」打开游戏菜单，在「开始游戏」选择章节和难度。原始关卡包包含 E1M1 至 E4M9 共 36 关。

左摇杆上下前进和后退，左右横移。轻推可以慢走，推深后逐渐加速，继续往外推可达到跑步速度。在画面右半横滑转身，按住「开火」横拖可以一边转身一边开火。「互动」用于开门和操作开关。

「地图」打开地图，地图中点「跟随」切换跟随，点「返回」回到游戏。「武器」短按切换到下一把已获得的武器，长按打开选枪栏。「菜单」打开菜单，摇杆选择，「确认」执行。游戏区以 320×200 RGB565 绘制，鱼鹰上等比放大为 480×300 并贴顶。

在关卡中通过「保存进度」选择六个槽位之一。空槽会自动生成当前地图和槽位名，再点「确认」保存。可从标题或游戏菜单选择「读取存档」。存档位于应用私有的 SD 数据目录。每个槽位交替写入两份文件，通过回读与校验后启用新档，读取时可以回退到上一份有效档。

0.1.10 默认显示简体中文，覆盖菜单、触屏按键、拾取提示、自动地图、36 个关卡名、结算和四章结局。标题画面、帮助图片和状态栏贴图沿用 WAD 原图。中文位图字形编进 APP，设备沿用原有 WAD、配乐和存档。

0.1.7 的触控测试覆盖快速点按、移动和开火同时转身、地图切换、选枪及暂停后释放按键。鱼鹰实机从 E1M1 启动并播放配乐，静止场景为 34.44 FPS。

0.1.8 将左摇杆改为按推杆幅度计算移动速度，轻推慢走，往外继续推可逐渐达到跑步速度。模拟器验证了速度曲线、左右对称、斜向限幅和放手后的移动清零。鱼鹰实机从 E1M1 启动并播放配乐，静止场景为 34.46 FPS。

## 构建和数据

`tools/build_engine.py` 构建固定提交的 DoomGeneric 源码。使用 ABI 4.7 以上的 Aster SDK，构建目标选择 `riscv`。

```sh
python tools/render_music.py --soundfont /path/to/TimGM6mb.sf2
python tools/build_engine.py
aster build . --target riscv --aot
```

将官方 Phase 1 的 `freedoom1.wad` 放在 SD 卡根目录，或应用私有的 `/aster/apps/aster.freedoom/data` 目录。测试所用为 0.13.0，SHA-256 `7323bcc168c5a45ff10749b339960e98314740a734c30d4b9f3337001f9e703d`。

输出安装包为 `dist/riscv/aster.freedoom.ast`。`render_music.py` 通过 FluidSynth 和 FFmpeg 转换官方 WAD 中的 41 首 MIDI。Windows 可使用 WSL 内的工具。把生成的 MP3 放在 SD 卡根目录的 `freedoom-music/`，以便现有安装器只加载程序包。

游戏音效按需从 WAD 读取，由 Aster 混音，最多同时播放四路。音乐使用 Aster 后台播放器，游戏内音乐音量支持静音和恢复。第四章沿用 DoomGeneric 的曲目映射。

0.1.5 的模拟器逐关检查覆盖 E1M1 至 E4M9。36 关均进入游戏状态、提交画面并请求背景音乐。该检查验证的是每关启动。

0.1.9 的模拟器测试覆盖触屏选章和难度、存档覆盖、重启读档、从游戏菜单正常退出、普通和秘密关卡过渡，以及四章结局。关卡过渡和结局使用原生游戏事件执行脚本验证。鱼鹰实机使用独立测试 APP 验证写入 SD 存档、退出后重新启动，以及恢复关卡和弹药。

0.1.6 已在鱼鹰 P4C5 从 `/sd/freedoom-music/d_e1m1.mp3` 播放配乐，开火期间成功提交枪声和其他场景音效。配乐播放、静止不操作时约 34.6 FPS。

`FREEDOOM_TITLE_READY` 表示标题初始化完成。`FREEDOOM_LEVEL_READY` 记录已提交首帧的关卡。`FREEDOOM_PERF` 在关卡运行期间记录成功提交帧数、实际经过时间、引擎更新及绘制耗时、显示提交耗时和游戏节拍。Aster 请求 35 Hz。

在鱼鹰 P4C5 上用 E1M1 起点比较三种构建。每轮去掉首个过渡窗口，汇总随后五个窗口。

- 0.1.2 全屏提交基线在 10.133 秒内提交了 215 帧，为 21.22 FPS。
- 0.1.3 调色板查表并直接写入画布，在 10.036 秒内提交了 275 帧，为 27.40 FPS。
- 0.1.4 在调色板优化上合并 3:2 放大，并只在操作区内容变化时提交底部区域。在 10.063 秒内提交了 350 帧，为 34.78 FPS。显示阶段平均从 0.1.3 的 13.36 ms 降到 2.31 ms。

默认构建沿用 0.1.4 引入的局部提交路径。模拟器记录的静止、移动、开火和菜单画面与基线逐像素匹配。

## 第三方来源

DoomGeneric 固定提交 `e257a09527062bfb986b6e5e0780839b6cbd5b71`，引擎源文件遵循 GPL 许可。 [DoomGeneric 源码](https://github.com/ozkl/doomgeneric/tree/e257a09527062bfb986b6e5e0780839b6cbd5b71)

Freedoom 的关卡、美术和音频按上游 BSD 许可证使用。 [Freedoom 0.13.0 官方发布](https://github.com/freedoom/freedoom/releases/tag/v0.13.0)

12 像素界面字形从同仓库固定版本的 Fusion Pixel 简体中文 BDF 提取，采用 SIL Open Font License 1.1。 [字体来源与许可](../PAL/port/font-sources/README.md)

本地测试用 TimGM6mb 音色库渲染原 MIDI，SoundFont 版权归 Tim Brechbill 和 David Bolton，采用 GPL-2.0。 [TimGM6mb 软件包](https://packages.debian.org/sid/timgm6mb-soundfont)
