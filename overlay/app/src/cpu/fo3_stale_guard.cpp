// fo3 (2026-12-10): log hook for the stale-object guard that tools/fo3_stale_guard.py puts into sub_8264BA00.
// WHY: loading Save 3 (Vault 101) and then Save 20 (Big Town) made sub_8264BA00 call a virtual function on an object whose
// memory had already been handed to another allocation (the per-world arena was reset, but the long-lived owner object still held
// the pointer): the call went to address 0 (FATAL). Reproduced on the PC with the plain (no-diet) code too, and in the pre-rebase
// build, so it is a game/port-level ordering difference, not a codegen bug. The guard treats such a pointer as null, which the
// function already handles. This function only reports it (first 20 times).
#include "renut_pch.h"
#include <rex/logging.h>
#include <atomic>
#include <cstdint>

extern "C" void fo3_stale_guard_note(uint32_t obj, uint32_t first_word) {
	static std::atomic<int> n{ 0 };
	if (n.fetch_add(1) < 20)
		REXLOG_WARN("[fo3guard] sub_8264BA00: object {:08X} has no valid function table (first word {:08X}): treated as null", obj, first_word);
}
