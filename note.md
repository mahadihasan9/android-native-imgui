# Project note: android-native-imgui

This file is the hand-off document for the next developer or AI agent. It
describes what exists, how it fits together, what is verified, what is not, and
where to continue.

## 1. Goal

`android-native-imgui` is a standalone rooted-Android executable. You write one
function, `void ui_main()`, in `workspace/main.cpp`. Everything needed to show
and drive an ImGui menu is linked into the executable:

- Dear ImGui (base, not a library) with an OpenGL ES 3 backend
- Surface creation on top of SurfaceFlinger through `ANativeWindowCreator`
- evdev touch/keyboard input, with `/dev/uinput` passthrough
- on-screen keyboard for text fields (no IME available to a bare executable)
- encrypted or plain JSON config next to the binary
- HTTP/HTTPS client with a cpr-like API (mbedTLS TLS 1.2)
- toast notifications, animated toggles
- KittyMemoryEx with Keystone assembler (`patchWithAsm`)
- AIDE / ndk-build files

The binary is PIE with static C++ and static third-party code. It cannot be
fully static because Android graphics is reached through `dlopen`/system
libraries.

## 2. Current status

Done and verified on Linux with NDK 28.2.13676358, CMake 3.28.3, Ninja 1.11.1:

- `make` opens the interactive build menu; 0 builds everything, 1..N builds one
  item
- `make add-file` creates a new `workspace/<name>.cpp` (CMake) or
  `AIDE/jni/<name>.cpp` (ndk-build) template with an Exit button; new workspace
  files appear in `make`, and new AIDE files appear in the `make aide` list
- all workspaces, examples, synced AIDE examples and the default AIDE UI have an
  Exit button calling `ani::requestExit()`
- `make all` builds both workspaces and all 18 examples
- `make main` builds `android-native-imgui` and `android-native-imgui-tmp`
- `make push` / `make run` first show a file menu like `make` (workspace,
  examples, added files and AIDE targets), build the selected target if it is
  not built yet, then select an adb device, push to `/data/local/tmp/` and
  chmod 755; `make run` launches with `su -c`
- `make check` reports ready and prints the auto-detected NDK path
- Prebuilt Keystone archives for all four ABIs and public headers live in
  `libs/keystone`; both CMake and AIDE link them directly with no Keystone
  source compile
- `libs/install.sh <lib>/<lib>.txt` and `libs/remove.sh <lib>` update
  `libs/libraries.cmake` and `libs/libraries.mk` automatically for main,
  workspace, CMake examples and AIDE examples
- all four ABIs build: arm64-v8a, armeabi-v7a, x86, x86_64
- `make aide` opens the AIDE/ndk-build menu list (AIDE main, added AIDE files,
  all AIDE examples); selected builds land under `build/aide/<abi>/`
- `.github/workflows/build.yaml` builds all four ABIs and uploads artifacts
- `readelf -d` shows only Android system libraries as runtime dependencies
- `docs.md` is the beginner guide; README links every support section

Tested on a real device (Android 11 / API 31, arm64-v8a, 720x1612, rooted):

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
- HTTPS GET/POST/PUT/PATCH/DELETE to `https://httpbin.org/anything`
  (certificate verification, SNI, redirects)
- font loading with the dynamic ImGui texture API; no `ImFontAtlas::Build()`
  errors

Not verified:

- Orientation behaviour on landscape-first devices is still unverified (see
  10.6).
- Android 17 hardware is not available here; the Android 16 QPR and Android 17
  `libgui` symbol paths are implemented against AOSP `android16-qpr*` and
  `android17-release` and covered by host tests for the version helpers.
- AIDE builds do not run the CMake embed steps, so embedded images and the
  bundled CA fall back at runtime there.

## 3. Repository layout

```
android-native-imgui/
  CMakeLists.txt              root build, NDK detection, libraries, targets
  Makefile                    menu / all / main / allcpu / aide / add-file / push / run / check / clean
  README.md                   user-facing overview and support links
  docs.md                     beginner guide: ImGui, built-ins, examples, FAQ
  docs/                       preview screenshots for README
  note.md                     this file
  LICENSE                     MIT
  .gitignore

  assets/
    images/                   PNG/JPG samples embedded at build time
    certs/ca-bundle.pem       Mozilla CA roots embedded into the binary
  cmake/
    embed_images.cmake        assets/images -> generated/embedded_images.cpp
    embed_certs.cmake         assets/certs -> generated/embedded_certs.cpp
  include/ani/
    ani.h                     umbrella public header
    net.h                     HTTP/HTTPS client API
    keyboard.h                keyboard API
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
      images.cpp              embedded PNG/JPG decoding and GL textures
      log.cpp                 LOGI/LOGW/LOGE/LOGD terminal and logcat output

  workspace/
    main.cpp                  toggle + notify design; defines ui_main()
    tmp.cpp                   scratch pure ImGui design; defines ui_main()
    jni/Android.mk            wrapper that includes AIDE/jni/Android.mk
    jni/Application.mk        wrapper that includes AIDE/jni/Application.mk

  AIDE/
    README.md                 AIDE / ndk-build notes
    build.sh                  command-line ndk-build wrapper
    jni/Android.mk            canonical BUILD_EXECUTABLE definition
    jni/Application.mk        ABI, platform, STL, flags
    jni/main.cpp              default AIDE executable UI
    jni/example/<name>/jni/   one standalone AIDE project per example

  examples/
    01_hello_menu.cpp ... 18_simple_library.cpp
    CMakeLists.txt            one executable per examples/*.cpp

  docs/
    preview-main.png          README screenshots
    screenshots/              one screenshot per example

  third_party/
    imgui/                    Dear ImGui + imgui.txt metadata
    native_surface/           ANativeWindowCreator.h (vendored, patched)
    stb/                      stb_image.h

  libs/
    libraries.cmake           generated CMake wiring for metadata libraries
    libraries.mk              generated AIDE wiring for metadata libraries
    install.sh                register a library, regenerate wiring, sync AIDE
    remove.sh                 remove a library, regenerate wiring, sync AIDE
    kittymemoryex/            KittyMemoryEx source + metadata (depends=keystone)
    keystone/                 prebuilt libkeystone.a per ABI + public headers
    imgui-notify/             flattened notify headers + metadata
    imgui-toggle/             toggle source + metadata
    nlohmann/                 nlohmann/json.hpp + metadata
    mbedtls/                  mbedTLS 2.28.10 source + metadata
    http/                     metadata pointing at src/ani/net.cpp
    simplemath/               demo library for example 18

  scripts/
    find_ndk.sh               prints the auto-detected NDK path
    menu.sh                   interactive 0..N CMake build menu
    aide_menu.sh              interactive AIDE/ndk-build menu list
    add_file.sh               creates a workspace or AIDE source template
    push_run.sh               device/binary selection, push, chmod and run
    libraries.py              metadata parser/validator and wiring generator
    sync_aide_examples.sh     copies canonical module into AIDE example projects
    check.sh                  environment, NDK, metadata, compile-rule report

  .github/workflows/
    build.yaml                CI: all four ABIs, artifacts, tag releases
```

`cmake/` contains the two embed scripts; it is no longer empty.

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
`ANDROID_NDK_ROOT`, and prints it from `make ndk`, `make check` and the menu.
Override with `make NDK=/path/to/ndk`. `CMakeLists.txt` has the same fallback
list plus `-DANI_NDK=...`, and assigns `CMAKE_TOOLCHAIN_FILE` before `project()`,
which is the portable way to start an Android cross build without a wrapper
toolchain file.

`ANDROID_PLATFORM=android-21`, `ANDROID_STL=c++_static`.

### 4.2 Interactive menu

`make` with no target runs `scripts/menu.sh`, which globs `workspace/*.cpp` and
`examples/*.cpp`, prints a numbered list, and reads 0..N:

- 0 builds every workspace and every example through `make all`
- 1 builds only `workspace/main.cpp`
- 2 builds only `workspace/tmp.cpp`
- 3..N build one example each through `make build TARGET=...`

`make ITEM=n` does the same without prompting. When stdin is not a terminal,
the menu selects 0. Adding a workspace or example file automatically adds a menu
entry and a CMake target; no list needs editing.

### 4.3 Output layout

Every ABI has its own build directory. The executables are written directly
into that directory:

```
build/<abi>/android-native-imgui
build/<abi>/android-native-imgui-<workspace>
build/<abi>/examples/example_<name>
build/<abi>/examples-build/          CMake files for the examples subproject
build/aide/<abi>/libs/<abi>/android-native-imgui
build/aide/<abi>/obj/
```

`CMakeLists.txt` globs `workspace/*.cpp` and creates one executable per file.
`workspace/main.cpp` maps to `android-native-imgui`; every other workspace maps
to `android-native-imgui-<name>`. All workspace targets belong to the
`ani_workspaces` custom target.

`examples/CMakeLists.txt` globs `examples/*.cpp` and creates one executable per
file, so `make all` lands the binaries in `build/<abi>/examples/`. The
`examples-build/` directory only holds CMake internals; it is a separate
sub-build so example targets never overwrite the workspace binaries.

`make aide` puts every ndk-build artifact under `build/aide/<abi>/`; no source
folder receives `libs/` or `obj/` output.

`Makefile` targets:

- `make` -> interactive menu
- `make all` -> both workspaces and all 18 examples
- `make main` -> both workspace binaries
- `make allcpu` -> both workspace binaries for arm64-v8a, armeabi-v7a, x86,
  x86_64
- `make build TARGET=...` -> one CMake target
- `make ITEM=n` -> menu selection without prompting
- `make ABI=x86_64`
- `make examples` -> alias for `make all`
- `make aide` -> ndk-build executable under `build/aide/<abi>`
- `make ndk` -> detected NDK path
- `make check`, `make clean`, `make help`
- `CMAKE_FLAGS=...` is forwarded; `JOBS=n` overrides parallelism

### 4.4 Keystone: prebuilt archive only

Keystone is not compiled from source. The repository tracks public headers in
`libs/keystone/include/keystone/` and prebuilt archives for every ABI in
`libs/keystone/libs-android/<abi>/libkeystone.a`. A clean build links the
archive for the selected ABI directly and takes about a minute with low RAM
usage.

CMake imports `libs/keystone/libs-android/${ANDROID_ABI}/libkeystone.a` as an
`IMPORTED` static target through the generated `libs/libraries.cmake`; AIDE's
generated `libs/libraries.mk` adds the same archive path for
`$(TARGET_ARCH_ABI)` to `LOCAL_LDLIBS`. Both paths require the archive to
exist; configure fails with `Missing prebuilt library` if the ABI archive is
missing. There is no `KEYSTONE_FROM_SOURCE` option, no `ExternalProject` build,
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

### 4.6 GitHub Actions

`.github/workflows/build.yaml` runs on pushes to `main`, on pull requests,
on `v*` tags and on manual dispatch. It:

1. checks out the repository,
2. installs NDK r28c with `nttld/setup-ndk@v1` and exports
   `ANDROID_NDK_HOME`/`ANDROID_NDK_ROOT` from the action's `ndk-path` output,
3. runs `make check` and `make allcpu JOBS=4`,
4. copies the four binaries to `dist/android-native-imgui-<abi>` and uploads
   them as the `android-native-imgui-all-abis` artifact,
5. on a tag, attaches the same files to the GitHub release.

The workflow uses the committed prebuilt Keystone archives, so it does not
compile LLVM and finishes quickly. To use a different NDK, edit `ndk-version` in
the workflow (`r27d`, `r28c`, ...). Keep the local `note.md`/README version in
sync.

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
   Do not call `ImFontAtlas::Build()` yourself; calling it before the backend
   flag is set logs `[imgui-error] Called ImFontAtlas::Build() before
   ImGuiBackendFlags_RendererHasTextures got set!`.
6. `initInput()` starts the evdev thread.
7. Loop until `g_running` is false:
   - recreate surface if `g_force_recreate`
   - `drainInput()` to feed ImGui
   - `ImGui_ImplOpenGL3_NewFrame()` / `ImGui::NewFrame()`
   - `ui_main()` (the user function)
   - `virtualKeyboard()`
   - `ImGui::RenderNotifications()`
   - `ImGui::Render()` / clear / `ImGui_ImplOpenGL3_RenderDrawData()` /
     `eglSwapBuffers()`
   - `updateHitRects()` (menu rectangles used by touch classification)
   - `ANativeWindowCreator::ProcessMirrorDisplay()`
   - sleep to cap roughly 60 FPS
8. Shutdown input, ImGui backend, context, EGL, surface; `Cleanup()`.

`blockSS(bool)` sets an atomic and requests a surface recreate. Recreation
destroys and rebuilds ImGui state, so window positions and active input do not
survive the toggle.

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
not suddenly leak the gesture to the app.

`drainInput()` defers a mouse-up by one frame when the down and up land in the
same queue batch. Without this, fast taps are lost because ImGui sees
down+up in one `NewFrame` and never reports `MouseClicked`.

`updateHitRects()` collects active windows that accept mouse input and stores
their padded rectangles under a mutex. Menu hit testing runs on the input
thread, so access is guarded.

### 6.3 Physical keyboard

Linux key codes map to `ImGuiKey` values, plus a shifted character for
`AddInputCharacter`. Shift state is tracked per device. Function keys and
international layouts are not mapped.

### 6.4 On-screen keyboard

`src/ani/keyboard.cpp`:

- Visible while `io.WantTextInput`.
- Four rows: letters or symbols, shift/layout, arrows, space, backspace, enter.
- The backspace key is labelled with `ICON_FA_BACKSPACE` and queues
  `ImGuiKey_Backspace`.
- Layout is rebuilt every frame from a 3x10 table, scaled from
  `min(display width, height) / 1080`.
- Drawn into the foreground draw list, so it covers menus.
- `keyboardTap(x, y)` stores a pending press. `virtualKeyboard()` resolves it to
  a key and applies an action.
- Characters go through `ImGuiIO::AddInputCharactersUTF8`; special keys are
  queued as key events. Input reaches the active `InputText` on the next frame.
- `isPointOnKeyboard()` is used by the input thread to capture the gesture. The
  keyboard rectangle is mutex-protected.

Known limitations: no long-press repeat, no cursor-drag selection, only ASCII
plus the symbol table, no IME composition, no clipboard.

## 7. Public API

Everything is available from `#include "ani/ani.h"`.

```cpp
void ui_main();                       // implemented by the user
void blockSS(bool enable);
void setTouchThrough(bool enable);
void debug(bool enable);
void saveConfig(const nlohmann::json &data, bool encrypted = false);
nlohmann::json loadConfig();
std::string configPath();

std::string readTerminal();
bool readTerminal(std::string &line);
void writeTerminal(const std::string &text);
void writeTerminal(const char *text);
void showImage(const char *path, float height = 0.0f, float width = 0.0f);

namespace ani {
  void run();
  void requestExit();
  bool touchThrough();
  int screenWidth();
  int screenHeight();
}

void notify(const char *message, int type = 0, int duration_ms = 3000);
// type: 0 success, 1 warning, 2 error, default info (3)
```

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

`MemoryPatch` itself is a global class from KittyMemoryEx, not namespaced.

Terminal: `readTerminal()` uses `poll()` on stdin and only returns a complete
line, so the render loop never blocks. `writeTerminal()` writes to stdout and
flushes. Neither function changes terminal modes. `16_image_terminal.cpp`
demonstrates both.

Images: `assets/images/*.png|jpg|jpeg` are converted by
`cmake/embed_images.cmake` into `generated/embedded_images.cpp`, which is linked
into `ani_core`. `showImage()` looks up the generated registry by full path,
suffix or file name, decodes the bytes with stb_image, uploads one GL texture per
image and caches it. No file is opened after the build. `resetImages()` releases
the textures when the surface is re-created. AIDE builds do not run the embed
step and therefore show the fallback "not embedded" message.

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
    int status; Headers headers; std::string body; std::string error;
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
`cmake/embed_certs.cmake`. Redirects are followed up to five hops. The response
cap is 16 MiB. See `10.8 HTTP` for the remaining limits.

## 8. Config

Path is derived at runtime: `executableDir()/config/config.json`.
`executableDir()` uses `readlink("/proc/self/exe")` on Android/Linux,
`_NSGetExecutablePath` on macOS, `GetModuleFileNameA` on Windows. Never
hard-code `/data/local/tmp`.

Encrypted format:

```
ANI1 + base64(nonce[12] || tag[16] || ciphertext)
ciphertext = ChaCha20(static_key, nonce, plaintext)
tag        = SHA-256(static_key || nonce || ciphertext)[0..15]
```

`loadConfig()` auto-detects `ANI1`. The key is a fixed project constant, so this
is obfuscation, not secret storage. Writes go to `config.json.tmp` and are
renamed, so a crash does not truncate the previous config.

## 9. Libraries and metadata

Every library under `libs/` has a `.txt` metadata file. Fields:

```
name=...            display name
path=...            directory relative to the root
compile=...         source-glob | source-static | header-only | built-in | prebuilt-archive
includes=...        comma-separated include roots
sources=...         files or globs relative to path (source rules)
artifact=...        archive path relative to path, <abi> replaced (prebuilt-archive)
depends=...         comma-separated libraries that must exist and cannot be removed
kind/header/notes   documentation only
```

There is no auto-update and metadata has no Git fields. `scripts/update.sh`,
`make update` and the `update=`, `repo=`, `branch=`, `commit=` and `files=`
keys were removed because libraries are maintained locally in this repository.
Unknown metadata keys are rejected.

`scripts/libraries.py` parses and validates metadata and generates:

- `libs/libraries.cmake`: includes, source globs, separate static targets
  (`source-static`), imported prebuilt archive targets (`prebuilt-archive`) and
  link variables consumed by `CMakeLists.txt`.
- `libs/libraries.mk`: `LOCAL_SRC_FILES`, `LOCAL_C_INCLUDES` and `LOCAL_LDLIBS`
  entries included by the canonical `AIDE/jni/Android.mk`.

`CMakeLists.txt` includes `libs/libraries.cmake`; its variables feed `ani_core`,
which propagates to both workspaces and all examples. `AIDE/jni/Android.mk`
includes `libs/libraries.mk`; the canonical module is used by the main AIDE
project, `workspace/jni/Android.mk`, and copied into every AIDE example project
by `scripts/sync_aide_examples.sh`.

Library workflow:

```sh
cd libs
./install.sh mylib/mylib.txt   # validate library metadata, regenerate wiring, sync AIDE
./remove.sh mylib              # also accepts mylib/mylib.txt; refuses if depended on
```

`install.sh` and `remove.sh` call `scripts/libraries.py` and then
`scripts/sync_aide_examples.sh`. No manual edits to `CMakeLists.txt` or
`AIDE/jni/Android.mk` are needed. `make check` validates metadata, paths,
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

Root project: C++20 (KittyMemoryEx, `ANativeWindowCreator.h` uses
Config file operations use POSIX/Windows APIs without `<filesystem>` for AIDE compatibility.
C++20-only `__VA_OPT__` removed from the native surface logging macros; they now
use C++17-compatible variadic macros. AIDE/ndk-build still compiles shared
sources with `-std=c++17`; keep new shared code compatible with both. Keystone
is linked as a prebuilt archive, so its old LLVM sources are no longer compiled
into this project.

### 10.3 Format-security

The NDK treats non-literal format strings as errors. The notify header uses
them. The flags are already set in CMake and Android.mk.

### 10.4 Font ownership

`MergeIconsWithLatestFont(size, false)` must receive `false`, because the
Font Awesome data is a static array and must not be freed by ImGui.

### 10.5 notify layout

`libs/imgui-notify` is intentionally flattened from the upstream
`example/src/` directory. The CMake include path is `libs/imgui-notify`, not
`libs/imgui-notify/example/src`. If you replace it with an upstream clone that
keeps `example/src/`, update `includes=` in `imgui_notify.txt` and re-run
`libs/install.sh imgui-notify/imgui_notify.txt`.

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

Changing it recreates the surface. ImGui is destroyed and re-created; any
transient state (window position, active text field) is lost. This is expected.

### 10.8 HTTP and HTTPS

HTTP and HTTPS share one code path. HTTPS uses mbedTLS 2.28.10 (TLS 1.2 only)
with `MBEDTLS_SSL_VERIFY_REQUIRED`, SNI and host-name verification. The client
loads `/system/etc/security/cacerts`, `/etc/security/cacerts` and
`/data/misc/keychain/cacerts-added` when readable, then adds the embedded
Mozilla bundle from `assets/certs/ca-bundle.pem`. A verification failure sets
`error` and returns no body.

Requests run on the render thread and block the UI. There is no cookie jar,
proxy, HTTP/2 or streaming. Redirects are followed up to five hops, chunked and
`Content-Length` bodies are decoded, and the response cap is 16 MiB. A slow
server can block a frame for up to the timeout (10 seconds by default); move
long requests to a worker thread when that matters.

Keep the in-house client: do not add libcurl/cpr. TLS is provided only by the
vendored mbedTLS tree, so both CMake and AIDE builds stay self-contained.

### 10.9 Multi-touch

Only the first finger drives the ImGui mouse. Additional fingers are parsed into
slots but do not produce independent ImGui pointers. This is enough for menus,
not for pinch gestures.

### 10.10 AIDE

`AIDE/jni/Android.mk` is the canonical `BUILD_EXECUTABLE` module;
`AIDE/jni/Application.mk` sets the ABI, platform, STL and flags.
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

Each example has its own AIDE project under `AIDE/jni/example/<name>/jni/`.
Open the folder that contains `jni/` in AIDE, build, then run
`libs/arm64-v8a/android-native-imgui` as root. `scripts/sync_aide_examples.sh`
regenerates all projects after the canonical module or an example changes;
`libs/install.sh` and `libs/remove.sh` call it automatically after updating
library wiring. The AIDE module compiles the same `native_surface` sources, so
Android 16 QPR/17 runtime `libgui` probing works there too. See
`AIDE/README.md` for in-app steps, Git pull and troubleshooting.

`make aide` (or `AIDE/build.sh <abi>`) runs ndk-build with all output under
`build/aide/<abi>/`. The generated `libs/libraries.mk` links
`libs/keystone/libs-android/<abi>/libkeystone.a` for the target ABI, so assembly
patches work in AIDE without extra setup.

### 10.11 ImGui 1.93 dynamic fonts

This tree uses Dear ImGui 1.93, which builds font textures on demand. The
OpenGL3 backend sets `ImGuiBackendFlags_RendererHasTextures` during
`ImGui_ImplOpenGL3_Init()`. `initFonts()` must run after that call, and it must
not call `ImFontAtlas::Build()`. Calling `Build()` early logs:

```
[imgui-error] In window 'NULL': Called ImFontAtlas::Build() before
ImGuiBackendFlags_RendererHasTextures got set!
```

`MergeIconsWithLatestFont(font_size, false)` stays after the main font is added.
Keep `FontDataOwnedByAtlas = false` because the icon data is static.

### 10.12 Title bar button size and touch padding

The title bar collapse/close buttons are drawn larger than the title text so
they are easy to tap. The vendored ImGui code is patched in two places:

- `CloseButton()` and `CollapseButton()` take an optional `size` argument
  (default `g.FontSize`).
- `RenderWindowTitleBarContents()` uses `TITLE_BAR_BUTTON_SCALE` (1.35) for the
  button size and arrow scale, while the title text keeps the normal font size.
  `TitleBarHeight` uses the same constant.

`TITLE_BAR_BUTTON_SCALE` is defined once in `third_party/imgui/imgui.cpp` and is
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
`third_party/native_surface/AndroidVersionSupport.h`).

Android 17 also changed
`SurfaceComposerClient::createSurface(..., const LayerMetadata&, ...)` from the
Android 14–16 by-value `LayerMetadata` parameter, which changes the mangled
symbol (`RKNS_3gui13LayerMetadataE` vs `NS_3gui13LayerMetadataE`). The loader
probes the Android 17 symbol first and falls back to the Android 14–16 one.
Other libgui symbols used by the project (`LayerMetadata`, `Transaction`,
`SurfaceControl`, display tokens) kept their Android 14+ signatures. Android 17
also moved `RefBase.cpp`/`String8.cpp` into `libutils/binder`, but
`libutils.so` still exports the same symbols via its whole-static-lib link.

## 11. How to continue

### Add a menu

Edit `workspace/main.cpp`, keep the single `ui_main()`. Use any symbol from
`ani/ani.h`. To start an experiment without touching `main.cpp`, copy it to
`workspace/tmp.cpp` or add any new `workspace/<name>.cpp`; CMake and the menu
glob the folder, create `android-native-imgui-<name>`, and add a menu entry. No
Makefile or CMakeLists edit is needed. Add shared modules under `src/ani/` and
list them in `ANI_SOURCES` and `AIDE/jni/Android.mk`.

### Add or remove a library

1. Put sources under `libs/<name>/`, with public headers in
   `libs/<name>/include/<name>/`.
2. Add `libs/<name>/<name>.txt` with the metadata keys above (`sources=`
   relative to `path=`, `includes=` relative to the repository root).
3. Register it: `cd libs && ./install.sh <name>/<name>.txt`. This regenerates
   `libs/libraries.cmake` and `libs/libraries.mk` and re-syncs the AIDE example
   projects. Do not edit `CMakeLists.txt` or `AIDE/jni/Android.mk` by hand.
4. Verify `make main`, `make all`, `make aide` and `make check`.
   `libs/simplemath` and `examples/18_simple_library.cpp` are the working
   reference.
5. Remove with `cd libs && ./remove.sh <name>` (or `<name>/<name>.txt`).
   Removal is refused while another library lists it in `depends=`. If an
   example source includes the removed header, update or delete that example.

### Add a built-in

Declare it in `include/ani/ani.h` and implement it in `src/ani/engine.cpp` (or a
new file). Keep the no-comments policy: only the license header is allowed in
source files.

### Add an example

Drop `examples/NN_name.cpp` implementing `ui_main()`. `make examples` picks it
up with a glob. Do not add a `main()`; `src/entry.cpp` provides it.

## 12. Device test checklist

1. `adb push build/arm64-v8a/android-native-imgui /data/local/tmp/`
2. `chmod 755`, run as root.
3. Surface appears on top of the current app.
4. Touch a button; the app under the menu must not receive that gesture with
   touchThrough off.
5. Toggle touchThrough on; both menu and app react.
6. Drag starting outside the menu; the app must receive the full gesture.
7. Tap an InputText; the on-screen keyboard appears and typing works.
8. Save/load config; check `<binary dir>/config/config.json`, including the
   `ANI1` prefix when encrypted.
9. Toggle blockSS; the surface must be recreated and screenshots blocked.
10. Plain HTTP GET to a local server and HTTPS GET to `https://example.com/`;
    JSON parse in `07_http_get`, all methods in `13_http_rest`.
11. `patchWithAsm` against a throwaway mapped page.
12. Rotate the device; verify touch alignment or set `ANI_TOUCH_ROTATION`.
13. Run `16_image_terminal` from an interactive shell; verify `LOGI`/`LOGW`/
    `LOGE`/`LOGD` colors, `readTerminal()` input and `writeTerminal()` output.
14. Check embedded images with and without the original files present.

## 13. Roadmap ideas

- Verify and fix portrait/landscape geometry against real devices.
- Add cursor movement and selection gestures to the on-screen keyboard.
- Add long-press key repeat.
- Move HTTP requests to a worker thread with a result queue.
- Fingerprint/keystore-derived config key instead of a fixed constant.
- Multi-touch ImGui pointers.
- Split `engine.cpp` if it grows; keep surface, renderer, and built-ins separate.
- Add a small integration test that links the headers and instantiates every
  public symbol for each ABI.
- Keep `docs.md` and the README support links current when adding built-ins.

## 14. Quick commands

```sh
make check
make
make ITEM=0
make ITEM=2
make ITEM=17
make ABI=x86_64
make JOBS=2
make allcpu
make all
make main
make build TARGET=example_13_http_rest
(cd libs && ./install.sh mylib/mylib.txt)
(cd libs && ./remove.sh mylib)
make clean

ANI_DEBUG=1 adb shell su -c /data/local/tmp/ani-debug/android-native-imgui

cmake -S . -B build/arm64-v8a -DANDROID_ABI=arm64-v8a -G Ninja
cmake --build build/arm64-v8a -j"$(nproc)"

make aide
ndk-build NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=AIDE/jni/Android.mk \
    NDK_APPLICATION_MK=AIDE/jni/Application.mk NDK_OUT=build/aide/arm64-v8a/obj \
    NDK_LIBS_OUT=build/aide/arm64-v8a/libs
```

## 15. Style rules

- Source files carry only the MIT license/copyright header, no other comments.
- C++20 in project code while keeping shared engine sources C++17-compatible
  for AIDE; Keystone is linked as a prebuilt archive.
- Keep per-ABI output under `build/<abi>/`.
- Never hard-code `/data/local/tmp`; resolve paths from the executable.
- Do not add cpr/libcurl. The HTTP client is in-house; HTTPS uses the vendored
  mbedTLS tree only.
- Keep `README.md` and `docs.md` in sync whenever a public function or library
  changes.
