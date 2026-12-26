# GBA 可行性评估用合成负载

`test.aster.gbaeval` 只用系统时钟、帧事件、日志和退出接口。固定 320 KiB WASM 线性内存，零权限，无文件、网络、音频和上屏操作。代码和数据均在本目录内生成。它不执行 ARM/Thumb 或游戏，不能据此推算游戏帧率、兼容性或完整模拟器内存占用。

## 复现

在应用仓库根目录运行。主机只生成并核验结果，不计速度。下例使用 clang 和 Python，环境变量 `ASTER_SDK` 指向 SDK 源码根目录，`ASTER_WASI_SDK` 指向 WASI SDK 24，`ASTER_WAMRC` 指向支持可中断 RV32 的 Aster 版 wamrc 2.4.3。

```powershell
$env:ASTER_WORKSPACE = Join-Path $PWD "build/gba-eval"
New-Item -ItemType Directory -Force $env:ASTER_WORKSPACE | Out-Null
clang -O2 -std=c11 -Wall -Wextra -Werror tools/gba-eval/src/main.c -o build/gba-eval/ref.exe
& ./build/gba-eval/ref.exe | Set-Content -Encoding utf8 build/gba-eval/ref.log
Get-Content build/gba-eval/ref.log
python "$env:ASTER_SDK/tools/build.py" tools/gba-eval --target riscv --aot
Get-FileHash build/gba-eval/dist/riscv/test.aster.gbaeval.ast
```

主机应输出 `GBAE ref PASS`。在 ABI 5.0 的 P4 上运行生成的 AOT 包，保留启动至退出的 UTF-8 串口日志。程序无画面输出，约 8 秒自动退出。用以下命令测试日志解析器，再核对日志中的每一次运行。

```powershell
python tools/gba-eval/test_compare.py
python tools/gba-eval/compare.py build/gba-eval/ref.log build/gba-eval/device.log
```

## P4C5 实测

ABI 5.0.0，RISC-V AOT，安装包 24540 B，SHA-256 为 `66d3aabdcce9018b1dbf9244a75f6162007ee39a505631fb2d8f81c7fb811edd`。连续三次常规档均通过，工作回调最长 39 ms，单次运行 8011–8013 ms。每次预热后测 31 轮，表中均值按同项 93 个样本计算。

| 负载 | 三次各自累计毫秒 | 平均毫秒/样本 | 单样本范围（毫秒） |
|---|---|---:|---:|
| cpu | 930 / 930 / 932 | 30.022 | 30–31 |
| copy（16 次） | 487 / 496 / 487 | 15.806 | 14–17 |
| pixel | 130 / 125 / 126 | 4.097 | 4–5 |
| tiled | 62 / 63 / 62 | 2.011 | 2–3 |
| mix | 1056 / 1054 / 1055 | 34.032 | 34–35 |

分派吞吐为 436.6 万次/秒，单次复制平均 0.988 ms，吞吐为 77.74 MB/s。按块合成较逐像素合成节省 50.9% 时间。分派单测已用约 30 ms，组合测试平均 34.032 ms，超过 30 帧/秒的 33.33 ms 预算。若继续验证这组负载，应先降低分派开销。真实游戏的分派频率、访存模式与图层复杂度均未测量。

## 计数与判读

每个帧事件执行一行负载，五行组成一轮。固定输入，先预热一轮，再测 31 轮。预热单项达到 100 ms 时从头降档，或在 `app.toml` 设置 `EVAL_LIGHT=1` 后重新构建，改为 9 轮。每 16384 步检查一次分派耗时，达到 220 ms 截断。运行满 9 秒后在下一回调停止。仅接受 `GBAE end status=PASS` 且五个结果均与主机一致的日志。

| 日志项 | 每次计时的内容 | 常规 / 降档校验值 |
|---|---|---|
| cpu | 16 个 32 位寄存器、4096 字环形程序、64 KiB 数据区。执行 131072 / 32768 次自定义分派 | 2a133326 / c50a63bc |
| copy | 两块 76800 B 缓冲区来回复制 16 / 4 次。每次先改一个输入字，按单向有效字节计 | aafd0d35 / f059a649 |
| pixel | 逐像素查两层 8×8 索引图块，前层索引 0 透明，输出 240×160 RGB565 一帧 | cb45a603 / cb45a603 |
| tiled | 每 8 个像素复用图块行地址，和 pixel 输入相同，主机另逐字节比对全部 32 个整块横向偏移 | cb45a603 / cb45a603 |
| mix | 一次 cpu 加按寄存器值横移的 tiled 一帧，再复制 76800 B 一次，整体独立计时 | d9321205 / 8e563d45 |

常规 cpu 单次含 15555 次读、16412 次写、16401 次条件跳转（7581 次成立），其余为加法、异或减法、循环移位、乘加和条件加法。每步只计一次分派，不对应实际指令或周期。回归值按字折叠最终 PC、寄存器和数据区（cpu、mix）以及完整目标像素（除 cpu 外），不计初始化、哈希和日志耗时。

`total_ms/n` 为每项一次的平均毫秒数。copy 再除以复制次数得到单次耗时。分派速率和十进制 MB/s 由总工作量除以总时间得到。对照 pixel 和 tiled 定位寻址开销，用 mix 检查组合预算。计时含分派中的时限检查和系统抢占，毫秒取整使单次短测可能偏差约 1 ms。结合最小、中位、最大值判断波动，0 ms 无法用于推算速率。`cb_max_ms` 额外包含准备与哈希，不含最后汇总日志。

输入、图块和分派流均固定，缓存复用和整块对齐偏乐观。未模拟精确时序、总线等待、中断、DMA、精灵、仿射、混色、声音和显示提交。主机与真机只比较结果，不能跨 CPU 外推速度。
