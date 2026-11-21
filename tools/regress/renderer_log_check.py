#!/usr/bin/env python3
"""Theft4-NX regression: Renut's renderer from its logs (renut_*.log, console deko3d or PC D3D12).

  renderer_log_check.py --ref GOOD.log --new NEW.log     compare (exit 0 pass, 1 failure, 2 warnings only)
  renderer_log_check.py --new NEW.log                    print one log's signature
  add --json to get the signatures and findings as JSON

A log's signature: renderer, the 10 s windows (fps, draws), the first gameplay window (draws >= GAMEPLAY_DRAWS),
EDRAM depth restore lines, depth / colour hand-over counters summed from the first gameplay window, uam compiles
failed, error lines by kind (level [error]/[critical], "FAILED", "is in no GLSL package", "did not unpack").
The rules are the RULES table below: one line each, the keys they implicate named.
Standard library only.
"""
import argparse
import json
import re
import statistics
import sys

GAMEPLAY_DRAWS = 20000  # draws in a 10 s window: the intro / loading screens draw ~700-12,000, the first scene 60,000+

PREFIX = re.compile(r"^\[[^\]]*\] \[(\w+)\] \[(\w+)\] \[t\d+\] ")
WINDOW = re.compile(r"\[renut\] ([\d.]+) s: (\d+) game frames \(([\d.]+) fps\).*?; (\d+) draws")
HANDOVER = re.compile(r"\[renut\] (depth|colour) hand-over \(\w+\): (\d+) resolves not drawn, (\d+) binds of a "
                      r"target's image, (\d+) images taken")
UAM = re.compile(r"\[renut\] deko3d: (\d+) draws .*?uam (\d+) compiles \(avg [\d.]+ ms, (\d+) failed")
RENDERER = re.compile(r"Renderer: (\S+) on (.+)$")
ERROR_MARKS = ("FAILED", "is in no GLSL package", "did not unpack")


def error_kind(level, cat, msg):
    m = re.sub(r"'[^']*'|\"[^\"]*\"", "'…'", msg)
    m = re.sub(r"\b0x[0-9a-fA-F]+\b|\b[0-9A-F]{6,}\b", "H", m)
    m = re.sub(r"\d+", "N", m)
    return f"[{level}] [{cat}] {m[:160]}"


def signature(path):
    s = {"log": path, "renderer": "?", "gpu": "", "windows": [], "gameplay_window": None, "restores": 0,
         "restore_stencil": 0, "depth_handover": 0, "colour_handover": 0, "depth_handover_all": 0,
         "colour_handover_all": 0, "uam_compiles": 0, "uam_failed": 0, "deko3d_draws": 0, "errors": {}}
    in_gameplay = False
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            p = PREFIX.match(line)
            level, cat, msg = (p.group(1), p.group(2), line[p.end():]) if p else ("", "", line)
            if (m := WINDOW.search(msg)):
                s["windows"].append({"s": float(m.group(1)), "frames": int(m.group(2)), "fps": float(m.group(3)),
                                     "draws": int(m.group(4))})
                # window 0 is the boot (~300,000 draws of warm-up on the console, 1.7 M on the PC): never gameplay
                if not in_gameplay and len(s["windows"]) > 1 and int(m.group(4)) >= GAMEPLAY_DRAWS:
                    in_gameplay = True
                    s["gameplay_window"] = len(s["windows"]) - 1
            elif (m := HANDOVER.search(msg)):
                n = int(m.group(2)) + int(m.group(3)) + int(m.group(4))
                s[f"{m.group(1)}_handover_all"] += n
                if in_gameplay:
                    s[f"{m.group(1)}_handover"] += n
            elif "[renut] EDRAM depth restore (" in msg:
                s["restores"] += 1
            elif "[renut] EDRAM depth restore's stencil" in msg:
                s["restore_stencil"] += 1
            elif (m := UAM.search(msg)):  # cumulative counters: the last line holds the session's totals
                s["deko3d_draws"] = int(m.group(1))
                s["uam_compiles"] = int(m.group(2))
                s["uam_failed"] = int(m.group(3))
            elif (m := RENDERER.search(msg)):
                s["renderer"], s["gpu"] = m.group(1), m.group(2)
            if level in ("error", "critical") or any(k in msg for k in ERROR_MARKS):
                k = error_kind(level, cat, msg)
                s["errors"][k] = s["errors"].get(k, 0) + 1
    g = s["windows"][s["gameplay_window"]:] if s["gameplay_window"] is not None else []
    s["gameplay_windows"] = len(g)
    s["fps"] = [min(w["fps"] for w in g), statistics.median(w["fps"] for w in g), max(w["fps"] for w in g)] if g else None
    s["draws"] = [min(w["draws"] for w in g), statistics.median(w["draws"] for w in g), max(w["draws"] for w in g)] if g else None
    return s


def med(x, i=1):
    return x[i] if x else 0


# The rules: (id, level, condition on (ref, new), message, subsystem, keys implicated). A condition sees two
# signatures; add a line here for a new symptom.
RULES = [
    ("never_gameplay", "FAIL", lambda r, n: r["gameplay_window"] is not None and n["gameplay_window"] is None,
     "the new log never reaches gameplay (no 10 s window with >= %d draws): crash, hang or a short run" % GAMEPLAY_DRAWS,
     "renderer", []),
    ("depth_restore_missing", "FAIL", lambda r, n: r["restores"] > 0 and n["restores"] == 0,
     "EDRAM depth restore not running (ref {r[restores]} lines, new 0): GTA IV's scene goes see-through (U23)",
     "renderer/EDRAM", ["sasrt_renut_depth_restore", "gta4_renut_depth_restore_stencil_fast"]),
    ("depth_restore_fewer", "WARN", lambda r, n: n["restores"] > 0 and n["restores"] < r["restores"] / 2,
     "far fewer EDRAM depth restores (ref {r[restores]}, new {n[restores]})", "renderer/EDRAM",
     ["sasrt_renut_depth_restore"]),
    ("restore_stencil_missing", "FAIL", lambda r, n: r["restore_stencil"] > 0 and n["restore_stencil"] == 0,
     "the depth restore's stencil pass is gone (ref {r[restore_stencil]} lines, new 0)", "renderer/EDRAM",
     ["gta4_renut_depth_restore_stencil_fast", "sasrt_renut_depth_restore"]),
    ("depth_handover_new", "FAIL", lambda r, n: r["depth_handover"] == 0 and n["depth_handover"] > 0,
     "depth hand-over active in gameplay (new {n[depth_handover]}, ref 0): resolves not drawn / images taken where "
     "the reference drew them (U23's symptom with the restore off)", "renderer/deko3d",
     ["banjo_deko3d_depth_handover", "sasrt_renut_depth_restore"]),
    ("colour_handover_new", "WARN", lambda r, n: r["colour_handover"] == 0 and n["colour_handover"] > 0,
     "colour hand-over active in gameplay (new {n[colour_handover]}, ref 0)", "renderer/deko3d",
     ["banjo_deko3d_color_handover"]),
    ("uam_failed", "FAIL", lambda r, n: n["uam_failed"] > r["uam_failed"],
     "uam shader compiles failed: new {n[uam_failed]}, ref {r[uam_failed]}", "renderer/shaders",
     ["deko3d shader package (DKSH cache, gta4_dksh_cache.py)"]),
    ("new_error_kinds", "FAIL", lambda r, n: bool(set(n["errors"]) - set(r["errors"])),
     "error lines of a kind the reference does not have (listed below)", "renderer/log", []),
    ("errors_more", "WARN", lambda r, n: any(c > 2 * r["errors"][k] + 5 for k, c in n["errors"].items() if k in r["errors"]),
     "an error kind of the reference is much more frequent (listed below)", "renderer/log", []),
    ("draws_drop", "WARN", lambda r, n: r["draws"] and n["draws"] and med(n["draws"]) < 0.5 * med(r["draws"]),
     "median draws per 10 s in gameplay dropped by more than half (ref {rd}, new {nd}): another scene, or draws lost",
     "renderer", []),
    ("fps_drop", "WARN", lambda r, n: r["fps"] and n["fps"] and med(n["fps"]) < 0.8 * med(r["fps"]),
     "median gameplay fps dropped by more than 20 % (ref {rf}, new {nf}); compare benchmarks, not logs", "performance",
     []),
    ("renderer_differs", "WARN", lambda r, n: r["renderer"] != n["renderer"],
     "comparing {r[renderer]} with {n[renderer]}: deko3d-only counters (hand-overs, uam) mean nothing across them",
     "renderer", []),
]


def compare(ref, new):
    findings = []
    for rid, level, cond, msg, subsystem, keys in RULES:
        try:
            hit = cond(ref, new)
        except (TypeError, KeyError, ZeroDivisionError):
            hit = False
        if hit:
            text = msg.format(r=ref, n=new, rd=med(ref["draws"]), nd=med(new["draws"]), rf=med(ref["fps"]),
                              nf=med(new["fps"]))
            f = {"rule": rid, "level": level, "message": text, "subsystem": subsystem, "keys": keys}
            if rid == "new_error_kinds":
                f["details"] = sorted(set(new["errors"]) - set(ref["errors"]))
            if rid == "errors_more":
                f["details"] = [f"{k}: {ref['errors'][k]} -> {c}" for k, c in new["errors"].items()
                                if k in ref["errors"] and c > 2 * ref["errors"][k] + 5]
            findings.append(f)
    return findings


def show(s):
    fps = "-" if not s["fps"] else "%.1f / %.1f / %.1f" % tuple(s["fps"])
    draws = "-" if not s["draws"] else "%d / %d / %d" % tuple(s["draws"])
    return [("renderer", f"{s['renderer']} ({s['gpu']})"), ("10 s windows", len(s["windows"])),
            ("first gameplay window", s["gameplay_window"]), ("gameplay fps min/med/max", fps),
            ("gameplay draws/10 s min/med/max", draws), ("EDRAM depth restore lines", s["restores"]),
            ("restore stencil lines", s["restore_stencil"]), ("depth hand-over (gameplay)", s["depth_handover"]),
            ("colour hand-over (gameplay)", s["colour_handover"]), ("uam compiles / failed",
             f"{s['uam_compiles']} / {s['uam_failed']}"), ("error kinds / lines",
             f"{len(s['errors'])} / {sum(s['errors'].values())}")]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ref", help="the last good run's log")
    ap.add_argument("--new", required=True, help="the log under test")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    new = signature(a.new)
    ref = signature(a.ref) if a.ref else None
    findings = compare(ref, new) if ref else []
    if a.json:
        json.dump({"ref": ref, "new": new, "findings": findings}, sys.stdout, indent=1, default=str)
        print()
    else:
        rows = show(new)
        refrows = show(ref) if ref else [(k, "") for k, _ in rows]
        print(f"ref: {a.ref or '-'}\nnew: {a.new}")
        print(f"  {'':34} {'ref':>28}   {'new':>28}")
        for (k, v), (_, rv) in zip(rows, refrows):
            print(f"  {k:34} {str(rv):>28}   {str(v):>28}")
        for f in findings:
            print(f"{f['level']} [{f['rule']}] {f['message']}" + (f"  (keys: {', '.join(f['keys'])})" if f["keys"] else ""))
            for d in f.get("details", [])[:20]:
                print(f"       {d}")
        if ref:
            keys = sorted({k for f in findings if f["level"] == "FAIL" for k in f["keys"]})
            if keys:
                print("implicated keys: " + ", ".join(keys))
    status = 1 if any(f["level"] == "FAIL" for f in findings) else 2 if findings else 0
    if ref and not a.json:
        print("renderer_log_check: " + ["PASS", "FAIL", "WARN"][status])
    return status


if __name__ == "__main__":
    sys.exit(main())
