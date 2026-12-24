#!/usr/bin/env python3
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

import argparse
import sys
from pathlib import Path

from font_map import resolve


def quote_cpp(value):
    return value.replace("\\", "\\\\").replace('"', '\\"')


def quote_asm(value):
    return value.replace("\\", "/").replace('"', '\\"')


def write_if_changed(path, content):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file():
        try:
            if path.read_text() == content:
                return
        except OSError:
            pass
    path.write_text(content)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--asm-output")
    parser.add_argument("--max-bytes", type=int, default=33554432)
    parser.add_argument("names", nargs="*")
    args = parser.parse_args()

    root = Path(args.root).resolve()
    entries = []
    seen_names = set()
    blobs = {}
    blob_order = []
    warnings = []

    for raw_name in args.names:
        spec = resolve(root, raw_name)
        if spec is None:
            warnings.append(
                f"font not embedded (not found in assets/fonts): {raw_name}. "
                "Add it with: make font-add path/to/font.ttf"
            )
            continue
        if spec.name in seen_names:
            continue
        seen_names.add(spec.name)
        path = spec.path.resolve()
        if path not in blobs:
            size = path.stat().st_size
            if size > args.max_bytes:
                warnings.append(
                    f"skipping embedded font ({size} bytes > limit {args.max_bytes}): {spec.filename}"
                )
                continue
            index = len(blob_order)
            blob_order.append((index, path))
            blobs[path] = index
        entries.append((spec.name, spec.filename, blobs[path], spec.face, path.stat().st_size))

    for warning in warnings:
        print(warning, file=sys.stderr)

    if args.asm_output:
        asm_lines = ["/* generated font blobs */"]
        if blob_order:
            asm_lines.append(".section .rodata")
            for index, path in blob_order:
                asm_lines.append(".p2align 4")
                asm_lines.append(f".globl ani_font_blob_{index}")
                asm_lines.append(f"ani_font_blob_{index}:")
                asm_lines.append(f'.incbin "{quote_asm(str(path))}"')
            asm_lines.append(".text")
            asm_lines.append("")
        write_if_changed(Path(args.asm_output), "\n".join(asm_lines) + "\n")

    cpp_lines = [
        "/*",
        " * Copyright (c) 2026 Mahadi Bin Iqbal",
        " * islammdmahadi943@gmail.com",
        " * MIT License",
        " */",
        "",
        '#include "ani/internal.h"',
        "",
    ]
    if blob_order:
        cpp_lines.append('extern "C" {')
        for index, _ in blob_order:
            cpp_lines.append(f"extern const unsigned char ani_font_blob_{index}[];")
        cpp_lines.append("}")
        cpp_lines.append("")
    cpp_lines.append("namespace ani::embedded {")
    cpp_lines.append("")
    if entries:
        cpp_lines.append("static const Font s_fonts[] = {")
        for name, filename, blob, face, size in entries:
            cpp_lines.append(
                f'    {{"{quote_cpp(name)}", "{quote_cpp(filename)}", '
                f"ani_font_blob_{blob}, {size}, {face}}},"
            )
        cpp_lines.append("};")
    else:
        cpp_lines.append('static const Font s_fonts[] = {{"", "", nullptr, 0, 0}};')
    cpp_lines.append(f"static const size_t s_count = {len(entries)};")
    cpp_lines.append("")
    cpp_lines.append("const Font *fontList(size_t &count) {")
    cpp_lines.append("    count = s_count;")
    cpp_lines.append("    return s_fonts;")
    cpp_lines.append("}")
    cpp_lines.append("")
    cpp_lines.append("}")

    write_if_changed(Path(args.output), "\n".join(cpp_lines) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
