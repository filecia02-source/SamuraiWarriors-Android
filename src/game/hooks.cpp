// Hooks for Samurai Warriors (original Xbox) default.xbe.
#include "common/options.h"
#include "core/log.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

using namespace kernel;

// D3DDevice_Reset(pPresentationParameters) at 0x1B1BE0 (stdcall, 1 arg):
// Samurai Warriors calls Reset before and after playing XMV movies (0x1443F0 / 0x144410)
// only to toggle FullScreen_PresentationInterval. Running the guest's D3D8LTCG Reset tears down
// the fake device and spins forever inside NV2A miniport idle waits (sub_001BA9E4).
X86_FUNC(sub_001B1BE0) {
    uint32_t pp = R32(ctx.esp + 4);
    LOG_FIRST(4, "hook: D3DDevice_Reset(0x%08x) -> D3D_OK", pp);
    ctx.eax = 0;  // D3D_OK
    ctx.esp += 8;
}

// D3DDevice_UpdateOverlay(pSurface, pSrcRect, pDstRect, bColorKey, ColorKey) at 0x1B4FB0 (stdcall, 5 args):
// Guest code reads NV2A register base from [CDevice + 0x934], which is zero in HLE.
X86_FUNC(sub_001B4FB0) {
    LOG_FIRST(2, "hook: D3DDevice_UpdateOverlay (0x1B4FB0) bypassed");
    ctx.eax = 0;
    ctx.esp += 24;
}

// NV2A miniport channel idle wait (0x1BA9E4, stdcall 1 arg: uint32_t* out):
// Equivalent to DW5's sub_00243EE7; spins on [mmio + 0x3214] bit 0x10 and [mmio + 0x100] bit 24.
X86_FUNC(sub_001BA9E4) {
    uint32_t out = R32(ctx.esp + 4);
    if (out) W32(out, 0);
    LOG_FIRST(2, "hook: NV2A_ChannelWaitIdle (0x1BA9E4) bypassed");
    ctx.esp += 8;
}

// NV2A Write-Combine cache flush (0x1B5A60, 0 stack args): writes bit 0x10000 to [miniport + 0x100410]
// and spins forever waiting for real NV2A hardware to clear it.
X86_FUNC(sub_001B5A60) {
    LOG_FIRST(2, "hook: D3D_FlushWCCache (0x1B5A60) bypassed");
    ctx.esp += 4;
}

// Second LTCG clone of CDevice_KickOff (0x1B5940, device in edi, 0 stack args):
// spins on [miniport + 0x100410] bit 0x10000 and [mmio + 0x400700].
X86_FUNC(sub_001B5940) {
    LOG_FIRST(2, "hook: CDevice_KickOff_clone (0x1B5940) bypassed");
    ctx.esp += 4;
}

// NV2A idle wait (0x1BD0DB, 0 stack args): spins while [mmio + 0x400700] != 0.
X86_FUNC(sub_001BD0DB) {
    LOG_FIRST(2, "hook: NV2A_WaitIdle (0x1BD0DB) bypassed");
    ctx.esp += 4;
}

// NV2A pushbuffer fence wait helper (0x1B54F0, 0 stack args): spins on [mmio + 0x400B10].
X86_FUNC(sub_001B54F0) {
    LOG_FIRST(2, "hook: NV2A_WaitFence (0x1B54F0) bypassed");
    ctx.esp += 4;
}
