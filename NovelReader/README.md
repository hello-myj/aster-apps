# Aster 阅读

适用于鱼鹰 P4C5 和 FAKE POD NANO PRO 的方屏。应用 ID 为 `aster.reader`，使用 `fs`、`sd` 和 `kv` 权限，要求 ABI 5.0。详见[工程清单](app.toml)和[板型配置](store.toml)。

## 从源码构建

在应用仓库根目录运行以下命令。使用 [SDK 5.0.x](https://github.com/hello-myj/aster-sdk/releases) 并准备 RISC-V AOT 后端。

```sh
aster build NovelReader --target riscv --aot
aster verify NovelReader/dist/riscv/aster.reader.ast --target riscv
```

设备可从 ABI 5 商城安装。自行部署时请先核实目标设备，返回桌面后执行 `aster deploy NovelReader/dist/riscv/aster.reader.ast --target riscv --port PORT --run`，并将 `PORT` 换成实际串口。

如需单独生成商城变体，从仓库根目录执行 `python tools/build-store-variants.py NovelReader --sdk ../aster-sdk`。该变体位于 `NovelReader/dist/market/riscv/`。
