#!/usr/bin/env python3
"""Self-test of bench_compare.py (U29) on a synthetic CSV shaped like U28's console run: launches A, B, A in one file,
a stalled segment (death and respawn) in the last launch, and that launch in another place (GPU off by > 8 %).
Checks: one section per launch (the two A launches apart), the stalled segment left out, the other place warned.
Exit 0 pass, 1 fail. Standard library only."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bench_compare  # noqa: E402

HEAD = ("seg,scene,preset,seconds,frames,fps,ft_mean_ms,ft_p50_ms,ft_p95_ms,ft_p99_ms,ft_max_ms,gpu_ms,audio_pct,"
        "build\n")
ROWS = [  # seg, preset, frames, ft_mean, p99, max, gpu, build
    (1, "U25audio", 626, 72.4, 82.2, 88.8, 49.7, "x+a"),
    (2, "U25audio", 603, 75.1, 85.2, 101.4, 49.5, "x+a"),
    (3, "U25audio", 635, 71.3, 81.8, 86.7, 49.3, "x+b"),
    (4, "U25audio", 635, 71.2, 82.8, 93.1, 48.4, "x+b"),
    (5, "U25audio", 1069, 42.3, 84.3, 552.6, 27.9, "x+a"),
    (6, "U25audio", 715, 63.4, 72.1, 77.4, 42.5, "x+a"),
]


def main():
    with tempfile.TemporaryDirectory() as d:
        csv = Path(d) / "t4_bench.csv"
        csv.write_text(HEAD + "".join(f"{s},S,{p},45.3,{n},{1000 / ft:.2f},{ft},{ft},{p99 - 4},{p99},{mx},{g},100,{b}\n"
                                      for s, p, n, ft, p99, mx, g, b in ROWS), encoding="utf-8")
        rows = bench_compare.load(csv)
        text, status = bench_compare.report([str(csv)], "U25audio", None, ["fps", "ft_mean_ms", "gpu_ms"])
    bad = []
    if [r["launch"] for r in rows] != [0, 0, 1, 1, 2, 2]:
        bad.append(f"launches {[r['launch'] for r in rows]}")
    if [r["seg"] for r in rows if r["event"]] != [5]:
        bad.append("segment 5 (the stall) not the only one left out")
    for want in ("launch 1:", "launch 2:", "launch 3:", "Segment 5 (U25audio, launch 3) left out",
                 "Launch 3:x+a: GPU 42.5"):
        if want not in text:
            bad.append(f"report lacks {want!r}")
    if status != 2:
        bad.append(f"status {status}, expected 2 (the other place warned)")
    print("FAIL " + "; ".join(bad) if bad else "PASS bench_compare: launches apart, the stall left out, the place warned")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
