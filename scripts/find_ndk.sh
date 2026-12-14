#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -uo pipefail

candidates=()

for var in ANI_NDK ANDROID_NDK_HOME ANDROID_NDK_ROOT NDK_ROOT NDK_HOME ANDROID_NDK; do
    value="${!var:-}"
    [ -n "$value" ] && candidates+=("$value")
done

for sdk in "${ANDROID_HOME:-}" "${ANDROID_SDK_ROOT:-}"; do
    [ -n "$sdk" ] && candidates+=("$sdk/ndk/"*)
done

if [ -n "${PREFIX:-}" ] && [[ "${PREFIX}" == *com.termux* ]]; then
    for dir in "$PREFIX"/opt/android-ndk*; do
        [ -d "$dir" ] && candidates+=("$dir")
    done
fi

for dir in \
    "$HOME"/android-ndk* \
    "$HOME"/Android/Sdk/ndk/* \
    "$HOME"/android-sdk/ndk/* \
    "$HOME"/Library/Android/sdk/ndk/* \
    /opt/android-ndk* \
    /usr/local/android-ndk* \
    /opt/android-sdk/ndk/* \
    "${LOCALAPPDATA:-/nonexistent}"/Android/Sdk/ndk/*; do
    [ -d "$dir" ] && candidates+=("$dir")
done

for candidate in "${candidates[@]}"; do
    if [ -f "$candidate/build/cmake/android.toolchain.cmake" ]; then
        printf '%s\n' "$(cd "$candidate" && pwd)"
        exit 0
    fi
done

exit 1
