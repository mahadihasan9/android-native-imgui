<div align="center">

<img src="docs/preview-main.png" width="260" alt="android-native-imgui main workspace">

# android-native-imgui

**A standalone Dear ImGui overlay for rooted Android.**

Write your menu in `workspace/`, run `make`, push one binary to your device, and launch it as root.
No Android Studio project. No Gradle. No app package.

<br>

<a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-22c55e?style=for-the-badge" alt="License: MIT"></a>
<a href="#requirements"><img src="https://img.shields.io/badge/Platform-Android%20%7C%20arm64--v8a-3ddc84?style=for-the-badge" alt="Platform: Android arm64-v8a"></a>
<a href="#requirements"><img src="https://img.shields.io/badge/NDK-r25%2B-3ddc84?style=for-the-badge" alt="Android NDK r25+"></a>
<a href="#requirements"><img src="https://img.shields.io/badge/C%2B%2B-17%20%7C%2020-00599c?style=for-the-badge" alt="C++17 and C++20"></a>
<a href="https://github.com/ocornut/imgui"><img src="https://img.shields.io/badge/Dear%20ImGui-1.93-f7a41d?style=for-the-badge" alt="Dear ImGui 1.93"></a>
<a href="#http-and-https"><img src="https://img.shields.io/badge/HTTPS-TLS%201.2-2ea44f?style=for-the-badge" alt="HTTPS TLS 1.2"></a>

<br>

[**Quick start**](#quick-start) · [**Features**](#what-is-included) · [**Screenshots**](#screenshots) · [**Beginner guide**](docs.md) · [**AIDE**](#aide) · [**Developer notes**](note.md)

</div>

> [!TIP]
> **New here?** Read **[docs.md](docs.md)** first. It is a beginner-friendly guide
> written from zero: the `ImGui::` namespace, every built-in function with its
> arguments and return values, building a window, adding an example and adding a
> new library. For AIDE Plus / ndk-build details see
> **[AIDE/README.md](AIDE/README.md)**, and for internals and maintainer recipes
> see **[note.md](note.md)**.

---

## Table of contents

| Get started | Reference | Build & integrate |
| --- | --- | --- |
| [Why this project](#why-this-project)<br>[What is included](#what-is-included)<br>[Requirements](#requirements)<br>[Quick start](#quick-start)<br>[Android version support](#android-version-support) | [Screenshots](#screenshots)<br>[Built-in functions](#built-in-functions)<br>[HTTP and HTTPS](#http-and-https)<br>[Images and video](#images-and-video)<br>[Fonts and languages](#fonts-and-languages)<br>[Terminal input, output and logs](#terminal-input-output-and-logs) | [Build commands](#build-commands)<br>[Output layout](#output-layout)<br>[Run on the device](#run-on-the-device)<br>[Workspaces and examples](#workspaces-and-examples)<br>[Libraries](#libraries)<br>[AIDE](#aide)<br>[GitHub Actions](#github-actions)<br>[Support and help](#support-and-help)<br>[Notes and limits](#notes-and-limits)<br>[License](#license) |

---

## Why this project

Most Android mod menus need an app, a Java layer, a packaging step and a device
install. This project takes the direct route: your entire UI is one C++ function,
`ui_main()`, compiled into one executable you can push anywhere and run with `su`.

```cpp
#include "ani/ui.h"

void ui_main() {
    ImGui::Begin("My menu");
    ImGui::Text("Hello from a native overlay");
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
```

Everything else — the surface, OpenGL ES 3 context, input, fonts, theme,
keyboard, config and networking — is handled by the engine before and after
your frame.

`ani/ui.h` is the lightweight header for UI-only code: it includes only
`imgui.h` and the base lifecycle/display/touch helpers, and pulls in no optional
UI library. Optional UI features are opt-in headers: include
`ani/ui/notify.h` for toasts, `ani/ui/toggle.h` for `ani::ui::toggle`,
`ani/ui/wheel.h` for the drag wheels, `ani/ui/datepicker.h` for the
`ImGuiDatePicker` calendar, or `ani/ui/datetime.h` for the analog clock/date and
digital date/time widgets. `ani/ui/libs.h` aggregates every optional UI module. Each library's `.txt` metadata declares
its public UI header with `header=`, so the include graph selects only the
libraries a source actually includes. Prefer these headers over
`#include "ani/ani.h"`: the compatibility umbrella includes every feature
header and media library, slowing compilation. Keep `ani/ani.h` only for
legacy code or files that genuinely need many features.

---

## What is included

|  |  |  |
| :---: | :---: | :---: |
| **Immediate-mode UI**<br>Dear ImGui 1.93 with an OpenGL ES 3 renderer | **Surface & display**<br>Drawn on top of the current app through `ANativeWindowCreator` | **Touch & keys**<br>evdev reader, `/dev/uinput` passthrough, on-screen keyboard |
| **Text & state**<br>Built-in Noto language fonts (`ani::font::get`, `FontList.txt` registry), encrypted JSON config, enum-based toasts, animated toggles, drag wheels, date pickers and analog/digital date-time widgets | **Networking**<br>HTTP/1.1 and HTTPS (TLS 1.2, verified certificates) | **Media**<br>PNG/JPEG, MP4 video with optional audio, and separate MP3-only `audio.h`; embedded at build time (CMake) or loaded from runtime paths (AIDE) |
| **Terminal**<br>Non-blocking stdin/stdout helpers and colored logs | **Memory**<br>KittyMemoryEx, the Keystone assembler and the `unityscan` Unity IL2CPP heap scanner and method invoker | **TLS**<br>mbedTLS 2.28.10 + Mozilla CA store embedded in CMake builds |

Feature selection follows each source's include graph (see
[Libraries](#libraries)). The executable is PIE with a static C++ runtime and
static third-party code.
Android platform graphics and `libgui` are still reached through the system at
runtime, which is unavoidable for a normal app process.

---

## Requirements

| Requirement | Notes |
| --- | --- |
| Rooted Android device | Android 5.0–17 (API 21–37, tested on Android 12 and Android 17); `libgui` symbols are probed at runtime; `arm64-v8a` by default, `armeabi-v7a`, `x86` and `x86_64` are also supported |
| Android NDK r25+ | r28c is used by CI |
| CMake 3.22+ | installed with the SDK or standalone |
| Python 3 | required for CMake feature selection (`scripts/features.py`) and font selection/embedding (`scripts/select_fonts.py`, `scripts/embed_fonts.py`, `scripts/font_map.py`); `make add-file`, `make font-add`, `make font-rename` and `make font-remove` are shell-based, and AIDE/ndk-build automatically uses the POSIX `scripts/features.sh` fallback when `python3` is unavailable on-device |
| CMake generator | Ninja or Unix Makefiles |
| Linux, Termux, macOS or Windows | bash and GNU make are used; `git` is needed to clone or pull the repository |
| C++ standard | C++20 for CMake; C++17 is intentionally used by AIDE/ndk-build |

The NDK is detected automatically. `scripts/find_ndk.sh` checks `ANI_NDK`,
`ANDROID_NDK_HOME`, `ANDROID_NDK_ROOT`, `NDK_ROOT`, `NDK_HOME`, `ANDROID_NDK`,
`$ANDROID_HOME/ndk/*`, `$ANDROID_SDK_ROOT/ndk/*`, `$HOME/android-sdk/ndk/*`,
`$HOME/Android/Sdk/ndk/*`, `$PREFIX/opt/android-ndk*` (Termux),
`/opt/android-sdk/ndk/*`, `$LOCALAPPDATA/Android/Sdk/ndk/*` and similar paths.

Override it at any time:

```sh
make NDK=/path/to/android-ndk
ANDROID_NDK_HOME=/path/to/android-ndk make
make ndk     # print the detected path
```

---

## Quick start

### 1. Build

```sh
git clone https://github.com/mahadihasan9/android-native-imgui.git
cd android-native-imgui
make            # interactive menu: choose target, then ABI (0 = all ABIs)
make all        # or build every workspace and example directly
```

### 2. Push

```sh
make push ABI=arm64-v8a
```

`make push` first shows a file list just like `make` (workspaces, examples
and the standalone Sniper 3D and Battle Royale mode-menu targets), builds the
selected target automatically if it is not built yet, then checks adb, lists connected
devices with their name, Android version and ABI and prompts when more than one
device is attached. It copies the selected binary to `/data/local/tmp/` and sets
mode `755`.

For non-interactive use pass the device serial and binary name or number:

```sh
make push ABI=arm64-v8a DEVICE=<serial> BINARY=main
```

Manual equivalent:

```sh
adb push build/arm64-v8a/android-native-imgui /data/local/tmp/
adb shell chmod 755 /data/local/tmp/android-native-imgui
```

### 3. Run as root

```sh
make run ABI=arm64-v8a
```

`make run` asks for the file first, builds it if needed, asks for the device,
then pushes, sets mode `755` and launches the selected binary with `su -c` in one
step, so `make push` is not needed first. It also accepts `DEVICE=` and
`BINARY=` to skip the prompts.

Manual equivalent:

```sh
adb shell su -c /data/local/tmp/android-native-imgui
```

For terminal input and live logs, launch it from an interactive shell instead:

```sh
adb shell
su
cd /data/local/tmp
./android-native-imgui
```

### 4. Run directly on the phone (Termux or MT Manager)

If you already have the binary on the phone at
`/data/local/tmp/android-native-imgui`, you can run it without a computer.

#### Termux

Open Termux and get a root shell with `su` (or `tsu` if you use `tsu`), then:

```sh
su
# or: tsu
cd /data/local/tmp
chmod 755 android-native-imgui
./android-native-imgui
```

`chmod 777` also works if you prefer, but `755` is enough. Keep this Termux
session open while the overlay is running. If the binary is not in
`/data/local/tmp` yet, copy it there first with `adb push`, MT Manager, or
`cp` from your download folder.

#### MT Manager (no terminal needed)

1. Copy `android-native-imgui` into `/data/local/tmp/` using MT Manager
   (or push it with `make push` / `adb push`).
2. Open `/data/local/tmp` in MT Manager, long-press `android-native-imgui`,
   open **Properties / Permissions**, and set the permissions to `755` (or
   `777`). Make sure MT Manager has root permission enabled.
3. Rename `android-native-imgui` to `android-native-imgui.sh`. The file is
   still the same executable binary; the `.sh` ending only makes MT Manager
   show its execute option.
4. Tap `android-native-imgui.sh` and choose **Execute** (or **Run**). When
   Android asks for root/superuser access, allow it. The overlay should start
   immediately.

For terminal input, live logs, or examples that use `ani::readTerminal()` /
`ani::writeTerminal()`, use the Termux method or `make run` so you have an
interactive terminal.

---

## Android version support

One binary per ABI supports Android 5.0–17 (API 21–37). `libgui` symbols are
probed at runtime, so Android 16 QPR and Android 17 work without per-version
builds. See `note.md` section 10.13 for the AOSP details.

- `SurfaceComposerClient::mirrorSurface` takes one parameter on Android 11–15
  and Android 16 initial, two parameters with `stopAt` on Android 16 QPR1/QPR2,
  and three parameters with `stopAt` and `cropBy` on Android 17+. The engine
  probes all three mangled symbols at startup and calls the one exported by the
  device's `libgui.so`.
- `SurfaceComposerClient::createSurface` is probed with the Android 17
  `const LayerMetadata&` symbol first, then falls back to the Android 14–16
  by-value symbol.
- Tested on rooted Android 12 (API 31) and Android 17 (API 37) devices with
  `arm64-v8a`: surface creation, OpenGL ES rendering, ImGui, touch input and
  the input thread start correctly on both.
- CMake and AIDE Plus (ndk-build) builds compile the same `native_surface`
  sources, so Android 17 support applies to both build paths.

### Update an existing checkout

```sh
git fetch origin
git switch main
git pull --ff-only
make check
```

Rebuild the binary or examples after pulling:

```sh
make main        # workspace/main.cpp and workspace/tmp.cpp, arm64-v8a
make all         # both workspaces + all 28 examples, arm64-v8a
make ABI=x86_64 main
```

AIDE projects use the same `libgui` probing code, so build either the CMake
binary or the AIDE executable. After changing the canonical AIDE module,
examples or libraries, regenerate the per-example projects with
`./scripts/sync_aide_examples.sh` (`libs/install.sh` and `libs/remove.sh`
already do this).

### Get the binary

Build locally:

```text
build/arm64-v8a/android-native-imgui
build/arm64-v8a/android-native-imgui-tmp
build/arm64-v8a/examples/example_01_hello_menu
```

Push and run the main binary:

```sh
adb push build/arm64-v8a/android-native-imgui /data/local/tmp/
adb shell chmod 755 /data/local/tmp/android-native-imgui
adb shell su -c /data/local/tmp/android-native-imgui
```

To download prebuilt binaries without a PC, open the repository's **Actions**
tab, select the latest **Build all ABIs** run on `main` (pushing to `main` or
using **Run workflow** starts one), download the `android-native-imgui-all-abis`
artifact, and pick the file for your device ABI. The artifact contains every
workspace, all 29 examples, the four `game_example` mini-games, both
`example-mode-menu` projects, the AIDE main project, every AIDE example and any
added AIDE project, each built for
`arm64-v8a`, `armeabi-v7a`, `x86` and `x86_64`; file names end with `-<abi>`.

---

## Build commands

`make` without a target opens a numbered menu:

```text
  0) All workspaces + all examples
  1) Workspace 1 - Toggle + notify design
  2) Workspace 2 - tmp.cpp (pure ImGui scratch)
  3) Example 01 hello menu
  ...
 18) Example 16 image terminal
 19) Example 17 password terminal
 20) Example 18 simple library
 21) Example 19 video player
 22) Example 20 audio player
 23) Example 21 unityscan scanner
 24) Example 22 font languages
 25) Example 23 knobs
 26) Example 24 spinners
 27) Example 25 search
 28) Example 26 file browser
```

After you choose a target it asks for the ABI:

```text
  1) arm64-v8a
  2) armeabi-v7a
  3) x86
  4) x86_64
  0) All ABIs
```

Press Enter for the default `1` (`arm64-v8a`), or `0` to build the selected
target for all four ABIs. Pass `ABI=x86_64` on the command line to skip the ABI
prompt, and `ITEM=n` to skip the target prompt. The same selection works
non-interactively:

| Command | Result |
| --- | --- |
| `make` | interactive menu: choose target, then ABI (`0` = all ABIs) |
| `make ITEM=0` | everything; skips target prompt (ABI prompt still shows unless `ABI=` is set) |
| `make ITEM=18` | build one menu entry (ABI prompt still shows unless `ABI=` is set) |
| `make ITEM=18 ABI=arm64-v8a` | build one menu entry with no prompts |
| `make all` | both workspaces and all examples for `ABI` |
| `make main` | both workspace binaries only |
| `make examples` | alias for `make all` |
| `make allcpu` | workspace binaries for all four ABIs |
| `make ABI=x86_64` | skip the ABI prompt and build for another ABI |
| `make JOBS=2` | limit parallel jobs |
| `make build TARGET=<target>` | build one CMake target |
| `make add-file` | create a new `workspace/<name>.cpp` file, `AIDE/jni/<name>/` project or `libs/<name>/` library |
| `make add-file KIND=workspace NAME=x` | create `workspace/x.cpp` without prompting |
| `make add-file KIND=aide NAME=x` | create `AIDE/jni/x/` project (`jni/x.cpp` + mk files) without prompting |
| `make add-file KIND=lib NAME=x` | create `libs/x/` metadata, sources and `include/ani/ui/x.h` without prompting |
| `make add-lib NAME=x` | shorthand for `make add-file KIND=lib NAME=x` |
| `make remove-file` | remove a workspace file, added AIDE project or library created with `make add-file` (asks `yes`; `FORCE=1` skips) |
| `make remove-file KIND=workspace NAME=x` | delete `workspace/x.cpp` and its build output without prompting |
| `make remove-file KIND=aide NAME=x` | delete `AIDE/jni/x/` and its build output without prompting |
| `make remove-file KIND=lib NAME=x` | delete `libs/x/` and `include/ani/ui/x.h`, then regenerate library wiring (alias: `make remove-lib NAME=x`) |
| `make workspace-only` | delete `examples/`, `example-mode-menu/`, `game_example/`, `AIDE/jni/example/` and added `AIDE/jni/<name>/` projects, keeping only the workspace projects (asks `yes`; restore in a git checkout with `git checkout .`) |
| `make workspace-only FORCE=1` | same without the confirmation prompt |
| `make font-add path/myfont.ttf` | copy a TTF/OTF/TTC into `assets/fonts/myfont.ttf` and add it to `FontList.txt` for `ani::font::get("myfont")` |
| `make font-add path/myfont.ttf NAME=x` | store it as `assets/fonts/x.<ext>` (`NAME` overrides the file stem) |
| `make font-add path/myfont.ttf FORCE=1` | replace an existing `assets/fonts/<name>.<ext>` |
| `make font-rename OLD NEW` | rename a custom font file and its `FontList.txt` entry |
| `make font-remove NAME` | remove a custom font from `FontList.txt` and delete its file when unused |
| `make aide` | show the AIDE target list and build with ndk-build |
| `make aide ITEM=0` | build all AIDE projects (main, added projects, examples) |
| `make aide ITEM=n` | build one AIDE list entry without prompting |
| `make push` | select target file (builds if needed) and device, push to `/data/local/tmp/` |
| `make run` | select target and device, push, chmod 755 and run as root |
| `make push DEVICE=<serial> BINARY=<name>` | skip the target and device prompts |
| `make check` | environment, NDK and library report |
| `make ndk` | print the detected NDK path |
| `make clean` | remove build output |

> [!NOTE]
> Keystone is always linked from the committed prebuilt archives in
> `libs/keystone/libs-android/<abi>/libkeystone.a` (all four ABIs are included).
> CMake and ndk-build do not compile Keystone from source. If the archive for
> the selected ABI is missing, configure fails with a clear error; restore
> `libs/keystone` from the repository.

### Add a new file, AIDE project or library

```sh
make add-file
```

`make add-file` asks for the location and the name, then creates a working
template:

| Location | Created | Build process | Where it appears |
| --- | --- | --- | --- |
| Workspace | `workspace/<name>.cpp` | CMake target `android-native-imgui-<name>` | `make` menu, `make main`, `make run` / `make push` binary list |
| AIDE | `AIDE/jni/<name>/jni/` containing `<name>.cpp`, `Android.mk`, `Application.mk` | its own standalone AIDE project folder, ndk-build with copied makefiles | AIDE app (open `AIDE/jni/<name>`) and `make aide` list |
| Library | `libs/<name>/<name>.cpp`, `libs/<name>/include/<name>/<name>.h`, `libs/<name>/<name>.txt` and `include/ani/ui/<name>.h` | metadata library selected by including `ani/ui/<name>.h`; wiring refreshed automatically | all CMake and AIDE targets that include `ani/ui/<name>.h` |

Workspace files are compiled by CMake (`make`, `make main` or
`make build TARGET=android-native-imgui-<name>`), and their binaries land in
`build/<abi>/`. AIDE projects get a complete project folder
`AIDE/jni/<name>/` with `jni/<name>.cpp`, `jni/Android.mk` and
`jni/Application.mk`, generated from the canonical AIDE files with the relative
root and source name adjusted. They compile with ndk-build (`make aide` and
select the entry, or `AIDE/build.sh arm64-v8a aide:<name>`), and their command
line binaries land in
`build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui`. Building the
project folder in the AIDE app writes `AIDE/jni/<name>/obj/` and
`AIDE/jni/<name>/libs/<abi>/android-native-imgui`. AIDE targets are not listed
in the `make run` / `make push` file menu; build them with `make aide` or
`AIDE/build.sh`, then push or run the output manually if needed. The Library
choice creates `libs/<name>/` with source, public header, metadata
(`header=include/ani/ui/<name>.h`) and `include/ani/ui/<name>.h`, then refreshes
`libs/libraries.cmake` / `libs/libraries.mk` and AIDE examples through
`libs/install.sh`; include `ani/ui/<name>.h` to select it. Existing files,
project folders and libraries are never overwritten; non-interactive use is
`make add-file KIND=workspace|aide|lib NAME=<name>` (or
`make add-lib NAME=<name>`).

`make remove-file` is the inverse: it removes the workspace file (CMake picks up the removal on the next configure), the added AIDE project folder (the AIDE menus discover projects dynamically) or the library folder plus its `include/ani/ui/<name>.h` header, and refreshes `libs/libraries.cmake`, `libs/libraries.mk` and the synced AIDE examples so `make check` stays green. It asks for `yes` before deleting; pass `FORCE=1` to skip the prompt:

```sh
make remove-file KIND=workspace NAME=demo FORCE=1
make remove-file KIND=aide NAME=demo FORCE=1
make remove-file KIND=lib NAME=mylib FORCE=1
make remove-lib NAME=mylib FORCE=1
```

Built-in `workspace/main.cpp`, `workspace/tmp.cpp` and `AIDE/jni/example/` are protected and cannot be removed with this command.

### Keep only workspace projects

```sh
make workspace-only
```

`make workspace-only` removes every example and extra UI project so only the
workspace projects remain and there is nothing else to distract while working
on `workspace/`: it deletes `examples/`, `example-mode-menu/`, `game_example/`,
`AIDE/jni/example/` and any added `AIDE/jni/<name>/` projects created by
`make add-file`. It keeps `workspace/`, `src/`, `include/`, `core/`, `libs/`,
`scripts/` and the canonical `AIDE/jni` project, so `make main` (or `make`)
still builds the workspace binaries. The command prints the folders it will
delete and requires typing `yes`; pass `FORCE=1` for scripted use
(`make workspace-only FORCE=1`). In a git checkout the deleted files can be
restored with `git checkout .`; in a copy without `.git` the deletion is
permanent, so back up first. `make check` validates the full repository with
examples and is not meant to pass after stripping them.

---

## Output layout

```text
build/<abi>/android-native-imgui                  workspace/main.cpp
build/<abi>/android-native-imgui-tmp              workspace/tmp.cpp
build/<abi>/android-native-imgui-<name>           workspace/<name>.cpp
build/<abi>/examples/example_01_hello_menu        one binary per example
build/<abi>/generated/embedded_images.cpp         generated image registry
build/<abi>/generated/embedded_videos.cpp         generated video registry (size-capped)
build/<abi>/generated/embedded_audio.cpp          generated audio registry (size-capped)
build/<abi>/generated/embedded_certs.cpp          generated CA bundle
build/<abi>/generated/fonts_<target>.{cpp,S}      selected fonts for a workspace/root target
build/<abi>/examples-build/generated/fonts_<name>.{cpp,S} selected fonts for one example
build/aide/<abi>/libs/<abi>/                      make aide main output
build/aide/<abi>/added/<name>/libs/<abi>/         make aide added project output
build/aide/<abi>/examples/<name>/libs/<abi>/      make aide example output
```

`workspace/*.cpp` and `examples/*.cpp` are globbed by CMake and by the menu, so a
new file adds a menu entry and a target automatically. `workspace/main.cpp`
becomes `android-native-imgui`; every other workspace file becomes
`android-native-imgui-<name>`; examples become `example_<name>`. No Makefile or
CMakeLists edit is needed.

---

## Run on the device

The menu draws in its own surface on top of the current app. Touch is read from
`/dev/input`, forwarded through `/dev/uinput`, and the part that belongs to the
menu can be captured instead of forwarded.

- **Touch outside every window** always passes through to the app below.
- **Touch inside a window** is captured by default, or forwarded too when
  `ani::setTouchThrough(true)` is active.
- **A gesture is classified once**, when it starts, so dragging out of a window
  does not hand it to the app halfway.

Start the app from a terminal to use `ani::readTerminal()`, `ani::writeTerminal()` and
colored logs. The engine keeps the terminal clean until `ani::LOGI()`/`ani::LOGW()`/
`ani::LOGE()`/`ani::LOGD()` is called, or until `ani::debug(true)` / `ANI_DEBUG=1` mirrors the
engine's automatic logs. Logcat always receives them:

```sh
adb logcat -s android-native-imgui:V
```

> [!IMPORTANT]
> Tested on rooted Android 12 (API 31), arm64-v8a, 720x1612: surface creation,
> touch input, the on-screen keyboard including backspace, both workspaces, font
> rendering and surface recreation run without ImGui errors. Also tested on
> rooted Android 17 (API 37), arm64-v8a, 720x1650: version detection,
> `libgui` probing, surface creation, OpenGL ES rendering and input startup work
> without errors.

---

## Workspaces and examples

`workspace/` holds the two designs you edit directly:

| File | Output | Purpose |
| --- | --- | --- |
| `workspace/main.cpp` | `android-native-imgui` | full demo: toggles, toasts, wheels, config, helpers (examples 23-26 show the new UI libraries) |
| `workspace/tmp.cpp` | `android-native-imgui-tmp` | clean scratch file with standard ImGui widgets |

Every workspace, example and synced AIDE example has an **Exit** button that
calls `ani::requestExit()`, so the menu can be closed from the screen without
killing the process or restarting the phone. `make add-file` creates new files
with the same Exit button already included, and `make remove-file` removes them
again without leaving stale CMake or AIDE wiring.

`examples/` holds 29 small standalone menus, one per feature (plus the standalone [Sniper 3D example](example-mode-menu/sniper_3d/README.md) and [Battle Royale ESP example](example-mode-menu/battle_royale_offline/README.md)):

| # | File | Demonstrates |
| --- | --- | --- |
| 1 | `01_hello_menu.cpp` | window, FPS, MP4 file picker with simple separate video window, exit |
| 2 | `02_button_toggle.cpp` | buttons, counter, touch toggle |
| 3 | `03_slider_color.cpp` | sliders, color picker, foreground drawing |
| 4 | `04_tabs_menu.cpp` | tab bar with three pages |
| 5 | `05_notify_menu.cpp` | success, warning, error and info toasts |
| 6 | `06_config_menu.cpp` | plain and encrypted config |
| 7 | `07_http_get.cpp` | HTTP/HTTPS GET and JSON parsing |
| 8 | `08_memory_patch.cpp` | assemble and apply a patch |
| 9 | `09_keyboard_input.cpp` | text, number and multiline input |
| 10 | `10_touch_through.cpp` | touch passthrough and screenshot blocking |
| 11 | `11_custom_theme.cpp` | runtime style switching |
| 12 | `12_multi_window.cpp` | multiple independent windows |
| 13 | `13_http_rest.cpp` | HTTPS GET, POST, PUT, PATCH, DELETE |
| 14 | `14_memory_hex_bytes.cpp` | hex and byte patches on a live value |
| 15 | `15_display_control.cpp` | screen size, touch-through, blockSS |
| 16 | `16_image_terminal.cpp` | inline/separate PNG/JPG, runtime image picking, `image::Viewer`, terminal I/O, colored logs |
| 17 | `17_password_terminal.cpp` | terminal password gate, `readTerminal`, `writeTerminal`, success window |
| 18 | `18_simple_library.cpp` | link and call a local library (`libs/examplelibs`) |
| 19 | `19_video_player.cpp` | embedded/runtime MP4 playback, runtime video picking, audio toggle, inline/separate windows, `video::Player` |
| 20 | `20_audio_player.cpp` | MP3-only audio player with runtime audio picking, Play/Pause, ±10s seek and Audio ON/OFF controls |
| 21 | `21_unityscan_scanner.cpp` | external Unity IL2CPP class/object scanning, field read/write, method invocation and managed value reads with `unityscan::Scanner` |
| 22 | `22_font_languages.cpp` | built-in language fonts via `ani::font::get()`, alias switching and runtime font name lookup |
| 23 | `23_knobs_demo.cpp` | rotary float and integer knobs with `ani::ui::knob`/`knobInt` |
| 24 | `24_spinner_demo.cpp` | animated loading spinners with `ani::ui::Spinner*` |
| 25 | `25_search_demo.cpp` | vector and JSON-object filtering with `ani::ui::searchBar` |
| 26 | `26_filebrowser_demo.cpp` | Open/Save/Folder dialog with `ani::ui::ImGuiFileBrowser`, back/forward history and one-call `ani::ui::pickFile` |
| 27 | `27_datetime_demo.cpp` | analog clock/date, digital date/time, AM/PM switch and both date picker libraries |
| 28 | `28_timer_demo.cpp` | main-thread `ani::after`/`ani::every` timers, cancellation and the stateful `ani::Timer` countdown/progress helper |
| 29 | `29_volume_demo.cpp` | system media volume slider, refresh and set with `ani::getVolume`/`ani::setVolume` |
| — | `example-mode-menu/sniper_3d/jni/main.cpp` | external root ESP + aimbot overlay for offline Sniper 3D ([guide](example-mode-menu/sniper_3d/README.md), [APK](https://t.me/android_native_imgui/2), AIDE project) |
| — | `example-mode-menu/battle_royale_offline/jni/main.cpp` | external root ESP overlay for offline SWAT Fire Battleground / Battle Royale League ([guide](example-mode-menu/battle_royale_offline/README.md), AIDE project) |

`game_example/` holds four standalone ImGui mini-games, each in its own AIDE
project and CMake target (`game_<name>`):

| Game | File | Gameplay |
| --- | --- | --- |
| Snake | `game_example/snake/jni/main.cpp` | grid snake with arrows/WASD/D-pad, pause and best score |
| Hill Climb | `game_example/hill_climb/jni/main.cpp` | hill climb truck with jumps, airtime, coins, fuel and GAS/BRAKE |
| Car Traffic | `game_example/car/jni/main.cpp` | three-lane dodge traffic with keys, buttons or tap left/right |
| Keypad Game | `game_example/keypad_game/jni/main.cpp` | retro keypad phone, tap the target key before 30s runs out |

Build one with `make ITEM=<n>` or all with `make all`; they land in
`build/<abi>/examples/`. Each file defines exactly one function:

```cpp
void ui_main();
```

`ani/ani.h` is the compatibility umbrella header: it includes ImGui,
`imgui_internal.h`, the optional UI headers (`ui/notify.h`, `ui/toggle.h`,
`ui/wheel.h`, `ui/knob.h`, `ui/spinner.h`, `ui/search.h`, `ui/filebrowser.h`,
`ui/datepicker.h`, `ui/datepicker_emarti.h`, `ui/datetime.h`), nlohmann/json, KittyMemoryEx, and the feature headers for the UI, keyboard,
logging, config, HTTP, memory, terminal, image, video, audio, timer and font helpers.
New code should include only the lighter headers it actually uses: `ani/ui.h`
for ImGui/core, plus `ani/ui/notify.h`, `ani/ui/toggle.h`, `ani/ui/wheel.h`,
`ani/ui/knob.h`, `ani/ui/spinner.h`, `ani/ui/search.h`, `ani/ui/filebrowser.h`,
`ani/ui/datepicker.h`, `ani/ui/datepicker_emarti.h`, `ani/ui/datetime.h` or
`ani/timer.h` for timers (and `ani/ui/libs.h` for all optional UI modules at once), and
feature headers such as
`ani/log.h`, `ani/config.h`, `ani/http.h` (`ani/net.h` remains as its
compatibility alias), `ani/memory.h`, `ani/terminal.h`, `ani/images.h`,
`ani/video.h`, `ani/audio.h`, `ani/font.h` and `ani/keyboard.h`. Both CMake and
AIDE/ndk-build scan each executable's source plus `src/entry.cpp` (AIDE uses
`scripts/features.sh` when `python3` is missing on-device), follow the local
`#include` graph and compile only the selected engine feature files and
libraries. Including `ani/ui/notify.h`, `ani/ui/toggle.h`, `ani/ui/wheel.h`,
`ani/ui/knob.h`, `ani/ui/spinner.h`, `ani/ui/search.h`,
`ani/ui/filebrowser.h`, `ani/ui/datepicker.h` or `ani/ui/datepicker_emarti.h`
selects its metadata library (`imgui-notify`, `imgui-toggle`, `imgui-wheels`,
`imgui-knobs`, `imgui-spinner`, `imgui-search`, `imgui-filebrowser`,
`imgui-datepicker` or `imgui-datepicker-emarti`) through the `header=` entry in
that library's `.txt`; `ani/ui/datetime.h` is header-only and needs no extra
library; `ani/ui/libs.h` includes all of them;
including `ani/images.h`, `ani/video.h` or `ani/audio.h` selects its metadata
library under `libs/images`, `libs/video` or `libs/audio`; including
`ani/font.h` selects the `font` feature (`font.cpp`, `shaping.cpp`, HarfBuzz
and bidi); the umbrella `ani/ani.h` includes them all. CMake still scans the
target for literal `ani::font::get()` calls to decide which font files to
embed. A `ui.h`-only workspace therefore builds only the base engine and ImGui,
without compiling imgui-notify, imgui-toggle, imgui-wheels, imgui-knobs,
imgui-spinner, imgui-search, imgui-filebrowser, imgui-datepicker,
imgui-datepicker-emarti, config, HTTP/mbedTLS,
KittyMemoryEx, Keystone, memory, terminal, logs, images, video, audio,
HarfBuzz or bidi.

Use the narrowest header that declares what a file calls (`ani/ui.h` for
ImGui-only windows, `ani/ui/wheel.h` only for wheels, and so on). Do not default
to `#include "ani/ani.h"`: it is the compatibility umbrella and includes every
feature header and media library, which makes builds significantly slower.
All bundled examples, workspaces and generated `make add-file` templates use
lightweight headers for this reason. See
[docs.md, section 4.1](docs.md#41-the-imgui-namespace) for the full header
table.

```cpp
ImGui::Text("hello");
ani::ui::toggle("Touch through", &flag);     // ani/ui/toggle.h
ani::notify("saved", NotifyType::Success);        // ani/ui/notify.h
ani::ui::wheelFloat("Speed", &speed, 0.0f, 10.0f); // ani/ui/wheel.h
ani::saveConfig(data, ani::configPath(), nullptr);
nlohmann::json config = ani::loadConfig(nullptr, ani::configPath());
ani::http::Response response = ani::http::get("https://example.com/");
bool ok = KittyMemoryEx::patchWithAsm(address, "ret");
ani::LOGI("started, value=%d", value);
ani::showImage("sample.png", 160.0f, 0.0f);
```

---

## Screenshots

Taken on a rooted Android 12 device (720x1612, arm64-v8a) from the CMake
binaries. Every example is also available as a separate AIDE project under
`AIDE/jni/example/`. Example 21 needs a live Unity IL2CPP game and example 28 is
interactive, so they have no screenshot; examples 19, 20, 22, 23, 24, 25, 26
and 27 are real device captures of the video player, audio player, fonts,
knobs, spinners, search, file browser and date/time demo.

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/01_hello_menu.png" width="280" alt="01 - hello menu"><br><sub>01 - hello menu</sub></td>
    <td align="center"><img src="docs/screenshots/02_button_toggle.png" width="280" alt="02 - buttons and toggles"><br><sub>02 - buttons and toggles</sub></td>
    <td align="center"><img src="docs/screenshots/03_slider_color.png" width="280" alt="03 - sliders and color"><br><sub>03 - sliders and color</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/04_tabs_menu.png" width="280" alt="04 - tabs"><br><sub>04 - tabs</sub></td>
    <td align="center"><img src="docs/screenshots/05_notify_menu.png" width="280" alt="05 - notifications"><br><sub>05 - notifications</sub></td>
    <td align="center"><img src="docs/screenshots/06_config_menu.png" width="280" alt="06 - config"><br><sub>06 - config</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/07_http_get.png" width="280" alt="07 - HTTP GET"><br><sub>07 - HTTP GET</sub></td>
    <td align="center"><img src="docs/screenshots/08_memory_patch.png" width="280" alt="08 - memory patch"><br><sub>08 - memory patch</sub></td>
    <td align="center"><img src="docs/screenshots/09_keyboard_input.png" width="280" alt="09 - keyboard input"><br><sub>09 - keyboard input</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/10_touch_through.png" width="280" alt="10 - touch through"><br><sub>10 - touch through</sub></td>
    <td align="center"><img src="docs/screenshots/11_custom_theme.png" width="280" alt="11 - custom theme"><br><sub>11 - custom theme</sub></td>
    <td align="center"><img src="docs/screenshots/12_multi_window.png" width="280" alt="12 - multi window"><br><sub>12 - multi window</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/13_http_rest.png" width="280" alt="13 - HTTP REST"><br><sub>13 - HTTP REST</sub></td>
    <td align="center"><img src="docs/screenshots/14_memory_hex_bytes.png" width="280" alt="14 - memory hex bytes"><br><sub>14 - memory hex bytes</sub></td>
    <td align="center"><img src="docs/screenshots/15_display_control.png" width="280" alt="15 - display control"><br><sub>15 - display control</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/16_image_terminal.png" width="280" alt="16 - image and terminal"><br><sub>16 - image and terminal</sub></td>
    <td align="center"><img src="docs/screenshots/17_password_terminal.png" width="280" alt="17 - password terminal"><br><sub>17 - password terminal</sub></td>
    <td align="center"><img src="docs/screenshots/18_simple_library.png" width="280" alt="18 - simple library"><br><sub>18 - simple library</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/19_video_player.png" width="280" alt="19 - video player"><br><sub>19 - video player</sub></td>
    <td align="center"><img src="docs/screenshots/20_audio_player.png" width="280" alt="20 - audio player"><br><sub>20 - audio player</sub></td>
    <td align="center"><img src="docs/screenshots/22_font_languages.png" width="280" alt="22 - fonts and languages"><br><sub>22 - fonts and languages</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/23_knobs_demo.png" width="280" alt="23 - knobs"><br><sub>23 - knobs</sub></td>
    <td align="center"><img src="docs/screenshots/24_spinner_demo.png" width="280" alt="24 - spinners"><br><sub>24 - spinners</sub></td>
    <td align="center"><img src="docs/screenshots/25_search_demo.png" width="280" alt="25 - search"><br><sub>25 - search</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/screenshots/26_filebrowser_demo.png" width="280" alt="26 - file browser"><br><sub>26 - file browser</sub></td>
    <td align="center"><img src="docs/screenshots/27_datetime_demo.png" width="280" alt="27 - date and time"><br><sub>27 - date and time</sub></td>
    <td></td>
  </tr>
</table>

### Mini-game screenshots

Real device captures of the four `game_example/` mini-games:

<table>
  <tr>
    <td align="center"><img src="docs/screenshots/game_snake.png" width="190" alt="Snake"><br><sub>Snake</sub></td>
    <td align="center"><img src="docs/screenshots/game_hill_climb.png" width="190" alt="Hill Climb"><br><sub>Hill Climb</sub></td>
    <td align="center"><img src="docs/screenshots/game_car_traffic.png" width="190" alt="Car Traffic"><br><sub>Car Traffic</sub></td>
    <td align="center"><img src="docs/screenshots/game_keypad_game.png" width="190" alt="Keypad Game"><br><sub>Keypad Game</sub></td>
  </tr>
</table>

---

## Built-in functions

Full signatures, argument tables and return values are in
**[docs.md, section 5](docs.md#5-built-in-functions)**. This is the quick
reference. The public declarations live in lightweight feature headers under
`include/ani/` (`ui.h`, `keyboard.h`, `log.h`, `config.h`, `http.h`,
`memory.h`, `terminal.h`, `images.h`, `video.h`, `audio.h`, `font.h`) plus the
opt-in UI headers (`ui/notify.h`, `ui/toggle.h`, `ui/wheel.h`, `ui/knob.h`,
`ui/spinner.h`, `ui/search.h`, `ui/filebrowser.h`, `ui/datepicker.h`,
`ui/datepicker_emarti.h`, `ui/datetime.h`, `ui/libs.h`), with `net.h` kept as a
compatibility wrapper for `http.h`. Include only the feature headers
a source actually needs. `#include "ani/ani.h"` keeps older code
working, but it pulls in every feature header and media library and makes
compilation slower.

### Display and lifecycle

```cpp
void ui_main();
void ani::requestExit();
bool ani::touchThrough();
int  ani::screenWidth();
int  ani::screenHeight();
int  ani::touchRotation();
bool ani::swipe(float start_x, float start_y, float end_x, float end_y);
bool ani::appOpen(const char *package);
bool ani::appClose(const char *package);
```

`ui_main()` is your frame callback. `ani::screenWidth()` and
`ani::screenHeight()` return the surface size in pixels.

`ani::requestExit()` sets the engine's running flag to false: the current
`ui_main()` finishes and the current frame is presented, then the loop stops,
input/ImGui/EGL/surface resources are shut down and the process exits normally
without affecting other apps. It is idempotent; code after the call in the same
frame still runs.

```cpp
if (ImGui::Button("Exit")) {
    ani::requestExit();
}
```

`ani::touchRotation()` returns the current normalized touch rotation in degrees
(`0`, `90`, `180`, `270`). It follows `ANI_TOUCH_ROTATION` when set, otherwise
the display orientation reported by the compositor.

`ani::swipe()` injects a synthetic single-finger swipe from `(start_x, start_y)`
to `(end_x, end_y)` in overlay surface pixels using a lazily created
`/dev/uinput` virtual touch device. It returns `false` when the device cannot be
created. The first call can wait about 200 ms for device creation; each call
emits touch-down, eight interpolated steps and touch-up with short sleeps, so
call it sparingly rather than every frame. The virtual device stays open until
shutdown and needs root.

```cpp
ani::swipe(ani::screenWidth() * 0.5f, ani::screenHeight() * 0.8f,
           ani::screenWidth() * 0.5f, ani::screenHeight() * 0.2f);
```

`ani::appOpen("com.example.myapp")` resolves the package's launcher component
with `cmd package resolve-activity` and starts it explicitly with `am start -n
<package>/<activity>` (with a `monkey` fallback), so it also works after
`force-stop` and for apps with multiple launcher icons; `ani::appClose("com.example.myapp")` stops it with `am force-stop`.
Both return `true` when the `am` command exits successfully and `false` for an
invalid package name or a failed command. Package names may contain only
letters, digits, `.` and `_`; the call runs without a shell and briefly waits
for `am` to finish, so use it in button handlers, not every frame.

```cpp
if (ImGui::Button("Open app")) {
    ani::appOpen("com.example.myapp");
}
if (ImGui::Button("Close app")) {
    ani::appClose("com.example.myapp");
}
```

### Touch, display and debug

| Function | What it does |
| --- | --- |
| `ani::setTouchThrough(bool enable)` | `true` forwards every touch to the app while the menu still receives its own input. `false` (default) captures touches that start on a menu window. |
| `ani::blockSS(bool enable)` | Recreates the surface with `FLAG_SECURE` enabled or disabled, blocking screenshots and screen recording. Each change recreates only the EGL/native surface while preserving the ImGui context and UI state. |
| `ani::debug(bool enable)` | Mirrors the engine's **automatic** logs to stderr. `ANI_DEBUG=1` enables the mirror from startup; logcat always receives the same messages. |

```cpp
ani::debug(true);
ANI_DEBUG=1 ./android-native-imgui
```

### Logging

```cpp
void ani::LOGI(const char *format, ...);
void ani::LOGW(const char *format, ...);
void ani::LOGE(const char *format, ...);
void ani::LOGD(const char *format, ...);
```

Explicit printf-style log calls. They always print when called, even if
`ani::debug(false)` is active, and also go to logcat. On a terminal the label is
colored: `LOGI` green, `LOGW` yellow, `LOGE` red, `LOGD` cyan. ANSI colors are
dropped automatically when stderr is redirected to a file.

```cpp
ani::LOGI("loaded %d entries", count);
ani::LOGW("retrying in %d ms", delay);
ani::LOGE("patch failed at 0x%llx", static_cast<unsigned long long>(address));
```

### Config

```cpp
void ani::saveConfig(const nlohmann::json &data, const char *path, const char *password);
void ani::saveConfig(const nlohmann::json &data, const std::string &path,
                const char *password);
nlohmann::json ani::loadConfig(const char *password = nullptr,
                          const std::string &path = std::string());
std::string ani::configPath();
```

The default path is `<directory of the executable>/config/config.json`, resolved
at runtime from `/proc/self/exe` on Android/Linux (with native fallbacks for
Windows and macOS) — never hard-coded. A custom `path` argument must be a full
file path (including the filename); directory paths and paths ending in `/` or
`\\` are rejected. `nullptr` or empty uses the default.

```cpp
ani::saveConfig(data, "/data/local/tmp/settings.json", nullptr); // plain
nlohmann::json plain = ani::loadConfig(nullptr, "/data/local/tmp/settings.json");

ani::saveConfig(data, "/data/local/tmp/settings.json", "mypass"); // password
nlohmann::json secure = ani::loadConfig("mypass", "/data/local/tmp/settings.json");
nlohmann::json locked = ani::loadConfig(nullptr, "/data/local/tmp/settings.json"); // {}
```

Passing `nullptr`/an empty password to `ani::saveConfig(data, path, password)` writes
readable JSON; passing a password writes `ANI2` + base64 (ChaCha20 with a key
derived from the password, random 96-bit nonce, truncated SHA-256 tag).
`ani::loadConfig(nullptr, path)` only works for plain files; `ani::loadConfig("mypass", path)`
is required for password files, and a wrong password returns an empty object.
The old boolean save overload and zero-argument load overload remain
compatibility-only for legacy default-path `ANI1` files and are not used by the
workspace, examples or new code.

### Notifications

Include `ani/ui/notify.h` (this selects the header-only `imgui-notify` library).

```cpp
#include "ani/ui/notify.h"

enum class NotifyType {
    Success = 0,
    Warning = 1,
    Error = 2,
    Info = 3
};

void ani::notify(const char *message, NotifyType type = NotifyType::Success,
            int duration_ms = 3000);
```

`NotifyType::Success` is the default; `Warning`, `Error` and `Info` select the
matching toast type. Use the enum instead of numeric literals. `NotifyType`
stays at global scope, while `ani::notify()` lives in `namespace ani` (an
`ani::ui::notify` forwarding helper also exists for namespace-consistent code).
The engine renders the toast queue after `ui_main()` when `ANI_FEATURE_NOTIFY`
is enabled; do not render it yourself.

```cpp
ani::notify("Config saved");                          // NotifyType::Success
ani::notify("File not found", NotifyType::Error, 5000);
```

### Toggle widgets

Include `ani/ui/toggle.h` to use the animated toggle from `imgui-toggle` (that
header selects the library). Use `ani::ui::toggle()` instead of calling
`ImGui::Toggle` directly; it forwards the size, flags, animation-duration,
rounding and `ImGuiToggleConfig` overloads:

```cpp
#include "ani/ui/toggle.h"

bool flag = false;
ani::ui::toggle("Touch through", &flag);
```

### Wheel widgets

Include `ani/ui/wheel.h` (this selects the `imgui-wheels` library). Simple
cross-platform helpers mirror the `ImGuiWheels::` API with useful default sizes:

```cpp
#include "ani/ui/wheel.h"

namespace ani::ui {
ImVec2 aniWheelDefaultSize(bool vertical);
bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                const char *format = "%.2f", float speed = 1.0f,
                bool invert_colors = false);
bool wheelFloatHorizontal(const char *label, float *v, float v_min, float v_max,
                          const char *format = "%.2f", float speed = 1.0f,
                          bool invert_colors = false);
bool wheelFloatVertical(const char *label, float *v, float v_min, float v_max,
                        const char *format = "%.2f", float speed = 1.0f,
                        bool invert_colors = false);
bool wheelInt(const char *label, int *v, int v_min, int v_max,
              const char *format = "%d", float speed = 1.0f,
              bool invert_colors = false);
bool wheelIntHorizontal(const char *label, int *v, int v_min, int v_max,
                        const char *format = "%d", float speed = 1.0f,
                        bool invert_colors = false);
bool wheelIntVertical(const char *label, int *v, int v_min, int v_max,
                      const char *format = "%d", float speed = 1.0f,
                      bool invert_colors = false);
}
```

Each helper returns `true` while dragging changes the value. A helper overload
also accepts an explicit `ImVec2 size` and `ImGuiWheels::WheelOrientation`; pass
`ImVec2(0, 0)` to use the default horizontal or vertical size. The historical
global helpers remain as compatibility aliases. Use `SameLine()` for
side-by-side wheels, or place vertical wheels on separate lines:

```cpp
if (ImGui::BeginTable("wheels", 2, ImGuiTableFlags_SizingStretchSame)) {
    ImGui::TableSetupColumn("speed", ImGuiTableColumnFlags_WidthStretch, 1.6f);
    ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ani::ui::wheelFloat("Speed", &speed, 0.0f, 10.0f);
    ImGui::TableSetColumnIndex(1);
    ani::ui::wheelIntVertical("Level", &level, 1, 10);
    ImGui::EndTable();
}
```

### Knob widgets

Include `ani/ui/knob.h` (this selects `imgui-knobs`):

```cpp
#include "ani/ui/knob.h"

float gain = 4.2f;
int quality = 6;
ani::ui::knob("Gain", &gain, 0.0f, 10.0f, 0.05f, "%.2f",
              ImGuiKnobVariant_Wiper);
ani::ui::knobInt("Quality", &quality, 1, 10, 0.1f, "%d",
                 ImGuiKnobVariant_Stepped);
```

Drag a knob up or down to change the value. Variants include `Wiper`, `Tick`,
`Dot`, `Stepped`, `WiperOnly`, `WiperDot` and `Space`; see example 23.

### Spinners

Include `ani/ui/spinner.h` (this selects header-only `imgui-spinner`):

```cpp
#include "ani/ui/spinner.h"

const ImColor accent(0.42f, 0.78f, 0.98f, 1.0f);
const ImColor dim(0.24f, 0.28f, 0.38f, 1.0f);

ani::ui::SpinnerAng("ang", 24.0f, 4.0f, accent, dim, 2.8f);
ani::ui::SpinnerRainbow("rainbow", 24.0f, 4.0f, accent, 6.0f);
ani::ui::SpinnerBounceDots("bounce", 5.0f, 3.0f, accent, 2.8f, 3);
ani::ui::SpinnerMorphShape("morph", 20.0f, 4.0f, accent, 1.2f);
```

The header also provides a unified enum-based wrapper and loading row:

```cpp
ani::ui::spinner("dots", ani::ui::SpinnerType::Dots, accent);
static bool loading = true;
ani::ui::loading("loading", &loading, "Working...", accent);
```

Each call draws one animated spinner at the current cursor and advances from
ImGui's clock, so no state is required. See example 24.

### Search bar

Include `ani/ui/search.h` (this selects `imgui-search`; the engine creates and
destroys the ImSearch context with the ImGui context under
`ANI_FEATURE_SEARCH`):

```cpp
#include "ani/ui/search.h"

std::vector<std::string> items = {"Alpha", "Bravo", "Charlie"};
int selected = -1;
ani::ui::searchBar("Filter items", items, &selected);

nlohmann::json settings = {
    {"theme", "dark"},
    {"font_size", 18},
    {"touch_through", false},
};
std::string key;
std::string value;
if (ani::ui::searchBar("Filter settings", settings, &key, &value)) {
    // key / value selected from the JSON object
}
```

The first argument of `ani::ui::searchBar()` is the display name (also used for
the ImGui ID). The second argument accepts a `std::vector<std::string>` (or a
JSON array/string) or a JSON object. JSON objects render one row per entry as
`key : value`, search by key, and return the selected key/value once. The
low-level `ImSearch::BeginSearch`/`SearchBar`/`SearchableItem`/`EndSearch` API
remains available and is mirrored into `ani::ui::`. See example 25.

### File browser

Include `ani/ui/filebrowser.h` (this selects `imgui-filebrowser`):

```cpp
#include "ani/ui/filebrowser.h"

static ani::ui::ImGuiFileBrowser browser;

if (ImGui::Button("Browse...")) {
    ImGui::OpenPopup("Browse...");
}
auto mode = ani::ui::ImGuiFileBrowser::DialogMode::OPEN;
if (browser.showFileDialog("Browse...", mode, ImVec2(520.0f, 520.0f), "*.*")) {
    // browser.selected_fn, browser.selected_path
}
```

`OPEN` picks an existing file, `SAVE` enters a new file name and `SELECT`
(with empty `valid_types`) picks a folder. The last argument is a
comma-separated extension filter such as `".txt,.log,*.*"`. The dialog starts
in `/storage/emulated/0` (falling back to `/sdcard`, then the working
directory) like a file manager, and its navigation bar includes `<-` history
back, `->` history forward and clickable breadcrumb buttons. Call
`setInitialPath("/some/dir")` before opening to choose another start directory.
See example 26.

For the common "tap a button, get a file path" flow use the one-call helper,
which keeps the dialog state per button and owns the popup lifecycle:

```cpp
#include "ani/ui/filebrowser.h"

std::string path;
if (ani::ui::pickFile("Pick image", path, ".png,.jpg,.jpeg")) {
    // path is the selected file
}
```

`pickFile(buttonText, outPath, extensions, mode, startDir)` uses the first
argument as the visible Browse button and popup title, supports
`FileDialogMode::Open` (default), `Save` and `Folder`, and accepts an optional
starting directory such as `"/sdcard/Download"` (omit it to use the
`/storage/emulated/0` / `/sdcard` default). The advanced
`ani::ui::ImGuiFileBrowser` API above stays available for custom layouts.
Examples 16, 19 and 20 use `pickFile` to select runtime images, videos and audio
while keeping their manual path fields and embedded assets.

### Date pickers and date/time widgets

Include `ani/ui/datepicker.h` for the `ImGuiDatePicker` library
(`ani::ui::datePicker("##date", tm_value, true)` or
`ani::ui::datePickerEx("Date", tm_value, font, clamp, spacing)`, which wrap
`ImGui::DatePicker`/`DatePickerEx`), or `ani/ui/datepicker_emarti.h` for the
header-only `emarti` widget (`ani::ui::DatePicker picker("2026-12-29", 1);
picker.Show(); picker.GetDate()`). Both libraries are MIT, selected by their
wrapper header's `header=` metadata, and compile identically in CMake and AIDE.

`ani/ui/datetime.h` adds header-only custom widgets with no extra library:

```cpp
#include "ani/ui/datetime.h"

std::tm now = ani::ui::localNow();
ani::ui::analogClock("clock", now, 230.0f,
                     IM_COL32(110, 190, 250, 255), true); // show AM/PM
ani::ui::analogDate("date", now, 230.0f);
ani::ui::digitalDateTime("digital", now, false); // false = 12-hour AM/PM
```

`formatDigitalTime(tm, out, size, use24Hour = true)` formats either 24-hour
`HH:MM:SS` or 12-hour `hh:mm:ss AM/PM`; `analogClock` takes `showAmPm = true`
and `digitalDateTime` takes `use24Hour = true`, so the same AM/PM toggle in
example 27 drives all of them. It also provides `formatDigitalDate`,
`monthName` and `weekdayName`. `ani/ui/libs.h` includes every optional
`ani/ui/*.h` module at once without changing the lightweight `ani/ui.h`, and
exposes the included module registry as
`ani::ui::uiModules()` / `ani::ui::libs()` returning a
`std::vector<ani::ui::UiModule>`. See example 27.

### Terminal

```cpp
std::string ani::readTerminal();
bool ani::readTerminal(std::string &line);
void ani::writeTerminal(const std::string &text);
void ani::writeTerminal(const char *text);
```

`ani::readTerminal()` polls stdin without blocking and returns only complete lines.
The `bool` overload returns `false` when nothing is ready, so an empty line is
distinguishable from "no input". `ani::writeTerminal()` appends a newline and flushes
stdout immediately. See
[Terminal input, output and logs](#terminal-input-output-and-logs).

### Image helper

```cpp
void ani::showImage(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void ani::hideImage(const char *path);
void ani::closeImage(const char *path);
bool ani::imageVisible(const char *path);

namespace ani::image {
class Viewer {
public:
    Viewer(const char *path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    void show(bool visible = true); // show; show(false)/hide() turns it off
    void hide();
    void close();
    void draw();
    bool visible() const;
};
}
```

`separateWindow = false` draws the PNG or JPEG inline in the current ImGui
window; call `ani::showImage(..., false)` every frame while it should be visible.
`separateWindow = true` opens a persistent window titled `Image <file name>`
with titlebar minimize/collapse and close buttons; a single call from a button
click is enough because the engine draws it after `ui_main()`. Closing hides
the window even when `ani::showImage()` is called every frame. `ani::hideImage()`/
`ani::closeImage()` turn a free-function image off.

The class form keeps the path, size and visibility per object:

```cpp
static std::unique_ptr<ani::image::Viewer> img;

if (ImGui::Button("Open image")) {
    img = std::make_unique<ani::image::Viewer>("sample.png", 160.0f, 0.0f, true);
    img->show();          // separate window, drawn by the engine
}
if (ImGui::Button("Hide image")) {
    img->show(false);     // or img->hide()
}
```

Both dimensions zero uses the native size; one zero dimension preserves the
aspect ratio; two nonzero dimensions draw at that exact size.

- **CMake build:** prefers bytes embedded from `assets/images/` at build time
  (matched by full path, suffix at a directory boundary, or file name), then
  falls back to a runtime file on disk. A miss shows `not found: <name>`.
- **AIDE build:** decodes a runtime file. `path` is absolute or relative to the
  process working directory; a missing file shows `not found: <name>` and an
  invalid/unsupported file shows `cannot decode: <name>`.

The info line reads `WxH embedded` in CMake builds or `WxH file` in AIDE
builds. See [Image behavior](#images-and-video) for the full details.

### Video helper

```cpp
void ani::showVideo(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void ani::showVideoFile(const char *path, float height = 0.0f, float width = 0.0f,
                   bool separateWindow = false);
void ani::hideVideo(const char *path);
void ani::closeVideo(const char *path);
bool ani::videoVisible(const char *path);
void ani::setVideoVolume(const char *path, float volume);
float ani::videoVolume(const char *path);

namespace ani::video {
class Player {
public:
    Player(const char *path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void play();
    void pause();
    void toggle();
    void seekBy(double seconds);
    void seekTo(double seconds);
    void audioOn();
    void audioOff();
    void setVolume(float volume);
    float volume() const;
    void volumeUp(float step = 0.1f);
    void volumeDown(float step = 0.1f);
    bool audioEnabled() const;
    bool hasAudio() const;
    bool playing() const;
    double position() const;
    double duration() const;
};
}
```

Video drawing is capped to `ani::kMaxVideoWidth` (400 px) and
`ani::kMaxVideoHeight` (300 px) while preserving aspect ratio, so `0`/`0`
dimensions or large explicit sizes still open a compact window. Frames are
converted directly to that capped size with precomputed YUV tables/coordinate
maps and reused buffers, reducing CPU work and texture uploads on large files.

`showVideo`/`video::Player` decodes MP4 video with Android `MediaExtractor` +
`MediaCodec` and, when a supported audio track is present, decodes audio with
`MediaCodec` and plays PCM through OpenSL ES. No FFmpeg is linked. Views include
Play/Pause, `-10s`, `+10s` and Audio ON/OFF; separate windows use titlebar
minimize/collapse and close buttons (closing hides the window even if
`ani::showVideo()` is called every frame; use `ani::closeVideo()` to remove it). Seeking
is keyframe based, so `±10s` is approximate. H.264 in MP4 is the safest
video combination. Audio is optional: files without an audio track or with no
platform decoder stay video-only and show a `No audio` control.

```cpp
ani::showVideo("Lana-Del-Rey.mp4", 200.0f, 0.0f, true);
ani::showVideo("/data/local/tmp/clip.mp4", 200.0f, 0.0f, false);
ani::showVideoFile("/data/local/tmp/clip.mp4", 200.0f, 0.0f, false);
```

- **CMake build:** MP4 bytes from `assets/videos/` are embedded at build time.
  Existing readable regular files are preferred automatically; otherwise the
  embedded asset table is checked. `file:`/`path:` forces runtime-file lookup,
  while `asset:`/`embedded:` forces embedded lookup. On first embedded use the
  bytes are extracted to a temp file (`$TMPDIR`, executable directory, `/tmp`
  or `.`) for `MediaExtractor`.
- **AIDE build:** use an absolute or process-working-directory-relative runtime
  MP4 path. `ani::showVideoFile()` explicitly selects this path mode.

See [Video playback](#video-playback) for details and limits.

### Audio helper

```cpp
void ani::showAudio(const char *path, bool separateWindow = true);
void ani::hideAudio(const char *path);
void ani::closeAudio(const char *path);
bool ani::audioVisible(const char *path);
void ani::setAudioVolume(const char *path, float volume);
float ani::audioVolume(const char *path);

namespace ani::audio {
class Player {
public:
    Player(const char *path, bool separateWindow = true);
    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void releaseResources();
    void draw();
    void audioOn();
    void audioOff();
    void toggle();
    void pause();
    void resume();
    bool paused() const;
    void seekBy(double seconds);
    void seekTo(double seconds);
    void setVolume(float volume);
    float volume() const;
    void volumeUp(float step = 0.1f);
    void volumeDown(float step = 0.1f);
    bool visible() const;
    bool opened() const;
    bool playing() const;
    bool separateWindow() const;
    bool audioEnabled() const;
    double position() const;
    double duration() const;
    const std::string &path() const;
    const char *error() const;
};
}
```

`audio.h` is separate from video and supports **MP3 only** (`audio/mpeg` or
`audio/mp3`). Android `MediaExtractor` reads the file, `MediaCodec` decodes PCM
and OpenSL ES plays it; no FFmpeg is linked. The player window shows
position/duration and controls **Play/Pause**, **-10s**, **+10s** and
**Audio ON/OFF**. Play/Pause keeps the decoder and OpenSL ES output open while
pausing/resuming playback; OFF releases the decoder and audio output and ON
reopens and restarts from the beginning. `-10s`/`+10s` seek by repositioning
the extractor, flushing the decoder and restarting the OpenSL queue at the new
position (MP3-frame approximate). A separate window uses titlebar
minimize/collapse and close buttons (closing hides the window even if
`ani::showAudio()` is called every frame; use `ani::closeAudio()` to remove it).
`ani::showAudio(path)` opens the persistent separate window; `ani::showAudio(path, false)`
draws inline each call. CMake embeds `assets/audio/*.mp3` through
`cmake/embed_audio.cmake` up to `ANI_AUDIO_MAX_BYTES` (default 16 MiB; larger
files are skipped with a warning and loaded as runtime files), extracts embedded
bytes to a temp file, and accepts basenames such as `Lana-Del-Rey.mp3`; existing
readable runtime files are preferred, `file:`/`path:` force runtime lookup and
`asset:`/`embedded:` force embedded lookup. AIDE reads runtime MP3 files only.

```cpp
ani::showAudio("/data/local/tmp/song.mp3");
ani::showAudio("/data/local/tmp/song.mp3", false);
ani::hideAudio("/data/local/tmp/song.mp3");
ani::closeAudio("/data/local/tmp/song.mp3");
```

### System volume helper

`ani/volume.h` selects the opt-in `volume` feature (`src/ani/volume.cpp`) and
controls the Android media stream through
`cmd media_session volume --stream 3 --get/--set` (with a `media volume`
fallback). Volumes are percentages in the 1–100 range (`ani::kMinVolume`,
`ani::kMaxVolume`); values passed to `ani::setVolume()` are clamped and mapped
to the device's volume steps.

```cpp
#include "ani/volume.h"

int current = ani::getVolume();   // 1-100, or 0 on failure
bool ok = ani::setVolume(60);     // clamped to 1-100
```

See example `29_volume_demo.cpp` for a slider, Refresh and Set controls.

### Memory

```cpp
KittyMemoryEx::mem();
KittyMemoryEx::asmPatch(address, "mov x0, #0\nret");
KittyMemoryEx::hexPatch(address, "1F 20 03 D5");
KittyMemoryEx::bytesPatch(address, data, size);
KittyMemoryEx::patchWithAsm(address, code);
```

`KittyMemoryEx::mem()` returns the shared `KittyMemoryMgr&` for the current
process. It is initialized lazily once with `getpid()`, `EK_MEM_OP_SYSCALL` and
memory-patch support enabled, logging `KittyMemoryEx initialized for pid <pid>`.
The patch helpers call it internally; use it directly for custom reads or ELF
scanning. `patchWithAsm()` assembles with Keystone and applies the patch in one
call. `MemoryPatch` is the KittyMemoryEx class, so `isValid()`, `Modify()`,
`Restore()`, `get_PatchSize()`, `get_TargetAddress()`, `get_CurrBytes()`,
`get_OrigBytes()` and `get_PatchBytes()` are available.

Assembly helpers use the prebuilt Keystone archive and headers in
`libs/keystone`. Both CMake and AIDE link the archive for the target ABI, so
`patchWithAsm()` works out of the box.

`ani/memory.h` also includes `unityscan`, an external Unity IL2CPP heap scanner
and method invoker for rooted devices. It resolves a class (including structs,
strings, primitives and enums) to an `Il2CppClass*` through
`global-metadata.dat` (or a magic-tagged metadata buffer in heap memory), then
scans writable heap maps in chunks for object pointers that start with that
class pointer. Class lookups stop at the first validated match and
`findObject()` stops at the first accepted object. `unityscan::Scanner`
provides `findClass()`, `findObjects()`, `findObject()`, `read<T>()`,
`readValue()`, `write()`, `refresh()`, `findMetadataStrings()`, plus method
invocation and value APIs: `findMethod()` (by argument count or parameter type
names), `invoke<T>()`/`invoke()`/`invokeVoid()`, `unbox<T>()`, `resolveIcall()`,
`allocRemote()`/`freeRemote()`, `makeValueArg<T>()`, `newString()`,
`newArray()`, `readString()`, `readArray<T>()`, `readList<T>()`,
`readListSize()`, `isValidList()`, `isAliveObject()` and `getStaticField<T>()`.
Invocation calls target `libil2cpp.so` functions (`il2cpp_runtime_invoke`,
`il2cpp_object_unbox`, `il2cpp_class_get_method_from_name`,
`il2cpp_resolve_icall`, string/array/field helpers) through cached symbols and
ptrace remote calls. Pass `&value` target addresses for value types (normally
`makeValueArg<T>`), object pointers for references, `newString()` for strings
and `newArray()` for arrays; exceptions return failure. Example 21
(`21_unityscan_scanner.cpp`) wraps the attach/scan/read API and method/value
APIs in a menu: attach by process name or PID, refresh maps, find a class,
inspect metadata strings, scan first or all objects with an optional field
filter, read/write an `int32` static or instance field at an editable hex
offset, and use collapsible sections for `findMethod()` (argc or parameter
types), `invoke<T>()`/raw `invoke()`/`invokeVoid()`/`unbox()`, float arguments
through `makeValueArg()`, `getStaticField()`, `newString()`/`readString()`,
`newArray()`/`readArray()`, and `resolveIcall()`. An expandable guide lists the
exact `unityscan` calls used by the controls. Its AIDE project is
`AIDE/jni/example/21_unityscan_scanner`. See
[docs.md, section 5.12](docs.md#512-unity-il2cpp-heap-scanner-unityscan) for the
API table, complete invocation example, argument rules and limits.

### Keyboard

Tapping directly inside a text field opens the on-screen keyboard at the bottom
of the screen while `io.WantTextInput` is active; tapping only its label does not
focus it. `ani::virtualKeyboard()` is called by the engine after `ui_main()` and
draws on the foreground list, so you do not call it yourself.

The keyboard has four rows: three rows of letters or symbols/numbers, plus a
bottom row with `?123`, `Shift`, `<`, `>`, `space`, backspace and `Enter`.
`?123` toggles between the letter page and the symbol/number page, and `Shift`
toggles uppercase letters on the letter page and shifted symbols on the symbol
page (it resets after a character or a layout switch). `<`/`>` move the
cursor, `space` inserts a space, backspace deletes and `Enter` confirms.

Characters are sent through `ImGuiIO::AddInputCharactersUTF8`; special keys go
through ImGui key events. A physical keyboard is mapped independently from evdev
(Linux key codes to ImGui keys/characters), with left/right Shift producing
uppercase letters and shifted symbols such as `!@#$%^&*()`. Function keys and
arbitrary international layouts are not mapped.

Holding the on-screen backspace key deletes immediately, waits 450 ms, then
deletes again every 35 ms until the finger is released or moves away. Moving off
the key cancels the repeat immediately.

### Overlay and ESP drawing

Draw directly over the app with `ImGui::GetForegroundDrawList()` (above windows)
or `ImGui::GetBackgroundDrawList()` (behind windows). Coordinates are surface
pixels from the top-left of the overlay; use `ani::screenWidth()` /
`ani::screenHeight()` instead of hard-coding a resolution.

```cpp
ImDrawList *draw = ImGui::GetForegroundDrawList();
draw->AddRect(ImVec2(120, 300), ImVec2(260, 520), IM_COL32(0, 255, 120, 255), 0, 0, 2);
draw->AddLine(ImVec2(190, 520), ImVec2(190, 410), IM_COL32(255, 220, 0, 255), 2);
draw->AddCircle(ImVec2(190, 410), 8.0f, IM_COL32(255, 220, 0, 255), 16, 2.0f);
draw->AddText(ImVec2(120, 276), IM_COL32_WHITE, "target 42 m");
```

`AddLine`, `AddRect`, `AddRectFilled`, `AddCircle`, `AddCircleFilled`,
`AddTriangleFilled`, `AddPolyline` and `AddText` all draw immediately for the
current frame. See
[docs.md, section 4.9](docs.md#49-drawing-overlays-and-esp) for the API table.

> [!WARNING]
> Do not use `ImGui::GetIO().MouseDown[0]` as a raw "finger is down" or "player
> is firing" signal. The engine maps multi-touch evdev input to ImGui's single
> logical mouse: touches on the keyboard are consumed as keyboard gestures,
> passthrough touches are still visible to ImGui, and menu clicks set the button.
> Use the target app's state or your own touch state for overlay logic.

---

## HTTP and HTTPS

`ani/http.h` provides a cpr-like HTTP/1.1 client (`ani/net.h` is a compatibility
wrapper that includes it). `http://` and `https://` URLs use the same calls, and
redirects are followed automatically (up to five hops):

```cpp
ani::http::Response r = ani::http::get(url, headers);
ani::http::Response r = ani::http::post(url, body, headers);
ani::http::Response r = ani::http::put(url, body, headers);
ani::http::Response r = ani::http::patch(url, body, headers);
ani::http::Response r = ani::http::del(url, headers);
ani::http::Response r = ani::http::head(url, headers);
ani::http::Response r = ani::http::request("GET", url, body, headers, 15000);

r.status;        // HTTP status, 0 on connection or TLS failure
r.headers;       // lower-case response header map
r.body;          // raw response body
r.error;         // connection/TLS/parse error text, empty when none was recorded
r.ok();          // 2xx status
nlohmann::json j = r.json(); // parsed body, or {} if the body is not JSON
```

`r.json()` never throws on invalid JSON; it returns an empty object. Inspect
`r.body` when you need the raw response. Check both `r.error` and `r.ok()` (or
`r.status`) for request success.

> [!NOTE]
> **HTTPS is real TLS, not a placeholder.** It uses mbedTLS 2.28.10 (TLS 1.2 is
> the maximum; TLS 1.3 is not supported) with X.509 chain verification, SNI and
> host-name matching. The client loads the Android system CA store and also a
> Mozilla CA bundle embedded into the binary at build time by CMake when the
> target's include graph selects HTTP, so verification works even when the system
> store is unreadable. AIDE builds do not embed the bundle and use the system
> store only. A failed certificate check fills `r.error` and returns no body.

The synchronous calls run on the calling thread and block it for each attempt.
For non-blocking UI work, use `getAsync()`, `postAsync()`, the other method
variants or callback overloads. Task results are collected on the ImGui/main
thread; no network object or response is touched directly from the worker.
The transport supports chunked responses, `Content-Length` and redirects, but
not HTTP/2, cookies, proxies or streaming. Each attempt or redirect can block
for up to `timeout_ms` (10 seconds by default).

```cpp
ani::http::Response r =
    ani::http::post("https://httpbin.org/anything",
                    R"({"name":"imgui","value":42})",
                    {{"Content-Type", "application/json"}});
if (!r.error.empty()) {
    ani::LOGE("request failed: %s", r.error.c_str());
} else {
    ani::LOGI("HTTP %d, %zu bytes", r.status, r.body.size());
}
```

Asynchronous HTTP:

```cpp
ani::async::Task<ani::http::Response> task =
    ani::http::getAsync("https://httpbin.org/anything");

if (task.ready()) {
    ani::http::Response response;
    if (task.take(response)) {
        // response is available on the render/main thread
    }
    task.reset();
}

// Callback form; callback runs on the render/main thread:
ani::http::getAsync("https://httpbin.org/anything",
                    [](ani::http::Response response) {
                        // handle response
                    });
```

`13_http_rest.cpp` exercises GET, POST, PUT, PATCH and DELETE against
`https://httpbin.org/anything` on the device. Certificate details, supported
features and troubleshooting are in
**[docs.md, section 7](docs.md#7-https-and-certificates)**.

---

## Images and video

The image helper is location-aware while keeping the same `ani::showImage()`
signature with the added `separateWindow` flag:
`ani::showImage(path, height, width, separateWindow)`.

### CMake builds: bytes embedded at build time

Put PNG or JPEG files in `assets/images/` and rebuild. The CMake step
`cmake/embed_images.cmake` converts them into C++ byte arrays in
`build/<abi>/generated/embedded_images.cpp`, which is compiled and linked only
into executables whose include graph selects the `images` library
(`ani/images.h` or `ani/ani.h`). A UI-only workspace does not run the embed step
or compile `libs/images/images.cpp`.

```text
assets/images/*.png|jpg|jpeg  ->  embedded_images.cpp  ->  ani::showImage("sample.png", h, w, true)
```

At runtime `ani::showImage()` first finds embedded images by full path,
directory-boundary path suffix or file name, decodes the embedded bytes with
stb_image and uploads one cached OpenGL texture. If no embedded match exists it
falls back to opening the path as a runtime PNG/JPEG file, so files picked from
device storage work in both CMake and AIDE builds (examples 16). With
`separateWindow = false` it draws inside the current window; with `true` it
opens an auto-sized `Image <file name>` window with titlebar minimize/collapse
and close buttons (closing hides the window even if `ani::showImage()` is called
every frame). Embedded images keep working even if the original files are
deleted or moved. A miss shows `not found: <path>`; the info line reads
`WxH embedded` for embedded images or `WxH file` for runtime files.

### AIDE builds: runtime image files

AIDE/ndk-build does not run the embed step (`ANI_HAS_EMBEDDED_IMAGES` stays
undefined). Its feature scan still selects the metadata-backed `images` library
(`libs/images/images.cpp` and stb_image) only when the source includes
`ani/images.h` (or the umbrella header). The same `ani::showImage()` call loads a
PNG or JPEG file from disk with stb_image:

- `path` is an absolute path or a path relative to the process working
  directory. Use an absolute path or launch from the image folder.
- A missing/unreadable file shows `not found: <file name>`; an invalid or
  unsupported file shows `cannot decode: <file name>`.
- Successful textures are cached by path. The info line reads `WxH file`.
- The process needs read access to the file (run as root as usual). The cache
  and placement list are cleared on surface recreation, so the file must exist
  again when the image is next drawn.

| `height` | `width` | Result |
| :---: | :---: | --- |
| `0` | `0` | native pixel size |
| `> 0` | `0` | height fixed, aspect ratio kept |
| `0` | `> 0` | width fixed, aspect ratio kept |
| `> 0` | `> 0` | exact size |

Only `.png`, `.jpg` and `.jpeg` are indexed by CMake, and only PNG/JPEG are
supported by stb_image at runtime. Inline images (`separateWindow = false`) must
be called every frame while visible; separate windows persist after one call
and close from their titlebar close button, `ani::hideImage(path)` or
`ani::closeImage(path)`.
The same controls are available per object through `ani::image::Viewer`
(`show()`, `show(false)`, `hide()`, `close()`). Textures are released when the
surface is re-created by `ani::blockSS()` or a display size/rotation change. See
[docs.md, section 8](docs.md#8-images-and-video) for both flows.

---

## Video playback

MP4 video uses Android's built-in `MediaExtractor` and `MediaCodec`
(`libmediandk`). Supported audio tracks are decoded with `MediaCodec` and played
through OpenSL ES (`libOpenSLES`); no FFmpeg or bundled decoder is linked.

```cpp
ani::showVideo("Lana-Del-Rey.mp4", 200.0f, 0.0f, true);
ani::showVideo("Lana-Del-Rey.mp4", 200.0f, 0.0f, false);
ani::showVideoFile("/data/local/tmp/clip.mp4", 200.0f, 0.0f, false);
ani::hideVideo("Lana-Del-Rey.mp4");
ani::closeVideo("Lana-Del-Rey.mp4");

ani::video::Player player("/data/local/tmp/clip.mp4", 200.0f, 0.0f, true);
player.audioOff();
player.audioOn();
```

Every view has **Play/Pause**, **-10s**, **+10s** and **Audio ON/OFF** controls;
separate windows use titlebar minimize/collapse and close buttons (close hides
and stays closed even if `ani::showVideo()` is called every frame; `ani::hideVideo()`/
`ani::closeVideo()` control it programmatically). Audio can also be toggled with
`Player::audioOn()` and `audioOff()`, and queried with `audioEnabled()` and
`hasAudio()`. Audio decoding is optional: no/unsupported audio track leaves the
video playing silently and displays `No audio`. OpenSL ES follows play/pause;
seeks reset the audio decoder and resume it at the new position. Seeking uses
`MediaExtractor_seekTo(..., PREVIOUS_SYNC)` then decodes forward, so `±10s` is
approximate. The class also provides `show()`, `show(false)`, `play()`,
`pause()`, `toggle()`, `seekBy(seconds)`, `seekTo(seconds)` and `close()`.

- **CMake build:** MP4 files in `assets/videos/` are converted by
  `cmake/embed_videos.cmake` into `build/<abi>/generated/embedded_videos.cpp`.
  `ANI_VIDEO_MAX_BYTES` (default `16777216`, 16 MiB) caps embedding: larger MP4
  files are skipped with a warning and must be loaded as runtime files (for
  example with `ani::showVideoFile()` or a `file:` prefix). Existing readable regular
  files are preferred automatically. Prefix a path
  with `file:`/`path:` to force runtime lookup, or `asset:`/`embedded:` to force
  lookup in the embedded table. `ani::showVideoFile(path, ...)` is a runtime-file
  wrapper. Embedded bytes are written to a temp file (`$TMPDIR`, executable
  directory, `/tmp` or `.`) for `MediaExtractor`. The embed target checks asset
  size and timestamps on every build, so adding, removing or replacing a file
  refreshes `embedded_videos.cpp` without a clean build. `Lana-Del-Rey.mp4` is
  the default CMake asset. Errors distinguish `not found`, `video file not
  found` and `not embedded`.
  **Embedding has a hard cap; large runtime files are not guaranteed to
  render smoothly:** `ANI_VIDEO_MAX_BYTES` (default 16 MiB = 16,777,216 bytes)
  is an embed cutoff only. MP4s above it are never embedded and are skipped at
  build time with a warning; raising the cap embeds more bytes and grows the
  binary. Runtime files may be larger than 16 MiB, but very large,
  high-resolution or high-bitrate clips can lag/stutter, drop frames, exhaust
  decoder/memory resources, or fail to open/render depending on the device.
  Keep runtime clips reasonably sized and encoded (H.264/AAC MP4, moderate
  resolution/bitrate) for reliable playback. The 1280-edge / 1280x720 output
  cap limits converted frames, it does not guarantee that any large input will
  render smoothly.
- **AIDE build:** use an absolute or process-working-directory-relative runtime
  MP4 path; `ani::showVideoFile()` makes runtime lookup explicit.

H.264-in-MP4 is the safest video combination. The decoder accepts common YUV420
layouts; unusual formats show `unsupported video frame format`. Frame upload is
done on the render thread and reopened after surface recreation. Decode/target
size follows the requested `height`/`width` and is capped at a 1280-pixel edge
and 1280x720 pixels; YUV-to-RGBA conversion downscales directly, each frame
decodes at most two pending buffers, and stale frames behind the playback
position are dropped. See [docs.md, section 5.13](docs.md#513-video-player) for
full details and limits.

---

## Audio playback

`audio.h` is a standalone MP3-only helper separate from video. CMake embeds
`assets/audio/*.mp3` and accepts basenames (`Lana-Del-Rey.mp3` by default);
both builds also load runtime files via `ani::showAudio(path, separateWindow)`:

```cpp
ani::showAudio("Lana-Del-Rey.mp3");                // CMake embedded asset, separate window
ani::showAudio("/data/local/tmp/song.mp3", false); // runtime file, inline controls
ani::hideAudio("Lana-Del-Rey.mp3");
ani::closeAudio("Lana-Del-Rey.mp3");
```

The separate window shows position/duration and **Play/Pause**, **-10s**,
**+10s** and **Audio ON/OFF** controls, with titlebar minimize/collapse and
close buttons; close hides it even if `ani::showAudio()` is called every frame,
while `ani::hideAudio()`/`ani::closeAudio()` control it programmatically. Play/Pause
pauses or resumes the OpenSL ES queue without releasing the decoder or output.
`-10s`/`+10s` seek with `AMediaExtractor_seekTo(..., CLOSEST_SYNC)`, flush the
audio codec and restart the queue from the new position (MP3-frame approximate).
OFF releases the decoder and OpenSL ES output, ON reopens the file and restarts
playback. `ani::audio::Player` exposes `show()`, `hide()`, `close()`,
`audioOn()`, `audioOff()`, `toggle()`, `pause()`, `resume()`, `paused()`,
`seekBy(seconds)`, `seekTo(seconds)`, `audioEnabled()`, `playing()` and
`position()`/`duration()` for C++ code. MP3 is detected as
`audio/mpeg` or `audio/mp3`; other formats show an error. CMake uses
`cmake/embed_audio.cmake` and `ANI_AUDIO_MAX_BYTES` (default 16 MiB; larger MP3s
are skipped with a warning and loaded as runtime files), materializes embedded
bytes to a temp file, auto-detects existing readable files or
`assets/audio/<basename>`, and supports `file:`/`path:` and `asset:`/`embedded:`
lookup prefixes. The embed target refreshes `embedded_audio.cpp` when assets
change without a clean build. AIDE builds use runtime MP3 files only.
`resetAudios()` releases resources on surface recreation. Example 20
demonstrates the UI. See [docs.md, section 5.14](docs.md#514-audio-player)
for details.

---

## Fonts and languages

`ani/font.h` adds a small font registry on top of Dear ImGui. Six bundled Noto
fonts live in `assets/fonts/` (about 20 MB total, SIL OFL 1.1, see
`assets/fonts/OFL.txt`) and are named in the root `FontList.txt` registry
(`name = assets/fonts/file`). CMake embeds only the fonts a target asks for;
AIDE/ndk-build loads them at runtime from the project root or other search
paths.

```cpp
#include "ani/font.h"
#include "ani/ui.h"

ImFont *f = ani::font::get("bangla");
if (f) {
    ImGui::PushFont(f, 0.0f);
    ImGui::Text("বাংলা sample");
    ImGui::PopFont();
}
```

`ani::font::init()` is optional and idempotent; `ani::font::get(name)` calls it
lazily and returns a cached `ImFont*`, or `nullptr` when the font cannot be
loaded. `PushFont(f, 0.0f)` keeps the current font size; pass an explicit size
if you want a different one. The cache is cleared when the surface/ImGui
context is recreated, and `ani::font::get()` adds fonts on demand through
ImGui 1.93's dynamic font atlas, so no `ImFontAtlas::Build()` call is needed.

| Alias | Font file | Face |
| --- | --- | --- |
| `latin`, `cyrillic`, `russian`, `turkish` | `NotoSans-Regular.ttf` | 0 |
| `bangla`, `bengali` | `NotoSansBengali-Regular.ttf` | 0 |
| `hindi`, `devanagari` | `NotoSansDevanagari-Regular.ttf` | 0 |
| `arabic` | `NotoSansArabic-Regular.ttf` | 0 |
| `urdu` | `NotoNastaliqUrdu-Regular.ttf` | 0 |
| `cjk`, `japanese` | `NotoSansCJK-Regular.ttc` | 0 (JP) |
| `chinese` | `NotoSansCJK-Regular.ttc` | 2 (SC) |
| `korean` | `NotoSansCJK-Regular.ttc` | 1 (KR) |

`FontList.txt` at the project root is the human-editable registry. Each
non-comment line has the form `name = assets/fonts/file` (lines starting with
`#` are ignored); the bundled aliases above are listed there, and
`make font-add`, `make font-rename` and `make font-remove` keep custom entries
in sync.

Names are trimmed and case-insensitive. `get(name)` returns a cached `ImFont*`
and tries an embedded blob first (CMake builds only), then runtime lookup:
a name containing `/` is opened directly when readable (otherwise resolved like
a listed path); a name in `FontList.txt` resolves its path against the
project root, working directory, the executable directory and its ancestors,
and `/data/local/tmp` (both `assets/fonts/...` and `assets/font/...` spellings
are accepted); built-in aliases, file names and stems (`myfont`, `myfont.ttf`)
are matched case-insensitively in `assets/fonts/`, `assets/font/`, `fonts/`,
`/data/local/tmp/assets/fonts`, `/data/local/tmp/fonts` and `/system/fonts`.

**Readable sizing.** The runtime font loader reads each font's `head`/`hhea`
metrics (including the selected TTC face) and sets
`ImFontConfig::ExtraSizeScale` for tall-metric scripts: fonts whose
ascender-to-descender height exceeds 1.6 em are scaled by `ratio / 1.15`,
capped at 2.5, while near-Latin fonts (including the CJK face) stay at 1.0.
This makes Arabic and Urdu visually match the Latin size instead of rendering
tiny. ImGui's baked ascent/descent no longer double-applies this scale, shaped
text uses the scaled line height, and the default base font size scales with
the shorter display edge with a 24 px minimum.

### CMake embedding

The `font` feature is selected when the target source or its local includes
`ani/font.h` (directly or through `ani/ani.h`). Including it compiles the font
runtime layer, shaping code, HarfBuzz and bidi. Once selected, CMake scans the
target source and its local includes for **literal** calls such as
`ani::font::get("bangla")` to choose which font files are embedded. Only fonts
referenced that way are embedded: a target that only calls `get("latin")`
embeds just `NotoSans-Regular.ttf` (aliases share one blob), while a target
with no literal calls (for example only dynamic `get(name)` calls) compiles the
font runtime layer and embeds no font files. The
generated registry and assembly blob live under
`build/<abi>/generated/fonts_<target>.{cpp,S}` (examples use
`build/<abi>/examples-build/generated/`). `scripts/font_map.py` resolves literal
names through `FontList.txt` before falling back to the built-in alias table.
`FontList.txt` and the font files are build dependencies, so changing a registry
entry or running `make font-add` updates the embedded blobs on the next build.
Font files larger than `ANI_FONT_MAX_BYTES` (default 32 MiB) are skipped with a
warning and can still be loaded at runtime. Dynamic names such as
`get(variable)` cannot be detected by the build scan; either use a literal call
or load the file at runtime.

### AIDE runtime files

**AIDE/ndk-build does not embed fonts** (`ANI_HAS_EMBEDDED_FONTS` stays
undefined and no font blob is generated). Including `ani/font.h` (directly or
through `ani/ani.h`) selects the `font` feature and compiles and links
`src/ani/font.cpp`, `src/ani/shaping.cpp`, HarfBuzz and bidi. Both build systems
compile the project root into `ANI_PROJECT_ROOT_PATH` (`$(PROJECT_ROOT)` in
`AIDE/jni/Android.mk`, `${ANI_ROOT}` in CMake), so runtime lookup finds the
project's `FontList.txt` and `assets/fonts/` first, even when the binary is
launched from another working directory. Further candidate roots are the
current directory, the executable directory and up to eight ancestor
directories, and `/data/local/tmp`; bundled alias files are also looked up in
`/data/local/tmp/assets/fonts`, `/data/local/tmp/fonts` and `/system/fonts`.
An absolute path (or any name containing `/`) is opened directly.

In AIDE, `FontList.txt` and font files are read at runtime, so `make font-add`,
`make font-rename` and `make font-remove` take effect after restarting the
binary (or recreating the surface to clear the font cache) without rebuilding.
If the project is moved or only the binary is copied to the device, push the
files or run from a folder that contains `assets/fonts/`:

```sh
adb push FontList.txt /data/local/tmp/
adb push assets/fonts /data/local/tmp/assets/
```

Missing names log `font: not found: <name>` and return `nullptr`. Aliases use
the same basename lookup, so the bundled Noto files work in AIDE when those
files are present on the device.

### Add or change a custom font

```sh
make font-add path/to/MyFont.ttf                  # assets/fonts/myfont.ttf
make font-add path/to/MyFont.ttf NAME=display     # assets/fonts/display.ttf
make font-add path/to/MyFont.ttf NAME=display FORCE=1
make font-rename display display2                 # rename file + FontList.txt entry
make font-remove display2                         # drop entry + unused file
```

`make font-add` validates the extension (`.ttf`, `.otf`, `.ttc`) and the file
header, lowercases the name, rejects built-in alias names, copies the file to
`assets/fonts/`, updates `FontList.txt`, and refuses to overwrite without
`FORCE=1`. `make font-rename OLD NEW` renames the custom file and its registry
entry; `make font-remove NAME` removes the entry and deletes the file only when
no other entry references it. Built-in Noto aliases and files are protected.
Then call `ani::font::get("display")` with a literal string in CMake so the next
build embeds it; AIDE reads the new entry and file from the project root at
runtime. Custom names may use letters, digits, `_` and `-`. Example 22
(`examples/22_font_languages.cpp`) demonstrates the aliases, a language
dropdown and the runtime font name field.

> [!IMPORTANT]
> The `font` feature bundles HarfBuzz 15.2.0 and the MIT `bidi` library and
> hooks ImGui's text measure, word-wrap and render paths for complex-script
> and right-to-left strings. Bangla, Devanagari, Arabic and Urdu conjuncts,
> ligatures, marks and bidi runs are shaped before drawing; plain Latin,
> Cyrillic and CJK text stays on ImGui's fast path. Each bundled alias loads
> one Noto file, so scripts not present in that file use ImGui's fallback glyph
> until a merged source is added. `InputText` renders shaped text; byte-level
> cursor movement and editing still follow UTF-8 code points.

See [docs.md, section 5.15](docs.md#515-fonts-and-languages-font) for the API
reference and workflow.

---

## Terminal input, output and logs

`ani::readTerminal()` and `ani::writeTerminal()` always use the real process terminal
(stdin/stdout), never an ImGui window. They work through `adb shell`, Termux and
the MT Manager terminal.

```sh
adb shell
su
cd /data/local/tmp
./android-native-imgui
```

Type in that shell and `ani::readTerminal()` receives complete lines; anything passed
to `ani::writeTerminal()` appears in the same shell. Pipes also work:

```sh
printf 'first\nsecond\n' | ./example_16_image_terminal
```

By design the engine does not flood the terminal. You get output from two
independent sources:

1. `ani::LOGI()` / `ani::LOGW()` / `ani::LOGE()` / `ani::LOGD()` in your code — always printed.
2. `ani::debug(true)` or `ANI_DEBUG=1` — mirrors the engine's automatic logs.

`16_image_terminal.cpp` demonstrates both directions, all four log levels and
the embedded samples. Run it from an interactive shell to see the terminal side.

---

## Libraries

Vendored sources live in `libs/` and `core/`. Libraries have a `.txt`
metadata file with their path, build rule, include directories and dependencies.
`libs/examplelibs/examplelibs.txt` is the complete in-tree example. Metadata has
no Git repository, branch, commit or auto-update fields. `make check` prints
every library's build rule and status, and fails when metadata or generated
wiring no longer matches the files on disk (for example after a library folder
was deleted without `libs/remove.sh`).

Adding or removing a library does not require editing `CMakeLists.txt`,
`AIDE/jni/Android.mk`, workspace or example build files. Add a metadata file
and run the installer; it regenerates `libs/libraries.cmake` (used by CMake for
workspaces and examples) and `libs/libraries.mk` (included by the canonical
AIDE module for AIDE Plus, workspace and every AIDE example). Both build
systems then scan each executable's include graph with `scripts/features.py`
and compile/link only libraries reached by that source, including their
`depends=` chain; header-only libraries add an include directory only:

```sh
cd libs
./install.sh mylib/mylib.txt   # register a library whose files are already in libs/mylib
./remove.sh mylib              # unregister and delete it (also accepts mylib/mylib.txt)
```

`install.sh` and `remove.sh` regenerate the build wiring and copy the updated
AIDE module into every example project through `scripts/sync_aide_examples.sh`.
Removing a library that another library depends on is refused.

To **update an existing library**, edit its sources, public headers and
`libs/<name>/<name>.txt` metadata in place. Keep `sources=` relative to `path=`
and `includes=` relative to the repository root. If you add/remove files matched
by `sources=` or change metadata keys, rerun
`cd libs && ./install.sh <name>/<name>.txt` so the generated CMake/AIDE wiring
is refreshed; if only content changes, rebuild directly. Never hand-edit
`libs/libraries.cmake`, `libs/libraries.mk`, `CMakeLists.txt` or
`AIDE/jni/Android.mk` to wire a library; run `make check` and a real build
(`make main`, `make all` or `make aide`) afterward.

| Library | Location | Build rule |
| --- | --- | --- |
| Dear ImGui | `core/imgui` | built into the engine |
| native surface | `core/native_surface` | built into the engine |
| KittyMemoryEx | `libs/kittymemoryex` | source glob, depends on Keystone |
| Keystone | `libs/keystone` | prebuilt archives + public headers |
| mbedTLS | `libs/mbedtls` | static source build (2.28.10) |
| ImGui Notify | `libs/imgui-notify` | header only, selected by `ani/ui/notify.h` |
| ImGui Toggle | `libs/imgui-toggle` | source glob, selected by `ani/ui/toggle.h` |
| ImGui Wheels | `libs/imgui-wheels` | source glob, selected by `ani/ui/wheel.h` |
| ImGui Knobs | `libs/imgui-knobs` | source glob, selected by `ani/ui/knob.h` |
| ImGui Spinner | `libs/imgui-spinner` | header only, selected by `ani/ui/spinner.h` |
| ImGui Search | `libs/imgui-search` | source glob, selected by `ani/ui/search.h` |
| ImGui FileBrowser | `libs/imgui-filebrowser` | source glob, selected by `ani/ui/filebrowser.h` |
| ImGui DatePicker | `libs/imgui-datepicker` | source glob, selected by `ani/ui/datepicker.h` |
| emarti DatePicker | `libs/imgui-datepicker-emarti` | header only, selected by `ani/ui/datepicker_emarti.h` |
| nlohmann/json | `libs/nlohmann` | header only |
| ani HTTP | `libs/http` | built into the engine (`src/ani/net.cpp`) |
| ani Images (`images`) | `libs/images` | source glob + stb_image (`libs/images/stb`) |
| ani Video (`video`) | `libs/video` | source glob |
| ani Audio (`audio`) | `libs/audio` | source glob |
| Example Libs (`examplelibs`) | `libs/examplelibs` | source glob + public header, demo for example 18 |
| Unity Scan (`unityscan`) | `libs/unityscan` | source glob, depends on KittyMemoryEx |
| HarfBuzz | `libs/harfbuzz` | source-static amalgamation (15.2.0, Old MIT), selected by `font` |
| bidi | `libs/bidi` | source-static Unicode bidi library (MIT), selected by `font` |

A source that includes `nlohmann/json.hpp` directly gets only the header-only
nlohmann include root; including `ani/config.h` selects nlohmann plus
`config.cpp`/`crypto.cpp`; including `ani/http.h` selects HTTP, mbedTLS, certs
and nlohmann; including `ani/memory.h` selects KittyMemoryEx, Keystone and
`unityscan`; including `ani/ui/search.h` selects `imgui-search` and the
header-only `nlohmann` root for its JSON-object `searchBar()` overload;
including `ani/ui/notify.h`, `ani/ui/toggle.h`,
`ani/ui/wheel.h`, `ani/ui/knob.h`, `ani/ui/spinner.h`, `ani/ui/search.h`,
`ani/ui/filebrowser.h`, `ani/ui/datepicker.h` or `ani/ui/datepicker_emarti.h`
selects the `imgui_notify`, `imgui_toggle`, `imgui_wheels`, `imgui_knobs`,
`imgui_spinner`, `imgui_search`, `imgui_filebrowser`, `imgui_datepicker` or
`imgui_datepicker_emarti` library via its `header=` metadata entry; including
`ani/images.h`,
`ani/video.h` or `ani/audio.h` selects its metadata library under `libs/`;
including `examplelibs/examplelibs.h` selects `examplelibs.cpp`. Including
`ani/font.h` selects `font.cpp`, `shaping.cpp`, HarfBuzz and bidi (CMake embeds
only literal `ani::font::get("name")` calls). Use
`make add-file KIND=lib NAME=mylib` (or `make add-lib NAME=mylib`) to scaffold a
new library with `ani/ui/mylib.h`, `libs/mylib/mylib.txt` and refreshed wiring.
The step-by-step library workflow (metadata, `header=`, `install.sh`/`remove.sh`
and verify) is in **[docs.md, section 12](docs.md#12-add-a-new-library)**.

### Common library mistakes

`make check` validates metadata, file existence and generated wiring, but it
does not compile any source. A library can pass `make check` and still fail to
build, so always run a real build (`make main`, `make all` or `make aide`) after
adding or changing a library.

| Mistake | What happens | Fix |
| --- | --- | --- |
| `#include "mylib.h"` in `libs/mylib/mylib.cpp` | `fatal error: 'mylib.h' file not found`, even though `make check` passes | `includes=` is the include root (`libs/mylib/include`) and the header is `libs/mylib/include/mylib/mylib.h`; include it as `#include <mylib/mylib.h>` in the library and in workspace/example code |
| `includes=libs/mylib/include/mylib` | `<mylib/mylib.h>` cannot be found from workspace, examples or AIDE | point `includes=` at the directory above the header folder (`libs/mylib/include`) and keep public headers under `include/<name>/` |
| `sources=libs/mylib/mylib.cpp` | `sources=` is joined to `path=libs/mylib`, so it looks for `libs/mylib/libs/mylib/mylib.cpp` and validation reports that the pattern matches nothing | `sources=` is relative to `path`; use `sources=mylib.cpp` or `sources=src/*.cpp` |
| metadata placed deeper than `libs/<name>/<name>.txt` | the library is ignored or reported as a folder without metadata | keep one folder level: `libs/mylib/mylib.txt` |
| `compile=source-glob` or `source-static` without `sources=` | `install.sh` and `make check` reject the metadata | add `sources=...` or use `compile=header-only` when there are no source files |
| `compile=header-only` on a library that has a `.cpp` | headers compile but the implementation is never linked (`undefined reference to mylib::myfunc()`) | use `compile=source-glob` (or `source-static`) and list the `.cpp` in `sources=` |
| editing metadata or deleting `libs/<name>/` without the installer | `make check` reports generated wiring out of date or a wired library missing from disk | rerun `cd libs && ./install.sh <name>/<name>.txt` or `./remove.sh <name>`; never edit `libs/libraries.cmake` or `libs/libraries.mk` by hand |
| adding a source or include by hand to `CMakeLists.txt` or `AIDE/jni/Android.mk` | CMake and AIDE wiring drift apart | revert the manual edit and register the library through metadata and `libs/install.sh` |
| missing `depends=` for a library that uses another one | link or include failures, and removal order can break the tree | declare `depends=keystone` (comma-separated for several) and keep the referenced library present |
| public UI header not declared with `header=` in the library `.txt` | including `ani/ui/mylib.h` does not select the library | add `header=include/ani/ui/mylib.h` (path relative to the project root) and rerun `libs/install.sh`, or create the library with `make add-file KIND=lib NAME=mylib` |
| prebuilt archive missing for one ABI | validation fails even if you only build one ABI | provide `artifact=` for every ABI (`arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64`) |
| AIDE projects not refreshed after a pull | AIDE examples keep old `LOCAL_SRC_FILES` / `LOCAL_C_INCLUDES` | `install.sh` and `remove.sh` sync automatically; after a pull run `./scripts/sync_aide_examples.sh` |

A working custom library layout looks like this:

```text
libs/mylib/mylib.txt
libs/mylib/mylib.cpp
libs/mylib/include/mylib/mylib.h
```

```ini
name=My Lib
compile=source-glob
kind=library
path=libs/mylib
sources=mylib.cpp
includes=libs/mylib/include
header=libs/mylib/include/mylib/mylib.h
```

Both `mylib.cpp` and `workspace/main.cpp` include `<mylib/mylib.h>`. To expose
an opt-in UI header outside the library folder (like `ani/ui/mylib.h`), set
`header=include/ani/ui/mylib.h`; including that header then selects the library
even when no file under `libs/<name>/` is included directly. Register or refresh
the library with `cd libs && ./install.sh mylib/mylib.txt`, then build with
`make main` (or `make all`) rather than relying on `make check` alone.

---

## AIDE

**AIDE here means [AIDE Plus](https://t.me/aideplus)** — the on-device Android
app used to build Android apps, Kotlin apps, Xposed modules and native mod
menus directly on a phone. This repository only uses AIDE Plus as an
on-device C++/NDK build front-end: the AIDE projects are plain `BUILD_EXECUTABLE`
modules that produce the same standalone rooted binary as CMake, not an APK,
Java or Kotlin app. AIDE is optional; CMake builds do not need it.

`AIDE/` is a native ndk-build project that builds the same executable without
CMake. `AIDE/jni/{Android.mk,Application.mk,main.cpp}` is the canonical module.
Every example also has a ready-to-open AIDE project:

```text
AIDE/jni/example/01_hello_menu/jni/{Android.mk,Application.mk,main.cpp}
AIDE/jni/example/02_button_toggle/jni/
...
AIDE/jni/example/18_simple_library/jni/
AIDE/jni/example/19_video_player/jni/
AIDE/jni/example/20_audio_player/jni/
AIDE/jni/example/21_unityscan_scanner/jni/
AIDE/jni/example/22_font_languages/jni/
AIDE/jni/example/23_knobs_demo/jni/
AIDE/jni/example/24_spinner_demo/jni/
AIDE/jni/example/25_search_demo/jni/
AIDE/jni/example/26_filebrowser_demo/jni/
AIDE/jni/example/27_datetime_demo/jni/
AIDE/jni/example/28_timer_demo/jni/
```

The two `example-mode-menu` projects are also self-contained AIDE projects:
open `example-mode-menu/sniper_3d` or `example-mode-menu/battle_royale_offline`
directly in AIDE Plus (their `jni/Android.mk` uses `ANI_PROJECT_DIR := .` and
`PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../..)`), or build them from the
repo root with `AIDE/build.sh arm64-v8a mode-menu:<stem>`.

The four `game_example` projects are self-contained AIDE projects too: open
`game_example/snake`, `game_example/hill_climb`, `game_example/car` or
`game_example/keypad_game` directly in AIDE Plus, or build them from the repo
root with `AIDE/build.sh arm64-v8a game:<stem>`.

Added projects from `make add-file` use the same complete AIDE project layout:

```text
AIDE/jni/<name>/jni/{Android.mk,Application.mk,<name>.cpp}
```

In AIDE's file browser, navigate to the folder that contains `jni/` (for example
`AIDE/jni/example/01_hello_menu`, `AIDE/jni/<name>` for an added project, or
`AIDE/` for the default UI), tap `Open this Native Executable Project` in that
folder, press the native build action, then run the binary as root:

```text
AIDE/jni/example/01_hello_menu/libs/arm64-v8a/android-native-imgui
AIDE/jni/<name>/libs/arm64-v8a/android-native-imgui
AIDE/libs/arm64-v8a/android-native-imgui            # default AIDE/ project
```

AIDE builds the currently opened project and writes its `obj/` and `libs/`
inside that project folder. Browsing into `jni/` or opening a file from another
project does not switch the active project; use `Open this Native Executable
Project` in the project root folder.

Each AIDE project's `jni/Application.mk` sets `APP_ABI := arm64-v8a`, and the
AIDE app reads that file when you build. To build for another ABI inside AIDE,
edit `APP_ABI` in that project's `jni/Application.mk` (for example
`APP_ABI := armeabi-v7a` or `APP_ABI := all`) and rebuild; the binary appears
under `libs/<abi>/android-native-imgui`. AIDE projects are standalone Android
projects, so the root `Makefile` does not edit their `Application.mk` files.
From the command line, `make aide ABI=...` and `AIDE/build.sh <abi>` override
`APP_ABI` for that ndk-build run without editing the file.

`scripts/sync_aide_examples.sh` regenerates every example project after the
canonical module or an example changes. The command-line AIDE build uses the
same ndk-build module and shows a list just like `make`:

```sh
make aide                 # list: 0 all, 1 AIDE main, added projects, examples
make aide ITEM=1          # AIDE/jni/main.cpp
make aide ITEM=2          # second list entry (for example an added AIDE project)
make aide ABI=x86_64
AIDE/build.sh armeabi-v7a # default AIDE main
AIDE/build.sh arm64-v8a aide:<name>    # added AIDE/jni/<name>/ project
AIDE/build.sh arm64-v8a example:01_hello_menu
```

The AIDE list contains `AIDE main (AIDE/jni/main.cpp)`, every added project
`AIDE/jni/<name>/` created with `make add-file`, and all 28 ready-to-open AIDE
example projects. Each added project stores `<name>.cpp`, `Android.mk` and
`Application.mk` in `AIDE/jni/<name>/jni/`, generated from the canonical files
like the example projects with its own source name and relative root. It
compiles with ndk-build (`make aide` or `AIDE/build.sh`) and lands in
`build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui`. The command
line example targets land in
`build/aide/<abi>/examples/<name>/libs/<abi>/android-native-imgui`. Added
project folders are complete AIDE projects like the examples: open
`AIDE/jni/<name>` in the AIDE app to build only its `jni/<name>.cpp`, writing
`AIDE/jni/<name>/obj/` and `AIDE/jni/<name>/libs/<abi>/android-native-imgui`.
The `make aide` menu also includes the two self-contained mode-menu AIDE
projects (`Mode-menu sniper 3d` and `Mode-menu battle royale offline`); their
command-line outputs land in
`build/aide/<abi>/mode-menu/<stem>/libs/<abi>/android-native-imgui`. AIDE
targets are not listed in the `make run` and `make push` file menu, which only
lists CMake workspaces, examples and the standalone Sniper 3D and Battle Royale
mode-menu targets. Build AIDE targets with `make aide` or `AIDE/build.sh`, then
push the binary manually if needed. With no terminal, `make aide` selects item 1
(AIDE main); `make aide ITEM=0` builds every AIDE project, example and
mode-menu project.

The AIDE module intentionally uses C++17 (`-std=c++17`) for AIDE compatibility;
CMake uses C++20. Shared sources are kept compatible with both standards.

Android 17 support is included in the AIDE build because it compiles the same
`core/native_surface/ANativeWindowCreator.h` and
`AndroidVersionSupport.h` as CMake. Runtime `libgui` probing handles Android 16
QPR and Android 17 (`mirrorSurface` 3-arg and `createSurface` const-ref
`LayerMetadata`) with no AIDE-specific source changes. The AIDE module binary
was verified on rooted Android 17 (API 37): logcat reported
`Android version: 17` and `mirrorSurface API arity: 3`, and the menu rendered.
The default AIDE `main.cpp` and `AIDE/jni/example/18_simple_library` both show
`examplelibs` linked through the shared module.

Keystone is needed for assembly patches. Its public headers and prebuilt
archives live in `libs/keystone/include` and
`libs/keystone/libs-android/<abi>/libkeystone.a`, and both CMake and AIDE
(ndk-build) link the archive for the target ABI. There is no source-compile or
`kNO_KEYSTONE` fallback in the build scripts: `asmPatch()` and `patchWithAsm()`
work out of the box on all four ABIs.

AIDE also does not run the CMake embed steps. Its ndk-build module runs the same
include scan (`scripts/features.py`, or `scripts/features.sh` when `python3` is
not available on-device), so feature token selection matches CMake but HTTPS
uses only the Android system CA store instead of the embedded Mozilla
bundle. Images, video, audio and fonts are not embedded: `ani::showImage()`/`ani::showVideo()`/
`ani::showAudio()` load runtime PNG/JPEG/MP4/MP3 files from the given absolute path
or a path relative to the process working directory, so example 16 needs
`sample.png` and `sample.jpg`, example 19 needs `Lana-Del-Rey.mp4`, and example
20 needs `Lana-Del-Rey.mp3` accessible on the device (or edited paths). Example
22 loads `FontList.txt` and the Noto files from the project root compiled in via
`ANI_PROJECT_ROOT_PATH`, or from the runtime search paths (`assets/fonts`,
`/data/local/tmp/assets/fonts` and others) if the project was moved. CMake
embeds `assets/images/`, `assets/videos/`, `assets/audio/` and the fonts
selected by literal `ani::font::get()` calls instead. See
[Images and video](#images-and-video) and [Fonts and languages](#fonts-and-languages).

Adding a library with `libs/install.sh`, removing one with `libs/remove.sh`,
per-example build steps and troubleshooting are covered in
**[AIDE/README.md](AIDE/README.md)**.

---

## GitHub Actions

`.github/workflows/build.yaml` runs on every push, pull request and manual
dispatch. It downloads NDK r28c, runs `make check`, then for each ABI
(`arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64`) runs:

```sh
make all ABI="$abi" JOBS=4
make aide ITEM=0 ABI="$abi" JOBS=4
```

`make all` builds both workspaces, all 28 examples and both
`example-mode-menu` projects; `make aide ITEM=0` builds the AIDE main project,
every AIDE example and every added AIDE project. All binaries are staged in one
artifact with unique names:

```text
android-native-imgui-all-abis
  android-native-imgui-<abi>              workspace main
  android-native-imgui-<name>-<abi>       other workspace files
  example_<name>-<abi>                    all examples
  example_esp_example-<abi>               Sniper 3D mode-menu
  example_battle_royale_esp-<abi>         Battle Royale mode-menu
  aide-main-<abi>                         AIDE main project
  aide-example-<name>-<abi>               every AIDE example project
  aide-project-<name>-<abi>               every added AIDE project
  aide-mode-menu-<stem>-<abi>             both mode-menu AIDE projects
```

Download it from the workflow run's **Artifacts** section and push the binary
whose name ends with your device ABI. Pushing a tag attaches every staged
binary to the GitHub release:

```sh
git tag v1.0.0
git push origin v1.0.0
```

---

## Support and help

| Need | Where |
| --- | --- |
| Learn ImGui and the built-ins | **[docs.md](docs.md)** |
| Every function's arguments and returns | [docs.md, section 5](docs.md#5-built-in-functions) |
| HTTPS and certificate errors | [docs.md, section 7](docs.md#7-https-and-certificates) |
| Image / overlay problems | [docs.md, section 8](docs.md#8-images-and-video) and [section 4.9](docs.md#49-drawing-overlays-and-esp) |
| Add a window, example or library | [docs.md, sections 10-12](docs.md#10-create-a-new-window) |
| FAQ and troubleshooting | [docs.md, section 15](docs.md#15-troubleshooting-and-faq) |
| Platform limits | [Notes and limits](#notes-and-limits) |
| AIDE Plus projects and troubleshooting | [AIDE/README.md](AIDE/README.md) |
| Developer / AI-agent hand-off notes | [note.md](note.md) |

Before asking for help, run `make check` and collect the relevant logcat lines:

```sh
make check
adb logcat -s android-native-imgui:V
```

Include the exact command you ran, the device ABI from
`adb shell getprop ro.product.cpu.abi`, and the error text from `response.error`
or logcat.

---

## Notes and limits

- **Root is required.** `/dev/input`, `/dev/uinput` and the surface composer are
  not available to normal apps.
- **Touch rotation.** `ani::touchRotation()` follows the display orientation
  automatically; set `ANI_TOUCH_ROTATION=90`, `180` or `270` only if a device
  reports raw touch axes in a different rotated frame. `ani::swipe()` reuses the
  same mapping.
- **HTTPS** uses mbedTLS 2.28.10 with TLS 1.2 as the maximum; TLS 1.3, HTTP/2,
  cookies, proxies and streaming are not implemented.
- **AIDE builds have no embedded assets.** They do not run the CMake embed steps,
  so `ani::showImage()`/`ani::showVideo()` load PNG/JPEG/MP4 files from runtime paths
  (absolute or relative to the process working directory), `ani::showAudio()` reads
  runtime MP3 files, `ani::font::get()` reads runtime font files from the project
  root (`FontList.txt` + `assets/fonts/` via `ANI_PROJECT_ROOT_PATH`) and its
  other search directories, and HTTPS relies only on the Android system CA
  store. Use the CMake build for embedded media/font bytes and the portable
  Mozilla bundle.
- **Images** are decoded with stb_image; only PNG and JPEG are supported. CMake
  compiles bytes from `assets/images/` into the binary; AIDE reads runtime files
  through the same `ani::showImage()` call. `ani::showImage(..., false)` draws inline in the
  current window, while `true` opens a persistent window with titlebar
  minimize/collapse and close buttons.
- **Video** uses Android `MediaExtractor` + `MediaCodec`, with optional decoded
  audio through OpenSL ES. Subtitles, streaming and arbitrary containers are not
  implemented. Seeking is keyframe based and `±10s` is approximate. CMake embeds
  `assets/videos/*.mp4` up to `ANI_VIDEO_MAX_BYTES` (default 16 MiB, larger files
  are skipped with a warning and loaded at runtime); AIDE reads runtime paths.
  Embedded video is capped at 16 MiB; runtime files above that may lag, drop
  frames or fail to render on weaker devices, so keep large/high-bitrate clips
  moderate. Decoded frames follow requested dimensions and are capped at a
  1280-pixel edge / 1280x720 pixels. `ani::showVideo(..., false)` draws inline and
  `true` opens a persistent window with titlebar minimize/collapse and close
  buttons.
- **Audio** (`ani/audio.h`) is separate from video and supports MP3 only through
  `MediaExtractor` + `MediaCodec` + OpenSL ES. CMake embeds `assets/audio/*.mp3`
  up to `ANI_AUDIO_MAX_BYTES` (default 16 MiB, larger files are skipped with a
  warning and loaded at runtime) and materializes bytes to a temp file; runtime
  paths and `assets/audio/<basename>` also work, while AIDE reads runtime paths
  only. The UI exposes Play/Pause, `-10s`, `+10s` and Audio ON/OFF controls;
  Play/Pause keeps decoder resources open while OFF releases them and ON
  reopens them, and seeking flushes/repositions the decoder. Separate windows
  have titlebar minimize/collapse and close buttons. Other codecs/containers
  are rejected.
- **Fonts and complex scripts.** The font feature (font source, shaping hooks,
  HarfBuzz, bidi and embedded font blobs) is built only when a target includes
  `ani/font.h` (directly or through `ani/ani.h`); omitting the header compiles
  no font code. CMake embeds only literal `ani::font::get("name")` calls selected from
  `assets/fonts/`; dynamic names compile the runtime lookup and load at
  runtime. `ANI_FONT_MAX_BYTES` (default 32 MiB) caps one embedded font file.
  The bundled HarfBuzz/bidi shaping hooks handle Bangla, Hindi, Arabic and Urdu
  conjuncts, marks and bidi order across ImGui text widgets; each alias loads
  one Noto source, so missing scripts use the fallback glyph, and
  complex-cluster cursor editing remains code-point based. Tall-metric fonts
  such as Arabic and Urdu are visually normalized from their font metrics, and
  AIDE loads `FontList.txt` and fonts from the project root and runtime search
  paths only (no embedded font blobs).
- **Assembly patches need Keystone.** The prebuilt archives and headers are in
  `libs/keystone`, and both CMake and AIDE link the archive for the target ABI;
  there is no Keystone source build or `kNO_KEYSTONE` fallback.
- **Screenshot blocking** replaces only the native/EGL surface. The ImGui
  context remains alive, preserving widget positions and input state.
- **Standard library / ABI.** CMake compiles with C++20, while AIDE/ndk-build
  intentionally uses C++17 (`-std=c++17`); keep new code compatible with both.
- **Static linking.** The binary is not fully static in the ELF sense:
  Android's `libgui` is reached through `dlopen` and the platform graphics
  libraries are dynamic.
- **Synchronous requests block the UI.** `ani::http` synchronous calls and each
  redirect can block up to `timeout_ms` (10 seconds by default). Use
  `getAsync()`, the other `*Async()` task APIs or callback overloads for slow
  endpoints; task results and callbacks are delivered back to the render/main
  thread.

---

## License

MIT. Copyright (c) 2026 Mahadi Bin Iqbal,
[islammdmahadi943@gmail.com](mailto:islammdmahadi943@gmail.com).
Third-party libraries keep their own licenses in their directories.
