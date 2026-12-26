# 录音机

在鱼鹰光电 P4C5 或 FAKE POD NANO PRO 上安装支持连续麦克风接口的 ABI 5.0 固件，运行 `aster.recorder`。点「开始录音」，录好后点「停止并保存」。用「上一条」「下一条」选择录音，点「回听」播放。

录音以线性 PCM WAV 保存到 SD 卡根目录的 `Recordings/REC-000001.wav` 等文件，可直接复制到电脑播放。采样格式由麦克风驱动在打开时返回。应用声明 `mic` 权限，仅在录音期间占用麦克风，离开录音界面时结束采集。ABI 5 的应用清单需要同时声明 `audio-in` 能力和 `mic` 权限，保存录音还需要 `fs` 与 `sd` 权限。

从本目录用 `aster build . --target riscv --aot` 获得 `dist/riscv/aster.recorder.ast`，桌面图标随包安装。用 `aster deploy dist/riscv/aster.recorder.ast --target riscv --port PORT --run` 串口部署，将 `PORT` 换成设备串口。
