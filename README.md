<div align="center">

# Tokyo Jungle Recomp

**Tokyo Jungle (PS3, 2012) as a native Windows program. No emulator.**

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

[**Download**](../../releases/latest) · [Quick start](#quick-start) · [Controls](#controls) · [How it works](#how-it-works)

![Tokyo Jungle running natively, the title screen](assets/title-screen.gif)

</div>

Tokyo Jungle was a digital-only PS3 exclusive whose studios are gone, and the PS3 store is closing.
This project turns the game's own PS3 code into a Windows program with
[ps3recomp](https://github.com/sp00nznet/ps3recomp). **No game data is included:** you build it
from your own copy, with a double-click.

This fork of [SilvioDiaz/tokyojungle](https://github.com/SilvioDiaz/tokyojungle) adds the
**European release** with its 13 languages (Italian, French, German, Spanish...), a language choice
for both releases, **4K** on 4K monitors, an **FPS counter**, safer saves and a new launcher.

## Quick start

You need Windows 10/11 (64-bit), about 10 GB free, and **your own copy** of Tokyo Jungle with its
license file: the North American (`NPUA80523`) or the European (`NPEA00275`) PSN release, v1.00
(without the 1.01 update).

1. Unzip the release zip (from the Releases page) in a new folder and open **`TokyoJungle.exe`**.
2. **Game folder:** choose your extracted game, the folder with `PARAM.SFO` and `USRDIR` inside.
   The launcher tells you which release it is.
3. **License:** the launcher finds your `.rap` in the game folder, the folder above it or next to
   `TokyoJungle.exe`; otherwise add it with the button:
   `UP9000-NPUA80523_00-TOKYOJUNGLE00001.rap` (North America) or
   `EP9000-NPEA00275_00-00000020120613AR.rap` (Europe).
4. Press **Build the game** and wait. The first build takes **5–30 minutes**; the window shows the
   step it is on. When it's done, the normal launcher window appears: pick the resolution and play.

That's it. If something goes wrong, **Build log** opens the full log (`build.log` in the same folder).
Still stuck, or a problem in the game? [Open an issue](../../issues/new/choose) and attach the log:
`build.log` for the build, the files that **Logs** opens for the game.

**Updates:** unzip a new release over the old one. Its `TokyoJungle.exe` sees that the game was
built from an older version and shows the setup screen again: press **Build the game**. Your saves
and settings stay.

**With [RecompLauncher](https://recomplauncher.com):** install Tokyo Jungle Recomp there and pick your
game folder (put the `.rap` inside it). The launcher runs the same build on its setup screen, and Play
opens the game's own launcher window (below). In RecompLauncher's big-picture mode the game starts
straight away in full screen, with the choices last saved in that window.

<details>
<summary><b>What the build does</b></summary>

1. Uses the tools that come in the zip (`tools\`): the [zig](https://ziglang.org) C/C++ compiler,
   Python, CMake and Ninja. Nothing is installed and no administrator permission is needed; only
   FFmpeg (for the movies) is installed with `winget` if your PC doesn't have it.
2. Takes this project and ps3recomp (at the commit this port was made for, with the port's
   patches) from the zip's `source\`.
3. Decrypts `EBOOT.BIN` and `tj.edat` with **your** `.rap` through RPCS3. An existing RPCS3 install
   is used if found; otherwise the portable build is downloaded from the
   [official RPCS3 releases](https://github.com/RPCS3/rpcs3-binaries-win) and checked by SHA-256.
   The decrypted EBOOT must match the tested one byte for byte
   ([hashes](docs/GAME_INPUT_HASHES.md)).
4. Recompiles the PS3 code (PPU) and the 18 SPU programs to C, then compiles everything.
5. Leaves `TokyoJungle.exe` (launcher) and `engine\` (the game) in your folder.

The `.build` folder and `source\tokyojungle\generated`, `source\tokyojungle\build-zig` are only
needed to rebuild; you can delete them.
Your extracted game folder is left as it was, except `USRDIR\data\tj.edat`, which is replaced by
its decrypted contents (the original is kept as `tj.edat.original`).

</details>

## The launcher

Until the game is built, `TokyoJungle.exe` shows the setup screen of the [Quick start](#quick-start).
Then it opens a window before the game, with your copy's own `PIC1.PNG` art on top:

| Option | Choices |
|---|---|
| **Resolution** | 1280×720 (the PS3's, lighter) · 2560×1440 (2K, sharper; on a 1080p screen it acts as supersampling) · 3840×2160 (4K, full screen; listed only on a monitor with at least 3840×2160 pixels). See [Resolution and smoothing](#resolution-and-smoothing). |
| **Display** | Window · Full screen (any monitor) |
| **Language** | The languages your copy has: English, French, Spanish, Portuguese (North America); English, French, German, Italian, Spanish, Dutch, Portuguese, Russian, Finnish, Swedish, Danish, Norwegian, Polish (Europe). Starts on your Windows language when the game has it. |
| **Show the FPS counter** | Frames per second in the top-left corner. In the game, **F1** (Options) turns it on and off too; both places keep the same choice. |
| **Start the game directly next time** | Skips the window. Hold **Shift** while opening it to see the window again. |
| **Saves** · **Logs** | Open the saves folder (`engine\savedata`) and the logs of the last session (`logs\`). |

Enter plays, Esc quits, Tab moves between the buttons.

Command line (handy for Steam shortcuts): `-play` uses the saved choice, `-2k` forces 2560×1440,
`-4k` forces 3840×2160 full screen (on a 4K monitor), `-fullscreen` forces full screen.

![Grass at the PS3's 720p (left) and in 2K mode (right)](assets/grass-720p-vs-2k.png)

*Left: the PS3's 720p. Right: 2K mode.*

### Resolution and smoothing

The game draws at the PS3's 1280×720 multiplied by a whole number: ×1 (1280×720), ×2 (2560×1440)
or ×3 (3840×2160). That's why there is no 1920×1080: it would be ×1.5, which the renderer can't do.

| Your screen | Pick | Why |
|---|---|---|
| 1080p | 2560×1440 | Drawn at 1440p and shrunk to your screen (supersampling): sharper than a plain 1080p image. |
| 1440p | 2560×1440 | Your screen's own resolution. |
| 4K | 3840×2160 | Full screen, one game pixel per screen pixel. |
| Any, with a weak graphics card (e.g. a laptop's integrated graphics) | 1280×720 | The lightest; in full screen Windows stretches it to fill the monitor. |

**4K only on 4K monitors:** the renderer can't shrink a 4K image to a smaller screen yet, so the
launcher lists 3840×2160 only when your monitor has at least that many pixels.

**Smoothing** (in the game, **F1**): Off, FXAA or **SMAA** (the default). Both soften jagged edges;
SMAA keeps more detail than FXAA. They replace the PS3's own anti-aliasing (MLAA), which the port
skips because it was the slowest part of each frame.

**No DLSS or FSR:** the game is light (4K plays smoothly on the PC it was tested on), and DLSS and
FSR 2/3 need data a PS3 game doesn't produce, such as how each pixel moves between frames.

## Status: playable

- **Survival mode works start to finish.** A full **102-year run** (about 2 hours) was played with
  no crash or freeze.
- **60 FPS**, including big fights.
- **Movies, player and animal models, menus, sound and PC controls** work in builds made by the
  launcher.
- **Still to check:** Story mode, save and reload across sessions, local 2-player, and Steam Deck /
  Proton.

![The game's Stats screen after the run: Max years survived 102](assets/stats-102-years.jpg)

## Controls

Keyboard, mouse buttons and Xbox-style controllers all work. Press **F2** in game (or
**Back + Start** on a controller) to change any key or button; changes save to
`engine\controls.ini` and apply right away. Menus show your PC keys instead of PS3 buttons.

**F1** opens the in-game Options: FPS counter, smoothing (off, FXAA or SMAA), keyboard prompts,
vibration and volume. Changes apply at once and are remembered (`launcher.ini`).

| Action | Keyboard | Controller |
|--------|----------|------------|
| Move | W A S D | Left stick |
| Dodge | Arrow keys | Right stick |
| Jump | Space or Z | A |
| Eat / mark / carry | F | B |
| Claw attack | E | X |
| Pack: fight / decoy | V | Y |
| Creep / Bite | Left Ctrl / Left Shift | LB / RB |
| Roar | Caps Lock | Right stick click |
| Pack commands | 1 | LT |
| Pause, map / Info | Enter / Backspace | Start / Back |
| Items, menus | Numpad 8 / 2 / 4 / 6 | D-pad |

The first connected controller is player 1, whatever slot Windows gives it (with Steam open,
the real pad often isn't in the first slot). To quit, close the window; a save in progress
finishes first.

![The in-game Controls screen](assets/controls-screen.jpg)

## Troubleshooting

| Problem | What to do |
|---|---|
| The build stops with an error | Press **Build log** and read its last lines. Press **Build the game** again after fixing it; finished steps are skipped. |
| "has no USRDIR\EBOOT.BIN and PARAM.SFO" | Choose the extracted game folder itself, the one with `PARAM.SFO` and `USRDIR` inside. |
| "RPCS3 did not decrypt the EBOOT" | The `.rap` isn't this copy's license (`UP9000-NPUA80523_00-TOKYOJUNGLE00001` or `EP9000-NPEA00275_00-00000020120613AR`). |
| "the decrypted EBOOT is not the supported one" | A different game version: only v1.00 of `NPUA80523` or `NPEA00275` is supported, without the 1.01 update. |
| Movies are skipped | `engine\ffmpeg.exe` is missing; build again with `TokyoJungle.exe --rebuild`. |
| The controller does nothing | Click the game window once (input only goes to the focused window). |
| Anything else | Logs of the last session are in `logs\stdout.log` and `logs\stderr.log`. |

To rebuild from scratch, start `TokyoJungle.exe --rebuild` (from a command line or a shortcut).

## How it works

```
EBOOT.BIN ──RPCS3 + your .rap──► EBOOT.ELF
    │
    ├── PPU code ──ppu_lifter──► C++ (≈7,900 functions)  ┐
    └── 18 SPU programs ──spu_lifter──► C                ├─► clang-cl ─► tokyojungle.exe
                       ps3recomp runtime (HLE OS, RSX → D3D12, audio, input) ┘
```

The game's PowerPC (PPU) and SPU code is translated to C/C++ and compiled into a native x86-64
program; the PS3's operating system, graphics, sound and input are reimplemented by the
[ps3recomp](https://github.com/sp00nznet/ps3recomp) runtime. More in
[docs/ABOUT.md](docs/ABOUT.md).

<details>
<summary><b>What this fork adds to the build</b></summary>

Building from the original instructions failed on a clean machine, because the port was made with
newer ps3recomp tools and steps than the README listed. This fork scripts all of it:

- `patches/ps3recomp/tj-build-fixes.patch`: ps3recomp fixes from after the pinned commit —
  the find_functions call-target pass; the SPU lifter's `bi $rN` classification, non-r0 link
  returns and `orbi`/`xorhi`/`xorbi` decoding (without it the player model renders as a spike);
  `find_spu_functions --raw` — plus the first connected XInput pad as player 1, full screen on
  any monitor, the real-hardware save-data callback error (new saves unlock the first Survival
  animals) and audio that reopens the Windows output when the device resets or changes and
  plays on 5.1/7.1 outputs (`TJ_AUDIO_CHANNELS=3..8` forces a channel count); and a GPU command
  reader that skips commands at an unmapped address instead of freezing the game
  (`TJ_TEST_GPU_HANG=1` forces one ~40 s in, to check).
- `src/tj_font_queue.cpp` (hook added by `scripts/post_lift.py`): the game's text thread could
  miss a request and leave old words on map labels; it now draws any request still queued.
- `scripts/tj_extract_spu_images.py`: the 18 SPU programs are inside `EBOOT.ELF`; they are cut out
  by fingerprint (no run-time capture needed). `scripts/tj_lift_spu.py` lifts them.
- `scripts/tj_split_fixups.py`: the parts of `gen_stubs.py` that still matter, for the lifter's
  split output.
- `scripts/fix_import_slots.py`: takes import names the NID database lacks from `src/main.cpp`
  (without `cellSailPlayerInitialize2` the movies show a white screen).
- `src/recomp_bridge.h`: room for all 554 HLE handlers (the limit was 512).
- `tools/launcher/launcher.c`: the launcher; `scripts/tj_build_all.ps1`: the build.
- The European release: `scripts/tj_region.py` and `src/tj_region.h` shift the port's hand-written
  North American addresses to the European EBOOT (same program, parts of the code and read-only
  data moved); `scripts/region_map.py check` verifies every one of them against both EBOOTs.
  The game's language is the PS3 system language the launcher passes (`TJ_SYSTEM_LANGUAGE`,
  read by `cellSysutilGetSystemParamInt`; `patches/ps3recomp/tj-region.patch`).
- 4K: `patches/ps3recomp/tj-render-4k.patch` lets the renderer use 3x (3840×2160) when it plays full
  screen on a monitor with at least that many pixels, where no downscale is needed.
- FPS counter: `patches/ps3recomp/tj-fps-osd.patch` draws it through the Controls screen's
  overlay path and adds it to the in-game Options page (F1), which saves it to the launcher's
  `launcher.ini` (`TJ_SHOW_FPS`, `TJ_OPTIONS_FILE`).
- In-game options: `patches/ps3recomp/tj-options.patch` puts Options on F1 and Controls on F2
  (F1 opens the options in the other recomps too) and adds smoothing (FXAA), keyboard prompts,
  vibration and master volume, kept in `launcher.ini` under `[game]`.
- SMAA: `patches/ps3recomp/tj-smaa.patch` adds it as the third Smoothing choice (the default),
  using the official SMAA in `third_party/smaa`; `CMakeLists.txt` turns `SMAA.hlsl` into a C array
  for the renderer. If SMAA cannot start, the game falls back to FXAA.

</details>

<details>
<summary><b>Manual build (for developers)</b></summary>

The steps the build runs, by hand. You need CMake, Ninja, LLVM (clang-cl), Visual Studio 2022
Build Tools and Python 3.10+, plus the decrypted `EBOOT.ELF` and `PARAM.SFO` of your copy.

```bash
git clone https://github.com/sp00nznet/ps3recomp.git
git clone <this repository> tokyojungle
cd ps3recomp && git checkout d7fff845aca42b5083791801a01d150f5f0ec18c
git apply ../tokyojungle/patches/ps3recomp/ps3recomp-tokyojungle-2026-10-17.patch
git apply ../tokyojungle/patches/ps3recomp/tj-build-fixes.patch
git apply ../tokyojungle/patches/ps3recomp/tj-region.patch
git apply ../tokyojungle/patches/ps3recomp/tj-render-4k.patch
git apply ../tokyojungle/patches/ps3recomp/tj-fps-osd.patch
git apply ../tokyojungle/patches/ps3recomp/tj-savedata-atomic.patch
git apply ../tokyojungle/patches/ps3recomp/tj-zig.patch
git apply ../tokyojungle/patches/ps3recomp/tj-options.patch
git apply ../tokyojungle/patches/ps3recomp/tj-smaa.patch
cd ../tokyojungle
pip install -r requirements.txt
cp /path/to/EBOOT.ELF /path/to/PARAM.SFO input/
export TJ_REGION=EU   # only for the European release (NPEA00275); also add -DTJ_REGION=EU to cmake
python scripts/analyze.py
python scripts/fix_import_slots.py
python scripts/tj_split_fixups.py
python scripts/tj_extract_spu_images.py
python scripts/tj_lift_spu.py
python -I scripts/fuse_spu_loops.py --apply
cmake -B build-clang -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
cmake --build build-clang
```

Run it with `scripts\launch_tokyojungle.ps1 -Run -Recommended -GameData <game folder>`
(add `-RenderScale 2 -DisplayVBlank -PresentPhase` for 2K). Movies need `ffmpeg.exe` next to
`tokyojungle.exe` or on `PATH`, and the decrypted `tj.edat` in place of the encrypted one.

Tested game files (SHA-256 and the Redump disc they came from):
[docs/GAME_INPUT_HASHES.md](docs/GAME_INPUT_HASHES.md).
More: [docs/TESTING.md](docs/TESTING.md) (play-test log), [docs/HISTORY-2026-09.md](docs/HISTORY-2026-09.md).

</details>

| Region | ID | Format | Supported |
|--------|----|--------|-----------|
| NA (Digital) | NPUA80523 | PSN | **Yes (tested)** |
| EU (Digital) | NPEA00275 | PSN | **Yes (tested: Italian, Survival)** |
| JP (Disc) | BCAS20219 | Blu-ray | No |

## Credits and legal

- **Original port and ps3recomp:** [sp00nznet](https://github.com/sp00nznet).
- **Renderer, 60 FPS and 2K, pacing, stability and controls** (August–October 2026), play-tested
  by [LasVola](https://github.com/LasVola).
- **Automatic build, launcher and build fixes:** [Silvio Diaz](https://github.com/SilvioDiaz).
- **Save transactions** (a failed save keeps the previous one; `src/tj_savedata_transaction.cpp`,
  `docs/SAVEDATA-TRANSACTIONS.md`): [MatyMeatBoy](https://github.com/MatyMeatBoy).
- **This fork** (European release and languages, new launcher, 4K, FPS counter):
  [sumeriangod](https://github.com/sumeriangod).
- Movies are decoded with [FFmpeg](https://ffmpeg.org); decryption uses [RPCS3](https://rpcs3.net).
  Neither is included in this repository.
- Anti-aliasing: [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez, Jose I. Echevarria,
  Belen Masia, Fernando Navarro and Diego Gutierrez (MIT, `third_party/smaa/LICENSE.txt`).

The code here is MIT licensed ([LICENSE](LICENSE)). **No game data is included, and none must be
shared:** every player builds from their own legally owned copy. Don't upload the built `engine`
folder, `EBOOT.ELF` or anything in `generated/`; they are made from the game.
**Tokyo Jungle** is a trademark of Sony Interactive Entertainment. This project is not affiliated
with Sony, Japan Studio or Crispy's.

<div align="center">

**Let's keep Tokyo Jungle alive.**

</div>
