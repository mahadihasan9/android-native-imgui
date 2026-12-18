#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

KIND="${1:-${KIND:-}}"
NAME="${2:-${NAME:-}}"

ani_banner "android-native-imgui" "Add a new source file"

case "${KIND,,}" in
    workspace|1)
        KIND="workspace"
        ;;
    aide|2)
        KIND="aide"
        ;;
    "")
        ;;
    *)
        ani_error "Invalid KIND: $KIND (use workspace or aide)"
        exit 1
        ;;
esac

if [ -z "$KIND" ]; then
    ani_section "Location"
    printf '  %s1)%s %sWorkspace%s  %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "workspace/<name>.cpp  · CMake build"
    printf '  %s2)%s %sAIDE%s       %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "AIDE/jni/<name>/jni/  · separate AIDE project"
    if [ ! -t 0 ]; then
        ani_error "No terminal detected. Use: make add-file KIND=workspace|aide NAME=<name>"
        exit 1
    fi
    while true; do
        printf '\n  %s%s Select location [1-2]:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "$C_RESET"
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
        printf '\n  %s%s File name (without .cpp):%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "$C_RESET"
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

if [ "$KIND" = "workspace" ]; then
    label="workspace/$NAME.cpp"
    target="android-native-imgui-$NAME"
    path="$ROOT/$label"
    if [ -e "$path" ]; then
        ani_error "File already exists: $label"
        exit 1
    fi
else
    label="AIDE/jni/$NAME/jni/$NAME.cpp"
    target="aide:$NAME"
    path="$ROOT/AIDE/jni/$NAME"
    if [ -e "$path" ]; then
        ani_error "AIDE project already exists: AIDE/jni/$NAME"
        exit 1
    fi
fi

title="${NAME//_/ }"
title="${title//-/ }"
title="${title^}"

if [ "$KIND" = "workspace" ]; then
    cat > "$path" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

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
else
    mkdir -p "$path/jni"
    cat > "$path/jni/$NAME.cpp" <<EOF
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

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
    python3 - "$ROOT/AIDE/jni/Android.mk" "$path/jni/Android.mk" "$NAME.cpp" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
source = source.replace(
    'PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)',
    'PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../..)',
)
source = source.replace(
    'ifndef ANI_PROJECT_DIR\nANI_PROJECT_DIR := .\nendif\n',
    'ANI_PROJECT_DIR := .\n',
)
source = source.replace(
    '$(ANI_PROJECT_DIR)/main.cpp',
    f'$(ANI_PROJECT_DIR)/{sys.argv[3]}',
)
Path(sys.argv[2]).write_text(source)
PY
    cp "$ROOT/AIDE/jni/Application.mk" "$path/jni/Application.mk"
fi

ani_success "Created $label"
printf '  %sKind%s    %s\n' "$C_DIM" "$C_RESET" "$KIND"
printf '  %sTarget%s  %s\n' "$C_DIM" "$C_RESET" "$target"
if [ "$KIND" = "workspace" ]; then
    printf '  %sBuild%s   make build TARGET=%s ABI=arm64-v8a\n' "$C_DIM" "$C_RESET" "$target"
    printf '  %sMenu%s    make   or   make main ABI=arm64-v8a\n' "$C_DIM" "$C_RESET"
    printf '  %sPush%s    make run ABI=arm64-v8a (builds automatically if needed)\n' "$C_DIM" "$C_RESET"
else
    printf '  %sProject%s AIDE/jni/%s/jni/%s.cpp · Android.mk · Application.mk\n' "$C_DIM" "$C_RESET" "$NAME" "$NAME"
    printf '  %sBuild%s   make aide ABI=arm64-v8a  then select "AIDE · %s"\n' "$C_DIM" "$C_RESET" "$NAME"
    printf '  %sDirect%s  AIDE/build.sh arm64-v8a %s\n' "$C_DIM" "$C_RESET" "$target"
    printf '  %sAIDE%s    open AIDE/jni/%s in the app, or run the build action\n' "$C_DIM" "$C_RESET" "$NAME"
    printf '  %sPush%s    make run ABI=arm64-v8a (builds automatically if needed)\n' "$C_DIM" "$C_RESET"
fi
