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
ABI_FIXED="${4:-0}"
ALL_ABIS=(arm64-v8a armeabi-v7a x86 x86_64)

names=()
targets=()

workspace_files=()
for fixed in main.cpp tmp.cpp; do
    if [ -f "$ROOT/workspace/$fixed" ]; then
        workspace_files+=("$fixed")
    fi
done
for path in "$ROOT"/workspace/*.cpp; do
    file="$(basename "$path")"
    if [ "$file" = "main.cpp" ] || [ "$file" = "tmp.cpp" ]; then
        continue
    fi
    workspace_files+=("$file")
done

for file in "${workspace_files[@]}"; do
    stem="${file%.cpp}"
    case "$file" in
        main.cpp) names+=("Workspace 1 - Toggle + notify design") ;;
        tmp.cpp) names+=("Workspace 2 - tmp.cpp (pure ImGui scratch)") ;;
        *) names+=("Workspace - ${stem//_/ }") ;;
    esac
    if [ "$stem" = "main" ]; then
        targets+=("android-native-imgui")
    else
        targets+=("android-native-imgui-$stem")
    fi
done

for path in "$ROOT"/examples/*.cpp; do
    file="$(basename "$path")"
    stem="${file%.cpp}"
    names+=("Example ${stem//_/ }")
    targets+=("example_$stem")
done

if [ -f "$ROOT/example-mode-menu/sniper_3d/jni/main.cpp" ]; then
    names+=("Example 19 - Sniper 3D ESP + aimbot (AIDE project)")
    targets+=("example_esp_example")
fi
if [ -f "$ROOT/example-mode-menu/battle_royale_offline/jni/main.cpp" ]; then
    names+=("Example - Battle Royale ESP (AIDE project)")
    targets+=("example_battle_royale_esp")
fi

for path in "$ROOT"/game_example/*/jni/main.cpp; do
    [ -f "$path" ] || continue
    stem="$(basename "$(dirname "$(dirname "$path")")")"
    names+=("Game ${stem//_/ }")
    targets+=("game_$stem")
done

count=${#names[@]}
NDK="${ANDROID_NDK_HOME:-}"
if [ -z "$NDK" ]; then
    NDK="$(bash "$ROOT/scripts/find_ndk.sh" 2>/dev/null || true)"
fi

ani_banner "android-native-imgui" "standalone native ImGui build menu"
ani_kv "ABI" "$ABI"
ani_kv "NDK" "${NDK:-not found}"
ani_kv "Jobs" "$JOBS"

ani_section "Targets"
printf '   %s%2d)%s %sAll workspaces + all examples%s\n' "$C_BOLD$C_CYAN" 0 "$C_RESET" "$C_BOLD" "$C_RESET"
for i in "${!names[@]}"; do
    printf '   %s%2d)%s %s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "${names[$i]}"
done

if [ -z "$CHOICE" ]; then
    if [ ! -t 0 ]; then
        CHOICE=0
        printf '\n  %sNo terminal detected; selecting 0 (all).%s\n' "$C_DIM" "$C_RESET"
    else
        printf '\n  %sSelect [0-%d]:%s ' "$C_BOLD" "$count" "$C_RESET"
        read -r CHOICE
    fi
fi

if ! [[ "$CHOICE" =~ ^[0-9]+$ ]] || [ "$CHOICE" -gt "$count" ]; then
    ani_error "Invalid selection: $CHOICE"
    exit 1
fi

selected_abis=()
if [ "$ABI_FIXED" = "1" ]; then
    selected_abis=("$ABI")
elif [ ! -t 0 ]; then
    selected_abis=("$ABI")
else
    printf '\n  %sSelect ABI:%s\n' "$C_BOLD" "$C_RESET"
    printf '   %s 1)%s %s\n' "$C_GREEN" "$C_RESET" "${ALL_ABIS[0]}"
    printf '   %s 2)%s %s\n' "$C_GREEN" "$C_RESET" "${ALL_ABIS[1]}"
    printf '   %s 3)%s %s\n' "$C_GREEN" "$C_RESET" "${ALL_ABIS[2]}"
    printf '   %s 4)%s %s\n' "$C_GREEN" "$C_RESET" "${ALL_ABIS[3]}"
    printf '   %s%2d)%s %sAll ABIs%s\n' "$C_BOLD$C_CYAN" 0 "$C_RESET" "$C_BOLD" "$C_RESET"
    printf '\n  %sSelect [0-4] (default 1):%s ' "$C_BOLD" "$C_RESET"
    read -r abi_choice
    if [ -z "$abi_choice" ]; then
        abi_choice=1
    fi
    if ! [[ "$abi_choice" =~ ^[0-4]$ ]]; then
        ani_error "Invalid ABI selection: $abi_choice"
        exit 1
    fi
    if [ "$abi_choice" -eq 0 ]; then
        selected_abis=("${ALL_ABIS[@]}")
    else
        selected_abis=("${ALL_ABIS[$((abi_choice - 1))]}")
    fi
fi

if [ "$CHOICE" -eq 0 ]; then
    for abi in "${selected_abis[@]}"; do
        ani_heading "Building" "all workspaces + examples · ABI=$abi · jobs=$JOBS"
        make -C "$ROOT" --no-print-directory all ABI="$abi" JOBS="$JOBS"
    done
else
    index=$((CHOICE - 1))
    for abi in "${selected_abis[@]}"; do
        ani_heading "Building" "${names[$index]} · ABI=$abi · jobs=$JOBS"
        make -C "$ROOT" --no-print-directory build TARGET="${targets[$index]}" ABI="$abi" JOBS="$JOBS"
    done
fi
