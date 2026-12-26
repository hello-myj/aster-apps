# P4C5 NES 卡带实机测量

本工具离线构建面向 `osptek-p4-st7102`（480×480、ABI 5）的 NES 测试应用，不连接设备。所有模式均使用 `lab.p4.nes`，不注册文件类型。**每个测试包都含一张卡带，只在授权的本地设备上使用，不提交到仓库或对外分发。** 普通交互包 `aster.nes` 不含外部卡带。

## 离线复测

在应用仓库根目录执行。需要 Python 3.11+、主机 C11 编译器、Aster ABI 5 SDK、配套的 WASI SDK 和 RISC-V wamrc。模拟还需要 Node.js 22.15+ 以及已安装依赖的 ABI 5 模拟器。下面的 PowerShell 示例假定主机 `clang` 在 PATH 中。按本地目录调整 SDK、工具链、模拟器和卡带路径。选用新的 `--series` 名称即可保留已有结果。

```powershell
$env:ASTER_SDK = (Resolve-Path ../../aster-sdk).Path
$toolchain = Join-Path $env:ASTER_SDK toolchain  # 按实际安装目录调整
$env:ASTER_WASI_SDK = Join-Path $toolchain wasi-sdk-24.0-x86_64-windows
$env:ASTER_WAMRC = Join-Path $toolchain backends/riscv32/wamrc.exe
$env:ASTER_SIM_ROOT = (Resolve-Path ../aster-sim-graphics-cli).Path
$env:ASTER_NES_ROM = (Resolve-Path ../../benchmarks/roms/nes/white-gate-3d.nes).Path

$series = 'nesclean'
$out = Join-Path (Get-Location) "build/cartridge-hil/$series"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$env:ASTER_NES_REF = Join-Path $out reference.json
clang -std=c11 -O2 -Wall -Wextra -Werror NES/tests/cartridge.c NES/src/nes.c -o "$out/cartridge.exe"
if ($LASTEXITCODE) { throw 'Native build failed' }
& "$out/cartridge.exe" $env:ASTER_NES_ROM --hashes | Set-Content -Encoding ascii $env:ASTER_NES_REF
if ($LASTEXITCODE) { throw 'Native replay failed' }

foreach ($mode in 'timing', 'verify', 'quiet') {
    python -B tools/cartridge-hil/build.py --system nes --series $series --mode $mode --frames 600
    if ($LASTEXITCODE) { throw "Build or simulation failed for $mode" }
    Get-FileHash "$out/$mode-600/dist/riscv/lab.p4.nes.ast", "$out/$mode-600/build/riscv/lab.p4.nes/app.aot" |
        Format-List Path, Hash
}
```

[主机回放程序](../../NES/tests/cartridge.c) 生成参考序列。`build.py` 先核对卡带 SHA-256 和 600 个 RGB565 画面校验值按小端无符号 32 位整数连接后的 SHA-256，再在忽略目录下临时生成测试工程、调用 SDK 构建及核验无签名包。工具不下载资源。`ASTER_NES_ROM` 优先，也可用 `--roms` 或 `ASTER_ROMS` 指定包含 `nes/white-gate-3d.nes` 的目录。`--nes-ref`、`--sdk`、`--sim` 分别覆盖对应的环境变量。未设置 `ASTER_SIM_ROOT` 且未传 `--sim` 时跳过模拟。

`--system nes` 可省略。默认构建 `timing` 模式的 600 帧包。`--series` 接受英文字母、数字和连字符，省略则直接在 `build/cartridge-hil/` 下创建 `<模式>-<帧数>/`。同一组、模式和帧数再次构建将使用同一输出目录。

## 回放与计时

`guest.c` 调用 NES 原有初始化和事件处理，通过 `open_path` 只读加载 `/assets/cart.nes`，沿用显示提交和 PCM 输出，不请求 SD 权限。实机测试期间忽略外部触摸和按键，按完成的模拟帧发送参考按键变化。PCM 短写阻塞期间不会推进输入。超过 600 帧时只重复按键序列，核心继续运行。只有 `soak` 在此后继续校验图像和 CPU 周期。末帧提交后锁定 `wall_ms`，等待音频写完并排空，期间不再运行核心或提交画面。

| `--mode` | 客体图像校验 | 成功时的串口输出 |
| --- | --- | --- |
| `timing` | 第 120、301、512、600 帧，短轮另核对末帧 | 启动、每 60 帧统计、检查点和最终结果 |
| `verify` | 每帧，帧数限 1 到 600 | 与 `timing` 相同 |
| `quiet` | 第 `min(帧数, 600)` 帧 | 仅启动和最终结果，PCM 保持开启请求 |
| `soak` | 固定 216,000 帧，在 67 个检查点核对图像和 CPU 周期 | 每 3,600 帧一条累计报告，最后一条为 `done` |

核对客体提交前 RGB565 像素的 FNV-1a。每次运行以 `hil nes start` 开始，完成时最后一组 `sample` 改为 `done`，失败时打印 `error` 和非零 `rc`。比较速度时保持模式、帧数、输入与启动行的 `pcm` 状态一致。

| 累计字段 | 含义 |
| --- | --- |
| `frames` / `presents` | 成功模拟的帧数和成功提交数，不含加载页。只重试 PCM 的回调不重复提交上帧。验收时两项均须等于目标帧数 |
| `core_ms` | 核心调用耗时，含音频生成，PCM 写入在调用外 |
| `present_ms` | 视口刷新、按键局部绘制与提交、整页绘制与提交的累计耗时 |
| `wall_ms` | 从第一帧处理前到当前提交返回后，含调度间隔、此前日志和校验，不含当前帧校验 |
| `checks` / `check_ms` | 校验次数与耗时，含当前帧 |

客体时间取自 SDK 毫秒时钟，启动、卡带读取和退出清理均在计时范围外。端到端帧率用 `frames × 1000 / wall_ms` 计算。客体校验无法确认实体面板显示效果。

## 600 帧验收

设置环境变量 `ASTER_HIL_TEST_TAIL=1` 后执行上述 600 帧模拟器测试，可验证末帧 PCM 先返回 `EAGAIN`、再短写、重试剩余样本并排空。该选项仅影响模拟器，不改变实机包。

模拟器执行 AST 中的 WASM，独立核对每帧只提交一次、屏幕 (112, 44) 起始的 256×240 游戏区、24 kHz 单声道 S16LE PCM 每帧接收 400 个样本、零欠载及退出后的句柄数。600 帧应接收 240,000 个样本。检查通过时 JSON 中 `checkedSubmissions` 为 600，`handlesAtDestroy` 和 `exitCode` 均为 0。虚拟时钟无法验证实机帧率和声音时序。

- 卡带 SHA-256 为 `061d7ea8e364617c8bf69d937454ee6c003682b9fb01e50289a596881fa0b4b4`。
- 画面序列 `sequenceSha256` 为 `7a29b77e45b4db51b15ce5a337cf97e81c1f58f04af6206d220deb0f078ae8f1`。

下表记录本次 600 帧构建，工具链或源码变化可能改变制品摘要。

| 模式 | AST SHA-256 | AOT SHA-256 |
| --- | --- | --- |
| `timing` | `98484c1e20a63efa8909888fcb0b0579b544c143cb1c94a91f9a95804b29e267` | `fededdf6123dce1af0bcea1308767ac395b517a7b16eba4a5d14b1fd15f4a3c3` |
| `verify` | `f1a03f9e1b51c4b844c0924dffb73d0fac5304257aa550ddfadaf70b2b5eaaf7` | `b678b665f5812c1a46ddbd1fcb1d49a20c7a71eadda7278a8d1dbf7a5248dab8` |
| `quiet` | `8528c6399792490c41a47f9f76e429b3536da5354da9bb96df9a2a3aba77119f` | `c463c155183de77fb683cb8905e5e6781e2487513d64ffb6286c87c77c4b0905` |

## 在已确认的测试板上运行

通过 USB 连接标识与设备握手核对板型，确认 ABI 为 5.0、SD 已挂载、系统停留在桌面。检查 `aster app list`，避免替换他人的同名包。用配套 SDK 部署选定的 AST 后，再连接串口记录完整回放。例如在上文已设置 `$out` 的 PowerShell 中执行以下命令，其中 `$port` 为已核对的串口。

```powershell
python -B "$env:ASTER_SDK/tools/deploy.py" "$out/timing-600/dist/riscv/lab.p4.nes.ast" --target riscv --port $port
```

在设备控制台输入 `aster app start lab.p4.nes`，从启动命令到 `APP lab.p4.nes finished` 保存为单独日志。结束后用 `aster app uninstall lab.p4.nes` 卸载本次测试包，并清理本次上传产生的安装文件。完整原始日志可能含网络信息，请只在本机保留。

## 离线分析单次启动日志

在应用仓库根目录执行。脚本只读取本地文件，输出一行 JSON，不回显串口原文和文件路径。通过时退出码为 0，验收失败或输入不可读时为 1。

```powershell
python -B tools/cartridge-hil/test_analyze.py
$log = "$out/timing-600/run.log"  # 换成本轮保存的串口日志
python -B tools/cartridge-hil/analyze.py $log
python -B tools/cartridge-hil/analyze.py $log --strict --aot "$out/timing-600/build/riscv/lab.p4.nes/app.aot"
```

- 每份日志须只含一次启动、一次 `hil nes done` 和一次应用正常退出。脚本检查 P4 的 PSRAM 可执行映射和 NES 安装槽的 AOT 加载记录，拒绝崩溃、重启、校验不符、重复提交和已知音频故障。`--aot` 另核对本地 WAMR v6 文件头的 RISC-V 机器号及 `riscv32` 标记。未提供时 `riscv32` 为 `null`。日志不含二进制摘要，不能单凭日志确认文件身份。
- `wall_fps` 按客体墙钟计算。`core_ms` 和 `present_ms` 是整轮累计耗时。固件 `PERF submits` 含加载页，游戏提交数取 `hil nes done` 的 `presents`。
- `psram_bytes.sampled_delta` 为启动前可用量减去本轮采样最低可用量，可能遗漏采样之间的瞬时峰值。`free_after` 为退出后可用量，`delta_after` 为启动前可用量减去退出后可用量。`pcm` 记录接收、消耗、关闭时排队的样本数以及欠载次数和错误码。
- 默认兼容未开启 `CONFIG_ASTER_APP_PROFILE` 的固件，未采集的指标显示 `null`。`--strict` 另要求固件帧统计、有效的 PSRAM 采样、完整 PCM 计数和错误码，适用于当前测量固件。

当同一时段有多次测量时，请先分为单次启动日志。`timing` 和 `verify` 每满 60 帧应有一条顺序正确的 `sample`，末组由 `done` 替代。漏行、重复、乱序均会报告 `sample_order`。`quiet` 只应有最终报告。

`--aot` 只核架构，传入另一份同架构的文件也可能通过。请另用 `Get-FileHash` 核对实际安装的 AST 包和配套 AOT 的 SHA-256 与本次构建记录一致。

## 一小时连续回放

沿用上节的 SDK、工具链和 `ASTER_NES_ROM`。小端主机需有 Git、C11 编译器和本地提交 `d4657985e6619f4206eaadbaaa2854a543013142`。`soak.py` 通过 `git show` 在临时目录取出该提交的核心、头文件与按键表，不切换工作树。两个原生进程分别从复位连续执行 216,000 帧，复用各自的 `NES/tests/cartridge.c` 按键序列。每 600 帧只重放输入。每帧比较 RGB565 FNV-1a、32 位 CPU 周期和 S16LE PCM FNV-1a，首 600 帧另核对固定画面摘要。

```powershell
$env:CC = 'clang'
python -B tools/cartridge-hil/soak.py
if ($LASTEXITCODE) { throw 'Hourly native comparison failed' }
$env:ASTER_NES_REF = (Resolve-Path build/cartridge-hil/soak-host/reference.json).Path
$sim = $env:ASTER_SIM_ROOT
try {
    $env:ASTER_SIM_ROOT = $null
    python -B tools/cartridge-hil/build.py --series soak-hour --mode soak --frames 216000
    if ($LASTEXITCODE) { throw 'Hourly build failed' }
} finally { $env:ASTER_SIM_ROOT = $sim }
$hour = 'build/cartridge-hil/soak-hour/soak-216000'
$aot = "$hour/build/riscv/lab.p4.nes/app.aot"
Get-FileHash "$hour/dist/riscv/lab.p4.nes.ast", $aot | Format-List Path, Hash
```

主机逐帧三元组以三个小端 32 位整数连接，SHA-256 为 `51ce120e0dee79441b9855095aac054e1716d890acf4b928637e0cd520e23436`。板端基准来自优化前核心，包含第 600 帧、每分钟末帧和第 144,217 至 144,222 帧。第 144,219 到 144,220 帧的周期由 4,294,937,966 回绕至 451，末帧为 2,137,656,709，末帧图像哈希为 `a949e57c`。构建会核对全部 67 组帧号、画面哈希和周期的固定摘要。

长测构建禁用逐屏模拟的 `--sim`。在已核对板型和包摘要的设备上运行该 AST 一次，保留从启动到应用退出的单次日志。用下列命令核对日志，替换示例日志路径。正常应有 59 条 `sample` 和 1 条 `done`，共 216,000 次游戏提交、67 次检查、86,400,000 个 PCM 样本接收并消耗，关闭时队列为零。60 Hz 下对应一小时，实际耗时以 `wall_ms` 为准。

```powershell
python -B tools/cartridge-hil/analyze.py --strict --aot $aot ./build/cartridge-hil/soak-hour/run.log
```
