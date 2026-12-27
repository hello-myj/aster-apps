# 金脉快车 · Pickaxe Polka

这两段纯器乐由本项目委托方的 Suno 账户生成并下载。原曲保留在该账户中，构建游戏时无需联网或再次生成。

| 游戏文件 | 场景 | 原曲 | 实测速度 |
| --- | --- | --- | --- |
| `party_room.mp3` | 大厅、装备铺、结算 | [第二版](https://suno.com/song/b876c395-f12d-4d92-a464-ea12d63f1c89) | 127.2 BPM |
| `party_shift.mp3` | 倒数、矿区、最后收钩 | [第一版](https://suno.com/song/41eeda0f-482f-413e-bf61-149246f5ec2a) | 131.4 BPM |

两曲采用班卓琴和西部摇摆节奏。游戏用的版本剪到乐段末尾、调整响度后转成 32 kHz 单声道、80 kbps CBR MP3。未使用商业游戏的配乐。设备通过文件播放通道读取曲目，放钩、收钩、金币和爆炸由独立音效通道混合。循环由游戏收到播放结束状态后重启文件实现。

如需从下载的两份母带重新处理，用 Python 3 与 FFmpeg 在项目根目录执行以下命令。

```sh
python tools/prepare_music.py --shift path/to/first.mp3 --room path/to/second.mp3
```

音乐与代码分开管理。代码许可证不覆盖音乐。
