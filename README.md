# Case West Recomp Forward

Play **Dead Rising 2: Case West** (Capcom / Blue Castle Games, 2010), the Xbox 360 exclusive
epilogue to Dead Rising 2, as a native program on Windows, Linux, the Steam Deck and Apple
Silicon Macs. Chuck Greene and Frank West break into the Phenotrans facility.

This is not an emulator: the game's code was translated ahead of time with
[XenonRecomp](https://github.com/hedge-dev/XenonRecomp) and
[XenosRecomp](https://github.com/hedge-dev/XenosRecomp), and runs on a purpose-built engine
with a Vulkan renderer.

**No game data is included**: you need your own copy. This project is not affiliated with, or
endorsed by, Capcom or Microsoft.

**There is no release of this version yet.** It is in development, and so far it has only been
tested on a Mac. To play today, [install the original v1.1.2](#how-to-install).

## Features

The **whole single-player game**, start to finish, with the Xbox 360's own audio, plus:

- **Your choice of resolution and frame rate.** Pick any size that fits your screen, and a frame
  cap from 30 to 480 fps or none. A new resolution applies without a restart.
- **More detail at a distance.** Zombie Detail shows zombies in full detail from further away than
  the Xbox did, and Shadow Bias keeps thin shadows that the original lost.
- **Ultrawide and 16:10 screens.** On 21:9, raise Field of View: the original view was made
  for 16:9.
- **Anti-aliasing**, at 2x unless you change it.
- **Subtitles** in English, French, Italian, Spanish, Japanese or Korean.

### New since v1.1.2

These are in the code here, but not in a download yet:

- **The freeze seen on Apple Silicon Macs has a fix**, still being tested over long sessions.
- **One settings menu**, the same in the launcher and in the game, with three tabs, a line of help
  for each setting and a reset to its default. It works with a mouse, keyboard or controller.
  In the game it is under **Help & Options**, then **Visuals**.
- **PlayStation and Nintendo buttons** in the menus and the game's prompts. The game recognizes the
  controller you connect, or you can choose the layout in the settings menu. Buttons work by
  position, so on a Nintendo controller B confirms and A goes back. The How to Play picture still
  shows an Xbox 360 controller.
- **A sharp launcher** on high-density screens. It no longer closes if you choose PLAY before
  installing the game.
- **Two texture bugs are fixed** that could draw an object with another one's picture.
- **Parts of the game's code that the translation had cut short** now run in full.

### Controls

- **Controllers** that SDL recognizes work, with vibration. v1.1.2 always shows Xbox buttons.
- **Keyboard and mouse**, with the Dead Rising 2 PC scheme: WASD to move, mouse to look,
  left-click attack, right-click aim, Space jump, E to use or pick up, Tab for the map, 1/3 to
  cycle items, arrow keys for the d-pad. Prompts follow whichever you touched last.
- **The photo camera on a keyboard**: hold right-click, press 2 or 3 to raise the camera, left-click
  to take the picture, and use 1/3 or the mouse wheel to zoom.

You can also change the keys with a `kbmap.txt` file beside the `assets` folder.
[The default map](runtime/cpu/kbm_default_map.h) shows the format.

## Where this comes from

**[wivi514](https://github.com/wivi514) made this port**, and nearly everything you see on
screen is their work. The
[original project](https://github.com/wivi514/Dead_Rising_2_Case_West_Xenon_Recomp) ended at
v1.1.2 in October 2026. If it made your day, [sponsor wivi514](https://github.com/sponsors/wivi514).

Case West Recomp Forward continues from there, bringing over the work done in
[Case Zero Recomp Forward](https://github.com/pmarcus93/Dead_Rising_2_Case_Zero_Xenon_Recomp),
which continues wivi514's
[port of the prologue](https://github.com/wivi514/Dead_Rising_2_Case_Zero_Xenon_Recomp).
[docs/imported-fixes.md](docs/imported-fixes.md) has the full list, with measurements.

## How to install

**These steps are for the original v1.1.2**, the version you can download today. It does not have
the changes under [New since v1.1.2](#new-since-v112). On Apple Silicon Macs it can freeze, so
save often.

You need:

- your copy of the game as its Xbox 360 package, one file of about 1.2 GB with no extension;
- a GPU and driver with **Vulkan 1.3** (the Mac app brings its own);
- about 3 GB of free space.

On the console's storage, the package is at
`Content/0000000000000000/58410B00/000D0000/<a long string of letters and numbers>`.

### 1. Download and unpack

Get the file for your system from the
[original project's releases](https://github.com/wivi514/Dead_Rising_2_Case_West_Xenon_Recomp/releases)
and unpack it anywhere.

| system | file |
|---|---|
| Windows 10 or later, x86-64 | `CaseWestRecomp-windows-x86_64.zip` |
| Mac, M1 or newer, macOS 13 or later | `CaseWestRecomp-macos-arm64.zip` |
| Linux, x86-64 (Ubuntu 22.04 or newer, or equivalent) | `CaseWestRecomp-linux-x86_64.AppImage` or `.tar.zst` |
| Steam Deck | `CaseWestRecomp-steamdeck-x86_64.tar.gz` |

The Steam Deck build has not been fully tested on a Deck.

### 2. Open it

**Windows:** open `cw_runtime.exe`. If Windows says it protected your PC, choose **More info**,
then **Run anyway**: the program is not signed.

**Mac:** Apple has not notarized the app, so macOS blocks it until you do this once:

1. Open **Terminal**, type `xattr -dr com.apple.quarantine` and a space.
2. Drag the unpacked `CaseWestRecomp` folder onto the Terminal window and press Enter.
   It prints nothing when it works.
3. Open `CaseWestRecomp.app`. Always keep it in the same folder as `assets`.

**Linux:** allow the AppImage to run (`chmod +x` on the file), then open it. From the `.tar.zst`,
open `cw_runtime`.

**Steam Deck:** there is no launcher. Follow the README inside the download instead of step 3.

### 3. Install the game and play

1. Drag your game package onto the launcher window. You can also copy it into `assets/package`
   yourself before you open the game.
2. When the launcher says the game is installed, select **PLAY** and press Enter.

The first start takes a little longer, while the game is unpacked and prepared.

### Saves and settings

They live outside the game folder, so you can delete or replace it freely:

- Windows: `Saved Games\Dead Rising 2 Case West\`
- Mac: `~/Library/Application Support/Dead Rising 2 Case West/`
- Linux: `~/.local/share/Dead Rising 2 Case West/`

Case West Recomp Forward uses the same folders, so it finds your v1.1.2 saves and settings.

## If something goes wrong

The `README.md` in the download has a troubleshooting section. Each run writes `cw_runtime.log`
beside the `assets` folder and keeps the one before it as `cw_runtime.log.1`. Running
`cw_runtime --diag` writes your system, GPU and driver details to `cw_diag.txt`. For a picture
problem, press **F9** when you see it: the log says where it saved the files, on its last
`[bugreport]` line.

This version does not take bug reports yet. The original project has ended, so reports there may
go unanswered.

Known issues, none of which stop you playing:

- Some spots are shaded slightly differently than on the Xbox.
- On some AMD GPUs, a black square can appear in the middle of the screen during loading screens
  and cutscenes. Alt-tab out and back, or press Win+PrintScreen, to clear it.

## Online play

**There are no plans to implement online functionality in this project**, so Join Co-op Game,
Friends, Leaderboards and Achievements are not in this version's main and pause menus. For online
co-op, use the original v1.1.2 through the [XenonLive launcher](https://github.com/wivi514/XenonLive_Launcher).

## Debug menu (optional)

The game still carries its developers' own menu. Start the game with `--debug-menu`, then press
**F4** for the menu, or **F2** at the title screen to jump to any case or mission. In the menu,
Up/Down moves, Enter uses, Left/Right changes a value and F4 closes.

- **Windows:** make a shortcut to `cw_runtime.exe`, open its **Properties**, and add a space and
  `--debug-menu` to the end of **Target**.
- **Linux:** run `./cw_runtime --debug-menu` in a terminal.
- **Mac:** in Terminal, from the game folder, run
  `./CaseWestRecomp.app/Contents/MacOS/cw_runtime --debug-menu`.

Some entries do nothing, and a few can leave the game in a strange state. Back up a save you care
about first.

## For developers and other porters

A build needs your own game package, and sibling checkouts of the patched recompilers and of
XenonLive ([patches/README.md](patches/README.md)). After unpacking the game and generating `ppc/`
as [CLAUDE.md](CLAUDE.md) says:

```
cmake -S runtime -B runtime/build -G Ninja
cmake --build runtime/build
./runtime/build/cw_runtime --smoke
```

- [Windows](https://github.com/wivi514/Dead_Rising_2_Case_Zero_Xenon_Recomp/blob/master/docs/windows-build-setup.md):
  the toolchain, in the Case Zero port's documentation.
- [docs/backport-case-zero-forward.md](docs/backport-case-zero-forward.md): what is planned for this
  version, and what is left out.
- [docs/gotchas.md](docs/gotchas.md): where to start if you are porting a *different* Xbox 360 game
  with the same tools.
- [docs/xenia-capture-analysis.md](docs/xenia-capture-analysis.md): the numbered findings about this
  game.

## Credits and licensing

- **[wivi514](https://github.com/wivi514)**: the original port and its documentation.
- **[pmarcus93](https://github.com/pmarcus93)**: everything after v1.1.2.
- **[hedge-dev](https://github.com/hedge-dev)**: XenonRecomp and XenosRecomp, and UnleashedRecomp,
  which proved the approach. No GPL code is copied.

This repository's own code is under **PolyForm Noncommercial 1.0.0** ([LICENSE](LICENSE)), which
allows non-commercial forks. `THIRD_PARTY.md`, in every download, lists the other components and
their licenses. Dead Rising 2: Case West is © Capcom Co., Ltd.
