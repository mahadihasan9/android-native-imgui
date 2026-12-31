#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

FORCE="${1:-0}"
targets=()

for rel in examples example-mode-menu game_example AIDE/jni/example; do
    if [ -e "$ROOT/$rel" ]; then
        targets+=("$rel")
    fi
done

for dir in "$ROOT"/AIDE/jni/*/; do
    [ -d "$dir" ] || continue
    rel="AIDE/jni/$(basename "$dir")"
    if [ "$rel" = "AIDE/jni/example" ]; then
        continue
    fi
    targets+=("$rel")
done

ani_banner "android-native-imgui" "Keep only workspace projects"

if [ "${#targets[@]}" -eq 0 ]; then
    ani_success "Already workspace-only; no example folders found"
    exit 0
fi

ani_section "Will remove"
for rel in "${targets[@]}"; do
    printf '  %s- %s%s\n' "$C_RED" "$rel" "$C_RESET"
done
ani_kv "Keep" "workspace/ · src/ · include/ · core/ · libs/ · scripts/ · canonical AIDE/jni project"

if [ "$FORCE" != "1" ]; then
    if [ ! -t 0 ]; then
        ani_error "Confirmation required. Re-run with: make workspace-only FORCE=1"
        exit 1
    fi
    printf '\n  %sType yes to delete these folders:%s ' "$C_BOLD" "$C_RESET"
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

for rel in "${targets[@]}"; do
    rm -rf "$ROOT/$rel"
done

ani_success "Examples removed; only workspace projects remain"
printf '  %sWorkspace files:%s\n' "$C_DIM" "$C_RESET"
for file in "$ROOT"/workspace/*.cpp; do
    [ -f "$file" ] || continue
    printf '  - workspace/%s\n' "$(basename "$file")"
done
printf '  %sNext:%s make main\n' "$C_DIM" "$C_RESET"
