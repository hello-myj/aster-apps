# Aster Desktop 验收环境

这是早期版本的制作或验证记录。当前工程与构建要求见[项目首页](../README.md)。`dist/` 中列出的文件是当时的本地产物。

双击 [sim.cmd](../sim.cmd) 运行桌面窗口。标题栏包含游戏版本与模拟器的 ABI。鼠标可以点击游戏内按键，键盘支持 A、D、J、K、U、I、L、空格、Enter、Esc。窗口失焦时会释放按住的游戏键。1.4.1 继续使用 1.4.0 的正式存档目录 build/desktop-player-140。[招募对决试玩](../sim-rivals.cmd) 单独使用 build/desktop-rivals-141，首次打开时生成一份已过四区的测试存档。正式桌面试玩、自动化测试、网页旧实例和离线 HTML 各使用自己的存档。

## 本次使用的源码

2026 年 12 月 12 日查询模拟器仓库的 main 分支，提交为 `4e3835f428224a33f5472c84fc78bf868b9aa3f8`。此提交的 package.json 显示 1.1.0，源码的 APP 契约为 ABI 4.7.0。使用同级目录 `aster-sim-4e3835f` 中的独立导出，原有两个 Git 检出均保持不变。共享现有 Python 虚拟环境，采用一致的 package-lock.json 对应的 Node 模块。模拟器原生核心使用该提交的 adapter 与同级 aster-firmware 源码，通过 WSL MinGW 重新编译。

[适配补丁](../tools/desktop-47.patch) 补充固件新增的键盘模块，给桌面工作进程加上基于帧截止时间的计时器，以及 480×480 全屏 RGB565 像素的无损直传。游戏通过 [桌面启动脚本](../tools/desktop.py) 启用这些选项，保留原生 Launcher、独立 APP 进程、虚拟 SD、触摸和声音。旧版网页服务不参与测试。键盘由脚本转成标准按键事件交给模拟器本身。

## 复现

在同级建立上述提交的源码导出，解压后先在导出目录使用 `git apply --check ../aster-apps/ChromaImpact/tools/desktop-47.patch` 检查上下文，再用 `git apply ../aster-apps/ChromaImpact/tools/desktop-47.patch` 应用。已经打过补丁的目录可直接使用。保留同级 aster-firmware 目录，在模拟器目录安装 Node 和 Python 依赖，按其 desktop/README.md 运行 `python desktop/build_native.py`。若采用其他 ABI 4.7 以上的模拟器源码目录，可设置 ASTER_SIM_ROOT。

游戏目录执行 `python tests/desktop-smoke.py` 时，测试用 Qt 离屏窗口连接同一套原生核心，进入燎的试用场，触发极技并暂停。截图和报告位于 build/desktop-smoke。初次创建独立存储时两个存档槽均为空，属于预期行为。

## 范围

本文记录桌面模拟器测试。480×480 练习场的短采样在 3.011 秒内提交 91 帧、失败 0 次。1.4.0 在 P4C5 的独立采样见[实机报告](p4-report-140.json)。

## 1.4.0 混音器复测

桌面模拟器每次更换背景音乐都会发送停止消息。旧版把这条消息当成应用退出，释放了缓存的音效样本。此后应用发送的播放命令仍可返回成功，但该声道已经找不到声音。补丁现在把停止播放与释放资源分开。回桌面或新应用启动才会回收全部通道。

`desktop/test_effect_lifecycle.py` 验证切歌、重新触发、卸载、跨应用回收。游戏目录的 `tests/native-mix.py` 通过独立离屏窗口读取原生第 3 类音频包，抽样核对与当前四个声道的插值、音高、电平是否一致。背景乐由独立播放器处理，此测试仅比较动作与发力声。[验证数据](native-140.json) · 燎、零、紫苑、比奈原生音频（`dist/Native140.wav`）。

## 1.4.0 招募对决和换人

在游戏目录执行 `node tests/recruit.cjs`。测试用独立内存文件系统构造四个通关结尾与环状线 3-4 存档，随后向真包发送按键、触摸，核对画面、音效事件和两份存档。包括拒绝邀请、重试、从标题补战、读档、无空间写入和换回原角色。可用 `node tests/recruit.cjs --video` 重录招募与换人（`dist/Challenge140.mp4`），从零在 3-4 暂停开始，通过单挑招募燎，换人后继续 3-1，再换回零。视频的配乐与效果音由运行时音频事件离线混合。

`node tests/counter.cjs --all` 使用独立逻辑驱动，在四名对手、五名玩家角色、三档速度和两档难度下各跑四套输入。共 480 次单靠前进和普攻均未获胜，组合操作 476 次获胜，所有 120 种匹配均可通关。这些是固定按键策略的回归结果，不能据此推算玩家胜率。
