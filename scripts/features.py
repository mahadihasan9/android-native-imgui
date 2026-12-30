#!/usr/bin/env python3
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from libraries import load_libraries

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')

BUILTIN_HEADERS = {
    "include/ani/log.h": "log",
    "include/ani/timer.h": "timer",
    "include/ani/config.h": "config",
    "src/ani/crypto.h": "config",
    "include/ani/http.h": "http",
    "include/ani/net.h": "http",
    "include/ani/memory.h": "memory",
    "include/ani/terminal.h": "terminal",
    "include/ani/images.h": "images",
    "include/ani/video.h": "video",
    "include/ani/audio.h": "audio",
    "include/ani/volume.h": "volume",
    "include/ani/font.h": "font",
}

BUILTIN_DEPENDENCIES = {
    "memory": ("kittymemoryex",),
    "font": ("harfbuzz", "bidi"),
}

COMPILED_KINDS = {"source-glob", "source-static", "prebuilt-archive"}


def resolve_include(root, current, name, include_paths):
    candidates = []
    if not Path(name).is_absolute():
        candidates.append(current.parent / name)
        for directory in include_paths:
            candidates.append(directory / name)
    for candidate in candidates:
        try:
            resolved = candidate.resolve()
        except OSError:
            continue
        if resolved.is_file():
            try:
                resolved.relative_to(root)
            except ValueError:
                return None
            return resolved
    return None


def scan_file(root, path, libraries, library_headers, include_paths, state):
    if path in state["visited"]:
        return
    state["visited"].add(path)

    try:
        text = path.read_text(errors="replace")
    except OSError:
        return

    for line in text.splitlines():
        match = INCLUDE_RE.match(line)
        if not match:
            continue
        name = match.group(1)
        resolved = resolve_include(root, path, name, include_paths)
        if resolved is None:
            continue

        rel = resolved.relative_to(root).as_posix()
        feature = BUILTIN_HEADERS.get(rel)
        if feature:
            state["builtins"].add(feature)

        header_lib = library_headers.get(rel)
        if header_lib:
            state["libraries"].add(header_lib)

        for lib in libraries:
            if lib.compile == "built-in":
                continue
            try:
                resolved.relative_to((root / lib.path).resolve())
            except ValueError:
                continue
            state["libraries"].add(lib.id)
            break

        if rel.startswith(("core/", "libs/", "build/")):
            continue
        scan_file(root, resolved, libraries, library_headers, include_paths, state)


def select_features(root, sources):
    libraries = load_libraries(root)
    include_paths = [
        root / "include",
        root / "include/ani",
        root / "src",
        root / "core/imgui",
        root / "core/imgui/backends",
        root / "core/native_surface",
    ]
    for lib in libraries:
        for inc in lib.includes:
            include_paths.append(root / inc)

    library_headers = {
        lib.header: lib.id for lib in libraries if lib.header
    }

    state = {
        "visited": set(),
        "builtins": set(),
        "libraries": set(),
    }
    for source in sources:
        scan_file(root, source.resolve(), libraries, library_headers,
                  include_paths, state)

    by_id = {lib.id: lib for lib in libraries}
    needs = set(state["builtins"]) | set(state["libraries"])
    changed = True
    while changed:
        changed = False
        for item in list(needs):
            deps = []
            lib = by_id.get(item)
            if lib is not None:
                deps.extend(dep.id for dep in lib.resolved_depends)
            deps.extend(BUILTIN_DEPENDENCIES.get(item, ()))
            for dep in deps:
                if dep not in needs:
                    needs.add(dep)
                    changed = True

    tokens = set(state["builtins"])
    for item in needs:
        lib = by_id.get(item)
        if lib is not None:
            tokens.add(lib.id)
    return sorted(tokens)


def main():
    if len(sys.argv) < 3:
        print("usage: features.py <root> <source> [source...]", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    sources = [Path(arg).resolve() for arg in sys.argv[2:]]
    tokens = select_features(root, sources)
    print(" ".join(tokens))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
