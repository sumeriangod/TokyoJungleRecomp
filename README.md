# Tokyo Jungle Recomp

<p align="center"><a href="https://recomplauncher.com/game/tokyojunglerecomp"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

A native Windows port of **Tokyo Jungle** (PS3, 2012), made by **static recompilation** with
[ps3recomp](https://github.com/sp00nznet/ps3recomp). The game's PowerPC code (PPU) and its 18 SPU
programs are translated to C/C++ and compiled on your PC. A native runtime stands in for the PS3's
system software, sound and input, and the PS3's graphics (RSX) run on Direct3D 12. Nothing is
emulated at run time.

![Tokyo Jungle running natively, the title screen](assets/title-screen.gif)

- **Both PSN releases**: North America and Europe, with the European release's 13 languages
  (Italian, French, German, Spanish...) and a language choice for both
- **60 FPS, 2K and 4K**, with SMAA or FXAA smoothing and an FPS counter
- **PC controls**: keyboard, mouse buttons, Xbox and PlayStation controllers, remappable in the
  game; menus show your keys instead of PS3 buttons
- **Safer saves**: a save that fails keeps the previous one
- **Built with a double-click**: the launcher builds the game from your copy with the tools in the zip

Tokyo Jungle was a digital-only PS3 exclusive whose studios are gone, and the PS3 store is closing.
This project started as a fork of [SilvioDiaz/tokyojungle](https://github.com/SilvioDiaz/tokyojungle),
the port started by [sp00nznet](https://github.com/sp00nznet), and is now developed on its own: see
[Credits](#credits).

> **Made with AI.** This project's changes (the European release, the launcher, 4K, the in-game options,
> SMAA and the build) were written by an AI agent (Claude), directed and play-tested by a person.

> **You need your own copy of the game.** This repository contains no game data: no code, assets,
> text or license files from Tokyo Jungle. You point the launcher at your own copy, and everything
> made from it is generated on your machine.

## Play it

You need Windows 10/11 (64-bit), about 10 GB free, and **your own copy** of Tokyo Jungle with its
license file (`.rap`): the North American (`NPUA80523`) or the European (`NPEA00275`) PSN release,
v1.00 (without the 1.01 update).

Download `TokyoJungle-Recomp-<version>-Windows-x64.zip` from the
[latest release](https://github.com/sumeriangod/TokyoJungleRecomp/releases/latest) and unzip it in a
new folder. Then:

1. **Start `TokyoJungle.exe`.**
2. **Game folder:** choose your extracted game, the folder with `PARAM.SFO` and `USRDIR` inside.
   The launcher tells you which release it is.
3. **License:** the launcher finds your `.rap` in the game folder, the folder above it, next to
   `TokyoJungle.exe`, or in RPCS3 if you play the game there (see
   [Troubleshooting](#troubleshooting)); otherwise add it with the button:
   `UP9000-NPUA80523_00-TOKYOJUNGLE00001.rap` (North America) or
   `EP9000-NPEA00275_00-00000020120613AR.rap` (Europe).
4. **Build the game** and wait. The first build takes **5–30 minutes**; the window shows the step
   it is on. When it's done, the normal [launcher window](#the-launcher) appears: pick the
   resolution and press **Play**.

**Updates:** unzip a new release over the old one. Its `TokyoJungle.exe` sees that the game was
built from an older version and shows the setup screen again: press **Build the game**. Your saves
and settings stay.

**With [RecompLauncher](https://recomplauncher.com):** install Tokyo Jungle Recomp there and pick your
game folder (put the `.rap` inside it). The launcher runs the same build on its setup screen, and Play
opens the game's own launcher window. In RecompLauncher's big-picture mode the game starts straight
away in full screen, with the choices last saved in that window.

**If something goes wrong,** press **Build log** (a build problem) or **Logs** (a game problem), and
see [Troubleshooting](#troubleshooting). Still stuck?
[Open an issue](https://github.com/sumeriangod/TokyoJungleRecomp/issues/new/choose) and attach the
log: `build.log` for the build, the files that **Logs** opens for the game.

<details>
<summary><b>What the build does</b></summary>

1. Uses the tools that come in the zip (`tools\`): the [zig](https://ziglang.org) C/C++ compiler,
   Python, CMake, Ninja and FFmpeg (for the movies). Nothing is installed and no administrator
   permission is needed.
2. Takes this project and ps3recomp (at the commit this port was made for, with the port's
   patches) from the zip's `source\`.
3. Decrypts `EBOOT.BIN` and `tj.edat` with **your** `.rap` through RPCS3. An existing RPCS3 install
   is used if found; otherwise, or if it can't decrypt them, the latest portable build is downloaded
   from the [official RPCS3 releases](https://github.com/RPCS3/rpcs3-binaries-win) and checked by SHA-256.
   From RecompLauncher only that downloaded copy is used, and the decrypted `tj.edat` goes in
   `engine\`: your game folder isn't changed.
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

Until the game is built, `TokyoJungle.exe` shows the setup screen of [Play it](#play-it). Then it
opens a window before the game, with your copy's own `PIC1.PNG` art on top:

| Option | Choices |
|---|---|
| **Resolution** | 1280×720 (the PS3's, lighter) · 2560×1440 (2K, sharper; on a 1080p screen it acts as supersampling) · 3840×2160 (4K, full screen; listed only on a monitor with at least 3840×2160 pixels). See [Resolution and smoothing](#resolution-and-smoothing). |
| **Display** | Window · Full screen (any monitor) |
| **Language** | The languages your copy has: English, French, Spanish, Portuguese (North America); English, French, German, Italian, Spanish, Dutch, Portuguese, Russian, Finnish, Swedish, Danish, Norwegian, Polish (Europe). Starts on your Windows language when the game has it. |
| **Show the FPS counter** | Frames per second in the top-left corner. In the game, **F1** (Options) turns it on and off too; both places keep the same choice. |
| **Skip the intro** | Goes straight to the title screen, without the logos and the title animation. Also in the game's Options (**F1**). |
| **Start the game directly next time** | Skips the window. Hold **Shift** while opening it to see the window again. |
| **Saves** · **Logs** | Open the saves folder (`engine\savedata`) and the logs of the last session (`logs\`). |
| **DLC** | Adds DLC you own to the game. See [DLC](#dlc). |

Enter plays, Esc quits, Tab moves between the buttons.

Command line (handy for Steam shortcuts): `-play` uses the saved choice, `-2k` forces 2560×1440,
`-4k` forces 3840×2160 full screen (on a 4K monitor), `-fullscreen` forces full screen.

### DLC

The game's DLC animals and items work if you have them: press **DLC** in the launcher and pick the
`.pkg` files (several at once is fine). Each one needs **its own license** next to it: the `.rap` with
the DLC's name, such as `UP9000-NPUA80523_00-DLC1000000000080.rap`. The launcher decrypts them with
RPCS3, as the build does with the game, and puts them in `engine\dlc`; your game folder isn't changed
and nothing is recompiled. You only need to do this once. A North American DLC works in the European
game too.

The animals added show up without a padlock in Survival. Tested with one DLC, Homo Erectus: the other
20 go through the same check in the game's code. To take a DLC out, delete its file from `engine\dlc`.

With RecompLauncher, hold **Shift** while starting the game to see the window with the **DLC** button.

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

**Monitors that aren't 16:9** (ultrawide, 16:10): in play the game shows more of the city instead of
stretching the picture, and the bars, text and minimap keep their shape. Menus, films, the map and
the animal choice stay 16:9 with black bars. To go back to the stretched picture, turn **Wide view**
off in the Options (**F1**).

**No DLSS or FSR:** the game is light (4K plays smoothly on the PC it was tested on), and DLSS and
FSR 2/3 need data a PS3 game doesn't produce, such as how each pixel moves between frames.

![Grass at the PS3's 720p (left) and in 2K mode (right)](assets/grass-720p-vs-2k.png)

*Left: the PS3's 720p. Right: 2K mode.*

## Controls

Keyboard, mouse buttons, Xbox-style controllers and PlayStation ones (DualSense and DualShock 4, over
USB or Bluetooth) all work. Press **F2** in game (or **Back + Start** on a controller) to change any
key or button; changes save to `engine\controls.ini` and apply right away.

**F1** opens the in-game Options: photo mode, bring back a save, FPS counter, smoothing (off, FXAA or
SMAA), wide view, button prompts, vibration, volume, skip intro and Quit to desktop. Changes apply at
once and are remembered (`launcher.ini`).

**Photo mode** (F1, while you are playing) stops the world, hides the bars and text and frees the camera:
sticks to move and look, L2/R2 down and up, L1/R1 zoom, Square to go faster, Circle to leave. Triangle
saves a PNG in the `Tokyo Jungle` folder of your Windows Pictures, at the resolution picked in the
launcher and without the FPS counter.
The Options page names the keys or buttons you are using (to save: V on the keyboard, Y on an Xbox
controller).

**Save backups:** the game copies your save to `engine\savedata-backups` at every start and after every
save, and keeps the last ten copies and one for each of the last seven days you played. To get one back,
pick its date in F1 > **Bring back a save** and start the game again.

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
the real pad often isn't in the first slot). To quit, close the window, press Alt+F4 or pick
Quit to desktop in the Options (F1, press it twice); a save in progress finishes first.

On a PlayStation controller, A, B, X and Y are Cross, Circle, Square and Triangle, LB/RB are L1/R1,
LT/RT are L2/R2, Back is Create (Share) or the touchpad and Start is Options. With both kinds of
controller connected, the one you used last counts.

The game shows the buttons you are using: your PC keys with keyboard and mouse, A, B, X, Y, LB, RB...
with an Xbox controller, and the original PS3 buttons with a PlayStation one. F1 > Button prompts
set to PS3 always keeps the original ones. The pause menu's own Controls page still draws a PS3 pad.

![The game's PS3 button prompts and the PC key prompts that replace them](assets/pc-key-prompts.png)

![The in-game Controls screen](assets/controls-screen.jpg)

## Troubleshooting

| Problem | What to do |
|---|---|
| The build stops with an error | Press **Build log** and read its last lines. Press **Build the game** again after fixing it; finished steps are skipped. |
| "the license is missing" | Put your `.rap` in the game folder, or add it with the button. If you play the game on RPCS3, RPCS3 keeps it in its `dev_hdd0\home\00000001\exdata` folder; the launcher finds it there by itself when RPCS3 is in `C:\Emulator\PS3`, `Program Files\RPCS3` or Scoop, or has a shortcut named RPCS3 on the Desktop or in the Start menu. |
| "has no USRDIR\EBOOT.BIN and PARAM.SFO" | Choose the extracted game folder itself, the one with `PARAM.SFO` and `USRDIR` inside. |
| "RPCS3 did not decrypt the EBOOT" | The `.rap` isn't this copy's license (`UP9000-NPUA80523_00-TOKYOJUNGLE00001` or `EP9000-NPEA00275_00-00000020120613AR`). |
| "the decrypted EBOOT is not the supported one" | A different game version: only v1.00 of `NPUA80523` or `NPEA00275` is supported, without the 1.01 update. |
| "needs its license" when adding a DLC | Put the `.rap` it names in the same folder as the `.pkg`. If you play on RPCS3, it is in RPCS3's `dev_hdd0\home\00000001\exdata` folder. |
| Movies are skipped | `engine\ffmpeg.exe` is missing; build again with `TokyoJungle.exe --rebuild`. |
| The controller does nothing | Click the game window once (input only goes to the focused window). |
| Anything else | Logs of the last session are in `logs\stdout.log` and `logs\stderr.log`; [open an issue](https://github.com/sumeriangod/TokyoJungleRecomp/issues/new/choose) with them. |

To rebuild from scratch, start `TokyoJungle.exe --rebuild` (from a command line or a shortcut).

## Status

**Playable.** Windows only.

| Feature | Status |
|---|---|
| Survival mode | Played start to finish: a **102-year run** (about 2 hours) with no crash or freeze |
| Frame rate | **60 FPS**, including big fights |
| Movies, player and animal models, menus, sound, PC controls | Work in builds made by the launcher |
| North American release (`NPUA80523`, PSN) | Supported, tested |
| European release (`NPEA00275`, PSN) | Supported, tested |
| Japanese disc (`BCAS20219`) | Not supported |
| Story mode, save and reload across sessions, local 2-player | Not checked yet |
| Steam Deck / Proton | Not tested |

![The game's Stats screen after the run: Max years survived 102](assets/stats-102-years.jpg)

## How it works

```
EBOOT.BIN ──RPCS3 + your .rap──► EBOOT.ELF
    │
    ├── PPU code ──ppu_lifter──► C++ (≈7,900 functions)  ┐
    └── 18 SPU programs ──spu_lifter──► C                ├─► zig (clang) ─► tokyojungle.exe
                       ps3recomp runtime (HLE OS, RSX → D3D12, audio, input) ┘
```

1. **Recompile.** The game's PowerPC (PPU) and SPU code is translated to C/C++.
2. **Build.** That code is compiled into a native x86-64 program together with the
   [ps3recomp](https://github.com/sp00nznet/ps3recomp) runtime, which reimplements the PS3's
   operating system, graphics, sound and input.
3. **Play.** The result is an ordinary Windows program that reads the game's data from your copy.

More in [docs/ABOUT.md](docs/ABOUT.md).

<details>
<summary><b>What this project adds to the build</b></summary>

Building from the original instructions failed on a clean machine, because the port was made with
newer ps3recomp tools and steps than they listed. This project scripts all of it:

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
- Quit to desktop: `patches/ps3recomp/tj-quit.patch` adds it to the Options page. It asks for a
  second press, then closes the window like Alt+F4.
- Decrypted tj.edat elsewhere: `patches/ps3recomp/tj-edat-file.patch` reads the game's `tj.edat` from
  `TJ_EDAT_FILE` when it is set. The launcher sets it to `engine\tj.edat` when a RecompLauncher build
  left it there, so that build never writes into the player's game folder.
- PlayStation controllers: `patches/ps3recomp/tj-pad-sony.patch` reads DualSense and DualShock 4 pads
  through Windows' HID (no driver or library) and hands them to the game as Xbox ones. Cut down from
  `pad_hid_sony.c` in [JonathanDC64/ps3recomp](https://github.com/JonathanDC64/ps3recomp) (MIT).
- Button prompts: `patches/ps3recomp/tj-xbox-prompts.patch` adds the Xbox buttons, drawn on the game's own
  button pictures, and covers every language of both releases (before, only the PC keys, and only in
  the pictures of the American English copy). `src/tj_prompt_text.cpp` does the same in the text.
- Skip intro: `patches/ps3recomp/tj-skip-intro.patch` adds it to the Options page, and
  `tj_title_skip_intro` in `src/tj_crt_overrides.cpp` takes the title straight to the step the game
  itself uses when a button is pressed after the logos.
- Wide view, photo mode, save backups, full-strength small motor and no PlayStation Network question after
  a run: `patches/ps3recomp/tj-extras.patch`, `src/tj_photo.cpp`, `src/tj_backup.cpp` and the
  `EXTRA_SITES` hooks in `scripts/post_lift.py`, adapted from kannibalk1w1's port (MIT). The
  frame stays 1280x720 times the scale: the game's camera sees more and the flat pictures are squeezed,
  so that the window's stretching gives both the right shape.

</details>

## Building

The launcher's build ([Play it](#play-it)) is the normal way. These are the steps it runs, by hand.
You need CMake, Ninja, LLVM (clang-cl), Visual Studio 2022 Build Tools and Python 3.10+, plus the
decrypted `EBOOT.ELF` and `PARAM.SFO` of your copy.

```bash
git clone https://github.com/sp00nznet/ps3recomp.git
git clone https://github.com/sumeriangod/TokyoJungleRecomp.git tokyojungle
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
git apply ../tokyojungle/patches/ps3recomp/tj-quit.patch
git apply ../tokyojungle/patches/ps3recomp/tj-edat-file.patch
git apply ../tokyojungle/patches/ps3recomp/tj-pad-sony.patch
git apply ../tokyojungle/patches/ps3recomp/tj-xbox-prompts.patch
git apply ../tokyojungle/patches/ps3recomp/tj-skip-intro.patch
git apply ../tokyojungle/patches/ps3recomp/tj-extras.patch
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

## Repository layout

| Path | Contents |
|---|---|
| `src/` | the game-specific runtime code: entry point, HLE glue, overrides, the save transactions |
| `scripts/` | the recompile steps, the full build (`tj_build_all.ps1`) and the release zip (`make_release.ps1`) |
| `patches/ps3recomp/` | this port's changes to ps3recomp, applied in order by the build |
| `tools/launcher/` | the launcher (`TokyoJungle.exe`) |
| `third_party/` | libraries with their own licenses (SMAA) |
| `tests/` | native tests and analysis scripts |
| `docs/`, `assets/` | documentation, game file hashes, screenshots and the icon |

Never commit game files or anything made from them: the decrypted EBOOT, `tj.edat`, the `.rap`,
`generated/` or a built `engine` folder.

## Credits

- **Original port and ps3recomp:** [sp00nznet](https://github.com/sp00nznet).
- **Renderer, 60 FPS and 2K, pacing, stability and controls** (August–October 2026), play-tested
  by [LasVola](https://github.com/LasVola).
- **Automatic build, launcher and build fixes:** [Silvio Diaz](https://github.com/SilvioDiaz).
- **Save transactions** (a failed save keeps the previous one; `src/tj_savedata_transaction.cpp`,
  `docs/SAVEDATA-TRANSACTIONS.md`): [MatyMeatBoy](https://github.com/MatyMeatBoy).
- **Wide view, photo mode, save backups** and two fixes (vibration, no PlayStation Network question) come
  from [kannibalk1w1](https://github.com/kannibalk1w1/TokyoJungle-Linux)'s port (MIT), adapted to this one.
- **This project** (European release and languages, new launcher, 4K, FPS counter, in-game options,
  SMAA): [sumeriangod](https://github.com/sumeriangod).
- Movies are decoded with [FFmpeg](https://ffmpeg.org); decryption uses [RPCS3](https://rpcs3.net).
  Neither is included in this repository.
- Anti-aliasing: [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez, Jose I. Echevarria,
  Belen Masia, Fernando Navarro and Diego Gutierrez.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Sony, Japan Studio or
Crispy's. **Tokyo Jungle** is a trademark of Sony Interactive Entertainment. **No game data is
included, and none must be shared:** every player builds from their own legally owned copy. Don't
upload the built `engine` folder, `EBOOT.ELF` or anything in `generated/`; they are made from the
game.

## License

Tokyo Jungle Recomp is licensed under the [MIT License](LICENSE).

It builds on code under other licenses, which keep their own terms:

- [ps3recomp](https://github.com/sp00nznet/ps3recomp) (MIT), which the build takes at a pinned commit
  and patches with `patches/ps3recomp/`
- [SMAA](https://github.com/iryoku/smaa) (MIT, `third_party/smaa/LICENSE.txt`)

The release zip lists the tools it ships with their licenses in `THIRD-PARTY.txt`. The license
covers this project's own code only. It grants no rights to Sony's game, code or assets, or to
anything generated from your copy.

<div align="center">

**Let's keep Tokyo Jungle alive.**

</div>
