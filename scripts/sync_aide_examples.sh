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

for example in "$ROOT"/examples/*.cpp; do
    name=$(basename "$example" .cpp)
    project="$OUTPUT/$name/jni"
    mkdir -p "$project"
    cp "$example" "$project/main.cpp"
    cp "$APPLICATION" "$project/Application.mk"
    sed \
        -e '/^ifndef ANI_PROJECT_DIR$/,/^endif$/d' \
        -e 's|PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)|PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../../..)\nANI_PROJECT_DIR := .|' \
        "$SOURCE" > "$project/Android.mk"
done
