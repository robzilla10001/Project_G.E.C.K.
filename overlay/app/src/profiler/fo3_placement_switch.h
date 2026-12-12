#pragma once

// fo3 (2026-11-20): the exclusive core of the game's main thread (profiler/fo3_placement_switch.cpp). Start() does nothing unless the
// cvar fo3_exclusive_core is 0-2 (Switch only).
namespace fo3::placement
{
    void Start();
}
