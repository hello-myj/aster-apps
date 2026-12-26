# 相机预览

`aster.camera` 是 Aster ABI 5 的本地实时预览应用。它只申请 `camera` 权限，WASM 只导入系统、硬件和图形三个域。应用不保存或上传画面，不采集音频。

## 操作与隐私

应用启动时只查询相机能力、流服务和尺寸。点右下角「开始预览」才会打开相机。320 × 240 横屏上的测试坐标如下。

| 操作 | 触点 | 结果 |
| --- | --- | --- |
| 开始、重新开始、重试 | (258, 207) | 重新检测后申请新的流句柄 |
| 预览时暂停 | (258, 207) | 关闭流并清除画面 |
| 无相机时重新检测 | (258, 207) | 只更新能力状态，检测到相机后仍需点按开始 |
| 退出 | (54, 207) | 先停止预览，再退出应用 |

只接受第一触点的完整点击。滑出按钮会取消这次点击。退到后台时关闭流并清除画面，回到前台不会自动开启。权限恢复后也要再次点按。若关闭时驱动报错，界面提示未能确认断电，应用丢弃旧句柄。点按退出时若遇到该错误，会先显示提示，再点一次可退出。

## 设备边界

- 立创 ESP32-S3 实战派使用 Xtensa 包，需启用相机驱动和 `CAMERA_STREAM` 1.0 的全部四项操作。界面为 320 × 240 横屏，其他屏幕按比例适配。
- 通过 `aster_cam_stream_open` 请求最高 10 帧/秒，立即用 `aster_cam_stream_status` 核对格式和字节数。应用请求每秒 20 个帧事件，每个事件最多调用一次 `aster_cam_stream_read`。遇到 `ASTER_EAGAIN` 时等待下一事件，连续 4 秒无新帧时调用 `aster_cam_stream_close`。右上角的丢帧数只统计本次会话中未读就被覆盖的帧。
- RGB565 画面直接读入 150 KiB 的显示缓冲区。320 × 240 原尺寸显示，较小的帧按原始像素居中，周围留黑。尺寸超过任一边界、格式不符或数据长度异常时拒绝预览。
- 鱼鹰 P4C5 的现有固件没有注册相机流。RISC-V 包可以验证无相机提示。应用依据能力与服务协商决定能否预览，模拟器显式注入图像时可测试虚拟采集，不能据此判断实物具备传感器。
- 模拟器在权限变化时可以主动回收会话，应用在下一次读取发现错误后清屏。Zephyr 当前没有实机即时撤权入口。模拟器测试不能确认实物传感器时序、帧率或断电电平。

## 离线构建和验证

使用 ABI 5 SDK、WASI SDK 24、对应架构的 WAMR 编译器、Python 3.11+ 和 Node.js 22+。模拟器需要已安装的本地依赖。将下列环境变量指向 SDK、模拟器源码和包含 WASI 及 backends 的 Windows 工具链目录，在应用仓库根目录运行。

```powershell
$sdk = $env:ASTER_SDK
$sim = $env:ASTER_SIM_ROOT
$tc = $env:ASTER_TOOLCHAIN
$env:ASTER_WORKSPACE = Join-Path (Get-Location) "build/camera"
$env:ASTER_WASI_SDK = Join-Path $tc "wasi-sdk-24.0-x86_64-windows"
foreach ($target in @("xtensa", "riscv")) {
    $backend = if ($target -eq "xtensa") { "xtensa" } else { "riscv32" }
    $env:ASTER_WAMRC = Join-Path $tc "backends/$backend/wamrc.exe"
    python -B "$sdk/tools/build.py" Camera --target $target --aot
    python -B "$sdk/tools/verify_ast.py" "build/camera/dist/$target/aster.camera.ast"
}
node Camera/tests/sim.cjs $sim
```

两份开发包位于 `build/camera/dist/xtensa/aster.camera.ast` 和 `build/camera/dist/riscv/aster.camera.ast`。图标已经随包包含，可用 `node Camera/tools/icon.cjs $sim` 重建。

测试以自制的四色图为唯一图像来源，运行包内 WASM 及模拟器 Host。它检查颜色、居中、小尺寸边界、每事件读取次数、时间回绕、相机忙、撤权、重试、暂停、错误退出、缓冲区清零与无相机降级。测试脚本另运行 20 步命令行回放，断言最后没有存储写入或遗留相机句柄。测试生成的图像和诊断文件只写入 `build/camera`。模拟器不会执行 AOT，也不会连接桌面摄像头。

可在测试生成 `fixture.png` 后单独复现命令行回放。

```powershell
node "$sim/src/cli.js" build/camera/dist/xtensa/aster.camera.ast --headless --profile lckfb-s3 --camera build/camera/fixture.png --replay Camera/tests/preview.json --diagnostics build/camera/replay.json --screenshot build/camera/replay.png
```

`live.png` 是测试脚本在预览中截取的合成画面。`replay.png` 是退出后的界面，已清除预览内容。
