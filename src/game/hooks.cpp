// Hooks for Samurai Warriors (original Xbox) default.xbe.
#include <cstring>

#include "app/app.h"
#include "common/options.h"
#include "core/log.h"
#include "gpu/texture.h"
#include "kernel/memory.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

using namespace kernel;

// Temporary 1-shot diagnostic wrapper on sub_0013FC50 (character submesh draw):
// Logs the exact VS constants, texture/palette data, TSS, and render states on the first few draws.
X86_EXTERN_FUNC(__imp__sub_0013FC50);
X86_FUNC(sub_0013FC50) {
    __imp__sub_0013FC50(ctx, base);
    static int s_logged = 0;
    if (s_logged < 6) {
        s_logged++;
        const auto& s = d3d::State();
        gpu::TextureDesc td{};
        bool ok_tex = s.textures[0] && gpu::Describe(s.textures[0], td);
        uint32_t pal_hdr = s.palettes[0];
        uint32_t pal_common = pal_hdr ? R32(pal_hdr) : 0;
        uint32_t pal_pa = pal_hdr ? R32(pal_hdr + 4) : 0;
        uint32_t pal_va = pal_pa ? mem::VirtualFromPhysical(pal_pa) : 0;
        uint32_t c0 = 0, c1 = 0, c2 = 0, c3 = 0;
        uint32_t min_a = 255, max_a = 0, nonzero = 0;
        if (pal_va) {
            const uint32_t* p = static_cast<const uint32_t*>(HostPtr(pal_va));
            c0 = p[0]; c1 = p[1]; c2 = p[2]; c3 = p[3];
            for (int i = 0; i < 256; i++) {
                uint32_t a = p[i] >> 24;
                if (a < min_a) min_a = a;
                if (a > max_a) max_a = a;
                if (p[i]) nonzero++;
            }
        }
        LOGI("diag3d[%d]: vs=%08X ps=%08X tex=%08X(ok=%d fmt=%X %ux%u lin=%d data=%08X) pal=%08X(com=%08X va=%08X a=%u..%u nz=%u c=%08X,%08X,%08X,%08X)",
             s_logged, s.vs_handle, s.ps ? s.ps->handle : 0, s.textures[0], ok_tex ? 1 : 0,
             td.format, td.width, td.height, td.linear ? 1 : 0, td.data,
             pal_hdr, pal_common, pal_va, min_a, max_a, nonzero, c0, c1, c2, c3);
        LOGI("diag3d[%d]: c0=(%.2f,%.2f,%.2f,%.2f) c2=(%.2f,%.2f,%.2f,%.2f) c15=(%.2f,%.2f,%.2f,%.2f) c18=(%.2f,%.2f,%.2f,%.2f)",
             s_logged,
             s.vsc[0][0], s.vsc[0][1], s.vsc[0][2], s.vsc[0][3],
             s.vsc[2][0], s.vsc[2][1], s.vsc[2][2], s.vsc[2][3],
             s.vsc[15][0], s.vsc[15][1], s.vsc[15][2], s.vsc[15][3],
             s.vsc[18][0], s.vsc[18][1], s.vsc[18][2], s.vsc[18][3]);
        LOGI("diag3d[%d]: tss0=(cop=%u ca1=%u ca2=%u aop=%u aa1=%u aa2=%u akill=%u) atest=(en=%u fn=%X ref=%u) blend=(en=%u s=%X d=%X op=%X) fog=(en=%u tbl=%u col=%08X) cull=%u zen=%u zw=%u cw=%08X",
             s_logged,
             s.tss[0][gpu::kTssColorOp], s.tss[0][gpu::kTssColorArg1], s.tss[0][gpu::kTssColorArg2],
             s.tss[0][gpu::kTssAlphaOp], s.tss[0][gpu::kTssAlphaArg1], s.tss[0][gpu::kTssAlphaArg2],
             s.tss[0][gpu::kTssAlphaKill],
             s.simple[gpu::kMAlphaTestEnable >> 2], s.simple[gpu::kMAlphaFunc >> 2], s.simple[gpu::kMAlphaRef >> 2],
             s.simple[gpu::kMBlendEnable >> 2], s.simple[gpu::kMSrcBlend >> 2], s.simple[gpu::kMDestBlend >> 2], s.simple[gpu::kMBlendOp >> 2],
             s.rs[gpu::kRsFogEnable], s.rs[gpu::kRsFogTableMode], s.rs[gpu::kRsFogColor],
             s.rs[gpu::kRsCullMode], s.rs[gpu::kRsZEnable], s.simple[gpu::kMZWriteEnable >> 2], s.simple[gpu::kMColorWriteEnable >> 2]);
    }
}

// Scene-to-backbuffer blit at 0x144680 (__thiscall, 0 stack args):
// Samurai Warriors renders its entire 2D/3D scene into a centered 640x448 viewport (Y = 16..464)
// inside the 640x480 target, leaving 16px overscan margins at top and bottom. Tell Swap to crop
// rows 16..464 on gameplay/menu frames while XMV movies (which bypass this blit) stay 0..480.
X86_EXTERN_FUNC(__imp__sub_00144680);
X86_FUNC(sub_00144680) {
    __imp__sub_00144680(ctx, base);
    d3d::SetPresentCrop(16, 448);
}

// D3DXMatrixPerspectiveFovRH(pOut, fovy, aspect, zn, zf) at 0x011983 (stdcall, 5 args):
// Samurai Warriors always passes a 4:3 TV aspect (640/448). Scale aspect to match the output
// display ratio ((16:9 / 4:3) * g_wide) so 3D scenes fill the screen with no horizontal stretch.
X86_EXTERN_FUNC(__imp__sub_00011983);
X86_FUNC(sub_00011983) {
    float aspect = 0.0f;
    std::memcpy(&aspect, HostPtr(ctx.esp + 12), 4);
    float scale = (app::Widescreen() ? (4.0f / 3.0f) : 1.0f) * game::g_wide.load();
    if (scale > 1.001f) {
        aspect *= scale;
        std::memcpy(HostPtr(ctx.esp + 12), &aspect, 4);
    }
    __imp__sub_00011983(ctx, base);
}

// Controller init at 0x141A10 (cdecl, 0 args):
// Calls sub_0014B090 (which runs XGetDevices + XInputOpen for already-connected ports) and then
// clears the four game_pad structs at 0x449428 (size 0x58, +0x04 = is_connected). On real Xbox,
// USB enumeration finishes asynchronously after XGetDevices so XGetDeviceChanges later reports
// insertions and sub_00141580 sets [0x44942C + i*0x58] = 1. Because our XInitDevices populates
// port 0 synchronously before XGetDevices, XGetDeviceChanges never fires and is_connected stays 0,
// causing every menu/game input check to ignore port 0. Sync is_connected for open handles here.
X86_EXTERN_FUNC(__imp__sub_00141A10);
X86_FUNC(sub_00141A10) {
    __imp__sub_00141A10(ctx, base);
    uint32_t pads = R32(0x00449420);
    if (pads) {
        uint32_t mask = 0;
        for (uint32_t i = 0; i < 4; i++) {
            if (R32(pads + i * 0xE0 + 0xD4) != 0) {
                W32(0x00449428 + i * 0x58 + 0x04, 1);
                mask |= 1u << i;
            }
        }
        LOGI("hook: pad init synced connected ports=0x%x (pad0 handle=0x%08x connected=%u)", mask,
             R32(pads + 0xD4), R32(0x0044942C));
    }
}

// XInputGetCapabilities(hDevice, pCapabilities) at 0x1C3F04 (stdcall, 2 args):
// Guest code dereferences [hDevice] as an internal XPP USB structure, whereas HLE XInputOpen
// returns an opaque 16-byte allocation. Populate standard Xbox gamepad capabilities (25 bytes).
X86_FUNC(sub_001C3F04) {
    uint32_t h = R32(ctx.esp + 4);
    uint32_t caps = R32(ctx.esp + 8);
    if (!h || !caps) {
        ctx.eax = 0x57;  // ERROR_INVALID_PARAMETER
        ctx.esp += 12;
        return;
    }
    auto* p = static_cast<uint8_t*>(HostPtr(caps));
    std::memset(p, 0, 25);
    p[0] = 1;  // XINPUT_DEVSUBTYPE_GC_GAMEPAD
    W16(caps + 3, 0xFFFF);
    std::memset(p + 5, 0xFF, 8);
    W16(caps + 13, 0x7FFF);
    W16(caps + 15, 0x7FFF);
    W16(caps + 17, 0x7FFF);
    W16(caps + 19, 0x7FFF);
    W16(caps + 21, 0xFFFF);
    W16(caps + 23, 0xFFFF);
    ctx.eax = 0;  // ERROR_SUCCESS
    ctx.esp += 12;
}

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
