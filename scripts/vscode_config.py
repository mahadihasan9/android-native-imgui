#!/usr/bin/env python3
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from libraries import load_libraries

ABIS = {
    "arm64-v8a": ("aarch64-linux-android", "aarch64-linux-android", "linux-clang-arm64"),
    "armeabi-v7a": ("armv7a-linux-androideabi", "arm-linux-androideabi", "linux-clang-arm"),
    "x86": ("i686-linux-android", "i686-linux-android", "linux-clang-x86"),
    "x86_64": ("x86_64-linux-android", "x86_64-linux-android", "linux-clang-x64"),
}

DEFINES = [
    "IMGUI_IMPL_OPENGL_ES3",
    "IMGUI_DEFINE_MATH_OPERATORS",
    "GLM_FORCE_CTOR_INIT",
    "ANI_FEATURE_AUDIO",
    "ANI_FEATURE_FONT",
    "ANI_FEATURE_IMAGES",
    "ANI_FEATURE_NOTIFY",
    "ANI_FEATURE_SEARCH",
    "ANI_FEATURE_TIMER",
    "ANI_FEATURE_TOGGLE",
    "ANI_FEATURE_VIDEO",
    "ANI_FEATURE_WHEELS",
    "ANI_HAS_EMBEDDED_AUDIO",
    "ANI_HAS_EMBEDDED_CERTS",
    "ANI_HAS_EMBEDDED_FONTS",
    "ANI_HAS_EMBEDDED_IMAGES",
    "ANI_HAS_EMBEDDED_VIDEOS",
]


def host_prebuilt(ndk):
    root = ndk / "toolchains" / "llvm" / "prebuilt"
    if not root.is_dir():
        raise ValueError(f"NDK prebuilt toolchain missing: {root}")
    if sys.platform.startswith("linux"):
        preferred = ["linux-x86_64", "linux-arm64"]
    elif sys.platform == "darwin":
        preferred = ["darwin-arm64", "darwin-x86_64"]
    else:
        preferred = ["windows-x86_64"]
    for name in preferred:
        candidate = root / name
        if candidate.is_dir():
            return candidate
    directories = sorted(item for item in root.iterdir() if item.is_dir())
    if not directories:
        raise ValueError(f"NDK prebuilt toolchain missing: {root}")
    return directories[0]


def find_compiler(bin_dir, prefix):
    suffixes = ["", ".cmd", ".exe"]
    for suffix in suffixes:
        candidate = bin_dir / f"{prefix}21-clang++{suffix}"
        if candidate.is_file():
            return candidate
    fallback = bin_dir / ("clang++.exe" if sys.platform == "win32" else "clang++")
    if fallback.is_file():
        return fallback
    raise ValueError(f"NDK clang++ not found in {bin_dir}")


def build_config(root, ndk, abi):
    if abi not in ABIS:
        raise ValueError(f"unsupported ABI: {abi}")
    bin_prefix, include_triple, intellisense_mode = ABIS[abi]
    prebuilt = host_prebuilt(ndk)
    compiler = find_compiler(prebuilt / "bin", bin_prefix)

    sysroot_include = prebuilt / "sysroot" / "usr" / "include"
    if not sysroot_include.is_dir():
        raise ValueError(f"NDK sysroot include missing: {sysroot_include}")

    include_paths = [
        "${workspaceFolder}/include",
        "${workspaceFolder}/include/ani",
        "${workspaceFolder}/src",
        "${workspaceFolder}/core/imgui",
        "${workspaceFolder}/core/imgui/backends",
        "${workspaceFolder}/core/native_surface",
    ]
    seen = set(include_paths)
    for lib in load_libraries(root):
        for include in lib.includes:
            entry = "${workspaceFolder}/" + include.strip("/")
            if entry not in seen:
                include_paths.append(entry)
                seen.add(entry)

    ndk_paths = [
        sysroot_include,
        sysroot_include / "c++" / "v1",
        sysroot_include / include_triple,
    ]
    clang_dirs = sorted((prebuilt / "lib" / "clang").glob("*/include"))
    if clang_dirs:
        ndk_paths.append(clang_dirs[-1])
    for path in ndk_paths:
        entry = path.as_posix()
        if entry not in seen:
            include_paths.append(entry)
            seen.add(entry)

    defines = [f'ANI_PROJECT_ROOT_PATH="{root.as_posix()}"'] + DEFINES
    return {
        "configurations": [
            {
                "name": f"Android NDK ({abi})",
                "includePath": include_paths,
                "defines": defines,
                "compilerPath": compiler.as_posix(),
                "cStandard": "c11",
                "cppStandard": "c++20",
                "intelliSenseMode": intellisense_mode,
                "browse": {
                    "path": include_paths,
                    "limitSymbolsToIncludedHeaders": True,
                },
            }
        ],
        "version": 4,
    }


def main():
    if len(sys.argv) < 3:
        print("usage: vscode_config.py <root> <ndk> [abi]", file=sys.stderr)
        return 2
    root = Path(sys.argv[1]).resolve()
    ndk = Path(sys.argv[2]).resolve()
    abi = sys.argv[3] if len(sys.argv) > 3 else "arm64-v8a"
    try:
        config = build_config(root, ndk, abi)
    except Exception as exc:
        print(str(exc), file=sys.stderr)
        return 1
    target = root / ".vscode" / "c_cpp_properties.json"
    try:
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(json.dumps(config, indent=4) + "\n")
    except OSError as exc:
        print(str(exc), file=sys.stderr)
        return 1
    print(f"{target.relative_to(root).as_posix()} ({abi})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
