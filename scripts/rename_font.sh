#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"
source "$ROOT/scripts/font_list.sh"

OLD="${1:-${OLD:-}}"
NEW_INPUT="${2:-${NAME:-${NEW:-}}}"
list="$ROOT/FontList.txt"

if [ -z "$OLD" ] || [ -z "$NEW_INPUT" ]; then
    ani_error "Usage: make font-rename OLD NEW  (or make font-rename OLD NAME=NEW)"
    exit 1
fi

old_norm="$(font_lower "$(font_trim "$OLD")")"
if font_is_builtin_name "$old_norm"; then
    ani_error "Built-in font alias cannot be renamed: $old_norm"
    exit 1
fi

old_name=""
old_rel=""
if old_rel="$(font_list_lookup_path "$list" "$old_norm")"; then
    old_name="$old_norm"
fi

if [ -z "$old_rel" ]; then
    for query in "$(basename "$OLD")" "${OLD##*/}"; do
        query="$(font_lower "$(font_trim "$query")")"
        for candidate in "$query" "${query%.*}"; do
            [ -n "$candidate" ] || continue
            if font_is_builtin_name "$candidate"; then
                continue
            fi
            if old_rel="$(font_list_lookup_path "$list" "$candidate")"; then
                old_name="$candidate"
                break 2
            fi
        done
    done
fi

if [ -z "$old_rel" ]; then
    if [ -f "$OLD" ]; then
        found="$OLD"
    else
        found="$(font_find_file_case "$ROOT/assets/fonts" "$(basename "$OLD")" || true)"
        if [ -z "$found" ]; then
            found="$(font_find_file_case "$ROOT/assets/fonts" "${OLD##*/}" || true)"
        fi
    fi
    if [ -n "$found" ] && [ -f "$found" ]; then
        abs_found="$(cd "$(dirname "$found")" && pwd)/$(basename "$found")"
        case "$abs_found" in
            "$ROOT"/assets/fonts/*)
                old_rel="assets/fonts/$(basename "$abs_found")"
                ;;
            *)
                ani_error "Font must live in assets/fonts/: $found"
                exit 1
                ;;
        esac
        if old_name="$(font_list_name_for_path "$list" "$old_rel")"; then
            :
        else
            base="$(basename "$old_rel")"
            old_name="$(font_lower "${base%.*}")"
        fi
    fi
fi

if [ -z "$old_rel" ]; then
    ani_error "Font not found: $OLD"
    exit 1
fi

old_path="$ROOT/$old_rel"
if [ ! -f "$old_path" ]; then
    ani_error "Font file missing: $old_rel"
    exit 1
fi
if font_is_builtin_file "$old_path" || font_is_builtin_name "$old_name"; then
    ani_error "Built-in font cannot be renamed: $old_name ($old_rel)"
    exit 1
fi

new_name="$(font_lower "$(font_trim "$NEW_INPUT")")"
for suffix in .ttf .otf .ttc; do
    if [[ "$new_name" == *"$suffix" ]]; then
        new_name="${new_name%"$suffix"}"
    fi
done

if [[ ! "$new_name" =~ ^[a-z0-9][a-z0-9_-]*$ ]]; then
    ani_error "Invalid font name: ${new_name:-empty} (use letters, digits, '_' or '-')"
    exit 1
fi
if font_is_builtin_name "$new_name"; then
    ani_error "Reserved font name: $new_name (built-in alias; choose another name)"
    exit 1
fi
if [ "$new_name" = "$old_name" ]; then
    ani_error "New font name is the same as the old name: $new_name"
    exit 1
fi
if existing="$(font_list_lookup_path "$list" "$new_name")"; then
    if [ "$existing" != "$old_rel" ]; then
        ani_error "Font name already exists: $new_name = $existing"
        exit 1
    fi
fi

base="$(basename "$old_rel")"
ext="${base##*.}"
new_rel="assets/fonts/$new_name.$ext"
new_path="$ROOT/$new_rel"

if [ -e "$new_path" ] && [ "$new_path" != "$old_path" ]; then
    ani_error "Destination font already exists: $new_rel"
    exit 1
fi

mv "$old_path" "$new_path"

font_list_replace_path "$list" "$old_rel" "$new_rel"
if [ -n "$old_name" ]; then
    font_list_remove "$list" "$old_name" || true
fi
font_list_set "$list" "$new_name" "$new_rel"

size="$(wc -c < "$new_path" | tr -d ' ')"
ani_banner "android-native-imgui" "Rename a font in assets/fonts"
ani_success "Font renamed: $old_name -> $new_name"
printf '  %sName%s     %s\n' "$C_DIM" "$C_RESET" "$new_name"
printf '  %sFile%s     %s\n' "$C_DIM" "$C_RESET" "$new_rel"
printf '  %sList%s     FontList.txt\n' "$C_DIM" "$C_RESET"
printf '  %sSize%s     %s bytes\n' "$C_DIM" "$C_RESET" "$size"
ani_section "Use it"
printf '  ImFont *f = ani::font::get("%s");\n' "$new_name"
printf '  %sOld name%s get("%s") is no longer available.\n' "$C_DIM" "$C_RESET" "$old_name"
