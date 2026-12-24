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
FONT_USE_RE = re.compile(
    r'(?<![A-Za-z0-9_])(?:ani\s*::\s*)?font\s*::\s*(?:get|init)\b'
)

BUILTIN_HEADERS = {
    "include/ani/log.h": "log",
    "include/ani/config.h": "config",
    "src/ani/crypto.h": "config",
    "include/ani/http.h": "http",
    "include/ani/net.h": "http",
    "include/ani/memory.h": "memory",
    "include/ani/terminal.h": "terminal",
    "include/ani/images.h": "images",
    "include/ani/video.h": "video",
    "include/ani/audio.h": "audio",
}

BUILTIN_DEPENDENCIES = {
    "memory": ("kittymemoryex",),
    "font": ("harfbuzz", "bidi"),
}

COMPILED_KINDS = {"source-glob", "source-static", "prebuilt-archive"}


def strip_code(text):
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "/" and nxt == "/":
            i += 2
            while i < n and text[i] != "\n":
                i += 1
            continue
        if c == "/" and nxt == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            i += 2
            continue
        if c in ("\"", "'"):
            quote = c
            i += 1
            while i < n:
                ch = text[i]
                if ch == "\\" and i + 1 < n:
                    i += 2
                    continue
                i += 1
                if ch == quote:
                    break
            out.append(" ")
            continue
        out.append(c)
        i += 1
    return "".join(out)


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


def scan_file(root, path, libraries, include_paths, state):
    if path in state["visited"]:
        return
    state["visited"].add(path)

    try:
        text = path.read_text(errors="replace")
    except OSError:
        return

    if FONT_USE_RE.search(strip_code(text)):
        state["builtins"].add("font")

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
        scan_file(root, resolved, libraries, include_paths, state)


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

    state = {
        "visited": set(),
        "builtins": set(),
        "libraries": set(),
    }
    for source in sources:
        scan_file(root, source.resolve(), libraries, include_paths, state)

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
