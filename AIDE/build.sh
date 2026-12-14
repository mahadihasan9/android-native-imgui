# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ABI="${1:-arm64-v8a}"

find_ndk() {
    local candidate
    for candidate in \
        "${ANDROID_NDK_HOME:-}" \
        "${ANDROID_NDK_ROOT:-}" \
        "${NDK_ROOT:-}" \
        "${NDK_HOME:-}" \
        "${ANDROID_NDK:-}"; do
        if [ -n "$candidate" ] && [ -x "$candidate/ndk-build" ]; then
            printf '%s' "$candidate"
            return 0
        fi
    done

    for candidate in \
        "$HOME"/android-ndk* \
        "$HOME"/Android/Sdk/ndk/* \
        "$HOME"/android-sdk/ndk/* \
        "$HOME"/Library/Android/sdk/ndk/* \
        /opt/android-ndk* \
        /usr/local/android-ndk* \
        /opt/android-sdk/ndk/* \
        "${PREFIX:-/nonexistent}"/opt/android-ndk*; do
        if [ -x "$candidate/ndk-build" ]; then
            printf '%s' "$candidate"
            return 0
        fi
    done

    return 1
}

NDK="$(find_ndk || true)"
if [ -z "$NDK" ]; then
    printf 'Android NDK not found. Set ANDROID_NDK_HOME.\n' >&2
    exit 1
fi

OUT="$ROOT/build/aide/$ABI"

"$NDK/ndk-build" \
    -C "$ROOT" \
    NDK_PROJECT_PATH="$ROOT" \
    NDK_APPLICATION_MK="$ROOT/AIDE/jni/Application.mk" \
    APP_BUILD_SCRIPT="$ROOT/AIDE/jni/Android.mk" \
    APP_ABI="$ABI" \
    NDK_OUT="$OUT/obj" \
    NDK_LIBS_OUT="$OUT/libs"

printf 'Built: %s\n' "$OUT/libs/$ABI/android-native-imgui"
