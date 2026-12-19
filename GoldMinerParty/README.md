# 黄金矿工 · 多人版

应用 ID 为 `aster.goldminer.party`。本工程从同级 `GoldMiner` 的 C 移植版复制代码，主菜单新增 **Multiplayer**，同时保留单人闯关和高分榜。构建从原工程读取素材。多人模式沿用旧版矿工、钩子、道具、音效和三个原有关卡布局 `L1_1`、`L2_1`、`L3_1`。

## 局域网开局

1. 电脑安装 Node.js 22 或更高版本，进入本目录，首次运行 `npm --prefix server ci` 安装依赖。仓库已附带三轮比赛的 [布局数据](server/layouts.json)，用商城版客户端联机无需在电脑上安装 Aster SDK。
2. 执行 `node server/index.cjs`。服务默认监听 TCP `17881`，终端会打印可填写的 IPv4 地址。
3. 设备与电脑连接同一局域网，在游戏主菜单点 **Multiplayer**。在 **Server** 一栏填电脑的局域网 IPv4 地址。同一台电脑上的两个模拟器可直接使用默认值 `127.0.0.1`。
4. 一名玩家点 **Create Room**，其他玩家点 **Join Room** 并输入四位房间码。两至四人到齐后，房主点 **Start Match**。

点矿区放钩，每轮 35 秒，共三轮。矿石被收到地面后计分，同一块矿石只能由一个玩家抓取。房主离开后由在线玩家接任。对局中低于两人会返回大厅。服务使用局域网 WebSocket，可通过 `MINEPARTY_HOST` 和 `MINEPARTY_PORT` 调整监听地址和端口。

0.1.1 将矿工和钩绳移回原版顶部平台。联机时把所有客户端与房间服务一起更新到本版。

## 构建和模拟器

下面的命令均从本目录执行。需要 Python 3.11+、Pillow、FFmpeg 和同级的 Aster SDK。可用 `ASTER_SDK` 指向 SDK 源码，`ASTER_WASI_SDK` 与 `ASTER_WAMRC` 可指定对应平台的工具链。

```sh
python tools/build.py --target xtensa
python tools/build.py --target riscv
```

已有同一版本的单人资源时，可在对应命令加 `--reuse-assets`，直接使用旧工程已生成的游戏资源、字体和音频。各设备安装目录是 `dist/xtensa` 与 `dist/riscv`。安装时将 `aster.goldminer.party.ast` 和同目录下的 `resources` 一起使用。固件需支持 ABI 4.1 及显示、触摸、文件系统、音频和 WebSocket。

在构建命令加 `--no-aot` 后，另生成自带资源的模拟器包。安装同级 `aster-sim` 的依赖后，分别在两个终端执行下列命令。

```sh
node ../../aster-sim/src/cli.js build/sim/standalone/xtensa/aster.goldminer.party.ast --resolution 320x240 --network
node ../../aster-sim/src/cli.js build/sim/standalone/riscv/aster.goldminer.party.ast --resolution 480x480 --network
```

## 验证

```sh
node --test tests/server.test.cjs
node tests/sim-flow.cjs
```

服务测试覆盖满员、房主权限、竞争抓取、断线、三轮比赛和再赛。模拟器测试使用真实 WebSocket，让 320×240 和 480×480 两端创建和加入同一个房间，验证单人入口、两端放钩得分、三轮结算及返回大厅。截图输出到 `artifacts/sim`。

代码与素材来源及许可证沿用 [GoldMiner 的声明](../GoldMiner/README.md#来源与许可) 和 [仓库许可证](../LICENSE)。
