# GBA 本地卡带实验

本目录是可选的离线验证工具。只使用一张本地卡带，不安装到设备，不加入应用目录或发行流程。工具和包都不包含卡带或外部 BIOS。使用 mGBA 自带的 HLE 实现，单线程软渲染，音频输出关闭，RTC 固定。没有存档、菜单或多卡带兼容性保证。

## 依赖与约束

- Aster SDK ABI 5，包括 Clang、llvm-ar 和 Aster 的 RISC-V wamrc。使用 Python 3.12+、Node.js 22.15+ 及已安装依赖的 ABI 5 模拟器。同版原生比对使用小端 Linux、GCC 和 Python 3.10+。
- [mGBA 0.10.5](https://github.com/mgba-emu/mgba/tree/26b7884bc25a5933960f3cdcd98bac1ae14d42e2) 的 41 个编译单元、所需头文件与上游 [MPL-2.0 许可](https://github.com/mgba-emu/mgba/blob/26b7884bc25a5933960f3cdcd98bac1ae14d42e2/LICENSE) 由 `mgba.sha256` 逐个校验。缓存中保留原始许可和文件头，不改动上游源码。核心使用自定义无声接收端，未链接 blip_buf 的采样器实现。没有下载游戏或测试 ROM 的步骤。
- 本地 [WASI SDK 24.0](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-24) 依赖包 `build/deps/wasi-sysroot-24.0.tar.gz`，SHA-256 为 `35172f7d2799485b15a46b1d87f50a585d915ec662080f005d99153a50888f08`。可用 `--sysroot` 指向已有的同一压缩包。构建仅提取 wasm32-wasi 头文件和静态 libc。上游 savedata.c 的调试日志在 wasm32 上有一处 time_t 格式警告。实验日志处理器不展开格式串。
- 测试卡带 `voxelburg.gba`，827,676 字节，SHA-256 为 `9522f3e7a89640616c5397cf259785a85839692df9099a6caf73cc8a422a80ec`。运行器只读本地输入并先核对摘要。随后只在模拟器内存文件系统中提供 `/sd/voxelburg.gba`。包内应用通过 `aster_fs_*` 分块读取，复核大小和 CRC32，不写磁盘。不要把卡带放进本目录。

## 重建

在应用仓库根目录设置 `ASTER_WASI_SDK` 和 `ASTER_WAMRC`。以下 PowerShell 命令中的 SDK、模拟器和本地输入路径应指向相应检出。准备依赖后可以全程离线。

```powershell
# 请设置 `ASTER_SDK` 与 `ASTER_SIM_ROOT`，分别指向同一 ABI 5 契约的 SDK 和模拟器源码目录。将 `ASTER_GBA_ROM` 指向已获授权的本地测试卡带。
$sdk = $env:ASTER_SDK
$sim = $env:ASTER_SIM_ROOT
$rom = $env:ASTER_GBA_ROM
$env:ASTER_WORKSPACE = Join-Path (Get-Location) "build/gba-rom-lab"
python tools/gba-rom-lab/prepare.py
python "$sdk/tools/build.py" tools/gba-rom-lab --target riscv --aot
python "$sdk/tools/verify_ast.py" --target riscv build/gba-rom-lab/dist/riscv/lab.gba.ast
node tools/gba-rom-lab/sim.cjs $sim $rom
$linuxRom = wsl.exe -- wslpath -a "$rom"
wsl.exe -- python3 -B tools/gba-rom-lab/compare_native.py "$linuxRom"
```

首次可按校验清单在 `build/gba-rom-lab/mgba/` 预置依赖，或单独执行 `python tools/gba-rom-lab/prepare.py --download`。下载选项只用于缺失的固定版本引擎文件。临时构建目录每次只放入校验过的文件。产物位于忽略的 `build/gba-rom-lab/`。原生测试通过标准输入把卡带送入测试进程，不创建卡带副本。

## 边界与复测依据

引擎的通用加载路径会为非 2 的幂大小的卡带申请 32 MiB。本实验仅将指定的卡带放入 1 MiB 零填充地址窗口。另有一个只分配不复用的 1 MiB 内存池，与应用实例同生命周期，超限会终止实验。单次帧回调最多驱动 65,536 次 ARM 事件循环。参数、映射和时钟均为本实验选择，不应直接作为任意卡带的生产实现。

每次输入在对应帧前通过 SDK 按键事件送入。零基索引采用左闭右开区间。Start 为 [120,130)，A 为 [170,180)、[210,220) 和 [250,540)，右键为 [300,340)，B 在 [250,540) 且帧号模 18 小于 7 时按下。每帧由应用调用 `aster_surface_flush` 提交 240×160 RGB565。运行器在调用时对 76,800 个原始字节计算 CRC32，检查模拟器返回值和实际提交数。各轮 600 个无符号 CRC 按小端 32 位紧密连接，再计算 SHA-256。输出 `wasm-results.json` 和 `native-results.json` 只保存统计和校验值。

| 本次本地验证 | 结果 |
| --- | --- |
| SDK 校验 | 通过。3 个已有域导入，0 个 libc 导入，0 个打包资源 |
| 未签名 AST 包 | 2,255,836 字节，含 WASM 531,614 字节、RV32 AOT 1,723,692 字节 |
| 模拟器线性内存 | 2,621,440 字节，未增长。配置上限 3,145,728 字节 |
| 固定池已分配 | 启动后 393,408 字节，600 帧后 426,192 字节，均计在线性内存内 |
| 两轮有输入 | 全部 CRC 一致。186 种帧校验值，185 次相邻帧变化 |
| 无输入对照 | 与有输入轮相差 477 帧 |
| 同版 GCC 原生对照 | 有输入、无输入各 600 帧均与 WASM 一致 |
| 有输入摘要 | `07f10b5da52a917253d9922555b95cf6475847ddc5c456b2c928c2891d581c4d` |
| 无输入摘要 | `805681dc02e2bf1326cdf64595a8d59cc4d61a4c428303d8aff5024f0a0d4f2b` |

与独立的旧版 mGBA 0.9.3 参照相比，无输入轮全部一致，有输入轮仅零基第 510、511、512 帧不同。现有对照无法区分版本、前端和运行参数的影响。模拟器运行包内 WASM，测试时钟为每帧递增的虚拟时间。AOT 已编译、校验，尚未在真机执行。这里的帧数不能推导出设备运行速度。
