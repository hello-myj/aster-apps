# 極彩夜行 · CHROMA NIGHTWALK

0.1.0 · 俯视角动作 Roguelite · 鱼鹰 P4C5（ESP32-P4）· 480×480 触控 · Aster SDK ABI 4.7

被抽走颜色的城市里，调色师用偷来的色料夺回夜晚。

## 第一场夜行

左手在战场左侧拖动控制移动，右手按住开火键射击。遇到色盾，点武器栏切到克制色。冲刺可以绕开弹幕，暂停菜单可以打开自动开火。清场后走进传送门，选择下一间房。

## 核心玩法

- **撞色**：青破洋红、洋红破黄、黄破青。用克制色命中带色盾的敌人会**破盾**，
  并造成 **3 倍伤害 + 硬直**。
- 一局由「城区 → 房间 → 奖励台座 → 出口传送门」组成，含战斗房、商店、事件房、
  Boss 房；通关后可进入无尽模式。
- 18 把武器（15 种行为）、40 枚芯片、24 种敌人、8 个 Boss（64 个攻击模式）、
  6 名角色、6 个城区、20 项永久强化。
- 存档为双槽 + CRC，自动轮换。

## 目录结构

```text
app.toml            应用清单（内存预算、资产清单、权限）
src/                游戏源码（C11，freestanding WASM/AOT）
  game.h            核心类型、撞色规则、调色板
  platform.h        平台抽象；两个后端实现它
  platform_aster.c  设备后端（Aster SDK）
  data/data_gen.*   由 data/*.json 生成的内容表
  compat/string.h   设备构建的精简 libc 垫片
host/host_main.c    桌面主机后端（无头、回放、PPM 截图）
data/               内容数据（JSON）
art/                美术：source/ai 为插画原件，gen/ 为程序化生成物
res/                随包安装的资产（音频、插画 PNG、图集包、字体、图标）
tools/              构建与资产管线脚本
docs/               初期设计文档
```

## 设备版构建

应用 ID 为 `aster.chromanightwalk`。资源全部随包安装，正常构建直接使用 `res/`。在项目目录使用支持 RISC-V AOT 的 Aster SDK 运行以下命令。

```sh
aster build . --target riscv --aot
aster verify dist/riscv/aster.chromanightwalk.ast --target riscv
```

Windows 可直接运行 `./tools/build_device.ps1`，Linux 可运行 `bash tools/build_device.sh`。脚本支持用 `ASTER_SDK` 指定 SDK 目录，默认查找与 `aster-apps` 并列的 `aster-sdk`，也支持 PATH 中的 `aster`。使用源码版 SDK 时，可通过 `ASTER_WASI_SDK` 指定 WASI SDK 根目录，`ASTER_WAMRC` 指定 Aster 版 RV32 编译器。Windows 可以使用原生工具链完成编译。

## 主机回放

主机后端需要 C11 编译器和 Bash。先用 Python、Pillow 和 NumPy 生成主机读取的 RGB565 插画，再运行巡检。最后一步把 12 张截图拼成 `build/host/tour/sheet.png`。

```sh
python3 tools/build_illustrations.py --host-only
bash tools/tour.sh
python3 tools/tour_sheet.py
```

也可以用 `bash tools/build_host.sh` 单独编译。运行 `./build/host/chroma --frames 40 --snapshot build/host/shot` 保存一帧 PPM。支持 `--scene`、`--district`、`--seed`、`--replay` 和 `--snap-every`，参数示例见[巡检脚本](tools/tour.sh)。

## 设备调试

在支持截图的固件上可用 `python tools/device_shot.py --port PORT --out build/device/shot.png`。串口脚本从源码版 SDK 导入工具，请把 `PORT` 换成目标设备的端口。

对于没有截图命令的固件，验证构建可用 `-DCN_VERIFY_AUTOPLAY=1` 开启自动游玩与帧转储。用 `python tools/device_log.py --port PORT --seconds 240 --out build/device/console.log` 记录日志，再用 `python tools/device_frame.py build/device/console.log --out build/device/frame` 还原 `CNDUMP` 帧。

## 资产管线

[原始插画](art/source/ai)和[提示词](art/source/ai_requests.json)保留在工程内。[设备插画](res/illus)还用于重建《極彩夜行·重击》和《極彩夜行·破色》的城市图集。修改这些 PNG 后请分别检查两款游戏的 `tools/art.cjs` 输出。

[美术设计](docs/DESIGN.md)记录初期方案和目标。下列命令分别更新对应的内容，日常打包可以跳过。

```powershell
python tools/compile_data.py        # data/*.json -> src/data/data_gen.{h,c}
python tools/make_font.py           # 扫描 src/ 与 data/ 用到的字符，烘焙 12px 点阵字体 -> res/font.bin
python tools/build_assets.py        # 程序化图集 -> res/packs/*.pak
python tools/build_illustrations.py # art/source/ai/*.png -> res/illus/*.png + 主机用 RGB565 转储
```

- **精灵 / 图标 / 地砖 / 物件**由 `tools/art/*.py` 程序化生成，透明键是 `RGB(0,0,0)`；
  美术本身不使用纯黑，最暗用 `INK = RGB(16,12,28)`。
  六名可操作角色的精灵在 `tools/art/characters.py`：48×48、统一左上打光的三段硬边
  赛璐璐阴影、每人不同的发型/服装/武器轮廓，`idle0` / `idle1`（上半身下移 1 像素）/
  `atk` 三帧，锚点固定 `(24, 44)`。
- **关键插画**（9 张背景（含标题）+ 6 张立绘 + 12 张 CG，共 27 张）由图像模型生成，
  离线量化到 48 色并缩到最终显示尺寸，存成 8 位调色板 PNG，
  运行时由固件 `aster_img_render` 解码进 APP 静态缓冲并缓存
  （一个 480×480 槽给背景与 CG，两个 240×320 槽给立绘）。
  插画里不允许出现 `RGB565 == 0x0000`，管线会把它改写成 INK。
- **小图**用 245,760 字节的按需 LRU 池（四个包全量常驻需 1.12 MB）。
- **音频**：9 首 BGM（MP3）+ 13 个合成音效（单声道 PCM16 WAV，单个 ≤ 64 KiB），
  设备同时最多 4 路音效。[配乐与音效说明](audio/README.md)包含合成和校验方法。
- **中文**使用自烘焙的 12px 点阵字体（Fusion Pixel，SIL OFL 1.1），
  [字体许可](res/OFL.txt)随包安装。脚本默认读取[仓库中的字体包](../PAL/port/font-sources)，也可用 `--zip` 指定 BDF 压缩包。

## 资产路径约定

`app.toml` 的 `assets` 条目是**相对工程根目录的源路径**，安装后运行时路径是
`/assets/<同一条目>`。本项目把所有资产源放在 `res/`，运行时前缀为 `/assets/res/`。
清单列出 55 个随包资源，包含字体许可。

## 内存预算

`initial_memory = 2,359,296`（36 页）、`max_memory = 3 MiB`（48 页）、
`heap = 786,432`。早期实测发行构建的 `__heap_base = 2,285,216`，距初始内存上限余
**74,080 字节**；初始内存加声明堆正好等于 `max_memory`。
**新增静态数组前请先重新链接确认 `__heap_base`**（wasm 导出了它）——余量已经很紧，
本项目的雾效压暗层就是因此才从 32 页提到 36 页的。

## 渲染性能要点

设备帧耗时由 PSRAM 带宽决定（SDK 头文件实测写入约 33 MB/s），所以全屏操作要
尽量少：

- 战斗场景的静态层（地砖 + 静态物件）预渲染进 `g_static`，每帧只做一次
  `memcpy`，实测 `draw` 中位数 13–15 ms。
- 菜单场景的背景插画在**解码时**就按场景需要的压暗量压暗一次
  （`cn_illus_bg_dim`），之后每帧只做一次纯拷贝。标题场景的 `draw` 因此从
  66.3 ms 降到 12.2 ms。同一张插画换压暗量会多解码一次，所以四个使用
  `CN_BG_HUB` 的场景统一用 12。
- `cn_gfx_darken` / `cn_gfx_blit_dim` 用一次乘移（`(x * 2115) >> 16`，`x = 通道值 * keep`）
  代替逐像素乘除；已穷举验证与 `通道值 * keep / 31` 在全部 2,097,152 种颜色/keep
  组合上 0 失配。
- **雾效（城区 4）不再整屏压暗**：原来每帧对约 75% 屏幕做一次读+写扫描，实测
  25 ms。现在 `cn_gfx_set_fog()` 记录可见窗，图元与精灵按自身位置判断是否在窗外
  并自行压暗：精灵（`blit_part` / `blit_flip` / `blit_scaled_part`）与加色矩形按
  目标行取雾带、逐像素判定，所以跨窗边的精灵不会被整块判亮或判暗；其余小图元与
  着色精灵仍按形状中心判定。窗形与旧的 `cn_ui_fog` 逐像素一致（12 组用例暴力
  比对 0 差异）。世界文字（伤害数字）改走 `cn_gfx_rect`，同样受雾影响。
- **雾效压暗层每房间预计算一次**：设备实测城区 4 的静态层拷贝原本占 26.5 ms，
  而同样字节数的纯 `memcpy` 只要 8.4 ms——差异不在字节数，而在于这台设备上手写
  循环的逐像素读写约 130 ns/像素，`memcpy` 只要约 18 ns/像素（换查表、换算术、
  2 像素还是 4 像素一批都只差 2–3 ms，见下方对照表）。所以房间生成时把压暗后的
  静态层算进第二个 480×480 缓冲区（`g_static_dim`），之后每帧按雾带从亮层或
  压暗层 `memcpy`，帧循环里不再变换任何静态层像素。实测 `static` 26.5 ms → 9.4 ms，
  城区 4 战斗 `draw` 36.6 ms → 18.8 ms。无雾城区不建压暗层，房间进入不付这个代价
  （有雾时每房间一次全屏压暗，主机实测 0.24–0.38 ms）。
- **面板单遍绘制**：`draw_panel` 原来叠三层整块矩形（阴影 / 描边 / 填充），
  现在逐行一次写完描边环与填充，阴影只画露出来的两条细带；
  `cn_ui_dim_around()` 只压暗面板以外的区域（面板两处圆角也会压暗）。
  结算场景去掉整屏清屏，只填卡片外框（卡片圆角先填底色，避免残留上一帧）。
  与旧实现逐像素比对：真实面板尺寸 0 差异。

## 早期验证记录

### 主机（无头后端）

- `tools/tour.sh` 12 格巡检总览 `build/host/tour/sheet.png`：标题、基地、整备、
  强化、图鉴、剧情、两个城区战斗、结算、结局；中文全部正常渲染。
- 自动游玩（`-DCN_VERIFY_AUTOPLAY=1`）在 16 / 33 / 50 ms 帧间隔下都击败 Boss
  走到结算；满槽芯片替换 5 次。
- 渲染优化前后逐像素回归：标题画面 SHA256 一致。

### 设备（鱼鹰 P4C5 / ESP32-P4，固件 firmware-v4.5.0-17，ABI 4.7）

- **AOT**：`runtime: AOT ready: /SD/aster/apps/aster.chromanightwalk/.v0/app.aot`，
  369,540 字节的 AOT 可以正常加载。
- **发行包启动**（`aster app install` + `aster app start`，日志见
  `build/device/console_release_final5.log`）：`AOT code: PSRAM bytes=282560`、
  `APP PSRAM: mode=on-demand initial=2359296 available=3145728 max_pages=48`、
  `art: pool 47440/245760 bytes`、`ready: font 12x12, pool 47440/245760`、
  `chromanightwalk ready 480x480`，之后每 5 秒一行 `fps`，标题画面稳定 29–30 fps。
  固件会打一条 `Cannot override max memory with value greater than module max
  memory`（清单的 `max_memory` 与模块声明一致，属既有告警，不影响运行）。
- **内存**（应用运行时 `mem-dump`）：内部 SRAM 空闲 272,123 字节、历史最小
  243,659；PSRAM 空闲 27,343,632 字节。`heap-trace` / `task-dump` / `cpu-dump`
  在这块固件上未启用。
- **帧率**（验证构建每 2 秒一行 `perf`，`aster_app_set_framerate(30)`；城区 1 与
  城区 4 用 `-DCN_VERIFY_SWITCH_MS=20000 -DCN_VERIFY_SWITCH_DISTRICT=4` 在同一次
  启动里先后测量）：

  | 场景 | `draw` 中位数 | 帧率中位数 | 日志 |
  | --- | --- | --- | --- |
  | 战斗（城区 1） | 16.1 ms | 27.4 fps | `console_verify10.log` |
  | 战斗（城区 4，含雾） | 18.8 ms | 27.9 fps | `console_verify10.log` |
  | 结算（result） | 24.0 ms | 28.8 fps | `console_verify10.log` |
  | 标题（title） | 12.2 ms | 发行包实测 29–30 fps | `console_release_final*.log` |

  验证构建带 `CN_PROFILE_PIXELS=2` 分桶计时，自身约 1.7 ms 开销；不带埋点时城区 1
  是 14.4 ms / 29.1 fps（`console_verify6.log`），城区 4 在压暗层预计算之前是
  36.3 ms / 23.2 fps。

- **分桶计时**（`CN_PROFILE_PIXELS=2`，每 60 帧一行 `prof`，单位 µs/帧）：
  城区 4 战斗里 `static` 26.5 ms → 9.4 ms，`hud` 4.0–6.8 ms，`entities` 0.6–2.4 ms，
  `hazards` 0.9–1.6 ms，`flash` 0–1.7 ms，`bullets` 0.1–0.5 ms。
  压暗层预计算之前，同一位置 `static` 是 28.2–29.5 ms（`console_verify7.log`）。
  这个宏只在验证构建里打开（`=1` 带逐图元计数，`=2` 只计时），发行构建里不编译
  任何埋点代码——已核对发行包内 `CN_PROFILE_PIXELS` / `prof` / `perf t=` /
  `verify_autoplay` / `CNDUMP` 出现次数均为 0。

- **压暗写法对照**（同一批城区 4 战斗帧，每 60 帧切换一种，`console_verify9.log`）：

  | 变体 | `static` 中位 |
  | --- | --- |
  | 查表，2 像素/32 位 | 26.5 ms |
  | 算术，2 像素/32 位 | 24.7 ms |
  | 查表，4 像素/批 | 24.9 ms |
  | 算术，4 像素/批 | 24.0 ms |
  | 完全不压暗（纯 `memcpy`，对照） | 8.4 ms |

  结论：瓶颈是「手写循环逐像素读写」本身，不是查表或事务宽度，因此最终方案是把
  压暗移出帧循环（见上）。

- **小图 LRU**：`small` 解码计数 0 → 42/50 之后不再增长，没有抖动。
- **插画**：`illus` 解码计数全程 1–5，只在场景切换时各解码一次。
- **设备画面**：通过验证构建的帧转储还原（`build/device/devframe4_0.png`），
  标题插画、中文标题与提示、战斗房间、角色、敌人、掉落、HUD 均与主机一致。
- **自动游玩**：在设备上推进到第 8 个房间（layer 0–7），覆盖战斗房、商店、
  事件房与 Boss 房。

### 已知限制

- 当时测试固件的 `aster ui` 命令族返回 `-1`，`aster.py screenshot` 不可用；设备画面只能
  靠验证构建的帧转储。
- 该轮测试没有使用触摸注入，真机只验到「能启动、能自动游玩、画面正确」，
  **手动操作手感没有在真机上验证**。
- 进入新房间或切换插画时会有一次性卡顿（静态层重建、插画解码约 0.6 秒；有雾城区
  还要多一次全屏压暗）。
- 战斗场景里最大的单项开销现在是 HUD（约 4.0–6.8 ms/帧，武器栏、圆形按钮与血条），
  两个城区都一样；静态层已降到 9 ms 左右。若以后要继续压帧耗时，从 HUD 入手。
- 线性内存余量只剩 74,080 字节（36 页初始内存），再加全屏尺寸的静态数组前必须先
  重新链接确认 `__heap_base`。
