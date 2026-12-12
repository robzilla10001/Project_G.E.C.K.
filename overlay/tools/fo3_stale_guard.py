#!/usr/bin/env python3
"""fo3 post-codegen step (2026-12-10): stale-object guard in sub_8264BA00 (see app/src/cpu/fo3_stale_guard.cpp for the why).
Idempotent. usage: fo3_stale_guard.py --gen <generated dir>   (also accepts the plain, non-diet form)"""
import argparse, glob, re, sys
ap = argparse.ArgumentParser(); ap.add_argument('--gen', required=True); a = ap.parse_args()
FUNC = 'DEFINE_REX_FUNC(sub_8264BA00)'
ANCHOR = '\t// mr r29,r4\n\tr29.u64 = ctx.r4.u64;\n'
GUARD = ('\t{ uint32_t gw = r29.u32 ? REX_LOAD_D_U32(r29.u32, 0) : 0x82000000u; if (!(gw >= 0x82000000u && gw < 0x83000000u)) {\n'
         '\t\tfo3_stale_guard_note(r29.u32, gw); r29.u64 = 0; } }  // fo3_stale_guard.py\n')
DECL = 'extern "C" void fo3_stale_guard_note(uint32_t obj, uint32_t first_word);\n'
for f in sorted(glob.glob(a.gen + '/renut_recomp.*.cpp')):
    d = open(f).read()
    if FUNC not in d: continue
    if 'fo3_stale_guard.py' in d: print('fo3_stale_guard: already applied in', f); sys.exit(0)
    i = d.index(FUNC); j = d.index(ANCHOR, i)
    k = d.index(FUNC)
    d = d[:j + len(ANCHOR)] + GUARD + d[j + len(ANCHOR):]
    d = d[:k] + DECL + d[k:]
    open(f, 'w').write(d); print('fo3_stale_guard: applied in', f); sys.exit(0)
sys.exit('fo3_stale_guard: sub_8264BA00 not found')
