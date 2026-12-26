#include "refresh_rate_sync.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ppc_recomp_shared.h"

// THE GUEST'S CACHED REFRESH RATE, KEPT IN STEP WITH A LIVE FRAME CAP CHANGE. From Case
// Zero (b91025c); both functions and the offset were found again in this game's code.
//
// The Frame Cap row changes the vblank period live (gpu/vd.cpp, Vd_SetFpsCapLive), but the
// title reads the refresh rate ONCE, at display bring-up, and keeps it. sub_825BFEE8 (the
// device's display setup, r3 = the D3D device) calls VdQueryVideoMode and stores
// int(RefreshRate + 0.5) at dev+21764 (stfiwx). The swap scheduler sub_825BE690 divides by
// that integer to judge how much of the current refresh has elapsed and whether to move the
// due tick forward by one. A stale rate makes that judgement wrong, so the scheduler adds a
// tick only SOMETIMES: in Case Zero, going from 60 to 30 to 60 fps in the menu left 67-76%
// of frames evenly held, against 97-99% after a launch at 60.
//
// The fix: remember the device when the title sets it up, and on a live cap change write the
// new rate there in the title's own rounding. CW_NO_REFRESH_SYNC=1 is the control arm.

extern "C" PPC_FUNC(__imp__sub_825BFEE8);

namespace
{
constexpr uint32_t kRefreshOffset = 21764;   // dev+0x5504, int Hz
std::atomic<uint32_t> g_device{ 0 };
std::atomic<uint8_t*> g_base{ nullptr };
}   // namespace

PPC_FUNC(sub_825BFEE8)
{
    const uint32_t dev = ctx.r3.u32;
    __imp__sub_825BFEE8(ctx, base);
    g_base.store(base, std::memory_order_relaxed);
    g_device.store(dev, std::memory_order_release);
}

void RefreshRate_SyncGuest(float hz)
{
    if (getenv("CW_NO_REFRESH_SYNC"))
    {
        fprintf(stderr, "[refresh] guest refresh rate left as cached at launch "
                        "(CW_NO_REFRESH_SYNC)\n");
        return;
    }
    const uint32_t dev = g_device.load(std::memory_order_acquire);
    uint8_t* base = g_base.load(std::memory_order_relaxed);
    if (!dev || !base)
    {
        // Before display bring-up the title has not cached anything yet, and it will
        // read the new period itself (Vd_FillVideoMode reads it live).
        fprintf(stderr, "[refresh] display not set up yet — the title reads the new rate "
                        "at bring-up\n");
        return;
    }
    uint32_t be = 0;
    memcpy(&be, base + dev + kRefreshOffset, 4);
    const uint32_t old = __builtin_bswap32(be);
    const uint32_t now = uint32_t(hz + 0.5f);   // the title's own rounding
    // A sanity bound on what we are about to overwrite: a value outside any refresh rate
    // the runtime can report means the offset is not what this file says it is.
    if (old < 1 || old > 2000)
    {
        fprintf(stderr, "[refresh] dev %08X +%u reads %u, not a refresh rate — "
                        "left alone\n", dev, kRefreshOffset, old);
        return;
    }
    be = __builtin_bswap32(now);
    memcpy(base + dev + kRefreshOffset, &be, 4);
    fprintf(stderr, "[refresh] guest refresh rate %u -> %u Hz (the swap scheduler's "
                    "cached value)\n", old, now);
}
