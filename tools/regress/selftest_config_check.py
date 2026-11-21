#!/usr/bin/env python3
"""Self-test of config_check.py's C++ scanner (macros, #if branches, chained .range, comments). run_all.py runs it."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import config_check as cc  # noqa: E402

SRC = r'''
// REXCVAR_DEFINE_BOOL(commented_out, true, "x", "y");
REXCVAR_DEFINE_BOOL(a_bool, true, "Cat",
                    "multi, line (desc)");
REXCVAR_DEFINE_INT32(an_int, 0x3B, "Cat", "d").range(-1, 0x3B);
REXCVAR_DEFINE_DOUBLE(a_double, 1e-4f, "Cat", "d");
REXCVAR_DEFINE_STRING(a_string, "a" "b", "Cat", "d").allowed({"ab", "c"});
/* REXCVAR_DEFINE_INT32(block_comment, 1, "", ""); */
#define KEY(name, what) REXCVAR_DEFINE_INT32(k_##name, 2, "Cat", what " text").range(0, 4)
KEY(one, "first");
KEY(two, "second");
#define WRAP(K) OTHER_MACRO(K)
#if REX_PLATFORM_SWITCH
REXCVAR_DEFINE_STRING(backend, "switch", "Input", "d");
#else
REXCVAR_DEFINE_STRING(backend, "sdl", "Input", "d");
#endif
#ifdef _WIN32
REXCVAR_DEFINE_BOOL(pc_first, false, "", "");
#else
REXCVAR_DEFINE_BOOL(pc_first, true, "", "");
#endif
'''


class FakeTree(cc.Tree):
    def cvar_files(self):
        return ["x.cpp"]

    def read(self, path):
        return SRC if path == "x.cpp" else None


def main():
    cv = cc.scan_cvars(FakeTree())
    assert "commented_out" not in cv and "block_comment" not in cv, cv.keys()
    assert cv["a_bool"]["cpp"] is True
    assert cv["an_int"]["cpp"] == 0x3B and cv["an_int"]["range"] == [-1, 0x3B]
    assert abs(cv["a_double"]["cpp"] - 1e-4) < 1e-12
    assert cv["a_string"]["cpp"] == "ab" and cv["a_string"]["allowed"] == ["ab", "c"]
    assert cv["k_one"]["cpp"] == 2 and cv["k_two"]["range"] == [0, 4] and cv["k_one"]["where"] == "x.cpp:10"
    assert cv["backend"]["cpp"] == "switch", cv["backend"]
    assert cv["pc_first"]["cpp"] is True, cv["pc_first"]
    assert cc.coerce("int", "12") == 12 and cc.coerce("float", 1) == 1.0
    for typ, v in (("bool", 1), ("int", 1.5), ("int", True)):
        try:
            cc.coerce(typ, v)
            raise AssertionError(f"{typ} took {v!r}")
        except ValueError:
            pass
    assert cc.flatten({"input_p1": {"a": "B"}, "x": 1}) == {"input_p1_a": "B", "x": 1}
    print("selftest_config_check: all passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
