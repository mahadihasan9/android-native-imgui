#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"
source "$ROOT/scripts/font_list.sh"

TARGET="${1:-${NAME:-}}"
list="$ROOT/FontList.txt"

if [ -z "$TARGET" ]; then
    ani_error "Usage: make font-remove NAME  (or make font-remove NAME=x)"
    exit 1
fi

target_norm="$(font_lower "$(font_trim "$TARGET")")"
if font_is_builtin_name "$target_norm"; then
    ani_error "Built-in font alias cannot be removed: $target_norm"
    exit 1
fi

font_name=""
font_rel=""
if font_rel="$(font_list_lookup_path "$list" "$target_norm")"; then
    font_name="$target_norm"
fi

if [ -z "$font_rel" ]; then
    for query in "$(basename "$TARGET")" "${TARGET##*/}"; do
        query="$(font_lower "$(font_trim "$query")")"
        for candidate in "$query" "${query%.*}"; do
            [ -n "$candidate" ] || continue
            if font_is_builtin_name "$candidate"; then
                continue
            fi
            if font_rel="$(font_list_lookup_path "$list" "$candidate")"; then
                font_name="$candidate"
                break 2
            fi
        done
    done
fi

if [ -z "$font_rel" ]; then
    if [ -f "$TARGET" ]; then
        found="$TARGET"
    else
        found="$(font_find_file_case "$ROOT/assets/fonts" "$(basename "$TARGET")" || true)"
        if [ -z "$found" ]; then
            found="$(font_find_file_case "$ROOT/assets/fonts" "${TARGET##*/}" || true)"
        fi
    fi
    if [ -n "$found" ] && [ -f "$found" ]; then
        abs_found="$(cd "$(dirname "$found")" && pwd)/$(basename "$found")"
        case "$abs_found" in
            "$ROOT"/assets/fonts/*)
                font_rel="assets/fonts/$(basename "$abs_found")"
                ;;
            *)
                ani_error "Font must live in assets/fonts/: $found"
                exit 1
                ;;
        esac
        if font_name="$(font_list_name_for_path "$list" "$font_rel")"; then
            :
        else
            base="$(basename "$font_rel")"
            font_name="$(font_lower "${base%.*}")"
        fi
    fi
fi

if [ -z "$font_rel" ]; then
    ani_error "Font not found in FontList.txt or assets/fonts/: $TARGET"
    exit 1
fi

font_path="$ROOT/$font_rel"
if font_is_builtin_name "$font_name" || font_is_builtin_file "$font_path"; then
    ani_error "Built-in font cannot be removed: $font_name ($font_rel)"
    exit 1
fi

font_list_remove "$list" "$font_name" || true

removed_file=0
if [ -f "$font_path" ] && ! font_list_references_path "$list" "$font_rel"; then
    rm -f "$font_path"
    removed_file=1
fi

ani_banner "android-native-imgui" "Remove a font from assets/fonts"
ani_success "Font removed: $font_name"
printf '  %sFile%s     %s%s\n' "$C_DIM" "$C_RESET" "$font_rel" "$([ "$removed_file" -eq 1 ] && printf ' (deleted)' || printf ' (still used by FontList.txt)')"
printf '  %sList%s     FontList.txt updated\n' "$C_DIM" "$C_RESET"
printf '  %sNote%s     Literal ani::font::get("%s") calls in sources now report not found until the entry is added again.\n' "$C_DIM" "$C_RESET" "$font_name"
