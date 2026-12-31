# AIDE Plus / ndk-build

**AIDE here means [AIDE Plus](https://t.me/aideplus)**, the on-device Android
app used to build Android apps, Kotlin apps, Xposed modules and native mod menus
on a phone. AIDE Plus is used here only as the native C++/ndk-build front-end:
the projects under this folder build the same standalone rooted executable as
the CMake build, using `BUILD_EXECUTABLE`. There is no APK, no Java layer, no
Kotlin project and no Gradle project. AIDE is optional; CMake works without it.

## Layout

```text
AIDE/
  jni/Android.mk                        canonical executable module definition
  jni/Application.mk                    ABI, platform, STL and flags
  jni/main.cpp                          default UI for the plain AIDE/jni project
  jni/<name>/jni/<name>.cpp              added UI project from make add-file
  jni/<name>/jni/Android.mk              its own copied module definition
  jni/<name>/jni/Application.mk          its own copied ABI/flags file
  jni/example/01_hello_menu/jni/        complete AIDE project for example 01
  jni/example/02_button_toggle/jni/     complete AIDE project for example 02
  ...
  jni/example/18_simple_library/jni/    complete AIDE project for example 18
  jni/example/19_video_player/jni/      complete AIDE project for example 19
  jni/example/20_audio_player/jni/      complete AIDE project for example 20
  jni/example/21_unityscan_scanner/jni/ complete AIDE project for example 21
  jni/example/22_font_languages/jni/    complete AIDE project for example 22
  jni/example/23_knobs_demo/jni/        complete AIDE project for example 23
  jni/example/24_spinner_demo/jni/      complete AIDE project for example 24
  jni/example/25_search_demo/jni/       complete AIDE project for example 25
  jni/example/26_filebrowser_demo/jni/  complete AIDE project for example 26
  jni/example/27_datetime_demo/jni/     complete AIDE project for example 27
  build.sh                              command-line wrapper around ndk-build
```

The four mini-games in `game_example/<name>/` (`snake`, `hill_climb`, `car`,
`keypad_game`) are standalone AIDE projects with the same `jni/{Android.mk,
Application.mk,main.cpp}` layout. Open `game_example/<name>` in AIDE Plus, or
build with `AIDE/build.sh arm64-v8a game:<name>`.

Run `make workspace-only` to delete `AIDE/jni/example/`, added
`AIDE/jni/<name>/` projects, `examples/`, `example-mode-menu/` and
`game_example/` when you want to work with only the workspace projects; the
canonical `AIDE/jni` project stays and still builds. Pass `FORCE=1` to skip the
`yes` prompt.

Every folder under `AIDE/jni/example/` is a standalone AIDE project. The folder
itself is the project root because it contains `jni/`, exactly like AIDE's
`CppHelloWorld` native template. Every added project folder
`AIDE/jni/<name>/` has the same `jni/` structure and is a standalone AIDE
project too. The two mode-menu folders `example-mode-menu/sniper_3d` and
`example-mode-menu/battle_royale_offline` are also complete AIDE projects with
their own copied `jni/Android.mk` and `jni/Application.mk` (see below).

The canonical project root is `AIDE/` itself (it contains `jni/`). Open `AIDE/`
for the default UI; open `AIDE/jni/example/<name>` for an example,
`AIDE/jni/<name>` for an added project, or `example-mode-menu/<name>` for a
mode-menu project. Opening `AIDE/jni` directly is wrong: AIDE looks for a
`jni/` folder inside the project.

`AIDE/jni/example/<name>/jni/Android.mk` is a generated copy of the canonical
module with only `PROJECT_ROOT` adjusted:

```make
LOCAL_PATH := $(call my-dir)

PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../../..)

ANI_PROJECT_DIR := .
ANI_UI_SOURCE ?= main.cpp
ANI_UI_PATH := $(abspath $(LOCAL_PATH)/$(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE))
ANI_PYTHON ?= python3

include $(PROJECT_ROOT)/libs/libraries.mk

ANI_FEATURES := $(shell "$(ANI_PYTHON)" "$(PROJECT_ROOT)/scripts/features.py" "$(PROJECT_ROOT)" "$(ANI_UI_PATH)" "$(PROJECT_ROOT)/src/entry.cpp" 2>/dev/null)
ifeq ($(strip $(ANI_FEATURES)),)
ANI_FEATURES := $(shell sh "$(PROJECT_ROOT)/scripts/features.sh" "$(PROJECT_ROOT)" "$(ANI_UI_PATH)" "$(PROJECT_ROOT)/src/entry.cpp" 2>/dev/null)
endif
...
LOCAL_SRC_FILES := \
    $(PROJECT_ROOT)/src/entry.cpp \
    $(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE) \
    $(PROJECT_ROOT)/src/ani/engine.cpp \
    ...
```

`PROJECT_ROOT` walks back to the repository root for the engine sources.
The AIDE example copies use `$(LOCAL_PATH)/../../../../..`; the mode-menu copies
use `$(LOCAL_PATH)/../../..` because `example-mode-menu/<name>/jni` is one level
shallower, and the added-project copy uses `../../../..`.
`ANI_PROJECT_DIR := .` keeps the project source relative to `jni/` for all of
them, including the mode-menu projects (they are self-contained AIDE modules,
not wrapper includes of `AIDE/jni/Android.mk`). That
relative path is what makes the project build in AIDE; an absolute
`$(LOCAL_PATH)` source path made AIDE create deeply nested
`obj/.../storage/...` folders and fail. The canonical `AIDE/jni` project uses
the same relative `main.cpp`, so it builds like the example projects.

The module also passes `-DANI_PROJECT_ROOT_PATH=\"$(PROJECT_ROOT)\"` in
`LOCAL_CPPFLAGS`. At runtime `ani::font::get()` uses that compiled-in project
root to find `FontList.txt` and `assets/fonts/` even when the binary is launched
from another directory. Because `PROJECT_ROOT` is an absolute path resolved by
ndk-build, the phone copy of the repository must stay at the same path (or use
the `/data/local/tmp`/cwd fallbacks after moving the binary).

The canonical module now also runs `scripts/features.py` at make time to build
`ANI_FEATURES` from the project source plus `src/entry.cpp`, then filters
`LOCAL_SRC_FILES`, `LOCAL_C_INCLUDES` and `LOCAL_LDLIBS` for the selected
engine features and metadata libraries. `ANI_PYTHON` can override the command.
When Python is unavailable (for example inside AIDE on Android), the module
automatically runs `scripts/features.sh`, a POSIX `sh`/`sed`/`grep` scanner that
mirrors the same include-graph, metadata `header=` and `depends=` resolution,
so only included features/libraries compile. Including `ani/ui/notify.h`,
`ani/ui/toggle.h`, `ani/ui/wheel.h`, `ani/ui/knob.h`, `ani/ui/spinner.h`,
`ani/ui/search.h`, `ani/ui/filebrowser.h`, `ani/ui/datepicker.h` or
`ani/ui/datepicker_emarti.h` selects `imgui-notify`, `imgui-toggle`,
`imgui-wheels`, `imgui-knobs`, `imgui-spinner`, `imgui-search` (plus the
header-only `nlohmann` root for JSON `searchBar`), `imgui-filebrowser`,
`imgui-datepicker` or `imgui-datepicker-emarti`; `ani/ui/datetime.h` is
header-only, `ani/ui/libs.h` selects every UI wrapper and exposes the
`ani::ui::uiModules()`/`libs()` registry vector, and `ani/ui.h` alone leaves
all of them out. The optional UI libraries expose `ani::ui::` wrappers
(`toggle`, `knob`/`knobInt`, `Spinner*`, `searchBar`, `ImGuiFileBrowser`/
`pickFile`, `datePicker`/`DatePicker`, wheel and datetime helpers), while
`NotifyType` and `notify()` stay in the global namespace as before. If both scans return
nothing (or fail), the token list is empty and only the base engine + ImGui is
built rather than compiling every feature/library. See
[Selective feature compilation](#selective-feature-compilation).

`make add-file` in AIDE mode creates a separate standalone project folder
`AIDE/jni/<name>/` containing:

```text
AIDE/jni/<name>/
  jni/
    <name>.cpp
    Android.mk
    Application.mk
```

The generated `Android.mk` is copied from the canonical module with
`PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../..)` and
`ANI_UI_SOURCE ?= main.cpp` changed to `ANI_UI_SOURCE := <name>.cpp` (the
module compiles `$(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE)`).
`Application.mk` is copied from the canonical one like the example projects.
`make aide` builds each added project from its own folder and keeps each output
in `build/aide/<abi>/added/<name>/`, so added projects never replace the
default `main.cpp` build. The AIDE example projects always use `main.cpp`.

Added project folders are complete AIDE projects: open `AIDE/jni/<name>` in the
AIDE app to build only its `jni/<name>.cpp`; AIDE writes `obj/` and
`libs/<abi>/android-native-imgui` inside that project folder. Opening `AIDE/`
builds the default UI, and opening a folder under `AIDE/jni/example/` builds
that example. From the command line, use `make aide` or
`AIDE/build.sh <abi> aide:<name>` or
`AIDE/build.sh <abi> mode-menu:<stem>`.

Never guard `LOCAL_PATH` with `ifndef`. AIDE's ndk-build already defines
`LOCAL_PATH` (into its own `android-ndk-aide/sources` tree) before it reads the
project module, so a guard keeps that value and every `$(PROJECT_ROOT)/...`
source resolves inside the AIDE NDK folder:

```text
NDK: make: *** No rule to make target
'/data/user/0/com.aide.plus/no_backup/ndksupport-*/android-ndk-aide/sources/src/entry.cpp'
```

`LOCAL_PATH := $(call my-dir)` as the first line is correct and required. To
share one module between projects, guard a project variable such as
`ANI_PROJECT_DIR` instead; `LOCAL_PATH` is never a safe guard.

`workspace/jni/Android.mk` sets `ANI_PROJECT_DIR := ../../workspace` and then
includes the canonical module, so opening the `workspace` folder builds
`workspace/main.cpp` through the same definition.

Every synced AIDE example includes an **Exit** button that calls
`ani::requestExit()`, matching its source under `examples/`.

`scripts/sync_aide_examples.sh` regenerates every example project from
`examples/*.cpp` and the canonical `AIDE/jni/Android.mk`. Run it after changing
the canonical module or adding an example. Library changes through
`libs/install.sh` / `libs/remove.sh` run it automatically:

```sh
./scripts/sync_aide_examples.sh
```

Add a new AIDE project from the repository root with `make add-file`, choose
AIDE, and enter a name. You can also run
`make add-file KIND=aide NAME=<name>` without prompts. (The same command can
choose Workspace or Library; `make add-file KIND=lib NAME=<name>` or
`make add-lib NAME=<name>` scaffolds a `libs/` library and its opt-in
`include/ani/ui/<name>.h` header.) It creates
`AIDE/jni/<name>/jni/` with `<name>.cpp` (MIT header and Exit button),
`Android.mk` and `Application.mk`; it never overwrites an existing folder.
The generator uses Bash builtins/tools only (no Python), and the copied
`Android.mk` includes the same `features.py` → `features.sh` fallback as the
canonical module.

Remove an added project with the inverse command:

```sh
make remove-file KIND=aide NAME=<name> FORCE=1
```

It deletes only `AIDE/jni/<name>/` (plus its `build/aide/<abi>/added/<name>/`
output), never `AIDE/jni/example/` or the canonical `AIDE/jni` project. The
`make aide` menu and `make check` pick up the removal automatically.

`$(PROJECT_ROOT)/libs/libraries.mk` is generated from `libs/*/*.txt` metadata
as per-library `ANI_LIB_<ID>_SOURCES`, `_INCLUDES` and `_LDLIBS` variables. The
canonical module includes it and exposes only the entries for `ANI_FEATURES`,
so library sources, includes and prebuilt archives reach AIDE Plus, workspace
and every example project only when their include graph selects them, without
editing `Android.mk`.

### Selective feature compilation

Both CMake and AIDE/ndk-build scan the target source plus `src/entry.cpp`
(CMake and make with Python use `scripts/features.py`; AIDE falls back to
`scripts/features.sh` when `python3` is absent). The scan follows local
`#include` lines through the project headers, maps built-in headers to feature
tokens (`log`, `config`, `http`, `memory`, `terminal`, `images`, `video`,
`audio`, `font`), maps library folders and metadata `header=` paths to library
IDs (`include/ani/ui/notify.h` → `imgui_notify`, `ui/toggle.h` →
`imgui_toggle`, `ui/wheel.h` → `imgui_wheels`, `ui/knob.h` → `imgui_knobs`,
`ui/spinner.h` → `imgui_spinner`, `ui/search.h` → `imgui_search`,
`ui/filebrowser.h` → `imgui_filebrowser`, `ui/datepicker.h` →
`imgui_datepicker`, `ui/datepicker_emarti.h` → `imgui_datepicker_emarti`),
then closes over `depends=`
metadata. In the make module:

- `ani/ui.h`-only code selects only base engine (`entry`, `engine`, `input`,
  `keyboard`, `fonts`) and ImGui sources; it compiles no optional UI library
  (`imgui-notify`, `imgui-toggle`, `imgui-wheels`, `imgui-knobs`,
  `imgui-spinner`, `imgui-search`, `imgui-filebrowser`), no
  `config.cpp`/`crypto.cpp`,
  `net.cpp`/mbedTLS, `memory.cpp`/KittyMemoryEx, `log.cpp`, `terminal.cpp`,
  `libs/images/images.cpp`, `libs/video/video.cpp` or `libs/audio/audio.cpp`,
  and does not link Keystone.
- `ani/ui/notify.h` adds `imgui-notify` include roots and `ANI_FEATURE_NOTIFY`;
  `ani/ui/toggle.h` adds `imgui-toggle` sources and `ANI_FEATURE_TOGGLE`;
  `ani/ui/wheel.h` adds `imgui-wheels` sources and `ANI_FEATURE_WHEELS`;
  `ani/ui/knob.h` adds `imgui-knobs` sources; `ani/ui/spinner.h` adds the
  header-only `imgui-spinner` include root; `ani/ui/search.h` adds
  `imgui-search` sources, the header-only `nlohmann` include root and
  `ANI_FEATURE_SEARCH` (so the engine owns the ImSearch context);
  `ani/ui/filebrowser.h` adds `imgui-filebrowser` sources and its `Dirent`
  include root; `ani/ui/datepicker.h` adds `imgui-datepicker` sources;
  `ani/ui/datepicker_emarti.h` adds the header-only `imgui-datepicker-emarti`
  include root; `ani/ui/datetime.h` adds nothing; `ani/ui/libs.h` pulls all UI
  library headers through its includes (the same defines are set per target in
  CMake). Include only the UI headers the source actually uses.
- `ani/config.h` adds `config.cpp`/`crypto.cpp`, nlohmann include and
  `nlohmann/json.hpp` consumers.
- `ani/http.h` (or `ani/net.h`) adds `net.cpp`, mbedTLS sources/include and
  nlohmann include.
- `ani/memory.h` adds `memory.cpp`, KittyMemoryEx sources/include, `unityscan`
  sources/include (through its `depends=kittymemoryex`) and the Keystone
  headers/archive.
- `ani/images.h` selects the `images` metadata library (`libs/images/images.cpp`
  plus `libs/images/stb`) and `-DANI_FEATURE_IMAGES` (still runtime files in
  AIDE; no embed step).
- `ani/video.h` selects the `video` metadata library (`libs/video/video.cpp`),
  `-DANI_FEATURE_VIDEO`, `-lmediandk` and `-lOpenSLES` (platform
  `MediaExtractor`/`MediaCodec` plus optional audio playback; MP4 runtime paths).
- `ani/audio.h` selects the `audio` metadata library (`libs/audio/audio.cpp`),
  `-DANI_FEATURE_AUDIO`, `-lmediandk` and `-lOpenSLES` (MP3-only
  `MediaExtractor`/`MediaCodec` decode with an OpenSL ES PCM queue, Play/Pause,
  `-10s`, `+10s` and Audio ON/OFF controls, and titlebar minimize/collapse and
  close buttons in separate windows).
- `ani/font.h` selects the `font` feature: it adds `font.cpp`, `shaping.cpp`,
  the `harfbuzz` and `bidi` static libraries and `-DANI_FEATURE_FONT` (built-in
  aliases and `FontList.txt` names, `ani::font::get()` with metric-based
  Arabic/Urdu sizing, and automatic complex-script/RTL shaping; **AIDE does not
  embed fonts**, so fonts load at runtime from project-root `FontList.txt` and
  `assets/fonts/`, the fallback search paths, or direct file paths). Omit the
  header when a target does not use the font API.
- `ani/ani.h` includes every feature header, so it selects all media features
  and the font feature (plus `examplelibs` when its header is included),
  preserving compatibility.
- Prefer lightweight headers in new code. `ani/ani.h` is the compatibility
  umbrella and pulls every feature header and media library into the build,
  increasing compile time; the synced examples, workspaces and generated
  `make add-file` templates include only the headers they use.
- Header-only libraries only contribute include roots; prebuilt archives and
  `source-static` deps are linked only when their token is selected.

CMake additionally caches one object-library core per unique token signature,
so targets with the same feature set share one core compile, while a UI-only
target reuses a separate lightweight core. Generated embedded image/video/audio/cert
object targets are linked only for targets selecting
`images`/`video`/`audio`/`http`; each target selecting `font` gets its own
generated font registry and `.incbin` blob containing only its literal
`ani::font::get("...")` fonts.

## Open and build in the AIDE app

1. Copy the repository to the device. Use AIDE's Git clone, or Termux:
   `git clone <url> android-native-imgui`.
2. In AIDE's file browser, navigate to the project folder: `.../AIDE` for the
   default UI, `.../AIDE/jni/example/01_hello_menu` for example 01,
   `.../AIDE/jni/<name>` for an added project, or
   `.../example-mode-menu/<name>` for a mode-menu project. Select the folder
   that contains `jni/`, not the `jni/` folder itself.
3. AIDE shows `Open this Native Executable Project` in that folder. Tap it to
   switch the active project. Browsing into `jni/` or opening a file from
   another project does not switch the active project.
4. AIDE lists `jni/main.cpp`, `jni/Android.mk` and `jni/Application.mk`.
5. Press the native build/run action. AIDE runs ndk-build and writes the
   executable to:

   ```text
   AIDE/jni/example/01_hello_menu/libs/arm64-v8a/android-native-imgui
   AIDE/jni/<name>/libs/arm64-v8a/android-native-imgui  # added project
   AIDE/libs/arm64-v8a/android-native-imgui            # default AIDE/ project
   example-mode-menu/<name>/libs/arm64-v8a/android-native-imgui  # mode-menu
   ```

6. Copy or run that binary as root. AIDE itself may not provide a root shell, so
   use Termux, MT Manager or adb:

   ```sh
   su -c /sdcard/AideProjects/android-native-imgui/AIDE/jni/example/01_hello_menu/libs/arm64-v8a/android-native-imgui
   ```

7. Repeat with any other example, added project or default `AIDE/` folder. All
   projects use the same module and differ only in their source file.

Use AIDE's native C++/NDK project type. The project matches AIDE's built-in
`CppHelloWorld` template (`BUILD_EXECUTABLE`). If a version of AIDE only offers
an app/APK project, that version cannot build this layout; use `make aide` or
`AIDE/build.sh` instead. The produced binary is identical.

AIDE Plus builds the module as `android-native-imgui`; the AIDE project name
shown in the UI is just the folder name.

### ABI selection in the AIDE app

Each AIDE project has its own `jni/Application.mk`, and the AIDE app reads its
`APP_ABI` line when building that project. The default is
`APP_ABI := arm64-v8a`, so the app produces
`libs/arm64-v8a/android-native-imgui`. To build for a different ABI inside
AIDE, edit `APP_ABI` in that project's `jni/Application.mk` before building:

```make
APP_ABI := armeabi-v7a
```

Use `x86`, `x86_64`, a space-separated list such as
`APP_ABI := arm64-v8a armeabi-v7a`, or `APP_ABI := all` for every ABI. The
output then lands in `libs/<abi>/android-native-imgui`. Leave
`APP_PLATFORM`, `APP_STL` and `APP_CPPFLAGS` unchanged.

The canonical default is `AIDE/jni/Application.mk`. Edit it and run
`./scripts/sync_aide_examples.sh` to copy the change into every example
project; added `AIDE/jni/<name>/jni/Application.mk` files keep their own copy
and must be edited separately. The root `Makefile` does not modify AIDE
`Application.mk` files. Command-line `make aide ABI=...` and
`AIDE/build.sh <abi>` pass `APP_ABI` directly to ndk-build for that run, so
they do not need an edit.

### AIDE output versus the CMake build

AIDE does not run the CMake embed steps. `ANI_HAS_EMBEDDED_IMAGES`,
`ANI_HAS_EMBEDDED_VIDEOS`, `ANI_HAS_EMBEDDED_AUDIO`,
`ANI_HAS_EMBEDDED_FONTS` and `ANI_HAS_EMBEDDED_CERTS` stay undefined:

- **Images:** `showImage(path, height, width, separateWindow)` treats `path` as a
  runtime PNG or JPEG file instead of an embedded asset. `path` is absolute or
  relative to the process working directory; missing files show `not found:
  <name>`, invalid files show `cannot decode: <name>`, and successful images
  show a `WxH file` info line. `separateWindow = false` draws inline; `true`
  opens a persistent window with titlebar minimize/collapse and close buttons
  (close hides it even if `showImage()` is called every frame; also controlled
  through `ani::image::Viewer`). Textures are cached by path and cleared on
  surface recreation. Example 16 shows `sample.png` and `sample.jpg`, so in
  AIDE either launch from a folder containing those files or edit the paths to
  absolute locations. The CMake build embeds `assets/images/` into the binary.
- **Video:** `showVideo(path, height, width, separateWindow)` and
  `ani::video::Player` decode MP4 through Android `MediaExtractor` + `MediaCodec`
  (`-lmediandk`); supported audio tracks use `MediaCodec` and OpenSL ES
  (`-lOpenSLES`). Missing/unsupported audio degrades to video-only. Inline mode
  draws in the current window; separate mode persists with titlebar
  minimize/collapse and close buttons (close stays hidden across repeated
  `showVideo()` calls). Controls are Play/Pause, `-10s`, `+10s` and Audio
  ON/OFF; the class also has `audioOn()` / `audioOff()`. Example 19 starts at
  `Lana-Del-Rey.mp4`; enter a runtime file path in AIDE (or push that file).
  `showVideoFile()` forces runtime lookup; in CMake, existing readable files are
  auto-detected before embedded assets, while `file:`/`path:` and
  `asset:`/`embedded:` prefixes select a mode explicitly. CMake embeds
  `assets/videos/*.mp4` up to `ANI_VIDEO_MAX_BYTES` (default 16 MiB; larger
  files are skipped with a warning and loaded as runtime paths) and extracts
  bytes to a temp file on first use. The 16 MiB value is a hard embed cutoff
  only: runtime files can be larger, but large/high-resolution/high-bitrate
  videos are not guaranteed to render smoothly and may lag, drop frames,
  exhaust decoder/memory resources or fail on some devices. Keep runtime clips
  moderate for reliable playback. Decoded frames follow requested size and are
  capped at a 1280-pixel edge / 1280x720 pixels.
- **Audio:** `showAudio(path, separateWindow)` and `ani::audio::Player` are a
  separate MP3-only helper (`audio.h` / `libs/audio/audio.cpp`, `-lmediandk` +
  `-lOpenSLES`). `MediaExtractor` must find an `audio/mpeg` or `audio/mp3` track;
  PCM is decoded by `MediaCodec` and played through an OpenSL ES queue. The
  window shows position/duration and controls **Play/Pause**, **-10s**,
  **+10s** and **Audio ON/OFF** (Play/Pause pauses/resumes without releasing
  resources; OFF releases decoder/output and ON reopens/restarts; seeking seeks
  the extractor, flushes the codec and resets the queue). Separate windows have
  titlebar minimize/collapse and close buttons (close stays hidden across
  repeated `showAudio()` calls); the class also exposes `pause()`, `resume()`,
  `paused()`, `seekBy()` and `seekTo()`. AIDE reads runtime MP3 files or
  `assets/audio/<basename>`; CMake embeds
  `assets/audio/*.mp3` up to `ANI_AUDIO_MAX_BYTES` (default 16 MiB; larger files
  are skipped with a warning) and extracts bytes to a temp file. Example 20
  starts at `Lana-Del-Rey.mp3`; push the MP3 or edit the path in AIDE.
- **Fonts:** `ani::font::get()` loads runtime TTF/OTF/TTC files only; **no
  font bytes are embedded in AIDE**. The root `FontList.txt` registry maps
  names such as `latin`, `bangla`, `hindi`, `arabic`, `urdu`, `cjk`, `japanese`,
  `korean`, `chinese` (plus `cyrillic`/`russian`/`turkish` and
  `bengali`/`devanagari`) and any custom entries to files under
  `assets/fonts/`. Both CMake and AIDE compile the project root into
  `ANI_PROJECT_ROOT_PATH` (`$(PROJECT_ROOT)` in `Android.mk`), so an AIDE
  binary reads `FontList.txt` and `assets/fonts/` from the repository root on
  the device even when launched from `/data/local/tmp`. If `FontList.txt` is
  missing there, built-in aliases still resolve from the same roots plus cwd,
  the executable directory and its ancestors, `/data/local/tmp/assets/fonts`,
  `/data/local/tmp/fonts` and `/system/fonts`. A name containing `/` is opened
  directly; listed values support relative/absolute paths, the
  `assets/font/...` alias spelling and case-insensitive basename/stem matching.
  Example 22 (`examples/22_font_languages.cpp`) therefore works in AIDE with
  the project files in place; if you copy only the binary elsewhere, also push
  `FontList.txt` and `assets/fonts/` (for example
  `adb push FontList.txt /data/local/tmp/` and
  `adb push assets/fonts /data/local/tmp/assets/`). `make font-add`,
  `make font-rename` and `make font-remove` update the registry/files on the
  host; in AIDE the runtime rereads `FontList.txt` on process start (or surface
  recreation), so no rebuild is needed after syncing those files. HarfBuzz/bidi
  shaping is compiled into the `font` feature for complex-script and RTL text;
  each alias still loads one file, so missing scripts use the fallback glyph.
  Arabic/Urdu metrics are normalized with `ExtraSizeScale` and line height in
  both CMake and AIDE builds. CMake embeds only the font files selected by
  literal `get("...")` calls in the target source. See
  [Fonts and languages](#fonts-and-languages) in the main README and
  `docs.md` section 5.15.
- **HTTPS:** AIDE uses only the Android system CA store instead of the embedded
  Mozilla bundle.

Use the CMake build when you need embedded media/font bytes or the portable CA
bundle.

Example 17 waits for terminal input before it opens its window. Run it from an
interactive shell, or feed the password:

```sh
printf 'admin\n' | su -c ./android-native-imgui
```

## Android 17 support

The AIDE module compiles the same shared `core/native_surface` sources
as CMake, including `ANativeWindowCreator.h` and `AndroidVersionSupport.h`.
Runtime Android version detection and `libgui` symbol probing for Android 16
QPR and Android 17 (`mirrorSurface` 3-arg, `createSurface` const-ref
`LayerMetadata`) therefore work in AIDE Plus builds with no extra flags or
source files. Keep `$(PROJECT_ROOT)/core/native_surface` in
`LOCAL_C_INCLUDES` and rerun `./scripts/sync_aide_examples.sh` after pulling
updates. The AIDE module binary was verified on rooted Android 17 (API 37):
logcat showed `Android version: 17` and `mirrorSurface API arity: 3`, and the
menu rendered correctly.

## Add a library

`libs/examplelibs` is the working example. It contains:

```text
libs/examplelibs/
  include/examplelibs/examplelibs.h
  examplelibs.cpp
  examplelibs.txt
```

`examplelibs.txt` is the metadata file (`name=Example Libs`, `compile=source-glob`,
`path=libs/examplelibs`, `sources=examplelibs.cpp`,
`includes=libs/examplelibs/include`). `make check` lists it. The header declares
`examplelibs::sum(int, int)` and the source implements it. Example 18
(`examples/18_simple_library.cpp`) and the default `AIDE/jni/main.cpp` include
the header; both CMake and AIDE compile and link the library only into
executables whose include graph reaches that header (including transitive
`depends=` chains). The ready-to-open AIDE project for the example is
`AIDE/jni/example/18_simple_library`. `libs/unityscan` is a larger in-tree
example: it has its own `include/unityscan/unityscan.h`, `unityscan.cpp` and
`depends=kittymemoryex`; `ani/memory.h` includes its public header. Example 21
(`examples/21_unityscan_scanner.cpp`) demonstrates attaching to a Unity IL2CPP
process, resolving a class, scanning objects, reading/writing fields, invoking
methods (`findMethod`, `invoke`/`invokeVoid`, `unbox`, `makeValueArg`) and
reading managed values (`newString`/`newArray`, `readString`, `readArray`,
`resolveIcall`, `getStaticField`); its ready-to-open AIDE project is
`AIDE/jni/example/21_unityscan_scanner`. The library APIs are documented in
docs.md section 5.12. The newer UI libraries follow the same pattern and are
demonstrated by examples 23-27 and their AIDE copies: `libs/imgui-knobs`
(`ani/ui/knob.h`), header-only `libs/imgui-spinner` (`ani/ui/spinner.h`),
`libs/imgui-search` (`ani/ui/search.h`, engine manages its context under
`ANI_FEATURE_SEARCH`), `libs/imgui-filebrowser` (`ani/ui/filebrowser.h`, with
its `Dirent` support files, `<-`/`->` history, device-storage default start
directory and one-call `ani::ui::pickFile` helper),
`libs/imgui-datepicker` (`ani/ui/datepicker.h`, `ani::ui::datePicker`),
`libs/imgui-datepicker-emarti` (`ani/ui/datepicker_emarti.h`, header-only
`ani::ui::DatePicker`) and header-only `ani/ui/datetime.h` custom widgets with
AM/PM clock/digital options. `ani/ui/libs.h` aggregates all optional UI headers
under `ani::ui::`, including the `uiModules()`/`libs()` registry vector.

To update an existing library, edit its files and/or its `.txt` metadata in
place, keeping `sources=` relative to `path=` and `includes=` relative to the
repository root. If you add/remove files or change metadata, rerun
`cd libs && ./install.sh <name>/<name>.txt` to regenerate wiring and re-sync
AIDE examples; if only implementation/header content changes, rebuild directly.
Run `make check` and a real build afterward. Never hand-edit the generated
`libs/libraries.cmake`, `libs/libraries.mk` or `AIDE/jni/Android.mk`.

To add a library the same way:

1. Put the library files under `libs/<name>/`, for example
   `libs/mylib/mylib.cpp`, `libs/mylib/include/mylib/mylib.h` and
   `libs/mylib/mylib.txt` metadata (copy `libs/examplelibs/examplelibs.txt`).
   `sources=` entries are relative to `path=`; `includes=` entries are relative
   to the repository root. Add `header=include/ani/ui/mylib.h` (relative to the
   repository root, pointing at an existing opt-in header) when including that
   header should select the library, like `ani/ui/notify.h`, `ui/toggle.h` and
   `ui/wheel.h` do for the bundled UI libraries.
2. Register it with the installer from `libs/` (or call
   `libs/install.sh mylib/mylib.txt` from the repository root):

   ```sh
   cd libs
   ./install.sh mylib/mylib.txt
   ```

   The installer validates the metadata (including that `header=` exists),
   regenerates `libs/libraries.cmake` (CMake for workspaces and examples) and
   `libs/libraries.mk` (the canonical AIDE module), and re-syncs every AIDE
   example project. Do not add the source, include path or auto-generated
   `Android.mk` / `Application.mk` files manually. You can also scaffold the
   whole library with `make add-file KIND=lib NAME=mylib` (or `make add-lib
   NAME=mylib`), which creates `libs/mylib/` and `include/ani/ui/mylib.h` and
   refreshes the wiring for you; edit `mylib.txt`/sources afterward and rerun
   `libs/install.sh` if metadata or source files change.
3. Include and call it from `ui_main()`:

   ```cpp
   #include "mylib/mylib.h"

   int result = mylib::run();
   ```

4. Build once with `make all` (CMake) and once in AIDE Plus by opening the
   example project (or with `make aide`). The build flow is the same as before
   and both builds see the same source list.

Remove a library with `cd libs && ./remove.sh mylib` (or
`./remove.sh mylib/mylib.txt`). It deletes `libs/mylib`, regenerates both wiring
files and re-syncs the AIDE examples. Removal is refused if another library
still depends on it; for example Keystone cannot be removed while KittyMemoryEx
declares `depends=keystone`. If a library folder is deleted manually instead,
`make check` reports the stale wiring and tells you to run
`python3 scripts/libraries.py generate .` (or reinstall any remaining library)
to regenerate it. If an example source itself includes the removed header,
update or delete that example source as usual.

Rules that keep AIDE happy:

- Library sources are globbed by `libs/libraries.mk` and filtered by
  `ANI_FEATURES`; engine sources stay listed explicitly in `AIDE/jni/Android.mk`
  behind the same feature filters.
- Point `includes=` at the folder that contains the public header directory
  (`libs/mylib/include`), not at the header file itself. Put selectable UI
  headers under `include/ani/ui/` and declare them with
  `header=include/ani/ui/<name>.h`.
- Keep paths relative to `$(PROJECT_ROOT)` for engine and library sources and to
  `$(ANI_PROJECT_DIR)` for the example's own `main.cpp`.
- Prebuilt libraries are declared with `compile=prebuilt-archive` and
  `artifact=libs-android/<abi>/libname.a`; the generator emits the CMake
  imported target and the AIDE `LOCAL_LDLIBS` entry. The Keystone metadata is
  the working example.

## Git in AIDE

AIDE Plus includes Git support (JGit). Pulling updates is manual; there is no
repository auto-update command and no metadata-driven updater.

1. Clone the repository with AIDE's Git command, or with Termux:

   ```sh
   git clone <url> android-native-imgui
   ```

2. Before building, pull the latest sources. In AIDE open the Git panel and
   choose Pull; in Termux run `git pull` in the repository root.
3. If `AIDE/jni/Android.mk` or `examples/` changed, or you added/removed a
   library locally, regenerate the projects:

   ```sh
   ./scripts/sync_aide_examples.sh
   ```

   `libs/install.sh` and `libs/remove.sh` already do this.

4. Open the example folder again and rebuild. AIDE picks up the new
   `jni/main.cpp` and module definition.

The generated example modules are committed, so a pull normally updates them
too. Running the sync script after a pull is still the safe step when you have
local edits.

## Build from the command line

`make aide` shows a menu list just like `make`:

```text
0) All AIDE projects
1) AIDE main (AIDE/jni/main.cpp)
2) AIDE · <name>              # each added AIDE/jni/<name>/ project
3) Example 01 hello menu
...
```

Use `ITEM=` to skip the prompt and `ABI=` to select the architecture:

```sh
make aide                 # list, then build the selected entry (arm64-v8a)
make aide ITEM=1          # AIDE/jni/main.cpp without prompting
make aide ITEM=2          # an added AIDE/jni/<name>/ project
make aide ITEM=0          # all AIDE main, added projects and example projects
make aide ABI=x86_64      # one ABI
AIDE/build.sh armeabi-v7a # direct call, default AIDE main
AIDE/build.sh arm64-v8a aide:<name>            # added AIDE project
AIDE/build.sh arm64-v8a example:01_hello_menu  # one example project
```

With no terminal, `make aide` selects item 1 (AIDE main); `make aide ITEM=0`
builds everything.

Output:

```text
build/aide/<abi>/libs/<abi>/android-native-imgui                        AIDE main
build/aide/<abi>/obj/
build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui           added AIDE project
build/aide/<abi>/examples/<name>/libs/<abi>/android-native-imgui       AIDE example
```

`.github/workflows/build.yaml` builds every AIDE target for all four ABIs with
`make aide ITEM=0 ABI=<abi>` and publishes `aide-main-<abi>`,
`aide-example-<name>-<abi>` and `aide-project-<name>-<abi>` in the
`android-native-imgui-all-abis` artifact.

All ndk-build output from `make aide` and `AIDE/build.sh` stays under
`build/`; nothing is written into the source folders. Building inside the AIDE
app writes `obj/` and `libs/<abi>/android-native-imgui` into the opened project
folder. AIDE targets are not listed in the `make push` / `make run` file menu;
build them with `make aide` or `AIDE/build.sh`, then push or run the output
manually if needed.

To build one example project with the same ndk-build that AIDE uses:

```sh
NDK="${ANDROID_NDK_HOME:-$HOME/android-sdk/ndk/28.2.13676358}"
P="$PWD/AIDE/jni/example/01_hello_menu"
"$NDK/ndk-build" \
    NDK_PROJECT_PATH="$P" \
    APP_BUILD_SCRIPT="$P/jni/Android.mk" \
    NDK_APPLICATION_MK="$P/jni/Application.mk" \
    NDK_OUT="$P/obj" \
    NDK_LIBS_OUT="$P/libs"
```

The executable lands in `$P/libs/arm64-v8a/android-native-imgui`. This is the
command-line equivalent of pressing build in AIDE.

## Keystone

`patchWithAsm()` uses Keystone. The prebuilt archives are committed at:

```text
libs/keystone/libs-android/<abi>/libkeystone.a
```

Public Keystone headers live in `libs/keystone/include`. The generated
`libs/libraries.mk` provides the archive for `$(TARGET_ARCH_ABI)`, and
`Android.mk` adds it to `LOCAL_LDLIBS` when the include scan selects
`keystone` (for example through `ani/memory.h` or `ani/ani.h`), so AIDE builds
that use the assembler have it enabled out of the box for all four ABIs. There is no source-compile step and no `kNO_KEYSTONE` fallback
in the build scripts.

## HTTPS

When the include graph selects `http` (via `ani/http.h`, `ani/net.h` or the
umbrella), `Android.mk` adds the vendored mbedTLS sources
(`$(wildcard $(PROJECT_ROOT)/libs/mbedtls/library/*.c)`) and
`libs/mbedtls/include` from `libs/libraries.mk` to the AIDE module, so HTTPS
works in AIDE builds as well. UI-only AIDE projects skip mbedTLS and `net.cpp`.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| AIDE shows no build action | In the file browser open the folder that contains `jni/` (not `jni/` itself), tap `Open this Native Executable Project`, then press build |
| `No rule to make target '.../android-ndk-aide/sources/src/entry.cpp'` | Remove any `ifndef LOCAL_PATH` guard so the module starts with `LOCAL_PATH := $(call my-dir)`; AIDE defines `LOCAL_PATH` itself |
| Same error after fixing the module | Delete the project's `obj/` and `libs/` folders, then rebuild |
| `main.cpp` not found | Keep `ANI_PROJECT_DIR` relative to `jni/` (`.` for AIDE projects, `../../workspace` in `workspace/jni/Android.mk`) |
| New engine source is missing | Add it to `AIDE/jni/Android.mk`, then rerun the sync script |
| Added AIDE project is not shown in the AIDE app | Browse to the project root `AIDE/jni/<name>/` (it contains `jni/`), tap `Open this Native Executable Project`; or build it with `make aide` and select `AIDE · <name>` |
| AIDE build writes only `AIDE/jni/main.cpp` or outputs in the wrong folder | Browse to the intended project root (a folder containing `jni/`), tap `Open this Native Executable Project` before pressing build; browsing into `jni/` or opening a file does not switch the active project |
| Added AIDE project is not in `make push` / `make run` | Expected: the push/run file menu lists only CMake workspace, example and standalone mode-menu targets. Build AIDE projects with `make aide` (select `AIDE · <name>`) or the AIDE app, then push the binary manually if needed |
| Object folders contain the whole sdcard path | Use a relative `ANI_PROJECT_DIR` instead of an absolute path |
| Images do not appear in example 16 | AIDE builds load runtime files: place `sample.png` and `sample.jpg` in the process working directory or pass absolute paths in the example; `not found` / `cannot decode` windows show the reason. Use CMake for embedded images |
| Fonts are unavailable in example 22 | AIDE does not embed fonts: the binary reads `FontList.txt` and `assets/fonts/` from the project root via `ANI_PROJECT_ROOT_PATH`, or fallback paths (`adb push FontList.txt /data/local/tmp/` and `adb push assets/fonts /data/local/tmp/assets/`). Check logcat for `font: not found: <name>`; custom entries need `make font-add`/`font-rename`/`font-remove` and a binary restart. Use CMake for embedded literal-selected fonts |
| AIDE build fails with a project-root or `/data/local/tmp` font lookup after moving the repo | `ANI_PROJECT_ROOT_PATH` is resolved by ndk-build from the current project path; rebuild after moving the repo, or rely on the cwd/exe/`/data/local/tmp` fallbacks by pushing the files |
| Arabic/Urdu text looks cramped or lines overlap | Rebuild the target after pulling `src/ani/font.cpp`, `src/ani/shaping.cpp`, `core/imgui/imgui_draw.cpp` and run `scripts/sync_aide_examples.sh`; old binaries lack the metric `ExtraSizeScale` and line-height fixes |
| Example 17 shows nothing | It needs stdin; run it from a terminal or pipe `admin` |
| AIDE only offers APK projects | Use `make aide` or `AIDE/build.sh` on that AIDE version |
