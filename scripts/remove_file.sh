#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

KIND="${1:-${KIND:-}}"
NAME="${2:-${NAME:-}}"
FORCE="${3:-${FORCE:-0}}"

ani_banner "android-native-imgui" "Remove a workspace file, AIDE project or library"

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
    printf '  %s2)%s %sAIDE%s       %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "AIDE/jni/<name>/  · separate AIDE project"
    printf '  %s3)%s %sLibrary%s    %s\n' "$C_GREEN" "$C_RESET" "$C_BOLD" "$C_RESET" "libs/<name>/  +  include/ani/ui/<name>.h"
    if [ ! -t 0 ]; then
        ani_error "No terminal detected. Use: make remove-file KIND=workspace|aide|lib NAME=<name>"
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
        ani_error "No terminal detected. Use: make remove-file KIND=$KIND NAME=<name>"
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

if [ "$KIND" = "workspace" ]; then
    if [ "$NAME" = "main" ] || [ "$NAME" = "tmp" ]; then
        ani_error "Refusing to remove built-in workspace/$NAME.cpp"
        exit 1
    fi
    label="workspace/$NAME.cpp"
    path="$ROOT/$label"
    if [ ! -f "$path" ]; then
        ani_error "Workspace file not found: $label"
        exit 1
    fi
elif [ "$KIND" = "aide" ]; then
    if [ "$NAME" = "example" ]; then
        ani_error "Refusing to remove AIDE/jni/example"
        exit 1
    fi
    label="AIDE/jni/$NAME"
    path="$ROOT/$label"
    if [ ! -d "$path" ] || [ ! -f "$path/jni/$NAME.cpp" ]; then
        ani_error "Added AIDE project not found: $label"
        exit 1
    fi
else
    label="libs/$NAME"
    path="$ROOT/$label"
    if [ ! -d "$path" ]; then
        ani_error "Library not found: $label"
        exit 1
    fi
fi

ani_section "Will remove"
printf '  %s- %s%s\n' "$C_RED" "$label" "$C_RESET"
if [ "$KIND" = "lib" ]; then
    header_rel="include/ani/ui/$NAME.h"
    if [ -f "$ROOT/$header_rel" ]; then
        printf '  %s- %s%s\n' "$C_RED" "$header_rel" "$C_RESET"
    fi
    printf '  %s- %s%s\n' "$C_RED" "libs/libraries.cmake / libs/libraries.mk wiring (regenerated)" "$C_RESET"
fi

if [ "$FORCE" != "1" ]; then
    if [ ! -t 0 ]; then
        ani_error "Confirmation required. Re-run with: make remove-file KIND=$KIND NAME=$NAME FORCE=1"
        exit 1
    fi
    printf '\n  %sType yes to remove:%s ' "$C_BOLD" "$C_RESET"
    if ! IFS= read -r answer; then
        printf '\n'
        ani_error "Cancelled"
        exit 1
    fi
    if [ "$answer" != "yes" ]; then
        ani_error "Cancelled"
        exit 1
    fi
fi

if [ "$KIND" = "workspace" ]; then
    rm -f "$path"
    rm -f "$ROOT/build/"*/"android-native-imgui-$NAME"
    rm -rf "$ROOT/build/"*/CMakeFiles/"android-native-imgui-$NAME.dir"
elif [ "$KIND" = "aide" ]; then
    rm -rf "$path"
    rm -rf "$ROOT/build/aide/"*/added/"$NAME"
else
    bash "$ROOT/libs/remove.sh" "$NAME"
fi

ani_success "Removed $label"
case "$KIND" in
    workspace)
        printf '  %sCMake%s  target android-native-imgui-%s dropped on the next configure\n' "$C_DIM" "$C_RESET" "$NAME"
        ;;
    aide)
        printf '  %sAIDE%s   project removed from the AIDE build list automatically\n' "$C_DIM" "$C_RESET"
        ;;
    lib)
        printf '  %sWiring%s libs/libraries.cmake, libs/libraries.mk and AIDE examples refreshed\n' "$C_DIM" "$C_RESET"
        ;;
esac
printf '  %sCheck%s  make check\n' "$C_DIM" "$C_RESET"
