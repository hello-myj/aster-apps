# 小智 AI

`aster.xiaozhi` 是面向鱼鹰 P4C5（`osptek-p4-st7102`，480 × 480）的独立 Aster 语音客户端。它在设备上执行 Opus 编解码，通过 WSS 连接用户指定的服务。固件和 SDK 均须支持 ABI 5.0、带握手头的 WebSocket、连续采集及实时 PCM。安装包声明 `fs`、`net`、`pcm` 和 `mic`。开始说话前不会打开麦克风。

## 先做离线自检

首次启动无需配置。应用读取本地配置，查询 PCM 能力，用内置数据测试协议解析和一次 60 ms 编解码。它不会主动联网、录音或播放。缺少配置时可在“等待配置”页点“重新自检”。正常日志包含以下内容，耗时随设备变化。

```text
XZ codec 60ms bytes=84 samples=1440 enc_ms=... dec_ms=...
XZ offline PASS protocol=0 opus=0 pcm_query=0 net=0 mic=0
XZ state=setup rc=0
```

自检通过只说明本地处理和 PCM 能力查询成功。持续实时编解码性能、真实麦克风、喇叭、证书及上游账号授权需要分别验证。

## 配置和使用

1. 向兼容服务取得有权使用的 WSS 地址、Bearer 令牌、Device-Id 和 Client-Id。应用不自动注册、激活或读取硬件身份。没有授权配置时可保留离线模式。
2. 在 SD 卡的 `/aster/apps/aster.xiaozhi/data/xiaozhi.conf` 放入以下四行，按顺序替换占位内容。使用 ASCII、LF 或 CRLF，无 BOM、空行、空格和引号。地址只接受 WSS，使用 DNS 主机名或 IPv4，可带端口和路径。不要附带账号、查询参数或片段。令牌只填原值，无需加 `Bearer`。令牌最长 512 字节，两个 ID 各不超过 64 字节。

   ```text
   url=wss://voice.invalid/path
   token=<服务提供的令牌>
   device_id=<授权设备标识>
   client_id=<授权客户端标识>
   ```

3. 在系统中连接网络、同步时间并确保设备信任服务证书。重新启动应用或点“重新自检”。核对屏幕显示的主机，再点“连接服务”。这一步通过 TLS 发送配置的身份信息。
4. 显示“可以说话了”后点“开始说话”，麦克风才会开启。录音实时发送到该服务。说完点“结束说话”，最多录 30 秒。应用关闭麦克风后显示识别文字，流式播放回答和当前句字幕。可点“停止播放”中断并断开。接入兼容按键时，回车或空格触发主操作，Esc 触发右侧操作。
5. 离开应用、取消或出错时释放采集、播放和连接资源。断网不会自动重连或重发录音。检查网络、时间、证书和授权后可手动重试。

配置以明文保存在用户的 SD 卡，保护好该文件并在转交设备前移除。不要把它放入源码、安装包或日志。应用不将录音和对话写入文件，服务端数据处理取决于所选服务。

## 构建和离线测试

使用 Python 3.12 或更新版本、Node.js 和 Aster SDK。设置 `ASTER_WASI_SDK` 指向 WASI SDK 根目录，`ASTER_WAMRC` 指向 RISC-V 后端的 `wamrc`。在应用仓库根目录执行以下命令。示例使用相邻的 SDK 源码树和 PowerShell。

```powershell
$env:ASTER_WORKSPACE = Join-Path (Get-Location) 'build/xiaozhi'
python XiaoZhi/tools/prepare_opus.py --download
python ../aster-sdk/tools/build.py XiaoZhi --target riscv --aot
node XiaoZhi/tests/offline.cjs
```

准备脚本仅在指定 `--download` 且本地没有压缩包时访问 Xiph 发行站。离线构建可改用 `python XiaoZhi/tools/prepare_opus.py --archive <本地压缩包路径>`。脚本校验 [libopus 1.5.2 官方发行包](https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz) 的 SHA-256，读取发行包自己的构建清单，编译定点 WASM 静态库。依赖源码和编译产物都保留在忽略的 `build/xiaozhi/`。随安装包提供 [libopus 许可](OPUS-LICENSE.txt)。

以上命令生成 `build/xiaozhi/dist/riscv/aster.xiaozhi.ast`。也可在准备依赖后用 `aster build XiaoZhi --target riscv --aot`，再将实际安装包路径传给 `node XiaoZhi/tests/offline.cjs <安装包路径>`。

离线测试直接实例化包内 WASM，使用模拟 ABI 服务和合成音频。覆盖未配置启动、握手头、用户操作、会话校验、超时及计时回绕、采播互斥、短写、背压、尾帧排空和中断。测试不打开套接字或音频硬件，不验证真实 TLS 链路或线上服务。

## 互通范围

按[小智官方 WebSocket 版本入口](https://docs.xiaozhi.me/zh/reference/websocket.html)所指的 [v2.6.0 协议文档](https://github.com/78/xiaozhi-esp32/blob/4de00aed740595a8713b01f8332b9b2cf30685bc/docs/websocket.md)实现 v1 手动对话。发送 16 kHz、单声道、60 ms 的 Opus 包。麦克风支持 16 至 48 kHz 单声道或双声道 S16LE。下行按 hello 协商 16、24 或 48 kHz 单声道，省略时按 24 kHz 解码。每条 WebSocket 消息最多 4096 字节。

仅处理语音会话和字幕，不执行远程控制、升级、MCP 或唤醒词。联调日志只记录状态、错误码、编解码耗时和帧计数。
