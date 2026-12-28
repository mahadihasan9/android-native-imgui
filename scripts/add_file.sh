#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

KIND="${1:-${KIND:-}}"
NAME="${2:-${NAME:-}}"

ani_banner "android-native-imgui" "Add a new source, project or library"

case "${KIND,,}" in
    workspace|1)
        KIND="workspace"
        ;;
    aide|2)
        KIND="aide"
        ;;
    lib|library|3)
        KIND="lib"
        ;;
    "")
        ;;
    *)
        ani_error "Invalid KIND: $KIND (use workspace, aide or lib)"
        exit 1
        ;;
esac

if [ -z "$KIND" ]; then
    ani_section "Location"
    printf '  %s1)%s %sWorkspace%s  %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "workspace/<name>.cpp  · CMake build"
    printf '  %s2)%s %sAIDE%s       %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "AIDE/jni/<name>/jni/  · separate AIDE project"
    printf '  %s3)%s %sLibrary%s    %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "libs/<name>/  +  include/ani/ui/<name>.h"
    if [ ! -t 0 ]; then
        ani_error "No terminal detected. Use: make add-file KIND=workspace|aide|lib NAME=<name>"
        exit 1
    fi
    while true; do
        printf '\n  %s%s Select location [1-3]:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "$C_RESET"
        if ! IFS= read -r choice; then
            printf '\n'
            ani_error "No location selected"
            exit 1
        fi
        case "$choice" in
            1)
                KIND="workspace"
                break
                ;;
            2)
                KIND="aide"
                break
                ;;
            3)
                KIND="lib"
                break
                ;;
            *)
                ani_error "Invalid selection: $choice"
                ;;
        esac
    done
fi

if [ -z "$NAME" ]; then
    if [ ! -t 0 ]; then
        ani_error "No terminal detected. Use: make add-file KIND=$KIND NAME=<name>"
        exit 1
    fi
    while true; do
        printf '\n  %s%s %s name:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" \
            "$([ "$KIND" = "lib" ] && printf 'Library' || printf 'File')" "$C_RESET"
        if ! IFS= read -r input_name; then
            printf '\n'
            ani_error "No file name given"
            exit 1
        fi
        if [[ "$input_name" == *.cpp ]]; then
            input_name="${input_name%.cpp}"
        fi
        if [[ "$input_name" =~ ^[A-Za-z0-9][A-Za-z0-9_-]*$ ]]; then
            NAME="$input_name"
            break
        fi
        ani_error "Use letters, digits, '_' or '-', starting with a letter or digit"
    done
else
    if [[ "$NAME" == *.cpp ]]; then
        NAME="${NAME%.cpp}"
    fi
    if [[ ! "$NAME" =~ ^[A-Za-z0-9][A-Za-z0-9_-]*$ ]]; then
        ani_error "Invalid NAME: $NAME (use letters, digits, '_' or '-')"
        exit 1
    fi
fi

if [ "$KIND" = "lib" ] && [[ ! "$NAME" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]]; then
    ani_error "Invalid library NAME: $NAME (use letters, digits or '_' starting with a letter or '_')"
    exit 1
fi

title="${NAME//_/ }"
title="${title//-/ }"
title="${title^}"

if [ "$KIND" = "workspace" ]; then
    label="workspace/$NAME.cpp"
    target="android-native-imgui-$NAME"
    path="$ROOT/$label"
    if [ -e "$path" ]; then
        ani_error "File already exists: $label"
        exit 1
    fi
elif [ "$KIND" = "aide" ]; then
    label="AIDE/jni/$NAME/jni/$NAME.cpp"
    target="aide:$NAME"
    path="$ROOT/AIDE/jni/$NAME"
    if [ -e "$path" ]; then
        ani_error "AIDE project already exists: AIDE/jni/$NAME"
        exit 1
    fi
else
    label="libs/$NAME/$NAME.txt"
    target="$NAME"
    path="$ROOT/libs/$NAME"
    header_rel="include/ani/ui/$NAME.h"
    header_path="$ROOT/$header_rel"
    if [ -e "$path" ]; then
        ani_error "Library already exists: libs/$NAME"
        exit 1
    fi
    if [ -e "$header_path" ]; then
        ani_error "UI header already exists: $header_rel"
        exit 1
    fi
fi

if [ "$KIND" = "workspace" ]; then
    cat > "$path" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("$title");

    ImGui::Text("Edit $label");
    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
EOF
elif [ "$KIND" = "aide" ]; then
    mkdir -p "$path/jni"
    cat > "$path/jni/$NAME.cpp" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ui.h"

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(120, 160), ImGuiCond_FirstUseEver);
    ImGui::Begin("$title");

    ImGui::Text("Edit $label");
    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
EOF
    mk_source="$(cat "$ROOT/AIDE/jni/Android.mk")"
    old='PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)'
    new='PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../..)'
    mk_source=${mk_source/"$old"/"$new"}
    old=$'ifndef ANI_PROJECT_DIR\nANI_PROJECT_DIR := .\nendif\n'
    new=$'ANI_PROJECT_DIR := .\n'
    mk_source=${mk_source/"$old"/"$new"}
    old='ANI_UI_SOURCE ?= main.cpp'
    new="ANI_UI_SOURCE := $NAME.cpp"
    mk_source=${mk_source/"$old"/"$new"}
    printf '%s\n' "$mk_source" > "$path/jni/Android.mk"
    cp "$ROOT/AIDE/jni/Application.mk" "$path/jni/Application.mk"
else
    mkdir -p "$path/include/$NAME" "$ROOT/include/ani/ui"
    cat > "$path/include/$NAME/$NAME.h" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

namespace $NAME {

int demo();

}
EOF
    cat > "$path/$NAME.cpp" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "$NAME/$NAME.h"

namespace $NAME {

int demo() {
    return 0;
}

}
EOF
    cat > "$header_path" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"
#include "$NAME/$NAME.h"
EOF
    cat > "$path/$NAME.txt" <<EOF
name=$title
compile=source-glob
kind=library
path=libs/$NAME
sources=$NAME.cpp
includes=libs/$NAME/include
header=$header_rel
notes=Selected when a source includes $header_rel; replace this scaffold with the real library.
EOF
fi

if [ "$KIND" = "lib" ]; then
    if bash "$ROOT/libs/install.sh" "$NAME/$NAME.txt"; then
        wiring_ok=1
    else
        wiring_ok=0
    fi
fi

ani_success "Created $label"
printf '  %sKind%s    %s\n' "$C_DIM" "$C_RESET" "$KIND"
printf '  %sTarget%s  %s\n' "$C_DIM" "$C_RESET" "$target"
if [ "$KIND" = "workspace" ]; then
    printf '  %sBuild%s   make build TARGET=%s ABI=arm64-v8a\n' "$C_DIM" "$C_RESET" "$target"
    printf '  %sMenu%s    make   or   make main ABI=arm64-v8a\n' "$C_DIM" "$C_RESET"
    printf '  %sPush%s    make run ABI=arm64-v8a (builds automatically if needed)\n' "$C_DIM" "$C_RESET"
elif [ "$KIND" = "aide" ]; then
    printf '  %sProject%s AIDE/jni/%s/jni/%s.cpp · Android.mk · Application.mk\n' "$C_DIM" "$C_RESET" "$NAME" "$NAME"
    printf '  %sBuild%s   make aide ABI=arm64-v8a  then select "AIDE · %s"\n' "$C_DIM" "$C_RESET" "$NAME"
    printf '  %sDirect%s  AIDE/build.sh arm64-v8a %s\n' "$C_DIM" "$C_RESET" "$target"
    printf '  %sAIDE%s    open AIDE/jni/%s in the app, or run the build action\n' "$C_DIM" "$C_RESET" "$NAME"
    printf '  %sPush%s    make run ABI=arm64-v8a (builds automatically if needed)\n' "$C_DIM" "$C_RESET"
else
    printf '  %sFiles%s   libs/%s/%s.cpp · libs/%s/include/%s/%s.h · %s\n' "$C_DIM" "$C_RESET" "$NAME" "$NAME" "$NAME" "$NAME" "$NAME" "$header_rel"
    printf '  %sMeta%s    libs/%s/%s.txt (header=%s)\n' "$C_DIM" "$C_RESET" "$NAME" "$NAME" "$header_rel"
    if [ "$wiring_ok" -eq 1 ]; then
        printf '  %sWiring%s  libs/libraries.cmake and libs/libraries.mk refreshed\n' "$C_DIM" "$C_RESET"
    else
        printf '  %sWiring%s  not refreshed; run: cd libs && ./install.sh %s/%s.txt\n' "$C_DIM" "$C_RESET" "$NAME" "$NAME"
    fi
    printf '  %sUse%s     #include "ani/ui/%s.h"\n' "$C_DIM" "$C_RESET" "$NAME"
    printf '  %sBuild%s   make main ABI=arm64-v8a   or   make aide ABI=arm64-v8a\n' "$C_DIM" "$C_RESET"
fi
