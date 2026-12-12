// fo3 (2026-11-08): the game's job-system barrier, sub_8223EE30(obj, flags): each worker sets its byte in a 64-bit word and then
// waits until the word holds the mask of all the workers that take part (the last to arrive clears it). The loop at 0x8223EF0C is
// "cmpd; beq; db16cyc; ld; cmpdi; bne": db16cyc is a 16-cycle delay hint that the recompiler turns into nothing, so a waiting worker
// spins flat out. The console profile (logs/rex_profile.log, 10 reports) put 14 % of all CPU samples on this one loop (two worker
// threads, 1141 of 1143 samples on its two loop instructions) on a console with 3 game cores for ~7 busy guest threads: the spinners
// take the cores the late workers (and the main thread) need. A copy of the recompiled function with one change: after 24 turns
// the waiter yields its core. Same loads/stores/order otherwise. Off with fo3_spin_yield = false.
// The codegen-opt builds (docs_src/renut-nx/codegen-enhancements.md, step 1 tools/pch_no_volatile.py) make the pch's guest loads and stores plain
// memory accesses (REX_GUEST_VOLATILE empty) for EVERY file that includes it, but tools/loop_barriers.py only puts barriers into generated/: this
// function is a spin-wait on guest memory (the job system's barrier), so its loads must stay volatile or the compiler may reuse a stale word, let a
// thread through the barrier early and read data the other workers have not filled in yet (the startup fault in sub_82CEC9C0 of fo3_var_vol / fo3_opt).
#define REX_GUEST_VOLATILE volatile
#include "renut_pch.h"

#include <rex/cvar.h>
#include <rex/hook.h>

#include <rex/logging.h>

#include <atomic>
#include <thread>

REXCVAR_DEFINE_BOOL(fo3_spin_yield, true, "Fallout3",
                    "The job-system barrier sub_8223EE30 yields its core while it waits (the recompiled db16cyc delay is a no-op)");

REX_HOOK_RAW(sub_8223EE30) {
	uint32_t spins = 0;
	REX_FUNC_PROLOGUE();
	PPCXERRegister xer{};
	PPCCRRegister cr6{};
	// lwz r11,304(r3)
	ctx.r11.u64 = REX_LOAD_D_U32(ctx.r3.u32, 304);
	// cmpwi cr6,r11,0
	cr6.compare<int32_t>(ctx.r11.s32, 0, xer);
	// beqlr cr6
	if (cr6.eq) return;
	// lbz r11,268(r13)
	ctx.r11.u64 = REX_LOAD_D_U8(ctx.r13.u32, 268);
	// li r10,1
	ctx.r10.s64 = 1;
	// stbx r10,r11,r4
	REX_STORE_U8(ctx.r11.u32 + ctx.r4.u32, ctx.r10.u8);
	// li r11,1
	ctx.r11.s64 = 1;
	// lwz r9,328(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 328);
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// bne cr6,0x8223ee5c
	if (!cr6.eq) goto loc_8223EE5C;
	// li r11,0
	ctx.r11.s64 = 0;
loc_8223EE5C:
	// lwz r9,324(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 324);
	// rldicr r8,r11,56,7
	ctx.r8.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// li r11,1
	ctx.r11.s64 = 1;
	// sradi r10,r8,8
	xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// bne cr6,0x8223ee78
	if (!cr6.eq) goto loc_8223EE78;
	// li r11,0
	ctx.r11.s64 = 0;
loc_8223EE78:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,320(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 320);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// sradi r10,r8,8
	xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x8223ee98
	if (!cr6.eq) goto loc_8223EE98;
	// li r11,0
	ctx.r11.s64 = 0;
loc_8223EE98:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,316(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 316);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// sradi r10,r8,8
	xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x8223eeb8
	if (!cr6.eq) goto loc_8223EEB8;
	// li r11,0
	ctx.r11.s64 = 0;
loc_8223EEB8:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,312(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 312);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// sradi r10,r8,8
	xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r10.s64 = ctx.r8.s64 >> 8;
	// li r11,1
	ctx.r11.s64 = 1;
	// bne cr6,0x8223eed8
	if (!cr6.eq) goto loc_8223EED8;
	// li r11,0
	ctx.r11.s64 = 0;
loc_8223EED8:
	// rldicr r11,r11,56,7
	ctx.r11.u64 = __builtin_rotateleft64(ctx.r11.u64, 56) & 0xFF00000000000000;
	// lwz r9,308(r3)
	ctx.r9.u64 = REX_LOAD_D_U32(ctx.r3.u32, 308);
	// or r8,r11,r10
	ctx.r8.u64 = ctx.r11.u64 | ctx.r10.u64;
	// cmplwi cr6,r9,0
	cr6.compare<uint32_t>(ctx.r9.u32, 0, xer);
	// sradi r9,r8,8
	xer.ca = (ctx.r8.s64 < 0) & ((ctx.r8.u64 & 0xFF) != 0);
	ctx.r9.s64 = ctx.r8.s64 >> 8;
	// li r10,1
	ctx.r10.s64 = 1;
	// bne cr6,0x8223eef8
	if (!cr6.eq) goto loc_8223EEF8;
	// li r10,0
	ctx.r10.s64 = 0;
loc_8223EEF8:
	// ld r11,0(r4)
	ctx.r11.u64 = REX_LOAD_D_U64(ctx.r4.u32, 0);
	// rldicr r10,r10,56,7
	ctx.r10.u64 = __builtin_rotateleft64(ctx.r10.u64, 56) & 0xFF00000000000000;
	// or r10,r10,r9
	ctx.r10.u64 = ctx.r10.u64 | ctx.r9.u64;
	// cmpdi cr6,r11,0
	cr6.compare<int64_t>(ctx.r11.s64, 0, xer);
	// beqlr cr6
	if (cr6.eq) return;
loc_8223EF0C:
	// cmpd cr6,r10,r11
	cr6.compare<int64_t>(ctx.r10.s64, ctx.r11.s64, xer);
	// beq cr6,0x8223ef28
	if (cr6.eq) goto loc_8223EF28;
	// db16cyc: the recompiled code spins flat out here; yield after a few turns so the thread that is not here yet can run
	if (REXCVAR_GET(fo3_spin_yield) && ++spins > 24) { static std::atomic<bool> logged{ false }; if (!logged.exchange(true)) REXLOG_INFO("[fo3] spin barrier sub_8223EE30: a waiter yielded its core (fo3_spin_yield)"); std::this_thread::yield(); }
	// ld r11,0(r4)
	ctx.r11.u64 = REX_LOAD_D_U64(ctx.r4.u32, 0);
	// cmpdi cr6,r11,0
	cr6.compare<int64_t>(ctx.r11.s64, 0, xer);
	// bne cr6,0x8223ef0c
	if (!cr6.eq) goto loc_8223EF0C;
	// blr 
	return;
loc_8223EF28:
	// li r11,0
	ctx.r11.s64 = 0;
	// std r11,0(r4)
	REX_STORE_D_U64(ctx.r4.u32, 0, ctx.r11.u64);
	// blr 
	return;
}
