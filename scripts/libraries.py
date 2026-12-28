#!/usr/bin/env python3
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

import os
import re
import shutil
import sys
from pathlib import Path

LICENSE = (
    "# Copyright (c) 2026 Mahadi Bin Iqbal\n"
    "# islammdmahadi943@gmail.com\n"
    "# MIT License\n\n"
)

VALID_COMPILE = {
    "source-glob",
    "source-static",
    "header-only",
    "built-in",
    "prebuilt-archive",
}

VALID_KEYS = {
    "name",
    "compile",
    "kind",
    "path",
    "sources",
    "includes",
    "depends",
    "artifact",
    "header",
    "notes",
}

ABIS = ("arm64-v8a", "armeabi-v7a", "x86", "x86_64")


class Library:
    def __init__(self, root, meta_path, values):
        self.root = root
        self.meta_path = meta_path
        self.values = values
        self.name = values["name"]
        self.path = values["path"].strip("/")
        self.folder = meta_path.parent.name
        self.id = re.sub(r"[^A-Za-z0-9_]", "_", self.folder).lower()
        self.compile = values.get("compile", "")
        if self.compile not in VALID_COMPILE:
            raise ValueError(f"{meta_path}: unsupported compile={self.compile!r}")
        if not (root / self.path).is_dir():
            raise ValueError(f"{meta_path}: path directory missing: {self.path}")

        self.sources = split_values(values.get("sources", ""))
        self.includes = split_values(values.get("includes", ""))
        self.depends = split_values(values.get("depends", ""))
        self.artifact = values.get("artifact", "").strip()
        self.header = values.get("header", "").strip()

        for inc in self.includes:
            if not (root / inc).is_dir():
                raise ValueError(f"{meta_path}: include directory missing: {inc}")

        if self.header and not (root / self.header).is_file():
            raise ValueError(f"{meta_path}: header file missing: {self.header}")

        if self.compile in {"source-glob", "source-static"}:
            if not self.sources:
                raise ValueError(f"{meta_path}: compile={self.compile} needs sources=")
            for pattern in self.sources:
                matches = list((root / self.path).glob(pattern))
                if not matches:
                    raise ValueError(
                        f"{meta_path}: source pattern matches nothing: {pattern}"
                    )
                for match in matches:
                    if not match.is_file():
                        raise ValueError(f"{meta_path}: source is not a file: {match}")

        if self.compile == "prebuilt-archive":
            if not self.artifact:
                raise ValueError(f"{meta_path}: prebuilt-archive needs artifact=")
            missing = []
            for abi in ABIS:
                artifact = self.artifact.replace("<abi>", abi)
                if not (root / self.path / artifact).is_file():
                    missing.append(f"{self.path}/{artifact}")
            if missing:
                raise ValueError(
                    f"{meta_path}: prebuilt artifact missing: {', '.join(missing)}"
                )


def split_values(value):
    return [item.strip() for item in value.split(",") if item.strip()]


def metadata_files(root):
    found = []
    for meta in sorted((root / "libs").glob("*/*.txt")):
        if not meta.is_file():
            continue
        if any(
            line.strip().startswith("name=")
            for line in meta.read_text(errors="replace").splitlines()
        ):
            found.append(meta)
    return found


def load_libraries(root):
    libraries = []
    seen = set()
    for meta in metadata_files(root):
        values = {}
        for raw in meta.read_text().splitlines():
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            if "=" not in line:
                raise ValueError(f"{meta}: invalid metadata line: {raw}")
            key, value = line.split("=", 1)
            key = key.strip()
            if key not in VALID_KEYS:
                raise ValueError(f"{meta}: unsupported metadata key: {key}")
            values[key] = value.strip()
        if "name" not in values:
            continue
        lib = Library(root, meta, values)
        if lib.id in seen:
            raise ValueError(f"{meta}: duplicate library id {lib.id}")
        seen.add(lib.id)
        libraries.append(lib)

    alias_map = {}
    for lib in libraries:
        aliases = {
            lib.id,
            lib.folder.lower(),
            lib.meta_path.stem.lower(),
            re.sub(r"[^A-Za-z0-9_]", "_", lib.meta_path.stem).lower(),
            re.sub(r"[^A-Za-z0-9_]", "_", lib.name).lower(),
            lib.name.lower(),
        }
        for alias in aliases:
            if alias:
                alias_map[alias] = lib

    for lib in libraries:
        resolved = []
        for dep in lib.depends:
            key = dep.lower()
            target = alias_map.get(key) or alias_map.get(
                re.sub(r"[^A-Za-z0-9_]", "_", key)
            )
            if target is None:
                raise ValueError(f"{lib.meta_path}: unknown depends={dep}")
            resolved.append(target)
        lib.resolved_depends = resolved

    ordered = []
    state = {}

    def visit(lib):
        status = state.get(lib.id)
        if status == "done":
            return
        if status == "visiting":
            raise ValueError(f"{lib.meta_path}: dependency cycle")
        state[lib.id] = "visiting"
        ordered.append(lib)
        for dep in lib.resolved_depends:
            visit(dep)
        state[lib.id] = "done"

    for lib in libraries:
        visit(lib)
    return ordered


def cmake_source_lines(root, lib, var):
    lines = [f"set({var} \"\")"]
    for index, pattern in enumerate(lib.sources):
        rel = f"{lib.path}/{pattern}"
        if any(ch in pattern for ch in "*?["):
            part = f"ANI_LIB_{lib.id.upper()}_PART_{index}"
            lines.append(
                f'file(GLOB {part} CONFIGURE_DEPENDS "${{ANI_ROOT}}/{rel}")'
            )
            lines.append(f"list(APPEND {var} ${{{part}}})")
        else:
            lines.append(f'list(APPEND {var} "${{ANI_ROOT}}/{rel}")')
    return lines


def generate_cmake(root, libraries):
    lines = [LICENSE.rstrip("\n"), ""]
    for lib in libraries:
        up = lib.id.upper()
        target = f"ani_lib_{lib.id}"
        lines.append(f'set(ANI_LIB_{up}_KIND "{lib.compile}")')
        lines.append(f'set(ANI_LIB_{up}_INCLUDES "")')
        for inc in lib.includes:
            lines.append(
                f'list(APPEND ANI_LIB_{up}_INCLUDES "${{ANI_ROOT}}/{inc}")'
            )
        if lib.compile in {"source-glob", "source-static"}:
            var = f"ANI_LIB_{up}_SOURCES"
            lines.extend(cmake_source_lines(root, lib, var))
            if lib.compile == "source-static":
                lines.append(
                    f"add_library({target} STATIC EXCLUDE_FROM_ALL ${{{var}}})"
                )
                for inc in lib.includes:
                    lines.append(
                        f'target_include_directories({target} PUBLIC "${{ANI_ROOT}}/{inc}")'
                    )
                lines.append(f"target_compile_options({target} PRIVATE -O2 -w)")
                lines.append(f'set(ANI_LIB_{up}_TARGET "{target}")')
        elif lib.compile == "prebuilt-archive":
            artifact = lib.artifact.replace("<abi>", "${ANDROID_ABI}")
            archive_var = f"ANI_LIB_{up}_ARCHIVE"
            lines.append(
                f'set({archive_var} "${{ANI_ROOT}}/{lib.path}/{artifact}")'
            )
            lines.append(f'if(NOT EXISTS "${{{archive_var}}}")')
            lines.append(
                f'    message(FATAL_ERROR "Missing prebuilt library: ${{{archive_var}}}")'
            )
            lines.append("endif()")
            lines.append(f"add_library({target} STATIC IMPORTED GLOBAL)")
            lines.append(f"set_target_properties({target} PROPERTIES")
            lines.append(f'    IMPORTED_LOCATION "${{{archive_var}}}"')
            if lib.includes:
                incs = ";".join(f"${{ANI_ROOT}}/{inc}" for inc in lib.includes)
                lines.append(f'    INTERFACE_INCLUDE_DIRECTORIES "{incs}"')
            lines.append(")")
            lines.append(f'set(ANI_LIB_{up}_TARGET "{target}")')
        lines.append("")
    return "\n".join(lines)


def mk_source_entries(root, lib, pattern):
    rel = f"{lib.path}/{pattern}"
    if any(ch in pattern for ch in "*?["):
        return f"$(wildcard $(PROJECT_ROOT)/{rel})"
    return f"$(PROJECT_ROOT)/{rel}"


def generate_mk(root, libraries):
    lines = [LICENSE.rstrip("\n"), ""]
    lines.append("ANI_LIBRARY_IDS :=")
    for lib in libraries:
        lines.append(f"ANI_LIBRARY_IDS += {lib.id}")
    lines.append("")
    for lib in libraries:
        lines.append(f"ANI_LIB_{lib.id}_KIND := {lib.compile}")
        lines.append(f"ANI_LIB_{lib.id}_SOURCES :=")
        lines.append(f"ANI_LIB_{lib.id}_INCLUDES :=")
        lines.append(f"ANI_LIB_{lib.id}_LDLIBS :=")
        if lib.compile in {"source-glob", "source-static"}:
            for pattern in lib.sources:
                lines.append(
                    f"ANI_LIB_{lib.id}_SOURCES += {mk_source_entries(root, lib, pattern)}"
                )
        if lib.compile == "prebuilt-archive":
            artifact = lib.artifact.replace("<abi>", "$(TARGET_ARCH_ABI)")
            lines.append(
                f"ANI_LIB_{lib.id}_LDLIBS += $(PROJECT_ROOT)/{lib.path}/{artifact}"
            )
        for inc in lib.includes:
            lines.append(
                f"ANI_LIB_{lib.id}_INCLUDES += $(PROJECT_ROOT)/{inc}"
            )
        lines.append("")
    return "\n".join(lines)


def write_generated(root):
    libraries = load_libraries(root)
    (root / "libs/libraries.cmake").write_text(generate_cmake(root, libraries))
    (root / "libs/libraries.mk").write_text(generate_mk(root, libraries))
    return libraries


def resolve_install_meta(root, arg):
    candidates = []
    raw = Path(arg)
    if raw.is_absolute():
        candidates.append(raw)
    else:
        candidates.append(Path.cwd() / raw)
        candidates.append(root / "libs" / raw)
        candidates.append(root / raw)
    for candidate in candidates:
        if candidate.is_file():
            resolved = candidate.resolve()
            libs_dir = (root / "libs").resolve()
            try:
                resolved.relative_to(libs_dir)
            except ValueError as exc:
                raise ValueError(
                    f"metadata must be inside libs/: {candidate}"
                ) from exc
            return resolved
    raise ValueError(f"metadata file not found: {arg}")


def library_name_for(root, meta_path):
    for meta in metadata_files(root):
        if meta.resolve() == meta_path:
            values = {}
            for raw in meta.read_text().splitlines():
                line = raw.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                key, value = line.split("=", 1)
                values[key.strip()] = value.strip()
            if values.get("name"):
                return values["name"]
    return meta_path.stem


def find_missing_references(root, text):
    text = text.replace("${ANDROID_ABI}", "arm64-v8a").replace(
        "$(TARGET_ARCH_ABI)", "arm64-v8a"
    )
    refs = set()
    for pattern in (r"\$\{ANI_ROOT\}/([^\"\s;)]+)", r"\$\(PROJECT_ROOT\)/([^)\s\\]+)"):
        for match in re.finditer(pattern, text):
            refs.add(match.group(1).rstrip("/"))
    missing = set()
    for rel in refs:
        if any(ch in rel for ch in "*?[$"):
            continue
        if (root / rel).exists():
            continue
        parts = Path(rel).parts
        if len(parts) >= 2:
            missing.add(f"{parts[0]}/{parts[1]}")
        else:
            missing.add(rel)
    return missing


def verify_libraries(root):
    problems = []
    libraries = None
    try:
        libraries = load_libraries(root)
    except Exception as exc:
        problems.append(str(exc))

    known = {meta.parent.name for meta in metadata_files(root)}
    libs_dir = root / "libs"
    if libs_dir.is_dir():
        for entry in sorted(libs_dir.iterdir()):
            if entry.is_dir() and entry.name not in known:
                problems.append(
                    f"library folder without metadata: libs/{entry.name} "
                    f"(restore metadata or remove it with: cd libs && ./remove.sh {entry.name})"
                )

    if libraries is None:
        return problems

    expected = {
        "libs/libraries.cmake": generate_cmake(root, libraries),
        "libs/libraries.mk": generate_mk(root, libraries),
    }
    stale = []
    missing_refs = set()
    for rel, content in expected.items():
        path = root / rel
        if not path.is_file():
            stale.append(rel)
            continue
        actual = path.read_text()
        missing_refs.update(find_missing_references(root, actual))
        if actual != content:
            stale.append(rel)

    for rel in sorted(missing_refs):
        problems.append(f"library still wired but missing from disk: {rel}")
        if rel.startswith("libs/"):
            name = rel.split("/")[-1]
            problems.append(
                f"regenerate wiring with: python3 scripts/libraries.py generate . "
                f"(next time use: cd libs && ./remove.sh {name})"
            )

    if stale and not missing_refs:
        problems.append(f"generated wiring is out of date: {', '.join(stale)}")
        problems.append(
            "regenerate with: cd libs && ./install.sh <lib>/<lib>.txt "
            "(or: python3 scripts/libraries.py generate .)"
        )
    elif stale:
        problems.append(f"generated wiring is out of date: {', '.join(stale)}")
    return problems


def cmd_verify(root):
    problems = verify_libraries(root)
    if not problems:
        return 0
    for problem in problems:
        print(problem, file=sys.stderr)
    return 1


def cmd_install(root, arg):
    meta = resolve_install_meta(root, arg)
    libraries = write_generated(root)
    name = library_name_for(root, meta)
    relative = meta.relative_to(root.resolve())
    print(f"Installed {name} ({relative})")
    if not any(lib.meta_path.resolve() == meta for lib in libraries):
        raise ValueError(f"metadata was not loaded: {meta}")


def resolve_remove_dir(root, arg):
    libs_dir = (root / "libs").resolve()
    raw = Path(arg)
    candidates = []
    if raw.is_absolute():
        candidates.append(raw)
    else:
        candidates.append(Path.cwd() / raw)
        candidates.append(libs_dir / raw)
        candidates.append(root.resolve() / raw)

    for candidate in candidates:
        resolved = candidate.resolve()
        if candidate.exists():
            target = resolved if resolved.is_dir() else resolved.parent
            if target != libs_dir:
                try:
                    target.relative_to(libs_dir)
                except ValueError:
                    continue
                return target

    libraries = load_libraries(root)
    key = arg.strip("/").split("/")[-1].lower()
    if key.endswith(".txt"):
        key = key[:-4]
    matches = []
    for lib in libraries:
        aliases = {
            lib.id,
            lib.folder.lower(),
            lib.meta_path.stem.lower(),
            lib.name.lower(),
            re.sub(r"[^A-Za-z0-9_]", "_", lib.name).lower(),
        }
        if key in aliases:
            matches.append(lib)
    if len(matches) == 1:
        return matches[0].meta_path.parent.resolve()
    if len(matches) > 1:
        raise ValueError(f"ambiguous library: {arg}")
    raise ValueError(f"library not found: {arg}")


def cmd_remove(root, arg):
    target = resolve_remove_dir(root, arg)
    libs_dir = (root / "libs").resolve()
    if target == libs_dir or libs_dir not in target.parents:
        raise ValueError(f"refusing to remove outside libs/: {target}")
    metadata = []
    headers = []
    for meta in metadata_files(root):
        try:
            rel = meta.resolve().relative_to(libs_dir)
        except ValueError:
            continue
        if len(rel.parts) >= 2 and rel.parts[0] == target.name:
            values = {}
            for raw in meta.read_text().splitlines():
                line = raw.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                key, value = line.split("=", 1)
                values[key.strip()] = value.strip()
            if values.get("name"):
                metadata.append((meta, values["name"]))
            if values.get("header"):
                headers.append((root / values["header"]).resolve())
    if not metadata:
        raise ValueError(f"no library metadata found in: {target}")
    name = metadata[0][1]
    libraries = load_libraries(root)
    removing_ids = {
        lib.id
        for lib in libraries
        if lib.meta_path.parent.resolve() == target
    }
    if not removing_ids:
        raise ValueError(f"no library metadata found in: {target}")
    blockers = [
        lib.name
        for lib in libraries
        if lib.id not in removing_ids
        and any(dep.id in removing_ids for dep in lib.resolved_depends)
    ]
    if blockers:
        raise ValueError(
            f"cannot remove {name}: required by {', '.join(sorted(blockers))}"
        )
    relative = target.relative_to(root.resolve())
    shutil.rmtree(target)
    root_resolved = root.resolve()
    for header in headers:
        if header.is_file() and root_resolved in header.parents:
            header.unlink()
    write_generated(root)
    print(f"Removed {name} ({relative})")


def main():
    if len(sys.argv) < 3:
        print("usage: libraries.py <generate|install|remove> <root> [arg]", file=sys.stderr)
        return 2
    command = sys.argv[1]
    root = Path(sys.argv[2]).resolve()
    if command == "generate":
        libraries = write_generated(root)
        print(f"Generated build wiring for {len(libraries)} libraries")
        return 0
    if command == "verify":
        return cmd_verify(root)
    if len(sys.argv) < 4:
        print(f"usage: libraries.py {command} <root> <arg>", file=sys.stderr)
        return 2
    arg = sys.argv[3]
    try:
        if command == "install":
            cmd_install(root, arg)
            return 0
        if command == "remove":
            cmd_remove(root, arg)
            return 0
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    print(f"unknown command: {command}", file=sys.stderr)
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
