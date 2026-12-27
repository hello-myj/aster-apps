# 弯道邮差 1.1.1 构建与验收

[玩法和存档](../README.md) · [模拟器逐关数据](verification.json) · [商城配置](../store.toml) · [主题曲出处](theme.md)

![青岬港、隧道和天风岭](race.png)

## 运行环境

- 设备为鱼鹰 P4C5，P4 v3.x，ST7102 480×480，设备标识 `osptek-p4-st7102`。本版还支持 ABI 5 模拟器。请勿在其它 RISC-V 开发板上直接安装。
- 使用 [SDK 5.0.2](https://github.com/hello-myj/aster-sdk/releases/tag/sdk-v5.0.2) 和 [固件 5.0.0](https://github.com/hello-myj/aster-firmware/releases/tag/firmware-v5.0.0)。应用 ABI 目标为 5.0.0，最低 5.0，需要显示、触摸、文件系统、音频输出、音效和内存音效。应用权限只有 `fs`。
- 1.1.1 从 1.1.0 的游戏源码与成品资源重新编译，使用 ABI 5 的图形、媒体、存储、系统入口。保留应用 ID `aster.postaldrift` 和进度格式。

## 生成本地整包

将 `ASTER_SDK` 设为 SDK 解压目录，或在应用仓库旁准备 `aster-sdk` 源码及 RISC-V 工具链。在游戏目录执行以下命令。

```sh
python tools/package.py
aster verify dist/riscv/osptek-p4/aster.postaldrift.ast --target riscv
```

需使用串口安装时，先核对板型和端口，退出前台应用。将下列 `PORT` 替换成设备实际端口。大文件传输期间请保持连接。普通用户推荐直接通过 ABI 5 商城安装。

```sh
aster deploy dist/riscv/osptek-p4/aster.postaldrift.ast --target riscv --hardware osptek-p4 --port PORT --run
```

## 生成商城变体

从应用仓库根目录运行。若 SDK 位于别处，替换命令中的路径。

```sh
python tools/build-store-variants.py PostalDrift --sdk ../aster-sdk
python common/tests/check_p4_packages.py --packages PostalDrift/dist/market/riscv PostalDrift
```

程序文件位于 `dist/market/riscv/aster.postaldrift.ast`，外置素材位于同一目录下的 `resources/res/`。程序内置图标。商城分 5 页交付 35 个文件，安装后由游戏通过 `/assets/res/` 读取。请勿单独安装商城小包。

| 正式构建 | 字节 | SHA256 |
| --- | ---: | --- |
| 商城程序 | 808,508 | `40851f5e9222cc1a5b4d11a17b114972ed59e99b335de9cffefe247dd5a4da35` |
| 本地整包 | 26,530,924 | `78f5625db4f748fe4dc76005e92e78eebb8094d61c78dd9a0a00b33822224a1e` |

两包包含相同的 WASM（250,618 字节）、RV32 AOT（550,200 字节）和图标。34 份资源合计 25,721,478 字节。商城实际下载 26,529,986 字节。构建使用 WASI SDK 24 与 Aster 的可中断 RV32 AOT 后端。编译器和 Binaryen 版本会影响输出摘要，表中记录本次实测版本。

## 实机验收

2026 年 12 月 27 日在固件 5.0.0 的 P4C5 上核对已装 1.1.1 的安装回执、程序和全部 34 项资源。真机启动并显示标题页，试玩者确认转向、漂移和声音正常。在连续三轮 AOT 启动与退出检查中，运行时就绪耗时分别为 547、546、562 毫秒，退出码均为 0，含一轮暂停与恢复。均返回原桌面，未记录看门狗复位、运行时异常或显示提交错误。

本轮串口没有取得有效的驾驶场景 FPS 采样。渲染目标、显示面板刷新率和下列模拟器数据均不能当作实机驾驶帧率。真机使用已安装的相同构建，未清除存档重装。

## 模拟器与回归

请按 [aster-sim 的桌面说明](https://github.com/hello-myj/aster-sim/tree/main/desktop) 构建原生核心并安装 Python、PySide6 和 Node.js 依赖。可用 `ASTER_SIM_ROOT` 指向该源码，缺省使用与应用仓库同级的 `aster-sim`。Windows 的 `sim.cmd` 打开常规档，`sim-tour.cmd` 使用独立演示档。自动化回归使用临时状态或 `build/qa/`。

下列命令从游戏目录运行。需要 Node.js 22.15 或更新的受支持版本、Python 3.12、FFmpeg 以及 WASI Clang。用 `ASTER_WASI_SDK` 指向 WASI SDK 根目录，或者用 `CLANG` 指定编译器。Windows 也可使用 `test.ps1` 运行常规回归。

```sh
node tests/sim.cjs
node tests/tour.cjs --perfect --record
node tests/controls.cjs
node tests/update.cjs
node tests/occlusion.cjs
python tools/theme.py --check
node tests/personal.cjs
node tests/town.cjs --record
node tests/collect.cjs --record
node tests/relay.cjs
node tests/archive.cjs
```

- 36 个主线订单和 18 项挑战全部达成三星，合计 162 星。回放检查了 54 条最佳记录。验证包含 5 个独立触点、暂停恢复、镜头切换、存档迁移和写入故障处理。
- 通过 6 座小镇的邻里投递、环城收信与接力测试，检查 24 张图册内容、108 页故事、28 种涂装、7 种车技和 6 件纪念品。
- 使用桌面 Python 环境分别运行 `tests/desktop.py`、`tests/desktop.py --tour` 和 `tests/desktop.py --song`。运行 `tests/radio.py` 可检查 25 条音轨切换，`tests/song_run.py` 可核验约 210 秒的自然播放、歌词时间轴和临时文件释放。
- 在常规回归与三项桌面测试后，运行 `node tests/balance.cjs` 及 `node tests/report.cjs` 可生成当前模拟器的测量记录。`node tests/finale.cjs` 用七辆车验证终点对决。完整素材重制和演示录制另见 `test.ps1 -Full`，需要 Pillow、NumPy、SciPy 及相应音视频编码器。

## 制作与许可

[公路与目标](../src/routes.c)、[驾驶与碰撞](../src/race.c)、[道路投影](../src/highway.c)、[小镇](../src/town.c)、[剧情](../src/story.c)和[录像](../src/film.c)均在本项目内。20 张成品插画位于 [art](../art/)，由项目的图像生成工具制作。游戏采用七辆[体素赛车](motors.md)和六地[像素景物](scenery.md)。`tools/prints.cjs` 使用生成好的车辆和场景图集打包。常规构建直接使用随源码提供的成品资源。

压缩格式和桌面桥接沿用同仓库《極彩夜行·重击》的实现。字形为 Noto Sans SC 子集，附 [SIL OFL 1.1](../res/OFL.txt)。[配乐与音效](score.md)和[主题曲](theme.md)保留各自的来源与使用范围。代码遵照[仓库许可证](../../LICENSE)。
