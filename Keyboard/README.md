# Aster 键盘

`aster.keyboard` 是面向鱼鹰光电 P4C5（`osptek-p4-st7102`，480×480）的独立触屏输入法。使用带 `aster/launch.h` 启动与输入法接口的 Aster SDK 5.0 和对应系统。只申请 `ime` 权限。模拟器在非方屏下等比缩放画布并反向映射触点。图标和小型拼音词表均为本项目自制。

## 输入

从支持输入法的应用发起请求。直接从桌面打开键盘只显示使用说明。默认使用英文小写，向上箭头切换下一字母的大小写。`123` 进入数字页，`#+=` 切换到更多符号，`ABC` 返回英文。

轻触“中”进入无声调全拼。输入 `nihao` 后轻触“你好”，输入 `shi` 可选“是、时、世、事”。“原文”保留拼音字母。空格、完成及切换输入模式时优先采用第一候选，没有匹配项时保留字母。词表仅用于离线演示，按完整拼写匹配，每次最多输入 12 个拼音字母。

右上角显示已写入的 UTF-8 字节数和请求上限。超限时整项拒绝，保留待选拼音。退格优先删除拼音字母，其次删除一个完整字符。“完成”仅在有内容时提交。“取消”和返回键都返回空结果。

## 跨应用约定

调用方也需要 `ime` 权限。使用 `aster_ime_list` 查找提供方，再调用 `aster_ime_request` 传入输入法 ID、请求令牌和 1 至 255 字节的上限。发起方需在切换前保存自己的编辑上下文。

键盘只读取一次 `aster_launch_read`。收到合法的 `ASTER_LAUNCH_IME_REQUEST` 后，按 `limit` 接收输入。通过 `aster_ime_commit` 提交结果或用 `NULL, 0` 取消。运行时负责绑定请求方和令牌。调用方重新启动后读取 `ASTER_LAUNCH_IME_RESULT`，核对令牌和来源，再按返回的字节长度使用内容。输入法不接收已有文字，不记录键入内容，不访问文件、剪贴板或网络。

## 离线构建与验证

以下命令从应用仓库根目录执行。设置 `ASTER_SDK_ROOT` 和 `ASTER_SIM_ROOT` 指向本地 SDK 及支持 `options.launch` 的模拟器。使用已配置的 WASI SDK、RISC-V WAMRC、Python 3.11+ 和 Node.js。源码已含 ASTI 图标，仅重新生成图标时需要 Pillow。

```sh
export ASTER_WORKSPACE="$PWD/build/keyboard"
python "$ASTER_SDK_ROOT/tools/build.py" Keyboard --target riscv --aot
python "$ASTER_SDK_ROOT/tools/verify_ast.py" "$ASTER_WORKSPACE/dist/riscv/aster.keyboard.ast"
node --test Keyboard/tests/keyboard.test.cjs
```

需要重绘图标时在构建前执行 `python Keyboard/tools/icon.py "$ASTER_SDK_ROOT"`。本地包输出到 `build/keyboard/dist/riscv/aster.keyboard.ast`，同时包含 WASM 和 RISC-V AOT。`store.toml` 中的包路径相对发行构建根目录。

10 项测试在模拟器中运行真实包内的 WASM，覆盖权限、令牌、英文大小写、数字与符号、拼音、中文退格、字节边界、误触、暂停恢复、取消、异常启动和权限撤销。测试截图写入 `build/keyboard/`。未在 P4C5 上运行 AOT 或验证实际触控和系统字库。离线开发包未签名。
