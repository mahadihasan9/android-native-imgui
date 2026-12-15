#!/bin/sh
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT/AIDE/jni/Android.mk"
APPLICATION="$ROOT/AIDE/jni/Application.mk"
OUTPUT="$ROOT/AIDE/jni/example"

rm -rf "$OUTPUT"
mkdir -p "$OUTPUT"

python3 - "$ROOT" "$SOURCE" "$APPLICATION" "$OUTPUT" <<'PY'
from pathlib import Path
import sys

root = Path(sys.argv[1])
source = Path(sys.argv[2]).read_text()
application = Path(sys.argv[3]).read_text()
output = Path(sys.argv[4])

source = source.replace(
    'PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)',
    'PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../../..)',
)
source = source.replace(
    'ifndef LOCAL_PATH\nLOCAL_PATH := $(call my-dir)\nendif\n\n',
    'LOCAL_PATH := $(call my-dir)\n\n',
)
source = source.replace(
    'ifndef ANI_PROJECT_DIR\nANI_PROJECT_DIR := .\nendif\n',
    'ANI_PROJECT_DIR := .\n',
)
source = source.replace(
    'ifndef ANI_PROJECT_DIR\nANI_PROJECT_DIR := $(LOCAL_PATH)\nendif\n',
    'ANI_PROJECT_DIR := .\n',
)

for main in sorted((root / 'examples').glob('*.cpp')):
    project = output / main.stem / 'jni'
    project.mkdir(parents=True)
    (project / 'main.cpp').write_text(main.read_text())
    (project / 'Application.mk').write_text(application)
    (project / 'Android.mk').write_text(source)
PY
