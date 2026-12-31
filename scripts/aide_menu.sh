#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail
shopt -s nullglob

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

ABI="${1:-arm64-v8a}"
JOBS="${2:-4}"
CHOICE="${3:-}"

names=()
targets=()

names+=("AIDE main (AIDE/jni/main.cpp)")
targets+=("main")

for mk in "$ROOT"/AIDE/jni/*/jni/Android.mk; do
    [ -f "$mk" ] || continue
    stem="$(basename "$(dirname "$(dirname "$mk")")")"
    [ "$stem" = "example" ] && continue
    names+=("AIDE · $stem")
    targets+=("aide:$stem")
done

for path in "$ROOT"/AIDE/jni/example/*/jni/Android.mk; do
    [ -f "$path" ] || continue
    stem="$(basename "$(dirname "$(dirname "$path")")")"
    names+=("Example ${stem//_/ }")
    targets+=("example:$stem")
done

for path in "$ROOT"/example-mode-menu/*/jni/Android.mk; do
    [ -f "$path" ] || continue
    stem="$(basename "$(dirname "$(dirname "$path")")")"
    names+=("Mode-menu ${stem//_/ }")
    targets+=("mode-menu:$stem")
done

for path in "$ROOT"/game_example/*/jni/Android.mk; do
    [ -f "$path" ] || continue
    stem="$(basename "$(dirname "$(dirname "$path")")")"
    names+=("Game ${stem//_/ }")
    targets+=("game:$stem")
done

count=${#names[@]}
NDK="${ANDROID_NDK_HOME:-}"
if [ -z "$NDK" ]; then
    NDK="$(bash "$ROOT/scripts/find_ndk.sh" 2>/dev/null || true)"
fi

ani_banner "android-native-imgui" "AIDE Plus build menu · ndk-build"
ani_kv "ABI" "$ABI"
ani_kv "NDK" "${NDK:-not found}"
ani_kv "Jobs" "$JOBS"

ani_section "AIDE targets"
printf '   %s%2d)%s %sAll AIDE projects%s\n' "$C_BOLD$C_CYAN" 0 "$C_RESET" "$C_BOLD" "$C_RESET"
for i in "${!names[@]}"; do
    printf '   %s%2d)%s %s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "${names[$i]}"
done

if [ -z "$CHOICE" ]; then
    if [ ! -t 0 ]; then
        CHOICE=1
        printf '\n  %sNo terminal detected; selecting 1 (AIDE main).%s\n' "$C_DIM" "$C_RESET"
    else
        printf '\n  %sSelect [0-%d]:%s ' "$C_BOLD" "$count" "$C_RESET"
        read -r CHOICE
    fi
fi

if ! [[ "$CHOICE" =~ ^[0-9]+$ ]] || [ "$CHOICE" -gt "$count" ]; then
    ani_error "Invalid selection: $CHOICE"
    exit 1
fi

if [ "$CHOICE" -eq 0 ]; then
    exec bash "$ROOT/AIDE/build.sh" "$ABI" all "$JOBS"
fi

index=$((CHOICE - 1))
ani_heading "AIDE build" "${names[$index]} · ABI=$ABI · jobs=$JOBS"
exec bash "$ROOT/AIDE/build.sh" "$ABI" "${targets[$index]}" "$JOBS"
