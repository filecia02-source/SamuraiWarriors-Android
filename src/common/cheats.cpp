// Cheats bridge for Samurai Warriors Android.
// DW5-specific memory addresses have been removed; Samurai Warriors memory offsets
// can be wired up here once the port is running in-game.
#include <jni.h>

#include "app/app.h"
#include "common/options.h"

namespace game {

constexpr int kCheatCount = int(sizeof(Options::cheats) / sizeof(bool));

void Cheats() {
    // Placeholder until Samurai Warriors memory offsets are mapped.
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
