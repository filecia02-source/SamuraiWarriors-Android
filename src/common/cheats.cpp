// Live battle cheats for Samurai Warriors (Original Xbox) Android port.
// All offsets are verified from default.xbe (Title ID 0x4B4F0006, XDK 5849):
//   [0x00364F14] = Player 1 character struct pointer (valid during active battle)
//     +0x218 (u32): active status/buff bitmask (0x200=Atk2x, 0x400=Def2x, 0x800=Speed)
//     +0x240/+0x242 (i16): Attack 2x buff timer (remaining / max frames)
//     +0x244/+0x246 (i16): Defense 2x buff timer (remaining / max frames)
//     +0x248/+0x24A (i16): Max Speed buff timer (remaining / max frames)
//     +0x270 (i16): Max HP (logical units)
//     +0x272 (i16): Current HP (shifted << 4)
//     +0x274 (i16): Displayed/Target HP (shifted << 4)
//     +0x276 (i16): Max Musou (logical units)
//     +0x278 (i16): Current Musou (shifted << 4)
//   [0x00365114] (u32): Elapsed battle frames (incremented +1/frame; time limit at 0x00365118)
#include <jni.h>

#include <cstdint>

#include "app/app.h"
#include "common/options.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

namespace game {

constexpr int kCheatCount = 6;

enum Cheat : int {
    kInfHealth = 0,
    kInfMusou = 1,
    kAttack2x = 2,
    kDefense2x = 3,
    kMaxSpeed = 4,
    kFreezeTimer = 5,
};

namespace {

bool g_prev_buff[3] = {};
bool g_timer_latched = false;
uint32_t g_frozen_time = 0;

void ApplyBuff(uint32_t p1, int idx, uint32_t off, uint32_t bit, bool on) {
    if (on) {
        kernel::W16(p1 + off, 1800);
        kernel::W16(p1 + off + 2, 1800);
        kernel::W32(p1 + 0x218u, kernel::R32(p1 + 0x218u) | bit);
    } else if (g_prev_buff[idx]) {
        // Expire cleanly on the next game tick so the buff icon and modifier clear immediately.
        kernel::W16(p1 + off, 1);
    }
    g_prev_buff[idx] = on;
}

}  // namespace

void Cheats() {
    const auto& c = Opt().cheats;
    uint32_t p1 = kernel::R32(0x00364F14u);
    // Only apply during active battle when P1 points to a valid live character struct.
    if (p1 < 0x00100000u || p1 >= 0x03F00000u) {
        g_timer_latched = false;
        g_prev_buff[0] = g_prev_buff[1] = g_prev_buff[2] = false;
        return;
    }

    int16_t max_hp = int16_t(kernel::R16(p1 + 0x270u));
    int16_t cur_hp = int16_t(kernel::R16(p1 + 0x272u));
    int16_t max_musou = int16_t(kernel::R16(p1 + 0x276u));
    if (max_hp <= 0 || max_hp > 5000 || max_musou <= 0 || max_musou > 5000) {
        g_timer_latched = false;
        return;
    }

    if (c[kInfHealth] && cur_hp > 0) {
        uint16_t full_hp = uint16_t(max_hp << 4);
        kernel::W16(p1 + 0x272u, full_hp);
        kernel::W16(p1 + 0x274u, full_hp);
    }

    if (c[kInfMusou]) {
        uint16_t full_musou = uint16_t(max_musou << 4);
        kernel::W16(p1 + 0x278u, full_musou);
    }

    ApplyBuff(p1, 0, 0x240u, 0x0200u, c[kAttack2x]);
    ApplyBuff(p1, 1, 0x244u, 0x0400u, c[kDefense2x]);
    ApplyBuff(p1, 2, 0x248u, 0x0800u, c[kMaxSpeed]);

    if (c[kFreezeTimer]) {
        uint32_t elapsed = kernel::R32(0x00365114u);
        if (!g_timer_latched || elapsed < g_frozen_time) {
            // Wait until past the first second so stage-start scripted events fire normally.
            if (elapsed >= 60u) {
                g_frozen_time = elapsed;
                g_timer_latched = true;
            }
        } else {
            kernel::W32(0x00365114u, g_frozen_time);
        }
    } else {
        g_timer_latched = false;
    }
}

}  // namespace game

extern "C" JNIEXPORT jbooleanArray JNICALL Java_com_filecia_samuraiwarriors_SWActivity_nativeCheats(JNIEnv* env,
                                                                                                    jclass) {
    jboolean v[game::kCheatCount];
    for (int i = 0; i < game::kCheatCount; i++) v[i] = game::Opt().cheats[i];
    jbooleanArray arr = env->NewBooleanArray(game::kCheatCount);
    if (arr) env->SetBooleanArrayRegion(arr, 0, game::kCheatCount, v);
    return arr;
}

extern "C" JNIEXPORT void JNICALL Java_com_filecia_samuraiwarriors_SWActivity_nativeCheatSet(JNIEnv*, jclass, jint i,
                                                                                            jboolean on) {
    if (i < 0 || i >= game::kCheatCount) return;
    game::Opt().cheats[i] = on;
    app::Save();
}
