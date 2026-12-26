# P4C5 应用包回归

从仓库根目录运行，使用 Python 3.11 或更新版本。将 `ASTER_SDK` 指向 Aster SDK 5.0.0 源码目录。WASI SDK 和 Aster RV32 编译器分别由 `ASTER_WASI_SDK`、`ASTER_WAMRC` 指定。以下命令只构建本地安装包。

```sh
export ASTER_SDK="$(cd ../aster-sdk && pwd)"
export ASTER_WORKSPACE="$PWD/build"
python "$ASTER_SDK/tools/build.py" AppStore VoiceRecorder --target riscv --hardware osptek-p4 --aot
python common/tests/check_p4_packages.py --packages build/dist/riscv/osptek-p4 AppStore VoiceRecorder
node AppStore/tests/abi-init.cjs build/dist/riscv/osptek-p4/aster.store.ast
```

`check_p4_packages.py` 只检查命令列出的应用。它调用 SDK 验包，对照各项目的 `app.toml` 检查版本、ABI、权限、板型与能力，并检查域导入、可中断 AOT 和固定内存的事件槽。若应用有专用构建脚本，请传入该脚本的输出目录。例如已准备好单人版资源时，多人版可以这样验证。

```sh
python GoldMinerParty/tools/build.py --target riscv --reuse-assets
python common/tests/check_p4_packages.py --packages GoldMinerParty/dist/riscv GoldMinerParty
```

商城的 `abi-init.cjs` 使用 Node.js 加载包内 WASM，在离线模拟的 P4C5 上测试 ABI 5.x 初始化和跨主版本拒绝。商城元数据测试使用真实的安装包头。下面的 GCC 命令适用于 Linux 或 WSL。测试在内存中构造错误的 ABI、架构和能力，检查更新拒绝、目录选择和权限名称，不修改原包。

```sh
cc -std=c11 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -I"$ASTER_SDK/include" -I"$ASTER_SDK/lib/aster" \
  AppStore/tests/metadata_test.c AppStore/src/codec.c "$ASTER_SDK/lib/aster/aster_printf.c" \
  -o build/store-metadata-test
build/store-metadata-test build/dist/riscv/osptek-p4/aster.store.ast
```
