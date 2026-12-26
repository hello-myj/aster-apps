# Aster 视频

`aster.video` 在 ABI 5 应用内软解 H.264。启动后从 `/sd` 浏览文件夹，每页显示 5 项。点文件开始播放，点画面暂停或继续。停止后返回原目录，播放结束后点画面可重播。通过文件关联打开 `.h264` 或 `.264` 时直接播放。应用只读文件。

## 准备视频

推荐从自己的无声素材导出 320×240、15 fps 的 Annex B 裸流。文件扩展名为 `.h264` 或 `.264`。支持 Baseline 逐行 8 位 YUV420，单切片 I/P 帧，从 IDR 开始，最多 3 张参考帧。编码分辨率最大 480×320，恒定帧率 1–30 fps，未标注帧率时按 15 fps。支持固定 SPS/PPS、POC 类型 0 或 2、每个 NAL 至多 128 KiB。MP4、MKV、Main、High、B 帧和变帧率视频需要先转换。实际播放速度取决于设备，尚未实测真机帧率。

可用本机带 libx264 的 FFmpeg 转换自己的视频文件。将以下命令中的 `input.mp4` 换成有权使用的源文件。

```sh
ffmpeg -i input.mp4 -map 0:v:0 -an -vf "fps=15,scale=320:240:force_original_aspect_ratio=decrease:force_divisible_by=2,pad=320:240:(ow-iw)/2:(oh-ih)/2,setsar=1" -pix_fmt yuv420p -c:v libx264 -profile:v baseline -threads 1 -x264-params "ref=1:bframes=0:slices=1:repeat-headers=1" -f h264 demo.h264
```

可选音轨为同一目录、同一主文件名的 `demo.pcm`，使用 16 kHz 单声道 S16LE 原始样本，无文件头。缺少音轨、设备不支持 PCM 或音频通道正在使用时按静音播放。音轨比视频短时从尾部切回单调时钟，视频结束时停止音轨。仅使用可信来源的媒体。测试只使用合成的无声图形和零样本。

## 离线构建和测试

需要 ABI 5 SDK、Python 3.11+、Node.js 22+、已安装依赖的 ABI 5 模拟器，以及带 libx264 的 FFmpeg。设置 `ASTER_WASI_SDK` 和 `ASTER_WAMRC` 指向相应工具链与编译器。在应用仓库根目录运行以下 PowerShell 命令。替换 `$sdk` 和 `$sim` 为本地目录。

```powershell
# 请设置 `ASTER_SDK` 与 `ASTER_SIM_ROOT`，分别指向同一 ABI 5 契约的 SDK 和模拟器源码目录。
$sdk = $env:ASTER_SDK
$sim = $env:ASTER_SIM_ROOT
$env:ASTER_WORKSPACE = Join-Path (Get-Location) "build/video"
python "$sdk/lib/video/prepare.py" --output build/video --download
python "$sdk/tools/build.py" Video --target riscv --aot
python Video/tests/check.py --sdk $sdk --sim $sim --ffmpeg ffmpeg
```

首次准备依赖可使用 `--download`。已有缓存时去掉该参数，全程离线。制品位于 `build/video/dist/riscv/aster.video.ast`，包含 WASM、RISC-V AOT 和两份许可文本。模拟器执行包内的 WASM。测试不连接设备。复用解码和播放 API 见 SDK 的 `lib/video/README.md`。

测试会在忽略的 `build/video/fixtures/` 下生成色条、运动方块和异常输入。独立探针检查短读、起始码跨块、解码错误和固定内存。模拟器测试检查 RGB565 像素、裁切、节拍、时钟回绕、文件选择、暂停、重播、PCM 部分写入及句柄回收。截图输出到 `build/video/list.png`、`play.png` 和 `limit.png`。

## 许可和依赖

应用源码采用 GPL-3.0-or-later。Aster SDK 视频库采用 MIT。构建使用 [h264bsd 固定提交](https://github.com/oneam/h264bsd/tree/42bcb5d753ad86d84903354bf3c68423c28adb7b) 中的解码库，源码与构建缓存均不入库。SDK 的 `lib/video/h264bsd.sha256` 校验每个依赖文件。应用随包包含 [上游版权声明和 MIT 条款](H264BSD-LICENSE.txt) 与 [Apache-2.0 许可](APACHE-2.0.txt)。FFmpeg 和 libx264 仅用于本机生成测试输入，不随应用分发。
