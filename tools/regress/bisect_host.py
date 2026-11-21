#!/usr/bin/env python3
"""Theft4-NX regression: find the first commit that breaks a HOST test, with git bisect in a separate worktree.

  bisect_host.py --test NAME --good REV --bad REV [--dry-run] [--quick]

NAME is one of run_all.py's host tests (test_audio_nx, test_bench_plan, test_fpcr_one_mode, diff_bench) or
config_check (config_check.py check --rev <commit>: the required keys and the tomls of that commit). Only tests that
build and run on the PC are bisectable: a renderer log, a console benchmark or anything needing the NRO is not (for
those, bisect by hand with builds; config_check often finds the cause of a renderer regression without one).

The main working tree is never touched: `git worktree add --detach out/regress/bisect-wt <bad>`, `git bisect` runs
there (the worktree has its own bisect state), then `git bisect reset` and `git worktree remove --force` clean up.
The test's build and run commands come from run_all.py and are run in the worktree; the test source is the one each
commit has (a commit without it is skipped: exit 125). The test files of tools/regress (diff_bench.cpp) are taken
from the CURRENT tree, so an older commit is measured with today's harness.
Standard library only.
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_all  # noqa: E402

REPO = run_all.REPO
WT = REPO / "out" / "regress" / "bisect-wt"
TESTS = list(run_all.HOST_TESTS) + ["config_check"]


def git(*args, cwd=REPO, check=True):
    r = subprocess.run(["git", "-C", str(cwd), *args], capture_output=True, text=True)
    if check and r.returncode != 0:
        raise SystemExit(f"git {' '.join(args)} failed: {r.stderr.strip()}")
    return r.stdout.strip()


def run_one(test, root, quick):
    """The `git bisect run` step: 0 good, 1 bad, 125 cannot test this commit."""
    out = REPO / "out" / "regress" / "bisect-run"
    out.mkdir(parents=True, exist_ok=True)
    if test == "config_check":
        rev = git("rev-parse", "HEAD", cwd=root)
        r = subprocess.run([sys.executable, str(HERE / "config_check.py"), "check", "--rev", rev], capture_output=True,
                           text=True)
        print(r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr.strip())
        return 1 if r.returncode == 1 else 0  # warnings (snapshot drift) are not "bad"
    src = run_all.HOST_TESTS[test][1]
    if src.startswith("tools/regress/"):  # today's harness, on that commit's code
        dst = root / src
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(REPO / src, dst)
    status, summary, _ = run_all.host_test(test, root, out, quick)
    print(f"{status}: {summary}")
    if status == "SKIP" or summary.startswith("build failed") or status == "WARN":
        return 125
    return 0 if status == "PASS" else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--test", required=True, choices=TESTS)
    ap.add_argument("--good")
    ap.add_argument("--bad")
    ap.add_argument("--dry-run", action="store_true", help="print the plan, change nothing")
    ap.add_argument("--quick", action="store_true", help="diff_bench --quick")
    ap.add_argument("--run-one", metavar="ROOT", help=argparse.SUPPRESS)  # internal: the step git bisect runs
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    if a.run_one:
        return run_one(a.test, Path(a.run_one), a.quick)
    if not (a.good and a.bad):
        ap.error("--good and --bad are required")
    good, bad = git("rev-parse", "--short", a.good), git("rev-parse", "--short", a.bad)
    n = git("rev-list", "--count", f"{good}..{bad}")
    step = [sys.executable, str(Path(__file__).resolve()), "--test", a.test, "--run-one", str(WT)] + \
        (["--quick"] if a.quick else [])
    plan = [f"git worktree add --detach {WT} {bad}",
            f"(in the worktree) git bisect start {bad} {good}      # {n} commits in {good}..{bad}",
            f"(in the worktree) git bisect run {' '.join(step)}",
            "(in the worktree) git bisect reset",
            f"git worktree remove --force {WT}"]
    print(f"bisect {a.test}: good {good}, bad {bad}\n" + "\n".join("  " + p for p in plan))
    if a.dry_run:
        return 0
    if WT.exists():
        raise SystemExit(f"{WT} exists (a bisect left over?): remove it with git worktree remove --force {WT}")
    git("worktree", "add", "--detach", str(WT), bad)
    first = None
    try:
        git("bisect", "start", bad, good, cwd=WT)
        r = subprocess.run(["git", "-C", str(WT), "bisect", "run", *step], capture_output=True, text=True)
        print(r.stdout)
        first = next((ln for ln in r.stdout.splitlines() if "is the first bad commit" in ln), None)
        print(f"FIRST BAD COMMIT: {first.split()[0]}" if first else "no first bad commit found (see the output above)")
        git("bisect", "reset", cwd=WT, check=False)
    finally:
        git("worktree", "remove", "--force", str(WT), check=False)
    return 0 if first else 1


if __name__ == "__main__":
    sys.exit(main())
