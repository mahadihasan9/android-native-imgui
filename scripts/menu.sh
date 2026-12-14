#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail
shopt -s nullglob

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ABI="${1:-arm64-v8a}"
JOBS="${2:-4}"
CHOICE="${3:-}"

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

count=${#names[@]}
NDK="${ANDROID_NDK_HOME:-}"
if [ -z "$NDK" ]; then
    NDK="$(bash "$ROOT/scripts/find_ndk.sh" 2>/dev/null || true)"
fi

printf '\nandroid-native-imgui\n'
printf '  ABI : %s\n' "$ABI"
printf '  NDK : %s\n\n' "${NDK:-not found}"
printf '    0) All workspaces + all examples\n'
for i in "${!names[@]}"; do
    printf '%5d) %s\n' "$((i + 1))" "${names[$i]}"
done
printf '\n'

if [ -z "$CHOICE" ]; then
    if [ ! -t 0 ]; then
        CHOICE=0
        printf 'No terminal, selecting 0 (all).\n'
    else
        read -r -p "Select [0-$count]: " CHOICE
    fi
fi

if ! [[ "$CHOICE" =~ ^[0-9]+$ ]] || [ "$CHOICE" -gt "$count" ]; then
    printf 'Invalid selection: %s\n' "$CHOICE" >&2
    exit 1
fi

if [ "$CHOICE" -eq 0 ]; then
    printf 'Building all workspaces and examples for %s\n' "$ABI"
    exec make -C "$ROOT" --no-print-directory all ABI="$ABI" JOBS="$JOBS"
fi

index=$((CHOICE - 1))
printf 'Building %s for %s\n' "${names[$index]}" "$ABI"
exec make -C "$ROOT" --no-print-directory build TARGET="${targets[$index]}" ABI="$ABI" JOBS="$JOBS"
