# Music provenance

The MP3s produced by `tools/render_music.py` use the unmodified MIDI tracks in the official Freedoom Phase 1 0.13.0 IWAD. See the upstream `COPYING.txt` and `CREDITS-MUSIC.txt` for the BSD license and track authors. [Freedoom 0.13.0](https://github.com/freedoom/freedoom/releases/tag/v0.13.0)

The local render uses FluidSynth 2.2.5, FFmpeg 4.4.2 and the TimGM6mb SoundFont from Ubuntu `timgm6mb-soundfont` 1.3-5. TimGM6mb is licensed under GPL-2.0, copyright 2004 Tim Brechbill and 2010 David Bolton. [TimGM6mb package copyright](https://metadata.ftp-master.debian.org/changelogs/main/t/timgm6mb-soundfont/timgm6mb-soundfont_1.3-5_copyright)

Run the render on a host with FluidSynth and an FFmpeg build that includes libmp3lame. On Windows the script runs those tools through WSL. Pass `--fluidsynth` to use a staged executable or wrapper and `--ffmpeg` to select an explicit encoder.

```sh
python tools/render_music.py --soundfont /usr/share/sounds/sf2/TimGM6mb.sf2
```

The script extracts the `D_*` MIDI lumps, renders them at 24 kHz, and places 48 kbps mono MP3s in `music/`. Game tracks keep their original names and looping settings. The timbre comes from the selected SoundFont. TimGM6mb uses its standard drum kit when a track selects an unavailable percussion program.
