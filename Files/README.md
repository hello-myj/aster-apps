# 文件

`aster.files` 从共享 SD 卡目录 `/sd` 开始浏览。应用只申请 `fs`、`sd`，只读取目录和文件属性。它不会改写或删除文件。系统目录 `/sd/aster` 不显示。完整路径（含 `/sd/`）最长 159 个 UTF-8 字节，过长时显示提示。

## 操作

- 点文件夹进入，点左上角返回上一级和先前的页码。在根目录点「退出」关闭应用。
- 每页五项，文件夹排在文件前面，名称按 UTF-8 字节序排列，英文字母忽略大小写。长名称会保留末尾。每一帧最多读取 24 个目录项。刷新会重新扫描当前目录并回到第一页。
- 点文件后，系统根据扩展名列出已安装且兼容的应用。只有一个匹配时直接打开。有多个匹配时在「打开方式」中选择，第二行显示应用 ID。此列表也可翻页。
- 未安装处理应用、文件已移除、目录无法访问或权限不足时，界面会给出提示。更换 SD 卡后点「刷新」。

480 × 480 屏幕上的复现坐标如下。模拟测试使用同一触点依次发出按下和抬起事件。

| 操作 | 触摸位置 (x, y) |
| --- | --- |
| 第 1 至 5 项 | x = 180，y = 120、184、248、312、376 |
| 返回、刷新 | (52, 44)、(424, 44) |
| 上一页、下一页 | (50, 440)、(400, 440) |
| 提示页返回列表 | (240, 370) |

当根目录的可见文件夹仅有 `nes` 和 `video`，两个目录各有一个文件且只匹配一个应用时，点 (180, 120) 两次打开 `/sd/nes/ORBIT.NES`。重新启动「文件」，点 (180, 184) 再点 (180, 120) 打开 `/sd/video/bars.h264`。

## 离线构建与测试

需要有文件关联接口的 ABI 5 SDK、Python 3.11+、Node.js 22+ 和已安装依赖的模拟器。设置 `ASTER_WASI_SDK` 指向 WASI SDK 目录，`ASTER_WAMRC` 指向 RISC-V 后端的编译器。以下 PowerShell 命令在应用仓库根目录执行，可按本地布局改动 SDK 和模拟器路径。

```powershell
# 请设置 `ASTER_SDK` 与 `ASTER_SIM_ROOT`，分别指向同一 ABI 5 契约的 SDK 和模拟器源码目录。
$sdk = $env:ASTER_SDK
$sim = $env:ASTER_SIM_ROOT
$env:ASTER_WORKSPACE = Join-Path (Get-Location) "build/files"
python "$sdk/tools/build.py" Files --target riscv --aot
python "$sdk/tools/verify_ast.py" build/files/dist/riscv/aster.files.ast
node Files/tests/sim.cjs $sim
```

基础测试使用内存文件系统和合成的应用清单，验证文件排序、目录翻页、中文路径、路径长度边界、处理器撤下、拒绝权限和资源释放。可用 `node Files/tools/icon.cjs $sim` 重新生成随包的 64 × 64 ASTI 图标。

已有支持文件关联的 NES 和 Video 包时，还可验证退出文件浏览器后启动目标应用。下面的 NES 夹具由本仓库的 `NES/src/demo.c` 生成。视频色条由 [Video 的离线测试](../Video/README.md) 生成。不同构建目录下请调整两个包的路径。

```powershell
node Files/tests/orbit.cjs $sdk
node Files/tests/sim.cjs $sim build/nes-p2/dist/riscv/aster.nes.ast build/files/ORBIT.NES
node Files/tests/sim.cjs $sim build/video/dist/riscv/aster.video.ast build/video/fixtures/bars.h264
```

测试将首页、打开方式、未知格式提示和接收应用的截图保存到 `build/files`。模拟器执行包内的 WASM。RISC-V AOT 由 SDK 构建并校验，未在硬件上执行。
