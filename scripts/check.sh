#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FAIL=0

section() {
    printf '\n== %s ==\n' "$1"
}

meta_value() {
    local file="$1"
    local key="$2"
    grep -m1 "^${key}=" "$file" 2>/dev/null | cut -d= -f2- || true
}

section "Host"
printf 'os: %s\n' "$(uname -s)"
printf 'arch: %s\n' "$(uname -m)"
if [ -n "${PREFIX:-}" ] && [[ "${PREFIX}" == *com.termux* ]]; then
    printf 'environment: Termux (%s)\n' "$PREFIX"
else
    printf 'environment: %s\n' "${TERM_PROGRAM:-shell}"
fi
printf 'project: %s\n' "$ROOT"

section "Tools"
for tool in cmake ninja make git; do
    if command -v "$tool" >/dev/null 2>&1; then
        printf '%-8s %s\n' "$tool" "$("$tool" --version 2>/dev/null | head -n1)"
    else
        printf '%-8s missing\n' "$tool"
        [ "$tool" = "cmake" ] && FAIL=1
    fi
done

section "Android NDK"
NDK=""
candidates=()
for var in ANDROID_NDK_HOME ANDROID_NDK_ROOT NDK_ROOT NDK_HOME ANDROID_NDK; do
    value="${!var:-}"
    [ -n "$value" ] && candidates+=("$value")
done
if [ -n "${PREFIX:-}" ] && [[ "${PREFIX}" == *com.termux* ]]; then
    for dir in "$PREFIX"/opt/android-ndk*; do
        [ -d "$dir" ] && candidates+=("$dir")
    done
fi
for dir in "$HOME"/android-ndk* "$HOME"/Android/Sdk/ndk/* "$HOME"/android-sdk/ndk/* \
           "$HOME"/Library/Android/sdk/ndk/* /opt/android-ndk* /usr/local/android-ndk* \
           /opt/android-sdk/ndk/* "${LOCALAPPDATA:-}"'/Android/Sdk/ndk/'*; do
    [ -d "$dir" ] && candidates+=("$dir")
done

for candidate in "${candidates[@]}"; do
    if [ -f "$candidate/build/cmake/android.toolchain.cmake" ]; then
        NDK="$candidate"
        break
    fi
done

if [ -n "$NDK" ]; then
    printf 'ndk: %s\n' "$NDK"
    [ -f "$NDK/source.properties" ] && grep -E 'Pkg.Revision' "$NDK/source.properties" | sed 's/^/     /'
else
    printf 'ndk: not found\n'
    printf '     set ANDROID_NDK_HOME or run make with -DANI_NDK=/path/to/ndk\n'
    FAIL=1
fi

section "Libraries"
for file in "$ROOT"/third_party/*/*.txt "$ROOT"/libs/*/*.txt; do
    [ -f "$file" ] || continue
    grep -q '^name=' "$file" || continue
    name="$(meta_value "$file" name)"
    path="$(meta_value "$file" path)"
    compile="$(meta_value "$file" compile)"
    update="$(meta_value "$file" update)"
    repo="$(meta_value "$file" repo)"

    status="ok"
    if [ -n "$path" ] && [ ! -d "$ROOT/$path" ]; then
        status="missing"
        FAIL=1
    fi
    if [ -z "$name" ] || [ -z "$compile" ]; then
        status="bad metadata"
        FAIL=1
    fi

    printf '%-20s %-18s update=%-5s %s\n' "$name" "$compile" "${update:-false}" "$status"
    [ -n "$repo" ] && printf '  %s\n' "$repo"
done

section "Compile rules"
check_file() {
    local label="$1"
    local file="$2"
    if [ -f "$ROOT/$file" ]; then
        printf '%-28s ok\n' "$label"
    else
        printf '%-28s missing (%s)\n' "$label" "$file"
        FAIL=1
    fi
}
check_file "imgui" "third_party/imgui/imgui.cpp"
check_file "imgui opengl3 backend" "third_party/imgui/backends/imgui_impl_opengl3.cpp"
check_file "native surface" "third_party/native_surface/ANativeWindowCreator.h"
check_file "kittymemoryex" "libs/kittymemoryex/KittyMemoryEx/KittyMemoryMgr.hpp"
check_file "keystone" "libs/keystone/include/keystone/keystone.h"
check_file "imgui notify" "libs/imgui-notify/imgui_notify.h"
check_file "imgui toggle" "libs/imgui-toggle/imgui_toggle.cpp"
check_file "nlohmann json" "libs/nlohmann/nlohmann/json.hpp"
check_file "engine" "src/ani/engine.cpp"
check_file "workspace" "workspace/main.cpp"

section "Readiness"
if [ "$FAIL" -eq 0 ]; then
    printf 'ready: run make (arm64-v8a) or make allcpu\n'
    exit 0
fi

printf 'not ready: fix the items above\n'
exit 1
