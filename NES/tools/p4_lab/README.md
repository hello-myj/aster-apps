# P4C5 同源 NES 对照实验

此目录只供本地性能验证。日常应用只需要 [NES 工程](../../README.md)，无需在固件里编入模拟器。三种模式使用相同的 `src/nes.c`、`src/demo.c` 和内置 ORBIT 程序。不要把实验固件或标记包放到分发渠道。

## 实测

鱼鹰 P4C5 v3.2，480×480，ESP-IDF 6.0。每种模式启动三次，轮换顺序，每次从复位开始跑 240 帧，手柄全零。每帧生成 400 个 24 kHz 单声道样本，直接提交 256×240 RGB565 区域。排除扬声器播放和 UI 操作，保留模拟音频的计算。三种模式都以 60 Hz 为目标，末帧像素 FNV-1a 必须等于 `e708183b`。

| 模式 | 240 帧核心耗时中位数 | 核心每帧 | 显示提交中位数 | 全程中位数 |
| --- | ---: | ---: | ---: | ---: |
| 原生 | 969 ms | 4.04 ms | 344 ms | 3988 ms |
| WASM AOT | 2157 ms | 8.99 ms | 477 ms | 3995 ms |
| 混合 | 1690 ms | 7.04 ms | 475 ms | 3993 ms |

结果接近 4 秒是因为三种模式均限帧。计时从首帧前至第 240 帧提交完成，最后一帧提交后的等待不计入，因此日志显示值可略高于 60。原生使用微秒计时再四舍五入，另外两种按每帧的毫秒时钟差累加。各列分别取中位数。末帧校验只能证明这个测试点一致，不能证明其他卡带兼容性。

- 原生模式由实验镜像在应用工作线程中直接运行编入固件的固定程序。对应的标记包在普通固件上会拒绝启动。
- AOT 模式执行完整的独立模拟器核心，只有系统与图形等公共功能经过宿主。使用同名应用 ID 的交互版与此测试包不能同时安装。
- 混合模式的 AOT 包保留调度、提交和校验。图形域内部测试调用执行原生核心，并把本帧像素和样本复制进来宾内存。拷贝计入核心耗时。仅在专用镜像中启动混合包时创建原生测试状态，不接收外部 ROM 或原生指针。

首版 AOT 核心用时中位数为 3356 ms，整轮 4092 ms。改进图块行处理及 CPU 执行路径后，核心用时减少约 36%。此工作负载下，优先使用能独立更新的 AOT 包。混合测试仍能减少约 1.95 ms/帧的计算与传输时间，但需要维护专门的宿主实现。

## 复现

在应用仓库根目录设置 `ASTER_SDK`、`ASTER_WASI_SDK` 和 `ASTER_WAMRC` 后执行。所有构建须使用同一版 NES 源码。

```sh
export ASTER_WORKSPACE="$PWD/build/nes"
python NES/tools/bench.py --sdk "$ASTER_SDK"
python NES/tools/p4_lab/build.py --sdk "$ASTER_SDK"
```

在已加载 ESP-IDF 6.0 的环境中，设置 `FW` 和 `APPS` 为当前固件、应用仓库的绝对目录。使用新建的独立输出目录。CMake 只对这个项目注入测试代码，普通构建不需要应用仓库。

```sh
board="$FW/boards/osptek_p4/idf"
lab="$APPS/NES/tools/p4_lab"
out="$FW/build/abi5-p4-lab"
idf.py -C "$board" -B "$out" -DSDKCONFIG="$out/sdkconfig" \
  -DSDKCONFIG_DEFAULTS="$board/sdkconfig.defaults;$board/sdkconfig.v3;$lab/sdkconfig.lab" \
  -DCMAKE_PROJECT_aster_osptek_p4_bringup_INCLUDE="$lab/attach.cmake" \
  -DPROJECT_VER=abi5-p4-lab build
```

核对板型、修订、USB 序列号、分区和原始镜像备份后按板级流程使用实验固件。测试前返回桌面。命令要求三个 ID 均未安装，会在每次运行后卸载本轮测试应用并校验清理上传包。输出目录必须不存在。可用 `--aot-only` 在普通 ABI 5 开发镜像上仅测试 AOT。

```sh
python NES/tools/p4_lab/run.py --sdk "$ASTER_SDK" --workspace "$ASTER_WORKSPACE" \
  --usb-serial "$ASTER_USB_SERIAL" --output build/nes/results-01 --runs 3
```

本轮核心 SHA-256 为 `3820f3c5db8cb0e3559229dcf265906d38061719bb7ebb71b2fd9ed3375d66c6`，自检程序源文件为 `c4e028d9ae6efd6ad5481242fbf09d056f80faf5b8e0ee4c21338bc8ce9900f6`。
