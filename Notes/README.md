# 便笺

`aster.notes` 保存一条本地便笺，支持从已安装的输入法写入，以及预览其他应用发来的文字。面向 480×480 触屏，其他尺寸使用等比缩放。应用只申请 `ime`、`kv` 和 `ipc`，包内含原创 ASTI 图标。

## 使用

- 点「写便笺」或「重写」，从输入法列表选一项。每项都显示应用名和 ID。输入法不会收到已有文字。提交会替换便笺，取消保留原文。
- 收到其他应用的消息后，先显示系统提供的发送方 ID 和待保存内容。长消息可翻页，读到最后一页再点「确认保存」或「确认替换」。点「取消」或「返回」会放弃本次预览。未确认的消息不写入便笺。
- 点「清空」后需再次确认。主页右上角可退出。

## 接口和数据

应用启动时只调用一次 `aster_launch_read`。选择输入法使用 `aster_ime_list` 与 `aster_ime_request`。私有 KV 的 `request.v1` 记录上次签发的非零 32 位序号和所选应用 ID。ID 为空代表没有待处理请求。每次重启先注销待处理标记。返回的 IME 结果必须来自所选 ID、匹配当前 token、长度至多 255 字节并符合 UTF-8。零长度表示取消。如果无法持久化申请或注销标记，就停止本次操作。

`text` 键保存原始 UTF-8 字节，不含末尾 NUL。IPC 来信上限为 256 字节。两种入口均拒绝无效编码、C0/C1 控制字符、DEL、方向覆盖符和部分不可见分隔符。应用支持单段文字，根据系统字库自动换行。系统未收录的字符可能无法显示。保存失败时保留原便笺。

## 构建和离线检查

在应用仓库根目录设置 `ASTER_WASI_SDK` 和 `ASTER_WAMRC`。需要与当前 SDK 匹配的 ABI 5 模拟器和 Node.js 22+。

```powershell
# 请设置 `ASTER_SDK` 与 `ASTER_SIM_ROOT`，分别指向同一 ABI 5 契约的 SDK 和模拟器源码目录。
$sdk = $env:ASTER_SDK
$sim = $env:ASTER_SIM_ROOT
$env:ASTER_WORKSPACE = Join-Path (Get-Location) "build/notes"
node Notes/tools/icon.cjs
python "$sdk/tools/build.py" Notes --target riscv --aot
node Notes/tests/sim.cjs $sim
node Notes/tests/sim.cjs $sim build/keyboard/dist/riscv/aster.keyboard.ast
```

生成的包位于 `build/notes/dist/riscv/aster.notes.ast`。第一组测试使用模拟器内存文件系统和可控的输入法清单，检查权限、输入法选择、请求身份、重放、取消、异常文本、IPC 确认、读写失败和清空。最后一条命令额外启动实际的 Aster 键盘包，验证完整往返。模拟器执行包中的 WASM。截图保存到 `build/notes/`。

| 480×480 手动复测操作 | 触摸坐标 |
| --- | --- |
| 写便笺或重写 | (350, 435) |
| 选择第一个输入法 | (220, 145) |
| 键盘输入 note | (333, 370)、(404, 242)、(216, 242)、(122, 242) |
| 键盘完成或取消 | (420, 435) 或 (42, 32) |
| IPC 确认保存或取消 | (350, 435) 或 (90, 435) |
| 主页清空并确认 | (90, 435)、(350, 435) |
| 主页退出 | (420, 42) |

## 三个包联调

从 SDK 的 apps/send-note 构建消息发送示例。将 ASTER_SEND_NOTE 指向生成的安装包，在应用仓库根目录运行以下测试。

~~~powershell
node common/tests/platform-worker.cjs $env:ASTER_SIM_ROOT $env:ASTER_SEND_NOTE build/notes/dist/riscv/aster.notes.ast build/keyboard/dist/riscv/aster.keyboard.ast
~~~

两种模拟器调度器分别启动真实应用。测试确认消息预览不会自动写入，触摸保存后能读回正文，再选择键盘、输入拼音、提交候选并核对便笺重启后的 UTF-8 内容。
