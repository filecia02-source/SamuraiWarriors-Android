// Hooks for Samurai Warriors (original Xbox) default.xbe.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "app/app.h"
#include "common/options.h"
#include "core/log.h"
#include "kernel/memory.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

using namespace kernel;

namespace {

// Persistent vertical pitch offset (radians) applied on top of P1's battle camera elevation.
// Reset smoothly toward 0 when LT (center camera) is pressed.
float g_battle_cam_pitch = 0.0f;

float ReadF32(uint32_t addr) {
    float v = 0.0f;
    std::memcpy(&v, HostPtr(addr), 4);
    return v;
}

void WriteF32(uint32_t addr, float v) { std::memcpy(HostPtr(addr), &v, 4); }

}  // namespace

// Normal battle follow camera at 0x04DD90 (ebx = player camera controller 0x2EE150 + player*0x30):
// Samurai Warriors 1 has no native right-stick battle camera orbit. Apply touch screen-swipe
// (and floating/fixed/gamepad right-stick) deltas directly to P1's battle camera Eye and yaw
// ([cam+0x00..0x08], [cam+0x24]) so 360-degree orbit persists natively, left-stick movement
// follows the rotated camera, and LT smoothly snaps back behind the player.
X86_EXTERN_FUNC(__imp__sub_0004DD90);
X86_FUNC(sub_0004DD90) {
    uint32_t ctrl = ctx.ebx;
    __imp__sub_0004DD90(ctx, base);
    if (ctrl != 0x002EE150u) return;  // Player 1 battle camera only

    uint32_t cam = R32(ctrl + 0x14);
    if (!cam) return;

    float dx = 0.0f, dy = 0.0f;
    game::ConsumeCameraDelta(dx, dy);

    // If LT (center camera) is active, ease pitch offset back to default.
    if (*static_cast<const uint8_t*>(HostPtr(ctrl + 0x2F)) & 0xC0u) {
        g_battle_cam_pitch *= 0.85f;
        if (std::fabs(g_battle_cam_pitch) < 0.002f) g_battle_cam_pitch = 0.0f;
    }

    if (dx != 0.0f) {
        float ex = ReadF32(cam + 0x00), ez = ReadF32(cam + 0x08);
        float lx = ReadF32(cam + 0x10), lz = ReadF32(cam + 0x18);
        float ox = ex - lx, oz = ez - lz;
        float theta = std::clamp(-dx * 0.22f, -0.75f, 0.75f);
        float c = std::cos(theta), s = std::sin(theta);
        float nx = ox * c - oz * s;
        float nz = ox * s + oz * c;
        WriteF32(cam + 0x00, lx + nx);
        WriteF32(cam + 0x08, lz + nz);
        WriteF32(cam + 0x24, std::atan2(nx, nz));
    }

    if (dy != 0.0f) {
        g_battle_cam_pitch = std::clamp(g_battle_cam_pitch - dy * 0.08f, -0.25f, 0.55f);
    }
}

// Battle camera apply at 0x04C800 (esi = camera state struct):
// Temporarily apply the vertical pitch offset to Eye before sub_00142C90/sub_00142CC0, then
// restore Eye so sub_0004DD90's own height-easing loop never compounds the offset.
// Note: Samurai Warriors' world space has -Y UP (Eye.y < LookAt.y when above the player).
X86_EXTERN_FUNC(__imp__sub_0004C800);
X86_FUNC(sub_0004C800) {
    uint32_t cam = ctx.esi;
    uint32_t p1_cam = R32(0x002EE150u + 0x14);
    if (cam && cam == p1_cam && std::fabs(g_battle_cam_pitch) > 0.001f) {
        float ex = ReadF32(cam + 0x00), ey = ReadF32(cam + 0x04), ez = ReadF32(cam + 0x08);
        float lx = ReadF32(cam + 0x10), ly = ReadF32(cam + 0x14), lz = ReadF32(cam + 0x18);
        float ox = ex - lx, oy = ey - ly, oz = ez - lz;
        float horiz = std::hypot(ox, oz);
        float radius = std::hypot(horiz, oy);
        if (horiz > 1.0f && radius > 1.0f) {
            float elev = std::clamp(std::atan2(-oy, horiz) + g_battle_cam_pitch, 0.08f, 1.05f);
            float nh = radius * std::cos(elev);
            float ny = -radius * std::sin(elev);
            float scale = nh / horiz;
            WriteF32(cam + 0x00, lx + ox * scale);
            WriteF32(cam + 0x04, ly + ny);
            WriteF32(cam + 0x08, lz + oz * scale);
            __imp__sub_0004C800(ctx, base);
            WriteF32(cam + 0x00, ex);
            WriteF32(cam + 0x04, ey);
            WriteF32(cam + 0x08, ez);
            return;
        }
    }
    __imp__sub_0004C800(ctx, base);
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
