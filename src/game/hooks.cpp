// Hooks for Samurai Warriors (original Xbox) default.xbe.
#include "common/options.h"
#include "core/log.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

// NV2A Write-Combine cache flush (0x1B5A60): writes bit 0x10000 to [miniport + 0x100410]
// and spins forever waiting for real NV2A hardware to clear it. No-op on host.
X86_FUNC(sub_001B5A60) {
    LOG_FIRST(2, "hook: D3D_FlushWCCache (0x1B5A60) bypassed");
}

// Second LTCG clone of CDevice_KickOff (0x1B5940, device in edi): spins on [miniport + 0x100410]
// bit 0x10000 and [mmio + 0x400700]. Called via D3DDevice_BlockUntilIdle (0x1B2FEB).
X86_FUNC(sub_001B5940) {
    LOG_FIRST(2, "hook: CDevice_KickOff_clone (0x1B5940) bypassed");
}

// NV2A idle wait (0x1BD0DB): spins while [mmio + 0x400700] != 0.
X86_FUNC(sub_001BD0DB) {
    LOG_FIRST(2, "hook: NV2A_WaitIdle (0x1BD0DB) bypassed");
}

// NV2A pushbuffer fence wait helper (0x1B54F0): spins on [mmio + 0x400B10].
X86_FUNC(sub_001B54F0) {
    LOG_FIRST(2, "hook: NV2A_WaitFence (0x1B54F0) bypassed");
}
