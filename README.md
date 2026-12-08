# Kizumichi - Nintendo 3DS port (engine milestone 1: visual novel)

A native C port of the Kizumichi / Fractured Cadence web build for 3DS homebrew
(`.3dsx`, runs from the Homebrew Launcher). This milestone covers the **story engine**.
Battles are stubbed - each encounter shows a screen and counts as a win (and "Skip battles" is on by default).

## What's implemented
- Title screen, Continue / New Game / Chapter Select / Characters (codex) / Settings
- Scene player: typewriter text with word-wrap and paging, speaker names, location banners,
  background crossfades, multi-step background sequences (cuts, fade-to-black/white),
  up to 3 portraits, music (streamed Ogg, crossfaded) and sound effects
- Backlog, Auto mode, Skip mode (read text only), pause menu, autosave + continue, per-scene "seen" tracking
- Character unlock toasts + codex
- All 29 story scenes from the web build (chapters 1-4 and the three interludes)

Not yet: battles (ATB + boss gimmicks), intro videos, camera pan/zoom effects (shown as crossfades), the world map.

## Controls
| | |
|---|---|
| A / tap text | advance |
| B | backlog |
| X / Y | auto mode / skip mode |
| hold R | fast-forward text you've already read |
| START | pause menu |

## Build (one output file)
The converted game data lives in `romfs/` and is embedded straight into the app, so the build produces a
single self-contained `kizumichi.3dsx` (about 45 MB). Nothing else to copy to the SD card.

- **GitHub (no local setup):** push this folder to a GitHub repo. The Actions workflow builds it; download
  `kizumichi.3dsx` from the run's *Artifacts*.
- **Locally:** install devkitPro with the `3ds-dev` group, then run `make`.

## Install
Copy `kizumichi.3dsx` to `sdmc:/3ds/` and launch it from the Homebrew Launcher. That's it.
The game creates `sdmc:/3ds/kizumichi/save.dat` for your save and settings.
Audio needs `dspfirm.cdc` dumped on the console (DSP1 homebrew app); without it the game runs silently.

## Re-generating the game data (optional)
`romfs/` is already filled in. Only if the web build changes: needs Python 3 + Pillow, ffmpeg (with libvorbis)
and Node.js, then
```
python3 tools/build_data.py "path/to/Kizumichi EXPERIMENTAL BUILDS"
```
(`--all-audio` also converts the music/SFX battles will need later; Old 3DS audio stutter: lower
`MUSIC_RATE` in the script and run with `--only audio`.)

## Data layout (inside `romfs/`)
`scn/*.scn` scripts, `enc/*.kv` encounter info, `codex.txt`, `bg|chr|ui/*.kimg` textures, `bgm|sfx/*.ogg` audio.

## Known risks
This was written without access to a 3DS or emulator; it compiles cleanly against the real libctru/citro2d
headers, and the converters and script parser were tested on the host, but it has not been run.
The most likely things to need a tweak on first run: texture orientation/colours in `img_load` (gfx.c),
and audio decoding speed on Old 3DS.
# kizumichi-3ds
# kizumichi-3ds
