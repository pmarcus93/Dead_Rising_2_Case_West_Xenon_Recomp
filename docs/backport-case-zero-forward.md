# Backport plan: Case Zero Recomp Forward to Case West Recomp Forward

Written 2026-12-25. Branch: `backport/case-zero-forward`, from upstream `ba78bde` (v1.1.2 plus docs).
Nothing is ported yet: this is the plan, with the checks that were run to write it.

- **Source:** Case Zero Recomp Forward, `a1feb9d..5afe659` (2026-10-19 to 2026-12-24, v1.2.0 and
  v1.3.0). `a1feb9d` is where that fork left the original project, and Case West had already
  imported the original's applicable changes up to then (`imported-fixes.md` §15-§16).
- **Since then:** Case Zero's `master` moved on to `81aaec0` (#42 to #47, 2026-12-25). Those changes are
  placed below and marked with their commit. Work that is not on its `master` is not planned here.
- **Target:** this repository, to be released as **Case West Recomp Forward**.
- `#N` below is a pull request in `pmarcus93/Dead_Rising_2_Case_Zero_Xenon_Recomp`.

## What was measured for this plan

| check | result | what it means |
|---|---|---|
| Trial three-way merge of the whole range, with `CZ_`→`CW_` renames | 60 shared files, 40 clean, **64 conflicts in 20 files** | The import method already used here still works. A clean merge has not been compiled |
| `runtime/gpu/vk_renderer.cpp` (about 7,900 diff lines) | 5 conflicts: 2 are the inert ray-tracing stubs, 3 the texture upload path | The biggest file is not the biggest risk |
| Guest addresses the fork newly depends on | All found here as unique 1.000 shape matches (table below) | No new reverse engineering for pacing, pump or frame caps |
| Case West recompiled with the current patched XenonRecomp | 0 `jump outside function`, **97 `ERROR:` lines, 96 functions, every one a config override** | Case West has the "stops one step short" bug that Case Zero fixed. memset and memcpy fragments are among them |
| Register hazard census, all groups | H1 in 7 functions (8 before the memset repair), H2 in 2 functions, H3 in 1 function with 2 reads (Case Zero had 0 and 0) | H2 and H3 are false alarms, see [register-hazards.md](register-hazards.md). The detector is corrected, see story 3.1 |
| macOS idle freeze (`e9e0766`) | The same mirror read is in `runtime/gpu/vd.cpp`, twice | Case West on Apple Silicon has the bug |

Evidence, kept locally and not in this repository (merge script and table, recompiler log,
hazard log, pull request list).

| Case Zero | role | Case West |
|---|---|---|
| `0x8284CA80` | D3D display setup (`refresh_rate_sync.cpp`) | `0x825BFEE8` |
| `0x82841878` | swap scheduler, named in the late-frame release | `0x825BE690` |
| `0x828455C0` | ring kick, hooked by the pump wake | `0x825B6418` |
| `0x82845698` | write-pointer store site | `0x825B6614` (mirror `0x825B6608`), in `sub_825B6418`; not `0x825B64F0`, the loop before it |
| `0x82810270` / `0x8280FDD8` | memset / memcpy | `0x8282EC40` / `0x8282E8F8` |
| `0x82991EA0` | setjmp-shaped context save | `0x829979F0` |

A shape match ignores immediates. Compare structure offsets before hooking.

## Rules for every story

1. **Land in Case Zero's merge order**, one pull request at a time, each as its own commit or
   small series. Later work was written on top of earlier work. The exceptions are stories 1.1 and
   1.2, which are independent and come first.
2. **Method:** `git merge-file` with base = Case Zero before the change, renamed; theirs = after it,
   renamed; ours = this tree. Rename `CZ_`→`CW_`, `cz_`→`cw_`, `cz-`→`cw-`, `CaseZero`→`CaseWest`.
   Do not rename provenance comments that are about Case Zero itself.
3. **Never copy a Case Zero guest address, count or generated config.** Derive it here with
   `tools/shape_match.py` or the generating tool.
4. **Keep every control switch**, renamed, and show that both sides of it engage.
5. **Log each import** in `docs/imported-fixes.md`: source commit, date, what differs, what was
   re-measured here and what rests on Case Zero's evidence. Case Zero's frame times are not
   Case West's: no number goes in the changelog unless it was measured here.
6. **Gate for every code story:** builds; `cw_runtime --smoke`; a boot to the title; a DebugJump run
   to gameplay with 0 `no translated shader`; `truncated=0` with `CW_RING_TRACE=1`. After any
   change to the command processor, the PM4 oracles too.
7. **Final cross-check:** when all epics are in, diff this tree against the trial merge output.
   Every remaining difference must be a deliberate exclusion listed below.
8. **Commits:** Conventional Commits (`feat(launcher): ...`, `fix(gpu): ...`, `perf(pump): ...`,
   `docs: ...`), one independent change each, no AI attribution. Name the Case Zero commit in the body.
9. Use `gh -R pmarcus93/<repo>`; `gh` otherwise picks the original repository.

## Epic 0. A baseline that can be compared

Nothing can be judged without a working v1.1.2 build on this Mac first.

- **0.1 Set up the inputs.** Unpack the player's own package into `assets/`, dump the image, build the
  shader cache. `tools/shape_match.py` expects the sibling under `~/GithubRepo`: pass `--sibling`.
- **0.2 Build unchanged Case West on macOS.** The local XenonRecomp has patches 0015-0018, which
  already change generated code. Build the control's `ppc/` from a separate checkout at `14f2e00`
  (patch 0014), so the baseline is really v1.1.2. Keep this binary as the control.
- **0.3 Port the benches** `title_bench.py` (#24), `crowd_bench.py` (#25, #32), `thread_cpu.py`,
  `ab_blocks.py`. `crowd_bench.py` needs a Case West route: start from `config/cw_crowd_route.seq`
  and redo its "is this really a crowd" threshold. `title_bench.py` depends on `CW_PACING_LOG`, so
  it only runs after story 4.1.
- **0.4 Record the baseline:** title and crowd frame times, and how long the Mac idles before it freezes.

*Done when* the untouched port plays on this Mac and its numbers are written down.

## Epic 1. Bugs Case West has today

| story | source | work here | check |
|---|---|---|---|
| **1.1 Freeze on Apple Silicon** | `e9e0766` (#1) | Clean merge | Left idle longer than the baseline's freeze time |
| **1.2 Functions that stop one step short; smearing** | #14, `d684ced`, `d3b44cb`, `7e046e1` (#3) | Bring in `patches/` (18 + 23) and its README. Import the size fix in `coverage_to_function_overrides.py`, then **regenerate** the overrides; widen memset over its tail | 0 `ERROR:` lines (97 now). `find_dropped_branches.py` and `find_unlowered_switches.py` clean. Close-camera smear compared against the control |
| **1.3 Wrong texture on held items** | #12 | Falls on the 3 texture-path conflicts | Play with several held items. Case Zero never confirmed this in play either |
| **1.4 Stretched zombie polygons** | #36 | Fixes caches that arrive with 2.2 and 2.3, so land it **with** them, not before | Crowd run with `CW_VK_VERIFY_STALE` |

## Epic 2. Renderer and pump performance

In this order. Files merge cleanly unless noted.

| story | source | note for Case West |
|---|---|---|
| **2.1 macOS submit path** | first part of #2 | Fence wait parks on `os_sync_wait_on_address`; MoltenVK encodes on its own queue; 3 frames in flight; 2048-draw chunks; stream mirror off on unified memory. Merged with 0 conflicts. `af6f8ec` came with it, not with 2.3 |
| **2.2 cz-draw cuts** | #4 | Command buffer reset on a helper, replay progress published less often |
| **2.3 Per-draw caches and texture uploads** | #17, #19 | The largest change. Keep the ray-tracing stubs as they are. Take #36 with it (`af6f8ec` is already in) |
| **2.4 Draw the tiled scene once** | #25, #26, #27 | Import with `CW_PM4_TILE_ONCE=0`, run `pm4_tile_replay_diff.py` on whole Case West frames, and only then make it the default. Bink movies are the case that Case Zero never tested |
| **2.5 Pump wake, late frames, thread placement** | #27, #28, #18 | Hook `0x825B6418`. This game never names its threads, so keep the binding by identity in `guest_thread.cpp` |
| **2.6 Many-core round** | #33 | Shared cache lines, screen extents, critical section clock. Mostly a Windows gain |
| **2.7 Content hashes on arm64** | `68a400a` (#47) | AES instructions for the texture and buffer checks. Case Zero measured less CPU time on an iPad and no higher frame rate. Control: `CW_VK_NO_GUARD_AES=1` |

*Done when* the crowd is faster than the 0.4 baseline on the same machine and the picture matches.

## Epic 3. Leaner translated code

Highest risk in the plan: a mistake here computes with a zero and says nothing.

- **3.1 Register locals** (#3). Generate the accepted list and the tripwires here. The evidence is in
  [register-hazards.md](register-hazards.md):
  - **H1:** 7 unreachable functions. Accept them, each with a tripwire.
  - **H2 and H3** are false alarms: `sub_825D4EC0` and `sub_825D5188` call a function that never touches
    CTR, and `sub_829D5C98` overwrites the `mfmsr` result before it reads `r3`. The detector now knows both
    rules, and none of these is on the accepted list: it means "never runs", and they do run.
  - **Host code that must change:** `imports.cpp:2988` (fixed by `4720508`), `debug_tunables_cw.cpp:746`
    and `crash_report.cpp` (CTR at 201, 296 and 562). All of it fails to compile until changed.
  - **Order:** `skip_msr` is on (`imported-fixes.md` §26). Next `cr_as_local`, `xer_as_local`, `reserved_as_local` and
    `ctr_as_local`.
  - **Later, only together:** `non_argument_as_local` and `non_volatile_as_local`. These have real
    hazards. They need `config/local_sync.toml` (240 functions today), and 12 functions whose address is
    taken must be read first.
- **3.2 `skip_lr`** (#21). Write a Case West `caller_lr.toml` with the four readers that change behaviour:
  `sub_82792530` and `sub_82790278` (zombie heap), `sub_8246D1A0` (field of view), and
  `XamGetSystemVersion` (inherited session code). No fifth was found; the other LR reads only print. A
  missing target compiles and then misbehaves silently, so the option stays off until the list,
  `caller_lr.h` and the gate are in. `caller_lr_selftest.cpp` is written around Case Zero addresses:
  rewrite it. Gate: `verify_caller_lr.py`, with its address table rewritten too.
- **3.3 Guest memory access on Windows** (`4f9454e`, #33). Rerun `plain_guest_access.py` here.

*Done when* the hazard gate is clean, no tripwire fires over a full play session with movies, and the
options-off build (`gen_ppc_options_off.sh`) behaves the same.

## Epic 4. Smooth frame pacing

- **4.1 Frame graph and pacing log** (#16, #24 without the speedrun block changes).
- **4.2 Present pacing on every platform** (#22, with the macOS start in #2): `VK_EXT_present_timing`,
  then `VK_GOOGLE_display_timing`. Bring `present_pacing_test.cpp`.
- **4.3 Caps the screen can show** (#23) and a live cap change (`b91025c`, hook `0x825BFEE8`).
  Bring `refresh_caps_test.cpp`.

*Done when* `title_bench.py` shows fewer uneven frames than the baseline at 60 fps.

## Epic 5. macOS display

- **5.1 Window and driver:** high-DPI window, VSync off, resolution list, Window and Fullscreen,
  title-bar click (#2, #7, #10); only the bundled MoltenVK, picked by driver id (#5, #30); Mac
  advice when graphics fail (`1a3920a`).
- **5.2 MetalFX upscaling** (#2, #10): two new files, off by default. Take the end state, not the
  presets that #10 removed.

## Epic 6. One launcher and settings menu

The most hand work: `window.cpp`, `settings.cpp`, `settings.h` and `ui_strings.*` hold 17 of the 64 conflicts.

- **6.1 The shared menu** (#29, #8, `e8412cc`): tabs, mouse, high-DPI launcher.
- **6.2 Guest side.** Case Zero wired it in `pc_options.cpp`, which does not exist here. Write it into
  `pc_options_cw.cpp`, on this game's own hook.
- **6.3 Rows that differ.** Leave out Brightness and World Detail (Case West rejected the first and
  fixed the second at 1.0) and Skip Intro Logos (never ported here). Adapt `settings_menu_test.cpp`.
  Old settings files must still load.
- **6.4 Guided install** (#29): file window, drop, clear refusals. Accept title ID `58410B00` only.

- **6.5 Remove the online menu rows** (`111c4ab`; `e8126aa` removed a row Case Zero had added itself).
  In `title.txt` (`mainmenu.big`) take out `JoinGame`, `Leaderboard` and `Achievements`. The order
  here is StartGame, JoinGame, Pictures, Leaderboard, Achievements, Options, TrialUnlock,
  ExitToArcade, so join the focus chain StartGame, Pictures, Options and close the gaps. Unlike in
  Case Zero, `Pictures` sits between the removed rows and stays. Adapt `patch_title_menu.py` and
  `overlay_gen.cpp`, and raise the generator version. First check that the game's code does not look the
  rows up by name, and whether the pause menu has an invite row. It has `Friends`, `LeaderBoards` and
  `Achievements`, and they go too (`patch_pause_menu.py`).

## Epic 7. Controllers

- **7.1 Layout setting, position-based reading, pad takeover, stick in menus** (#34, `2d41966`,
  `5069340`, `e512ed6`, `9f236e7`).
- **7.2 PlayStation and Nintendo prompts** (#34). The 36 icon files can be reused only if this game's
  icons have the same names, sizes and formats: check first, else rerun `gen_pad_icons.py`.
  `native_kbm.cpp` has 8 conflicts because its address tables are Case West's. Keep ours, take the
  logic. Include the photo camera's prompts, which Case Zero does not have.

## Epic 8. Performance panel and diagnostics

- **8.1 Performance panel** and its F6 row (#37, desktop parts), with its corner, layout and opacity
  rows (`a41788f` and `1b11e76`, #46).
- **8.2 Diagnostics:** `CW_THREAD_COUNTERS` (#38), Apple crash call stacks (`f279895`),
  `CW_INPUT_TRACE`, `win_sample_thread.py`, `CW_SETTINGS_FILE`, `thread_counters_report.py`
  (`05865be`, #47). Compare the analysis tools with #42, whose fixes came from this port.

## Epic 9. Identity and release

- **9.1 Name and version:** `VERSION`, `project_version.*`, `CHANGELOG.md`, README, issue templates. Drop the online and co-op claims from the README and the bundled guides.
  Packages are `CaseWestRecompForward-*`; the executable stays `cw_runtime`, and saves and settings
  stay where they are. Bug reports go to this fork: **Issues are off on it now and must be enabled.**
- **9.2 Release tools:** `release_build_macos.sh` (macOS 15 target), `release_check.sh`,
  `release_publish.sh`, the Windows import and licence checks, `docs/releasing.md`.
- **9.3 Project guide:** shorten `CLAUDE.md`, archive superseded kickoffs, add `measurement.md` and
  `instruments.md` for this port.
- **9.4 Release v1.2.0**, after a play session on each platform that is offered.

## Epic 10. iPad build, last

- **10.1** `tools/ios/`, the iOS scripts and the iOS parts of #37, with their own bundle ID and
  entitlements, a Nintendo pad's buttons by position (`70731ad`, #44) and the DualSense speaker fix
  (`a218735`, #45). Experimental, no download, as in Case Zero. Starts only after v1.2.0 is out.

## Left out, and why

| change | reason |
|---|---|
| Case Zero's added co-op (`coop_*.cpp`) | No online features. Case West's own inherited code stays, off |
| Speedrun block changes | A Case Zero contract; Case West never had the block |
| `d3d_hooks.cpp`, `d3d_draw.cpp`, `guest_probe.cpp`, `debug_tunables.cpp` | Case Zero reverse engineering, parked in `port-pending/` |
| `prop_attach_guard.cpp`, `zombie_parts_trace.cpp` | Case Zero addresses; import only if the defect shows here |
| Mouse camera capture fix (`491087e`) | Case West already reads the camera from the entry's `r6` |
| App icon from the box art (#6) | Removed again by #15 |
| Brightness, World Detail, Skip Intro Logos rows | See 6.3 |
| Old `part*.sh` edits | They only changed doc paths |

## Decisions (settled 2026-12-25)

1. **No co-op or online features.** Done as in Case Zero: the menu rows go (story 6.5), nothing
   online is advertised or extended, and the inherited code stays in the tree, off by default.
2. **The iPad build is the last thing implemented** (Epic 10).
3. **Commits and pull requests carry no AI attribution, and commits follow Conventional Commits.**

## Order

`0 → 1.1, 1.2 → 2.1, 2.2 → 1.3 → 4.1 → 2.3 with 1.4 → 4.2, 4.3 → 2.4, 2.5, 2.6, 2.7 → 3 → 5 → 6 → 7 → 8 → 9 → 10`

Epic 3 comes after the renderer here, unlike in Case Zero, so that a wrong register shows up against
a renderer that is already trusted. Parts of 5.1 arrive with 2.1, because #2 mixes them.
