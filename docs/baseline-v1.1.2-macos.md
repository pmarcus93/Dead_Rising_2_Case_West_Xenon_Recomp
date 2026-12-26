# Baseline: v1.1.2 on macOS

Measured 2026-12-25. This is what the unmodified port does on one Mac, for later "faster" and
"no longer freezes" claims to compare against. No number here comes from Case Zero.

**In short:** in a window the display holds it at 120 fps. With no window the title runs at about
260 fps and the crowd at about 154, but the crowd figure is ONE run: v1.1.2 froze or crashed in
14 of 21 uncapped crowd runs, and in 5 of 6 with no window.

## What was measured

| | |
|---|---|
| **Binary** | v1.1.2 source, built here with XenonRecomp `14f2e00`. SHA-256 `babe09c4a421d07655f53496d6d67787d301245e116ddab6d0b6aca05df2951c` |
| **Machine** | MacBook Pro `Mac16,8`, M4 Pro (12 CPU cores, 16 GPU cores), 48 GB, macOS 27.3.1 |
| **Graphics** | MoltenVK 1.4.2, 2 frames in flight |
| **Settings** | 1600x900, `msaa=2`, `shadow_tier=2`, `vsync=0`, `fps_cap=0`, `display_mode=0`. One idle was capped, see below |
| **Every run** | AC power, no thermal warning, sound off (`CW_NO_AUDIO_OUT=1`), `CW_RING_TRACE=1`, `MTL_HUD_ENABLED=1`. The earliest crowd runs differ: see "Freezes" |
| **Present mode** | FIFO in a window, even with VSync off. No presentation at all with `CW_NO_WINDOW=1` |

The Metal HUD was on in all the speed runs, so its own cost is in the windowed numbers.

## Crowd speed

`tools/crowd_bench.py`, AutoChuck level, crowd frames only (2,500 draws or more). Times in ms.

| mode | run | mean | median | p99 | GPU | packet walk | crowd draws |
|---|---|---|---|---|---|---|---|
| window | a2 | 8.33 | 8.04 | 9.11 | 6.81 | 1.28 | 3,532 |
| window | a3 | 8.35 | 8.04 | 9.11 | 6.72 | 1.27 | 3,529 |
| window | b1 | 10.19 | 8.94 | 19.07 | 7.39 | 1.42 | 3,550 |
| window | c3 | 9.52 | 8.09 | 19.99 | 7.27 | 1.36 | 3,588 |
| **no window** | b1 | 6.49 | 6.13 | 8.02 | 6.45 | 1.29 | 3,497 |

* **No window has one scored run, not three.** The other five froze. One run cannot show how
  much the number moves, so treat 6.49 ms as a rough reference.
* The windowed frame time is the display's, not the game's. b1 ran beside other work. c3 did
  not, and why it was slower is not known.

## Title speed

The title screen with no input, 60 s a run, about 752 draws. Times in ms.

| mode | run | mean | median | p99 | GPU | packet walk |
|---|---|---|---|---|---|---|
| window | 1 | 8.34 | 8.04 | 9.13 | 6.48 | 0.34 |
| window | 2 | 8.34 | 8.04 | 9.13 | 6.46 | 0.34 |
| window | 3 | 8.35 | 8.04 | 9.14 | 6.49 | 0.34 |
| **no window** | 1 | 3.69 | 3.96 | 5.02 | 3.67 | 0.31 |
| **no window** | 2 | 3.92 | 3.98 | 10.74 | 3.79 | 0.34 |
| **no window** | 3 | 4.00 | 4.00 | 5.10 | 3.98 | 0.51 |

* **Never compare GPU time across the two modes.** The same scene costs about 6.5 ms in a window
  and 3.8 ms without one. The cause was not looked into.
* With no window the three means span 0.31 ms (8%).

## Freezes

**Crowd, uncapped:**

| mode | runs | froze or crashed |
|---|---|---|
| window, `tools/cw_autochuck_soak.sh` and a shorter copy of it | 6 | 4 (3 freezes, 1 crash) |
| window, `tools/crowd_bench.py` | 9 | 5 |
| no window, `tools/crowd_bench.py` | 6 | 5 |
| **total** | **21** | **14** |

* The six earliest runs had sound on, and the first of them had no Metal HUD and no ring trace.
* Freezes came 31 to 117 s after launch, some while the level was loading.
* The crash was one guest null read in `sub_82812410` while opening DebugJump. It happened once.
* `truncated=` was above 0 in 10 of the 12 freezes that had the ring trace on, and 0 in the other
  two. So a value above 0 points at a freeze, but 0 does not rule one out. Runs that did not
  freeze always read 0.

**Title, idle, in a window, 10 minutes a run:**

| run | speed | result | frame ms, mean / p99 | GPU | last `truncated=` |
|---|---|---|---|---|---|
| 1 | uncapped | none in 10 min | 8.36 / 9.14 | 6.48 | 0 |
| 2 | uncapped | none in 10 min | 8.35 / 9.13 | 6.35 | 0 |
| 3 | `CW_FPS_CAP=30` | none in 10 min | 32.00 / 32.12 | 6.75 | 0 |

A fourth, uncapped, was stopped by hand after about 5.5 minutes with no freeze until then. Run 3
was capped to keep the machine cool. It is weaker evidence: at 30 fps the old behaviour did not
freeze in four crowd runs either (`docs/imported-fixes.md` section 17).

Ten minutes is a short idle. Case Zero recorded a freeze after about 15, so this does not show
that v1.1.2 never freezes at the title.

## Run it again

The control needs `CW_ROOT` to point at a folder with the unpacked game and shader cache.

```
python3 tools/crowd_bench.py run --runs 3 --rest 45 --exe <control> \
    --env CW_ROOT=<root> --env MTL_HUD_ENABLED=1 --env CW_RING_TRACE=1 [--env CW_NO_WINDOW=1]
```

Title, from the control's build folder. Settings come from `cw_settings.txt` in the save folder:

```
CW_ROOT=<root> CW_SAVE_DIR=<empty folder with cw_settings.txt> CW_VKDRAW=1 CW_RING_TRACE=1 \
CW_FPS_LOG=5 CW_BUG_REPORTS=0 CW_NO_AUDIO_OUT=1 CW_NO_NATIVE_KBM=1 MTL_HUD_ENABLED=1 \
CW_VK_FRAME_TRACE=<file> [CW_NO_WINDOW=1] ./cw_runtime
```

The scored window is the last 60 s of `wallUs`, starting at least 12 s after the first `[fps]`
line. A run with no `[fps]` line for 15 s counts as frozen.

## Not measured

* Three scored crowd runs with no window: v1.1.2 does not stay up long enough.
* Idles longer than 10 minutes.
* Whether a new windowed set lands within the noise: the windowed sets already differ by up to
  0.67 ms of GPU time.
* Any other Mac, Linux or Windows.
