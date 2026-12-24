#!/usr/bin/env python3
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

import re
import sys
from pathlib import Path

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
FONT_GET_RE = re.compile(r'(?<![A-Za-z0-9_])(?:ani::)?font::get\s*\(\s*"([^"\n]+)"\s*\)')


def strip_comments(text):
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
        if c == '"':
            out.append(c)
            i += 1
            while i < n:
                ch = text[i]
                out.append(ch)
                if ch == "\\" and i + 1 < n:
                    out.append(text[i + 1])
                    i += 2
                    continue
                i += 1
                if ch == '"':
                    break
            continue
        if c == "'":
            out.append(c)
            i += 1
            while i < n:
                ch = text[i]
                out.append(ch)
                if ch == "\\" and i + 1 < n:
                    out.append(text[i + 1])
                    i += 2
                    continue
                i += 1
                if ch == "'":
                    break
            continue
        out.append(c)
        i += 1
    return "".join(out)


def resolve_include(root, current, name, include_paths):
    if Path(name).is_absolute():
        return None
    candidates = [current.parent / name]
    candidates.extend(directory / name for directory in include_paths)
    for candidate in candidates:
        try:
            resolved = candidate.resolve()
            resolved.relative_to(root)
        except (OSError, ValueError):
            continue
        if resolved.is_file():
            return resolved
    return None


def scan_file(root, path, include_paths, visited, names):
    if path in visited:
        return
    visited.add(path)
    try:
        text = strip_comments(path.read_text(errors="replace"))
    except OSError:
        return
    for match in FONT_GET_RE.finditer(text):
        value = match.group(1).strip().lower()
        if value:
            names.append(value)
    for line in text.splitlines():
        match = INCLUDE_RE.match(line)
        if not match:
            continue
        resolved = resolve_include(root, path, match.group(1), include_paths)
        if resolved is None:
            continue
        rel = resolved.relative_to(root).as_posix()
        if rel.startswith(("core/", "libs/", "build/", "assets/")):
            continue
        scan_file(root, resolved, include_paths, visited, names)


def main():
    if len(sys.argv) < 3:
        print("usage: select_fonts.py <root> <source> [source...]", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    include_paths = [
        root / "include",
        root / "include/ani",
        root / "src",
        root / "workspace",
        root / "examples",
    ]
    names = []
    visited = set()
    for arg in sys.argv[2:]:
        source = Path(arg).resolve()
        if source.is_file():
            scan_file(root, source, include_paths, visited, names)
    selected = []
    seen = set()
    for name in names:
        if name not in seen:
            seen.add(name)
            selected.append(name)
    print(" ".join(selected))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
