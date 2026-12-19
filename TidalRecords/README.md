# 潮汐唱片社 · Tidal Records

小猫阿沫捡到一张只会说「早安」的唱片。你和它一起出海，找回风筝线上的口哨、咖啡馆的雨点和鲸的长音。每走过一座岛，唱片上便多一首歌。

[构建设备包和离线版](#设备和构建) · [生成模拟录像](tools/preview.cjs) · [原声与插画制作笔记](docs/制作笔记.md)

![封面](docs/cover460.png) ![游戏](docs/board460.png)

## 先玩一局

从源码开始时，先按[构建说明](#设备和构建)生成离线版。生成后只需要 `dist/Play.html` 一个文件。默认使用 WebAssembly，浏览器没有提供它或拒绝编译时，自动切到同一份游戏代码生成的 JavaScript 版。两种模式共享原有存档，不需要安装插件或修改安全设置。也可在文件地址末尾加 `#compat` 强制使用 JavaScript。

双击 `dist/Play.html`，用 Edge 或 Chrome 打开。点击「出发采音」，从第一排第二颗黄色海星滑到第四颗后松手。每经过一颗都会响一个音。也可以逐个点这三颗，再点一次最后一颗。第一关需要累计采集 20 个伙伴，屏幕上方显示还差多少。

- 横、竖、斜向都能连。沿原路退回一格可以撤销，少于三个松开不消耗步数。点空白处取消点选。
- 连到五个算一次「五连」。连到六个及以上会带走路径上下左右的伙伴。连起至少四个再回到起点可闭环，消除全盘同类。闭环优先于六连扩散。
- 风车岬的泡泡固定在格子上，消除里面或上下左右的伙伴就会破。雨巷的黑胶不能连，消除它下方的伙伴，让它落到底行即可收集。
- 「提示」免费标出一条路线，「洗牌」用一步。没有合法路线时自动重新发牌，唱片高度和剩余泡泡保留。
- 没有倒计时。目标步数内获得三颗海星，超出一至四步得两颗，再多也能通关并得一颗。最高成绩会保留。
- 右上角暂停，可进采音手册、单独开关主线音乐和音效、重开本关或回首页。每次有效操作后自动保存。键盘 Enter 可开始，Esc 返回或暂停。

## 不赶进度时

| 入口 | 可以做什么 |
| --- | --- |
| 绘本 | 回看六幅插画和十八段故事。点插图隐藏文字，再点恢复。翻页可以重玩，也可以接着未完的棋盘玩。 |
| 唱机 | 标题曲随时可听，每完成三关收录本岛主题曲。可以暂停、切歌，播完按顺序轮换。主动进入唱机时使用独立的试听状态，回到首页后恢复主线的开关偏好。 |
| 唱机 → 边听边玩 | 无目标、无计步、可切歌。返回唱机即结束本轮，不写入主线存档。 |
| 唱机 → 我的编曲 | 五行分别对应由低到高的 C、D、E、G、A，低音在下。八列各选一个音，再点取消。支持 72、96、120 BPM，每列是一个八分音符。循环播放时也能改音。保存最近一段和速度。 |

![全收集绘本](docs/collection.png) ![八拍小调](docs/loop.png)

## 设备和构建

支持 FAKE POD NANO PRO 460×460 与鱼鹰 P4C5 ST7102 480×480。布局使用 460 像素核心区域，在 480 屏四周各延伸 10 像素。只处理首个按下的触点，忽略其他并发触点。游戏全程离线，无麦克风、网络、蓝牙和共享音乐目录权限。

### 设备包

在 `TidalRecords` 目录使用带 RV32 AOT 编译器的 Aster SDK。游戏需要的插画、音乐和 Noto Sans SC 字形子集都已放在 [res](res)，字体附 [SIL OFL 1.1 许可](res/OFL.txt)。普通构建无需生成素材或安装模拟器。

```powershell
aster build . --target riscv --aot
aster verify dist/riscv/aster.tidalrecords.ast --target riscv
```

也可在 PowerShell 运行 `.\build.ps1 -DeviceOnly` 完成上述两步。[脚本](build.ps1) 优先使用 `ASTER_SDK` 指向的 SDK 目录，未设置时依次查找与 `aster-apps` 并列的 `aster-sdk` 和 PATH 中的 `aster`。使用源码版 SDK 时需要 Python，已设置的 `ASTER_WASI_SDK` 和 `ASTER_WAMRC` 优先于源码目录中的 Windows 下载缓存。

生成的 `dist/riscv/aster.tidalrecords.ast` 包含 WASM 和 RV32 AOT。应用 ID 为 `aster.tidalrecords`，1.0.0 测试包使用 SDK ABI 4.7，清单最低版本 4.5，需要 display、touch、filesystem、audio-out 和 audio-effects。资源随包安装，SDK 会提示超过 256 KiB 的大资源。游戏按页读取插画，音轨通过文件接口播放。

### 模拟器和离线版

将 `aster-sim` 与 `aster-apps` 并列放置，使用 Node.js 22 或更高版本在 `aster-sim` 中运行 `npm ci`。设备包生成后，双击 [sim.cmd](sim.cmd) 启动 460×460 模拟器。若出现「启用声音」，先点一下再操作画面。离线页、模拟器和真机各自保存进度。

要额外生成 `dist/Play.html`，在 `TidalRecords` 中安装 Binaryen，再运行打包命令。[浏览器打包脚本](tools/browser.cjs) 从同一份 AST 提取 WASM，并用 wasm2js 生成 JavaScript 备用程序。已有 Binaryen 123 时也可将 `WASM2JS` 指向该 npm 包的 `bin/wasm2js`，跳过安装。

```powershell
npm install --prefix . --no-save --package-lock=false binaryen@123.0.0
node tools/browser.cjs
```

准备好这些依赖后，运行 `.\build.ps1` 可一次生成设备包和离线页。所有 `dist/` 产物均在本地生成。

### 测试与录像

测试会更新 `docs/` 中的回放报告和截图。先执行 `tour.cjs` 生成完整回放，再进行离线回放测试。Edge 测试另需能由 Node 解析的 `playwright-core` 和本机 Edge。录像脚本使用 FFmpeg，输出 `dist/TidalRecords.mp4`。通过[制作笔记](docs/制作笔记.md#如何重制)中的 `python tools/score.py --album` 可生成含九首 FLAC 和两张插画的 `dist/TidalRecords-OST.zip`。

```powershell
node tests/sim.cjs
node tests/casual.cjs
node tests/tour.cjs
node tests/browser.cjs
node tests/browser.cjs --tour
node tests/browser.cjs --tour --compat
node tests/edge.cjs
node tools/preview.cjs
```

## 已验证的范围

- [460 回放](docs/report460.json) 和 [480 回放](docs/report480.json) 各 1,671 帧。独立选路程序只读模拟器存档，发送 576 个单点触摸事件，走完 18 关。每轮均检查 9 个音频文件、630 次短音效调用和 2 MiB 模拟器线性内存峰值。自动选路的用步数不代表真人难度。
- [交互回归](tests/sim.cjs) 检查稀疏拖动、撤销、点选、暂停、编曲、重启和一个损坏存档的恢复。两个槽按序号交替写入，校验不通过时回退到上一份。
- [休闲模式回归](tests/casual.cjs) 检查首个触点捕获、自由模式不改主线、试听后保留偏好、超步通关和重玩后提高评级。
- [离线回归](tests/browser.cjs) 在 Node 内存 DOM 和模拟 Web Audio 环境运行实际 HTML，检查界面输出、单指互斥、音轨控制、存储和失焦恢复。先运行 tour.cjs 生成触控回放，再用两种引擎回放相同的 576 个触摸事件，均获得 54 颗海星，存档 SHA-256 一致。
- [真实浏览器验证](tests/edge.cjs) 在独立的 Edge 临时配置中分别测试默认启动、禁用 JIT、模拟 WebAssembly 编译被拒绝和手动启用兼容模式。四种模式均通过首页绘制、Web Audio 播放、触摸进入、拖动消除和重载存档检查。浏览器首次点击后才发声。
- [录像](tools/preview.cjs) 画面取自 460 方屏的正式包模拟，音轨按模拟器发出的开始、停止、变调和增益事件离线混合。

## 2026-12-12 · FAKE POD NANO PRO 真机

测试设备上报 `board=fakepod-s31`、RISC-V、ABI 4.7，SD 已挂载。串口直传多次返回 ERR -110，改用设备的 USB 读卡器模式将 12,067,756 字节的包写入 `aster/install/s31-tidalrecords-1.0.0.ast`，回读 SHA-256 与本地一致。安全弹出并恢复串口后，17 个资源成功写入，版本 1.0.0，原生 AOT 加载完成，MP3 输出为 32 kHz 双声道，应用状态为 1。

本次用来验证首次安装的[脚本](tools/s31.py)依赖相邻的源码版 SDK 和事先生成的 `build/device/s31-usb-copy.json`。脚本核对复制记录中的 `Verified`、`Target` 和 `SHA256` 字段，并确认设备板型和空闲状态。复制记录仅留本地，日常构建不需要此脚本。

运行时出现内存上限覆盖警告，未阻止本次启动。固件拒绝截图和统计命令，未能远程核实屏幕内容、实际听感、帧率或触控手感。
