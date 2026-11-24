#!/usr/bin/env python3
"""Theft4-NX (U31): self-test of tools/localize_native.py's merge_vector_loads (the lvlx / lvrx / vor triple as one
16-byte load in a copy's running form). The guard checks the merged copies against the original statements on the PC;
this checks the text pass: the idiom with a register move between its statements is merged, the logged original form
(o_*) is left alone, and a store, a write to the address register or a label between the statements stops it.
Exit 0 pass, 1 fail. Standard library only."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ultimate', 'tools'))
import localize_native as ln  # noqa: E402

L = ('\ttemp.u32 = r11.u32;\n'
     '\tsimde_mm_store_si128((simde__m128i*)ll_v7.u8, REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR('
     'temp.u32 & ~0xF)), &VectorMaskL[(temp.u32 & 0xF) * 16]));\n')
MOVE = '\tsimde_mm_store_si128((simde__m128i*)ll_v5.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));\n'
R = ('\ttemp.u32 = r27.u32 + r11.u32;\n'
     '\tsimde_mm_store_si128((simde__m128i*)ll_v8.u8, temp.u32 & 0xF ? REX_SHUFFLE_TABLE(simde_mm_load_si128('
     '(simde__m128i*)REX_RAW_ADDR(temp.u32 & ~0xF)), &VectorMaskR[(temp.u32 & 0xF) * 16]) : simde_mm_setzero_si128());\n')
O = ('\tsimde_mm_store_si128((simde__m128i*)ll_v8.u8, simde_mm_or_si128(simde_mm_load_si128((simde__m128i*)ll_v7.u8), '
     'simde_mm_load_si128((simde__m128i*)ll_v8.u8)));\n')
F = 'static void f_sub_1(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {\n%s}\n'
OF = 'static void o_sub_1(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] ::banjo::hot::Logged& s) {\n%s}\n'


def merged(body, form=F):
    return ln.merge_vector_loads(form % body)


def main():
    fails = []
    text, n = merged(L + MOVE + R + O)
    if n != 1 or 'REX_BSWAP128(simde_mm_loadu_si128((simde__m128i*)REX_RAW_ADDR(uint32_t(r11.u32))))' not in text:
        fails.append('the idiom with a move between was not merged')
    if text.count('VectorMaskL') != 1 or text.count('VectorMaskR') != 1:
        fails.append('the original statements are not kept for the fallback')
    if 'uint32_t(r27.u32 + r11.u32) == uint32_t(r11.u32) + 16u' not in text:
        fails.append('the run-time adjacency test is missing')
    if merged(L + MOVE + R + O, OF)[1] != 0:
        fails.append('the logged original form was changed')
    store = '\tREX_STORE_U32(ea, l_r3.u32);\n'
    if merged(L + store + R + O)[1] != 0:
        fails.append('merged across a store')
    if merged(L + '\tr11.u64 = r11.u64 + 6;\n' + R + O)[1] != 0:
        fails.append('merged across a write to the address register')
    if merged(L + R + 'loc_1:\n' + O)[1] != 0:
        fails.append('merged across a label')
    # U32: the offset register set once to 16 before any label or goto: no run-time adjacency test
    set16 = '\tr27.s64 = 16;\n'
    text, n = merged(set16 + 'loc_2:\n' + L + MOVE + R + O)
    if n != 1 or '== uint32_t(r11.u32) + 16u' in text or 'mlk_' not in text or 'Straight(uint32_t(r11.u32), 16u)' not in text:
        fails.append('the constant-16 offset register kept its run-time test')
    for body, why in ((set16 + '\tr27.u64 = ctx.r27.u64;\n' + 'loc_2:\n' + L + MOVE + R + O, 'written again'),
                      ('\tgoto loc_2;\n' + set16 + 'loc_2:\n' + L + MOVE + R + O, 'set after a goto'),
                      ('loc_0:\n' + set16 + L + MOVE + R + O, 'set after a label'),
                      ('\tif (x) {\n\t\tr27.s64 = 16;\n\t}\n' + L + MOVE + R + O, 'set inside a block'),
                      (set16 + '\tr27 = ctx.r27;\n' + L + MOVE + R + O, 'reloaded whole')):
        if '== uint32_t(r11.u32) + 16u' not in merged(body)[0]:
            fails.append(f'the run-time test went although the register is {why}')
    for f in fails:
        print('FAIL:', f)
    print('selftest_merge_loads:', 'FAIL' if fails else 'PASS (13 checks)')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
