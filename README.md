# android-native-imgui

A standalone, rooted-Android ImGui executable. Write a menu in `workspace/`, run
`make`, pick it from the menu, push the binary to the device, and launch it as
root.

Everything the menu needs is linked into one executable: Dear ImGui with an
OpenGL ES 3 renderer, an evdev touch reader with `/dev/uinput` passthrough, an
on-screen keyboard, encrypted JSON config, a small HTTP client, toast
notifications, animated toggles, KittyMemoryEx, and Keystone.

## Requirements

- Rooted Android device (arm64-v8a by default)
- Android NDK r25 or newer
- CMake 3.22 or newer
- Ninja (recommended) or Make
- Linux, Termux, macOS or Windows

The build finds the NDK automatically. `scripts/find_ndk.sh` checks
`ANI_NDK`, `ANDROID_NDK_HOME`, `ANDROID_NDK_ROOT`, `NDK_ROOT`, `NDK_HOME`,
`ANDROID_NDK`, `$ANDROID_HOME/ndk/*`, `$ANDROID_SDK_ROOT/ndk/*`,
`$HOME/android-sdk/ndk/*`, `$HOME/Android/Sdk/ndk/*`,
`$PREFIX/opt/android-ndk*` (Termux), `/opt/android-sdk/ndk/*`,
`$LOCALAPPDATA/Android/Sdk/ndk/*`, and similar locations. The detected path is
stored in the `NDK` make variable, exported as `ANDROID_NDK_HOME` and
`ANDROID_NDK_ROOT`, and printed by `make ndk` and `make check`.

Override it when needed:

```sh
make NDK=/path/to/ndk
ANDROID_NDK_HOME=/path/to/ndk make
```

## Build

Running `make` with no target opens an interactive menu listing both workspace
designs and all examples:

```
    0) All workspaces + all examples
    1) Workspace 1 - Toggle + notify design
    2) Workspace 2 - tmp.cpp (pure ImGui scratch)
    3) Example 01 hello menu
    ...
   18) Example 16 image terminal
```

Type `0` to build everything, or a number to build only that item. The same
selection works without prompting:

```sh
make ITEM=0          # everything for arm64-v8a
make ITEM=2          # only workspace 2
make all             # everything for the selected ABI
make main            # both workspace designs only
make allcpu          # workspace designs for arm64-v8a, armeabi-v7a, x86, x86_64
make ABI=x86_64      # single ABI
make JOBS=2          # limit parallel jobs (use 1 on low-RAM machines)
make examples        # alias for make all
make build TARGET=example_13_http_rest
make aide            # ndk-build executable under build/aide/<abi>
make ndk             # print the detected NDK path
make check           # environment, NDK and library report
make update          # update vendored libraries
make clean
```

CMake output layout:

```
build/<abi>/android-native-imgui                workspace 1 (toggle + notify)
build/<abi>/android-native-imgui-tmp            workspace 2 (tmp.cpp scratch)
build/<abi>/examples/example_01_hello_menu
build/<abi>/examples-build/                     CMake files for the examples subproject
build/<abi>/keystone-build/                     only with KEYSTONE_FROM_SOURCE=1
build/aide/<abi>/libs/<abi>/                    only with make aide
```

`workspace/*.cpp` and `examples/*.cpp` are globbed by CMake and by the menu, so
adding a file adds a menu entry and a CMake target automatically. No Makefile or
CMakeLists edit is needed. `workspace/main.cpp` becomes `android-native-imgui`;
every other workspace file becomes `android-native-imgui-<name>`. Examples
become `example_<name>`.

The first build is fast because it links the Keystone archive bundled with
KittyMemoryEx. If you want to compile Keystone from source instead, run
`make KEYSTONE_FROM_SOURCE=1`; that is the heavy LLVM build and needs 2-4 GB of
free RAM, so use `JOBS=1` or `JOBS=2` on small machines.

`build/<abi>/` is the only output directory. The binary is position independent,
uses the static C++ runtime and has the C++/third-party code linked in. Android
system libraries (`libandroid`, `liblog`, `libEGL`, `libGLESv3`, `libgui`) are
loaded at runtime by the platform and cannot be statically linked into a normal
app process.

## GitHub Actions

`.github/workflows/build.yaml` builds all four ABIs on every push, pull request
and manual run. The workflow downloads NDK r28c, runs `make allcpu JOBS=4`,
builds both workspaces and all 16 examples for arm64 for validation, and uploads
one artifact:

```
android-native-imgui-all-abis
  android-native-imgui-arm64-v8a
  android-native-imgui-armeabi-v7a
  android-native-imgui-x86
  android-native-imgui-x86_64
```

Download it from the workflow run's **Artifacts** section. Pushing a tag such as
`v1.0.0` also attaches the same four binaries to the GitHub release:

```sh
git tag v1.0.0
git push origin v1.0.0
```

## Run

```sh
adb push build/arm64-v8a/android-native-imgui /data/local/tmp/
adb shell chmod 755 /data/local/tmp/android-native-imgui
adb shell su -c /data/local/tmp/android-native-imgui
```

The menu runs in its own surface on top of the current app. Touch is grabbed
from `/dev/input`, forwarded through `/dev/uinput`, and the part that belongs to
the menu can be captured instead of forwarded.

Tested on Android 11 (API 31), arm64-v8a, 720x1612: surface creation, touch
input, the on-screen keyboard including backspace, both workspaces, font
rendering and surface recreation all run without ImGui errors. Runtime logs use
the `android-native-imgui` tag:

```sh
adb logcat -s android-native-imgui:V
```

## Workspace

`workspace/` contains two editable designs, and every `.cpp` file there becomes
its own executable:

- `workspace/main.cpp` - toggle and notification design with config, memory and
  built-in helpers. Output: `android-native-imgui`.
- `workspace/tmp.cpp` - a scratch file with standard Dear ImGui widgets only,
  no toggles, notifications or custom helpers. Output:
  `android-native-imgui-tmp`. It also exposes the official ImGui demo window.
  Copy or rename this file for new experiments.

Each file defines one function:

```cpp
void ui_main();
```

`ani/ani.h` already includes ImGui, `imgui_internal.h`, notifications, toggles,
nlohmann/json, KittyMemoryEx, the HTTP client and the keyboard, so these work
without extra includes:

```cpp
ImGui::Text("hello");
ImGui::Toggle("Touch through", &flag);
notify("saved", 0);
saveConfig(data, true);
nlohmann::json config = loadConfig();
ani::http::Response response = ani::http::get("http://example.com/");
bool ok = KittyMemoryEx::patchWithAsm(address, "ret");
```

## Built-ins

### `blockSS(bool enable)`

Recreates the surface with `FLAG_SECURE` enabled or disabled. Screenshot
blocking is applied by the surface composer. One surface recreation happens on
each change, so expect a brief flicker and re-created ImGui state.

### `setTouchThrough(bool enable)`

- `false` (default): a touch that starts on a menu window is consumed by the
  menu and is not forwarded to the app underneath. Touches that start outside
  every menu window always pass through. This is evaluated per gesture, so
  dragging out of a window does not hand the gesture to the app halfway.
- `true`: every touch is forwarded to the app. The menu still receives its own
  input, so both the menu and the app react.

The current value is available as `ani::touchThrough()`.

### `debug(bool enable)`

Mirrors engine logs to stderr, so the terminal that launched the binary shows
them live. `debug(false)` turns the terminal mirror off. Logcat always receives
the same messages under the `android-native-imgui` tag.

```cpp
debug(true);                       // from ui_main()
ANI_DEBUG=1 ./android-native-imgui  // include startup logs
```

Logged events include display and EGL setup, font selection, input devices,
gesture classification, surface recreation, config save/load, HTTP requests and
memory patches. `workspace/main.cpp` has a **Terminal log** toggle.

### `readTerminal()` and `writeTerminal()`

```cpp
std::string readTerminal();
bool readTerminal(std::string &line);
void writeTerminal(const std::string &text);
void writeTerminal(const char *text);
```

When the binary is started from a terminal, these functions use standard input
and output. `readTerminal()` is non-blocking: it returns an empty string when no
complete line is available. The `bool` overload returns `false` instead, so an
empty line can be distinguished. `writeTerminal()` appends a newline and flushes
standard output immediately.

Start the binary from a terminal and type a line, for example:

```sh
adb shell
su
cd /data/local/tmp/ani-debug
./android-native-imgui
```

`16_image_terminal.cpp` shows both directions. Input is read from stdin, and the
last eight lines are shown in its terminal box.

### `showImage(path, height, width)`

```cpp
void showImage(const char *path, float height = 0.0f, float width = 0.0f);
```

Displays a PNG or JPEG in its own ImGui window. If both dimensions are zero the
native image size is used; one zero dimension preserves the aspect ratio. The
case-insensitive alias `showimage()` is also available.

Images are **embedded into the executable at build time**. Put files in
`assets/images/`, run `make`, and the CMake helper converts them to C++ arrays.
`showImage()` only looks up those arrays and decodes them from memory with
stb_image. It never opens the original file at runtime, and the binary keeps
working after the image files are deleted or moved. Because the build path is
not available on the device, lookup also accepts a relative path, a suffix, or
just the file name:

```cpp
showImage("assets/images/sample.png", 160.0f, 0.0f);
showImage("sample.jpg", 200.0f, 0.0f);
```

Only PNG (`*.png`) and JPEG (`*.jpg`, `*.jpeg`) are indexed. `assets/images/`
contains one sample of each. Adding or removing a file re-runs the embed step on
the next build. Textures are released when the surface is re-created by
`blockSS()`.

### Config

```cpp
void saveConfig(const nlohmann::json &data);
void saveConfig(const nlohmann::json &data, bool encrypted);
nlohmann::json loadConfig();
std::string configPath();
```

The path is always `<directory of the executable>/config/config.json`. It is
derived at runtime from `/proc/self/exe` (or the platform equivalent), never
hard-coded.

`encrypted = true` writes `ANI1` followed by base64. The payload is ChaCha20
with a static project key, a random 96-bit nonce, and a truncated SHA-256 tag.
`loadConfig()` detects the `ANI1` prefix and decrypts automatically.

### Keyboard

Tapping a text field opens an on-screen keyboard in the bottom part of the
screen. It sends characters through `ImGuiIO::AddInputCharactersUTF8`, and
special keys through ImGui key events. A physical keyboard is also mapped from
evdev. `?123` switches to symbols, `Shift` toggles case, the backspace key
deletes, and `Enter` confirms.

### HTTP

`ani/net.h` provides a small HTTP/1.1 client with a cpr-like surface:

```cpp
ani::http::Response r = ani::http::get(url, headers);
ani::http::Response r = ani::http::post(url, body, headers);
ani::http::Response r = ani::http::put(url, body, headers);
ani::http::Response r = ani::http::del(url, headers);
nlohmann::json json = r.json();
```

Plain HTTP only. HTTPS returns an explicit error because no TLS stack is
bundled.

### Memory

`KittyMemoryEx::mem()` returns an initialized manager for the current process.
Convenience wrappers:

```cpp
KittyMemoryEx::asmPatch(address, "mov x0, #0\nret");
KittyMemoryEx::hexPatch(address, "1F 20 03 D5");
KittyMemoryEx::bytesPatch(address, data, size);
KittyMemoryEx::patchWithAsm(address, code);
```

`patchWithAsm()` assembles with Keystone and applies the patch in one call.

## Libraries

Vendored sources live in `libs/` and `third_party/`. Each entry has a `.txt`
metadata file with the repository, pinned commit, build rule and whether
`make update` may move it. `make check` prints the compile rule and status of
every entry.

| Library | Location | Build rule |
| --- | --- | --- |
| Dear ImGui | `third_party/imgui` | built into the engine |
| KittyMemoryEx | `libs/kittymemoryex` | source glob |
| Keystone | `libs/keystone` | bundled archive, source optional |
| ImGui Notify | `libs/imgui-notify` | header only |
| ImGui Toggle | `libs/imgui-toggle` | source glob |
| nlohmann/json | `libs/nlohmann` | header only |
| ani HTTP | `libs/http` | built into the engine |

## AIDE

The `AIDE/` folder contains the canonical ndk-build project:

```
AIDE/jni/Android.mk
AIDE/jni/Application.mk
AIDE/build.sh
```

`workspace/jni/` contains thin wrappers that include those files, so opening
`workspace` as an AIDE project works too. The ndk-build output stays under
`build/`:

```sh
make aide                 # build/aide/arm64-v8a/libs/arm64-v8a/android-native-imgui
make aide ABI=x86_64
AIDE/build.sh armeabi-v7a
```

The AIDE build links the Keystone archive bundled with KittyMemoryEx, so
`patchWithAsm()` works there too. See `AIDE/README.md`.

## Examples

`examples/` contains 16 small standalone menus, each defining `ui_main()`:

1. `01_hello_menu.cpp` - window, pid, exit
2. `02_button_toggle.cpp` - buttons, counter, touch toggle
3. `03_slider_color.cpp` - sliders, color picker, foreground drawing
4. `04_tabs_menu.cpp` - tab bar with three pages
5. `05_notify_menu.cpp` - success, warning, error and info toasts
6. `06_config_menu.cpp` - plain and encrypted config save/load
7. `07_http_get.cpp` - plain HTTP GET and JSON parsing
8. `08_memory_patch.cpp` - assemble and apply a patch
9. `09_keyboard_input.cpp` - text, number and multiline input
10. `10_touch_through.cpp` - touch passthrough and screenshot blocking
11. `11_custom_theme.cpp` - runtime style switching
12. `12_multi_window.cpp` - multiple windows
13. `13_http_rest.cpp` - GET, POST, PUT, DELETE and JSON responses
14. `14_memory_hex_bytes.cpp` - hex and byte patches on a live value
15. `15_display_control.cpp` - screen size, touch-through, blockSS and exit
16. `16_image_terminal.cpp` - embedded PNG/JPG images and terminal input/output

Build one with `make ITEM=<n>`, or all with `make all`; they land in
`build/<abi>/examples/`.

## Notes and limits

- Root is required: `/dev/input` access, `/dev/uinput`, and the surface
  composer are not available to normal apps.
- Touch devices report raw coordinates. If a device reports them in a rotated
  frame, set `ANI_TOUCH_ROTATION` to `90`, `180` or `270` before launching.
- HTTPS is not implemented.
- Screenshot blocking replaces the surface, so ImGui state (positions, inputs)
  is re-created when it is toggled.
- Embedded images are compiled in; only PNG and JPEG are supported. There is no
  runtime image loader.
- The binary is not fully static in the ELF sense: Android's `libgui` is reached
  through `dlopen`, and the platform graphics libraries are dynamic.

## License

MIT. Copyright (c) 2026 Mahadi Bin Iqbal, islammdmahadi943@gmail.com.
Third-party libraries keep their own licenses in their directories.
