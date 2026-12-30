#!/bin/sh
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License
#
# POSIX shell fallback for scripts/features.py, used by AIDE/ndk-build when
# python3 is unavailable (for example inside AIDE on Android). It mirrors the
# include-graph scan and library metadata dependency resolution.

if [ "$#" -lt 2 ]; then
    echo "usage: features.sh <root> <source> [source...]" >&2
    exit 2
fi

ROOT=$(CDPATH= cd -- "$1" && pwd -P) || exit 2
shift

trim() {
    printf '%s' "$1" | sed 's/^[[:space:]]*//;s/[[:space:]]*$//'
}

LIB_RECORDS=""
include_paths="$ROOT/include $ROOT/include/ani $ROOT/src $ROOT/core/imgui $ROOT/core/imgui/backends $ROOT/core/native_surface"

for meta in "$ROOT"/libs/*/*.txt; do
    [ -f "$meta" ] || continue
    grep -q '^[[:space:]]*name[[:space:]]*=' "$meta" || continue
    folder=$(basename "$(dirname "$meta")")
    id=$(printf '%s' "$folder" | tr 'A-Z-' 'a-z_')
    lpath=$(sed -n 's/^[[:space:]]*path[[:space:]]*=[[:space:]]*//p' "$meta" | head -n 1)
    lpath=$(trim "$lpath")
    lpath=${lpath%/}
    linc=$(sed -n 's/^[[:space:]]*includes[[:space:]]*=[[:space:]]*//p' "$meta" | head -n 1)
    ldep=$(sed -n 's/^[[:space:]]*depends[[:space:]]*=[[:space:]]*//p' "$meta" | head -n 1)
    lheader=$(sed -n 's/^[[:space:]]*header[[:space:]]*=[[:space:]]*//p' "$meta" | head -n 1)
    lheader=$(trim "$lheader")
    LIB_RECORDS="${LIB_RECORDS}${id}|${lpath}|${linc}|${ldep}|${lheader}
"
    incs=$(printf '%s' "$linc" | tr ',' '\n')
    while IFS= read -r inc; do
        inc=$(trim "$inc")
        if [ -n "$inc" ]; then
            include_paths="$include_paths $ROOT/$inc"
        fi
    done <<EOF
$incs
EOF
done

BUILTINS=""
LIBS_FOUND=""
VISITED="|"

add_builtin() {
    case " $BUILTINS " in
        *" $1 "*) ;;
        *) BUILTINS="$BUILTINS $1" ;;
    esac
}

add_lib_found() {
    case " $LIBS_FOUND " in
        *" $1 "*) ;;
        *) LIBS_FOUND="$LIBS_FOUND $1" ;;
    esac
}

lib_for_path() {
    rel_path=$1
    while IFS='|' read -r id lpath linc ldep lheader; do
        [ -n "$id" ] || continue
        case "$rel_path" in
            "$lpath"/*)
                printf '%s\n' "$id"
                return 0
                ;;
        esac
    done <<EOF
$LIB_RECORDS
EOF
    return 1
}

lib_for_header() {
    rel_path=$1
    while IFS='|' read -r id lpath linc ldep lheader; do
        [ -n "$id" ] || continue
        if [ -n "$lheader" ] && [ "$lheader" = "$rel_path" ]; then
            printf '%s\n' "$id"
            return 0
        fi
    done <<EOF
$LIB_RECORDS
EOF
    return 1
}

lib_depends_for() {
    wanted=$1
    while IFS='|' read -r id lpath linc ldep lheader; do
        [ -n "$id" ] || continue
        if [ "$id" = "$wanted" ]; then
            printf '%s\n' "$ldep"
            return 0
        fi
    done <<EOF
$LIB_RECORDS
EOF
    return 1
}

resolve_include() {
    name=$1
    curdir=$2
    case "$name" in
        /*)
            set -- "$name"
            ;;
        *)
            set -- "$curdir/$name"
            for d in $include_paths; do
                set -- "$@" "$d/$name"
            done
            ;;
    esac
    for cand in "$@"; do
        [ -f "$cand" ] || continue
        dir=$(CDPATH= cd -- "$(dirname "$cand")" 2>/dev/null && pwd -P) || continue
        base=$(basename "$cand")
        abs="$dir/$base"
        case "$abs" in
            "$ROOT"/*)
                printf '%s\n' "${abs#"$ROOT"/}"
                return 0
                ;;
        esac
    done
    return 1
}

scan_file() {
    key=$1
    case "$key" in
        "$ROOT"/*)
            path=$key
            visit_key="R:${key#"$ROOT"/}"
            ;;
        /*)
            path=$key
            visit_key="A:$key"
            ;;
        *)
            path="$ROOT/$key"
            visit_key="R:$key"
            ;;
    esac
    case "$VISITED" in
        *"|$visit_key|"*) return 0 ;;
    esac
    VISITED="${VISITED}${visit_key}|"
    [ -f "$path" ] || return 0
    curdir=$(dirname "$path")
    includes=$(sed -n 's/^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]\([^>"]*\)[>"].*/\1/p' "$path")
    while IFS= read -r name; do
        [ -n "$name" ] || continue
        child=$(resolve_include "$name" "$curdir") || continue
        [ -n "$child" ] || continue

        case "$child" in
            include/ani/log.h) add_builtin log ;;
            include/ani/timer.h) add_builtin timer ;;
            include/ani/config.h|src/ani/crypto.h) add_builtin config ;;
            include/ani/http.h|include/ani/net.h) add_builtin http ;;
            include/ani/memory.h) add_builtin memory ;;
            include/ani/terminal.h) add_builtin terminal ;;
            include/ani/images.h) add_builtin images ;;
            include/ani/video.h) add_builtin video ;;
            include/ani/audio.h) add_builtin audio ;;
            include/ani/volume.h) add_builtin volume ;;
            include/ani/font.h) add_builtin font ;;
        esac

        lib=$(lib_for_path "$child" || true)
        if [ -n "$lib" ]; then
            add_lib_found "$lib"
        fi
        header_lib=$(lib_for_header "$child" || true)
        if [ -n "$header_lib" ]; then
            add_lib_found "$header_lib"
        fi

        case "$child" in
            core/*|libs/*|build/*) ;;
            *) scan_file "$child" ;;
        esac
    done <<EOF
$includes
EOF
}

for src in "$@"; do
    case "$src" in
        /*) src_abs=$src ;;
        *) src_abs=$PWD/$src ;;
    esac
    src_dir=$(CDPATH= cd -- "$(dirname "$src_abs")" 2>/dev/null && pwd -P) || continue
    src_abs="$src_dir/$(basename "$src_abs")"
    scan_file "$src_abs"
done

NEEDS="$BUILTINS $LIBS_FOUND"
changed=1
while [ "$changed" -eq 1 ]; do
    changed=0
    for item in $NEEDS; do
        deps=""
        dep_line=$(lib_depends_for "$item" || true)
        if [ -n "$dep_line" ]; then
            deps="$deps $(printf '%s' "$dep_line" | tr ',' ' ')"
        fi
        case "$item" in
            memory) deps="$deps kittymemoryex" ;;
            font) deps="$deps harfbuzz bidi" ;;
        esac
        for dep in $deps; do
            dep=$(trim "$dep" | tr 'A-Z' 'a-z')
            [ -n "$dep" ] || continue
            case " $NEEDS " in
                *" $dep "*) ;;
                *)
                    NEEDS="$NEEDS $dep"
                    changed=1
                    ;;
            esac
        done
    done
done

tokens=$(printf '%s\n' $NEEDS | sort -u | tr '\n' ' ')
printf '%s\n' "${tokens% }"
