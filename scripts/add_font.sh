#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"
source "$ROOT/scripts/font_list.sh"

SOURCE="${1:-}"
NAME_INPUT="${2:-${NAME:-}}"
FORCE="${3:-${FORCE:-0}}"

if [ -z "$SOURCE" ]; then
    ani_error "Font path required. Use: make font-add path/to/myfont.ttf [NAME=myfont] [FORCE=1]"
    exit 1
fi

if [ ! -f "$SOURCE" ] || [ ! -r "$SOURCE" ]; then
    ani_error "Font file not found or unreadable: $SOURCE"
    exit 1
fi

base="$(basename "$SOURCE")"
ext="${base##*.}"
if [ "$base" = "$ext" ]; then
    ani_error "Font must use .ttf, .otf or .ttc: $SOURCE"
    exit 1
fi
ext="${ext,,}"
case "$ext" in
    ttf|otf|ttc)
        ;;
    *)
        ani_error "Unsupported font extension .$ext (use .ttf, .otf or .ttc)"
        exit 1
        ;;
esac

magic="$(od -An -tx1 -N4 "$SOURCE" 2>/dev/null | tr -d ' \t\r\n' || true)"
case "$magic" in
    00010000|74727565|74797031|4f54544f|74746366)
        ;;
    *)
        ani_error "Invalid font header: $SOURCE (expected TTF, OTF or TTC)"
        exit 1
        ;;
esac

if [ -n "$NAME_INPUT" ]; then
    dest_name="$(font_lower "$(font_trim "$NAME_INPUT")")"
    for suffix in .ttf .otf .ttc; do
        if [[ "$dest_name" == *"$suffix" ]]; then
            dest_name="${dest_name%"$suffix"}"
        fi
    done
else
    stem="${base%.*}"
    dest_name="$(font_lower "$stem")"
fi

if [[ ! "$dest_name" =~ ^[a-z0-9][a-z0-9_-]*$ ]]; then
    ani_error "Invalid font name: ${dest_name:-empty} (use letters, digits, '_' or '-')"
    exit 1
fi

if font_is_builtin_name "$dest_name"; then
    ani_error "Reserved font name: $dest_name (built-in alias; choose another name)"
    exit 1
fi

font_dir="$ROOT/assets/fonts"
dest_rel="assets/fonts/$dest_name.$ext"
dest="$font_dir/$dest_name.$ext"
list="$ROOT/FontList.txt"
mkdir -p "$font_dir"

existing_rel="$(font_list_lookup_path "$list" "$dest_name" || true)"
if [ -e "$dest" ]; then
    if [ "$FORCE" != "1" ] && [ "$FORCE" != "true" ]; then
        ani_error "Font already exists: $dest_rel (use FORCE=1 to replace)"
        exit 1
    fi
fi
if [ -n "$existing_rel" ] && [ "$existing_rel" != "$dest_rel" ]; then
    if [ "$FORCE" != "1" ] && [ "$FORCE" != "true" ]; then
        ani_error "Font name already listed: $dest_name = $existing_rel (use FORCE=1 to replace)"
        exit 1
    fi
fi

source_real="$(cd "$(dirname "$SOURCE")" && pwd)/$(basename "$SOURCE")"
dest_real="$(cd "$(dirname "$dest")" && pwd)/$(basename "$dest")"
if [ "$source_real" != "$dest_real" ]; then
    cp -f "$SOURCE" "$dest"
fi

font_list_set "$list" "$dest_name" "$dest_rel"

if [ -n "$existing_rel" ] && [ "$existing_rel" != "$dest_rel" ]; then
    old_abs="$ROOT/$existing_rel"
    case "$existing_rel" in
        assets/fonts/*)
            if [ -f "$old_abs" ] && ! font_is_builtin_file "$old_abs" &&
                ! font_list_references_path "$list" "$existing_rel"; then
                rm -f "$old_abs"
            fi
            ;;
    esac
fi

size="$(wc -c < "$dest" | tr -d ' ')"
ani_banner "android-native-imgui" "Add a font to assets/fonts"
ani_success "Font added: $dest_rel"
printf '  %sName%s     %s\n' "$C_DIM" "$C_RESET" "$dest_name"
printf '  %sFile%s     %s\n' "$C_DIM" "$C_RESET" "$dest_rel"
printf '  %sList%s     FontList.txt\n' "$C_DIM" "$C_RESET"
printf '  %sSize%s     %s bytes\n' "$C_DIM" "$C_RESET" "$size"
if [ "$size" -gt 33554432 ]; then
    ani_warn "Large font" "over 32 MiB: increase ANI_FONT_MAX_BYTES or it will not embed"
fi
ani_section "Use it"
printf '  Include "ani/font.h" (or "ani/ani.h") and call a literal name:\n'
printf '    ImFont *f = ani::font::get("%s");\n' "$dest_name"
printf '    ImGui::PushFont(f, 0.0f);\n'
printf '    ImGui::Text("...");\n'
printf '    ImGui::PopFont();\n'
printf '\n  %sCMake%s  Rebuild; literal get("%s") embeds only this font.\n' "$C_DIM" "$C_RESET" "$dest_name"
printf '  %sAIDE%s   Rebuild; AIDE does not embed fonts. It loads assets/fonts from the project root at runtime.\n' "$C_DIM" "$C_RESET"
printf '  %sRuntime%s get("%s") also resolves via FontList.txt and assets/fonts/.\n' "$C_DIM" "$C_RESET" "$dest_name"
printf '  %sAlias%s  get("name.ttf") and get("name") both resolve the same font.\n' "$C_DIM" "$C_RESET"
