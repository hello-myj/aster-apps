# NES

[原生、WASM AOT 和混合模式的 P4C5 同源实测](tools/p4_lab/README.md) · [本地卡带实机复测](../tools/cartridge-hil/README.md)

Aster P4C5 上的单人 NES 模拟器，应用 ID 为 `aster.nes`。界面使用 480 × 480 触摸屏，游戏画面以 256 × 240 原始分辨率显示。程序、像素图和内置 ORBIT 自检卡均由本工程生成，运行自检不需要外部 ROM。

## 操作

- 点击首页 **RUN TEST**。ORBIT 卡带会画出行星、山脉和移动飞船。方向键改变飞船位置，A 触发脉冲声，B 触发噪声。画面底部的 `A B S T U D L R` 分别显示 A、B、Select、Start、上、下、左、右。支持多点触摸和斜向输入。
- 把自己有权使用的 iNES 文件放到 SD 卡根目录的 `nes/` 文件夹，再点 **MY ROMS**。列表按目录顺序显示前 60 个非隐藏的 `.nes` 文件，每页 5 个。文件名区分大小写的原始字节会保留，扩展名不区分大小写。文件名上限为 119 字节，不递归进入子目录。
- 也可以在文件浏览器里点选共享 SD 文件夹中的 `.nes` 文件。系统按扩展名查找已安装的处理程序。NES 只读打开指定卡带，分块读取并重新校验卡带头。应用不分发外部游戏。
- 左上 **HOME** 返回首页并结束当前卡带。右上 **MUTE** 静音，**SOUND** 尝试打开声音。系统占用音频设备时仍可运行。首页 **EXIT** 退出。
- 支持原始键盘事件的环境可以用方向键、Z、X、空格、回车操作。Esc 返回首页，再按一次退出。

## 兼容范围

| 部件 | 当前能力和边界 |
| --- | --- |
| 卡带 | iNES 1.0 Mapper 0，PRG 16 或 32 KiB，CHR ROM 8 KiB 或 CHR RAM。支持 trainer、水平、垂直和四屏镜像。8 KiB PRG RAM 只保存在当前会话。文件最大 41,488 字节。其他 mapper、NES 2.0 和压缩包暂不支持。 |
| CPU | 151 条官方 6502 操作码，二进制 ADC/SBC，栈、中断、跨页周期和 OAM DMA。遇到未实现操作码时暂停卡带并记录 PC 和操作码。没有逐总线周期模拟读改写、副作用和中断竞争。 |
| PPU | 以 NTSC 的 262 条扫描线调度。支持背景属性、卷轴、精灵 8×8 和 8×16、翻转、优先级、首精灵碰撞与每行 8 个精灵限制。逐行合成，行内时序、彩色强调、精确溢出和奇偶帧差异尚未模拟。对光栅时序敏感的程序可能显示异常。 |
| APU | 两路脉冲、三角波、噪声，基本包络和长度计数。按扫描线近似时钟，线性混音，每帧 400 个 24 kHz 单声道 S16LE 样本。未实现 DMC、脉冲扫频和精确模拟滤波。 |
| 播放 | 目标每秒 60 帧，事件驱动，每次最多模拟一帧。PCM 短写时按顺序重试剩余样本，连续 30 次忙则关闭声音。暂停、退出和返回首页会关闭音频。 |

每帧照常运行 CPU、APU 和 262 条扫描线的时序。没有精灵参与的扫描线可复用上帧的背景像素，条件是卷轴、图块表、背景开关和左边裁切状态相同，且图块数据、名称表、属性表和背景颜色均未改变。凡有精灵参与都重新合成并判断碰撞、溢出。

按键变化时，只重绘变动的控件，并把游戏画面和全部按键合在一个矩形里提交。快捷面板关闭时可能恢复旧截图。即使系统没有发送恢复事件，下一次按键变化也会刷新所有按键的显示状态。

模拟核心在加载时复制卡带。播放期间，应用复用加载缓冲区保存未写入的 PCM 样本，最多暂存 3 帧，并受服务单次写入上限约束。正常写入直接读取核心输出。发生短写时先重试，剩余空间足够时继续模拟。没有空间时保留输入和音频顺序，不重复提交旧画面。持续过载仍可能导致降速或音频欠载。

## 构建

使用 ABI 5.0 SDK、已配置的 WASI SDK 和 RISC-V wamrc。在应用仓库根目录设置 `ASTER_SDK` 指向 SDK 根目录。以下示例为 PowerShell。

```powershell
$env:ASTER_WORKSPACE = Join-Path (Get-Location) 'build/nes'
python "$env:ASTER_SDK/tools/build.py" NES --target riscv --aot
python NES/tools/bench.py
```

交互版为 `build/nes/dist/riscv/aster.nes.ast`。它声明 `fs`、`sd` 以读取自有卡带，另声明 `pcm` 以输出实时声音，不写卡。图标已包含在工程中，可用 `python NES/tools/icon.py` 重新生成。

交互版和基准版的线性内存上限均为 1 MiB，其中初始内存 320 KiB、堆 640 KiB，另给可增长内存留出一页 64 KiB 的对齐空间。普通 RGB565 画布占用约 450 KiB 的堆空间。

独立基准版为 `build/nes/bench/dist/riscv/aster.nes.ast`，与交互版共用应用 ID，安装时会替换同 ID 的版本。它只要求显示能力。基准从复位起无输入运行 240 帧，逐帧生成 PCM 并提交 256 × 240 RGB565 画面，不打开音频设备。计时从初始化完成起到末帧提交后为止，不包含最终哈希计算。每 60 帧输出性能日志，末帧验证后自动退出。`core_ms` 是核心累计时间，`present_ms` 是显示提交累计时间，`elapsed_ms` 还包括帧事件间隔。通过条件为末帧 FNV-1a 哈希 `e708183b`。哈希按行顺序，每个 RGB565 像素先取低字节再取高字节。

## 离线验证

以下命令假定已按上节完成两次打包，且 C11 编译器和 Node.js 在 PATH 内。

```powershell
clang -std=c11 -O2 -Wall -Wextra -Werror NES/tests/core.c NES/src/demo.c -o build/nes/core.exe
./build/nes/core.exe
node NES/tests/wasm.cjs
```

- 主机测试检查头部与映射、操作码表、ADC/SBC 全输入组合、跨页、栈和中断、PPU 寄存器和图层、手柄、音频以及 ORBIT 画面。默认 240 帧，可传入自定义帧数。主机输出的 FPS 只覆盖模拟核心。
- WASM 测试在 Node.js 中实例化两份编译产物，用内存中的 ABI 服务检查绘制、按键、PCM 重试、只读目录、异常文件、暂停恢复和退出。它会对比按键局部刷新与整屏重绘的控制区，核对 ORBIT 前 240 帧的 96,000 个 PCM 样本，S16LE 字节序列的 FNV-1a 为 `80b45260`。它不模拟硬件时延。可选环境变量 `NES_CAPTURE=1` 会在构建目录输出 480 × 480 RGB565 原始画面。
- 独立集成时只编译 `src/nes.c` 和 `src/demo.c`，包含 `src/nes.h`。建议静态或堆分配 `nes_t`。用 `nes_demo(rom)` 生成 `NES_DEMO_SIZE` 字节的自检卡，或传入自备数据。调用 `nes_load(&machine, rom, bytes)` 后可释放输入缓冲，每次 `nes_frame(&machine, buttons)` 成功后读取 `machine.pixels` 和 `machine.samples`。输出缓冲由核心复用，请勿就地修改。

## 用本地卡带核对画面

在应用仓库根目录执行。环境变量 ASTER_NES_ROM 指向自己有权使用且符合上述范围的卡带，ASTER_SIM_ROOT 指向已安装依赖的 ABI 5 模拟器。先按文件和 NES 两个应用的说明构建安装包。示例使用 Linux 主机并把两包放在下列构建目录。

~~~sh
mkdir -p build/nes-check
cc -O2 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie NES/tests/cartridge.c NES/src/nes.c -o build/nes-check/cartridge
build/nes-check/cartridge "$ASTER_NES_ROM" --hashes > build/nes-check/reference.json
node NES/tests/play-cartridge.cjs "$ASTER_SIM_ROOT" build/files/dist/riscv/aster.files.ast build/nes-p2/dist/riscv/aster.nes.ast "$ASTER_NES_ROM" build/nes-check/reference.json build/nes-check/result.json
~~~

主机先跑两次相同按键与一次空输入，生成 600 个 RGB565 帧校验值。文件浏览器随后在模拟器内存 SD 中选择卡带，NES 按相同的时间表接收按键，逐帧核对实际屏幕的游戏区域和每帧 400 个 PCM 样本的接收数量，并检查虚拟时钟下的音频欠载和退出后的句柄数量。画面一致性反映两种构建在这个输入下的行为，仍需单独验证游戏的模拟精度、设备速度和实际音频时序。
