# 黄金矿工 · 多人版 0.2.6

一台机可以对战电脑，也可以两人分坐左右。多台设备能在同一局域网里开 2–4 人派对。游戏沿用本仓库 [GoldMiner](../GoldMiner) 的矿工、钩子、矿区、商人、音效和经典单人流程，派对规则在本工程独立实现。应用 ID 是 `aster.goldminer.party`，使用 Aster ABI 5.0。

## 在设备上安装

设备直连需要 0.2.5 或更新的版本。建议两台都使用 0.2.6，尤其要更新房主设备，发送频率由房主决定。用原应用 ID 更新即可沿用战绩和设置。0.2.4 的联机模式需要电脑运行房间服务。在 ABI 5 应用商城刷新目录后更新两台设备，也可以使用下方的[完整串口安装包](#开发与安装)。

| 设备 | 画面 | CPU 目标 | 资源 |
| --- | --- | --- | --- |
| P4C5，ST7102 | 480×480 | `riscv` | 17 项，共 6,199,996 字节 |
| 立创实战派 ESP32-S3 | 320×240 横屏 | `xtensa` | 16 项，共 3,574,318 字节 |

应用需要 `fs` 保存进度，联机需要 `net`。请在系统设置中连接 Wi-Fi。P4C5 的 5.0.0 和 5.0.1 发行镜像存在 UDP 接收问题，直连需要包含 [ESP-IDF UDP 适配修复](https://github.com/hello-myj/aster-firmware/blob/main/systems/espidf/components/aster_transport/port.c)的固件。立创 S3 使用 Zephyr 的 UDP 实现，无需这项固件改动。

## 在 Windows 上玩

桌面调试需要 Node.js 22 或更新版本。将 `ASTER_SIM_ROOT` 设为[支持 ABI 5 的模拟器源码](https://github.com/hello-myj/aster-sim)的根目录，并按其说明准备依赖和桌面核心。可执行 `aster sim --help` 验证配置。如果使用 ABI 5 便携版，将 `ASTER_SIM_HOME` 指向含 `aster-sim.exe` 的文件夹。

**试玩包**解压后双击 [Play.cmd](Play.cmd)。从源码目录启动时先按下文构建两个目标，并用 `npm --prefix server ci` 安装房间服务依赖。

| 菜单 | 用途 |
| --- | --- |
| 1 | 打开鱼鹰光电 P4C5 模拟器，直接进入游戏 |
| 2 | 启动本机房间服务，同时打开 P4C5 和立创 S3 两个模拟器 |
| 3 | 打开立创 S3 模拟器，横屏运行 |
| 4 | 为同一局域网内的真机或电脑开启房间服务 |

**双开**时可直接使用设备直连。测试原来的 WebSocket 模式时，两端选「局域网联机 → 电脑服务」，地址都用 `127.0.0.1`。一端创建房间，另一端输入四位房间号。客人点「我准备好啦」，房主点「开始比赛」。两台模拟器关闭后，本机服务退出。双开模式只监听本机，虚拟卡分别保存在 `%LOCALAPPDATA%\Aster\GoldMinerParty\P1` 和 `P2`。

## 控制

- **瞄准**　等抓钩转到想要的方向，按下矿区即可放钩。伸出途中再点可以空钩折返。
- **截矿**　勾住货物后立即回拉。看到对手货物上的红角标，注意自己的钩爪。钩爪变红时点矿区，爪尖进入货物的拦截范围就能截走。只碰绳子不算，对手加速、爆破或另一人抢先都可能改变结果。
- **保护与计分**　截获后接手原货物、福袋内容和悬赏，直接回拉并有 0.32 秒保护。原持有者空钩返回。井口附近、同队和合作模式均不能抢。仅最终送达者计分。
- **发力**　钩到货物后，白线进黄色区时再点一次，收绳加快，货物加价 25%。一钩只有一次发力机会。
- **爆破**　勾到重物后点外侧的红色炸药，丢掉负重。爆炸范围内的矿物按基础价值的一半回收，能连锁引爆 TNT。每轮默认一支。
- **连击**　六秒内连续收到有价值的货物，每级加 10%，最多五连击。最后八秒加快收绳。铃响前已勾住的货物会收完再结算。
- **同屏**　P1 点左半边，P2 点右半边。矿石可以跨区抢。多点触屏支持同时按下，鼠标可轮流点两边。支持派发按键的主机上，P1 用 A 和 Q，P2 用 L 和 O，分别操作抓钩和炸药。单人也可用空格和上方向键。
- **菜单**　点计时器可切换音乐、音效，继续或退出。本地局会暂停，联机局继续计时。

## 规则与装备

房主点赛制、轮数、时长、电脑难度切换设置。场次有 1、3、5 轮，每轮有 25、35、55 秒。电脑分休闲、普通、高手三档。点空位添加电脑，再点可移除。房间满员但有电脑时，真人加入会替换电脑。点自己的矿工可以选择首轮装备。

| 赛制 | 目标 |
| --- | --- |
| 夺金赛 | 累计收入最高者夺冠，同分共享名次 |
| 合力运金 | 目标随人数、轮次和时长变化，超过半数轮达标就全队获胜 |
| 双队对抗 | 两人一队，共四席，按青色和红色合计收入，房主可以切换队友 |
| 悬赏争夺 | 皇冠标记每七秒转移，抢到并收回标记矿物额外获得 500。收入最高者胜 |

矿区从 30 张图中按难度分段抽取，可左右镜像，一场中不重复。四人局会补充矿物。带钻地鼠会移动，福袋里有不同价值和重量的货物。

每轮之间有 11 秒装备铺。任选一件，免费使用一轮。同屏模式分上下两行选择。没有选择时默认大力水。

| 装备 | 效果 |
| --- | --- |
| 大力水 | 收绳速度提高 55% |
| 石头书 | 石头按六倍计价，也能延续连击 |
| 宝石蜡 | 钻石多赚 400，福袋至少值 500 |
| 爆破包 | 每轮共三支炸药 |

「战绩」记录本机玩家的完赛数、胜场、收获件数、最高连击和最高总分。同屏只记录一号矿工。派对进度和偏好交替写入 `/data/party0.bin`、`/data/party1.bin`，经典单人高分仍用 `/data/savedata.bin`。

## 局域网联机

### 设备直连

1. 两台设备连入同一个可信的私有局域网，确保 IPv4 地址前三段相同，路由器允许设备互访。
2. 房主点「局域网联机 → 设备直连 → 创建房间」，保持在准备大厅。屏幕上方显示八位房间号。
3. 其他玩家点「局域网联机 → 设备直连 → 加入房间」，依次输入全部八位数字，包括开头的零。中间的空格只用于分组。
4. 客人点「我准备好啦」，房主点「开始比赛」。修改赛制后，其他玩家需要重新准备。

房主设备负责对局，不需要电脑或外部服务。八位号由房主局域网地址的最后一段和系统分配的 UDP 端口组成，用于定位设备。仅在可信网络使用。更换网络、重新建房后，请使用新号码。访客网络、热点的客户端隔离会阻止直连。

短时丢包时，客户端会重试并核对操作序号。大厅空位可以重新认领。比赛中客人暂时掉线时，由游戏内的电脑矿工接手。保留原连接的客户端会在 20 秒内尝试恢复。房主退出会解散直连房间，其他设备需要重新建房。

### 电脑服务

保留四位房间号的 WebSocket 联机模式。两端都选择「电脑服务」，真机输入运行服务的电脑地址。`127.0.0.1` 仅用于服务与模拟器同在一台电脑的情况。

下载[房间服务 0.2.4](https://aster-releases.obs.cn-south-1.myhuaweicloud.com/releases/obs-abi5-20261227-party/aster-goldminer-party-room-0.2.4.zip)，安装带 npm 的 Node.js 22 或更新版本。在解压目录或本工程目录执行以下命令。已有完整试玩包时也可使用 Windows 菜单 4。

```sh
npm --prefix server ci
node server/index.cjs
```

所有设备连同一个网络，游戏内填写电脑显示的局域网 IPv4 地址。默认 TCP 端口为 17881，其他端口可写成 `192.168.1.10:18000`。服务支持环境变量 `MINEPARTY_HOST` 和 `MINEPARTY_PORT`。只在可信局域网内使用，四位房间号用于找房。

电脑服务沿用协议 v5，兼容服务端 0.2.4。修改规则后，其他玩家需要重新准备。比赛中断线时电脑接手，原客户端会自动尝试恢复，服务保留座位凭据 25 秒。房主掉线会由其他在线玩家接任。结算后房主可选择返回准备厅或立即再赛。

## 开发与安装

需要 Python 3.11+、Pillow、[Aster SDK 5.0.x](https://github.com/hello-myj/aster-sdk/releases)、WASI SDK 与对应的 Aster wamrc。原始美术和关卡读取同级 `GoldMiner/vendor`，中文字库读取 `PAL/port/font-sources`。Windows 优先使用 PATH 中的 FFmpeg 或配套模拟器内的 FFmpeg。两首 [Suno 配乐](assets/music/README.md) 已转码，构建无需访问音乐服务。

将 `ASTER_SDK` 设为 SDK 根目录。从源码构建且工具链放在其它位置时，还可指定 `ASTER_WASI_SDK` 和各 CPU 的 `ASTER_WAMRC`。从本项目目录运行下列命令。已有原版对应架构的资源时，构建命令可以追加 `--reuse-assets`。

```powershell
$env:ASTER_WAMRC = $env:ASTER_WAMRC_RISCV
python tools/build.py --target riscv --bundle
$env:ASTER_WAMRC = $env:ASTER_WAMRC_XTENSA
python tools/build.py --target xtensa --bundle
```

| 目标 | 安装目录 | 画面 |
| --- | --- | --- |
| 鱼鹰光电 P4C5 | `dist/riscv` | 480×480，中央矿区保持 4∶3，上下为局况和操作区 |
| 立创 ESP32-S3 | `dist/xtensa` | 320×240 横屏，原生像素显示 |

`--bundle` 额外生成含全部素材的单文件 AOT 安装包。按设备选择以下一条命令，将 `PORT` 换成核实过的串口。

```sh
aster deploy dist/bundle/riscv/aster.goldminer.party.ast --hardware osptek-p4 --port PORT --reuse-assets
aster deploy dist/bundle/xtensa/aster.goldminer.party.ast --hardware lckfb-s3 --port PORT
```

分离包使用同一目标目录内的 `aster.goldminer.party.ast` 和完整 `resources`，不能单独把程序包用于串口安装。程序包含设备 AOT 和桌面模拟器可执行的 WASM。模拟器运行 WASM 路径。附加 `--no-aot` 构建的单文件模拟器包在 `build/sim/standalone/<target>`，不可用于商城发布。

离线对局与服务端共用 [src/party.c](src/party.c)。Node.js 为每房间载入一个独立的 [server/party.wasm](server/party.wasm)，每房间 64 KiB，无系统导入。修改核心、导出或关卡后运行 `python tools/build_server.py`。随源码附带模块，玩家开房无需安装编译器。

从 APPS 根目录运行 `python tools/build-store-variants.py GoldMinerParty --sdk ../aster-sdk` 会复用同级 GoldMiner 的已生成资源。商城输出位于 `dist/market/<target>`，包含程序和外置资源。构建时请固定 WASI 工具链及可选的 Binaryen 优化器。已有发布版本不得替换成不同摘要的内容。

## 素材与许可

经典游戏来源见 [GoldMiner 的许可与上游说明](../GoldMiner/README.md#来源与许可)。移植代码使用 [GPL-3.0-or-later](../LICENSE)。中文字体的 [Fusion Pixel 许可](assets/fonts/OFL.txt) 和 [Aster 18px 字体声明](assets/fonts/ASTER-UI-NOTICE.txt) 随对应资源分发。代码许可不覆盖音乐和原始美术。

## 测试

```sh
python tools/build_server.py --check
node --test tests/server.test.cjs tests/clock.test.cjs
python tools/build.py --target riscv --no-aot
python tools/build.py --target xtensa --no-aot
node tests/sim-local.cjs
node tests/sim-flow.cjs
node tests/sim-direct.cjs
```

用 `ASTER_SIM_ROOT` 指向 ABI 5 模拟器源码根目录，或用 `ASTER_SIM_HOME` 指向兼容便携版。需有该模拟器的 Node 依赖。设置 `PARTY_TEST_NATIVE=1` 让测试读取 `dist` 的双载荷包和独立资源。联机测试会启动四个独立 Aster 主机进程，分别使用本机随机端口验证 UDP 直连和 WebSocket 电脑服务。截图写到 `artifacts/sim`。

生成关卡头文件后可在带 C 编译器的环境运行物理、计分和全图检查。

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iport -Isrc tests/physics.c -lm -o build/physics
./build/physics
```

## 0.2.6 直连流畅度

- 设备直连模式中，房主每次推进对局后发送最新状态，落后多步时只发送一次，避免连续排队。物理模拟仍为每秒 25 步。三名客人共享两个发送槽位时轮流发送。
- 客人按实际绘制间隔平滑显示矿钩，瞄准和输入沿用同一显示时间。房主直接使用最新位置。电脑服务保留原有的协议和显示方式。
- 客人对局时约每 4 秒输出一次 `MineParty SYNC`。用 `ms / updates` 计算采用新状态的平均间隔，`max_gap` 是该窗口的最大间隔。若 `inputs` 非零，`confirm_ms / inputs` 是成功操作从入队到收到房主确认的平均耗时，包含游戏调度时间。
- 立创 S3 做房主、P4C5 做 P2 的模拟回归，分别按 73 和 71 毫秒触发一帧。相同的 40 个房主帧内，P2 收到的新状态从 20 次增加到 40 次。测试使用本机 UDP 回环，实机表现另受绘制速度和无线环境影响。

实机使用立创 S3 建房，P4C5 以 P2 身份加入。两台设备均已安装 0.2.6，实测完成房间号加入、准备、开赛、抓矿和回合间选装备。商城程序与实测完整包中的 WASM、AOT 及各项资源逐一核对。

## 0.2.5 验证

P4C5 和立创 S3 均用包含资源的 0.2.5 AOT 安装包升级。立创 S3 保留原固件，实测可独立创建八位号房间。P4C5 使用含 UDP 接收修复的 5.0.1-udp 系统分区，实测建房并显示两名玩家。联机期间没有运行电脑房间服务。

直连回归在独立模拟器进程中使用真实 UDP 回环套接字，覆盖两种板型互换房主、完整双人赛程、四人入房开赛、重复加入、短时断线恢复、房主解散、端口回收和再次建房。原 WebSocket 模式及本地玩法分别测试。

## 0.2.4 历史记录

两块开发板均已使用 AOT 启动。立创 S3 实测同屏双人触控、两侧得分、回合切换和退出。主机测试包含 30 张地图上的 360 场对局，以及两个板型的 WASM 客户端通过本地 WebSocket 实测断线重连、四人入房及房主移交。四人联机测试使用独立模拟器进程。
