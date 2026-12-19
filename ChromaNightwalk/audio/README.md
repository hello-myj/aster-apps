# 極彩夜行的配乐和音效

[游戏音频](../res/audio)包含 9 首纯器乐和 13 个短音效。文件名对应 [设备后端](../src/platform_aster.c) 中的 `k_music_paths` 和 `k_cue_paths`。系统流式播放 MP3，按场景加载音效。

从工程根目录运行 `python tools/audio/verify_assets.py` 可核对源码引用、音频格式和大小。装有 FFmpeg 的环境还可以用 `bash tools/audio/probe_audio.sh` 检查各曲响度。

## 音效

[合成脚本](../tools/audio/synth_sfx.py) 使用 NumPy 和 SciPy 合成单声道 22,050 Hz PCM16 WAV。运行 `python tools/audio/synth_sfx.py` 会重新写入全部音效。每个文件不超过 64 KiB。

| 文件 | 用途 | 合成手法 | 时长 | 大小 |
|---|---|---|---|---|
| `sfx_select.wav` | UI 选中/确认 | 1180 Hz 锯齿波短促衰减 + 高频瞬态 | 0.200 s | 8.7 KiB |
| `sfx_move.wav` | 脚步/移动 | 低频轻 thud + 700–4200 Hz 带通噪声擦声 | 0.130 s | 5.6 KiB |
| `sfx_shoot.wav` | 射击 | 320→1820 Hz 下扫锯齿波 + 气声瞬态 | 0.240 s | 10.4 KiB |
| `sfx_hit.wav` | 命中敌人 | 230→70 Hz 正弦冲击 + 金属分音 + 噪声点击 | 0.180 s | 7.8 KiB |
| `sfx_break.wav` | 撞色破盾 | 3480/5230 Hz 明亮撞击 + 15 段随机高频玻璃碎片 | 0.750 s | 32.3 KiB |
| `sfx_dash.wav` | 冲刺 | 扫频带通噪声（380 Hz→上扫）whoosh + 三角波上扬 | 0.420 s | 18.1 KiB |
| `sfx_pickup.wav` | 拾取物品 | 880 Hz → 1320 Hz 上行双音方波 | 0.285 s | 12.3 KiB |
| `sfx_error.wav` | 不可操作 | 160→118 Hz 方波经 780 Hz 低通，钝重 | 0.200 s | 8.7 KiB |
| `sfx_door.wav` | 开门 | 600→1300 Hz 带通扫频机械滑动 + 尾部金属闩扣声 | 0.750 s | 32.3 KiB |
| `sfx_explode.wav` | 爆炸 | 2600→150 Hz 噪声低通扫频 + 110→32 Hz 次低频 + 软削波 | 1.150 s | 49.6 KiB |
| `sfx_skill.wav` | 释放技能 | 190 Hz 起指数上扫锯齿波 + 500→5700 Hz 共振低通 | 0.850 s | 36.6 KiB |
| `sfx_victory.wav` | 胜利 | C5-E5-G5-C6 上行短旋律（方波+正弦铃音） | 1.060 s | 45.7 KiB |
| `sfx_defeat.wav` | 失败 | G4-E4-C4-A3 下行短旋律（锯齿波+低通）+ 低频尾音 | 1.040 s | 44.8 KiB |

## 配乐

以下是用 `batch_text_to_music` 生成各曲时的提示词。游戏直接使用生成的立体声 MP3，采样率 32 kHz，码率 128 kbps。

### title.mp3 — 标题画面

> Instrumental synthwave theme blended with 1980s Japanese city-pop groove, neon night city skyline mood, analog synth pads, slap bass, gated reverb drums, 100 BPM, cool and stylish but restrained, loop friendly

### hub.mp3 — 基地菜单

> Instrumental relaxed lo-fi synth funk, warm analog bass groove, soft electric piano chords, light brushed drums, calm safe base camp feeling, slow 85 BPM, loop friendly

### district1.mp3 — 灰港（码头）

> Instrumental cold industrial synthwave, damp foggy harbour docks atmosphere, heavy analog synth bass, metallic percussive hits, mid tempo 100 BPM, gritty and wet, loop friendly

### district2.mp3 — 霓虹坡（商业街）

> Instrumental bright 1980s city-pop funk, upbeat slap bass, shiny synth stabs, cheerful high energy neon shopping street, fast 120 BPM, loop friendly

### district3.mp3 — 环状线（高架铁路）

> Instrumental fast driving synthwave, rapid arpeggiated synth sequence, relentless electronic drums, high speed elevated railway rush, 130 BPM, loop friendly

### district4.mp3 — 白盐区（盐田化工厂）

> Instrumental tense acidic synthwave, pulsing sub bass, brittle digital arps, sterile chemical salt refinery ambience, cold and uneasy, 96 BPM, loop friendly

### district5.mp3 — 天顶塔（企业总部）

> Instrumental grand gothic corporate synthwave, cold imposing synth pads, oppressive futuristic tower headquarters, slow massive drums, 88 BPM, loop friendly

### boss.mp3 — Boss 战

> Instrumental intense boss battle synthwave, fast heavy electronic drums, alarm siren synth stabs, relentless driving bass, dark aggressive, 140 BPM, loop friendly

### ending.mp3 — 结局

> Instrumental lyrical ending synthwave, soft warm synth pads, slow arpeggio, bittersweet calm resolution, peaceful relief, gentle 70 BPM, loop friendly
