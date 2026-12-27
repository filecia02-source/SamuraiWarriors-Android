#!/usr/bin/env bash
# Samurai Warriors Android: recompiles default.xbe on Linux, then builds the APK.
set -e
GAME_TITLE="Samurai Warriors"
GAME_XBE=default.xbe
cd "$(dirname "$0")"

echo
echo "  $GAME_TITLE"
echo "  =================="
echo

fail() {
    echo
    echo "  BUILD FAILED. $1"
    echo
    exit 1
}

if [ ! -f "assets/$GAME_XBE" ]; then
    echo "  Put the game in the assets folder first:"
    echo "    $PWD/assets"
    echo "  It needs $GAME_XBE, or the disc image (.iso) beside it."
    fail ""
fi

if [ -z "$ANDROID_HOME" ]; then
    if [ -d "/opt/android-sdk" ]; then
        export ANDROID_HOME="/opt/android-sdk"
    else
        export ANDROID_HOME="${HOME}/Android/Sdk"
    fi
fi
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME}}"
[ -f local.properties ] || echo "sdk.dir=${ANDROID_HOME}" > local.properties

# ---------------------------------------------------------------- recompiled code
echo "[1/2] Recompiled code"
if [ -f generated/game/x86_func_mapping.cpp ]; then
    echo "      generated/game is there"
else
    echo "      building xbe_recomp and recompiling $GAME_XBE: 15 to 60 minutes ..."
    cmake -S tools/host -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null || fail "Read the last message above."
    cmake --build out/host || fail "Read the last message above."
    ./out/host/xbe_recomp config/game.toml --xdk sdk/xdk || fail "Read the last message above."
fi

# ---------------------------------------------------------------- apk
echo "[2/2] APK"
./gradlew assembleRelease || fail "Read the last message above."

echo
echo "  $GAME_TITLE built."
echo "  app/build/outputs/apk/release/app-release.apk"
echo
