# Aster APPS

当前工程面向 ABI 5.0。先看[应用版本与构建目标](docs/app-index.zh-CN.md)，再查[正式上架清单](https://github.com/hello-myj/aster-releases/blob/main/publication-abi5.json)。仓库还包含本地应用、移植研究与测试工程。

[SDK 5.0.3](https://github.com/hello-myj/aster-sdk/releases/tag/sdk-v5.0.3) · [开发 Skill](https://github.com/hello-myj/aster-sdk/blob/sdk-v5.0.3/.agents/skills/aster-app-development/SKILL.md) · [正式固件和空卡资源](https://github.com/hello-myj/aster-firmware/releases/tag/firmware-v5.0.1) · [桌面模拟器源码](https://github.com/hello-myj/aster-sim) · [ABI 5 商城](https://aster-releases.obs.cn-south-1.myhuaweicloud.com/aster-source-v5.json)

## 应用与支持设备

- [文件](Files/README.md) 浏览共享 SD 目录，通过文件关联选择已安装的应用。
- [相机预览](Camera/README.md) 在支持连续采集的设备上按需预览画面，暂停即关闭相机，不写入存储。
- [视频](Video/README.md) 播放 H.264 Baseline 裸流和可选的同名 16 kHz 单声道 PCM 音轨。
- [便笺](Notes/README.md) 在用户确认后保存消息，支持向[可安装键盘](Keyboard/README.md)请求英文、数字、符号和小型拼音词表输入。

- [NES](NES/README.md) 在 P4C5 上运行自有 iNES Mapper 0 卡带。内置 ORBIT 原创程序，支持触屏按键、实时音效与固定帧基准。
- [小智 AI](XiaoZhi/README.md) 在 P4C5 上本地编解码 Opus，按用户操作连接已配置的 WSS 服务。未配置时可以离线自检。

- [Aster 阅读](NovelReader/README.md) 可在鱼鹰 P4C5 与 FAKE POD NANO PRO 的方屏上使用。
- [極彩夜行·重击](ChromaImpact/README.md) 在鱼鹰 P4C5 上提供街区战斗与伙伴招募。
- [黄金矿工多人版](GoldMinerParty/README.md) 支持鱼鹰 P4C5 和立创 S3。电脑对战和同屏双人可以离线游玩。自 0.2.5 起，两至四台设备可用八位房间号在同一局域网直接联机。建议房主和客人都升级到 0.2.6，改善矿钩移动和操作响应。原四位号电脑服务模式仍可用。
- [弯道邮差](PostalDrift/README.md) 在鱼鹰 P4C5 上驾驶邮车送信，支持漂移、驾驶舱视角和最佳路线回放。程序与 34 份资源由商城一起安装。

- [潮汐唱片社](TidalRecords/README.md) 支持 FAKE POD NANO PRO、鱼鹰 P4C5 和 Aster 模拟器。和小猫阿沫一起连线采音，收集六座岛的唱片，编一段八拍小调。
- [3D 基准测试](GraphicsBench/README.md) 使用可选图形加速，分别报告光栅绘制和实际场景帧率。可在同一设备上切换加速与软件路径。
- [自由毁灭 · Freedoom](Freedoom/README.md) 用 DoomGeneric 在鱼鹰 P4C5 上动态加载完整 Phase 1 单人战役，包含四章共 36 关，支持简体中文、触屏和 SD 卡存档。
- [录音机](VoiceRecorder/README.md) 使用连续麦克风接口，将 WAV 写入 SD 卡并支持回听。

商城按设备上报的板型、AOT 架构、ABI、能力和屏幕筛选版本。鱼鹰光电 P4C5 与 FAKE POD NANO PRO 同为 RISC-V，商城仍使用各自的板型 ID。

- [Aster 音乐](HiFiPlayer/README.md) 支持鱼鹰光电 P4C5 和 FAKE POD NANO PRO 的方屏、本地音乐和三种全屏动态歌词。鱼鹰在歌词页双击切换，FAKE POD 支持摇一摇和蓝牙音频。需要固件 ABI 5.0 和 `media-player` 服务。
- [楚河·中国象棋](Xiangqi/README.md)、[黄金矿工](GoldMiner/README.md) 和 [仙剑奇侠传](PAL/README.md) 提供鱼鹰 P4C5 和立创 ESP32-S3 实战派两个架构的构建配置。
- [OutRun](OutRun/README.md) 和 [Pixel Wheels](PixelWheels/README.md) 同时支持这两块板。OutRun 在立创板可用倾斜转向，Pixel Wheels 使用屏幕按键。
- [OpenOMF](OpenOMF/README.md) 和 [OpenTyrian](OpenTyrian/README.md) 的实机构建面向鱼鹰 P4C5，分别针对方屏设计格斗和射击操作区。
- [TouchTest](TouchTest/README.md) 可在以上三款开发板查看设备上报的触点与轨迹。

## 构建、安装与分发

当前应用工程使用 Aster SDK 5.0.x，最低要求固件 ABI 5.0。应用通过 SDK 的系统、存储、硬件、图形、音视频、网络六个域调用固件服务。更换 ABI 主版本时，需要重新编译应用及引用 Aster 接口的静态库，并安装匹配的商城包。

板型、屏幕和硬件能力仍按应用独立检查。此处描述本地源码构建。已发布的商城目录和下文各项目的历史实机记录以当时的版本为准。更新应用清单后运行 `python tools/app_index.py --write` 刷新索引。历史快照 `OpenOMF/legacy/` 和 `OutRun/legacy-prototype/` 不参与本分支构建。

每个应用目录有独立的 `app.toml`；`store.toml` 记录上架变体、资源目录及适用设备。应用需要的素材转换工具和第三方资源在各工程 README 中说明。已安装 SDK 的开发者可从本仓库根目录执行：

```sh
aster build HiFiPlayer --target riscv --aot
aster verify HiFiPlayer/dist/riscv/aster.hifi.ast
aster deploy HiFiPlayer/dist/riscv/aster.hifi.ast --target riscv --port PORT --run
```

将 `PORT` 换成实际串口。播放器的歌词艺术字和试听资源包含在包内。带独立资源树的游戏需要将对应版本的程序与资源一起安装。游戏资源准备、构建和上架命令见 [商城应用构建](docs/market-apps.zh-CN.md)。

桌面简介取自 `[app].description`，图标取自 `[app].icon` 指向的 ASTI 文件。更新时重新打包，按原安装方式覆盖对应应用。独立资源树随包一起更新，固件保留应用数据和存档。

[AppStore](AppStore/README.md) 是设备端商城；[StoreServer](StoreServer/README.md) 提供本地目录和下载服务。从仓库根运行 `python -m StoreServer serve` 可启动本地服务。[StoreDemo](StoreDemo/README.md) 是带独立资源的安装测试工程。公网目录由 [发布配置](https://github.com/hello-myj/aster-releases/blob/main/publication-abi5.json) 选择应用。协议、断点续传及版本兼容规则见 [应用与资源分发](docs/app-store-plan.zh-CN.md)。

## 第三方来源

OutRun 原版源码和素材完整存放于 `OutRun/vendor/upstream`，按普通文件纳入本仓库，不使用子模块。上游为 ZgzInfinity/OutRun，基准提交 `6882721c99bc79365f815f68d389bf5078129e68`，许可证及原始说明保留在该目录。各项目和第三方内容按各自许可证使用。

## 开源许可证

本仓库自行编写的应用代码、移植代码、工具及文档，除另有声明外，采用 **GNU GPL v3.0 或更新版本（GPL-3.0-or-later）**，完整文本见 [LICENSE](LICENSE)。

该许可证允许使用、修改、商用和再分发；对外分发受 GPL 约束的程序或修改版时，需要按其条款提供对应源代码并保留版权及许可声明。

第三方代码与素材保留原许可证：Pixel Wheels 游戏代码为 GPL-3.0-or-later，部分工具代码为 Apache-2.0，图像和音频素材为 CC BY-SA 4.0；OutRun 继续遵循上游及各文件的许可声明。仓库根许可证不替换这些第三方条款。详细来源、署名和范围见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
