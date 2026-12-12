# 1.3.2 极技语音（历史素材）

1.3.3 已停止使用本页的 TTS 台词。新版使用[独立发力录音](../res/efforts.txt)。

五句短口白用本机安装的 Windows 中文语音离线合成，听感接近带电台效果的街机播音。它们没有真人配音演出的气息与情绪变化。语音文件和音效一样用 22050 Hz、单声道、16 位有符号 PCM 的 WAV 封装。游戏运行时只需播放文件，不依赖语音引擎或联网。

| 角色 | 台词 | Windows 本地声线 | 文件 | 长度 | 峰值 | 建议 gain_q16 |
| --- | --- | --- | --- | ---: | ---: | ---: |
| 零 | 全部，归零！ | Huihui | voice_rei.wav | 1028 ms | −2.6 dBFS | 42000 |
| 燎 | 一拳，破晓！ | Kangkang | voice_ryo.wav | 1200 ms | −2.6 dBFS | 42000 |
| 朔夜 | 起风了！ | Kangkang | voice_saku.wav | 786 ms | −2.6 dBFS | 40200 |
| 紫苑 | 收刀。 | Yaoyao | voice_shion.wav | 931 ms | −2.6 dBFS | 47500 |
| 比奈 | 星雨降临！ | Yaoyao | voice_hina.wav | 975 ms | −2.6 dBFS | 37100 |

1.3.2 采用原速 `pitch_q16 = 65536`，仅紫苑的“收刀”略微提速至 73900，让出最后的收鞘声。朔夜音节短，靠轻快上扬的声调和两次近距离回声与燎区分。燎降低音区并增加低中频饱和。紫苑尾音压低并带较长的冷色混响。比奈用了更高的声区和明亮的短反射。零与燎的两段式台词使用 SSML 独立断句，给落字留出空隙。

## 重新生成

在游戏工程根目录执行，依赖 Windows 自带的 Windows PowerShell、三个已安装的 zh-CN 声线，以及 Python 的 NumPy 和 SciPy。合成脚本使用 `Windows.Media.SpeechSynthesis`，不会修改注册表。语音组件版本不同可能改变字音和时长，重新生成后应试听。

```powershell
python -B tools/cast_voice.py
python -B tools/cast_voice.py --check
```

- 完整执行会写入 `res/audio/voice_*.wav`。原始合成和五人连续试听放在 `build/cast-voice/`，试听文件为 `cast.wav`。
- `--reuse` 直接读取上次生成的五段原始语音，只重做后期处理。
- `--check` 只读取成品，检查格式、片长、文件体积、峰值和均方根电平。

本次人工试听用连续片段和逐句音频进行。紫苑的“收刀”和“收到”接近，场景里的刀光与动作有助于理解。星雨的三组读法中，“星雨降临”在短片段里更易听清。
