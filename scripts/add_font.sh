#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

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

if ! python3 - "$SOURCE" <<'PY'
from pathlib import Path
import sys

data = Path(sys.argv[1]).read_bytes()[:4]
valid = {b"\x00\x01\x00\x00", b"true", b"typ1", b"OTTO", b"ttcf"}
raise SystemExit(0 if data in valid else 1)
PY
then
    ani_error "Invalid font header: $SOURCE (expected TTF, OTF or TTC)"
    exit 1
fi

if [ -n "$NAME_INPUT" ]; then
    dest_name="${NAME_INPUT,,}"
    for suffix in .ttf .otf .ttc; do
        if [[ "$dest_name" == *"$suffix" ]]; then
            dest_name="${dest_name%"$suffix"}"
        fi
    done
else
    stem="${base%.*}"
    dest_name="${stem,,}"
fi

if [[ ! "$dest_name" =~ ^[a-z0-9][a-z0-9_-]*$ ]]; then
    ani_error "Invalid font name: ${dest_name:-empty} (use letters, digits, '_' or '-')"
    exit 1
fi

if python3 - "$ROOT" "$dest_name" <<'PY'
from pathlib import Path
import sys

sys.path.insert(0, str(Path(sys.argv[1]) / "scripts"))
from font_map import ALIASES

raise SystemExit(0 if sys.argv[2] in ALIASES else 1)
PY
then
    ani_error "Reserved font name: $dest_name (built-in alias; choose another name)"
    exit 1
fi

font_dir="$ROOT/assets/fonts"
dest="$font_dir/$dest_name.$ext"
mkdir -p "$font_dir"

if [ -e "$dest" ]; then
    if [ "$FORCE" != "1" ] && [ "$FORCE" != "true" ]; then
        ani_error "Font already exists: assets/fonts/$dest_name.$ext (use FORCE=1 to replace)"
        exit 1
    fi
fi

source_real="$(cd "$(dirname "$SOURCE")" && pwd)/$(basename "$SOURCE")"
dest_real="$(cd "$(dirname "$dest")" && pwd)/$(basename "$dest")"
if [ "$source_real" != "$dest_real" ]; then
    cp -f "$SOURCE" "$dest"
fi

size="$(wc -c < "$dest" | tr -d ' ')"
ani_banner "android-native-imgui" "Add a font to assets/fonts"
ani_success "Font added: assets/fonts/$dest_name.$ext"
printf '  %sName%s     %s\n' "$C_DIM" "$C_RESET" "$dest_name"
printf '  %sFile%s     assets/fonts/%s.%s\n' "$C_DIM" "$C_RESET" "$dest_name" "$ext"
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
printf '  %sAIDE%s   Runtime file only; copy assets/fonts/ to the device search path or run from it.\n' "$C_DIM" "$C_RESET"
printf '  %sAlias%s  get("name.ttf") and get("name") both resolve the same font.\n' "$C_DIM" "$C_RESET"
