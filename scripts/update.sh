#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

meta_value() {
    local file="$1"
    local key="$2"
    grep -m1 "^${key}=" "$file" 2>/dev/null | cut -d= -f2- || true
}

log() {
    printf '%s\n' "$*"
}

update_files() {
    local path="$1"
    local repo="$2"
    local branch="$3"
    local files="$4"
    local tmp
    tmp="$(mktemp -d)"

    log "  cloning $repo"
    git clone --depth 1 --branch "$branch" "$repo" "$tmp/src" >/dev/null 2>&1

    IFS=',' read -ra list <<< "$files"
    for item in "${list[@]}"; do
        local source="$tmp/src/$item"
        local target="$path/$(basename "$item")"
        if [ ! -f "$source" ]; then
            source="$(find "$tmp/src" -type f -name "$(basename "$item")" | head -n1)"
        fi
        if [ -n "$source" ] && [ -f "$source" ]; then
            mkdir -p "$(dirname "$target")"
            cp "$source" "$target"
            log "  updated $(basename "$target")"
        fi
    done

    log "  commit: $(git -C "$tmp/src" rev-parse HEAD)"
    rm -rf "$tmp"
}

update_full() {
    local path="$1"
    local repo="$2"
    local branch="$3"
    local tmp
    tmp="$(mktemp -d)"

    mkdir -p "$tmp/meta"
    if compgen -G "$path/*.txt" > /dev/null; then
        cp "$path"/*.txt "$tmp/meta/"
    fi

    log "  cloning $repo"
    git clone --depth 1 --branch "$branch" "$repo" "$tmp/src" >/dev/null 2>&1

    rm -rf "$path"
    mkdir -p "$(dirname "$path")"
    cp -R "$tmp/src" "$path"
    rm -rf "$path/.git"
    if compgen -G "$tmp/meta/*.txt" > /dev/null; then
        cp "$tmp/meta"/*.txt "$path/"
    fi

    log "  commit: $(git -C "$tmp/src" rev-parse HEAD)"
    rm -rf "$tmp"
}

update_metadata() {
    local file="$1"
    local name path repo branch update compile files
    name="$(meta_value "$file" name)"
    path="$(meta_value "$file" path)"
    repo="$(meta_value "$file" repo)"
    branch="$(meta_value "$file" branch)"
    update="$(meta_value "$file" update)"
    compile="$(meta_value "$file" compile)"
    files="$(meta_value "$file" files)"

    if [ -z "$path" ]; then
        return
    fi
    if [ "$update" != "true" ]; then
        log "- $name: pinned, skipped"
        return
    fi
    if [ -z "$repo" ]; then
        log "- $name: no repository, skipped"
        return
    fi
    if [ -z "$branch" ]; then
        branch="master"
    fi

    log "- $name ($compile)"
    local full="$ROOT/$path"
    if [ -d "$full/.git" ]; then
        log "  fetching $branch"
        git -C "$full" fetch --depth 1 origin "$branch"
        git -C "$full" reset --hard FETCH_HEAD
        git -C "$full" clean -fd
        log "  commit: $(git -C "$full" rev-parse HEAD)"
    elif [ -n "$files" ]; then
        update_files "$full" "$repo" "$branch" "$files"
    else
        update_full "$full" "$repo" "$branch"
    fi
}

log "Updating libraries"
for file in "$ROOT"/third_party/*/*.txt "$ROOT"/libs/*/*.txt; do
    [ -f "$file" ] || continue
    grep -q '^name=' "$file" || continue
    update_metadata "$file"
done

log "Done"
