#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

ABI="${1:-arm64-v8a}"

NDK="$(bash "$ROOT/scripts/find_ndk.sh" || true)"
if [ -z "$NDK" ]; then
    ani_error "Android NDK not found. Set ANDROID_NDK_HOME."
    exit 1
fi

OUT="$ROOT/build/aide/$ABI"

ani_banner "android-native-imgui" "AIDE Plus / ndk-build · $ABI"
ani_heading "Build" "ABI=$ABI · NDK=$(basename "$NDK")"

"$NDK/ndk-build" \
    -C "$ROOT" \
    NDK_PROJECT_PATH="$ROOT" \
    NDK_APPLICATION_MK="$ROOT/AIDE/jni/Application.mk" \
    APP_BUILD_SCRIPT="$ROOT/AIDE/jni/Android.mk" \
    APP_ABI="$ABI" \
    NDK_OUT="$OUT/obj" \
    NDK_LIBS_OUT="$OUT/libs"

ani_success "AIDE build complete"
printf '  %sOutput%s  %s\n' "$C_DIM" "$C_RESET" "$OUT/libs/$ABI/android-native-imgui"
