#!/usr/bin/env python3
"""Theft4-NX regression: the console benchmark's segments (logs/bench/t4_bench.csv, written by t4_bench.cpp).

  bench_compare.py A.csv [B.csv ...] [--baseline CPU+audio] [--ref OLD.csv] [--out report.md]

SWITCH data (the console's own measurements). For each session (a CSV and its scene): per preset the mean / min / max
of each metric, the delta of the means against the baseline preset, and the PAIRED delta: each segment against the
baseline segment of its own cycle of the plan (the last baseline before it, else the next one). The fps drifts down
over a session (later segments are slower, e.g. U24 street CPU+audio 14.13 -> 13.46 fps), so the paired delta is the
one to read. FAILURE: any segment with audio_pct < 99.9 (the mixer missed blocks: audible). With --ref, each preset's
means against the same preset in an older run's CSV (WARN when fps drops > 5 % or the mixer's ms a block rises > 5 %).
Exit code: 0 pass, 1 failure, 2 warnings only. Markdown on stdout (or --out). Standard library only.
"""
import argparse
import csv
import statistics
import sys
from pathlib import Path

METRICS = ["fps", "ft_mean_ms", "ft_p95_ms", "ft_p99_ms", "gpu_ms", "render_ms", "draws", "core0", "core1", "core2",
           "core3", "audio_pct", "mixer_ms_block", "cpu_main", "cpu_render", "cpu_mixer", "cpu_rage_audio"]
HIGHER_IS_BETTER = {"fps", "audio_pct"}
AUDIO_MIN = 99.9
REF_FPS_DROP = 0.05
REF_MIXER_RISE = 0.05


def squash(name):
    return "".join(c for c in name.lower() if c.isalnum())


def load(path):
    rows = []
    with open(path, newline="", encoding="utf-8-sig") as f:
        for r in csv.DictReader(f):
            row = {"seg": int(r["seg"]), "scene": r["scene"], "preset": r["preset"], "file": str(path),
                   "build": r.get("build") or ""}  # U28: two NROs may share one logs folder
            for m in METRICS:
                try:
                    row[m] = float(r[m])
                except (KeyError, ValueError, TypeError):
                    row[m] = None
            # U28: a segment the console slept through (U27 stage 1 seg 5: 237.8 s, 499 frames = 34.8 s): its frame
            # times are whole frames, but the CPU and core shares are over the whole wall time: dropped.
            try:
                played = float(r["frames"]) * float(r["ft_mean_ms"]) / 1000.0
                row["interrupted"] = float(r["seconds"]) > 1.15 * played + 2.0
            except (KeyError, ValueError, TypeError):
                row["interrupted"] = False
            if row["interrupted"]:
                for m in METRICS:
                    if m.startswith(("cpu_", "core")):
                        row[m] = None
            # U29: a segment with a loading stall (U28 seg 7: the player died, the hospital respawn: max 552 ms against
            # a p99 of 84, 23.6 "fps" of menu and loading frames) is another scene: left out of every mean and pair.
            try:
                row["ft_max"] = float(r["ft_max_ms"])
                row["event"] = row["ft_max"] > 3.0 * float(r["ft_p99_ms"])
            except (KeyError, ValueError, TypeError):
                row["ft_max"], row["event"] = None, False
            rows.append(row)
    rows.sort(key=lambda r: r["seg"])
    # U29: one launch = a run of consecutive segments of one build (U28: A, B, A in one CSV; keyed by the build alone,
    # the two A launches merged into one mean, the death segment included).
    launch = 0
    for i, r in enumerate(rows):
        if i and r["build"] != rows[i - 1]["build"]:
            launch += 1
        r["launch"] = launch
    return rows


def sessions(rows):
    out = {}
    for r in rows:
        if not r["event"]:
            out.setdefault((r["file"], r["scene"], r["build"], r["launch"]), []).append(r)
    return out


def paired(rows, baseline):
    """[(segment, its cycle's baseline segment)] for every non-baseline segment."""
    base_idx = [i for i, r in enumerate(rows) if squash(r["preset"]) == squash(baseline)]
    pairs = []
    for i, r in enumerate(rows):
        if i in base_idx or not base_idx:
            continue
        before = [b for b in base_idx if b < i]
        pairs.append((r, rows[before[-1] if before else min(base_idx)]))
    return pairs


def stats(vals):
    v = [x for x in vals if x is not None]
    return (statistics.mean(v), min(v), max(v)) if v else None


def fmt(x, m):
    if x is None:
        return "-"
    return f"{x:.0f}" if m == "draws" else f"{x:.2f}"


def signed(x, m):
    return "-" if x is None else (f"{x:+.0f}" if m == "draws" else f"{x:+.2f}")


def report(paths, baseline, ref_path, metrics):
    lines, fails, warns = [], [], []
    all_rows = [r for p in paths for r in load(p)]
    lines.append("# Benchmark comparison: SWITCH data (console t4_bench.csv)\n")
    lines.append(f"Baseline preset: **{baseline}**. Paired delta: each segment minus the baseline segment of its own "
                 "cycle (the fps drifts down over a session; read the paired column).\n")
    for r in all_rows:
        if r["event"]:
            lines.append(f"Segment {r['seg']} ({r['preset']}, launch {r['launch'] + 1}) left out: a stall of "
                         f"{r['ft_max']:.0f} ms against a p99 of {r['ft_p99_ms']:.0f} (loading, a death, a "
                         "scene change: not the same scene).\n")
    for (path, scene, build, launch), rows in sessions(all_rows).items():
        lines.append(f"## {scene}{' [' + build + ']' if build else ''}, launch {launch + 1}: {path} "
                     f"({len(rows)} segments)\n")
        by = {}
        for r in rows:
            by.setdefault(r["preset"], []).append(r)
        base = by.get(next((p for p in by if squash(p) == squash(baseline)), None), [])
        pairs = paired(rows, baseline)
        presets = list(by)
        lines.append("| metric | " + " | ".join(f"{p} mean (min-max)" for p in presets) + " | "
                     + " | ".join(f"{p} Δ / paired Δ [min..max]" for p in presets if by[p] is not base) + " |")
        lines.append("|---" * (1 + len(presets) + sum(1 for p in presets if by[p] is not base)) + "|")
        for m in metrics:
            cells = []
            for p in presets:
                s = stats(r[m] for r in by[p])
                cells.append("-" if not s else f"{fmt(s[0], m)} ({fmt(s[1], m)}-{fmt(s[2], m)})")
            bs = stats(r[m] for r in base)
            for p in presets:
                if by[p] is base:
                    continue
                s = stats(r[m] for r in by[p])
                d = s[0] - bs[0] if s and bs else None
                pd = [a[m] - b[m] for a, b in pairs if a["preset"] == p and a[m] is not None and b[m] is not None]
                pcell = f"{signed(statistics.mean(pd), m)} [{signed(min(pd), m)}..{signed(max(pd), m)}]" if pd else "-"
                cells.append(f"{signed(d, m)} / {pcell}")
            lines.append(f"| {m} | " + " | ".join(cells) + " |")
        lines.append("")
        lines.append("Pairs (segment ← its baseline): " + ", ".join(f"{a['seg']} {a['preset']} ← {b['seg']}"
                                                              for a, b in pairs) + "\n")
        for r in rows:
            if r["interrupted"]:
                lines.append(f"Segment {r['seg']} ({r['preset']}) was interrupted (the wall time is far longer than its "
                             "frames: the console slept): its frame times count, its CPU and core shares are left out.\n")
            if r["audio_pct"] is not None and r["audio_pct"] < AUDIO_MIN:
                fails.append(f"{scene} segment {r['seg']} ({r['preset']}): audio_pct {r['audio_pct']:.2f} < {AUDIO_MIN}"
                             " (the mixer missed blocks: audible gaps)")
    # U28: two NROs in one logs folder (A, B, A): each launch's preset means against the first launch's. U29: by launch,
    # not by build (the two A launches are two columns), the stalled segments left out.
    by_scene = {}
    for r in all_rows:
        if not r["event"]:
            by_scene.setdefault((r["file"], r["scene"]), {}).setdefault(f"{r['launch'] + 1}:{r['build']}", []).append(r)
    for (path, scene), builds in by_scene.items():
        if len(builds) < 2:
            continue
        names = list(builds)
        lines.append(f"## {scene}: each launch against launch {names[0]} (preset means; launches differ, so drift is not "
                     "paired)\n")
        lines.append("| preset | metric | " + " | ".join(names) + " | " + " | ".join(f"{n} Δ" for n in names[1:]) + " |")
        lines.append("|---" * (2 + 2 * len(names) - 1) + "|")
        for p in dict.fromkeys(r["preset"] for r in all_rows if (r["file"], r["scene"]) == (path, scene)):
            for m in metrics:
                s = [stats(r[m] for r in builds[n] if r["preset"] == p) for n in names]
                if not s[0]:
                    continue
                lines.append(f"| {p} | {m} | " + " | ".join(fmt(x[0], m) if x else "-" for x in s) + " | "
                             + " | ".join(signed(x[0] - s[0][0], m) if x else "-" for x in s[1:]) + " |")
        lines.append("")
        # U29: the GPU's time a frame follows the place, not the CPU build (U28 launch 3, the hospital: 42.5 ms against
        # 49.6): a launch more than 8 % off the first is another scene, its deltas no comparison.
        g0 = stats(r["gpu_ms"] for r in builds[names[0]])
        for n in names[1:]:
            g = stats(r["gpu_ms"] for r in builds[n])
            if g0 and g and abs(g[0] - g0[0]) > 0.08 * g0[0]:
                lines.append(f"Launch {n}: GPU {g[0]:.1f} ms a frame against {g0[0]:.1f}: another place (not the "
                             "reference scene), its deltas are not a comparison of builds.\n")
                warns.append(f"{scene} launch {n}: GPU {g[0]:.1f} vs {g0[0]:.1f} ms, another scene")
    if ref_path:
        ref = load(ref_path)
        lines.append(f"## Against the reference run {ref_path}\n")
        lines.append("| preset | fps ref → new | mixer_ms_block ref → new | gpu_ms ref → new |")
        lines.append("|---|---|---|---|")
        for p in sorted({r["preset"] for r in all_rows} & {r["preset"] for r in ref}):
            a = {m: stats(r[m] for r in ref if r["preset"] == p) for m in ("fps", "mixer_ms_block", "gpu_ms")}
            b = {m: stats(r[m] for r in all_rows if r["preset"] == p) for m in ("fps", "mixer_ms_block", "gpu_ms")}
            lines.append(f"| {p} | " + " | ".join(f"{fmt(a[m][0], m)} → {fmt(b[m][0], m)}" if a[m] and b[m] else "-"
                                                for m in ("fps", "mixer_ms_block", "gpu_ms")) + " |")
            if a["fps"] and b["fps"] and b["fps"][0] < a["fps"][0] * (1 - REF_FPS_DROP):
                warns.append(f"{p}: fps {a['fps'][0]:.2f} -> {b['fps'][0]:.2f} against the reference run")
            if a["mixer_ms_block"] and b["mixer_ms_block"] and b["mixer_ms_block"][0] > a["mixer_ms_block"][0] * (1 + REF_MIXER_RISE):
                warns.append(f"{p}: mixer {a['mixer_ms_block'][0]:.2f} -> {b['mixer_ms_block'][0]:.2f} ms a block")
        lines.append("\n(Scenes and session lengths differ between runs: a WARN here is a hint, the paired deltas "
                     "inside one session are the measurement.)\n")
    lines.append("## Verdict\n")
    for f in fails:
        lines.append(f"- **FAIL** {f}")
    for w in warns:
        lines.append(f"- WARN {w}")
    status = 1 if fails else 2 if warns else 0
    lines.append(f"- bench_compare: **{['PASS', 'FAIL', 'WARN'][status]}** (audio_pct >= {AUDIO_MIN} in every segment"
                 + (")" if not fails else " violated)"))
    return "\n".join(lines) + "\n", status


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", nargs="+")
    ap.add_argument("--baseline", default="CPU+audio")
    ap.add_argument("--ref", help="an older run's t4_bench.csv to compare the presets' means with")
    ap.add_argument("--metrics", default=",".join(METRICS))
    ap.add_argument("--out")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    text, status = report(a.csv, a.baseline, a.ref, a.metrics.split(","))
    if a.out:
        Path(a.out).write_text(text, encoding="utf-8")
    print(text, end="")
    return status


if __name__ == "__main__":
    sys.exit(main())
