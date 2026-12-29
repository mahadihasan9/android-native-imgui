# Project note: android-native-imgui

> **Audience:** the next human developer or AI coding agent working on this
> repository. This is the maintainer hand-off: what exists, what is verified,
> how the pieces fit together, what must not be broken, and exact recipes for
> changing the project.
>
> For user-facing material see [README.md](README.md) (visual overview and quick
> reference), [docs.md](docs.md) (beginner guide from zero) and
> [AIDE/README.md](AIDE/README.md) (AIDE Plus / ndk-build details). If this file
> or any doc disagrees with the code, trust the code and update the doc in the
> same change.

**Contents:** [0. Orientation](#0-orientation-for-humans-and-ai-agents) ·
[1. Goal](#1-goal) · [2. Status](#2-current-status) ·
[3. Layout](#3-repository-layout) · [4. Build system](#4-build-system) ·
[5. Runtime flow](#5-runtime-flow) · [6. Input path](#6-input-path) ·
[7. Public API](#7-public-api) · [8. Config](#8-config) ·
[9. Libraries](#9-libraries-and-metadata) · [10. Gotchas](#10-gotchas-and-known-issues) ·
[11. Change recipes](#11-change-recipes) · [12. Device tests](#12-device-test-checklist) ·
[13. Roadmap](#13-roadmap-ideas) · [14. Verification / commands](#14-verification-matrix-and-quick-commands) ·
[15. Style rules](#15-style-rules-and-license)

## 0. Orientation for humans and AI agents

### 0.1 Quick mental model

`android-native-imgui` compiles one standalone rooted-Android executable per
ABI. The entire application UI is a single user function, `void ui_main()`,
called about 60 times per second by the engine in `src/ani/engine.cpp`. The
engine owns the Android surface, OpenGL ES 3 context, Dear ImGui context, touch
and keyboard input, on-screen keyboard, fonts, config, HTTP/HTTPS, memory
patching and terminal helpers.

- **CMake build** (desktop host cross-compiling for Android): entry
  `CMakeLists.txt`, library wiring from `libs/libraries.cmake`, UI sources
  globbed from `workspace/*.cpp` and `examples/*.cpp`, binaries under
  `build/<abi>/`. `scripts/features.py` scans each target's source plus
  `src/entry.cpp` and selects feature sources/macros/libraries from the include
  graph; one object core is cached per unique feature-token signature.
- **AIDE Plus / ndk-build** (on-device native build): canonical module
  `AIDE/jni/Android.mk` + `AIDE/jni/Application.mk`, library wiring from
  `libs/libraries.mk`, default UI `AIDE/jni/main.cpp`, synced example projects
  under `AIDE/jni/example/<name>/jni/`, added projects under
  `AIDE/jni/<name>/jni/`, command-line output under `build/aide/<abi>/`.
  `scripts/features.py` computes `ANI_FEATURES`, with the POSIX
  `scripts/features.sh` fallback on devices without `python3` (AIDE app shell),
  and filters engine sources, library sources/includes/link flags. If both
  scans fail, the token list is empty and only the minimal base engine + ImGui
  is selected, never every feature/library.
- **No APK, no Java/Kotlin layer, no Gradle.** AIDE is used only as a native
  C++/ndk-build front-end for `BUILD_EXECUTABLE`.
- **Libraries are metadata-driven.** `libs/*/*.txt` plus
  `libs/install.sh` / `libs/remove.sh` regenerate both build systems and resync
  AIDE examples. Never wire a library by hand into `CMakeLists.txt` or
  `AIDE/jni/Android.mk`.
- **Public headers are split by feature.** `include/ani/ani.h` stays the
  compatibility umbrella header; `ui.h`, `keyboard.h`, `log.h`, `config.h`,
  `http.h` (with `net.h` as compatibility alias), `memory.h`, `terminal.h`,
  `images.h`, `video.h`, `audio.h` and `font.h` are lightweight feature headers.
  `ui.h` includes only `imgui.h`; optional UI libraries are opt-in headers under
  `include/ani/ui/` (`notify.h`, `toggle.h`, `wheel.h`, `knob.h`, `spinner.h`,
  `search.h`, `filebrowser.h`, `datepicker.h`, `datepicker_emarti.h`,
  `datetime.h`; `libs.h` aggregates all optional UI headers and exposes the
  `ani::ui::uiModules()`/`libs()` registry vector), each selected by the
  `header=` entry in its library metadata. Optional modules provide `ani::ui::`
  wrappers (`toggle`, `knob`, `knobInt`, `Spinner*`, `searchBar`, `pickFile`,
  `datePicker`, `DatePicker`, wheel helpers, datetime widgets); `NotifyType` and
  `notify()` stay global so callers keep writing `NotifyType::Success` and
  `notify(...)`.
- **Keystone is prebuilt only.** Archives live at
  `libs/keystone/libs-android/<abi>/libkeystone.a` for all four ABIs.
- **Feature compilation is selective.** `ui.h`-only code builds only the base
  engine and ImGui; including `ani/ui/notify.h`, `ani/ui/toggle.h`,
  `ani/ui/wheel.h`, `ani/ui/knob.h`, `ani/ui/spinner.h`, `ani/ui/search.h`,
  `ani/ui/filebrowser.h`, `ani/ui/datepicker.h` or `ani/ui/datepicker_emarti.h`
  selects `imgui-notify`, `imgui-toggle`, `imgui-wheels`, `imgui-knobs`,
  `imgui-spinner`, `imgui-search`, `imgui-filebrowser`, `imgui-datepicker` or
  `imgui-datepicker-emarti` via the `header=` metadata entry
  (`include/ani/ui/*.h`), while `config`,
  `http`, `memory`, `log`, `terminal` and media sources plus selected libs are
  added only when reached from the include graph. `images`, `video` and `audio`
  implementations live under `libs/` and are selected by their headers;
  `font.h` selects font code, HarfBuzz, bidi and CMake font embedding (literal
  `ani::font::get()` calls decide which font files are embedded). `ani/ani.h`
  remains the all-features compatibility umbrella (including media and font),
  but it is not the default: it increases compile time by selecting every
  feature/media library, so the examples, workspaces and `make add-file`
  templates include only the lightweight headers they need.

### 0.2 Documentation map

| File | Purpose |
| --- | --- |
| `README.md` | Visual overview, quick start, command tables, built-in summary, screenshots, support links |
| `docs.md` | Beginner guide: how a frame works, ImGui from zero, every built-in, every example, library recipe, FAQ |
| `AIDE/README.md` | AIDE Plus project layout, in-app build steps, ndk-build wrapper and troubleshooting |
| `note.md` | This file: internals, invariants, change recipes, verification checklist and known gotchas |

### 0.3 Start-of-session checklist

Run these before editing anything:

```sh
git status --short
git log --oneline -5
make check
```

`make check` is fast and validates the environment, NDK detection, metadata,
paths, feature-token selection and generated wiring (414 checks at the last
update). It does **not** compile code. After changes, run the relevant real builds from
[section 14](#14-verification-matrix-and-quick-commands).

### 0.4 Where to go for a change

| I want to... | Edit | Then |
| --- | --- | --- |
| Change the menu UI | `workspace/main.cpp`, `workspace/tmp.cpp`, or a `workspace/<name>.cpp` | `make main` or `make ITEM=n` |
| Add a workspace UI | `make add-file` (choose Workspace) or create `workspace/<name>.cpp` | `make` menu picks it up automatically |
| Add an AIDE project | `make add-file` (choose AIDE) or `KIND=aide NAME=<name>` | `make aide`, then select `AIDE · <name>` |
| Add a library | `make add-file KIND=lib NAME=<name>` (or `make add-lib NAME=<name>`) | edit `libs/<name>/`, include `ani/ui/<name>.h`, `make check` + build |
| Add or edit an example | `examples/NN_name.cpp` | `make all`; run `./scripts/sync_aide_examples.sh` for AIDE copies |
| Add a built-in function | `include/ani/<feature>.h` or `include/ani/ui/<name>.h`, `src/ani/*.cpp`, `CMakeLists.txt`, `AIDE/jni/Android.mk` | `make main`, `make aide`, docs |
| Add/remove a library | `libs/<name>/<name>.txt` and sources | `cd libs && ./install.sh <name>/<name>.txt` (or `./remove.sh <name>`) |
| Change AIDE project wiring | `AIDE/jni/Android.mk` / `AIDE/jni/Application.mk` | `./scripts/sync_aide_examples.sh`, then `make aide` |
| Add or change a font | `FontList.txt`, `make font-add path/font.ttf`, `make font-rename`, `make font-remove`, `assets/fonts/`, `scripts/font_list.sh`, `scripts/add_font.sh`, `scripts/rename_font.sh`, `scripts/remove_font.sh`, `scripts/font_map.py` | rebuild literal `ani::font::get("name")` targets (CMake tracks `FontList.txt`); AIDE reads `FontList.txt`/`assets/fonts/` at runtime via `ANI_PROJECT_ROOT_PATH` |
| Change build menus or push/run flow | `Makefile`, `scripts/menu.sh`, `scripts/aide_menu.sh`, `scripts/add_file.sh`, `scripts/push_run.sh`, `AIDE/build.sh` | test with fake adb or real device |
| Change embedded assets | `assets/images/`, `assets/videos/`, `assets/audio/`, `assets/fonts/`, `assets/certs/ca-bundle.pem`, `cmake/*.cmake`, `scripts/embed_fonts.py` | `make all` (CMake only; AIDE has no embed step) |
| Change CI or releases | `.github/workflows/build.yaml` | check all four ABIs, every target and artifact names |

### 0.5 Current feature snapshot

These behaviors are implemented and verified in the current tree:

- `make` lists workspaces and examples and builds one item or all.
- `make add-file` asks for **workspace**, **AIDE** or **library**, validates
  the name, never overwrites, and creates a template:
  - Workspace: `workspace/<name>.cpp` with CMake target
    `android-native-imgui-<name>`, MIT header and an **Exit** button.
  - AIDE: a separate standalone project folder `AIDE/jni/<name>/` containing
    `jni/<name>.cpp`, `jni/Android.mk` and `jni/Application.mk`, generated from
    the canonical AIDE files like the example projects (relative root and
    source name adjusted).
  - Library: `libs/<name>/{<name>.cpp, include/<name>/<name>.h, <name>.txt}`
    plus `include/ani/ui/<name>.h`, with `header=include/ani/ui/<name>.h` in the
    metadata; wiring is refreshed through `libs/install.sh`. `make add-lib
    NAME=<name>` is the shorthand alias.
- `make aide` shows a menu with AIDE main, every added AIDE project, and all 27
  synced AIDE examples; `ITEM=n` or `ITEM=0` works non-interactively.
- `make push` and `make run` first show the file menu (workspace files,
  examples and the standalone mode-menu targets; AIDE targets are intentionally
  not listed), auto-build the selected target if its binary is missing, then
  select a device, push to `/data/local/tmp/<key>`, `chmod 755` and (for `run`)
  launch with `su -c`.
- Every workspace, example, synced AIDE example, default AIDE UI and generated
  template has an **Exit** button calling `ani::requestExit()`.
- Public headers are split into lightweight feature headers (`ui.h`, `keyboard.h`,
  `log.h`, `config.h`, `http.h`, `memory.h`, `terminal.h`, `images.h`,
  `video.h`, `audio.h`, `font.h`) plus opt-in UI headers (`ui/notify.h`,
  `ui/toggle.h`, `ui/wheel.h`, `ui/knob.h`, `ui/spinner.h`, `ui/search.h`,
  `ui/filebrowser.h`, `ui/datepicker.h`, `ui/datepicker_emarti.h`,
  `ui/datetime.h`; `ui/libs.h` aggregates them) while `ani/ani.h` remains the umbrella and
  `ani/net.h` aliases `ani/http.h`. `ani/ui.h` includes only `imgui.h`; each
  optional UI library declares its selectable header with `header=` metadata
  (`imgui-notify` → `include/ani/ui/notify.h`, `imgui-toggle` →
  `include/ani/ui/toggle.h`, `imgui-wheels` → `include/ani/ui/wheel.h`,
  `imgui-knobs` → `include/ani/ui/knob.h`, `imgui-spinner` →
  `include/ani/ui/spinner.h`, `imgui-search` → `include/ani/ui/search.h`,
  `imgui-filebrowser` → `include/ani/ui/filebrowser.h`, `imgui-datepicker` →
  `include/ani/ui/datepicker.h`, `imgui-datepicker-emarti` →
  `include/ani/ui/datepicker_emarti.h`). The engine creates
  and destroys the `ImSearch` context under `ANI_FEATURE_SEARCH` in both CMake
  and AIDE. `ani::appOpen(package)`/`ani::appClose(package)` in `ani/ui.h` and
  `src/ani/engine.cpp` launch the package launcher activity with `am start`
  and stop it with `am force-stop` via fork/exec (no shell, package-name
  validation). `showImage(path, height, width, separateWindow)` keeps
  default inline behavior and adds persistent separate windows with titlebar
  minimize/collapse and close buttons (closing hides the window even when
  `showImage()` is called every frame); CMake resolves embedded bytes, AIDE
  loads runtime PNG/JPEG files via stb_image. `showVideo()` and
  `ani::video::Player` decode MP4 through platform `MediaExtractor` +
  `MediaCodec` (`libmediandk`); supported audio tracks use MediaCodec + OpenSL ES
  (`libOpenSLES`). CMake embeds `assets/videos/*.mp4` up to
  `ANI_VIDEO_MAX_BYTES` (default 16 MiB; larger files are skipped with a warning
  and loaded from runtime paths), AIDE uses runtime paths; path prefixes can
  force runtime or embedded selection. Separate video windows also use titlebar
  minimize/collapse and close buttons. `showAudio()` and `ani::audio::Player`
  are a separate MP3-only helper (`audio.h` / `libs/audio/audio.cpp`,
  `libmediandk` + `libOpenSLES`) with Play/Pause, `-10s`, `+10s` and Audio
  ON/OFF controls plus
  titlebar minimize/collapse and close buttons in separate mode. CMake embeds
  `assets/audio/*.mp3` up to `ANI_AUDIO_MAX_BYTES` (default 16 MiB; larger files
  are skipped with a warning) and extracts bytes to a temp file; runtime files
  and `assets/audio/<basename>` also resolve, AIDE reads runtime files only.
- Font feature (`ani/font.h`): six Noto fonts live in `assets/fonts/`
  (`NotoSans-Regular.ttf`, `NotoSansBengali-Regular.ttf`,
  `NotoSansDevanagari-Regular.ttf`, `NotoSansArabic-Regular.ttf`,
  `NotoNastaliqUrdu-Regular.ttf`, `NotoSansCJK-Regular.ttc`) with license
  `assets/fonts/OFL.txt`, registered by name in root `FontList.txt`
  (`name = assets/fonts/file`). `ani::font::init()`/`ani::font::get(name)`
  lazily add and cache an `ImFont*` through ImGui 1.93's dynamic atlas and
  return `nullptr` when unavailable. Built-in aliases map `latin`/`cyrillic`/
  `russian`/`turkish` to NotoSans Regular, `bangla`/`bengali` to Bengali,
  `hindi`/`devanagari` to Devanagari, `arabic` to Arabic, `urdu` to Nastaliq
  Urdu, `cjk`/`japanese` to CJK face 0, `korean` face 1, `chinese` face 2.
  Runtime lookup reads `FontList.txt` from candidate roots
  (`ANI_PROJECT_ROOT_PATH`, cwd, executable dir and ancestors,
  `/data/local/tmp`), accepts direct `/` paths, resolves relative/absolute
  listed values plus `assets/font/` alias and case-insensitive basename/stem
  matches, and falls back to `assets/fonts`/`assets/font`/`fonts` under those
  roots plus `/data/local/tmp/assets/fonts`, `/data/local/tmp/fonts` and
  `/system/fonts`. The runtime loader reads `head`/`hhea` metrics for
  memory/file fonts (including TTC faces) and sets
  `ImFontConfig::ExtraSizeScale = clamp(ratio / 1.15, 1.0, 2.5)` when the
  ascender-descender ratio exceeds 1.6 em (Arabic/Urdu), leaving near-Latin
  and CJK fonts at 1.0; ImGui's baked ascent/descent applies the scale once
  and shaped line height is `max(size, baked->Ascent - baked->Descent)` for
  scaled fonts. Base/default font size is
  `max(24, 30 * clamp(min(display.x, display.y) / 1080, 0.55, 4.0))` in both
  `font.cpp` and `fonts.cpp`. Including `ani/font.h` selects the `font`
  feature, which compiles font code, `shaping.cpp`, HarfBuzz and bidi. CMake
  additionally scans target source/local includes for literal
  `ani::font::get("...")` calls (`scripts/select_fonts.py`), resolves names
  through `FontList.txt` (`scripts/font_map.py`), and emits only the needed
  fonts via `scripts/embed_fonts.py` into a per-target generated registry +
  `.incbin` `.S` blob under `ANI_FONT_MAX_BYTES` (default 32 MiB); a target
  with no literal calls embeds no font blobs, and `FontList.txt` + font files
  are build dependencies. AIDE compiles `font.cpp` and `shaping.cpp` with
  `-DANI_FEATURE_FONT` but does not embed (`ANI_HAS_EMBEDDED_FONTS` stays
  undefined) and finds project-root `FontList.txt`/`assets/fonts/` via the
  compile-time `ANI_PROJECT_ROOT_PATH=$(PROJECT_ROOT)` definition.
  `make font-add path/font.ttf [NAME=name] [FORCE=1]` validates
  `.ttf`/`.otf`/`.ttc` and the header, rejects reserved aliases, copies to
  `assets/fonts/<name>.<ext>`, and updates `FontList.txt`;
  `make font-rename OLD NEW` moves the file and registry entry;
  `make font-remove NAME` drops the entry and deletes the file only when
  unused. All three are POSIX shell (no Python). Example 22
  (`examples/22_font_languages.cpp`) demonstrates aliases and a dynamic runtime
  lookup with a display-responsive window. Bundled HarfBuzz 15.2.0 and MIT
  bidi libraries power shaping and right-to-left ordering for
  Bangla/Hindi/Arabic/Urdu through minimal ImGui measure/wrap/render hooks;
  plain Latin/Cyrillic/Turkish/CJK stays on the existing fast path.
  Single-source aliases do not merge missing scripts, and InputText
  cursor/editing remains UTF-8 code-point based.
- Library wiring comes only from metadata via `libs/install.sh` /
  `libs/remove.sh`; Keystone is linked from prebuilt archives only.
- `unityscan` (Unity IL2CPP heap scanner and method invoker) is an in-tree
  library wired through `libs/unityscan/unityscan.txt`; `ani/memory.h` includes
  its public header and selects it with KittyMemoryEx. It exposes remote
  `il2cpp_runtime_invoke` method calls, managed strings/arrays, unboxing, icall
  resolution and static-field reading through cached target `libil2cpp.so`
  symbols and ptrace calls. Example 21 (`examples/21_unityscan_scanner.cpp`)
  demonstrates attaching, class lookup, metadata string inspection, first/all
  object scans, optional field validation, field read/write, method lookup and
  invocation (`findMethod`, `invoke`/`invokeVoid`, `unbox`, `makeValueArg`),
  static-field reads by name, managed strings/arrays (`newString`/`readString`,
  `newArray`/`readArray`), icall resolution and a collapsible API guide.

### 0.6 Hard rules and invariants

Do not break these without a deliberate, documented design change:

1. **Standalone native executable only.** Rooted Android, `BUILD_EXECUTABLE` /
   CMake, no APK/APK project, no Java/Kotlin/Gradle, no dependency on an app
   package for the engine.
2. **No code comments except the MIT license header** in project-authored
   source, build and script files. Third-party code keeps its own headers and
   licenses and is not reformatted.
3. **Keep the license header** at the top of every project-authored file:
   `Copyright (c) 2026 Mahadi Bin Iqbal / islammdmahadi943@gmail.com / MIT License`.
4. **Never hand-wire libraries** in `CMakeLists.txt` or `AIDE/jni/Android.mk`.
   Add/change metadata (or scaffold with `make add-file KIND=lib NAME=<name>`),
   then run `libs/install.sh` or `libs/remove.sh`; those regenerate
   `libs/libraries.cmake` and `libs/libraries.mk` and run
   `scripts/sync_aide_examples.sh`.
5. **Keystone is never compiled from source.** Use the committed prebuilt
   archives and public headers under `libs/keystone`; both build systems link
   the archive for the selected ABI.
6. **AIDE module rules.**
   - Every AIDE `Android.mk` starts with an unconditional
     `LOCAL_PATH := $(call my-dir)`. Never wrap it in `ifndef LOCAL_PATH`;
     AIDE pre-defines `LOCAL_PATH` before reading the module.
   - Use `ANI_PROJECT_DIR` for project-relative source paths and keep it
     relative (`.` inside a project's `jni/` folder).
7. **C++ standard split.** CMake builds C++20; AIDE/ndk-build intentionally
   uses `-std=c++17`. Keep shared engine, library and workspace code compatible
   with both (avoid C++20-only library features in shared code).
8. **Generated AIDE examples are copies.** Edit `examples/*.cpp` or the
   canonical `AIDE/jni/Android.mk` / `AIDE/jni/Application.mk`, then run
   `./scripts/sync_aide_examples.sh`. Do not hand-edit synced copies as the
   source of truth.
9. **Do not store credentials.** Never commit tokens, passwords, or put them in
   git remote URLs/config. If authentication is needed, use a temporary helper
   (for example `GIT_ASKPASS`) and remove it afterward.
10. **Do not add libcurl/cpr or another TLS stack.** The HTTP client is
    in-house in `src/ani/net.cpp`; HTTPS uses the vendored mbedTLS tree.
11. **Do not manually call `ImFontAtlas::Build()`.** ImGui 1.93 builds fonts on
    demand after the OpenGL3 backend sets
    `ImGuiBackendFlags_RendererHasTextures`. `ani::font::get()` may add an
    `ImFont` lazily at any time via `AddFontFromMemoryTTF` (embedded) or
    `AddFontFromFileTTF` (runtime); keep `FontDataOwnedByAtlas = false` for
    static/embedded font blobs and the icon data.
12. **Keep `style.TouchExtraPadding = (0, 0)`** unless the resize border is
    reduced at the same time; otherwise the top border steals taps from the
    collapse button.
13. **Keep docs in sync with behavior.** When a command, output path, API,
    layout or limit changes, update `README.md`, `docs.md`,
    `AIDE/README.md`, this file and `Makefile` help together.
14. **Do not hard-code `/data/local/tmp` inside the binary.** Config and asset
    paths come from the executable location; `/data/local/tmp` is only the
    build-script push destination. Video temp extraction tries `$TMPDIR`, the
    executable directory, `/tmp` and `.` in that order.
15. **Keep the header split backward-compatible.** `include/ani/ani.h` must keep
    including all feature headers so existing `#include "ani/ani.h"` code still
    compiles; `ani/net.h` stays an alias for `ani/http.h`; existing function
    signatures (including `showImage()`) do not change. `ui.h` includes only
    `imgui.h` and the base lifecycle/display/touch API: it must not pull in
    `imgui_notify.h`, `imgui_toggle.h`, `imgui-wheels.h`, `imgui-knobs.h`,
    `imspinner*.h`, `imsearch.h`, `ImGuiFileBrowser.h`, `nlohmann/json.hpp`,
    `KittyMemoryMgr.hpp` or `imgui_internal.h`. Optional UI widgets live in
    `include/ani/ui/*.h` and are selected by `header=` metadata; `notify()` uses
    the `NotifyType` enum (`Success=0`, `Warning=1`, `Error=2`, `Info=3`,
    default `NotifyType::Success`), not numeric literals. Engine code that calls
    notify APIs is gated by `ANI_FEATURE_NOTIFY`.
16. **Keep FontList.txt, aliases and assets in sync.** Root `FontList.txt`
    (`name = assets/fonts/file`) is the canonical registry. Built-in alias
    names/faces in `scripts/font_map.py` (`ALIASES`) and `src/ani/font.cpp`
    (`kAliases`) must match its entries, and the referenced files must exist in
    `assets/fonts/` with the OFL license. `make font-add`/`font-rename`/
    `font-remove` keep custom entries in sync and reserve built-ins. Keep
    `ANI_PROJECT_ROOT_PATH` defined in `CMakeLists.txt` (`${ANI_ROOT}`) and
    `AIDE/jni/Android.mk` (`$(PROJECT_ROOT)`), then synced to examples, so AIDE
    runtime font lookup finds project-root `FontList.txt` and `assets/fonts/`.
    CMake embeds only literal `ani::font::get("name")` calls discovered by
    `scripts/select_fonts.py`; dynamic names are runtime-only. Do not embed all
    fonts unconditionally.

### 0.7 Definition of done

Before calling a change complete:

- [ ] Relevant builds pass: `make main`, `make all`, `make aide ITEM=0`, or the
      targeted command for the change.
- [ ] `make check` passes.
- [ ] New behavior was tested (menu/script/device as applicable).
- [ ] No stale file paths, flat AIDE references or old API names remain in docs
      (`grep` the docs for the old name).
- [ ] Generated files are consistent (`libs/libraries.cmake`,
      `libs/libraries.mk`, `AIDE/jni/example/*` after sync).
- [ ] `git diff --check` passes and no secrets/artifacts are staged.

---

## 1. Goal

`android-native-imgui` is a standalone rooted-Android executable. You write one
function, `void ui_main()`, in `workspace/main.cpp` (or any workspace/example
source). Everything needed to show and drive an ImGui menu is linked into the
executable:

- Dear ImGui (base, not a library) with an OpenGL ES 3 backend
- Surface creation on top of SurfaceFlinger through `ANativeWindowCreator`
- evdev touch/keyboard input, with `/dev/uinput` passthrough
- on-screen keyboard for text fields (no IME available to a bare executable)
- encrypted or plain JSON config next to the binary
- HTTP/HTTPS client with a cpr-like API (mbedTLS TLS 1.2)
- toast notifications, animated toggles
- KittyMemoryEx with Keystone assembler (`patchWithAsm`)
- AIDE / ndk-build files
- an **Exit** button convention using `ani::requestExit()`

The binary is PIE with static C++ and static third-party code. It cannot be
fully static because Android graphics is reached through `dlopen`/system
libraries.

## 2. Current status

### 2.1 Done and verified on the Linux host

Verified with NDK 28.2.13676358, CMake 3.28.3 and Ninja 1.11.1:

- `make` opens the interactive build menu; `0` builds everything, `1..N` builds
  one item, then it asks for the ABI (`1..4`, `0` = all ABIs, Enter = `1`).
- `make add-file` creates `workspace/<name>.cpp` or a separate standalone AIDE
  project folder `AIDE/jni/<name>/` with `jni/<name>.cpp`, `jni/Android.mk`
  and `jni/Application.mk` (copied like the example projects with relative
  root/source adjusted), all with an Exit button. New workspace files appear in
  `make`; new AIDE projects appear in `make aide` and open in the AIDE app as
  `AIDE/jni/<name>`.
- `make add-file KIND=workspace NAME=<name>` and
  `make add-file KIND=aide NAME=<name>` work without prompts; invalid names are
  rejected and existing files/folders are never overwritten.
- All workspaces, examples, synced AIDE examples and the default AIDE UI have an
  Exit button calling `ani::requestExit()`.
- `make all` builds both workspaces and all 27 examples.
- `make main` builds `android-native-imgui` and
  `android-native-imgui-tmp` (plus any added workspace files).
- `make push` / `make run` first show a file menu like `make` (workspace,
  examples and the standalone mode-menu targets; AIDE targets are not listed),
  build the selected target if it is not built yet, then select an adb device,
  push to `/data/local/tmp/<key>` and `chmod 755`; `make run` launches with
  `su -c`. Tested with workspace, example and Sniper 3D targets, including
  auto-build of a missing output.
- `make check` reports ready and prints the auto-detected NDK path; it passes
  all metadata, wiring, feature-selection and AIDE module checks.
- Config supports `saveConfig(data, path, NULL)` plain, `saveConfig(data, path,
  "password")` (`ANI2`) and `loadConfig(NULL|"password", path)`. Legacy
  default-path boolean save/zero-argument load overloads are compatibility-only.
- Selective feature compilation works in CMake and AIDE/ndk-build:
  `scripts/features.py` and `scripts/features.sh` tokenize the include graph,
  map feature headers (including `font.h`) and metadata `header=` entries to
  tokens; a `ui.h`-only build compiles only base engine + ImGui (no
  imgui-notify/toggle/wheels/knobs, imgui-spinner, imgui-search,
  imgui-filebrowser, imgui-datepicker, imgui-datepicker-emarti,
  config/HTTP/mbedTLS/memory/log/terminal, media libraries under `libs/`,
  font/HarfBuzz/bidi or embedded assets), while including
  `ani/ui/notify.h`/`toggle.h`/`wheel.h`/`knob.h`/`spinner.h`/`search.h`/
  `filebrowser.h`/`datepicker.h`/`datepicker_emarti.h` selects the matching UI
  library; `ani/ui/datetime.h` is header-only and `ani/ui/libs.h` aggregates
  all optional UI headers. Umbrella `ani/ani.h` targets
  still select all media features plus font. `CMakeLists.txt` caches one core
  per token signature and gates `ANI_FEATURE_NOTIFY`/`TOGGLE`/`WHEELS`/`SEARCH`;
  `AIDE/jni/Android.mk` filters the same tokens into ndk-build variables. An
  empty/failed scan selects the base-only build instead of the old hardcoded
  notify/toggle fallback.
- Date/time additions (example 27, synced AIDE project and screenshot):
  `libs/imgui-datepicker` (`ani/ui/datepicker.h`, source-glob
  `ImGuiDatePicker.cpp`, `ani::ui::datePicker`/`datePickerEx` wrapping
  `ImGui::DatePicker`/`DatePickerEx`, MIT, patched for POSIX `gmtime_r` and
  ImGui 1.93 `PushFont(font, size)`), `libs/imgui-datepicker-emarti`
  (`ani/ui/datepicker_emarti.h`, header-only `ani::ui::DatePicker` popup with
  font-scaled column widths, MIT),
  and header-only `include/ani/ui/datetime.h` (`analogClock`, `analogDate`,
  `digitalDateTime`, digital formatters, `localNow`). The clock and digital
  time accept AM/PM options (`showAmPm`, `use24Hour`) plus an AM/PM toggle in
  example 27 (`27_datetime_demo.cpp`); `formatDigitalTime` supports both 24-hour
  and 12-hour `AM/PM` output. `ani/ui/libs.h` aggregates every optional UI
  module without changing lightweight `ani/ui.h`, exposes the
  `ani::ui::uiModules()`/`libs()` vector, and `ani/ani.h` includes the new
  headers too. Example 27 shows the analog clock/date dials, digital date/time
  table and both date pickers; screenshot `docs/screenshots/27_datetime_demo.png`.
- New UI libraries (examples 23-26, synced AIDE projects and screenshots),
  all exposed under `ani::ui::`:
  `libs/imgui-knobs` (`ani/ui/knob.h`, source-glob, `ani::ui::knob/knobInt`),
  header-only `libs/imgui-spinner` (`ani/ui/spinner.h`, `ani::ui::Spinner*`),
  `libs/imgui-search` (`ani/ui/search.h`, `ani::ui::searchBar` accepting a
  vector or JSON object, rendering JSON rows as `key : value` and searching by
  key, plus `ani::ui::BeginSearch/SearchBar/SearchableItem/EndSearch`;
  including `<nlohmann/json.hpp>` also selects the header-only `nlohmann` root,
  and the engine creates/destroys the ImSearch context under
  `ANI_FEATURE_SEARCH`) and `libs/imgui-filebrowser`
  (`ani/ui/filebrowser.h`, `ani::ui::ImGuiFileBrowser::showFileDialog` with
  `Dirent` support files, `<-`/`->` navigation history and a default start
  directory of `/storage/emulated/0` or `/sdcard`, plus one-call
  `ani::ui::pickFile(buttonText, outPath, extensions, mode, startDir)` helper
  with persistent per-button state, customizable button text and optional
  start directory). All are MIT-compatible upstreams, selected solely by
  `header=` metadata and built by both CMake and AIDE. Examples 16/19/20 use
  `pickFile` for runtime image, video and audio selection while retaining
  manual path fields; example 19 uses `ani::ui::toggle` for play/pause instead
  of a plain Toggle button, and all examples/mode-menus call
  `ani::ui::toggle` rather than `ImGui::Toggle`. The on-screen
  keyboard bottom row now includes `Shift` (`KeyShift`) which toggles uppercase
  letters/shifted symbols with active highlight and resets after a character or
  `?123` layout switch.
- Video feature (`ani/video.h` / `ani/ani.h`): `libs/video/video.cpp` compiles
  `MediaExtractor` + `MediaCodec` decoding, size-aware YUV420 to RGBA conversion
  (capped at 1280 edge and 1280x720 pixels, two-buffer decode budget, stale-frame
  discard), GL texture upload, optional MediaCodec audio decode/OpenSL ES
  playback, play/pause/seek and audio toggles, inline and persistent
  separate-window modes, and `assets/videos/*.mp4` embedding via
  `cmake/embed_videos.cmake`. `ANI_VIDEO_MAX_BYTES` (default 16777216 = 16 MiB)
  is a hard embed cutoff: oversized MP4s are never embedded and are skipped
  before hex conversion with a warning, leaving them as runtime files. Runtime
  files can exceed 16 MiB, but large/high-resolution/high-bitrate clips may
  lag/stutter, drop frames, exhaust decoder/memory resources or fail to
  open/render on weaker devices; the 1280-edge / 1280x720 cap only limits
  converted output frames. Keep runtime clips moderate for reliable playback.
  Runtime files are auto-detected; `file:`/`path:` and
  `asset:`/`embedded:` force lookup modes; `showVideoFile()` forces runtime
  files. CMake links `mediandk` and OpenSLES; AIDE adds `-lmediandk -lOpenSLES`.
  Context creation in `engine.cpp` calls `drawImageWindows()` then
  `drawVideoWindows()` after `ui_main()`; shutdown calls `resetVideos()`.
- Audio feature (`ani/audio.h` / `ani/ani.h`): `libs/audio/audio.cpp` is separate
  from video and accepts MP3 only (`audio/mpeg`/`audio/mp3`). It uses
  `MediaExtractor` + audio `MediaCodec` + OpenSL ES PCM queue, and shows
  Play/Pause, `-10s`, `+10s` and Audio ON/OFF controls (OFF releases
  decoder/output, ON reopens and restarts, Play/Pause pauses/resumes without
  releasing resources, seeks flush/reposition the decoder and reset the queue),
  supports inline or persistent separate windows, and resolves runtime paths or
  `assets/audio/<basename>`. CMake selects `libs/audio/audio.cpp` and links
  `mediandk OpenSLES`; AIDE adds `-DANI_FEATURE_AUDIO` and the same libraries.
  `engine.cpp` calls `drawAudioWindows()`/`resetAudios()` when enabled.
- Font feature (`ani/font.h`, included directly or through `ani/ani.h`):
  `src/ani/font.cpp` provides lazy `ani::font::init()`/`ani::font::get(name)`
  with the built-in Noto aliases and runtime lookup; including `ani/font.h`
  selects the `font` token and compiles `font.cpp`/`shaping.cpp` plus HarfBuzz
  and bidi. CMake scans literal `get("...")` names per target
  (`scripts/select_fonts.py`), generates a per-target registry and `.incbin`
  assembly blob (`scripts/embed_fonts.py`) under `ANI_FONT_MAX_BYTES`
  (33554432), and compiles that generated target with
  `ANI_HAS_EMBEDDED_FONTS`; targets with no literal calls embed no font blobs.
  `FontList.txt` and the font files are dependencies of the embed command.
  `scripts/font_map.py` resolves names from `FontList.txt` before the built-in
  alias fallback. AIDE compiles `font.cpp`/`shaping.cpp` with
  `-DANI_FEATURE_FONT` and `-DANI_PROJECT_ROOT_PATH=\"$(PROJECT_ROOT)\"`,
  leaves `ANI_HAS_EMBEDDED_FONTS` undefined, and reads `FontList.txt`/font
  files from the project root or runtime search paths. `make font-add`,
  `make font-rename` and `make font-remove` are POSIX shell helpers
  (`scripts/font_list.sh`), update `FontList.txt`, and were tested on a copied
  Bengali font including `FontList.txt` restoration. Host verification:
  arm64-v8a CMake builds of example 22, 19, 20 and empty-font targets succeeded;
  example 22 embeds all six Noto files, example 01 compiles no font data.
  Example 22's synced AIDE project builds with ndk-build (including the
  `ANI_PROJECT_ROOT_PATH` define).
- Prebuilt Keystone archives for all four ABIs and public headers live in
  `libs/keystone`; both CMake and AIDE link them directly (only for targets
  selecting memory/Keystone) with no Keystone source compile.
- In-tree Unity IL2CPP heap scanner and method invoker `unityscan` is wired as
  a source-glob library with `depends=kittymemoryex`; `ani/memory.h` includes
  `unityscan/unityscan.h` and feature selection includes the `unityscan` token.
  `findClass()` validates any consistent valid `byval_arg`/`this_arg` IL2CPP
  type kind so it can also resolve `System.String`, `System.Int32` and
  `UnityEngine.Mathf` for method/array APIs. Method invocation, managed
  strings/arrays, unboxing, icall resolution and static-field reads use cached
  target `libil2cpp.so` symbols (`elfScanner.findElf("libil2cpp.so")` +
  `findSymbol()`) and 5000 ms-timeout ptrace calls through
  `KittyMemoryMgr::trace`. Example 21 (`examples/21_unityscan_scanner.cpp`)
  wraps attach, class lookup, metadata string inspection, first/all heap object
  scans, optional field validation, `int32` field read/write, `findMethod` by
  argc/param types, typed/raw/void `invoke`, `unbox`, `makeValueArg` float
  arguments, `getStaticField` by name, `newString`/`readString`,
  `newArray`/`readArray`, `resolveIcall` and a collapsible API guide. Host
  verification: `make check` reports ready and arm64-v8a CMake/AIDE probe builds
  including `ani/memory.h` compile and link `unityscan.cpp`, and example 21
  plus its synced AIDE project compile and link. Both arm64-v8a and armeabi-v7a
  compile the header/implementation.
- `libs/install.sh <lib>/<lib>.txt` and `libs/remove.sh <lib>` update
  `libs/libraries.cmake` and `libs/libraries.mk` automatically for main,
  workspace, CMake examples and AIDE examples.
- All four ABIs build: `arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64` (CI builds
  them on every push to `main`).
- `make aide` opens the AIDE/ndk-build menu list (AIDE main, added AIDE
  projects, all AIDE examples); selected builds land under `build/aide/<abi>/`.
- `.github/workflows/build.yaml` builds every workspace, example, mode-menu
  and AIDE project for all four ABIs and uploads every binary in one artifact.
- `readelf -d` shows only Android system libraries as runtime dependencies.
- Public headers are split into `include/ani/{ui,keyboard,log,config,http,net,memory,terminal,images,video,audio,font,ani}.h`
  with source files including the lightest feature header they need; both CMake
  and AIDE paths compile the shared sources. `showImage()` handles embedded
  CMake assets and AIDE runtime PNG/JPEG files; `showVideo()` uses the same
  split for embedded/runtime MP4 files; `showAudio()` uses the MP3-only
  `audio.h` helper with runtime files; `ani::font::get()` uses embedded data in
  CMake and runtime files in AIDE.
- `docs.md` is the beginner guide; `README.md` links every support section;
  `AIDE/README.md` covers the AIDE app workflow.
- Verified builds on the host with the selective scanner: CMake full
  workspaces + all 27 examples (including examples 20 audio, 21 unityscan,
  22 fonts, 23-26 knobs/spinner/search/filebrowser and 27 date/time), minimal `ani/ui.h`
  workspace (no feature sources
  or generated embed outputs), memory/http/config/images variants, default AIDE
  main and UI-only ndk-build, AIDE example 22 (font feature, runtime lookup),
  AIDE examples 23-26 (knobs, spinner, search, file browser) and AIDE example
  16 (terminal, log, images, toggle).

### 2.2 Verified on real hardware

Tested on a rooted Android 12 (API 31) device, `arm64-v8a`, 720x1612:

- surface creation and the OpenGL ES 3 loop
- touch input through evdev and the uinput passthrough
- the on-screen keyboard, including the new backspace key
- both workspace designs render and accept input
- `blockSS()` surface recreation
- `debug(true)` and `ANI_DEBUG=1` terminal logging on the device
- `LOGI`/`LOGW`/`LOGE`/`LOGD` colored output and logcat mirroring
- `readTerminal()`/`writeTerminal()` through an interactive shell
- backspace hold-repeat
- terminal password example `17_password_terminal.cpp`
- embedded PNG and JPG rendering from `showImage()`
- inline H.264 MP4 playback in example 19 on Android 12 (decoder setup,
  first frame, Play button; separate window and ±10s seek still need a full
  device pass)
- HTTPS GET/POST/PUT/PATCH/DELETE to `https://httpbin.org/anything`
  (certificate verification, SNI, redirects)
- font loading with the dynamic ImGui texture API; no `ImFontAtlas::Build()`
  errors
- `ani::font::get()` on Android 12: CMake builds of example 22 loaded embedded
  Noto fonts (all 14 aliases including CJK faces resolved to embedded blobs in a
  probe build), and the AIDE build loaded `latin` from a runtime
  `/data/local/tmp/assets/fonts/NotoSans-Regular.ttf` file. Example 22's
  responsive 24 px-min layout and metric-scaled Arabic/Urdu text were captured
  from the CMake arm64-v8a build on the 720x1612 device
  (`docs/screenshots/22_font_languages.png`); video and audio captures are
  `docs/screenshots/19_video_player.png` (inline MP4 frame playing) and
  `docs/screenshots/20_audio_player.png` (MP3 player window after Show audio).
- UI library examples 23-26 from the CMake arm64-v8a build on the 720x1612
  device: knobs (`docs/screenshots/23_knobs_demo.png`), spinners
  (`docs/screenshots/24_spinner_demo.png`), search bar
  (`docs/screenshots/25_search_demo.png`) and the Open dialog of the file
  browser (`docs/screenshots/26_filebrowser_demo.png`, auto-opened on start).
  The synced AIDE projects for examples 23-26 also build with ndk-build.
- Example 27 from the CMake arm64-v8a build on the same device captured
  `docs/screenshots/27_datetime_demo.png` (analog clock/date, digital
  date/time, both date picker widgets); the synced AIDE project builds too.
- On-screen keyboard Shift key verified in code layout and example 09 copy;
  file picker helper wired into examples 16/19/20 and demoed in 26; runtime
  picking exercised on the device with example 16 (selected a DCIM JPEG via
  `ani::ui::pickFile` and rendered it inline as `4048x4064 file` after adding
  runtime-file fallback to the CMake embedded image path).
- `make push ABI=arm64-v8a BINARY=main` on a real adb device
- external `unityscan` scan on a rooted Android 12 device (Unity IL2CPP game):
  metadata string to `Il2CppClass*` resolution, class pointer validation and
  static field reads worked; live object pointers require an active gameplay
  scene
- external `unityscan` method-invocation probe on rooted Android 12
  (`Infinix X669C`, arm64-v8a) against two live Unity IL2CPP games:
  `com.fungames.sniper3d` (65 pass, 0 fail, 2 skip) and
  `com.offlinexgames.SwatFireBattleground` (55 pass, 0 fail, 6 skip; Unity
  2023.2.22f1). Verified `findMethod` (argc, `-1` wildcard, `paramTypes` full
  and short aliases, overload distinction), static/instance `invoke` with
  value args via `makeValueArg`, `invokeVoid` and exception failure on invalid
  `Int32.Parse`, `unbox`/typed float and int returns, `newString`/`readString`
  (including non-ASCII `?` mapping), `newArray`/`readArray` (real
  `ToCharArray` array and length 0/100000/100001 bounds), `resolveIcall`
  (`UnityEngine.Screen::get_width()`), and `getStaticField` for float/pointer
  and non-empty managed strings (`Environment.nl`, `Path.DirectorySeparatorStr`,
  `Uri.UriSchemeHttp`). Optional classes/methods absent from a menu or stripped
  by code stripping were skipped (`Time`/`version` on SWAT, `ActionUtils`).
  armeabi-v7a compiles cleanly but was not device-tested because the phone has
  no 32-bit Unity game/library installed.

Tested on rooted Android 17 (API 37), `arm64-v8a`: version detection, `libgui`
probing (logcat reported `Android version: 17` and `mirrorSurface API arity: 3`),
surface creation, OpenGL ES rendering, input startup and the default AIDE module
binary.

### 2.3 Not verified / known gaps

- Orientation behaviour on landscape-first devices is still unverified (see
  section 10.6).
- Android 17 hardware here covered startup/rendering/input; full parity of every
  example on every OEM ROM is not guaranteed.
- Android 16 QPR and Android 17 `libgui` symbol paths are implemented against
  AOSP `android16-qpr*` and `android17-release` and covered by host tests for
  the version helpers.
- AIDE builds do not run the CMake embed steps: `showImage()`/`showVideo()`/
  `showAudio()` load runtime files and `ani::font::get()` reads project-root
  `FontList.txt` + `assets/fonts/` (compiled in via `ANI_PROJECT_ROOT_PATH`)
  or its fallback search paths; video uses `MediaExtractor`/`MediaCodec` and
  optional OpenSL ES audio. CMake embeds images, videos, audio and
  literal-selected fonts in generated registries. HTTPS uses only the Android
  system CA store instead of the embedded Mozilla bundle.
- Image/video inline and separate-window playback, titlebar minimize/close
  controls, and video Play/Pause/seek were exercised on Android 12. A runtime
  AAC MP4 and the embedded `Lana-Del-Rey.mp4` were also used to verify OpenSL ES
  player creation and the class audio toggle. Full audible output, all supported
  PCM formats, longer playback, and AIDE runtime video behavior still need
  broader device coverage. Example 20 with embedded `Lana-Del-Rey.mp3` was
  exercised on Android 12: the temp file materialized at 4,247,478 bytes,
  position/duration advanced, Audio ON/OFF released and reopened the decoder,
  and titlebar close plus Show audio reopen worked. The added Play/Pause and
  `-10s`/`+10s` controls are compile-verified for arm64-v8a CMake/AIDE; audible
  output, on-device seek/pause, and AIDE runtime MP3 behavior still need
  broader listener/device coverage.
- AIDE app was tested with a specific AIDE Plus version; other versions may
  differ in project type or UI wording.
- On-screen keyboard limitations: no long-press repeat (except backspace), no
  cursor-drag selection, ASCII plus symbol table, no IME composition, no
  clipboard.
- `unityscan` reads/writes fields, scans heap pointers and invokes methods via
  remote `il2cpp_runtime_invoke`; method calls use ptrace and briefly pause the
  target, so run them on buttons/timers. Typed `invoke<T>` treats generic value
  type returns (`GENERICINST`) as reference returns (use raw `invoke` +
  `unbox` if needed), only regular static fields are read (no thread-static),
  exceptions return `false` without managed details, and addresses are
  per-launch with full heap scans costing hundreds of milliseconds. Example 21
  is compile-verified for arm64-v8a/armeabi-v7a CMake/AIDE; its menu including
  the method/value controls still needs a manual device pass against a live
  Unity IL2CPP game (the separate method-invocation probe passed on Sniper 3D
  and SWAT).
- Fonts: HarfBuzz/bidi shaping runs automatically for complex/RTL text in
  ImGui widgets, including painted InputText content; each alias loads one Noto
  file, so missing scripts use the fallback glyph and InputText cursor/editing
  stays UTF-8 code-point based. CMake fails to embed dynamic `get(variable)`
  names and files over `ANI_FONT_MAX_BYTES` (warning); AIDE reads
  `FontList.txt` and font files at runtime from the project root or fallback
  search paths, so `make font-add`/`rename`/`remove` changes appear after a
  restart without rebuilding. Arabic/Urdu visual scaling is metric-derived
  (`ExtraSizeScale`) and needs the matching updates in
  `core/imgui/imgui_draw.cpp` and `src/ani/shaping.cpp`; the base font minimum
  is 24 px on phones. The bundled fonts add ~20 MB to a target that embeds all
  six files, plus ~5.9 MB of vendored HarfBuzz/bidi source. The AIDE app itself
  still needs a manual build pass after the `ANI_PROJECT_ROOT_PATH` change
  (host ndk-build of synced example 22 is verified).

## 3. Repository layout

```text
android-native-imgui/
  CMakeLists.txt              root build, NDK detection, libraries, targets
  Makefile                    menu / all / main / allcpu / aide / add-file / push / run / check / clean
  README.md                   visual overview and quick reference
  docs.md                     beginner guide: ImGui, built-ins, examples, FAQ
  note.md                     this maintainer hand-off
  FontList.txt                font name = assets/fonts/<file> registry
  LICENSE                     MIT
  .gitignore

  .github/workflows/
    build.yaml                CI: all four ABIs, artifacts, tag releases

  assets/
    images/                   PNG/JPG samples embedded at build time
    videos/                   MP4 samples embedded at build time
    audio/                    MP3 samples embedded at build time
    fonts/                    Noto TTF/TTC fonts + OFL.txt (listed in FontList.txt; CMake selective embed, AIDE runtime)
    certs/ca-bundle.pem       Mozilla CA roots embedded into the binary
  cmake/
    embed_images.cmake        assets/images -> generated/embedded_images.cpp
    embed_videos.cmake        assets/videos -> generated/embedded_videos.cpp
    embed_audio.cmake         assets/audio -> generated/embedded_audio.cpp
    embed_certs.cmake         assets/certs -> generated/embedded_certs.cpp

  include/ani/
    ani.h                     compatibility umbrella header (includes all below)
    ui.h                      lifecycle, display, touch, exit, debug API (imgui.h only)
    ui/notify.h               NotifyType enum + notify() declaration (selects imgui-notify)
    ui/toggle.h               opt-in ani::ui::toggle wrapper (selects imgui-toggle)
    ui/wheel.h                ani::ui::wheelFloat*/wheelInt* helpers (selects imgui-wheels)
    ui/knob.h                 ani::ui::knob/knobInt (selects imgui-knobs)
    ui/spinner.h              ani::ui::Spinner* (selects header-only imgui-spinner)
    ui/search.h               ani::ui::searchBar + ImSearch mirrors (selects imgui-search + nlohmann)
    ui/filebrowser.h          ani::ui::ImGuiFileBrowser + pickFile (selects imgui-filebrowser)
    ui/datepicker.h           ani::ui::datePicker/datePickerEx (selects imgui-datepicker)
    ui/datepicker_emarti.h    ani::ui::DatePicker popup widget (selects imgui-datepicker-emarti)
    ui/datetime.h             analog clock/date + digital date/time with AM/PM (header-only)
    ui/libs.h                 aggregate of every optional ani/ui/*.h + uiModules()/libs() vector
    keyboard.h                on-screen keyboard API
    log.h                     LOGI/LOGW/LOGE/LOGD declarations
    config.h                  JSON config save/load/path API
    http.h                    HTTP/HTTPS client API
    net.h                     compatibility wrapper including http.h
    memory.h                  KittyMemoryEx helper API and unityscan include
    terminal.h                stdin/stdout helpers API
    images.h                  image::Viewer and showImage() API
    video.h                   video::Player and showVideo() API
    audio.h                   audio::Player and showAudio() API (MP3 only)
    font.h                    ani::font::init() and ani::font::get() API

  src/
    entry.cpp                 main(), calls ani::run()
    ani/
      internal.h              engine-private declarations and QueuedInput
      engine.cpp              surface, EGL/GLES3, ImGui loop, built-ins
      input.cpp               evdev reader, uinput writer, hit testing
      keyboard.cpp            on-screen keyboard, key layout, taps
      fonts.cpp               theme, system font loading, icon merge
      config.cpp              config path, save/load, encryption wrapper
      crypto.cpp              base64, ChaCha20, SHA-256, random bytes
      crypto.h                crypto declarations
      net.cpp                 HTTP/1.1 client with mbedTLS HTTPS
      memory.cpp              KittyMemoryEx init and patch helpers
      terminal.cpp            non-blocking stdin and stdout helpers
      font.cpp                lazy ani::font::get() registry, aliases, embedded/runtime lookup
      shaping.cpp             HarfBuzz/bidi ImGui shaping hooks
      log.cpp                 LOGI/LOGW/LOGE/LOGD terminal and logcat output

  workspace/
    main.cpp                  toggle + notify + wheel demo; defines ui_main()
    tmp.cpp                   scratch pure ImGui design; defines ui_main()
    jni/Android.mk            wrapper that includes AIDE/jni/Android.mk
    jni/Application.mk        wrapper that includes AIDE/jni/Application.mk
    <name>.cpp                added workspace files from make add-file or manual copy

  AIDE/
    README.md                 AIDE Plus / ndk-build notes
    build.sh                  command-line ndk-build wrapper
    jni/Android.mk            canonical BUILD_EXECUTABLE definition
    jni/Application.mk        ABI, platform, STL, flags
    jni/main.cpp              default AIDE executable UI
    jni/<name>/jni/          added AIDE project created by make add-file:
      <name>.cpp                own entry source with Exit button
      Android.mk                copied module with relative root/source adjusted
      Application.mk            copied ABI/platform/STL/flags
    jni/example/<name>/jni/   one synced, standalone, AIDE-openable project per example

  examples/
    01_hello_menu.cpp ... 27_datetime_demo.cpp
    CMakeLists.txt            one executable per examples/*.cpp

  docs/
    preview-main.png          README screenshots
    preview-images.png        embedded-image example screenshot
    screenshots/              real device screenshots (examples 01-20 and 22-26; 21 needs a live game)

  core/
    imgui/                    Dear ImGui 1.93 + imgui.txt metadata
    native_surface/           ANativeWindowCreator.h (vendored, patched)

  libs/
    libraries.cmake           generated per-library CMake wiring, selected per feature tokens
    libraries.mk              generated per-library AIDE wiring, selected per feature tokens
    install.sh                register a library, regenerate wiring, sync AIDE
    remove.sh                 remove a library, regenerate wiring, sync AIDE
    images/                   image viewer source, metadata and stb/stb_image.h
    video/                    video player source + metadata
    audio/                    MP3 player source + metadata
    harfbuzz/                 HarfBuzz 15.2.0 source-static shaping library
    bidi/                     Unicode bidi source-static library
    kittymemoryex/            KittyMemoryEx source + metadata (depends=keystone)
    keystone/                 prebuilt libkeystone.a per ABI + public headers
    imgui-notify/             flattened notify headers + metadata (header=include/ani/ui/notify.h)
    imgui-toggle/             toggle source + metadata (header=include/ani/ui/toggle.h)
    imgui-wheels/             wheel source + metadata (header=include/ani/ui/wheel.h)
    imgui-knobs/              knob source + metadata (header=include/ani/ui/knob.h)
    imgui-spinner/            header-only spinner headers + metadata (header=include/ani/ui/spinner.h)
    imgui-search/             search source + metadata (header=include/ani/ui/search.h)
    imgui-filebrowser/        file browser source, Dirent + metadata (header=include/ani/ui/filebrowser.h)
    imgui-datepicker/         ImGuiDatePicker source + metadata (header=include/ani/ui/datepicker.h)
    imgui-datepicker-emarti/  header-only DatePicker + metadata (header=include/ani/ui/datepicker_emarti.h)
    nlohmann/                 nlohmann/json.hpp + metadata
    mbedtls/                  mbedTLS 2.28.10 source + metadata
    http/                     metadata pointing at src/ani/net.cpp
    examplelibs/               demo library for example 18
    unityscan/                Unity IL2CPP class/object scanner (depends=kittymemoryex)

  scripts/
    colors.sh                 shared terminal banner/color/status helpers
    find_ndk.sh               prints the auto-detected NDK path
    menu.sh                   interactive 0..N CMake build menu
    aide_menu.sh              interactive AIDE/ndk-build menu list
    add_file.sh               creates workspace file or AIDE project folder
    font_list.sh              POSIX FontList.txt helpers
    add_font.sh               validates, copies a font and registers it in FontList.txt
    rename_font.sh            renames a custom font file and FontList.txt entry
    remove_font.sh            removes a custom font entry and unused file
    font_map.py               FontList + built-in alias resolver for CMake embedding
    select_fonts.py           scans local includes for literal ani::font::get() names
    embed_fonts.py            generates per-target font registry + .incbin blob
    push_run.sh               target/device selection, auto-build, push and run
    libraries.py              metadata parser/validator and wiring generator
    sync_aide_examples.sh     copies canonical module into AIDE example projects
    check.sh                  environment, NDK, metadata, wiring report
```

Ignored runtime/build outputs include `/build/`, `/build-*/`, `/dist/`,
`AIDE/libs/`, `AIDE/obj/`, `AIDE/jni/<name>/{libs,obj}/`, workspace `libs/obj`,
`config/` directories and local editor files (see `.gitignore`).

## 4. Build system

### 4.1 NDK detection

`scripts/find_ndk.sh` is the single source of truth used by the `Makefile`,
`scripts/check.sh` and `AIDE/build.sh`. It checks, in this order:

1. `ANI_NDK`, `ANDROID_NDK_HOME`, `ANDROID_NDK_ROOT`, `NDK_ROOT`, `NDK_HOME`,
   `ANDROID_NDK`
2. `$ANDROID_HOME/ndk/*` and `$ANDROID_SDK_ROOT/ndk/*`
3. Termux: `$PREFIX/opt/android-ndk*`
4. `$HOME/android-ndk*`, `$HOME/Android/Sdk/ndk/*`,
   `$HOME/android-sdk/ndk/*`
5. `/opt/android-ndk*`, `/usr/local/android-ndk*`, `/opt/android-sdk/ndk/*`
6. macOS: `$HOME/Library/Android/sdk/ndk/*`
7. Windows: `$LOCALAPPDATA/Android/Sdk/ndk/*`

The first directory containing `build/cmake/android.toolchain.cmake` wins. The
`Makefile` stores it in `NDK`, exports `ANDROID_NDK_HOME` and
`ANDROID_NDK_ROOT`, and prints it from `make ndk`, `make check` and the menus.
Override with `make NDK=/path/to/ndk`. `CMakeLists.txt` has the same fallback
list plus `-DANI_NDK=...`, and assigns `CMAKE_TOOLCHAIN_FILE` before `project()`,
which is the portable way to start an Android cross build without a wrapper
toolchain file.

Defaults: `ANDROID_PLATFORM=android-21`, `ANDROID_STL=c++_static`,
`CMAKE_BUILD_TYPE=Release`, position-independent code.

### 4.2 Menus and helper scripts

`make` (no target) runs `scripts/menu.sh` (ABI, jobs, optional `ITEM`,
whether `ABI` was explicitly supplied). It globs `workspace/*.cpp` (fixed order
`main.cpp`, `tmp.cpp`, then extra files sorted) and `examples/*.cpp` sorted,
prints a numbered list, and reads `0..N`:

- 0 builds every workspace and every example through `make all`
- 1 builds only `workspace/main.cpp`
- 2 builds only `workspace/tmp.cpp`
- 3..N build one entry each through `make build TARGET=...`

When `ABI=` was not supplied and stdin is a terminal, it then prints the ABI
menu (`1` arm64-v8a, `2` armeabi-v7a, `3` x86, `4` x86_64, `0` all four; Enter
defaults to `1`) and runs the selected build once per chosen ABI. `ITEM=n`
skips the target prompt but still asks for the ABI interactively unless `ABI=`
is supplied. With `ABI=` on the command line or environment, the ABI prompt is
skipped. When stdin is not a terminal, the target defaults to 0 and the ABI to
`$(ABI)` (usually `arm64-v8a`). Adding a workspace or example file
automatically adds a menu entry and a CMake target; no list needs editing.

`make add-file` runs `scripts/add_file.sh` (or non-interactively
`make add-file KIND=workspace|aide|lib NAME=<name>`; `make add-lib NAME=<name>`
aliases `KIND=lib`):

- Prompts for location `1` Workspace, `2` AIDE or `3` Library and a name.
- Validates names with `^[A-Za-z0-9][A-Za-z0-9_-]*$` and strips a typed `.cpp`.
- Workspace: creates `workspace/<name>.cpp` (MIT header, `ui_main()`, Exit
  button, `SetNextWindowPos` template); target is `android-native-imgui-<name>`.
- AIDE: creates folder `AIDE/jni/<name>/jni/` containing `<name>.cpp`,
  `Android.mk` and `Application.mk`. `Android.mk` is generated from the
  canonical `AIDE/jni/Android.mk` with `PROJECT_ROOT` changed to
  `$(abspath $(LOCAL_PATH)/../../../..)`, the `ANI_PROJECT_DIR` guard replaced
  by plain `ANI_PROJECT_DIR := .`, and `ANI_UI_SOURCE ?= main.cpp` replaced by
  `ANI_UI_SOURCE := <name>.cpp`. `Application.mk` is copied from
  `AIDE/jni/Application.mk`.
- Library: creates `libs/<name>/<name>.cpp`, `libs/<name>/include/<name>/<name>.h`,
  `libs/<name>/<name>.txt` (`header=include/ani/ui/<name>.h`) and
  `include/ani/ui/<name>.h`, then calls `libs/install.sh` to refresh generated
  wiring and resync AIDE examples. `scripts/add_file.sh` itself has no Python
  dependency.
- Refuses to overwrite an existing workspace file, AIDE project or library.
- Prints the created path, target and next build/push command.

`make font-add <path> [NAME=name] [FORCE=1]`, `make font-rename OLD NEW`
(or `OLD NAME=NEW`) and `make font-remove NAME` run `scripts/add_font.sh`,
`scripts/rename_font.sh` and `scripts/remove_font.sh`. The `Makefile` collects
`FONT_ARGS := $(wordlist 2,$(words $(MAKECMDGOALS)),$(MAKECMDGOALS))` for the
`FONT_TARGETS` list, sets `FONT_SOURCE`/`FONT_OLD`/`FONT_NEW`/
`FONT_REMOVE_NAME`, and declares the argument goals `.PHONY` no-ops so a font
path/name is not treated as a build target. Shared POSIX helpers live in
`scripts/font_list.sh` (`font_list_lookup_path`, `font_list_set`,
`font_list_remove`, `font_list_replace_path`, `font_list_references_path`,
built-in name/file guards); none of the font tools require Python.

- `font-add` validates the source exists/readable, extension `.ttf`/`.otf`/
  `.ttc`, and the 4-byte header (`\0\1\0\0`, `true`, `typ1`, `OTTO`, `ttcf`);
  destination name is the lowercased basename stem or `NAME=` (stripped of the
  extension), must match `^[a-z0-9][a-z0-9_-]*$` and must not be a reserved
  built-in alias/file. It copies to `assets/fonts/<name>.<ext>`, updates
  `FontList.txt` (`name = assets/fonts/<name>.<ext>`), refuses to overwrite
  unless `FORCE=1`, removes a superseded custom file when the same name points
  elsewhere, and warns above 32 MiB.
- `font-rename` resolves the old name from `FontList.txt`, a file path or
  `assets/fonts/` (case-insensitive), refuses built-in aliases/files and
  existing destination names/files, moves the file inside `assets/fonts/`,
  rewrites every `FontList.txt` path reference and replaces the old entry with
  the new lowercased name.
- `font-remove` resolves similarly, refuses built-ins, removes the entry, and
  deletes the file only when no remaining `FontList.txt` entry references it.
- All three print the updated file/registry paths and the
  `ani::font::get("<name>")` usage; `add_font.sh` also prints the CMake vs AIDE
  embedding/runtime note.

`make aide` runs `scripts/aide_menu.sh` (ABI, jobs, optional `ITEM`). It lists:

- item 1: `AIDE main (AIDE/jni/main.cpp)`, target `main`
- one item per `AIDE/jni/*/jni/Android.mk` (excluding `example`): `AIDE · <name>`,
  target `aide:<name>` (discovered by glob, so `make add-file` projects appear
  automatically)
- one item per `AIDE/jni/example/*/jni/Android.mk`: `Example <name>`, target
  `example:<name>`

Item 0 runs `AIDE/build.sh <abi> all <jobs>` which builds AIDE main, every added
project and every example. With no terminal, `make aide` selects item 1.
`AIDE/build.sh` accepts `<abi> [all|main|aide:<name>|example:<name>] [jobs]`:

- main uses `NDK_PROJECT_PATH=$ROOT/AIDE`, `APP_BUILD_SCRIPT=$ROOT/AIDE/jni/Android.mk`,
  `NDK_APPLICATION_MK=$ROOT/AIDE/jni/Application.mk`
- added project `<name>` uses `NDK_PROJECT_PATH=$ROOT/AIDE/jni/<name>`,
  `APP_BUILD_SCRIPT=.../jni/Android.mk`, `NDK_APPLICATION_MK=.../jni/Application.mk`
- example `<name>` uses `NDK_PROJECT_PATH=$ROOT/AIDE/jni/example/<name>`,
  makefiles inside its `jni/` folder

`make push` / `make run` run `scripts/push_run.sh <mode> <abi> <build-dir> [device] [binary] [jobs]`:

1. Builds a file list in this order: workspace files (main = `android-native-imgui`,
   tmp = `android-native-imgui-tmp`, extras = `android-native-imgui-<stem>`),
   CMake examples (`example_<stem>`), and the standalone Sniper 3D and Battle
   Royale mode-menu targets (`example_esp_example`, `example_battle_royale_esp`).
   AIDE targets are not included. Missing
   binaries are marked `[not built]`.
2. Selects a target first: interactive number prompt, or `BINARY=` as a number,
   key, relative path or friendly alias (`main`/`tmp`, `example:<name>`, plus
   the example stem without `example_`). With no terminal, `BINARY=` is
   required.
3. If the selected binary is missing, auto-builds it first with
   `make build TARGET=...`.
4. Runs `adb devices -l` (adb resolved from `ADB=` override, `PATH`,
   `ANDROID_HOME/platform-tools`, `ANDROID_SDK_ROOT/platform-tools`,
   `~/Android/Sdk/platform-tools`, `~/android-sdk/platform-tools`,
   `~/Library/Android/sdk/platform-tools`, Termux `$PREFIX/bin/adb`). Lists
   usable devices with market/model name, serial, Android release/API and ABI;
   unavailable states are shown but cannot be selected. Prompt when multiple
   usable devices exist; `DEVICE=<serial>` skips the prompt. With no terminal
   and multiple devices, `DEVICE=` is required.
5. Pushes to `/data/local/tmp/<key>`, runs `chmod 755`, prints the manual
   `su -c` command for `push`, or runs `adb shell "su -c <remote>"` for `run`.

Device/table labels in the selectors: workspace entries use
`Workspace 1 - Toggle + notify design` / `Workspace 2 - tmp.cpp (pure ImGui
scratch)` / `Workspace - <stem>`, examples `Example <stem>`, and the standalone
mode-menus `Example - Sniper 3D mode-menu` and `Example - Battle Royale ESP`.

### 4.3 Output layout

Every ABI has its own build directory. CMake executables are written directly
into that directory; AIDE command-line outputs live under `build/aide/<abi>/`:

```text
build/<abi>/android-native-imgui                          workspace/main.cpp
build/<abi>/android-native-imgui-tmp                      workspace/tmp.cpp
build/<abi>/android-native-imgui-<name>                   workspace/<name>.cpp
build/<abi>/examples/example_<name>                       examples/<name>.cpp
build/<abi>/generated/embedded_images.cpp                 generated image registry (only when images selected)
build/<abi>/generated/embedded_videos.cpp                 generated video registry (only when video selected)
build/<abi>/generated/embedded_audio.cpp                  generated audio registry (only when audio selected)
build/<abi>/generated/embedded_certs.cpp                  generated CA bundle (only when http selected)
build/<abi>/generated/fonts_<target>.{cpp,S}              per-target selected fonts (root/workspace targets)
build/<abi>/examples-build/                               CMake internals for examples subproject
build/<abi>/examples-build/generated/fonts_<name>.{cpp,S} per-example selected fonts
build/aide/<abi>/obj/                                     AIDE main objects
build/aide/<abi>/libs/<abi>/android-native-imgui          AIDE main output
build/aide/<abi>/added/<name>/obj/
build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui   added AIDE project output
build/aide/<abi>/examples/<name>/obj/
build/aide/<abi>/examples/<name>/libs/<abi>/android-native-imgui AIDE example output
```

When building inside the AIDE app itself (not `make aide`), ndk-build writes
`libs/` and `obj/` inside the opened project (`AIDE/libs/`,
`AIDE/jni/example/<name>/libs/`, `AIDE/jni/<name>/libs/`); those folders are
git-ignored.

`CMakeLists.txt` globs `workspace/*.cpp` and creates one executable per file;
`workspace/main.cpp` maps to `android-native-imgui`, every other workspace maps
to `android-native-imgui-<name>`. All workspace targets belong to the
`ani_workspaces` custom target to avoid globbing every example unless
requested. `examples/CMakeLists.txt` globs `examples/*.cpp` and creates one
`example_<name>` target per file; `ANI_BUILD_EXAMPLES=ON` is set by `make all`
and `make build`. `examples-build/` only holds CMake internals.

`make clean` removes `build/`, `dist/`, `AIDE/libs`, `AIDE/obj`, added project
`AIDE/jni/<name>/{libs,obj}`, AIDE example `libs`/`obj` and workspace
`libs`/`obj`. Command-line AIDE output still lives under `build/aide/`.

### 4.4 Keystone: prebuilt archive only

Keystone is not compiled from source. The repository tracks public headers in
`libs/keystone/include/keystone/` and prebuilt archives for every ABI in
`libs/keystone/libs-android/<abi>/libkeystone.a`. A clean build links the
archive for the selected ABI directly and takes about a minute with low RAM
usage.

CMake imports `libs/keystone/libs-android/${ANDROID_ABI}/libkeystone.a` as an
`IMPORTED` static target through the generated `libs/libraries.cmake` and
links it only for targets whose include graph selects KittyMemoryEx/Keystone
(`ani/memory.h` or `ani/ani.h`). AIDE's generated `libs/libraries.mk` provides
the same archive path for `$(TARGET_ARCH_ABI)`, added to `LOCAL_LDLIBS` only
when `keystone` is in `ANI_FEATURES`. Both paths require the archive to exist;
configure fails with `Missing prebuilt library` if the ABI archive is missing. There is no `KEYSTONE_FROM_SOURCE` option, no `ExternalProject` build,
no `keystone-compat` shim and no `kNO_KEYSTONE` fallback in the build scripts.
`patchWithAsm()` and `asmPatch()` work out of the box.

KittyMemoryEx's own `Deps/Keystone/includes/keystone.h` (used via its relative
include path) and the public headers in `libs/keystone/include` are retained;
the ~32 MB LLVM/Keystone source tree is not. `libs/kittymemoryex/kittymemoryex.txt`
declares `depends=keystone`.

### 4.5 NDK defaults that need overriding

The NDK toolchain adds `-Wformat -Werror=format-security`. `imgui_notify.h`
passes runtime format strings to `vsnprintf`, so the build would fail. The root
CMakeLists adds `-Wno-error=format-security -Wno-format-security`; the AIDE
`Android.mk` does the same.

CMake compiles C++20 (`CMAKE_CXX_STANDARD 20`, extensions off). AIDE
`Application.mk` and the synced example `Application.mk` set
`APP_CPPFLAGS := -std=c++17`. Keep shared code compatible with both.

### 4.6 GitHub Actions

`.github/workflows/build.yaml` runs on pushes to `main`, on pull requests, on
`v*` tags and on manual dispatch. It:

1. checks out the repository,
2. installs NDK r28c with `nttld/setup-ndk@v1` and exports
   `ANDROID_NDK_HOME`/`ANDROID_NDK_ROOT` from the action's `ndk-path` output,
3. runs `make check`,
4. for every ABI (`arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64`) runs
   `make all ABI="$abi" JOBS=4` to build both workspaces, all 27 examples and
   both `example-mode-menu` projects,
5. for every ABI runs `make aide ITEM=0 ABI="$abi" JOBS=4` to build the AIDE
   main project, every AIDE example and every added AIDE project,
6. stages every workspace, CMake example, mode-menu, AIDE main, AIDE example,
   added AIDE and AIDE mode-menu binary in `dist/` with a unique `-<abi>` name and uploads
   them as the `android-native-imgui-all-abis` artifact
   (`if-no-files-found: error`),
7. on a tag, attaches every staged binary to the GitHub release.

The workflow uses the committed prebuilt Keystone archives, so it does not
compile LLVM and finishes quickly. To use a different NDK, edit `ndk-version` in
the workflow (`r27d`, `r28c`, ...). Keep the local note/README version in sync.

### 4.7 Options and environment variables

| Name | Default | Meaning |
| --- | --- | --- |
| `ABI` | `arm64-v8a` | target ABI for Make, CMake and AIDE wrapper |
| `JOBS` | `min(nproc, 4)` | parallel build jobs (Makefile default) |
| `BUILD_DIR` | `build` | root build directory for CMake and `push_run` list |
| `CMAKE_FLAGS` | empty | extra flags passed to CMake configure |
| `ITEM` | empty | menu item for `make` / `make aide` without prompting |
| `TARGET` | empty | required CMake target for `make build` |
| `KIND` | empty (prompt) | `workspace`, `aide` or `lib` (also accepts `1`/`2`/`3`) for `make add-file` |
| `NAME` | empty (prompt) | source/project name for `make add-file`, destination name for `make font-add`, optionally new name for `make font-rename` and target name for `make font-remove` |
| `FORCE` | `0` | `1` overwrites an existing font file or registry name in `make font-add` |
| `DEVICE` | auto | adb serial for `make push` / `make run`, also `ANDROID_SERIAL` |
| `BINARY` | auto | target number/key/alias for `make push` / `make run` |
| `NDK` | auto | NDK path override for Makefile targets |
| `ANI_NDK` | auto | NDK path override for `find_ndk.sh` and CMake (`-DANI_NDK=...`) |
| `ADB` | auto | adb executable override read by `scripts/push_run.sh` |
| `NO_COLOR` | unset | disables ANSI colors in scripts (also drops Unicode if not UTF-8) |
| `ANI_DEBUG` | unset | `1`/`true`/`on` mirrors engine automatic logs to stderr from startup |
| `ANI_TOUCH_ROTATION` | unset | rotate raw touch coordinates: `90`, `180`, `270` |
| `ANI_FONT_MAX_BYTES` | `33554432` | CMake cache variable: largest single embedded font file (32 MiB); pass via `CMAKE_FLAGS=-DANI_FONT_MAX_BYTES=...` |

## 5. Runtime flow

`src/entry.cpp` -> `ani::run()` in `src/ani/engine.cpp`.

1. `ANativeWindowCreator::GetDisplayInfo()` for width, height, orientation.
   Fallback is 1080x1920.
2. `ANativeWindowCreator::Create("android-native-imgui", w, h, blockSS)`.
3. EGL display/config/context (OpenGL ES 3), `eglSwapInterval(0)`, viewport.
4. `ImGui::CreateContext()`, no ini/log files, display size, keyboard nav on.
5. `ImGui_ImplOpenGL3_Init("#version 300 es")` first, then `applyTheme()` and
   `initFonts()`. ImGui 1.93 uses the dynamic texture API: the backend sets
   `ImGuiBackendFlags_RendererHasTextures`, and the atlas is built on demand.
   Under `ANI_FEATURE_FONT`, `initFonts()` resets the `ani::font` lookup cache.
   Do not call `ImFontAtlas::Build()` yourself; calling it before the backend
   flag is set logs `[imgui-error] Called ImFontAtlas::Build() before
   ImGuiBackendFlags_RendererHasTextures got set!`.
6. `initInput()` starts the evdev thread.
7. Loop until `g_running` is false:
   - recreate surface if `g_force_recreate`
   - `drainInput()` to feed ImGui
   - `ImGui_ImplOpenGL3_NewFrame()` / `ImGui::NewFrame()`
   - `ui_main()` (the user function; may lazily call `ani::font::get()`)
   - `engine` draws registered separate image/video/audio windows after `ui_main()`
   - `virtualKeyboard()`
   - `ImGui::RenderNotifications()`
   - `ImGui::Render()` / clear / `ImGui_ImplOpenGL3_RenderDrawData()` /
     `eglSwapBuffers()`
   - `updateHitRects()` (menu rectangles used by touch classification)
   - `ANativeWindowCreator::ProcessMirrorDisplay()`
   - sleep to cap roughly 60 FPS
8. Shutdown input, ImGui backend, context, EGL, surface; `Cleanup()`.

`ani::requestExit()` clears the running flag, so the loop exits after the current
frame and the process terminates normally. The current `ui_main()` call still
finishes and the frame still renders; code after `requestExit()` in that frame
runs, and repeated calls are harmless. On exit the engine shuts down input,
`shutdownRenderer()` (which calls `resetImages()` and `resetVideos()`), and the
surface.
`blockSS(bool)` sets an atomic and requests a surface recreate. Recreation
destroys and rebuilds ImGui state, so window positions and active input do not
survive the toggle; display size/rotation changes also trigger recreation.
`resetImages()` releases GL image textures and clears the AIDE runtime image
order; `resetVideos()` releases video decoders and GL textures; `resetAudios()`
releases MP3 decoders and audio output; `initFonts()` clears the `ani::font`
cache so the next `ani::font::get()` creates fonts in the new ImGui context.

## 6. Input path

### 6.1 Devices

`src/ani/input.cpp` scans `/dev/input/event*`:

- Touch: has `ABS_MT_POSITION_X/Y`, or `ABS_X/Y` plus `BTN_TOUCH`. Protocol B is
  detected by `ABS_MT_SLOT`.
- Keyboard: any non-touch device exposing `KEY_A` and `KEY_SPACE`.

Touch devices get a uinput virtual device (`/dev/uinput`, BUS_VIRTUAL) with the
same ABS ranges, then `EVIOCGRAB`. If uinput creation fails, the device is not
grabbed. Only root can do this.

### 6.2 Touch to ImGui

Each `SYN_REPORT` calls `reportTouch()`:

- Raw ABS coordinates are normalized to 0..1, optionally rotated by
  `ANI_TOUCH_ROTATION` (90/180/270), then scaled to the surface size.
- The first finger down classifies the gesture:
  - inside the on-screen keyboard area -> keyboard gesture
  - inside a menu window and `touchThrough == false` -> blocked gesture
  - otherwise -> passthrough gesture
- Mouse position is always queued for ImGui.
- A keyboard gesture queues one `Tap` and suppresses mouse buttons for the whole
  gesture.
- A blocked gesture keeps ImGui mouse buttons but never writes uinput events.
- A passthrough gesture writes the original evdev batch to uinput.

Classification is per gesture, not per frame, so dragging out of a window does
not suddenly leak the gesture to the app. A per-frame touch-through flag from
`setTouchThrough()` is read when classifying new gestures.

`drainInput()` defers a mouse-up by one frame when the down and up land in the
same queue batch. Without this, fast taps are lost because ImGui sees
down+up in one `NewFrame` and never reports `MouseClicked`.

`updateHitRects()` collects active windows that accept mouse input and stores
their padded rectangles under a mutex. Menu hit testing runs on the input
thread, so access is guarded.

### 6.3 Physical keyboard

Linux key codes map to `ImGuiKey` values, plus a shifted character for
`AddInputCharacter`. Shift (left/right) state is tracked per device and affects
physical key characters only, including shifted symbols. Function keys and
international layouts are not mapped.

### 6.4 On-screen keyboard

`src/ani/keyboard.cpp`:

- Visible while `io.WantTextInput`, which opens when a text widget is focused by
  tapping directly inside it (not the label).
- Four rows: three rows of letters (`qwerty...`) or the `?123` symbol/number
  page, plus a bottom row with `?123`, `Shift`, `<`, `>`, `space`, backspace
  and `Enter`. The bottom row emits `KeyShift`, which toggles `s_shift`:
  letter rows switch to `kLettersUpper`, symbol rows switch to
  `kSymbolsShifted`, the Shift key highlights while active, and the state resets
  after a character or a `?123` layout switch. Arrow and space widths still fit
  the row at all supported display scales.
- The backspace key queues `ImGuiKey_Backspace`. Holding it deletes immediately,
  repeats after a 450 ms delay, then every 35 ms until release or finger
  movement off the key.
- Layout is rebuilt every frame from 3x10 tables, scaled from
  `min(display width, height) / 1080`.
- Drawn into the foreground draw list, so it covers menus and is added after
  `ui_main()`'s foreground drawing.
- `keyboardTap(x, y)` stores a pending press. `virtualKeyboard()` resolves it to
  a key and applies an action; `keyboardMove()`/`keyboardRelease()` update hold
  state.
- Characters go through `ImGuiIO::AddInputCharactersUTF8`; special keys are
  queued as key events. Input reaches the active `InputText` on the next frame.
- `isPointOnKeyboard()` is used by the input thread to capture the gesture. The
  keyboard rectangle is mutex-protected.

Known limitations: no Shift lock, no cursor-drag selection, only ASCII letters
and the symbol tables, no IME composition, no clipboard.

## 7. Public API

Everything is available from the lightweight feature headers in `include/ani/`
(include only the headers a source uses). The compatibility umbrella
`#include "ani/ani.h"` includes all of them and selects every feature/media
library, so prefer the specific headers to keep compile times down:

```text
ui.h          imgui.h (base lifecycle/display/touch API only)
ui/notify.h   imgui_notify.h (NotifyType enum + notify(); selects imgui-notify)
ui/toggle.h   imgui.h, imgui_toggle.h (ani::ui::toggle; selects imgui-toggle)
ui/wheel.h    imgui.h, imgui-wheels.h (ani::ui::wheelFloat*/wheelInt*; selects imgui-wheels)
ui/knob.h     imgui.h, imgui-knobs.h (ani::ui::knob/knobInt; selects imgui-knobs)
ui/spinner.h  imgui.h, imspinner*.h (ani::ui::Spinner*; selects header-only imgui-spinner)
ui/search.h   <new>, <string>, <vector>, imgui.h, imsearch.h, nlohmann/json.hpp (ani::ui::searchBar + ImSearch mirrors; selects imgui-search + nlohmann)
ui/filebrowser.h imgui.h, ImGuiFileBrowser.h (ani::ui::ImGuiFileBrowser + pickFile; selects imgui-filebrowser)
ui/datepicker.h imgui.h, ImGuiDatePicker.hpp (ani::ui::datePicker/datePickerEx; selects imgui-datepicker)
ui/datepicker_emarti.h imgui.h, imgui_datepicker.h (ani::ui::DatePicker; selects imgui-datepicker-emarti)
ui/datetime.h imgui.h (analogClock/analogDate/digitalDateTime with AM/PM; header-only)
ui/volume.h  imgui.h (clampVolume/volumeSlider/volumeControl)
ui/libs.h     all optional ani/ui/*.h headers + uiModules()/libs() vector (not included by ui.h)
keyboard.h    imgui.h
log.h       (no extra includes)
config.h    <string>, nlohmann/json.hpp
http.h      <map>, <string>, nlohmann/json.hpp
net.h       includes http.h (compatibility alias)
async.h     <functional>, Task<T>, worker pool primitives
memory.h    <cstdint>, <string>, KittyMemoryMgr.hpp, unityscan/unityscan.h, ani/async.h
terminal.h  <string>
images.h    <memory>, <string>
video.h     <memory>, <string>
audio.h     <memory>, <string>
font.h      imgui.h
```

`ui.h` intentionally includes only `imgui.h`: it does not include
`imgui_notify.h`, `imgui_toggle.h`, `imgui-wheels.h`, `imgui-knobs.h`,
`imspinner*.h`, `imsearch.h`, `ImGuiFileBrowser.h`, `ImGuiDatePicker.hpp`,
`imgui_datepicker.h`, `imgui_internal.h`, `nlohmann/json.hpp` or
`KittyMemoryMgr.hpp`. Existing `#include "ani/ani.h"`
code keeps working because the umbrella includes `imgui.h`, `imgui_internal.h`,
`ani/ui/notify.h`, `ani/ui/toggle.h`, `ani/ui/wheel.h`, `ani/ui/knob.h`,
`ani/ui/spinner.h`, `ani/ui/search.h`, `ani/ui/filebrowser.h`,
`ani/ui/datepicker.h`, `ani/ui/datepicker_emarti.h`, `ani/ui/datetime.h`,
`KittyMemoryMgr.hpp`,
`<cstdint>`, `<string>`, `<nlohmann/json.hpp>` and every feature header.

```cpp
void ui_main();                       // implemented by the user
void blockSS(bool enable);
void setTouchThrough(bool enable);
void debug(bool enable);
void saveConfig(const nlohmann::json &data, const char *path, const char *password);
void saveConfig(const nlohmann::json &data, const std::string &path,
                const char *password);
nlohmann::json loadConfig(const char *password = nullptr,
                          const std::string &path = std::string());
std::string configPath();

std::string readTerminal();
bool readTerminal(std::string &line);
void writeTerminal(const std::string &text);
void writeTerminal(const char *text);
void showImage(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void hideImage(const char *path);
void closeImage(const char *path);
bool imageVisible(const char *path);
void showVideo(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void hideVideo(const char *path);
void closeVideo(const char *path);
bool videoVisible(const char *path);
void showAudio(const char *path, bool separateWindow = true);
void hideAudio(const char *path);
void closeAudio(const char *path);
bool audioVisible(const char *path);

namespace ani {
  void run();
  void requestExit();
  bool touchThrough();
  int screenWidth();
  int screenHeight();
  int touchRotation();
  bool swipe(float start_x, float start_y, float end_x, float end_y);
  namespace font {
    bool init();
    ImFont *get(const char *name);
  }
}

enum class NotifyType { Success = 0, Warning = 1, Error = 2, Info = 3 };
void notify(const char *message, NotifyType type = NotifyType::Success,
            int duration_ms = 3000);
void LOGI(const char *format, ...);
void LOGW(const char *format, ...);
void LOGE(const char *format, ...);
void LOGD(const char *format, ...);
```

`ani::requestExit()` only sets `g_running=false`; the current frame completes,
then `run()` shuts down input, renderer, EGL and surface. It can be called from
any UI code and repeated safely. `ani::touchRotation()` returns the normalized
rotation (0/90/180/270) from `ANI_TOUCH_ROTATION` or `g_display.rotation` (0..3
is multiplied by 90; multiples of 90 are accepted). `ani::swipe()` lazily opens
a `/dev/uinput` virtual touchscreen (logs `swipe touch ready`), maps overlay
pixel coordinates through `swipeRotationLocked()`/`touchRotation()` with a
fallback comparing raw touchscreen axis ratio against screen orientation, emits
a down, 8 interpolated moves and up, and returns false if device creation fails.
The device is reused across calls and destroyed in `shutdownInput()`.

KittyMemoryEx helpers:

```cpp
namespace KittyMemoryEx {
  KittyMemoryMgr &mem();
  MemoryPatch asmPatch(uintptr_t, const std::string &asm_code);
  MemoryPatch hexPatch(uintptr_t, const std::string &hex);
  MemoryPatch bytesPatch(uintptr_t, const void *data, size_t size);
  bool patchWithAsm(uintptr_t, const std::string &asm_code);
}
```

`KittyMemoryEx::mem()` returns a function-local singleton `KittyMemoryMgr&`,
initialized once via `std::call_once` with
`initialize(getpid(), EK_MEM_OP_SYSCALL, true)` and logged as
`KittyMemoryEx initialized for pid <pid>`. The patch helpers call it internally.
`MemoryPatch` itself is a global class from KittyMemoryEx, not namespaced.

Unity Scan (`unityscan`, included by `ani/memory.h`):

```cpp
namespace unityscan {
struct ClassInfo {
  uintptr_t klass; uintptr_t image; uintptr_t parent; uintptr_t staticFields;
  uint32_t instanceSize; std::string parentName; std::string name;
  std::string nameSpace;
};
class Scanner {
 public:
  Scanner(const KittyMemoryMgr &memory, pid_t pid);
  bool valid() const; pid_t pid() const; void refresh();
  ClassInfo findClass(const std::string &name,
                      const std::string &nameSpace = "") const;
  std::vector<uintptr_t> findObjects(const std::string &name,
      const std::string &nameSpace = "",
      const std::function<bool(uintptr_t)> &validate = {}) const;
  std::vector<uintptr_t> findObjects(uintptr_t klass,
      const std::function<bool(uintptr_t)> &validate = {}) const;
  uintptr_t findObject(const std::string &name,
      const std::string &nameSpace = "",
      const std::function<bool(uintptr_t)> &validate = {}) const;
  std::vector<uintptr_t> findMetadataStrings(const std::string &name) const;
  uintptr_t findMethod(uintptr_t klass, const std::string &name, int argc = -1) const;
  uintptr_t findMethod(uintptr_t klass, const std::string &name,
                       const std::vector<std::string> &paramTypes) const;
  uintptr_t resolveIcall(const std::string &name) const;
  uintptr_t allocRemote(size_t size) const;
  void freeRemote(uintptr_t address) const;
  uintptr_t newString(const std::string &value) const;
  uintptr_t newArray(uintptr_t elementClass, size_t length) const;
  template <class T> uintptr_t makeValueArg(const T &value) const;
  bool invoke(uintptr_t method, uintptr_t obj,
              const std::vector<uintptr_t> &args, uintptr_t &result) const;
  bool invoke(uintptr_t method, uintptr_t obj, uintptr_t &result) const;
  template <class T> bool invoke(uintptr_t method, uintptr_t obj,
      const std::vector<uintptr_t> &args, T &result) const;
  template <class T> bool invoke(uintptr_t method, uintptr_t obj, T &result) const;
  bool invokeVoid(uintptr_t method, uintptr_t obj,
                  const std::vector<uintptr_t> &args) const;
  bool invokeVoid(uintptr_t method, uintptr_t obj) const;
  template <class T> bool unbox(uintptr_t object, T &result) const;
  template <class T> std::vector<T> readArray(uintptr_t array) const;
  bool isAliveObject(uintptr_t obj) const;
  template <class T> std::vector<T> readList(uintptr_t listObj) const;
  int readListSize(uintptr_t listObj, int fallback = -1) const;
  bool isValidList(uintptr_t listObj) const;
  std::string readString(uintptr_t string) const;
  template <class T> bool getStaticField(uintptr_t klass,
      const std::string &fieldName, T &result) const;
  template <class T> T getStaticField(uintptr_t klass,
      const std::string &fieldName) const;
  template <class T> bool readValue(uintptr_t address, T &value) const;
  template <class T> T read(uintptr_t address, T fallback = T{}) const;
  template <class T> bool write(uintptr_t address, const T &value) const;
  bool readableAddr(uintptr_t address) const;
};
ClassInfo findClass(const KittyMemoryMgr &memory, pid_t pid,
                    const std::string &name,
                    const std::string &nameSpace = "");
std::vector<uintptr_t> findObjects(const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name, const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});
std::vector<uintptr_t> findObjects(const KittyMemoryMgr &memory, pid_t pid,
    uintptr_t klass, const std::function<bool(uintptr_t)> &validate = {});
uintptr_t findObject(const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name, const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});
}
```

`Scanner` loads and sorts `getAllMaps(pid)` in its constructor and again on
`refresh()`. `findClass()` streams readable `global-metadata.dat` maps in 1 MiB
chunks (or, when no named metadata mapping exists, locates the metadata magic
header in a writable or anonymous heap mapping), collects exact NUL-terminated
class-name strings with `memchr`, then scans writable heap maps once in 64 KiB
chunks for pointers to any candidate string, checking anonymous maps largest
first and stopping at the first validated `Il2CppClass*` (`name`, `namespaze`,
matching valid `byval_arg`/`this_arg` IL2CPP type kinds, readable `image`). Map
lookups use a sorted binary search and strings are read without per-call
allocation. `findObjects()` scans all writable heap maps for the class pointer,
rejects an object whose monitor pointer at `+0x8` is non-zero, then calls the
optional `validate` callback; `findObject()` stops at the first accepted object.
Static fields are read from `ClassInfo::staticFields + offset`, instance fields
from `object + offset`. Addresses are valid only for the current process launch
and full object scans are expensive; cache class pointers and scan on demand.

Method/value APIs resolve target `libil2cpp.so` symbols once
(`il2cpp_runtime_invoke`, `il2cpp_object_unbox`,
`il2cpp_class_get_method_from_name`, `il2cpp_class_get_methods`,
`il2cpp_resolve_icall`, `il2cpp_class_get_field_from_name`,
`il2cpp_field_static_get_value`, `il2cpp_alloc`/`il2cpp_free`,
`il2cpp_string_new`, `il2cpp_array_new`, best-effort `il2cpp_domain_get`/
`il2cpp_thread_attach`) and run calls through `KittyMemoryMgr::trace` with a
5000 ms default timeout. `refresh()` clears cached symbols, icalls and thread
state. `findMethod` uses method iteration for `argc < 0` and parameter-type
matching, with `il2cpp_class_get_method_from_name` fallback; `invoke*` passes
exact `void** params` values (value types as target addresses from
`makeValueArg`/`allocRemote`, references as object pointers, strings/arrays
from `newString`/`newArray`), checks the exception slot and returns `false` on
exceptions or unexpected null results; `invokeVoid` ignores the result.
`unbox` uses `il2cpp_object_unbox` with a `+0x10`/`+0x08` object-data fallback.
`readArray<T>` uses pointer-size-aware length/data offsets (`+0x18`/`+0x20` on
64-bit, `+0x0C`/`+0x10` on 32-bit) and rejects lengths `<= 0` or `> 100000`;
`isAliveObject` checks `UnityEngine.Object`'s `m_CachedPtr` at `+0x10`/`+0x08`
(64/32-bit); `readList<T>` reads `List<T>._items` at `+0x10`/+0x08 and `_size`
at `+0x18`/+0x0C (64/32-bit), returns `_size` elements from the backing array
data at `+0x20`/+0x10, and rejects invalid pointers or sizes `<= 0`/`> 100000`;
`readListSize` returns `_size` or its fallback; `isValidList` accepts a
readable list with `0 <= _size <= 512` and a readable backing array when
non-empty; `readString` uses `+0x10`/`+0x14` (`+0x08`/`+0x0C` on 32-bit),
rejects `<= 0` or `> 4096`, and maps non-ASCII UTF-16 code units to `'?'`.
`getStaticField` resolves a field by name and calls
`il2cpp_field_static_get_value`; managed string fields are read via
`readString`. Native argument memory (`makeValueArg`/`allocRemote`) should be
freed with `freeRemote`; managed strings/arrays must not be freed that way.
Device verification (Android 12 arm64, Sniper 3D + SWAT) covered method
lookup, overload selection, static/instance invokes, exception failure,
unboxing, string/array creation and reading, icall resolution and static fields.
See `docs.md` section 5.12 for the complete example, argument rules and limits.

Terminal: `readTerminal()` uses `poll()` on stdin and only returns a complete
line, so the render loop never blocks. `writeTerminal()` writes to stdout and
flushes. Neither function changes terminal modes. `16_image_terminal.cpp`
demonstrates both.

Images: `assets/images/*.png|jpg|jpeg` are converted by
`cmake/embed_images.cmake` into `generated/embedded_images.cpp`, compiled by
the separate `ani_embedded_images` object target and linked only into CMake
executables that select the `images` library (`ani/images.h` or
`ani/ani.h`). The implementation lives in `libs/images/images.cpp` with
`stb_image.h` under `libs/images/stb`; both are compiled only for that token.
`showImage()` looks up the generated registry
by full path, suffix at a directory boundary or file name, decodes the bytes
with stb_image, uploads one GL texture per image and caches it under the image
path. If no embedded image matches, it falls back to opening a runtime PNG/JPEG
file, so picked runtime images work in CMake builds too. Embedded images show an
info line ending in `embedded`; runtime files show `file`; misses show
`not found: <name>`.

When `ANI_HAS_EMBEDDED_IMAGES` is undefined (AIDE/ndk-build), the same
`showImage()` treats `path` as a runtime PNG/JPEG file, opens it with
`stbi_load()`, caches textures by runtime path, and assigns placement order by
first successful path via `runtimeIndex()`. Missing/unreadable/empty paths show
`not found: <name>`; decode failures show `cannot decode: <name>`; successes
show `%dx%d file` in the info line. The title is `Image <basename>` in both
modes. Inline images draw in the current ImGui window; separate windows
(`separateWindow = true`) are registered in `activeViewers()`, drawn by
`drawImageWindows()` after `ui_main()`, and use titlebar minimize/collapse and
close buttons (no bottom Exit control). Closing sets `visible=false` and marks
the viewer dismissed so a repeated `showImage()` call on the next frame does not
reopen it; a call after at least one skipped frame, or `hide()`/`show(false)`,
reopens it. `ani::image::Viewer` wraps the same state with `show(bool)`,
`hide()`, `close()`, `load()`, `reload()`, `draw()` and `setSize()`.
`resetImages()` releases textures on surface recreation and clears the runtime
order list. Relative runtime paths use the process working directory.

Videos: `assets/videos/*.mp4` are embedded by `cmake/embed_videos.cmake` into
`generated/embedded_videos.cpp` (CMake defines `ANI_HAS_EMBEDDED_VIDEOS`).
`Lana-Del-Rey.mp4` is the default asset; the build target runs the embed script
each build and compares a file size/timestamp signature plus the size cap, so
adding, replacing or deleting assets refreshes the generated table without a
clean build (oversized files are skipped with a warning).
`video::Player` materializes embedded bytes to `ani_video_<hash>.mp4` in
`$TMPDIR`, the executable directory, `/tmp` or `.`, then opens the path with
`AMediaExtractor_new`/`AMediaExtractor_setDataSource`. Runtime files are
preferred automatically; `file:`/`path:` and `asset:`/`embedded:` prefixes force
lookup mode, and `showVideoFile()` selects a runtime file. The video track is
selected, `AMediaCodec_createDecoderByType` is configured synchronously, input
samples are queued from `AMediaExtractor_readSampleData`, output buffers are
read with `AMediaCodec_getOutputBuffer` and converted from YUV420 planar or
semi-planar (honoring stride, slice-height and crop keys) to RGBA on the CPU.
Optional audio uses a separate extractor/MediaCodec and an OpenSL ES buffer queue;
unsupported or absent tracks leave video available without sound. The RGBA frame
is uploaded to one GL texture. Playback timing uses a `steady_clock` wall
position and a pending decoded frame; seeks use
`AMediaExtractor_seekTo(..., AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC)`, flush both
codecs and decode video forward. `showVideo(self, height, width, separateWindow)`
manages separate inline/window keys so both modes for one source can coexist;
inline draws in the caller's window every frame, separate windows persist through
`activePlayers()` and `drawVideoWindows()`. Controls are Play/Pause, `-10s`,
`+10s` and Audio ON/OFF; separate windows use titlebar minimize/collapse and
close buttons. Closing sets `visible=false` and the dismissed flag so repeated
`showVideo()` calls on the next frame keep the window hidden; `hideVideo()`/
`closeVideo()` reset/dismiss the managed player. `resetVideos()` calls
`releaseResources()` on registered players; the next draw reopens and resumes
from the saved position. Conversion follows requested `height`/`width` and is
capped at a 1280 edge / 1280x720 pixels; each frame decodes up to two pending
buffers and drops stale frames behind playback position. CMake embedding skips
MP4 files over `ANI_VIDEO_MAX_BYTES` (default 16777216 = 16 MiB) with a warning;
those files are never embedded and must be loaded as runtime files. Runtime
files above 16 MiB are not guaranteed to render smoothly: large/high-resolution
or high-bitrate clips can lag, drop frames, exhaust memory/decoder resources or
fail on some devices, so keep them reasonably encoded.

Audio: `audio.h` / `libs/audio/audio.cpp` is separate from video and accepts
MP3 only (`audio/mpeg`/`audio/mp3`). `showAudio(path, separateWindow = true)` manages
`ani::audio::Player` instances keyed by source and window mode. CMake embeds
`assets/audio/*.mp3` via `cmake/embed_audio.cmake` into
`generated/embedded_audio.cpp` with `ANI_AUDIO_MAX_BYTES` (default 16777216 =
16 MiB; oversized files skipped with a warning) and materializes embedded bytes
to `ani_audio_<hash>.mp3` in `$TMPDIR`, the executable directory, `/tmp` or `.`.
Existing readable runtime files are preferred automatically; `file:`/`path:`
force runtime lookup, `asset:`/`embedded:` force embedded lookup, and
`assets/audio/<basename>` is also checked. AIDE reads runtime files only.
`Lana-Del-Rey.mp3` is the default asset. `MediaExtractor` selects the audio
track, `MediaCodec` decodes PCM (16-bit/8-bit/float converted to 16-bit
stereo/mono), and an OpenSL ES simple buffer queue plays it. The window shows
position/duration and controls **Play/Pause**, **-10s**, **+10s** and
**Audio ON/OFF**: `pauseInternal()` sets the OpenSL play state to PAUSED and
stops position ticking while keeping decoder/output alive; `resumeInternal()`
restarts the queue or marks it for replay; `seekInternal()` clamps the target
to duration, calls `AMediaExtractor_seekTo(..., SEEK_CLOSEST_SYNC)`,
`AMediaCodec_flush(codec)` and `resetQueue()`, clears EOS/ring state and updates
`positionUs`, so the next playback pass starts from the new MP3 frame. OFF
releases the decoder and output queue and resets position; ON reopens and
restarts from the beginning. Separate windows use titlebar minimize/collapse
and close buttons (closing hides even across repeated `showAudio()` calls);
`hideAudio()`/`closeAudio()` and class `audioOn()`/`audioOff()`/`toggle()`,
`pause()`, `resume()`, `paused()`, `seekBy(seconds)` and `seekTo(seconds)` mirror
the same state. `drawAudioWindows()` runs after `ui_main()` and `resetAudios()`
releases resources on shutdown/surface recreation.

Logging: `debug(true)` mirrors `logMessage()` output to stderr, so a binary
launched from a terminal shows engine logs live. `debug(false)` stops the
terminal mirror; logcat always receives everything under the
`android-native-imgui` tag. `ANI_DEBUG=1` enables it before `run()` so startup
logs (display, EGL, fonts) are included. `src/ani/engine.cpp` implements
`logMessage()`; other modules call it instead of `__android_log_print`.

`LOGI()`, `LOGW()`, `LOGE()` and `LOGD()` are explicit printf-style calls
implemented in `src/ani/log.cpp`. They always print when called, regardless of
`debug()`, and also go to logcat. When stderr is a terminal the label is colored
(green, yellow, red, cyan); when redirected to a file the ANSI codes are
omitted. Use them for user-visible messages; use `debug()` only to mirror the
engine's own logs.

HTTP:

```cpp
namespace ani::http {
  using Headers = std::map<std::string, std::string>;
  struct Response {
    int status = 0; Headers headers; std::string body; std::string error;
    bool ok() const; nlohmann::json json() const;
  };
  Response get(url, headers = {});
  Response post(url, body, headers = {});
  Response put(url, body, headers = {});
  Response patch(url, body, headers = {});
  Response del(url, headers = {});
  Response head(url, headers = {});
  Response request(method, url, body = {}, headers = {}, timeout_ms = 10000);
}
```

`http://` and `https://` URLs take the same path. HTTPS is handled by the
vendored mbedTLS 2.28.10 (TLS 1.2) with `MBEDTLS_SSL_VERIFY_REQUIRED`, SNI and
host-name verification. Roots come from the Android system store plus
`assets/certs/ca-bundle.pem`, embedded as `generated/embedded_certs.cpp` by
`cmake/embed_certs.cmake` only for CMake targets whose include graph selects
HTTP. AIDE builds use only the Android system store. Redirects are followed up
to five hops. The response
cap is 16 MiB. See section 10.8 for the remaining limits.

## 8. Config

Default path is derived at runtime: `executableDir()/config/config.json`.
`executableDir()` uses `readlink("/proc/self/exe")` on Android/Linux,
`_NSGetExecutablePath` on macOS, `GetModuleFileNameA` on Windows. Never
hard-code `/data/local/tmp`. The 3-argument `saveConfig(data, path, password)`
and `loadConfig(password, path)` overloads accept a custom file path; a null or
empty path still uses the default, and a null or empty password means plain
JSON.

Formats:

```text
plain JSON

ANI1 + base64(nonce[12] || tag[16] || ciphertext)   legacy fixed key
ciphertext = ChaCha20(static_key, nonce, plaintext)
tag        = SHA-256(static_key || nonce || ciphertext)[0..15]

ANI2 + base64(nonce[12] || tag[16] || ciphertext)   password based
key        = SHA-256("android-native-imgui::config::v2::" || password)
ciphertext = ChaCha20(key, nonce, plaintext)
tag        = SHA-256(key || nonce || ciphertext)[0..15]
```

`saveConfig(data, path, "mypass")` writes `ANI2`; loading it with a null/empty
password fails (`config password required`) and `loadConfig("mypass", path)` must
be used. Wrong password fails the tag check. The old default-path boolean
overloads remain compatibility-only for legacy `ANI1` (fixed project constant,
obfuscation not secret storage) and are not used by workspaces, examples or new
code; `ANI2` depends on the caller's password. Writes go to `<file>.tmp` and are
renamed, so a crash does not truncate the previous config.

## 9. Libraries and metadata

Every library under `libs/` has a `.txt` metadata file. Fields:

```text
name=...            display name
path=...            directory relative to the root
compile=...         source-glob | source-static | header-only | built-in | prebuilt-archive
includes=...        comma-separated include roots (relative to repo root)
sources=...         files or globs relative to path (source rules)
artifact=...        archive path relative to path, <abi> replaced (prebuilt-archive)
depends=...         comma-separated libraries that must exist and cannot be removed
header=...          optional selectable public header relative to repo root (validated to exist)
kind/notes          documentation only
```

`header=` is functional, not documentation: both `scripts/features.py` and
`scripts/features.sh` resolve that header path back to the library ID so
including it (for example `ani/ui/wheel.h`) selects the library. The UI
libraries set `header=include/ani/ui/notify.h`, `toggle.h`, `wheel.h`,
`knob.h`, `spinner.h`, `search.h`, `filebrowser.h`, `datepicker.h` and
`datepicker_emarti.h` (the two date picker libraries).
There is no auto-update and metadata has no Git fields. `scripts/update.sh`,
`make update` and the `update=`, `repo=`, `branch=`, `commit=` and `files=`
keys were removed because libraries are maintained locally in this repository.
Unknown metadata keys are rejected.

`scripts/libraries.py` parses and validates metadata and generates:

- `libs/libraries.cmake`: per-library `ANI_LIB_<ID>_KIND`, `_INCLUDES`,
  `_SOURCES`, `_TARGET` and `_ARCHIVE` variables, source globs, separate static
  targets (`source-static`) and imported prebuilt archive targets
  (`prebuilt-archive`). `CMakeLists.txt` reads only the variables for selected
  feature/library IDs.
- `libs/libraries.mk`: per-library `ANI_LIB_<ID>_KIND`, `_SOURCES`,
  `_INCLUDES` and `_LDLIBS` variables plus `ANI_LIBRARY_IDS`, included by the
  canonical `AIDE/jni/Android.mk`.

`scripts/features.py` (and its POSIX `sh`/`sed`/`grep` mirror
`scripts/features.sh` for AIDE devices without `python3`) walks local `#include`
resolution from each target's source plus `src/entry.cpp`, maps built-in
headers (`log.h`, `config.h`,
`crypto.h`, `http.h`/`net.h`, `memory.h`, `terminal.h`, `images.h`, `video.h`,
`audio.h`, `font.h`), maps metadata `header=` paths (`ani/ui/notify.h`,
`ani/ui/toggle.h`, `ani/ui/wheel.h`, `ani/ui/knob.h`, `ani/ui/spinner.h`,
`ani/ui/search.h`, `ani/ui/filebrowser.h`, `ani/ui/datepicker.h`,
`ani/ui/datepicker_emarti.h`) and library folders to tokens, then closes
over library `depends=`. A `ui.h`-only target therefore selects no UI library;
the optional UI libraries are reached only through their `header=` path. `CMakeLists.txt` creates one cached `OBJECT` core per feature-token
signature and links only selected library targets; generated embedded
image/cert targets are linked conditionally. `AIDE/jni/Android.mk` computes `ANI_FEATURES` with `features.py`, falls back to
`features.sh` when Python is unavailable, and filters `LOCAL_SRC_FILES`,
`LOCAL_C_INCLUDES` and `LOCAL_LDLIBS` before `include $(BUILD_EXECUTABLE)`.
A host-checked AIDE build with `ANI_PYTHON` forced missing
(`example:01_hello_menu`) compiles only base engine + ImGui + the `imgui_toggle`
selected by that example's `ani/ui/toggle.h` include; a `ui.h`-only target
selects no optional UI library because the old `imgui_notify imgui_toggle`
fallback was removed (an empty/failed scan is base-only). The stale AIDE `obj/`
directory must be cleaned once after switching from the old compile-all fallback
so old object folders are removed. The canonical module is used by the main
AIDE project, `workspace/jni/Android.mk` and copied into every AIDE example
project by `scripts/sync_aide_examples.sh`.

Library workflow:

```sh
cd libs
./install.sh mylib/mylib.txt   # validate metadata, regenerate wiring, sync AIDE
./remove.sh mylib              # also accepts mylib/mylib.txt; refuses if depended on
```

`install.sh` and `remove.sh` call `scripts/libraries.py` and then
`scripts/sync_aide_examples.sh`. `make add-file KIND=lib NAME=mylib` (or
`make add-lib NAME=mylib`) scaffolds a new library with `include/ani/ui/mylib.h`
and calls `libs/install.sh` for you. No manual edits to `CMakeLists.txt` or
`AIDE/jni/Android.mk` are needed. To update an existing library, edit its files
and/or `.txt` metadata, then rerun `cd libs && ./install.sh <name>/<name>.txt`
when metadata or the source file list changes; if only source/header content
changes, rebuild directly. `make check` verifies metadata, wiring and file
existence. `libs/unityscan` is a multi-file source-glob example with
`depends=kittymemoryex`; `ani/memory.h` includes its public header so targets
including that header select both libraries. `make check` validates metadata, paths,
dependencies and generated wiring and prints host, Termux detection, tool
versions, NDK, library status, compile-rule files, AIDE modules and readiness
with colored output. It detects a library folder whose metadata is missing and
stale wiring left behind when a library directory was deleted without
`remove.sh`. It ignores non-metadata `.txt` files such as `CMakeLists.txt` and
`LICENSE.txt` by requiring a `name=` line.

## 10. Gotchas and known issues

### 10.1 Keystone is prebuilt only

Do not add Keystone with `add_subdirectory` or reintroduce an LLVM source
build; use the committed `libs/keystone/libs-android/<abi>/libkeystone.a`
archives and `libs/keystone/include` headers. Both CMake and AIDE link the
archive for the target ABI. KittyMemoryEx's `depends=keystone` stops
`./remove.sh keystone` while KittyMemoryEx remains installed.

### 10.2 C++ standard split

Root project: C++20 (KittyMemoryEx, `ANativeWindowCreator.h` uses C++20 in the
CMake build). AIDE/ndk-build still compiles shared sources with `-std=c++17`;
keep new shared code compatible with both. Config file operations use portable
POSIX/Windows APIs without `<filesystem>` for AIDE compatibility. C++20-only
`__VA_OPT__` was removed from the native surface logging macros; they now use
C++17-compatible variadic macros. Keystone is linked as a prebuilt archive, so
its old LLVM sources are no longer compiled into this project.

### 10.3 Format-security

The NDK treats non-literal format strings as errors. The notify header uses
them. The flags are already set in `CMakeLists.txt` and `AIDE/jni/Android.mk`.

### 10.4 Font ownership

`MergeIconsWithLatestFont(size, false)` must receive `false`, because the
Font Awesome data is a static array and must not be freed by ImGui.

### 10.5 notify layout

`libs/imgui-notify` is intentionally flattened from the upstream
`example/src/` directory. The CMake include path is `libs/imgui-notify`, not
`libs/imgui-notify/example/src`. If you replace it with an upstream clone that
keeps `example/src/`, update `includes=` in `imgui_notify.txt` and re-run
`libs/install.sh imgui-notify/imgui_notify.txt`. Keep
`header=include/ani/ui/notify.h` in the metadata so including that wrapper still
selects the library. Notify-specific engine code in `src/ani/engine.cpp` and
`src/ani/fonts.cpp` is compiled under `ANI_FEATURE_NOTIFY`; the public enum and
declaration live in `include/ani/ui/notify.h`.

### 10.6 Display geometry and orientation

`ANativeWindowCreator` was patched so `GetDisplayInfo()` returns
`layerStackSpaceRect.width/height` directly. The upstream fork forced
max/min landscape dimensions, which is wrong for portrait devices. Touch
transform assumes raw coordinates match the surface frame; if a device reports a
rotated frame, launch with `ANI_TOUCH_ROTATION=90|180|270`.

Still unverified on hardware: action bar insets, cutouts, per-app rotation,
multi-display. If text and touch are misaligned, compare the surface size from
`GetDisplayInfo()` with the raw ABS ranges and the compositor rotation.

### 10.7 blockSS

Changing it recreates only the native/EGL surface. The ImGui context remains
alive, preserving window position and active text field state.

### 10.8 HTTP and HTTPS

HTTP and HTTPS share one code path. HTTPS uses mbedTLS 2.28.10 (TLS 1.2 only)
with `MBEDTLS_SSL_VERIFY_REQUIRED`, SNI and host-name verification. The client
loads `/system/etc/security/cacerts`, `/etc/security/cacerts` and
`/data/misc/keychain/cacerts-added` when readable, then adds the embedded
Mozilla bundle from `assets/certs/ca-bundle.pem`. A verification failure sets
`error` and returns no body.

Synchronous requests run on the calling thread and block the UI. `ani/async.h`
provides a worker pool plus task and callback APIs used by HTTP, memory and
Unity operations. HTTP async callbacks are pumped back onto the render/main
thread. The sync and async transports share cancellation checks, but there is
still no cookie jar, proxy, HTTP/2 or streaming. Redirects are followed up to
five hops, chunked and `Content-Length` bodies are decoded, and the response cap
is 16 MiB. A slow synchronous server can block a frame for up to the timeout
(10 seconds by default).

Keep the in-house client: do not add libcurl/cpr. TLS is provided only by the
vendored mbedTLS tree, so both CMake and AIDE builds stay self-contained.

### 10.9 Multi-touch

Only the first finger drives the ImGui mouse. Additional fingers are parsed into
slots but do not produce independent ImGui pointers. This is enough for menus,
not for pinch gestures.

### 10.10 AIDE

`AIDE/jni/Android.mk` is the canonical `BUILD_EXECUTABLE` module;
`AIDE/jni/Application.mk` sets the ABI, platform, STL and flags. In the AIDE
app, building another ABI requires editing `APP_ABI` in that project's own
`jni/Application.mk`; the root `Makefile` does not edit AIDE
`Application.mk` files. `make aide ABI=...` / `AIDE/build.sh <abi>` override
`APP_ABI` on the ndk-build command line for that invocation.
`AIDE/jni/main.cpp` is the default source AIDE Plus users edit directly. AIDE
here means AIDE Plus (https://t.me/aideplus), the on-device Android app for
building Android apps, Kotlin apps, Xposed modules and mod menus. The AIDE
project root for it is `AIDE/`, because AIDE expects `jni/` inside the opened
folder. `workspace/jni/Android.mk` sets `ANI_PROJECT_DIR := ../../workspace` and
includes the module, so opening `workspace` builds `workspace/main.cpp`.

Never wrap `LOCAL_PATH := $(call my-dir)` in `ifndef LOCAL_PATH`. AIDE's
ndk-build sets `LOCAL_PATH` to a path inside its own `android-ndk-aide/sources`
tree before the project module is read, so the guard kept that value and
`$(PROJECT_ROOT)/src/entry.cpp` resolved to
`.../android-ndk-aide/sources/src/entry.cpp` with
`No rule to make target`. Use `ANI_PROJECT_DIR` when a module must be shared; the
canonical project therefore always starts with an unconditional
`LOCAL_PATH := $(call my-dir)`.

The canonical module and every example keep `main.cpp` relative
(`ANI_PROJECT_DIR := .` inside `jni/`). An absolute source path made AIDE create
nested `obj/.../storage/...` folders and fail, while the relative path is what
the working example projects use.

Each example has its own AIDE-openable project under
`AIDE/jni/example/<name>/jni/`. In AIDE's file browser, navigate to the folder
that contains `jni/` and tap `Open this Native Executable Project`, build, then
run `libs/arm64-v8a/android-native-imgui` as root. Browsing into `jni/` or
opening a file from another project does not switch the active project.
`scripts/sync_aide_examples.sh` regenerates all projects after the canonical
module or an example changes; `libs/install.sh` and `libs/remove.sh` call it
automatically after updating library wiring. The AIDE module compiles the same
`native_surface` sources, so Android 16 QPR/17 runtime `libgui` probing works
there too. AIDE builds leave `ANI_HAS_EMBEDDED_IMAGES`,
`ANI_HAS_EMBEDDED_VIDEOS`, `ANI_HAS_EMBEDDED_AUDIO`,
`ANI_HAS_EMBEDDED_FONTS` and `ANI_HAS_EMBEDDED_CERTS` undefined, so
`showImage()`/`showVideo()`/`showAudio()` load runtime files, `ani::font::get()`
searches the project-root `FontList.txt` and `assets/fonts/` compiled in via
`-DANI_PROJECT_ROOT_PATH=\"$(PROJECT_ROOT)\"` the same way for the
canonical, added and example modules, plus fallback runtime paths (or direct
`/` paths), and HTTPS uses the system CA store only. `FontList.txt` is read at
runtime (cached per process, cleared on surface recreation), so font registry
changes need no rebuild in AIDE; if the project is moved, pushing
`FontList.txt` and `assets/fonts/` to `/data/local/tmp/` still works. See
`AIDE/README.md` for in-app steps, Git pull and troubleshooting.

Added AIDE projects created by `make add-file` use the same complete project
layout as the examples: `AIDE/jni/<name>/` holds `jni/<name>.cpp`,
`jni/Android.mk` and `jni/Application.mk`. Navigate to `AIDE/jni/<name>` in the
AIDE app and tap `Open this Native Executable Project` to build only that
project's source and write `obj/` and `libs/<abi>/android-native-imgui` inside
its folder. `make aide` discovers
them via `AIDE/jni/*/jni/Android.mk`, and `AIDE/build.sh <abi> aide:<name>`
builds them with ndk-build into `build/aide/<abi>/added/<name>/`. They are
generated from the canonical files with
`PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../..)` and a plain
`ANI_PROJECT_DIR := .`; the own source `<name>.cpp` replaces `main.cpp`.

`make aide` (or `AIDE/build.sh <abi>`) puts all command-line ndk-build output
under `build/aide/<abi>/`; building in the AIDE app writes `obj/` and `libs/`
inside the opened project folder. The generated
`libs/libraries.mk` links `libs/keystone/libs-android/<abi>/libkeystone.a` for
the target ABI, so assembly patches work in AIDE without extra setup. AIDE
targets are not listed in the `make push` / `make run` file menu; build them
with `make aide` or `AIDE/build.sh` and push the output manually if needed.

### 10.11 ImGui 1.93 dynamic fonts

This tree uses Dear ImGui 1.93, which builds font textures on demand. The
OpenGL3 backend sets `ImGuiBackendFlags_RendererHasTextures` during
`ImGui_ImplOpenGL3_Init()`. `initFonts()` must run after that call, and it must
not call `ImFontAtlas::Build()`. Calling `Build()` early logs:

```text
[imgui-error] In window 'NULL': Called ImFontAtlas::Build() before
ImGuiBackendFlags_RendererHasTextures got set!
```

`MergeIconsWithLatestFont(font_size, false)` stays after the main font is added.
Keep `FontDataOwnedByAtlas = false` because the icon data is static.

`ani::font::get()` uses the same dynamic atlas: it calls
`AddFontFromMemoryTTF` for a selected embedded blob (`FontDataOwnedByAtlas =
false`, `FontNo = face`) or `AddFontFromFileTTF` for a runtime file on first
request, then caches the `ImFont*` in `src/ani/font.cpp`. `initFonts()` calls
`ani::font::resetFontCache()` under `ANI_FEATURE_FONT` so surface recreation
drops stale pointers; the next `get()` creates fonts in the new context. The
default size helper matches `fonts.cpp`'s system font size formula.

### 10.12 Title bar button size and touch padding

The title bar collapse/close buttons are drawn larger than the title text so
they are easy to tap. The vendored ImGui code is patched in two places:

- `CloseButton()` and `CollapseButton()` take an optional `size` argument
  (default `g.FontSize`).
- `RenderWindowTitleBarContents()` uses `TITLE_BAR_BUTTON_SCALE` (1.35) for the
  button size and arrow scale, while the title text keeps the normal font size.
  `TitleBarHeight` uses the same constant.

`TITLE_BAR_BUTTON_SCALE` is defined once in `core/imgui/imgui.cpp` and is
used by both the title bar layout and `Begin()`. If the value changes, both
places stay in sync automatically.

`style.TouchExtraPadding` is `(0, 0)`. The previous `8 * scale` value expanded
the invisible window-resize borders inward. On a phone the top resize border
then covered the collapse button, so taps on the arrow started a resize instead
of collapsing the window. Keep this at zero unless the resize border is reduced
at the same time.

### 10.13 Android 16 QPR and Android 17 libgui symbols

`SurfaceComposerClient::mirrorSurface` changed signature across releases:

| Release | AOSP signature |
| --- | --- |
| Android 11–15, Android 16 initial | `mirrorSurface(SurfaceControl*)` |
| Android 16 QPR1/QPR2 | `mirrorSurface(SurfaceControl*, SurfaceControl* stopAt)` |
| Android 17+ | `mirrorSurface(SurfaceControl*, SurfaceControl* stopAt, SurfaceControl* cropBy)` |

Android 16 QPR has the same major version (`16`) as the initial Android 16
release, so selecting the symbol by version number alone is wrong. The
`Functionals` constructor probes the three mangled symbols newest-first and
calls the exported one with null `stopAt`/`cropBy` (see
`core/native_surface/AndroidVersionSupport.h`).

Android 17 also changed
`SurfaceComposerClient::createSurface(..., const LayerMetadata&, ...)` from the
Android 14–16 by-value `LayerMetadata` parameter, which changes the mangled
symbol (`RKNS_3gui13LayerMetadataE` vs `NS_3gui13LayerMetadataE`). The loader
probes the Android 17 symbol first and falls back to the Android 14–16 one.
Other libgui symbols used by the project (`LayerMetadata`, `Transaction`,
`SurfaceControl`, display tokens) kept their Android 14+ signatures. Android 17
also moved `RefBase.cpp`/`String8.cpp` into `libutils/binder`, but
`libutils.so` still exports the same symbols via its whole-static-lib link.

### 10.14 Video playback

- The video feature links `libmediandk` (`-lmediandk`) and OpenSL ES
  (`-lOpenSLES`) and requires a platform decoder for the MP4 video MIME type.
  Optional audio uses a separate MediaCodec decoder and OpenSL ES PCM queue;
  unsupported audio gracefully leaves video-only playback. H.264/AVC in MP4 is
  the most portable video format.
- `MediaExtractor` takes a path, so CMake builds extract embedded bytes to a
  temp file and cache the path per embedded video. Relocation and surface
  recreation refresh extraction if the file disappears or size changes.
- Seek is keyframe based (`PREVIOUS_SYNC`) and then decodes forward; it is
  approximate and can be slow on long-GOP files. The `-10s`/`+10s` buttons use
  the current position, and a seek near EOF clamps to the last frame.
- Output color formats are handled from the output format's `color-format`:
  planar and semi-planar YUV420 layouts, with fallback probing. Exotic formats
  report `unsupported video frame format`.
- Video decoding happens on the render thread in the current synchronous
  implementation; conversion size follows requested dimensions and is capped at
  a 1280 edge / 1280x720 pixels, with a two-buffer per-frame decode budget and
  stale-frame discard. Large frames or slow software decoders can still lower
  the frame rate.
- CMake embedding skips MP4 files larger than `ANI_VIDEO_MAX_BYTES` (default
  16 MiB) before hex expansion and logs a warning (never embedded), and MP3
  files larger than `ANI_AUDIO_MAX_BYTES` (default 16 MiB); keep such clips as
  runtime files and load with `showVideoFile()`/`file:` or `showAudio()`/`file:`.
  Runtime files are not limited by the embed cap, but videos larger than
  16 MiB or with high resolution/bitrate are not guaranteed to render smoothly:
  they may lag/stutter, drop frames, exhaust decoder/memory resources or fail
  to decode/render on some devices. Keep runtime videos reasonably encoded
  (H.264/AAC MP4, moderate resolution/bitrate).

### 10.15 Audio playback

- `audio.h` is separate from video and accepts **MP3 only** (`audio/mpeg` or
  `audio/mp3` via `MediaExtractor`); other formats report an unsupported-MP3
  error. CMake embeds `assets/audio/*.mp3` up to `ANI_AUDIO_MAX_BYTES` (default
  16 MiB) into `embedded_audio.cpp` and materializes bytes to a temp file;
  runtime files, `assets/audio/<basename>`, and `file:`/`path:` or
  `asset:`/`embedded:` prefixes also work. AIDE reads runtime files only.
- The UI has **Play/Pause**, **-10s**, **+10s** and **Audio ON/OFF** controls.
  Play/Pause pauses/resumes OpenSL ES without releasing the decoder;
  OFF releases the decoder and OpenSL ES output and ON reopens/restarts from the
  beginning; `-10s`/`+10s` seek by seeking `MediaExtractor`, flushing
  `MediaCodec` and resetting the OpenSL ES queue. `showAudio()` defaults to a
  separate persistent window with titlebar minimize/collapse and close buttons;
  close hides it even if `showAudio()` is called every frame.
  `showAudio(path, false)` draws inline when called each frame.
- The feature links `libmediandk` + `libOpenSLES` only when `ani/audio.h` (or the
  umbrella) is in the include graph. Keep the MP3 readable by the process.

### 10.16 Fonts, FontList, aliases and selective embedding

- `FontList.txt` at the repository root is the canonical registry, one
  `name = path` per line (comments `#`, blank lines ignored); built-in entries
  map all 14 aliases to the six Noto files under `assets/fonts/`. Built-in
  alias/face tables remain in `src/ani/font.cpp` (`kAliases`) and
  `scripts/font_map.py` (`ALIASES`, face 1 for `korean`, face 2 for `chinese`)
  as a fallback when the list is missing; keep them in sync with the registry.
- `ani::font::get(name)` trims/lowercases the key, returns a cached `ImFont*`,
  and otherwise tries embedded data first (CMake, when `ANI_HAS_EMBEDDED_FONTS`
  is defined), then runtime lookup. Runtime tries a direct `/` path first;
  otherwise it loads `FontList.txt` once from candidate roots
  (`ANI_PROJECT_ROOT_PATH`, cwd, executable dir and up to 8 ancestors,
  `/data/local/tmp`; first non-empty list wins), resolves the listed value
  (absolute, or relative under a candidate root; `assets/font/` and
  `assets/fonts/` interchange; case-insensitive basename/stem match in those
  folders), and falls back to alias/file/stem matching in
  `assets/fonts`/`assets/font`/`fonts` under candidate roots, cwd/executable
  directories, `/data/local/tmp/assets/fonts`, `/data/local/tmp/fonts` and
  `/system/fonts`. Missing names cache `nullptr` and log `font: not found:
  <key>`; successful loads log `font: <key> embedded (<bytes> bytes, face N)`
  or `font: <key> file <path> (face N)`.
- Font sizing: `font.cpp`/`fonts.cpp` default size is
  `max(24, 30 * clamp(min(display.x, display.y) / 1080, 0.55, 4.0))` (24 px on
  720x1612). `visualScaleFromMemory`/`visualScaleFromFile` parse TTF/OTF/TTC
  `head` + `hhea` metrics for the selected face; when
  `(ascender - descender) / unitsPerEm > 1.6`, `ExtraSizeScale =
  clamp(ratio / 1.15, 1.0, 2.5)` (Arabic ~1.84x, Urdu ~2.17x), else `1.0` for
  Latin/CJK. `imgui_draw.cpp` bakes ascent/descent with `ScaleFactor *
  baked->Size` where `ScaleFactor` already includes `ExtraSizeScale` (do not
  multiply it again), and `shaping.cpp` `fontLineHeight()` uses
  `max(size, baked->Ascent - baked->Descent)` when `ExtraSizeScale > 1` to
  keep shaped lines from overlapping. `shaping.cpp`'s `sourcePixelPerUnit`
  also multiplies by `ExtraSizeScale`.
- CMake's `ani_add_embedded_fonts()` calls `ani_select_fonts()` (the same
  `scripts/select_fonts.py` scanner used for direct checks), then
  `scripts/embed_fonts.py` emits `fonts_<target>.cpp` (registry) and
  `fonts_<target>.S` (`.incbin` blobs, one per unique file, `.p2align 4`).
  `FontList.txt` and the globbed font files are `DEPENDS` of that custom
  command, so registry/font edits trigger re-embedding. `scripts/font_map.py`
  loads `FontList.txt`, resolves manifest paths (absolute/relative/`font`
  alias/basename), falls back to `ALIASES` and `assets/fonts/`, and supplies
  the TTC face. Unresolvable names emit a warning and are skipped. The `.S`
  file is always nonempty (`/* generated font blobs */`) so the assembler
  succeeds with zero fonts. The cap is `ANI_FONT_MAX_BYTES` (default 33554432);
  oversized/unknown fonts are skipped with a warning and runtime lookup can
  still find them. The scanner only sees literal `get("...")` calls in the
  target/include graph, so dynamic names are not embedded.
- `scripts/select_fonts.py` strips C/C++ comments while preserving string
  literals, matches `(ani::)?font::get("literal")`, follows local `#include`s
  under `include/`, `workspace/`, `examples/`, `src/` (skipping `core/`,
  `libs/`, `build/`, `assets/`), and deduplicates names preserving order. The
  `font` feature token is selected by including `ani/font.h` (directly or
  through `ani/ani.h`), see `scripts/features.py`.
- Font tools: `scripts/font_list.sh` provides POSIX read/write/lookup helpers
  and the built-in name/file guards; `make font-add` (`add_font.sh`),
  `make font-rename OLD NEW` (`rename_font.sh`) and `make font-remove NAME`
  (`remove_font.sh`) validate extension/header/names, refuse built-ins, update
  `FontList.txt`, and avoid deleting files still referenced by another entry.
  `Makefile` uses `FONT_TARGETS`/`FONT_ARGS` and `.PHONY` argument goals so
  font paths/names are not treated as build targets. No Python is used by these
  three tools.
- `assets/fonts/` contains the six Noto fonts and `OFL.txt` (SIL OFL 1.1).
  `ANI_FONT_MAX_BYTES` is a CMake cache variable; AIDE never embeds fonts
  (`font.cpp`/`shaping.cpp` compiled with `-DANI_FEATURE_FONT`,
  `-DANI_PROJECT_ROOT_PATH=\"$(PROJECT_ROOT)\"`, `ANI_HAS_EMBEDDED_FONTS`
  undefined) and reads project-root `FontList.txt`/`assets/fonts/` plus the
  runtime search paths above. HarfBuzz (15.2.0, Old MIT) and bidi (MIT) are
  vendored as `libs/harfbuzz` and `libs/bidi` `source-static` libraries and
  selected only by the `font` feature; see `docs.md` section 5.15.

## 11. Change recipes

### 11.1 Edit or add a workspace UI

- Edit `workspace/main.cpp` or `workspace/tmp.cpp`, or run
  `make add-file` (Workspace) / create `workspace/<name>.cpp` with the MIT
  header, `ui_main()` and an Exit button.
- Keep state in globals/statics; do not call `ImGui::Render()` or
  `ImGui::EndFrame()` inside `ui_main()`.
- Build: `make main` (main+tmp+extras) or `make build TARGET=android-native-imgui-<name>`
  or `make ITEM=n` or `make`.
- New workspace files are discovered automatically by CMake and all three
  scripts (`menu.sh`, `push_run.sh`, `check.sh` uses globs where needed); no
  manual list edit is required. If you add a workspace file and want it in
  AIDE too, note workspace AIDE wrapper only builds `main.cpp` via
  `ANI_PROJECT_DIR`.

### 11.2 Add an AIDE project (`make add-file` → AIDE)

```sh
make add-file KIND=aide NAME=demo
make aide
# select the printed "AIDE · demo" entry, or:
AIDE/build.sh arm64-v8a aide:demo
```

Anatomy of `AIDE/jni/demo/`:

```text
demo.cpp            MIT header, ui_main(), Exit button, "Edit AIDE/jni/demo/demo.cpp"
Android.mk          canonical module with PROJECT_ROOT ../../.. and $(ANI_PROJECT_DIR)/demo.cpp
Application.mk      copy of AIDE/jni/Application.mk
```

Rules when changing the generator (`scripts/add_file.sh`):

- Keep the MIT header + Exit button.
- Update `PROJECT_ROOT` and `ANI_UI_SOURCE ?= main.cpp` via replacements from
  canonical `AIDE/jni/Android.mk`; remove the `ifndef ANI_PROJECT_DIR` guard
  and write plain `ANI_PROJECT_DIR := .` (source line stays
  `$(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE)`).
- Copy `AIDE/jni/Application.mk` verbatim so ABI/platform/STL/flags stay in
  sync.
- Preserve name validation and no-overwrite behavior.
- Update `README.md`, `docs.md`, `AIDE/README.md`, this note and `Makefile`
  help if behavior changes.

### 11.3 Add or edit an example / sync AIDE examples

1. Add/edit `examples/NN_name.cpp` with MIT header, `ui_main()`, Exit button.
   Do not define `main()`; `src/entry.cpp` provides it.
2. Run `./scripts/sync_aide_examples.sh` to regenerate
   `AIDE/jni/example/<name>/jni/{main.cpp,Android.mk,Application.mk}`.
   Generated example projects are copies; the source of truth is
   `examples/*.cpp` plus the canonical AIDE module files.
3. Build `make all` (or targeted) and `make aide ITEM=0`.
4. Add a screenshot in `docs/screenshots/` and mention the example in
   `README.md` / `docs.md` when user-facing.

`sync_aide_examples.sh` starts by deleting and recreating
`AIDE/jni/example/`; do not keep uncommitted hand edits there.

### 11.4 Add an engine source or built-in

1. Declare public functions in the matching lightweight header under
   `include/ani/` (`ui.h`, `keyboard.h`, `log.h`, `config.h`, `http.h`,
   `memory.h`, `terminal.h`, `images.h`, `video.h`, `audio.h`, `font.h`) or an
   opt-in UI header under `include/ani/ui/` (`notify.h`, `toggle.h`, `wheel.h`,
   `knob.h`, `spinner.h`, `search.h`, `filebrowser.h`, `datepicker.h`,
   `datepicker_emarti.h`, `datetime.h`; `libs.h` aggregates them)
   and, if adding a new feature header, include it from the umbrella
   `include/ani/ani.h`. Implement in
   `src/ani/engine.cpp` or a new feature-gated `src/ani/myhelper.cpp`, or add a
   metadata-driven library under `libs/<name>/` (include the specific feature
   header you need plus `ani/internal.h` and the MIT header; no comments). Keep
   shared code C++17-compatible for AIDE.
2. Register the source in `CMakeLists.txt` (`ani_core_for_features` token
   condition/macros), in the canonical `AIDE/jni/Android.mk`
   `LOCAL_SRC_FILES`/`LOCAL_CPPFLAGS` filters, and, for a new built-in header
   token, in `scripts/features.py` `BUILTIN_HEADERS` (plus `check.sh` probe).
   Base engine sources stay in `ANI_BASE_SOURCES` / `LOCAL_SRC_FILES`.
3. Run `./scripts/sync_aide_examples.sh` so copied example modules include the
   updated `Android.mk`.
4. Add a check in `scripts/check.sh` if the file or feature token is required.
5. Build both paths: `make main`, `make all`, `make aide ITEM=0`, plus a
   minimal `ani/ui.h` workspace to confirm excluded features stay out.
6. Document signatures, arguments and return values in `docs.md` and
   `README.md`; update this note if internals change.

Engine-private helpers go in `src/ani/internal.h` inside `namespace ani`.
Preserve existing public signatures and umbrella-header compatibility; keep
`ui.h` at `imgui.h` only (no `imgui_notify.h`, `imgui_toggle.h`,
`imgui-wheels.h`, `nlohmann/json.hpp`, `KittyMemoryMgr.hpp` or
`imgui_internal.h`). Library-backed UI helpers live in `include/ani/ui/*.h` and
are linked via the library's `header=` metadata. Prefer `std::string`, `bool`,
`int` and plain structs at the public boundary.

### 11.5 Add or remove a library

1. Put sources under `libs/<name>/`, with public headers in
   `libs/<name>/include/<name>/`. For prebuilt archives, commit
   `libs/<name>/libs-android/<abi>/lib<name>.a` for all four ABIs.
2. Add `libs/<name>/<name>.txt` metadata (`compile=`, `path=`, `sources=`
   relative to `path=`, `includes=` relative to repository root, optional
   `depends=`, `artifact=` for prebuilt, and `header=` for a selectable public
   header such as `include/ani/ui/<name>.h`, which must exist).
3. Register: `cd libs && ./install.sh <name>/<name>.txt`, or scaffold with
   `make add-file KIND=lib NAME=<name>` / `make add-lib NAME=<name>` (creates
   the wrapper `include/ani/ui/<name>.h` and refreshes wiring). This validates,
   regenerates `libs/libraries.cmake` and `libs/libraries.mk`, and syncs AIDE
   examples. Never hand-edit the generated wiring or `AIDE/jni/Android.mk` for a
   library.
4. Update an existing library by editing its files and/or `.txt` metadata, then
   rerun `cd libs && ./install.sh <name>/<name>.txt` when metadata or the source
   file list changes; rebuild if only content changed. Keep `sources=` relative
   to `path=` and `includes=` relative to the repository root.
5. Verify: `make check`, `make main`, `make all`, `make aide ITEM=0`.
   `libs/examplelibs` and `examples/18_simple_library.cpp` are the working
   reference.
6. Remove with `cd libs && ./remove.sh <name>` (or `<name>/<name>.txt`).
   Removal is refused while another library lists it in `depends=`. If an
   example source includes the removed header, update or delete that example
   source.
7. If a library folder was deleted manually, regenerate with
   `python3 scripts/libraries.py generate .` and `make check`.
8. `libs/unityscan` (`depends=kittymemoryex`) is a working reference for a
   local multi-file source library with a public header under
   `libs/unityscan/include/unityscan/unityscan.h`. `libs/imgui-wheels` is the
   reference for a library selected through `header=include/ani/ui/wheel.h`,
   with wrapper helpers in `include/ani/ui/wheel.h`.

### 11.6 Change docs

- Keep the same facts consistent across `README.md`, `docs.md`,
  `AIDE/README.md`, `note.md`, `Makefile` help and script output.
- `README.md` is the visual entry point: centered header, badges, TOC, quick
  start, command tables, screenshots and support links.
- `docs.md` is the beginner guide; keep numbered sections/anchors stable because
  README links to `#5-built-in-functions`, `#7-https-and-certificates`,
  `#8-images-and-video`, `#10-create-a-new-window`,
  `#12-add-a-new-library`, `#15-troubleshooting-and-faq`.
- Run a link/anchor check after renaming headings, and `git diff --check`.

### 11.7 Change device push/run or menus

- `scripts/push_run.sh` handles both modes (`push`, `run`): target list,
  `BINARY=` resolution, auto-build, adb/device discovery, push, chmod and run.
  Keep target discovery in sync with `scripts/menu.sh`. AIDE targets are
  intentionally excluded from push/run; build them with `scripts/aide_menu.sh`
  or `AIDE/build.sh`.
- Test without hardware by creating a fake executable adb in `/tmp/opencode`
  that answers `version`, `devices -l`, `-s <serial> shell ...` (getprop,
  chmod, su) and `push`, then run with `ADB=/path/to/fakeadb` and
  `DEVICE=<serial> BINARY=<target>`.
- On real hardware verify `make push ABI=arm64-v8a BINARY=...` and `make run`.
- If adding a new AIDE project type, remember `docs.md` tables, README output
  layout, `AIDE/README.md` output layout and `.gitignore` paths.

### 11.8 Change CI or release behavior

Edit `.github/workflows/build.yaml`; keep artifact name
`android-native-imgui-all-abis` and the per-ABI `<name>-<abi>` layout. The
workflow loops over all four ABIs and runs `make all ABI="$abi" JOBS=4` for
workspaces, examples and `example-mode-menu`, plus `make aide ITEM=0
ABI="$abi" JOBS=4` for AIDE main, AIDE examples and added AIDE projects, then
stages every binary with a unique `-<abi>` name. Update section 4.6 and
README/docs if NDK version, targets or artifact names change.

### 11.9 Add or change a font

- For a user font, run `make font-add path/font.ttf [NAME=name] [FORCE=1]`;
  it copies to `assets/fonts/` and appends `name = assets/fonts/name.ext` to
  `FontList.txt`. `make font-rename OLD NEW` and `make font-remove NAME` keep
  the file and registry in sync. For a new built-in alias, add its
  `FontList.txt` entry plus alias/file/face to both `scripts/font_map.py`
  (`ALIASES`) and `src/ani/font.cpp` (`kAliases`), and add the file under
  `assets/fonts/` with its license. Update `scripts/check.sh` checks and docs.
- CMake auto-discovers `assets/fonts/*.{ttf,otf,ttc}` via glob and per-target
  `ani_select_fonts()`/`ani_add_embedded_fonts()`; `FontList.txt` and font
  files are embed dependencies, so no CMakeLists edit is needed for a new
  asset. AIDE does not embed fonts; it reads `FontList.txt` and
  `assets/fonts/` from the project root compiled in via `ANI_PROJECT_ROOT_PATH`
  (or `/data/local/tmp` fallbacks / absolute paths). Re-run
  `./scripts/sync_aide_examples.sh` after example or `Android.mk` changes.
- Verify registry and tools: `make font-add <tmp.ttf> [NAME=test]` prints the
  new registry entry and copies the file; `font-rename` moves the file and
  updates `FontList.txt`; `font-remove` removes the entry and unused file;
  duplicate/reserved/bad-header/built-in attempts fail non-zero; `make check`
  validates every `FontList.txt` entry resolves to an existing file.
- Verify selective embedding: `./scripts/select_fonts.py . examples/22_font_languages.cpp src/entry.cpp`
  should list only the literal aliases, `python3 scripts/embed_fonts.py ...`
  should warn for unknown/oversized names, and
  `make build TARGET=example_22_font_languages ABI=arm64-v8a` /
  `AIDE/build.sh arm64-v8a example:22_font_languages` should build. Test both
  embedded and runtime lookups on the device, including project-root
  `FontList.txt` resolution and Arabic/Urdu line height in example 22.

## 12. Device test checklist

1. Build and push a target: `make run ABI=arm64-v8a`, or manually:
   `adb push build/arm64-v8a/android-native-imgui /data/local/tmp/`,
   `chmod 755`, run as root.
2. Surface appears on top of the current app.
3. Touch a button; the app under the menu must not receive that gesture with
   touchThrough off.
4. Toggle touchThrough on; both menu and app react.
5. Drag starting outside the menu; the app must receive the full gesture.
6. Tap an InputText; the on-screen keyboard appears and typing works,
   including shift, `?123`, cursor arrows, Enter, backspace and backspace hold
   repeat.
7. Save/load config; check plain JSON, custom-path/password `ANI2` save and
   `loadConfig(password, path)`, wrong-password/missing-password failure, and
   legacy `<binary dir>/config/config.json` `ANI1` behavior.
8. Toggle blockSS; the surface must be recreated and screenshots blocked.
9. Plain HTTP GET to a local server and HTTPS GET to `https://example.com/`;
   JSON parse in `07_http_get`, all methods in `13_http_rest`.
10. `patchWithAsm` against a throwaway mapped page.
11. Rotate the device; verify touch alignment or set `ANI_TOUCH_ROTATION`.
12. Run `16_image_terminal` from an interactive shell; verify
    `LOGI`/`LOGW`/`LOGE`/`LOGD` colors, `readTerminal()` input and
    `writeTerminal()` output. In CMake, verify embedded images and the
    `WxH embedded` line; in AIDE, place `sample.png`/`sample.jpg` in the working
    directory (or use absolute paths) and verify the `WxH file` line, plus the
    `not found` and `cannot decode` fallback windows.
13. Exercise image modes in example 16: inline PNG, separate JPG with titlebar
    minimize/collapse and close buttons (close persists when `showImage()` is
    called every frame), `image::Viewer` show/show(false)/close, and
    `hideImage()`/`closeImage()`.
14. Exercise video in example 19: embedded `Lana-Del-Rey.mp4` and runtime MP4,
    inline and separate instances of the same path, Play/Pause, `-10s`/`+10s`,
    titlebar minimize/close (close persists across repeated `showVideo()`
    calls), audio toggle, surface recreation and missing-source behavior.
    Verify a large (>16 MiB) MP4 is skipped with a CMake build warning and loads
    correctly from a runtime path via `showVideoFile()`/`file:`.
15. Exercise audio in example 20 with `Lana-Del-Rey.mp3` (embedded in CMake) and
    a runtime MP3: Show audio, Play/Pause, `-10s`/`+10s` seeking, Audio ON/OFF
    (decode stops and reopens), Hide audio, Close audio, titlebar minimize/close
    persistence across repeated `showAudio()` calls, missing/non-MP3 errors, and
    position/duration updates. Check a separate/inline toggle if testing the
    class API.
16. Exercise unityscan in example 21 on a rooted device with a live Unity IL2CPP
    game: attach by process name and PID, refresh maps, find a class, scan
    objects with and without the field filter, and read/write static and
    instance `int32` fields at a known `dump.cs` offset. Find methods by argc
    and parameter types, invoke string/int32/no-arg methods (static and on the
    first object), check a raw boxed float return with `unbox`, test a
    one-float-arg call such as `Mathf.Abs(float)`, read a static float/string
    field by name, create/read a managed string and int32 array (and edit the
    managed address to read an existing string/array), resolve an icall, and
    trigger an exception failure. Check missing-process, class-not-found and
    empty/uninitialized field failures, and detach/re-attach.
17. Exercise fonts in example 22: switch all eight language aliases in a CMake
    build (verify `font: ... embedded` logcat lines and distinct glyphs;
    Arabic/Urdu must be readable and lines must not overlap on a 720px-wide
    phone), try a `FontList.txt` custom name (for example `myfont` after
    `make font-add` of a copy TTF) and an unknown runtime name
    (`nullptr`/not found), test `make font-rename`/`make font-remove`, and test
    an AIDE build with project-root `FontList.txt`/`assets/fonts/` (plus
    `/data/local/tmp/assets/fonts/` or an absolute path fallback). Confirm
    surface recreation (`blockSS()`) reloads fonts without stale pointers and
    that editing `FontList.txt` takes effect after restarting AIDE binary.
    Check the screenshots `docs/screenshots/19_video_player.png`,
    `20_audio_player.png` and `22_font_languages.png` remain current.
18. Check every menu has a working Exit button that closes the menu cleanly
    (`ani::requestExit()`) without killing another app.
19. Check the Exit button on added workspace/AIDE templates and at least one
    synced AIDE example.
20. If `make push` / `make run` changed, test target selection, auto-build of a
    deleted output, multi-device prompt, `DEVICE=` and `BINARY=` aliases.

## 13. Roadmap ideas

- Verify and fix portrait/landscape geometry against more real devices.
- Add cursor movement and selection gestures to the on-screen keyboard.
- Move HTTP requests to a worker thread with a result queue.
- Fingerprint/keystore-derived config key instead of a fixed constant.
- Multi-touch ImGui pointers.
- Split `engine.cpp` if it grows; keep surface, renderer and built-ins separate.
- Add a small integration test that links the headers and instantiates every
  public symbol for each ABI.
- Keep `docs.md`, README support links and this file current when adding
  built-ins or build targets.

## 14. Verification matrix and quick commands

### 14.1 Verification matrix

| Change type | Minimum verification |
| --- | --- |
| Docs only | `git diff --check`; check links/anchors; `make check` if commands/wiring documented |
| Workspace UI | `make main` or `make ITEM=n` |
| Example | `make all`; `./scripts/sync_aide_examples.sh`; `make aide ITEM=0` |
| Added AIDE project | `make add-file KIND=aide NAME=<tmp>`, `make aide` build it, confirm it is not listed in `make push`/`make run`, then remove test project |
| Library scaffold (`add-file KIND=lib`) | `make add-file KIND=lib NAME=<tmp>`, verify metadata/`ani/ui/<tmp>.h` and generated wiring, test include/selection, then `libs/remove.sh <tmp>` and resync |
| Built-in/engine source | `make main`, `make all`, `make aide ITEM=0`, `make check` |
| Feature selection / include graph | `python3 scripts/features.py . <source> src/entry.cpp` and `sh scripts/features.sh ...`; minimal `ani/ui.h` CMake+AIDE base-only builds; `notify.h`/`toggle.h`/`wheel.h`/`knob.h`/`spinner.h`/`search.h`/`filebrowser.h` individual selections; full `ani/ani.h` builds; `make check` |
| Fonts / `font-add` / `FontList.txt` | `make font-add <tmp.ttf> [NAME=test]`, `make font-rename`, `make font-remove` (file + registry restored), duplicate/reserved/bad-header/built-in rejections, `scripts/check.sh` FontList entry validation, literal `scripts/select_fonts.py` output, targeted CMake + AIDE example 22 builds, device embedded/runtime/FontList lookup and example 22 Arabic/Urdu readability; `make check` |
| Library metadata/wiring | `make check`, `make main`, `make all`, `make aide ITEM=0` |
| Menu/push/run scripts | syntax check `bash -n`, fake adb flow, real device `make push`/`make run` if available |
| AIDE module/Application | `./scripts/sync_aide_examples.sh`, `make aide ITEM=0` (or targeted) |
| CI workflow | four-ABI build design for every workspace, example, mode-menu and AIDE target; check `make check`, `make all ABI=<abi>` and `make aide ITEM=0 ABI=<abi>` locally when possible |

`make check` does not compile; always run at least one real build after code or
wiring changes. After adding an AIDE project or library, confirm the generated
paths do not remain in the working tree before committing (`git status --short`).

### 14.2 Quick commands

```sh
make check
make
make ITEM=0
make ITEM=2
make ITEM=17
make all
make main
make build TARGET=example_13_http_rest
make ABI=x86_64
make JOBS=2
make allcpu
make clean

make add-file
make add-file KIND=workspace NAME=demo
make add-file KIND=aide NAME=demo
make add-file KIND=lib NAME=mylib
make add-lib NAME=mylib
make font-add path/to/myfont.ttf
make font-add path/to/myfont.ttf NAME=myfont FORCE=1
make font-rename myfont myfont2
make font-remove myfont2

make aide
make aide ITEM=1
make aide ITEM=0
AIDE/build.sh arm64-v8a
AIDE/build.sh arm64-v8a aide:<name>
AIDE/build.sh arm64-v8a example:01_hello_menu

make push ABI=arm64-v8a
make run ABI=arm64-v8a
make push ABI=arm64-v8a DEVICE=<serial> BINARY=main
make run ABI=arm64-v8a DEVICE=<serial> BINARY=main
make run ABI=arm64-v8a DEVICE=<serial> BINARY=example:01_hello_menu
make run ABI=arm64-v8a DEVICE=<serial> BINARY=example:22_font_languages
make run ABI=arm64-v8a DEVICE=<serial> BINARY=example_esp_example

cd libs && ./install.sh mylib/mylib.txt
cd libs && ./remove.sh mylib
./scripts/sync_aide_examples.sh

ANI_DEBUG=1 adb shell su -c /data/local/tmp/android-native-imgui

cmake -S . -B build/arm64-v8a -DANDROID_ABI=arm64-v8a -G Ninja
cmake --build build/arm64-v8a -j"$(nproc)"

NDK="${ANDROID_NDK_HOME:-$HOME/android-sdk/ndk/28.2.13676358}"
"$NDK/ndk-build" \
    -C "$PWD" \
    NDK_PROJECT_PATH="$PWD/AIDE" \
    APP_BUILD_SCRIPT="$PWD/AIDE/jni/Android.mk" \
    NDK_APPLICATION_MK="$PWD/AIDE/jni/Application.mk" \
    NDK_OUT="$PWD/build/aide/arm64-v8a/obj" \
    NDK_LIBS_OUT="$PWD/build/aide/arm64-v8a/libs"
```

## 15. Style rules and license

- Project-authored source/build/script files carry only the MIT license header,
  no other comments:

```cpp
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */
```

- Shell scripts use the same header with `#` comments and `set -euo pipefail`
  where appropriate. Markdown docs may contain guidance and examples.
- C++20 in CMake project code, but shared engine/library/workspace code must stay
  C++17-compatible for AIDE/ndk-build; Keystone is linked as a prebuilt archive.
- Never hard-code `/data/local/tmp`; resolve paths from the executable.
- Keep workspace and example files auto-discoverable; globs and CMake
  `CONFIGURE_DEPENDS` handle new files.
- AIDE build files must be updated when a new engine source or library is added,
  then synced to the example projects.
- Keep root `FontList.txt`, `scripts/font_map.py` aliases and
  `src/ani/font.cpp` (`kAliases`) in sync with `assets/fonts/`; fonts are
  third-party Noto files under SIL OFL 1.1 with `assets/fonts/OFL.txt` and are
  not reformatted. Keep `ANI_PROJECT_ROOT_PATH` in both build systems so AIDE
  finds project-root `FontList.txt`/`assets/fonts/` at runtime.
- Third-party code keeps its own license and is not reformatted.
- Never commit tokens, credentials, local configs, `build/`, `dist/`, `libs/`
  or `obj/` outputs.

MIT. Copyright (c) 2026 Mahadi Bin Iqbal,
[islammdmahadi943@gmail.com](mailto:islammdmahadi943@gmail.com).
