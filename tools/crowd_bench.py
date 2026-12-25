#!/usr/bin/env python3
"""Crowd speed benchmark for macOS, Windows and Linux: run AutoChuck, score the crowd.

WHY THIS EXISTS. "Is it faster" needs one repeatable crowd. AutoChuck (DebugJump, RIGHT x4)
is a debug level where the game plays itself among zombies, and it needs no save file.
tools/cw_autochuck_soak.sh found it and still serves for traces; this is the same level from
one Python file, with a score, a refusal and a comparison. Adapted from Case Zero's bench of
the same name (docs/imported-fixes.md section 18), whose recorded route does not exist here.

  run         Plain runs of one configuration. Two sets go through `compare`. Alternate the
              arms and use 3 runs a side.
  tile-once   One run that ALTERNATES two drawing methods every N frames
              (CW_PM4_TILE_ONCE=N). This game does not have that switch yet, so the mode
              refuses to score until it does.

ONLY CROWD FRAMES ARE SCORED, and that is the main difference from Case Zero. The camera
sweeps all the time and the level's AI wanders, so the draw count swings between about 1,000
and 5,000 and the median of the whole soak is mostly quiet views: it moved by 10% between
four saved runs. The frames at MIN_DRAWS or more are the same load every time: their
median was 3,394 to 3,463 draws in those four runs. So the score covers those frames, and a
run is INVALID when they are under MIN_SHARE of the soak.

HOW THE ROUTE FINDS ITS MOMENT. The first F2 is held by the runtime until the title changes
screen, START is tapped until that happens, and WAITJUMP parks the sequence until then. That
first request is only a SIGNAL, so F2 is pressed again once the menu has settled. v1.1.2 has
no log line for a loaded world. The [fps] lines carry the draw counts instead: the menus stay
under 850, and a level that never passed WORLD_DRAWS by the first camera move is not there,
so the run is stopped. A run whose [fps] lines stop has frozen, and is stopped too.

--route title stays at the title screen. It exists to show that the bench can refuse a run.

YOUR SAVES AND SETTINGS ARE NOT TOUCHED. Each run gets its own CW_SAVE_DIR, which holds saves
and settings. It starts with a copy of your cw_settings.txt with vsync=0, fps_cap=0 and
display_mode=0 (windowed). `--set key=value` changes any setting for the run.

A WINDOWED RUN CAN MEASURE THE DISPLAY. On macOS v1.1.2 presents in FIFO mode even with VSync
off, so its frame time is the refresh and not the game. The summary says so. Use
`--env CW_NO_WINDOW=1` to compare speed there.

UNCAPPED MEANS FULL POWER. Plug a laptop in; `--rest N` waits between runs. The summary
records the power source, power mode, load average and, on a Mac, any thermal warning.

A run takes about 2 minutes, 20 s of it the title's own startup. Leave the machine alone.

Usage:
  python3 tools/crowd_bench.py run [--runs 3] [--rest 60] [--exe PATH] [--env K=V ...]
                                   [--set K=V ...] [--label L]
  python3 tools/crowd_bench.py compare SET_A SET_B
  python3 tools/crowd_bench.py analyze RUN_DIR [RUN_DIR ...]
Output goes to ~/DR2CW-troubleshooting/crowd-bench/<time>[-label]/run<N>/ by default.
"""

import argparse
import json
import os
import platform
import re
import shutil
import statistics
import subprocess
import sys
import time
from pathlib import Path

from title_bench import (config_lines, default_exe, git_describe, parse_env,
                         percentile, stop)

# The log line each route's clock is timed from.
ROUTE_BEGINS = {"crowd": b"WAITJUMP released", "title": b"[fps]"}
# Unsuffixed entries take CW_FAKE_PRESS_MS. Y is DebugJump's own "ignore humans", so nobody
# dies. What follows the A is the arrival from tools/cw_autochuck_soak.sh.
PRESS_MS = 1000
LEAD_IN = (["F2", "START", "WAITJUMP", "NONE@1500", "F2@200", "NONE@1500", "Y@200", "NONE@600"]
           + ["RIGHT@300", "NONE@500"] * 4 + ["A"] + ["NONE"] * 5
           + ["START", "NONE", "NONE", "A"] + ["NONE"] * 7
           + ["DOWN", "NONE", "A", "NONE", "NONE"] + ["A", "NONE@2500"] * 3)
SWEEP = ["RSRIGHT@6000", "RSLEFT@6000"]     # turns the camera, not the player
SWEEP_BEGINS = b"synthetic RSRIGHT"
WORLD_DRAWS = 2000
FPS_LOG_S = 3
FROZEN_S = 12    # without an [fps] line, which comes every FPS_LOG_S
LATE_S = 2 * FPS_LOG_S + 1   # the same at the end of the soak, where 12 s would not be reached
SOAK_S = 60
OVERRIDES = {"vsync": "0", "fps_cap": "0", "display_mode": "0"}
EDGE = 12        # frames dropped at each end of an alternating block
SETTLE_S = 10    # seconds of the sweep skipped before scoring: the crowd is still gathering
# Measured here (docs/imported-fixes.md section 18): crowd frames were 27-29% of the soak
# uncapped and 17-22% at 30 fps; a title-screen run has none.
MIN_DRAWS = 2500
MIN_SHARE = 0.10
PINNED_SHARE = 0.1   # of the soak's seconds; free runs measured 0
HITCH_MS = 100   # a frame this long moves a block's mean by itself, so it is reported


# --------------------------------------------------------------------------- the machine


def user_settings_file():
    """cw_settings.txt where runtime/host/host_paths.cpp SavedGames() puts it."""
    name = "Dead Rising 2 Case West"
    home = Path.home()
    if os.name == "nt":
        base = Path(os.environ.get("USERPROFILE", home)) / "Saved Games"
    elif sys.platform == "darwin":
        base = home / "Library" / "Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME") or home / ".local" / "share")
    return base / name / "cw_settings.txt"


def command_output(*cmd):
    try:
        # errors="replace": tasklist answers in the console's code page and the system's
        # language, and only the ASCII parts are looked at.
        return subprocess.run(cmd, capture_output=True, text=True, errors="replace",
                              timeout=10).stdout or ""
    except (OSError, subprocess.SubprocessError):
        return ""


def game_running():
    """Match the process NAME, never the command line: `pgrep -f` also matches the shell
    that is waiting for it."""
    if os.name == "nt":
        return "cw_runtime" in command_output("tasklist", "/FI", "IMAGENAME eq cw_runtime.exe")
    return bool(command_output("pgrep", "-x", "cw_runtime").strip())


def machine_state():
    """(facts, warnings): power source, power mode and load, each only where the OS says."""
    facts, warnings = {}, []
    if sys.platform == "darwin":
        m = re.search(r"drawing from '([^']+)'", command_output("pmset", "-g", "batt"))
        if m:
            facts["power"] = m[1]
        # `lowpowermode 0/1`, or `powermode 0/1/2` on a Mac that also has High Power Mode.
        m = re.search(r"\b(?:low)?powermode\s+(\d)", command_output("pmset", "-g"))
        if m:
            facts["power_mode"] = {"0": "Automatic", "1": "Low Power",
                                   "2": "High Power"}.get(m[1], m[1])
        therm = [l for l in command_output("pmset", "-g", "therm").splitlines()
                 if l.strip() and not l.startswith("Note: No ")]
        if therm:
            facts["thermal"] = "; ".join(therm)
            warnings.append(f"macOS reports a thermal or performance limit: {facts['thermal']}")
    elif os.name == "nt":
        import ctypes
        status = (ctypes.c_ubyte * 12)()   # SYSTEM_POWER_STATUS; byte 0 is ACLineStatus
        if ctypes.windll.kernel32.GetSystemPowerStatus(status) and status[0] < 2:
            facts["power"] = "AC Power" if status[0] else "Battery Power"
        guid = (ctypes.c_ubyte * 16)()
        try:
            if ctypes.windll.powrprof.PowerGetEffectiveOverlayScheme(guid) == 0:
                import uuid
                g = str(uuid.UUID(bytes_le=bytes(guid)))
                facts["power_mode"] = {
                    "961cc777-2547-4f9d-8174-7d86181b8a7a": "Best power efficiency",
                    "00000000-0000-0000-0000-000000000000": "Balanced",
                    "ded574b5-45a0-4f42-8737-46345c09c238": "Best performance"}.get(g, g)
        except (AttributeError, OSError):
            pass
    if hasattr(os, "getloadavg"):
        facts["load_1min"] = round(os.getloadavg()[0], 2)
        if facts["load_1min"] > (os.cpu_count() or 4) / 4:
            warnings.append(f"the machine is busy (load average {facts['load_1min']}): close "
                            f"what is running, a frame time taken now is not admissible")
    if facts.get("power", "AC Power") != "AC Power":
        warnings.append(f"running on {facts['power']}: plug in, or this measures the "
                        f"battery's power limit")
    if facts.get("power_mode") in ("Low Power", "Best power efficiency"):
        warnings.append("the system's low-power mode is on: this measures that mode")
    return facts, warnings


# --------------------------------------------------------------------------- running


def bench_saves(run_dir, extra):
    """The run's CW_SAVE_DIR: no saves, and the user's settings with OVERRIDES and --set."""
    want = {**OVERRIDES, **extra}
    src = user_settings_file()
    lines = src.read_text(errors="replace").splitlines() if src.exists() else []
    out = [l for l in lines if l.startswith("#") or l.split("=", 1)[0] not in want]
    out += [f"{k}={v}" for k, v in want.items()]
    dst = run_dir / "save"
    dst.mkdir(exist_ok=True)
    (dst / "cw_settings.txt").write_text("\n".join(out) + "\n")
    return dst


def route(name, soak_s):
    """(sequence, seconds from ROUTE_BEGINS[name] to the end of the soak)."""
    if name == "title":
        return "NONE", soak_s
    sweep = SWEEP * (int(soak_s // 12) + 1)
    timed = LEAD_IN[LEAD_IN.index("WAITJUMP") + 1:]
    seconds = sum(int(e.split("@")[1]) if "@" in e else PRESS_MS for e in timed) / 1000
    return ",".join(LEAD_IN + sweep + ["NONE"]), seconds + soak_s


class LogTail:
    """Finds markers in a log that is still being written, each read continuing the last."""

    def __init__(self, path):
        self.path, self.pos, self.text = path, 0, b""

    def has(self, marker):
        with open(self.path, "rb") as f:
            f.seek(self.pos)
            chunk = f.read()
        self.pos += len(chunk)
        self.text += chunk
        return marker in self.text


def peak_draws(log_bytes):
    """The highest draw count in the [fps] lines after the route began, or 0."""
    after = log_bytes.split(ROUTE_BEGINS["crowd"], 1)[-1]
    return max((int(m) for m in re.findall(rb"\| draws med \d+ \(\d+\.\.(\d+)\)", after)),
               default=0)


def run_once(args, run_dir, extra_env):
    run_dir.mkdir(parents=True, exist_ok=True)
    log_path, trace = run_dir / "run.log", run_dir / "frames.tsv"
    seq, length_s = route(args.route, args.soak)
    facts, warnings = machine_state()
    for w in warnings:
        print(f"[bench] WARNING {w}")

    env = dict(os.environ)
    # A variable left over in the shell reaches the game as surely as --env does, so it is
    # recorded and printed the same way: a forgotten control switch is the wrong baseline.
    shown = {k: v for k, v in env.items() if k.startswith(("CW_", "MTL_"))}
    if shown:
        warnings.append("set in this shell and passed to the game: " + ", ".join(sorted(shown)))
        print(f"[bench] WARNING {warnings[-1]}")
    shown.update(extra_env)
    env.update({
        "CW_VKDRAW": "1", "CW_BUG_REPORTS": "0", "CW_DEBUG_MENU": "1",
        "CW_FAKE_START_MS": "1000", "CW_FAKE_PRESS_MS": str(PRESS_MS),
        "CW_FAKE_PRESS_SEQ": seq, "CW_FPS_LOG": str(FPS_LOG_S),
        "CW_SAVE_DIR": str(bench_saves(run_dir, args.set).resolve()),
        # The real mouse is shut out: the native mouse camera would turn the view.
        "CW_NO_NATIVE_KBM": "1",
        "CW_NO_AUDIO_OUT": "1",     # silent: decoding and mixing still run, no device opens
        "CW_VK_FRAME_TRACE": str(trace.resolve()),
    })
    env.pop("CW_XLIVE_ONLINE", None)    # never sign in from a bench
    if args.cmd == "tile-once":
        env["CW_PM4_TILE_ONCE"] = str(args.block)
    env.update(extra_env)

    exe = Path(args.exe).expanduser().resolve()
    print(f"[bench] {run_dir.name}: starting {exe}", flush=True)
    with open(log_path, "wb") as log:
        proc = subprocess.Popen([str(exe)], cwd=str(exe.parent), env=env,
                                stdout=log, stderr=subprocess.STDOUT)
        try:
            t_start, t_route, tail = time.monotonic(), None, LogTail(log_path)
            while t_route is None:
                if proc.poll() is not None:
                    raise RuntimeError(f"the game exited (code {proc.returncode}) before the "
                                       f"route began; see {log_path}")
                if time.monotonic() - t_start > args.boot_timeout:
                    raise RuntimeError(f"the route did not begin within {args.boot_timeout} s "
                                       f"(a first run builds the shader cache: raise "
                                       f"--boot-timeout); see {log_path}")
                time.sleep(0.1)
                if tail.has(ROUTE_BEGINS[args.route]):
                    t_route = time.monotonic()
            print(f"[bench] {run_dir.name}: route began after {t_route - t_start:.0f} s, "
                  f"{length_s:.0f} s to go. Leave the machine alone.", flush=True)
            check_world = args.route == "crowd"
            seen, t_seen = 0, time.monotonic()
            while time.monotonic() < t_route + length_s:
                time.sleep(0.5)
                if proc.poll() is not None:
                    raise RuntimeError(f"the game exited (code {proc.returncode}) during the "
                                       f"route; see {log_path}")
                if check_world and tail.has(SWEEP_BEGINS):
                    check_world = False
                    peak = peak_draws(tail.text)
                    if peak < WORLD_DRAWS:
                        raise RuntimeError(f"the level was not up when the camera sweep began "
                                           f"(peak {peak} draws, {WORLD_DRAWS} needed); see "
                                           f"{log_path}")
                tail.has(b"[fps]")      # reads on
                n = tail.text.count(b"[fps]")
                if n != seen:
                    seen, t_seen = n, time.monotonic()
                elif time.monotonic() - t_seen > FROZEN_S:
                    raise RuntimeError(f"the game FROZE: no frames for {FROZEN_S} s, last seen "
                                       f"{t_seen - t_start:.0f} s after launch; see {log_path}")
            if time.monotonic() - t_seen > LATE_S:
                raise RuntimeError(f"the game FROZE near the end: last frames "
                                   f"{t_seen - t_start:.0f} s after launch; see {log_path}")
        finally:
            stop(proc)

    meta = {"label": args.label, "mode": args.cmd, "exe": str(exe), "source": git_describe(),
            "host": platform.platform(), "machine": facts, "warnings": warnings,
            "block": args.block if args.cmd == "tile-once" else 0, "soak_s": args.soak,
            "route": args.route, "env": shown, "set": args.set,
            "when": time.strftime("%Y-%m-%d %H:%M:%S")}
    (run_dir / "meta.json").write_text(json.dumps(meta, indent=2))
    return analyze_run(run_dir)


# --------------------------------------------------------------------------- analysis


def read_trace(path):
    """One dict per presented frame, times in ms. A row cut short by the stop is dropped."""
    rows, cols = [], None
    with open(path, errors="replace") as f:
        for line in f:
            p = line.split()
            if not p or p[0] == "#":
                continue
            if cols is None:
                cols = p
            elif len(p) == len(cols):
                r = dict(zip(cols, p))
                rows.append({"frame": int(r["frame"]), "draws": int(r["draws"]),
                             "wall": int(r["wallUs"]) / 1000, "walk": int(r["walkUs"]) / 1000,
                             "gpu": int(r["gpuUs"]) / 1000, "fence": int(r["fenceUs"]) / 1000})
    return rows


def score(rows):
    wall = sorted(r["wall"] for r in rows)
    return {"mean": statistics.fmean(wall), "median": statistics.median(wall),
            "p99": percentile(wall, 99),
            "walk": statistics.fmean(r["walk"] for r in rows),
            "gpu": statistics.fmean(r["gpu"] for r in rows),
            "fence": statistics.fmean(r["fence"] for r in rows),
            "draws": statistics.median(r["draws"] for r in rows)}


def pinned_share(rows, soak_s, refresh_hz):
    """(rate, share of the soak's seconds stuck on it) for the worst of 60, 120 and the
    display's own rate. An uncapped run that sits on one of those is timing the presentation
    path, not the game: on an M4 Pro some runs hold 119.5-120.5 fps for the whole soak, on a
    75 Hz display too, while the GPU needs 6.2 of the 8.3 ms and a sister run does 186 fps.
    The cause there is macOS throttling a window that another one covers. This
    game does not log the display's own rate yet, so only 60 and 120 are looked for.
    A second counts only within 0.6% of the rate and in a streak of 3: a crowd that happens to
    run at 111-128 fps crosses 120 often and never stays."""
    rates, t, n, total = [], 0.0, 0, 0.0
    for r in reversed(rows):                 # back from the end, where the soak is
        t += r["wall"]
        n += 1
        if t >= 1000:
            rates.append(n * 1000 / t)
            total += t
            t, n = 0.0, 0
        if total >= max(5.0, soak_s - SETTLE_S) * 1000:
            break
    worst = (0.0, 0.0)
    for hz in sorted({60.0, 120.0, refresh_hz or 60.0}):
        stuck = streak = 0
        for x in rates + [0.0]:
            if abs(x / hz - 1) <= 0.006:
                streak += 1
            else:
                stuck += streak if streak >= 3 else 0
                streak = 0
        worst = max(worst, (hz, stuck / max(1, len(rates))), key=lambda v: v[1])
    return worst


FIELDS = [("mean", "frame, mean"), ("median", "frame, median"), ("p99", "frame, p99"),
          ("walk", "packet walk"), ("gpu", "GPU"), ("fence", "wait for GPU")]


def tile_once_pairs(rows, n):
    """([(per-tile neighbours' mean score, draw-once score)], one per usable even block;
    the frame times those blocks hold, {"tiled": [...], "once": [...]})."""
    blocks = {}
    for r in rows:
        if EDGE <= r["frame"] % n < n - EDGE and 0 < r["wall"] < 1000:
            blocks.setdefault(r["frame"] // n, []).append(r)
    scored = {b: score(v) for b, v in blocks.items() if len(v) >= n // 2}
    pairs, used = [], set()
    for b in sorted(scored):
        if b % 2 or b - 1 not in scored or b + 1 not in scored:
            continue
        before, once, after = scored[b - 1], scored[b], scored[b + 1]
        if min(before["draws"], after["draws"]) >= MIN_DRAWS:
            pairs.append(({k: (before[k] + after[k]) / 2 for k in once}, once))
            used |= {b - 1, b, b + 1}
    walls = {arm: sorted(r["wall"] for b in used if b % 2 == odd for r in blocks[b])
             for arm, odd in (("tiled", 1), ("once", 0))}
    return pairs, walls


def analyze_tile_once(rows, n, log_text, warnings):
    pairs, walls = tile_once_pairs(rows, n)
    if len(pairs) < 5:
        raise RuntimeError(f"only {len(pairs)} block pairs reached a {MIN_DRAWS}-draw crowd "
                           f"(5 needed): the route missed it, or the detail settings are low")
    split = [o for t, o in pairs if o["draws"] < 0.8 * t["draws"]]
    if len(split) < len(pairs):
        raise RuntimeError(f"the arms are not separated: only {len(split)} of {len(pairs)} "
                           f"draw-once blocks issued fewer draws than their neighbours. Is "
                           f"this binary built from a branch with CW_PM4_TILE_ONCE?")
    if re.search(r"tile-once: .*UNEXPECTED", log_text):
        warnings.append("a scene did not have the expected shape and draw-once switched "
                        "itself off: grep UNEXPECTED in run.log")
    hitches = {arm: sum(w > HITCH_MS for w in v) for arm, v in walls.items()}
    if any(hitches.values()):
        warnings.append(f"frames over {HITCH_MS} ms: {hitches['tiled']} per tile, "
                        f"{hitches['once']} once. They distort the mean: read the median, and "
                        f"run again with nothing else open")
    if len(pairs) < 10:
        warnings.append(f"only {len(pairs)} block pairs: repeat the run before quoting it")
    out = {"pairs": len(pairs), "hitches": hitches}
    for key, _ in FIELDS + [("draws", "")]:
        change = [o[key] - t[key] for t, o in pairs]
        out[key] = {"tiled": statistics.fmean(t[key] for t, _ in pairs),
                    "once": statistics.fmean(o[key] for _, o in pairs),
                    "change": statistics.fmean(change), "low": min(change),
                    "high": max(change), "faster": sum(c < 0 for c in change)}
    # p99 over all of an arm's frames: one block has too few for a 99th percentile.
    t, o = (percentile(walls[arm], 99) for arm in ("tiled", "once"))
    out["p99"] = {"tiled": t, "once": o, "change": o - t}
    return out


def analyze_run(run_dir):
    run_dir = Path(run_dir)
    meta = json.loads((run_dir / "meta.json").read_text())
    rows = read_trace(run_dir / "frames.tsv")
    if not rows:
        raise RuntimeError(f"{run_dir}: the frame trace is empty; see run.log")
    log_text = (run_dir / "run.log").read_text(errors="replace")
    warnings = list(meta["warnings"])
    route_name = meta["route"]
    s = {"run": str(run_dir), "mode": meta["mode"], "route": route_name,
         "config": config_lines(run_dir / "run.log")}

    lines = [f"== {run_dir.name}" + (f"  [{meta['label']}]" if meta["label"] else "") +
             f"  checkout {meta['source']}  route {route_name}",
             f"   exe: {meta['exe']}",
             "   machine: " + ", ".join(f"{k} {v}" for k, v in meta["machine"].items())]
    if meta["env"]:
        lines.append("   env: " + " ".join(f"{k}={v}" for k, v in meta["env"].items()))
    lines += ["   " + c for c in s["config"]]

    if meta["mode"] == "tile-once":
        s["result"] = r = analyze_tile_once(rows, meta["block"], log_text, warnings)
        lines.append(f"   {r['pairs']} block pairs of {meta['block']} frames at the crowd, "
                     f"draws {r['draws']['tiled']:.0f} -> {r['draws']['once']:.0f}")
        lines.append(f"   {'ms':14} {'per tile':>9} {'once':>9} {'change':>9}   "
                     f"every block          lower in")
        for key, name in FIELDS:
            v = r[key]
            spread = (f"   {v['low']:+6.2f} to {v['high']:+6.2f}     "
                      f"{v['faster']} of {r['pairs']}" if "low" in v else "   (all frames)")
            lines.append(f"   {name:14} {v['tiled']:9.2f} {v['once']:9.2f} "
                         f"{v['change']:+9.2f}{spread}")
        lines.append(f"   fps from the median: {1000 / r['median']['tiled']:.1f} -> "
                     f"{1000 / r['median']['once']:.1f}")
    else:
        # The soak, counted back from the end of the trace: the run is stopped at its end.
        need = max(5.0, meta["soak_s"] - SETTLE_S) * 1000
        t, k = 0.0, len(rows)
        while k and t < need:
            k -= 1
            t += rows[k]["wall"]
        soak = rows[k:]
        crowd = [x for x in soak if x["draws"] >= MIN_DRAWS]
        share = len(crowd) / len(soak)
        s["result"] = r = score(crowd) if crowd else {}
        r["frames"], r["share"] = len(crowd), share
        lines.append(f"   soak: {len(soak)} frames, median "
                     f"{statistics.median(x['draws'] for x in soak):.0f} draws, "
                     f"{share:.0%} of them crowd ({MIN_DRAWS}+ draws)")
        if share < MIN_SHARE:
            warnings.append(f"INVALID: crowd frames are {share:.0%} of the soak "
                            f"({MIN_SHARE:.0%} needed), so there is no score")
            r["invalid"] = True
        else:
            r["fps"] = 1000 / r["mean"]
            lines.append(f"   crowd: {r['frames']} frames, median {r['draws']:.0f} draws, "
                         f"{r['fps']:.1f} fps")
            lines.append("   ms: " + ", ".join(f"{name} {r[key]:.2f}" for key, name in FIELDS))
    # A cap or VSync asked for with --set or --env is meant to hold a rate, so only an uncapped
    # run is checked. The file is the one the run used.
    used = (run_dir / "save" / "cw_settings.txt").read_text(errors="replace")
    asked = {"CW_FPS_CAP", "CW_VK_SWAPCHAIN_FIFO"} & set(meta["env"])
    if (not asked and meta["mode"] == "run" and not r.get("invalid")
            and re.search(r"^vsync=0\s*$", used, re.M)
            and re.search(r"^fps_cap=0\s*$", used, re.M)):
        hz = re.findall(r"\[pace\] display refresh .*?\(([\d.]+) Hz\)", log_text)
        rate, share = pinned_share(rows, meta["soak_s"], float(hz[-1]) if hz else 0)
        r["pinned_hz"], r["pinned_share"] = rate, share
        r["fifo"] = "present mode FIFO" in log_text
        if r["fifo"]:
            warnings.append("windowed in FIFO mode: the display paces this run, so frame time "
                            "is not the game's speed. Use --env CW_NO_WINDOW=1 for that")
        elif share >= PINNED_SHARE:
            warnings.append(f"INVALID: the frame rate was held at {rate:.0f} fps for "
                            f"{share:.0%} of the soak though nothing asked for a cap. macOS "
                            f"does this to a covered window: keep the game's window in view")
            r["invalid"] = True
    lines += [f"   WARNING {w}" for w in warnings]
    s["warnings"] = warnings
    (run_dir / "summary.json").write_text(json.dumps(s, indent=2))
    text = "\n".join(lines)
    (run_dir / "summary.txt").write_text(text + "\n")
    print(text)
    return s


def run_dirs(path):
    """Every run under `path`, failed ones too: a run always has its log."""
    path = Path(path)
    found = [path] if (path / "run.log").exists() else sorted(
        p.parent for p in path.glob("*/run.log"))
    if not found:
        sys.exit(f"no runs in {path}")
    return found


def compare(a, b):
    sides = []
    for name, path in (("A", a), ("B", b)):
        dirs = run_dirs(path)
        runs = [json.loads((d / "summary.json").read_text()) for d in dirs
                if (d / "summary.json").exists()]
        if any(r["mode"] != "run" for r in runs):
            sys.exit("compare is for sets made by `run`; a tile-once run holds both arms")
        good = [r for r in runs if not r["result"].get("invalid")]
        if not good:
            sys.exit(f"side {name}: no valid run in {path}")
        print(f"{name} = {path} ({len(good)} scored, {len(runs) - len(good)} invalid, "
              f"{len(dirs) - len(runs)} failed)")
        sides.append(good)
    routes = {r["route"] for side in sides for r in side}
    if len(routes) > 1:
        sys.exit("these runs used different routes: run both sides with the same --route")
    if min(map(len, sides)) < 3:
        print("NOTE fewer than 3 runs a side: a difference here is not yet a measurement")
    if any(r["result"].get("fifo") for side in sides for r in side):
        print("NOTE the display paced some of these runs (FIFO), so equal frame times do not "
              "mean equal speed: read the packet walk and GPU rows")
    print(f"{'':14} {'A median':>9} {'B median':>9} {'B-A':>8}   runs A | runs B")
    for key, name in FIELDS + [("draws", "draws")]:
        va, vb = ([r["result"][key] for r in side] for side in sides)
        fmt = "{:.0f}" if key == "draws" else "{:.2f}"
        ma, mb = statistics.median(va), statistics.median(vb)
        print(f"{name:14} {fmt.format(ma):>9} {fmt.format(mb):>9} {fmt.format(mb - ma):>8}   "
              f"{' '.join(map(fmt.format, va))} | {' '.join(map(fmt.format, vb))}")


# --------------------------------------------------------------------------- main


def main():
    ap = argparse.ArgumentParser(description="Crowd-route speed benchmark (see the module "
                                             "docstring).")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for cmd, text in (("tile-once", "one run that alternates draw-once with per-tile"),
                      ("run", "plain runs of one configuration, for `compare`")):
        p = sub.add_parser(cmd, help=text)
        p.add_argument("--runs", type=int, default=1, help="repeat N times (default 1)")
        p.add_argument("--route", choices=("crowd", "title"), default="crowd",
                       help="title stays at the title screen, to show a run being refused")
        p.add_argument("--rest", type=float, default=0, help="seconds to wait between runs")
        p.add_argument("--soak", type=float, default=SOAK_S,
                       help=f"seconds of camera sweep in the crowd (default {SOAK_S})")
        p.add_argument("--label", default="", help="a name for this set")
        p.add_argument("--exe", default=str(default_exe()), help="the cw_runtime to run")
        p.add_argument("--set", action="append", metavar="K=V",
                       help="a cw_settings.txt value for this run only (repeatable)")
        p.add_argument("--env", action="append", metavar="K=V",
                       help="an extra environment variable for the game (repeatable)")
        p.add_argument("--boot-timeout", type=float, default=300,
                       help="seconds to wait for the route to begin (default 300)")
        p.add_argument("--out", default="", help="set directory")
        p.add_argument("--block", type=int, default=120,
                       help=argparse.SUPPRESS if cmd == "run" else
                       "frames per block (default 120)")
    p = sub.add_parser("compare", help="two sets made by `run`, side by side")
    p.add_argument("a")
    p.add_argument("b")
    p = sub.add_parser("analyze", help="re-score saved runs")
    p.add_argument("dirs", nargs="+")
    args = ap.parse_args()

    if args.cmd == "compare":
        return compare(args.a, args.b)
    if args.cmd == "analyze":
        bad = 0
        for r in [r for d in args.dirs for r in run_dirs(d)]:
            if not (r / "meta.json").exists():
                bad += 1
                print(f"== {r.name}  FAILED during the run, no score")
                continue
            try:
                bad += bool(analyze_run(r)["result"].get("invalid"))
            except RuntimeError as e:
                bad += 1
                print(f"== {r.name}  FAILED: {e}")
        sys.exit(1 if bad else 0)

    args.set, extra = parse_env(args.set), parse_env(args.env)
    if args.cmd == "tile-once" and args.block < 4 * EDGE:
        sys.exit(f"--block must be at least {4 * EDGE}")
    if args.soak < SETTLE_S + 5:
        sys.exit(f"--soak must be at least {SETTLE_S + 5}")
    if not Path(args.exe).expanduser().exists():
        sys.exit(f"no executable at {args.exe} (build it, or pass --exe)")
    if game_running():
        sys.exit("the game is already running: close it first, two copies share a GPU")
    out = Path(args.out) if args.out else (
        Path.home() / "DR2CW-troubleshooting" / "crowd-bench" /
        (time.strftime("%Y%m%d-%H%M%S") + (f"-{args.label}" if args.label else "")))
    if any(out.glob("run*/run.log")):
        sys.exit(f"{out} already holds runs: choose another --out")
    out.mkdir(parents=True, exist_ok=True)
    print(f"[bench] {out}: {args.runs} run(s) of about "
          f"{route(args.route, args.soak)[1] + 22:.0f} s each", flush=True)
    failed = 0
    for i in range(1, args.runs + 1):
        if i > 1 and args.rest:
            time.sleep(args.rest)
        try:
            s = run_once(args, out / f"run{i}", extra)
            failed += bool(s["result"].get("invalid"))
        except RuntimeError as e:
            failed += 1
            print(f"[bench] run{i} FAILED: {e}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
