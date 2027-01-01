/* de10_prof.h - per-frame phase timers for profiling builds.
 * Enabled by force-including this file (-DDE10_PROFILE -include .../sw/port/de10_prof.h); see tools/l5_prof.py.
 * Slots: 0 game logic (TryRunTics), 1 3D view (R_RenderPlayerView), 2 walls (BSP), 3 floors/ceilings, 4 sprites. */
#ifndef DE10_PROF_H
#define DE10_PROF_H
#include <stdint.h>
#include "../include/memmap.h"

#define DE10_PROF_SLOTS 5
extern uint32_t de10_prof[DE10_PROF_SLOTS];

static inline uint32_t de10_prof_now(void)
{
    *(volatile uint32_t *)(uintptr_t)CSR_TIMER0_UPTIME_LATCH = 1;
    return *(volatile uint32_t *)(uintptr_t)CSR_TIMER0_UPTIME_CYCLES_LO;
}

#define DE10_PROF(slot, call) \
    do { uint32_t t0_ = de10_prof_now(); call; de10_prof[slot] += de10_prof_now() - t0_; } while (0)
#endif
