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
NDK="$(bash "$ROOT/scripts/find_ndk.sh" 2>/dev/null || true)"
if [ -n "$NDK" ]; then
    printf 'ndk: %s\n' "$NDK"
    [ -f "$NDK/source.properties" ] && grep -E 'Pkg.Revision' "$NDK/source.properties" | sed 's/^/     /'
else
    printf 'ndk: not found\n'
    printf '     set ANDROID_NDK_HOME or run make NDK=/path/to/ndk\n'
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
        printf '%-32s ok\n' "$label"
    else
        printf '%-28s missing (%s)\n' "$label" "$file"
        FAIL=1
    fi
}
check_file "imgui" "third_party/imgui/imgui.cpp"
check_file "imgui opengl3 backend" "third_party/imgui/backends/imgui_impl_opengl3.cpp"
check_file "native surface" "third_party/native_surface/ANativeWindowCreator.h"
check_file "android version support" "third_party/native_surface/AndroidVersionSupport.h"
check_file "kittymemoryex" "libs/kittymemoryex/KittyMemoryEx/KittyMemoryMgr.hpp"
check_file "keystone" "libs/keystone/include/keystone/keystone.h"
check_file "imgui notify" "libs/imgui-notify/imgui_notify.h"
check_file "imgui toggle" "libs/imgui-toggle/imgui_toggle.cpp"
check_file "nlohmann json" "libs/nlohmann/nlohmann/json.hpp"
check_file "engine" "src/ani/engine.cpp"
check_file "workspace main" "workspace/main.cpp"
check_file "workspace tmp" "workspace/tmp.cpp"
check_file "example 07" "examples/07_http_get.cpp"
check_file "example 13" "examples/13_http_rest.cpp"
check_file "example 15" "examples/15_display_control.cpp"
check_file "example 16" "examples/16_image_terminal.cpp"
check_file "example 17" "examples/17_password_terminal.cpp"
check_file "example 18" "examples/18_simple_library.cpp"
check_file "simplemath" "libs/simplemath/simplemath.cpp"
check_file "simplemath header" "libs/simplemath/include/simplemath/simplemath.h"
check_file "simplemath metadata" "libs/simplemath/simplemath.txt"
check_file "terminal" "src/ani/terminal.cpp"
check_file "http client" "src/ani/net.cpp"
check_file "images" "src/ani/images.cpp"
check_file "logging" "src/ani/log.cpp"
check_file "embed script" "cmake/embed_images.cmake"
check_file "embed certs" "cmake/embed_certs.cmake"
check_file "mbedtls" "libs/mbedtls/include/mbedtls/ssl.h"
check_file "ca bundle" "assets/certs/ca-bundle.pem"
check_file "sample png" "assets/images/sample.png"
check_file "sample jpg" "assets/images/sample.jpg"
check_file "docs" "docs.md"
check_file "readme" "README.md"
check_file "note" "note.md"

section "AIDE modules"
aide_root_probe() {
    make -s -f - PROBE_MK="$1" PROBE_LOCAL_PATH="$2" <<'MK' 2>/dev/null
my-dir = $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ifdef PROBE_LOCAL_PATH
LOCAL_PATH := $(PROBE_LOCAL_PATH)
endif
include $(PROBE_MK)
$(info $(PROJECT_ROOT))
all: ;
MK
}

check_aide_module() {
    local label="$1"
    local file="$2"
    if [ ! -f "$file" ]; then
        printf '%-32s missing\n' "$label"
        FAIL=1
        return
    fi
    if grep -q '^ifndef LOCAL_PATH$' "$file"; then
        printf '%-32s guards LOCAL_PATH\n' "$label"
        FAIL=1
        return
    fi
    local root
    root="$(aide_root_probe "$file" "/fake/ndk/sources/android/cpufeatures")"
    if [ "$root" != "$ROOT" ]; then
        printf '%-32s resolves %s\n' "$label" "${root:-nothing}"
        FAIL=1
    else
        printf '%-32s ok\n' "$label"
    fi
}

if command -v make >/dev/null 2>&1; then
    check_aide_module "AIDE canonical" "$ROOT/AIDE/jni/Android.mk"
    check_aide_module "AIDE workspace" "$ROOT/workspace/jni/Android.mk"
    for file in "$ROOT"/AIDE/jni/example/*/jni/Android.mk; do
        [ -f "$file" ] || continue
        name="$(basename "$(dirname "$(dirname "$file")")")"
        check_aide_module "AIDE example $name" "$file"
    done
else
    printf 'make missing, skipped\n'
fi

section "Readiness"
if [ "$FAIL" -eq 0 ]; then
    printf 'ready: run make (arm64-v8a) or make allcpu\n'
    exit 0
fi

printf 'not ready: fix the items above\n'
exit 1
