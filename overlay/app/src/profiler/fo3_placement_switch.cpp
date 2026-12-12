// fo3 (2026-11-20): exclusive core for the game's main thread.
//
// Why: on the Switch every one of our threads runs with "preferred core -1", the process's default core, so the game's main thread
// (95 % of a core in the heavy scenes, the frame's critical path) and about six other busy threads (ring/render, three guest workers at
// 18-33 %, audio, the XMA decoder) share three cores and the kernel keeps migrating them; each migration throws away the thread's L1 and
// part of its L2. The SDK has an "exclusive core" for this (ui/switch_perf.cpp, ApplyExclusiveCore, from another port) but it only runs
// from the sampler's report and looks for names starting with "XThread" (the main thread here is "Main XThread"), so it never did anything
// for this game. This is the same placement as a production path: the main thread alone on core K (mask {K}), every other registered thread
// loses K from its mask. Same work, different placement. fo3_exclusive_core = -1 (default): nothing is touched.
//
// The pass repeats every 2 s so that threads created later (loaders, workers) move off K too. A thread pinned to K alone is left alone.
#include "profiler/fo3_placement_switch.h"

#if defined(__SWITCH__)

#include <switch.h>

#include <atomic>
#include <cstdio>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "profiler/switch_cpu_profiler.h"

REXCVAR_DEFINE_INT32(fo3_exclusive_core, -1, "Banjo/Threads",
                     "Switch: the game's main thread (\"Main XThread\") alone on this core (0-2) and every other registered "
                     "thread off it (re-applied every 2 s for threads created later). -1 = off (every thread on every game "
                     "core, as before). Same work, different placement: fewer migrations of the thread that sets the frame time")
    .range(-1, 2)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace
{
    constexpr uint64_t POLL_NS = 2'000'000'000ull;
    constexpr size_t MAX_THREADS = 96;

    Thread g_thread;
    bool g_started = false;

    void PlacementThread(void*)
    {
        const int k = REXCVAR_GET(fo3_exclusive_core);
        const uint64_t bit = 1ull << k;
        uint32_t pinned = 0;
        int lastMoved = -1;

        for (;;)
        {
            svcSleepThread(POLL_NS);

            os::switch_cpu_profiler::ThreadInfo threads[MAX_THREADS];
            const size_t count = os::switch_cpu_profiler::CopyThreads(threads, MAX_THREADS);

            uint32_t mainHandle = 0;
            for (size_t i = 0; i < count; ++i)
            {
                if (strncmp(threads[i].name, "Main XThread", 12) == 0)
                {
                    mainHandle = threads[i].handle;
                    break;
                }
            }
            if (mainHandle == 0)
                continue; // the game's main thread is not registered yet

            if (pinned != mainHandle)
            {
                if (R_SUCCEEDED(svcSetThreadCoreMask(mainHandle, k, bit)))
                {
                    pinned = mainHandle;
                    REXLOG_INFO("[placement] the main thread is alone on core {} (fo3_exclusive_core)", k);
                }
                else
                {
                    REXLOG_WARN("[placement] the kernel refused core {} for the main thread (is it in the process's core mask?)", k);
                    continue;
                }
            }

            int moved = 0;
            for (size_t i = 0; i < count; ++i)
            {
                const uint32_t h = threads[i].handle;
                if (h == 0 || h == pinned)
                    continue;
                s32 preferred = -1;
                u64 mask = 0;
                if (R_FAILED(svcGetThreadCoreMask(&preferred, &mask, h)))
                    continue; // a thread that has ended
                if (!(mask & bit) || mask == bit)
                    continue; // already off K, or pinned to K alone (left alone)
                const u64 newMask = mask & ~bit;
                // keep its preferred core when still allowed (-3), else no preference (-1)
                const s32 ideal = (preferred >= 0 && (newMask & (1ull << preferred))) ? -3 : -1;
                if (R_SUCCEEDED(svcSetThreadCoreMask(h, ideal, newMask)))
                    ++moved;
            }
            if (moved != 0 && moved != lastMoved)
            {
                REXLOG_INFO("[placement] {} thread(s) taken off core {} ({} registered)", moved, k, count);
                lastMoved = moved;
            }
        }
    }
}

void fo3::placement::Start()
{
    const int k = REXCVAR_GET(fo3_exclusive_core);
    if (g_started || k < 0 || k > 2)
        return;
    // Between the stall watcher's 0x1E and the game's 0x1C-0x3B: it sleeps between looks.
    if (R_SUCCEEDED(threadCreate(&g_thread, PlacementThread, nullptr, nullptr, 0x10000, 0x1E, -2)))
    {
        os::switch_cpu_profiler::UnregisterThread(g_thread.handle); // registered by the SDK's threadCreate wrapper
        svcSetThreadCoreMask(g_thread.handle, -1, 0x7);
        if (R_SUCCEEDED(threadStart(&g_thread)))
            g_started = true;
    }
}

#else

void fo3::placement::Start() {}

#endif
