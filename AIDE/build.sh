#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

ABI="${1:-arm64-v8a}"
TARGET="${2:-main}"
JOBS="${3:-${JOBS:-4}}"

NDK="$(bash "$ROOT/scripts/find_ndk.sh" || true)"
if [ -z "$NDK" ]; then
    ani_error "Android NDK not found. Set ANDROID_NDK_HOME."
    exit 1
fi

OUT_ROOT="$ROOT/build/aide/$ABI"

output_rel() {
    local path="$1"
    printf '%s\n' "${path#"$ROOT"/}"
}

build_main() {
    local out="$OUT_ROOT"
    ani_heading "Build" "AIDE main · AIDE/jni/main.cpp · ABI=$ABI"
    "$NDK/ndk-build" \
        -C "$ROOT" \
        NDK_PROJECT_PATH="$ROOT" \
        NDK_APPLICATION_MK="$ROOT/AIDE/jni/Application.mk" \
        APP_BUILD_SCRIPT="$ROOT/AIDE/jni/Android.mk" \
        APP_ABI="$ABI" \
        NDK_OUT="$out/obj" \
        NDK_LIBS_OUT="$out/libs" \
        -j"$JOBS"
    ani_ok "AIDE main" "$(output_rel "$out/libs/$ABI/android-native-imgui")"
}

build_aide_file() {
    local stem="$1"
    local project="$ROOT/AIDE/jni/$stem"
    if [ ! -f "$project/jni/$stem.cpp" ] || [ ! -f "$project/jni/Android.mk" ]; then
        ani_error "AIDE project not found: AIDE/jni/$stem/jni/$stem.cpp"
        exit 1
    fi
    local out="$OUT_ROOT/added/$stem"
    ani_heading "Build" "AIDE · $stem · AIDE/jni/$stem/jni/$stem.cpp · ABI=$ABI"
    "$NDK/ndk-build" \
        -C "$ROOT" \
        NDK_PROJECT_PATH="$project" \
        NDK_APPLICATION_MK="$project/jni/Application.mk" \
        APP_BUILD_SCRIPT="$project/jni/Android.mk" \
        APP_ABI="$ABI" \
        NDK_OUT="$out/obj" \
        NDK_LIBS_OUT="$out/libs" \
        -j"$JOBS"
    ani_ok "AIDE · $stem" "$(output_rel "$out/libs/$ABI/android-native-imgui")"
}

build_example() {
    local stem="$1"
    local project="$ROOT/AIDE/jni/example/$stem"
    if [ ! -f "$project/jni/Android.mk" ]; then
        ani_error "AIDE example not found: AIDE/jni/example/$stem"
        exit 1
    fi
    local out="$OUT_ROOT/examples/$stem"
    ani_heading "Build" "Example $stem · AIDE/jni/example/$stem · ABI=$ABI"
    "$NDK/ndk-build" \
        -C "$ROOT" \
        NDK_PROJECT_PATH="$project" \
        APP_BUILD_SCRIPT="$project/jni/Android.mk" \
        NDK_APPLICATION_MK="$project/jni/Application.mk" \
        APP_ABI="$ABI" \
        NDK_OUT="$out/obj" \
        NDK_LIBS_OUT="$out/libs" \
        -j"$JOBS"
    ani_ok "Example $stem" "$(output_rel "$out/libs/$ABI/android-native-imgui")"
}

build_mode_menu() {
    local stem="$1"
    local project="$ROOT/example-mode-menu/$stem"
    if [ ! -f "$project/jni/Android.mk" ]; then
        ani_error "Mode-menu project not found: example-mode-menu/$stem"
        exit 1
    fi
    local out="$OUT_ROOT/mode-menu/$stem"
    ani_heading "Build" "Mode-menu $stem · example-mode-menu/$stem · ABI=$ABI"
    "$NDK/ndk-build" \
        -C "$ROOT" \
        NDK_PROJECT_PATH="$project" \
        APP_BUILD_SCRIPT="$project/jni/Android.mk" \
        NDK_APPLICATION_MK="$project/jni/Application.mk" \
        APP_ABI="$ABI" \
        NDK_OUT="$out/obj" \
        NDK_LIBS_OUT="$out/libs" \
        -j"$JOBS"
    ani_ok "Mode-menu · $stem" "$(output_rel "$out/libs/$ABI/android-native-imgui")"
}

build_game() {
    local stem="$1"
    local project="$ROOT/game_example/$stem"
    if [ ! -f "$project/jni/Android.mk" ]; then
        ani_error "Game project not found: game_example/$stem"
        exit 1
    fi
    local out="$OUT_ROOT/games/$stem"
    ani_heading "Build" "Game $stem · game_example/$stem · ABI=$ABI"
    "$NDK/ndk-build" \
        -C "$ROOT" \
        NDK_PROJECT_PATH="$project" \
        APP_BUILD_SCRIPT="$project/jni/Android.mk" \
        NDK_APPLICATION_MK="$project/jni/Application.mk" \
        APP_ABI="$ABI" \
        NDK_OUT="$out/obj" \
        NDK_LIBS_OUT="$out/libs" \
        -j"$JOBS"
    ani_ok "Game · $stem" "$(output_rel "$out/libs/$ABI/android-native-imgui")"
}

ani_banner "android-native-imgui" "AIDE Plus / ndk-build · $ABI"
ani_kv "ABI" "$ABI"
ani_kv "NDK" "$(basename "$NDK")"
ani_kv "Jobs" "$JOBS"

case "$TARGET" in
    ""|main)
        build_main
        ;;
    all)
        build_main
        for mk in "$ROOT"/AIDE/jni/*/jni/Android.mk; do
            [ -f "$mk" ] || continue
            stem="$(basename "$(dirname "$(dirname "$mk")")")"
            [ "$stem" = "example" ] && continue
            build_aide_file "$stem"
        done
        for project in "$ROOT"/AIDE/jni/example/*; do
            [ -d "$project/jni" ] || continue
            build_example "$(basename "$project")"
        done
        for mk in "$ROOT"/example-mode-menu/*/jni/Android.mk; do
            [ -f "$mk" ] || continue
            stem="$(basename "$(dirname "$(dirname "$mk")")")"
            build_mode_menu "$stem"
        done
        for mk in "$ROOT"/game_example/*/jni/Android.mk; do
            [ -f "$mk" ] || continue
            stem="$(basename "$(dirname "$(dirname "$mk")")")"
            build_game "$stem"
        done
        ;;
    aide:*)
        build_aide_file "${TARGET#aide:}"
        ;;
    example:*)
        build_example "${TARGET#example:}"
        ;;
    mode-menu:*)
        build_mode_menu "${TARGET#mode-menu:}"
        ;;
    game:*)
        build_game "${TARGET#game:}"
        ;;
    *)
        ani_error "Unknown AIDE target: $TARGET"
        exit 1
        ;;
esac

ani_success "AIDE build complete"
