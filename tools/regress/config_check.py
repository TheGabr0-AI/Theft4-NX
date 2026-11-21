#!/usr/bin/env python3
"""Theft4-NX regression: the cvars' effective defaults for GTA IV on the Switch (C++ default, or the value
ultimate/app/gta4_switch_defaults.toml sets, which the NRO embeds and applies first).

  config_check.py check   [--toml X.toml ...]      required keys, unknown/ill-typed toml keys, presets, snapshot
  config_check.py snapshot [--rev REV] --out tools/regress/defaults_snapshot.json   (or > file from cmd/bash)
  config_check.py diff --from REV [--to REV|WORKTREE]   every effective default changed / added / removed
  config_check.py show NAME [--rev REV]                where a cvar is defined and what it resolves to

Works on the working tree (WORKTREE) or on any git revision (files read with git show REV:PATH).
Exit code: 0 pass, 1 failure, 2 warnings only.
Standard library only (tomllib: Python 3.11+).
"""
import argparse
import difflib
import json
import re
import subprocess
import sys
import tomllib
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
SRC_DIRS = ["ultimate/app/src", "ultimate/sdk/src"]
DEFAULTS_TOML = "ultimate/app/gta4_switch_defaults.toml"
PLAYER_TOML = "ultimate/app/gta4_switch.toml"
DEBUG_OPTIONS_CPP = "ultimate/app/src/cpu/gta4_debug_options.cpp"
DEBUG_OPTIONS_H = "ultimate/app/src/cpu/gta4_debug_options.h"
BENCH_PLAN_H = "ultimate/app/src/cpu/bench_plan.h"
REQUIRED = HERE / "required_keys.toml"
SNAPSHOT = HERE / "defaults_snapshot.json"
WORKTREE = "WORKTREE"

TYPES = {"BOOL": "bool", "INT32": "int", "INT64": "int", "UINT32": "int", "UINT64": "int", "DOUBLE": "float",
         "STRING": "string"}
DEF_RE = re.compile(r"\bREXCVAR_DEFINE_(BOOL|INT32|INT64|UINT32|UINT64|DOUBLE|STRING)\s*\(")


# ---------------------------------------------------------------------------------------------------------------------
# Reading a tree: the working tree or a git revision.
class Tree:
    def __init__(self, rev=WORKTREE):
        self.rev = rev

    def git(self, *args):
        r = subprocess.run(["git", "-C", str(REPO), *args], capture_output=True)
        if r.returncode != 0:
            raise RuntimeError(f"git {' '.join(args)}: {r.stderr.decode(errors='replace').strip()}")
        return r.stdout.decode("utf-8", errors="replace")

    def read(self, path):
        """The file's text, or None when it does not exist in this tree."""
        if self.rev == WORKTREE:
            p = REPO / path
            return p.read_text(encoding="utf-8", errors="replace") if p.is_file() else None
        if path in getattr(self, "cache", {}):
            return self.cache[path]
        try:
            return self.git("show", f"{self.rev}:{path}")
        except RuntimeError:
            return None

    def prefetch(self, paths):
        """git show REV:PATH for many paths in one process (git cat-file --batch): ~1 s instead of ~30 on Windows."""
        if self.rev == WORKTREE or not paths:
            return
        r = subprocess.run(["git", "-C", str(REPO), "cat-file", "--batch"], capture_output=True,
                           input="".join(f"{self.rev}:{p}\n" for p in paths).encode())
        data, pos, self.cache = r.stdout, 0, {}
        for p in paths:
            nl = data.index(b"\n", pos)
            head = data[pos:nl].split()
            pos = nl + 1
            if len(head) == 3:  # <sha> blob <size>
                size = int(head[2])
                self.cache[p] = data[pos:pos + size].decode("utf-8", errors="replace")
                pos += size + 1
            else:  # "<object> missing"
                self.cache[p] = None

    def cvar_files(self):
        """Every .cpp/.h under SRC_DIRS that mentions REXCVAR_DEFINE_."""
        if self.rev == WORKTREE:
            out = []
            for d in SRC_DIRS:
                for p in (REPO / d).rglob("*"):
                    if p.suffix in (".cpp", ".h", ".hpp", ".cc", ".inc") and p.is_file():
                        if "REXCVAR_DEFINE_" in p.read_text(encoding="utf-8", errors="replace"):
                            out.append(p.relative_to(REPO).as_posix())
            return sorted(out)
        # git ls-tree lists the tree; git grep -l keeps the files that define cvars (one process instead of thousands).
        listed = set(self.git("ls-tree", "-r", "--name-only", self.rev, "--", *SRC_DIRS).split())
        r = subprocess.run(["git", "-C", str(REPO), "grep", "-l", "-F", "REXCVAR_DEFINE_", self.rev, "--", *SRC_DIRS],
                           capture_output=True)
        hits = [ln.split(":", 1)[1] for ln in r.stdout.decode(errors="replace").splitlines() if ":" in ln]
        return sorted(h for h in hits if h in listed and Path(h).suffix in (".cpp", ".h", ".hpp", ".cc", ".inc"))


# ---------------------------------------------------------------------------------------------------------------------
# A small C++ scanner: comments blanked (same length, newlines kept), balanced argument lists, #define bodies.
def strip_comments(s):
    out, i, n = [], 0, len(s)
    while i < n:
        c = s[i]
        if c == '"' or c == "'":
            j = i + 1
            while j < n and s[j] != c:
                j += 2 if s[j] == "\\" else 1
            out.append(s[i:j + 1])
            i = j + 1
        elif s.startswith("//", i):
            j = s.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif s.startswith("/*", i):
            j = s.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", s[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def balanced(s, i):
    """s[i] is an opening bracket: returns (index after its closing one, [top-level comma-separated args])."""
    pairs = {"(": ")", "{": "}", "[": "]"}
    stack, args, start, j = [], [], i + 1, i
    while j < len(s):
        c = s[j]
        if c in "\"'":
            k = j + 1
            while k < len(s) and s[k] != c:
                k += 2 if s[k] == "\\" else 1
            j = k + 1
            continue
        if c in pairs:
            stack.append(pairs[c])
        elif stack and c == stack[-1]:
            stack.pop()
            if not stack:
                args.append(s[start:j].strip())
                return j + 1, args
        elif c == "," and len(stack) == 1:
            args.append(s[start:j].strip())
            start = j + 1
        j += 1
    raise ValueError("unbalanced brackets")


def c_string(expr):
    """'"ab" "cd"' -> 'abcd'; None if expr is not only string literals."""
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', expr)
    if not parts or re.sub(r'"(?:[^"\\]|\\.)*"', "", expr).strip():
        return None
    return "".join(parts).replace('\\"', '"').replace("\\n", "\n").replace("\\\\", "\\")


def c_number(expr):
    e = re.sub(r"(?<=[0-9a-fA-F.])([uUlLfF]+)\b", "", expr.strip())
    e = re.sub(r"\bstatic_cast<\w+>", "", e)
    if not re.fullmatch(r"[0-9a-fA-FxX.eE+\-*/()<>|&~ \t]+", e):
        return None
    try:
        return eval(e, {"__builtins__": {}}, {})  # numbers and operators only (checked just above)
    except Exception:
        return None


def normalize(typ, expr):
    """A C++ default expression as a Python value; ('expr', text) when it is not a literal."""
    e = " ".join(expr.split())
    if typ == "bool":
        if e in ("true", "false"):
            return e == "true"
    elif typ == "int":
        v = c_number(e)
        if isinstance(v, int) or (isinstance(v, float) and v.is_integer()):
            return int(v)
    elif typ == "float":
        v = c_number(e)
        if v is not None:
            return float(v)
    elif typ == "string":
        v = c_string(e)
        if v is not None:
            return v
        if e in ("\"\"", "std::string()", "{}"):
            return ""
    return ("expr", e)


def define_spans(text):
    """[(start, end, match)] of every #define with its continuation lines."""
    spans = []
    for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)(?:\(([^)]*)\))?", text, re.M):
        end = m.end()
        while True:
            nl = text.find("\n", end)
            if nl < 0:
                end = len(text)
                break
            if text[nl - 1] == "\\" or text[nl - 2:nl] == "\\\r":
                end = nl + 1
            else:
                end = nl
                break
        spans.append((m.start(), end, m))
    return spans


SWITCH_ON = {"__SWITCH__", "REX_PLATFORM_SWITCH", "__NX__"}
SWITCH_OFF = {"_WIN32", "_WIN64", "_MSC_VER", "REX_PLATFORM_WIN32", "__APPLE__", "REX_PLATFORM_MAC", "__ANDROID__"}


def platform_value(kw, cond):
    """True/False when a #if is known on/off for the Switch build, None otherwise."""
    c = " ".join(cond.split())
    neg = kw == "ifndef"
    m = re.fullmatch(r"(!\s*)?(?:defined\s*\(?\s*)?(\w+)\s*\)?", c)
    if not m:
        return None
    neg ^= bool(m.group(1))
    v = True if m.group(2) in SWITCH_ON else False if m.group(2) in SWITCH_OFF else None
    return None if v is None else v != neg


def switch_off_lines(text):
    """off[i] is True when line i+1 sits in an #if branch known to be off in the Switch build."""
    stack, off = [], []  # each: [value of the current branch, a branch was taken, an unknown branch was seen]
    for line in text.split("\n"):
        m = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if m:
            kw, cond = m.groups()
            if kw in ("if", "ifdef", "ifndef"):
                v = platform_value(kw, cond)
                stack.append([v, v is True, v is None])
            elif stack and kw == "elif":
                top = stack[-1]
                v = None if top[2] else (False if top[1] else platform_value("if", cond))
                stack[-1] = [v, top[1] or v is True, top[2] or v is None]
            elif stack and kw == "else":
                top = stack[-1]
                stack[-1] = [None if top[2] else not top[1], True, top[2]]
            elif stack and kw == "endif":
                stack.pop()
        off.append(any(s[0] is False for s in stack))
    return off


def expand_macros(text):
    """Blanks #define bodies that define cvars and returns [(line, expanded text)] of their invocations (not those
    inside another #define: e.g. BANJO_HOT_HOOK's, whose keys come from generated .inc files this checker does not
    read)."""
    expansions = []
    macros = {}
    spans = define_spans(text)
    for start, end, m in spans:
        body = text[m.end():end]
        if m.group(2) is None or "REXCVAR_DEFINE_" not in body:
            continue
        macros[m.group(1)] = ([p.strip() for p in m.group(2).split(",") if p.strip()], body.replace("\\\n", " "))
        text = text[:start] + re.sub(r"[^\n]", " ", text[start:end]) + text[end:]
    for name, (params, body) in macros.items():
        for m in re.finditer(r"\b%s\s*\(" % re.escape(name), text):
            if any(s <= m.start() < e for s, e, _ in spans):
                continue
            try:
                _, args = balanced(text, m.end() - 1)
            except ValueError:
                continue
            b = body
            for p, a in zip(params, args):
                b = re.sub(r"(?<!#)#\s*%s\b" % p, lambda _: '"' + a.replace('"', '\\"') + '"', b)  # #p
                b = re.sub(r"\b%s\b" % p, lambda _: a, b)
            b = re.sub(r"\s*##\s*", "", b)
            expansions.append((text.count("\n", 0, m.start()) + 1, b))
    return text, expansions


def parse_defs(text, path, off, line0=None):
    out = []
    for m in DEF_RE.finditer(text):
        try:
            end, args = balanced(text, m.end() - 1)
        except ValueError:
            continue
        if len(args) < 2 or not re.fullmatch(r"\w+", args[0]):
            continue
        typ = TYPES[m.group(1)]
        line = line0 or text.count("\n", 0, m.start()) + 1
        d = {"name": args[0], "type": typ, "cpp": normalize(typ, args[1]), "cpp_text": " ".join(args[1].split()),
             "where": f"{path}:{line}", "not_switch": off[line - 1] if line - 1 < len(off) else False}
        # the chained calls: .range(a, b), .allowed({...}), .lifecycle(...)
        rest = end
        while True:
            c = re.match(r"\s*\.\s*(\w+)\s*\(", text[rest:])
            if not c:
                break
            try:
                rest2, cargs = balanced(text, rest + c.end() - 1)
            except ValueError:
                break
            if c.group(1) == "range" and len(cargs) == 2:
                d["range"] = [c_number(cargs[0]), c_number(cargs[1])]
            elif c.group(1) == "allowed":
                d["allowed"] = re.findall(r'"((?:[^"\\]|\\.)*)"', cargs[0] if cargs else "")
            rest = rest2
        out.append(d)
    return out


def scan_cvars(tree):
    """{name: definition}; other definitions of the same name are kept under 'dups'. The one the Switch build
    compiles wins (#if REX_PLATFORM_SWITCH / _WIN32 branches are understood; other #if conditions are taken as on)."""
    cvars = {}
    files = tree.cvar_files()
    tree.prefetch(files)
    for path in files:
        text = tree.read(path)
        if text is None:
            continue
        text = strip_comments(text)
        off = switch_off_lines(text)
        text, expansions = expand_macros(text)
        defs = parse_defs(text, path, off)
        for line, body in expansions:
            defs += parse_defs(body, path, off, line)
        for d in defs:
            old = cvars.get(d["name"])
            if old is None:
                cvars[d["name"]] = d
            elif old["not_switch"] and not d["not_switch"]:
                d["dups"] = old.pop("dups", []) + [old]
                cvars[d["name"]] = d
            else:
                old.setdefault("dups", []).append(d)
    return cvars


# ---------------------------------------------------------------------------------------------------------------------
# TOML: flattened as the SDK does (cvar.cpp ApplyTomlTable: [table] key -> table_key).
def flatten(table, prefix=""):
    out = {}
    for k, v in table.items():
        key = f"{prefix}_{k}" if prefix else k
        if isinstance(v, dict):
            out.update(flatten(v, key))
        else:
            out[key] = v
    return out


def read_toml(text, origin):
    try:
        return flatten(tomllib.loads(text))
    except tomllib.TOMLDecodeError as e:
        raise SystemExit(f"FAIL {origin}: TOML does not parse: {e}")


def coerce(typ, v):
    """A toml value as the cvar's type would take it, or raises ValueError (cvar.cpp: to a string, then parsed)."""
    if typ == "bool":
        if isinstance(v, bool):
            return v
        if isinstance(v, str) and v.lower() in ("true", "false", "1", "0"):
            return v.lower() in ("true", "1")
    elif typ == "int":
        if isinstance(v, int) and not isinstance(v, bool):
            return v
        if isinstance(v, str) and re.fullmatch(r"-?\d+", v.strip()):
            return int(v)
    elif typ == "float":
        if isinstance(v, (int, float)) and not isinstance(v, bool):
            return float(v)
        if isinstance(v, str):
            try:
                return float(v)
            except ValueError:
                pass
    elif typ == "string":
        if isinstance(v, bool):
            return "true" if v else "false"
        return str(v)
    raise ValueError(f"{v!r} is not a {typ}")


def canon(v):
    """One comparable text for a value."""
    if isinstance(v, tuple):
        return f"<{v[1]}>"
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, float):
        return repr(v)
    if isinstance(v, int):
        return str(v)
    return json.dumps(v)


def effective(tree):
    cvars = scan_cvars(tree)
    text = tree.read(DEFAULTS_TOML)
    toml = read_toml(text, f"{tree.rev}:{DEFAULTS_TOML}") if text is not None else {}
    eff = {}
    for name, d in cvars.items():
        e = {"type": d["type"], "cpp": d["cpp"], "where": d["where"], "source": "cpp", "value": d["cpp"]}
        if name in toml:
            try:
                e["value"] = coerce(d["type"], toml[name])
            except ValueError:
                e["value"] = ("expr", f"bad toml value {toml[name]!r}")
            e["source"] = "toml"
        eff[name] = e
    return cvars, toml, eff


# ---------------------------------------------------------------------------------------------------------------------
class Report:
    def __init__(self):
        self.fails, self.warns, self.infos = [], [], []

    def fail(self, msg):
        self.fails.append(msg)

    def warn(self, msg):
        self.warns.append(msg)

    def info(self, msg):
        self.infos.append(msg)

    def print(self):
        for tag, items in (("FAIL", self.fails), ("WARN", self.warns), ("INFO", self.infos)):
            for m in items:
                print(f"{tag} {m}")
        status = "FAIL" if self.fails else "WARN" if self.warns else "PASS"
        print(f"config_check: {status} ({len(self.fails)} failures, {len(self.warns)} warnings)")
        return 1 if self.fails else 2 if self.warns else 0


def check_toml_keys(rep, cvars, toml, origin):
    for key, v in toml.items():
        d = cvars.get(key)
        if d is None:
            near = difflib.get_close_matches(key, cvars.keys(), n=3, cutoff=0.75)
            rep.fail(f"{origin}: '{key}' is no cvar (the SDK keeps it pending and ignores it)"
                     + (f"; near: {', '.join(near)}" if near else ""))
            continue
        try:
            val = coerce(d["type"], v)
        except ValueError as e:
            rep.fail(f"{origin}: {key} = {v!r}: {e} (defined {d['where']})")
            continue
        r = d.get("range")
        if r and None not in r and isinstance(val, (int, float)) and not (r[0] <= val <= r[1]):
            rep.fail(f"{origin}: {key} = {val} outside its .range({r[0]}, {r[1]}) ({d['where']})")
        if d.get("allowed") and str(val) not in d["allowed"]:
            rep.fail(f"{origin}: {key} = {val!r} not one of {d['allowed']} ({d['where']})")


def preset_names(tree):
    """(bench_plan.h kKeys, gta4_debug_options.cpp kNames, gta4_debug_options.h enum names)."""
    def strings_of(text, var):
        m = re.search(var + r"\s*\[\s*\]\s*=\s*\{", text or "")
        if not m:
            return None
        _, args = balanced(text, m.end() - 1)
        return [c_string(a) for a in args if a]
    plan = strip_comments(tree.read(BENCH_PLAN_H) or "")
    opts = strip_comments(tree.read(DEBUG_OPTIONS_CPP) or "")
    hdr = strip_comments(tree.read(DEBUG_OPTIONS_H) or "")
    m = re.search(r"enum\s+Preset\s*\{", hdr)
    enum = None
    if m:
        _, args = balanced(hdr, m.end() - 1)
        enum = [a.split("=")[0].strip() for a in args if a]
    return strings_of(plan, "kKeys"), strings_of(opts, "kNames"), enum


def squash(name):
    return "".join(c for c in name.lower() if c.isalnum())


def check_presets(rep, tree, cvars, eff, variant_tomls):
    keys, names, enum = preset_names(tree)
    if not (keys and names and enum):
        rep.fail(f"presets: could not read kKeys ({BENCH_PLAN_H}), kNames ({DEBUG_OPTIONS_CPP}) or enum Preset "
                 f"({DEBUG_OPTIONS_H})")
        return
    if enum[-1] != "kPresetCount":
        rep.fail(f"presets: enum Preset does not end with kPresetCount ({enum[-1]})")
    enum = [e for e in enum if e != "kPresetCount"]
    if not (len(keys) == len(names) == len(enum)):
        rep.fail(f"presets: {len(keys)} kKeys (bench_plan.h), {len(names)} kNames (PresetName), {len(enum)} enum "
                 f"values before kPresetCount: they must match")
    for i, (k, n, e) in enumerate(zip(keys, names, enum)):
        if squash(n) != k or squash(e[1:]) != k:
            rep.fail(f"presets: index {i}: kKeys '{k}', kNames '{n}', enum {e} are not the same preset (order?)")
    # the debug menu's option keys (and U25's comparison table) must be cvars; their default choice should be the NRO's
    text = strip_comments(tree.read(DEBUG_OPTIONS_CPP) or "")
    pair = r'\{\s*"([^"]*)"\s*,\s*"([^"]*)"\s*\}'
    funcs = {m.group(1): re.findall(pair, balanced(text, m.end() - 1)[1][0])
             for m in re.finditer(r"std::vector<Choice>\s+(\w+)\(\)\s*\{", text)}
    n_opts = 0
    for m in re.finditer(r"push_back\(\s*\{", text):
        _, args = balanced(text, m.end() - 1)
        key = c_string(args[0]) if args else None
        if not key:
            continue  # Header(...) rows
        n_opts += 1
        if key not in cvars:
            near = difflib.get_close_matches(key, cvars.keys(), n=3, cutoff=0.75)
            rep.fail(f"debug option '{key}' ({DEBUG_OPTIONS_CPP}) is no cvar" + (f"; near: {', '.join(near)}" if near else ""))
            continue
        ch = args[3]
        choices = funcs.get(ch[:-2]) if ch.endswith("()") else re.findall(pair, ch)
        try:
            raw = choices[int(args[4])][1]
            if canon(coerce(eff[key]["type"], raw)) != canon(eff[key]["value"]):
                rep.warn(f"debug option '{key}': the menu's default choice is {raw!r} but the NRO's effective default is "
                         f"{canon(eff[key]['value'])} ({eff[key]['source']}, {eff[key]['where']})")
        except (TypeError, IndexError, ValueError, KeyError):
            rep.warn(f"debug option '{key}': its default choice could not be read")
    for m in re.finditer(r'\{\s*"(\w+)"\s*,\s*"[^"]*"\s*,\s*(?:true|false)\s*\}', text):
        if m.group(1) not in cvars:
            rep.fail(f"U25 comparison key '{m.group(1)}' ({DEBUG_OPTIONS_CPP}) is no cvar")
    rep.info(f"presets: {len(keys)} consistent names; {n_opts} debug options read")
    for origin, toml in variant_tomls:
        if "t4_preset" in toml and squash(str(toml["t4_preset"])) not in keys:
            rep.fail(f"{origin}: t4_preset = {toml['t4_preset']!r} is no preset (one of {', '.join(names)})")
        if "t4_bench_plan" in toml:
            for item in str(toml["t4_bench_plan"]).split(","):
                if item.strip() and squash(item) not in keys:
                    rep.fail(f"{origin}: t4_bench_plan names '{item.strip()}', no preset (the whole plan would be empty)")


def latest_variants():
    """out/uNN/variants/*.toml of the highest NN (the run being prepared)."""
    dirs = [(int(m.group(1)), p) for p in (REPO / "out").glob("u*/variants")
            if (m := re.fullmatch(r"u(\d+)", p.parent.name))]
    return sorted(max(dirs)[1].glob("*.toml")) if dirs else []


def cmd_check(args):
    tree = Tree(args.rev)
    if args.rev != WORKTREE:
        args.no_variants = True  # out/ is not in git
    rep = Report()
    cvars, toml, eff = effective(tree)
    rep.info(f"{len(cvars)} cvars defined; {len(toml)} keys set by {DEFAULTS_TOML}")
    # 1. what GTA IV requires
    req = tomllib.loads(REQUIRED.read_text(encoding="utf-8"))
    for key, spec in req.items():
        if key not in eff:
            rep.fail(f"required key {key} is no cvar any more ({spec.get('reason', '')})")
            continue
        want = coerce(eff[key]["type"], spec["value"])
        if canon(eff[key]["value"]) != canon(want):
            rep.fail(f"required key {key}: effective default {canon(eff[key]['value'])} ({eff[key]['source']}), GTA IV "
                     f"needs {canon(want)}. Why: {spec.get('reason', '?')}")
    rep.info(f"{len(req)} required keys checked ({REQUIRED.relative_to(REPO).as_posix()})")
    # 2. the tomls' keys: cvars, of their type, in range
    tomls = [(DEFAULTS_TOML, toml)]
    player = tree.read(PLAYER_TOML)
    if player is not None:
        tomls.append((PLAYER_TOML, read_toml(player, PLAYER_TOML)))
    extra = [Path(t) for t in args.toml] + ([] if args.no_variants else latest_variants())
    variant_tomls = []
    for p in extra:
        origin = p.relative_to(REPO).as_posix() if p.is_absolute() and REPO in p.parents else str(p)
        t = read_toml(p.read_text(encoding="utf-8"), origin)
        tomls.append((origin, t))
        variant_tomls.append((origin, t))
    for origin, t in tomls:
        check_toml_keys(rep, cvars, t, origin)
    rep.info(f"tomls checked: {', '.join(o for o, _ in tomls)}")
    # 3. defaults this checker cannot resolve: C++ expressions (compared as text) and same-name definitions
    exprs = [n for n, d in cvars.items() if isinstance(d["cpp"], tuple) and eff[n]["source"] == "cpp"]
    if exprs:
        rep.info(f"{len(exprs)} C++ defaults are expressions, compared as text: {', '.join(sorted(exprs))}")
    for name, d in cvars.items():
        for dup in d.get("dups", []):
            if canon(dup["cpp"]) != canon(d["cpp"]) and not dup["not_switch"]:
                (rep.warn if name in req else rep.info)(
                    f"{name} defined twice with other defaults: {canon(d['cpp'])} at {d['where']} (taken), "
                    f"{canon(dup['cpp'])} at {dup['where']}: which one registers depends on the link")
    # 4. presets
    check_presets(rep, tree, cvars, eff, variant_tomls)
    # 5. against the snapshot
    if SNAPSHOT.is_file():
        raw = SNAPSHOT.read_bytes()  # PowerShell 5.1's > writes UTF-16, Out-File UTF-8 with a BOM
        snap = json.loads(raw.decode("utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf-8-sig"))["cvars"]
        now = snapshot_of(eff)
        for name in sorted(set(snap) | set(now)):
            a, b = snap.get(name), now.get(name)
            if a == b:
                continue
            if a is None:
                rep.info(f"new cvar {name} = {b['value']} ({b['source']}) since the snapshot")
            elif b is None:
                (rep.fail if name in req else rep.warn)(f"cvar {name} (was {a['value']}) is gone since the snapshot")
            elif a["value"] != b["value"]:
                msg = (f"default of {name} changed since the snapshot: {a['value']} ({a['source']}) -> "
                       f"{b['value']} ({b['source']}), {eff[name]['where']}")
                (rep.fail if name in req else rep.warn)(msg + ("" if name in req else ": review, then snapshot again"))
    else:
        rep.warn(f"no snapshot ({SNAPSHOT.name}): run config_check.py snapshot > {SNAPSHOT}")
    return rep.print()


def snapshot_of(eff):
    return {n: {"type": e["type"], "value": canon(e["value"]), "source": e["source"]} for n, e in sorted(eff.items())}


def cmd_snapshot(args):
    tree = Tree(args.rev)
    _, _, eff = effective(tree)
    rev = args.rev if args.rev != WORKTREE else "WORKTREE of " + tree.git("rev-parse", "--short", "HEAD").strip()
    text = json.dumps({"tree": rev, "cvars": snapshot_of(eff)}, indent=1) + "\n"
    if args.out:
        Path(args.out).write_text(text, encoding="utf-8")
        print(f"{len(eff)} effective defaults written to {args.out}")
    else:
        sys.stdout.write(text)
    return 0


def cmd_diff(args):
    a_cv, _, a = effective(Tree(args.frm))
    b_cv, _, b = effective(Tree(args.to))
    print(f"effective defaults {args.frm} -> {args.to} ({len(a)} -> {len(b)} cvars)")
    req = tomllib.loads(REQUIRED.read_text(encoding="utf-8")) if REQUIRED.is_file() else {}
    changed = masked = 0
    for name in sorted(set(a) | set(b)):
        x, y = a.get(name), b.get(name)
        mark = "  [REQUIRED KEY]" if name in req else ""
        if x is None:
            print(f"  added    {name} = {canon(y['value'])} ({y['source']}, {y['where']}){mark}")
        elif y is None:
            print(f"  removed  {name} (was {canon(x['value'])}, {x['where']}){mark}")
        elif canon(x["value"]) != canon(y["value"]):
            changed += 1
            print(f"  CHANGED  {name}: {canon(x['value'])} ({x['source']}) -> {canon(y['value'])} ({y['source']}), "
                  f"{y['where']}{mark}")
        elif canon(x["cpp"]) != canon(y["cpp"]):
            masked += 1
            print(f"  masked   {name}: C++ default {canon(x['cpp'])} -> {canon(y['cpp'])}, gta4_switch_defaults.toml "
                  f"keeps {canon(y['value'])}{mark}")
    print(f"{changed} effective defaults changed, {masked} C++ default changes masked by the toml")
    return 0


def cmd_show(args):
    cvars, toml, eff = effective(Tree(args.rev))
    d = cvars.get(args.name)
    if not d:
        print(f"{args.name}: no cvar; near: {difflib.get_close_matches(args.name, cvars.keys(), n=5, cutoff=0.6)}")
        return 1
    e = eff[args.name]
    print(f"{args.name}: {d['type']}, C++ default {d['cpp_text']} at {d['where']}"
          + (f", toml {toml[args.name]!r}" if args.name in toml else "")
          + f" -> effective {canon(e['value'])}" + (f", range {d['range']}" if "range" in d else ""))
    for dup in d.get("dups", []):
        print(f"  also defined at {dup['where']}: {dup['cpp_text']}")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    c = sub.add_parser("check")
    c.add_argument("--toml", action="append", default=[], help="another toml to check (repeatable)")
    c.add_argument("--no-variants", action="store_true", help="do not check the latest out/uNN/variants/*.toml")
    c.add_argument("--rev", default=WORKTREE, help="check a git revision instead of the working tree")
    s = sub.add_parser("snapshot")
    s.add_argument("--rev", default=WORKTREE)
    s.add_argument("--out", help=f"write here (e.g. {SNAPSHOT}) instead of stdout; PowerShell's > writes UTF-16")
    d = sub.add_parser("diff")
    d.add_argument("--from", dest="frm", required=True)
    d.add_argument("--to", default=WORKTREE)
    w = sub.add_parser("show")
    w.add_argument("name")
    w.add_argument("--rev", default=WORKTREE)
    args = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    return {"check": cmd_check, "snapshot": cmd_snapshot, "diff": cmd_diff, "show": cmd_show}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
