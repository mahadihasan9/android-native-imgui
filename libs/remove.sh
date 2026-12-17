#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

LIBS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$LIBS_DIR/.." && pwd)"

if [ "${1:-}" = "" ]; then
    printf 'usage: %s <library>|<library>/<library>.txt\n' "$0" >&2
    exit 1
fi

python3 "$ROOT/scripts/libraries.py" remove "$ROOT" "$1"
bash "$ROOT/scripts/sync_aide_examples.sh"
