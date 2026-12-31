# android-native-imgui — beginner's guide

This guide starts from zero. It explains what the project does, how a frame is
built, how the ImGui namespace works, which built-in function takes which
arguments and what it returns, how to make a window, and how to add a new
library. Every example in `examples/` is explained at the end.

If you only want to compile and run, read [Quick start](#2-quick-start). If you
are new to ImGui, read [ImGui in one page](#4-imgui-in-one-page) first.

![android-native-imgui main workspace](docs/preview-main.png)

## Table of contents

1. [What this project is](#1-what-this-project-is)
2. [Quick start](#2-quick-start)
3. [How a frame works](#3-how-a-frame-works)
4. [ImGui in one page](#4-imgui-in-one-page)
5. [Built-in functions](#5-built-in-functions)
6. [Terminal input, output and logs](#6-terminal-input-output-and-logs)
7. [HTTPS and certificates](#7-https-and-certificates)
8. [Images and video](#8-images-and-video)
9. [Every example explained](#9-every-example-explained)
10. [Create a new window](#10-create-a-new-window)
11. [Add an example, workspace or AIDE project](#11-add-an-example-workspace-or-aide-project)
12. [Add a new library](#12-add-a-new-library)
13. [Add a new built-in function](#13-add-a-new-built-in-function)
14. [Build system reference](#14-build-system-reference)
15. [Troubleshooting and FAQ](#15-troubleshooting-and-faq)
16. [Architecture and code map](#16-architecture-and-code-map)
17. [Style rules and license](#17-style-rules-and-license)

---

## 1. What this project is

`android-native-imgui` builds one standalone executable for rooted Android.
Your program is a single function:

```cpp
void ui_main();
```

The engine opens an Android surface, creates an OpenGL ES 3 context, starts Dear
ImGui, reads touch and keyboard input from `/dev/input`, and calls `ui_main()`
about 60 times per second. Everything else is optional.

| Part | What it gives you |
| --- | --- |
| Dear ImGui 1.93 | Immediate-mode windows and widgets |
| OpenGL ES 3 + EGL | Rendering without an Android app |
| `ANativeWindowCreator` | A surface on top of the current app |
| evdev + uinput | Touch, physical keys and touch passthrough |
| On-screen keyboard | Text input without an IME |
| Noto language fonts | `ani::font::get()` lazy loading for Latin/Cyrillic/Turkish, Bangla, Hindi, Arabic, Urdu and CJK |
| nlohmann/json | JSON config and API bodies |
| mbedTLS | HTTPS with certificate verification |
| KittyMemoryEx + Keystone | Runtime memory patches and assembly |
| Unity Scan (`unityscan`) | External Unity IL2CPP class/object heap scanner and method invoker |
| imgui-notify + imgui-toggle + imgui-wheels | Enum-based toasts, animated toggles and drag wheels |
| imgui-knobs + imgui-spinner + imgui-search + imgui-filebrowser | Rotary knobs, loading spinners, fuzzy search bar and file browser dialog |
| imgui-datepicker + imgui-datepicker-emarti + datetime | Two calendar date pickers plus custom analog clock/date and digital date/time widgets |
| stb_image | PNG/JPEG decoding from embedded bytes |

The executable is PIE with a static C++ runtime and static third-party code.
Android graphics is still reached through platform libraries at runtime.

---

## 2. Quick start

### Build

```sh
cd android-native-imgui
make              # interactive menu: choose target, then ABI (0 = all ABIs)
make all          # both workspaces and every example
make ITEM=3       # one item from the menu (ABI prompt unless ABI= is set)
make main         # only the two workspace binaries
```

The NDK is found automatically. If it is not found:

```sh
make NDK=/path/to/android-ndk
make check        # prints the detected NDK and library status
```

Python 3 is also required for CMake builds and the helper scripts. CMake runs
`scripts/features.py` and ndk-build runs it when `python3` is available,
falling back to the POSIX `scripts/features.sh` on-device; both scan each
executable's source plus `src/entry.cpp`, follow the local `#include` graph,
and compile only the engine features and libraries that source actually
reaches. A source that includes only
`ani/ui.h` (plus the base engine) skips imgui-notify, imgui-toggle,
imgui-wheels, imgui-knobs, imgui-spinner, imgui-search, imgui-filebrowser,
imgui-datepicker, imgui-datepicker-emarti, config, HTTP/mbedTLS,
KittyMemoryEx, Keystone, `unityscan`, terminal, logging, timer, images, video,
audio and font. Optional UI libraries are opt-in through their headers:
`ani/ui/notify.h` selects `imgui_notify`, `ani/ui/toggle.h` selects
`imgui_toggle`, `ani/ui/wheel.h` selects `imgui_wheels`, `ani/ui/knob.h`
selects `imgui_knobs`, `ani/ui/spinner.h` selects `imgui_spinner`,
`ani/ui/search.h` selects `imgui_search`, `ani/ui/filebrowser.h` selects
`imgui_filebrowser`, `ani/ui/datepicker.h` selects `imgui_datepicker` and
`ani/ui/datepicker_emarti.h` selects `imgui_datepicker_emarti`.
`ani/ui/datetime.h` is header-only and `ani/ui/libs.h` aggregates all optional
UI modules without changing `ani/ui.h`. `ani/timer.h` selects the opt-in
`timer` feature (main-thread timers and the `ani::Timer` helper). The header-to-library link is declared with `header=` in each
library's `.txt` metadata. Including `ani/font.h` selects the `font` feature
(font code, HarfBuzz and bidi); including `ani/ani.h` selects every feature
header and media library for compatibility.

Do not include `ani/ani.h` by default. It is the compatibility umbrella that
pulls every feature header and media library into the translation unit, which
increases compile time and binary inputs even for a simple ImGui window. All
28 examples, workspaces and generated `make add-file` templates instead include
only the lightweight headers they need (`ani/ui.h`, plus a feature header such
as `ani/config.h`, `ani/http.h`, `ani/images.h` or `ani/timer.h` when required).

Create a new workspace file or AIDE project with an Exit button already wired:

```sh
make add-file                  # choose Workspace, AIDE or Library, then enter a name
make add-file KIND=workspace NAME=demo   # workspace/demo.cpp
make add-file KIND=aide NAME=demo        # AIDE/jni/demo/ project folder
make add-file KIND=lib NAME=mylib        # libs/mylib/ + include/ani/ui/mylib.h
make add-lib NAME=mylib                  # shorthand for KIND=lib
make remove-file KIND=workspace NAME=demo # removes workspace/demo.cpp
make remove-file KIND=aide NAME=demo      # removes AIDE/jni/demo/
make remove-file KIND=lib NAME=mylib      # removes libs/mylib/ + header + refreshes wiring
make workspace-only            # delete examples, mode-menu, games and AIDE examples
make workspace-only FORCE=1    # same without the yes prompt
make aide                      # list AIDE main, added projects and examples
make aide ITEM=2               # build one AIDE list entry without prompting
```

The workspace choice creates a single `workspace/<name>.cpp` compiled by CMake.
The AIDE choice creates a separate standalone project folder
`AIDE/jni/<name>/` with `jni/<name>.cpp`, `jni/Android.mk` and
`jni/Application.mk`, built by ndk-build through `make aide` or `AIDE/build.sh`,
or by opening `AIDE/jni/<name>` in the AIDE app. The Library choice scaffolds
`libs/<name>/` (source, public header and metadata with
`header=include/ani/ui/<name>.h`) plus `include/ani/ui/<name>.h`, then refreshes
the generated CMake/AIDE wiring; include `ani/ui/<name>.h` from a target to
select and link that library.

Add or manage a custom font for `ani::font::get()` without editing build files:

```sh
make font-add path/to/MyFont.ttf                  # assets/fonts/myfont.ttf
make font-add path/to/MyFont.ttf NAME=display     # assets/fonts/display.ttf
make font-add path/to/MyFont.ttf NAME=display FORCE=1
make font-rename display display2                 # rename file + FontList.txt entry
make font-remove display2                         # drop entry + unused file
```

The file is validated (`.ttf`, `.otf`, `.ttc` and header), copied into
`assets/fonts/`, and registered in the root `FontList.txt`
(`myfont = assets/fonts/myfont.ttf`) for `ani::font::get("myfont")` (or the
`NAME=` value). CMake embeds only fonts referenced by literal `get("...")`
calls; AIDE does not embed fonts and reads `FontList.txt` and `assets/fonts/`
from the project root at runtime.

CMake configures C++20; the AIDE/ndk-build module intentionally uses C++17
(`-std=c++17`) for AIDE Plus compatibility. AIDE here means
[AIDE Plus](https://t.me/aideplus), the on-device Android app for building
Android apps, Kotlin apps, Xposed modules and native mod menus; this repository
uses only its native C++/ndk-build executable template. Keystone is linked from
the prebuilt archives committed in `libs/keystone/libs-android/<abi>/`; no
Keystone source build is needed.

Output goes to `build/<abi>/` and `build/<abi>/examples/`.

### Run on the device

```sh
make push ABI=arm64-v8a
make run ABI=arm64-v8a
```

`make push` first shows a file menu like `make`: workspaces, examples and the
standalone Sniper 3D and Battle Royale mode-menu targets. Pick the file first; if it has not been
built yet it is built automatically with CMake. Then it checks adb, lists
connected devices with their name, Android version, ABI and serial, and asks
you to pick a device when several are attached. `make run` does the same, then
pushes, `chmod 755` and launches with `su -c` in one step. Pass `DEVICE=<serial>`
and `BINARY=<number|name>` to skip the prompts.

Manual equivalent:

```sh
adb push build/arm64-v8a/android-native-imgui /data/local/tmp/
adb shell chmod 755 /data/local/tmp/android-native-imgui
adb shell su -c /data/local/tmp/android-native-imgui
```

For terminal input and live terminal logs, run it from an interactive shell:

```sh
adb shell
su
cd /data/local/tmp
./android-native-imgui
```

From Termux or MT Manager, the same thing works with `su -c`.

### Your first edit

Open `workspace/main.cpp`, change a label, and rebuild:

```sh
make main
adb push build/arm64-v8a/android-native-imgui /data/local/tmp/
```

The menu and CMake target list update automatically when you add a `.cpp` file to
`workspace/` or `examples/`. `make add-file` creates workspace files with the
same automatic detection and creates an AIDE project folder for the `make aide`
list and the AIDE app; every workspace, example, synced AIDE example and
generated template includes an **Exit** button that calls `ani::requestExit()`.

---

## 3. How a frame works

The engine loop inside `src/ani/engine.cpp` does this for every frame:

```text
read touch/keyboard input
ImGui_ImplOpenGL3_NewFrame()
ImGui::NewFrame()
ui_main()                 <-- your code
virtualKeyboard()         <-- on-screen keyboard, engine-owned
ImGui::RenderNotifications()
ImGui::Render()
present the frame
sleep until ~60 FPS
```

Two consequences:

1. **`ui_main()` is called continuously.** Do not write `while` loops or sleep
   inside it. Save state in `static` variables or globals.
2. **Every widget call is temporary.** A widget exists only for the frame in
   which you call it. Re-declare it every frame; ImGui keeps its state (open,
   active, value) internally.

The notifications and the on-screen keyboard are drawn by the engine after
`ui_main()`, so do not call `ImGui::Render()` or `ImGui::EndFrame()` yourself.

---

## 4. ImGui in one page

### 4.1 The `ImGui::` namespace

Dear ImGui puts its functions inside the `ImGui` namespace:

```cpp
ImGui::Text("hello");                 // function in namespace ImGui
ImGui::Button("Save");                // returns bool
ImGuiIO &io = ImGui::GetIO();         // ImGuiIO lives in namespace ImGui too
```

Math types such as `ImVec2`, `ImVec4` and `ImU32` are global types declared by
`imgui.h`; they are written without `ImGui::`:

```cpp
ImVec2 pos(24.0f, 120.0f);
ImVec4 red(1.0f, 0.2f, 0.2f, 1.0f);
```

You do not need to include ImGui yourself. For UI-only code include
`ani/ui.h`, which includes only `imgui.h` and the base lifecycle/display/touch
helpers. Optional UI libraries have their own opt-in headers so their code is
compiled only when included. Include only the feature headers a source actually
uses to keep compile times down:

| Header | Declares | Pulls in |
| --- | --- | --- |
| `ani/ani.h` | all public declarations | every feature header plus `imgui.h`, `imgui_internal.h`, `nlohmann/json.hpp` and `KittyMemoryMgr.hpp` |
| `ani/ui.h` | lifecycle, display, touch, `requestExit`, `debug` | `imgui.h` only |
| `ani/ui/notify.h` | `NotifyType` enum and `ani::notify()` | `imgui_notify.h` (selects `imgui-notify`) |
| `ani/ui/toggle.h` | `ani::ui::toggle` (wraps `ImGui::Toggle`) | `imgui.h`, `imgui_toggle.h` (selects `imgui-toggle`) |
| `ani/ui/wheel.h` | `ani::ui::wheelFloat*`/`wheelInt*` helpers and `ImGuiWheels::` | `imgui.h`, `imgui-wheels.h` (selects `imgui-wheels`) |
| `ani/ui/knob.h` | `ani::ui::knob`/`knobInt` (wrap `ImGuiKnobs::Knob`/`KnobInt`) | `imgui.h`, `imgui-knobs.h` (selects `imgui-knobs`) |
| `ani/ui/spinner.h` | `ani::ui::Spinner*` | `imgui.h`, `imspinner*.h` (selects header-only `imgui-spinner`) |
| `ani/ui/search.h` | `ani::ui::searchBar` plus `ani::ui::BeginSearch`/`SearchBar`/`SearchableItem`/`EndSearch` | `<new>`, `<string>`, `<vector>`, `imgui.h`, `imsearch.h`, `nlohmann/json.hpp` (selects `imgui-search` and header-only `nlohmann`) |
| `ani/ui/filebrowser.h` | `ani::ui::ImGuiFileBrowser` and `ani::ui::pickFile` | `imgui.h`, `ImGuiFileBrowser.h` (selects `imgui-filebrowser`) |
| `ani/ui/datepicker.h` | `ani::ui::datePicker`/`datePickerEx` (wrap `ImGui::DatePicker`/`DatePickerEx`) | `imgui.h`, `ImGuiDatePicker.hpp` (selects `imgui-datepicker`) |
| `ani/ui/datepicker_emarti.h` | `ani::ui::DatePicker` popup widget | `imgui.h`, `imgui_datepicker.h` (selects `imgui-datepicker-emarti`) |
| `ani/ui/datetime.h` | `ani::ui::analogClock`, `analogDate`, `digitalDateTime`, formatters | `imgui.h` (header-only) |
| `ani/ui/libs.h` | every optional UI module above plus `ani::ui::uiModules()`/`libs()` registry vector | every `ani/ui/*.h` optional header |
| `ani/keyboard.h` | on-screen keyboard helpers | `imgui.h` |
| `ani/log.h` | `LOGI`, `LOGW`, `LOGE`, `LOGD` | nothing |
| `ani/config.h` | `saveConfig`, `loadConfig`, `configPath` | `nlohmann/json.hpp` |
| `ani/http.h` | `ani::http` request/response API | `nlohmann/json.hpp`, `<map>`, `<string>` |
| `ani/net.h` | compatibility wrapper for the HTTP API | `ani/http.h` |
| `ani/memory.h` | `KittyMemoryEx` helpers and `unityscan` | `KittyMemoryMgr.hpp`, `unityscan/unityscan.h` |
| `ani/terminal.h` | terminal input/output helpers | `<string>` |
| `ani/images.h` | `ani::image::Viewer` and `ani::showImage()`/`ani::hideImage()`/`ani::closeImage()`/`ani::imageVisible()` | `<memory>`, `<string>` |
| `ani/video.h` | `ani::video::Player` and `ani::showVideo()`/`ani::showVideoFile()`/`ani::hideVideo()`/`ani::closeVideo()`/`ani::videoVisible()` | `<memory>`, `<string>` |
| `ani/audio.h` | `ani::audio::Player` and `ani::showAudio()`/`ani::hideAudio()`/`ani::closeAudio()`/`ani::audioVisible()` | `<memory>`, `<string>` |
| `ani/volume.h` | `ani::getVolume()` and `ani::setVolume()` for system media volume | nothing (selects `volume`) |
| `ani/font.h` | `ani::font::init()` and `ani::font::get()` | `imgui.h` |
| `ani/timer.h` | `ani::after`, `ani::every`, `ani::cancelTimer`, `ani::timerActive`, `ani::cancelAllTimers`, `ani::Timer` | `<chrono>`, `<cstdint>`, `<functional>` (selects `timer`) |

So `ImGui::` and the lifecycle/display helpers are available after
`#include "ani/ui.h"`; include the matching UI or feature header for `notify`,
`NotifyType`, `ani::ui::toggle`, wheels, `ani::http`, `KittyMemoryEx`, images,
video, audio, volume, fonts and the rest. `NotifyType` and `ui_main()` remain at
global scope; the optional UI modules expose their `ani::ui::` helpers.

The compatibility umbrella `ani/ani.h` includes `imgui.h`, `imgui_internal.h`,
`ani/ui/notify.h`, `ani/ui/toggle.h`, `ani/ui/wheel.h`, `ani/ui/knob.h`,
`ani/ui/spinner.h`, `ani/ui/search.h`, `ani/ui/filebrowser.h`,
`ani/ui/datepicker.h`, `ani/ui/datepicker_emarti.h`, `ani/ui/datetime.h`,
`ani/timer.h`, `KittyMemoryMgr.hpp`,
`<cstdint>`, `<string>`, `<nlohmann/json.hpp>` and every feature header above.
Avoid it as a
default: it pulls every feature header and media library into the translation
unit, increasing compile time and link inputs even for a simple ImGui window.
Keep `#include "ani/ani.h"` for compatibility or files that genuinely need
many features. A feature header does not include `ani/ani.h`, and existing
`#include "ani/ani.h"` or `#include "ani/net.h"` code continues to compile
unchanged.

### 4.2 The smallest window

```cpp
#include "ani/ui.h"

void ui_main() {
    ImGui::Begin("Hello");
    ImGui::Text("This is a window.");
    ImGui::End();
}
```

`ImGui::Begin()` returns `false` when the window is collapsed or fully clipped.
The safe pattern is:

```cpp
if (ImGui::Begin("Hello")) {
    ImGui::Text("Visible content");
}
ImGui::End();            // always call End(), even if Begin() returned false
```

Windows are identified by their title. A second window with the same title in
the same frame is an error; use a unique title or the `##id` syntax:

```cpp
ImGui::Begin("Player##left");
ImGui::Begin("Player##right");
```

### 4.3 Widgets and return values

Most interactive widgets return `bool`: `true` only on the frame the user
confirms the action.

| Call | Returns | Notes |
| --- | --- | --- |
| `ImGui::Text("...", ...)` | `void` | printf-style formatting |
| `ImGui::TextWrapped(...)` | `void` | wraps to the window width |
| `ImGui::TextDisabled(...)` | `void` | dimmed helper text |
| `ImGui::Button("Save")` | `bool` | true on click/tap |
| `ImGui::Checkbox("On", &flag)` | `bool` | writes the new value |
| `ani::ui::toggle("On", &flag)` | `bool` | animated toggle from imgui-toggle (`ani/ui/toggle.h`) |
| `ImGui::SliderFloat("Speed", &v, 0, 10)` | `bool` | writes the new value |
| `ImGui::SliderInt("Count", &n, 1, 16)` | `bool` | integer slider |
| `ImGui::InputText("Name", buffer, size)` | `bool` | UTF-8 buffer, fixed size |
| `ImGui::InputInt("Age", &n)` | `bool` | numeric text field |
| `ImGui::Combo("Mode", &index, items, count)` | `bool` | drop-down |
| `ImGui::ColorEdit4("Color", values)` | `bool` | RGBA editor |

Example:

```cpp
static int count = 0;

if (ImGui::Button("Tap me")) {
    ++count;
}
ImGui::Text("count = %d", count);
```

`SameLine()`, `Separator()`, `Spacing()` and `ProgressBar()` change layout and
do not return a value.

### 4.4 Layout and next-window settings

Next-window settings apply to the **next** `Begin()`:

```cpp
ImGui::SetNextWindowPos(ImVec2(40.0f, 120.0f), ImGuiCond_FirstUseEver);
ImGui::SetNextWindowSize(ImVec2(600.0f, 400.0f), ImGuiCond_FirstUseEver);
ImGui::Begin("Panel");
```

`ImGuiCond_FirstUseEver` means "use this only the first time"; after that the
user can move and resize the window. Use `ImGuiCond_Always` only when you really
want to force a position every frame.

Inside a window you can use:

```cpp
ImGui::BeginChild("scroll", ImVec2(0, 200), ImGuiChildFlags_Borders);
ImGui::Text("scrollable content");
ImGui::EndChild();
```

Tabs:

```cpp
if (ImGui::BeginTabBar("tabs")) {
    if (ImGui::BeginTabItem("Visuals")) {
        ImGui::Text("visual settings");
        ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("Misc")) {
        ImGui::Text("other settings");
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}
```

Tables, trees, popups and modals are part of ImGui and can be used directly; the
official demo window (`ImGui::ShowDemoWindow()`) is available in
`workspace/tmp.cpp` and is the best live reference.

### 4.5 State must live outside the frame

```cpp
static bool enabled = true;       // survives frames
static float speed = 1.0f;
static char name[64] = "player";

void ui_main() {
    ImGui::Checkbox("Enabled", &enabled);
    ImGui::SliderFloat("Speed", &speed, 0.0f, 10.0f);
    ImGui::InputText("Name", name, sizeof(name));
}
```

A local variable would be re-created every frame and the widget would never keep
its value. Use `static`, a global, or a value loaded from config.

### 4.6 Labels and IDs

The label is both what the user sees and the widget ID. Two widgets with the same
label in the same window collide. Fix it in one of these ways:

```cpp
ImGui::Button("Save##left");
ImGui::Button("Save##right");     // same visible text, different ID
ImGui::PushID(index);
ImGui::Button("Delete");          // unique inside this ID scope
ImGui::PopID();
```

`##` and everything after it is hidden from the visible label.

### 4.7 Colors and style

```cpp
ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.2f, 1.0f), "warning");

ImGuiStyle &style = ImGui::GetStyle();
style.WindowRounding = 10.0f;
style.FramePadding = ImVec2(8.0f, 6.0f);
```

The project theme is applied in `src/ani/fonts.cpp` with `applyTheme()`.
`11_custom_theme.cpp` shows runtime style switching.

### 4.8 Common beginner mistakes

| Mistake | Fix |
| --- | --- |
| `Begin()` without `End()` | Always call `End()` after `Begin()` |
| State in a local variable | Use `static` or global state |
| Same window title twice | Use unique titles or `##id` |
| Same widget label twice | Use `##id` or `PushID`/`PopID` |
| `return` before `End()` | Put `End()` before returning, or use the safe pattern |
| Calling `ImGui::Render()` | The engine does it for you |
| Doing HTTP or sleeps in `ui_main` | It blocks the UI; keep requests short or move them to a worker |

### 4.9 Drawing overlays and ESP

Windows are optional. To draw directly over the app (boxes, lines, health bars,
distance text, crosshairs), use an `ImDrawList` obtained from ImGui:

```cpp
ImU32 green = IM_COL32(0, 255, 120, 255);
ImU32 red = IM_COL32(255, 60, 60, 200);
ImU32 yellow = IM_COL32(255, 220, 0, 255);

ImDrawList *draw = ImGui::GetForegroundDrawList();
ImVec2 box_min(120.0f, 300.0f);
ImVec2 box_max(260.0f, 520.0f);
ImVec2 head(190.0f, 410.0f);

draw->AddRect(box_min, box_max, green, 0.0f, 0, 2.0f);
draw->AddRectFilled(ImVec2(120.0f, 530.0f), ImVec2(260.0f, 542.0f), red);
draw->AddLine(box_max, ImVec2(190.0f, 410.0f), yellow, 2.0f);
draw->AddCircle(head, 8.0f, yellow, 16, 2.0f);
draw->AddText(ImVec2(120.0f, 276.0f), green, "target 42 m");
```

| Call | What it draws |
| --- | --- |
| `GetBackgroundDrawList()` | Shared draw list behind every ImGui window |
| `GetForegroundDrawList()` | Shared draw list above every ImGui window |
| `AddLine(p1, p2, col, thickness)` | Straight line |
| `AddRect(p1, p2, col, rounding, flags, thickness)` | Rectangle outline |
| `AddRectFilled(p1, p2, col, rounding, flags)` | Filled rectangle |
| `AddCircle(center, radius, col, segments, thickness)` | Circle outline |
| `AddCircleFilled(center, radius, col, segments)` | Filled circle |
| `AddTriangleFilled(p1, p2, p3, col)` | Filled triangle |
| `AddPolyline(points, count, col, flags, thickness)` | Multi-segment line |
| `AddText(pos, col, text)` | Text with the default font |
| `AddText(font, font_size, pos, col, text)` | Text with an explicit font and size |

All coordinates are screen pixels measured from the top-left of the overlay
surface. Use `ani::screenWidth()`/`ani::screenHeight()` or `io.DisplaySize`
instead of hard-coding a resolution, and keep values inside the screen. Convert
game/world coordinates to screen coordinates with your game-specific projection
(for example a Unity `Camera.WorldToScreenPoint` read through KittyMemoryEx)
before passing points to the draw list. Overlay coordinates use the same
top-left origin as ImGui; they are not Android screen coordinates from the raw
touch device.

The background and foreground lists do not persist anything between frames:
submit your shapes every frame from `ui_main()`. The foreground list is above
menu windows; use `GetBackgroundDrawList()` if you want your shapes behind the
menu windows. The engine draws the on-screen keyboard on the foreground list
after `ui_main()`, so it stays above finger-sized controls.

> [!WARNING]
> Do not use `ImGui::GetIO().MouseDown[0]` (or `ImGui::IsMouseDown()`) as a raw
> "touch is active" or "player is firing" signal. The engine maps multi-touch
> evdev input to ImGui's single logical mouse: a touch that starts on the
> on-screen keyboard is consumed as a keyboard gesture, a touch that passes
> through to the app below is still seen by ImGui, and touching a menu window
> sets the logical button. For overlay gestures use your own touch state or the
> target app's state; for menu actions use ImGui widgets/buttons.

---

## 5. Built-in functions

Everything below is available from the matching lightweight header under
`include/ani/` (`ui.h`, `keyboard.h`, `log.h`, `config.h`, `http.h` with
`net.h` as its compatibility alias, `memory.h`, `terminal.h`, `images.h`,
`video.h`, `audio.h`, `volume.h`, `timer.h` and `font.h`) or an opt-in UI header under
`include/ani/ui/` (`notify.h`, `toggle.h`, `wheel.h`, `knob.h`, `spinner.h`,
`search.h`, `filebrowser.h`, `datepicker.h`, `datepicker_emarti.h`,
`datetime.h`; `libs.h` aggregates all of them). The compatibility umbrella `ani/ani.h`
includes all of them plus `nlohmann/json.hpp` and `KittyMemoryMgr.hpp`, which
selects every feature/media library and slows compilation; include only the
specific headers a source uses. Public functions live in `namespace ani` and
are written as `ani::...`; only `NotifyType` and `ui_main()` are at global scope.

### 5.1 Lifecycle, display and touch injection

```cpp
void ui_main();
void ani::requestExit();
void ani::run();
bool ani::touchThrough();
int ani::screenWidth();
int ani::screenHeight();
int ani::touchRotation();
bool ani::swipe(float start_x, float start_y, float end_x, float end_y);
bool ani::appOpen(const char *package);
bool ani::appClose(const char *package);
```

| Function | Arguments | Returns | Description |
| --- | --- | --- | --- |
| `ui_main()` | none | `void` | Your frame callback. Implement it exactly once. |
| `ani::requestExit()` | none | `void` | Stops the render loop after the current frame. |
| `ani::run()` | none | `void` | Starts the engine. Already called by `src/entry.cpp`; do not call it from `ui_main()`. |
| `ani::touchThrough()` | none | `bool` | Current touch-passthrough value. |
| `ani::screenWidth()` | none | `int` | Surface width in pixels. |
| `ani::screenHeight()` | none | `int` | Surface height in pixels. |
| `ani::touchRotation()` | none | `int` | Current touch rotation in degrees (`0`, `90`, `180`, `270`). |
| `ani::swipe(sx, sy, ex, ey)` | surface pixel coordinates | `bool` | Sends one synthetic single-finger swipe to the app below; `false` if the virtual touch device cannot be created. |
| `ani::appOpen(package)` | Android package name, e.g. `"com.example.myapp"` | `bool` | Resolves and starts the package's launcher activity explicitly; `false` on invalid name or command failure. |
| `ani::appClose(package)` | Android package name, e.g. `"com.example.myapp"` | `bool` | Force-stops the package through `am force-stop`; `false` on invalid name or command failure. |

`ani::requestExit()` sets the engine's running flag to `false`. The current
`ui_main()` call finishes and the current frame is presented, then the loop
stops, releases input devices, destroys the ImGui renderer and EGL surface, and
the process exits normally without killing other apps. It is safe to call more
than once. Code after the call in the same `ui_main()` still runs, so put it in
a button handler and let the frame finish:

```cpp
if (ImGui::Button("Exit")) {
    ani::requestExit();
}
```

`ani::touchRotation()` returns the normalized rotation used for touch and swipe
coordinates. `ANI_TOUCH_ROTATION=90|180|270` overrides it; otherwise it follows
the display orientation reported by the surface compositor. Use it when
converting coordinates between the overlay and raw input devices.

`ani::swipe()` injects a real touch gesture from `(start_x, start_y)` to
`(end_x, end_y)` using a lazily created `/dev/uinput` virtual touchscreen. The
coordinates are overlay surface pixels (same as ImGui), and the mapping is
rotated by `ani::touchRotation()`. The first call may block for roughly 200 ms
while the virtual device is created; every call then emits touch-down, eight
interpolated move steps and touch-up with short sleeps, so do not call it from a
tight loop. The device stays open until shutdown, is reused by later swipes, and
is removed on exit. Requires root and `/dev/uinput`.

```cpp
if (ImGui::Button("Swipe up")) {
    bool ok = ani::swipe(ani::screenWidth() * 0.5f, ani::screenHeight() * 0.8f,
                         ani::screenWidth() * 0.5f, ani::screenHeight() * 0.2f);
    if (!ok) {
        ani::notify("swipe device unavailable", NotifyType::Error);
    }
}
```

`ani::appOpen()` and `ani::appClose()` run Android commands in child processes
without invoking a shell. `appOpen("com.example.myapp")` resolves the launcher
component with `cmd package resolve-activity --brief --user 0 -a
android.intent.action.MAIN -c android.intent.category.LAUNCHER
com.example.myapp` and starts it explicitly with `am start --user 0 -n
<package>/<activity>` (falling back to `monkey -p <package> -c
android.intent.category.LAUNCHER 1` if resolution fails). Explicit component
launching also works after `force-stop` and for apps with multiple launcher
icons such as Nagram. `appClose("com.example.myapp")` runs `am force-stop
com.example.myapp`. The package name is validated (letters, digits, `.` and `_`
only) so option injection is rejected. Both functions return `true` when the
command exits with status 0 and `false` otherwise. They wait for the command to
finish, so call them from button handlers rather than every frame; root is
required on devices where apps cannot otherwise be force-stopped.

```cpp
if (ImGui::Button("Open Settings")) {
    ani::appOpen("com.android.settings");
}
if (ImGui::Button("Close Settings")) {
    ani::appClose("com.android.settings");
}
```

### 5.2 Touch and screenshots

```cpp
void ani::setTouchThrough(bool enable);
void ani::blockSS(bool enable);
```

`ani::setTouchThrough(false)` (default) keeps a gesture that starts on a menu window
inside the menu. A gesture that starts outside every window passes through to the
app underneath. `ani::setTouchThrough(true)` forwards every touch to the app while the
menu still receives it. The current value is returned by `ani::touchThrough()`.

`ani::blockSS(true)` recreates the native/EGL surface with `FLAG_SECURE`, which blocks
screenshots and screen recording. `ani::blockSS(false)` removes it. The ImGui context
is preserved, so window positions and active input state remain intact. The same
surface recreation happens when the display size or rotation changes.

### 5.3 Automatic logs: `ani::debug(bool)`

```cpp
void ani::debug(bool enable);
```

The engine logs display setup, fonts, input devices, gestures, config, HTTP,
memory patches and shutdown. These messages always go to logcat:

```sh
adb logcat -s android-native-imgui:V
```

`ani::debug(true)` mirrors the **same automatic messages** to stderr. `ani::debug(false)`
stops the mirror. A normal launch leaves the terminal clean. `ANI_DEBUG=1`
(also `true` or `on`) enables the mirror from startup; any other value keeps it
disabled.

```cpp
ani::debug(true);
```

`ani::debug()` does not affect your own `ani::LOGI()`/`ani::LOGW()`/`ani::LOGE()`/`ani::LOGD()` calls.

### 5.4 Explicit logs: `LOGI`, `LOGW`, `LOGE`, `LOGD`

```cpp
void ani::LOGI(const char *format, ...);
void ani::LOGW(const char *format, ...);
void ani::LOGE(const char *format, ...);
void ani::LOGD(const char *format, ...);
```

They take printf-style arguments, always print when called, and also go to
logcat. On a terminal, the label is colored:

- `LOGI` — green `[INFO]`
- `LOGW` — yellow `[WARN]`
- `LOGE` — red `[ERROR]`
- `LOGD` — cyan `[DEBUG]`

ANSI colors are omitted automatically when stderr is redirected to a file.

```cpp
ani::LOGI("loaded %d entries", count);
ani::LOGW("retrying in %d ms", delay);
ani::LOGE("patch failed at 0x%llx", static_cast<unsigned long long>(address));
```

### 5.5 Config

```cpp
void ani::saveConfig(const nlohmann::json &data, const char *path, const char *password);
void ani::saveConfig(const nlohmann::json &data, const std::string &path,
                const char *password);
nlohmann::json ani::loadConfig(const char *password = nullptr,
                          const std::string &path = std::string());
std::string ani::configPath();
```

The default config path is `<directory of the executable>/config/config.json`
(shown by `ani::configPath()`), and its parent directory is created when needed. A
custom `path` must be a full file path including the filename; it is never
expanded by appending `config.json`. Directory paths and paths ending in `/` or
`\\` are rejected with a log message. Pass `nullptr` or an empty string to use
the default path.

- `ani::saveConfig(data, path, nullptr)` writes readable JSON (unencrypted). An empty
  password string also means unencrypted.
- `ani::saveConfig(data, path, "mypass")` encrypts with that password. It writes the
  `ANI2` format: ChaCha20 with a key derived from the password, a random 96-bit
  nonce and a truncated 16-byte SHA-256 tag.
- `ani::loadConfig(nullptr, path)` accepts plain JSON, where an empty/null path uses
  the default path. If the file is password-encrypted (`ANI2`), it fails and
  logs a password-required message, returning an empty JSON object. Pass the
  same password with `ani::loadConfig("mypass", path)` to decrypt it; a wrong password
  also fails.
- Use `ani::loadConfig("mypass", "/path/to/config.json")` for a custom encrypted file
  and `ani::loadConfig(nullptr, "/path/to/config.json")` for a custom plain file.

The old boolean save overload and zero-argument load overload remain only for
source compatibility with the default path and legacy `ANI1` fixed-key files; do
not use them in new code. That legacy key is compiled into the binary, so `ANI1`
is obfuscation rather than secret storage; `ANI2` depends on the password you
supply.

Writes use a temporary file and rename; failures are logged rather than thrown.
A failed load returns an empty object when the file is missing, invalid or cannot
be decrypted.

```cpp
nlohmann::json data;
data["name"] = name;
data["speed"] = speed;

ani::saveConfig(data, "/data/local/tmp/settings.json", nullptr);
nlohmann::json plain = ani::loadConfig(nullptr, "/data/local/tmp/settings.json");

ani::saveConfig(data, "/data/local/tmp/settings.json", "mypass");
nlohmann::json secure = ani::loadConfig("mypass", "/data/local/tmp/settings.json");
nlohmann::json needsPassword = ani::loadConfig(nullptr, "/data/local/tmp/settings.json");
```

### 5.6 Notifications, toggles and wheels

Include `ani/ui/notify.h` for toasts (this selects `libs/imgui-notify`):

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

`NotifyType::Success` is the default. Use the enum names instead of numeric
literals. `NotifyType` stays at global scope, while `ani::notify()` lives in
`namespace ani` (an `ani::ui::notify` forwarding helper also exists). The engine
renders the toast queue after `ui_main()` when `ANI_FEATURE_NOTIFY` is enabled;
do not render notifications yourself.

```cpp
ani::notify("Config saved");                          // NotifyType::Success
ani::notify("File not found", NotifyType::Error, 5000);
```

Include `ani/ui/toggle.h` for the animated toggle from `imgui-toggle`
(selected by that header):

```cpp
#include "ani/ui/toggle.h"

bool on = false;
ani::ui::toggle("Touch through", &on);
```

Use `ani::ui::toggle()` rather than calling `ImGui::Toggle` directly. It
forwards the size, flags, animation-duration, rounding and
`ImGuiToggleConfig` overloads, and all bundled examples and mode menus use it.

Include `ani/ui/wheel.h` for drag wheels from `imgui-wheels` (selected by that
header). The helpers wrap `ImGuiWheels::WheelFloat`/`WheelInt` with automatic
default sizes when the explicit `ImVec2 size` has a zero or negative edge:

```cpp
#include "ani/ui/wheel.h"

namespace ani::ui {
ImVec2 aniWheelDefaultSize(bool vertical);
bool wheelFloat(const char *label, float *v, float v_min, float v_max,
                ImVec2 size, const char *format = "%.2f",
                float speed = 1.0f, bool invert_colors = false,
                ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal);
bool wheelFloatHorizontal(const char *label, float *v, float v_min, float v_max,
                          const char *format = "%.2f", float speed = 1.0f,
                          bool invert_colors = false);
bool wheelFloatVertical(const char *label, float *v, float v_min, float v_max,
                        const char *format = "%.2f", float speed = 1.0f,
                        bool invert_colors = false);
bool wheelInt(const char *label, int *v, int v_min, int v_max,
              ImVec2 size, const char *format = "%d",
              float speed = 1.0f, bool invert_colors = false,
              ImGuiWheels::WheelOrientation orientation = ImGuiWheels::Horizontal);
bool wheelIntHorizontal(const char *label, int *v, int v_min, int v_max,
                        const char *format = "%d", float speed = 1.0f,
                        bool invert_colors = false);
bool wheelIntVertical(const char *label, int *v, int v_min, int v_max,
                      const char *format = "%d", float speed = 1.0f,
                      bool invert_colors = false);
}
```

The `wheelFloat`/`wheelInt` overloads without a size use the horizontal default;
use `wheelFloatVertical`/`wheelIntVertical` for tall wheels or pass an explicit
size and orientation. Each helper returns `true` while dragging changes the
value:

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

### 5.7 Terminal input and output

```cpp
std::string ani::readTerminal();
bool ani::readTerminal(std::string &line);
void ani::writeTerminal(const std::string &text);
void ani::writeTerminal(const char *text);
```

These functions use the real process terminal, never an ImGui window.

- `ani::readTerminal()` polls stdin without blocking.
- `ani::readTerminal(std::string &line)` returns `true` when a complete line was read.
  Use this overload if an empty line must be distinguished from "no line yet".
- `ani::writeTerminal()` appends a newline and flushes stdout.

```cpp
std::string line;
while (ani::readTerminal(line)) {
    ani::writeTerminal("echo: " + line);
}
```

See [Terminal input, output and logs](#6-terminal-input-output-and-logs).

### 5.8 Images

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
    Viewer(const std::string &path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    bool load();
    void reload();
    void show(bool visible = true); // true/omitted: show; false: hide (exit)
    void hide();
    void close();
    void draw();
    void setSize(float height, float width);
    bool visible() const;
    bool loaded() const;
    bool separateWindow() const;
    const std::string &path() const;
    const char *error() const;
};
}
```

`ani::showImage()` draws a PNG or JPEG. The `separateWindow` flag chooses the mode:

- `false` (default): draw **inline** inside the current ImGui window. Call
  `ani::showImage(..., false)` every frame while the image should be visible.
- `true`: open a persistent, auto-sized window titled `Image <file name>` with
  titlebar minimize/collapse and close buttons. The engine draws registered
  windows after `ui_main()`, so a single call from a button-click block is
  enough. Closing hides the window even if `ani::showImage()` is called every frame;
  `ani::hideImage(path)` and `ani::closeImage(path)` turn a free-function image off.

The class form keeps state per object. `show()` shows the viewer; `show(false)`
or `hide()` turns it off; `close()` also drops the error/loading state. For a
separate window `show()` registers with the engine and persists; for an inline
viewer `show()`/`draw()` draws immediately and must be called every frame.

```cpp
static std::unique_ptr<ani::image::Viewer> img;

if (ImGui::Button("Open image")) {
    if (!img) {
        img = std::make_unique<ani::image::Viewer>("sample.jpg", 160.0f, 0.0f, true);
    }
    img->show();
}
if (ImGui::Button("Hide image")) {
    img->show(false); // or img->hide()
}
```

- `height` and `width` are in pixels.
- Both zero: native image size.
- One zero: preserve aspect ratio from the other dimension.
- Both nonzero: exact size.

The `path` meaning depends on the build:

| Build | Where the image comes from | Lookup / error behaviour |
| --- | --- | --- |
| CMake (`ANI_HAS_EMBEDDED_IMAGES` defined) | Embedded bytes from `assets/images/` first, runtime file fallback | Accepts the full build path, a suffix on a directory boundary, or the file name in the embedded table; if unmatched, opens `path` as a runtime PNG/JPEG file. A miss shows `not found: <name>`; invalid data shows `cannot decode: <name>`. |
| AIDE Plus / ndk-build (macro undefined) | A PNG/JPEG file on disk at runtime | `path` is an absolute path or a path relative to the process working directory. An empty/missing/unreadable file shows `not found: <name>`; an unsupported or corrupt file shows `cannot decode: <name>`. |

On success the info line ends in `embedded` (CMake) or `file` (AIDE), for
example `128x128 embedded` or `128x128 file`. Only PNG and JPEG are supported in
both modes. Relative runtime paths are resolved against the process working
directory, not the executable directory: either change to the image folder
before launching or pass an absolute path. Cached textures are released when the
surface is recreated (`ani::blockSS()` or a display size/rotation change), after
which images reload on the next draw.

See [Images and video](#8-images-and-video) for both flows.

### 5.9 HTTP and HTTPS

```cpp
ani::http::Response ani::http::get(url, headers = {});
ani::http::Response ani::http::post(url, body, headers = {});
ani::http::Response ani::http::put(url, body, headers = {});
ani::http::Response ani::http::patch(url, body, headers = {});
ani::http::Response ani::http::del(url, headers = {});
ani::http::Response ani::http::head(url, headers = {});
ani::http::Response ani::http::request(method, url, body = {},
                                       headers = {}, timeout_ms = 10000);
ani::async::Task<ani::http::Response>
    ani::http::getAsync(url, headers = {});
ani::async::Task<ani::http::Response>
    ani::http::postAsync(url, body, headers = {});
ani::async::Task<ani::http::Response>
    ani::http::putAsync(url, body, headers = {});
ani::async::Task<ani::http::Response>
    ani::http::patchAsync(url, body, headers = {});
ani::async::Task<ani::http::Response>
    ani::http::delAsync(url, headers = {});
ani::async::Task<ani::http::Response>
    ani::http::headAsync(url, headers = {});
```

`ani::http::Headers` is `std::map<std::string, std::string>`. Responses use
lower-case header keys.

| `Response` member | Type | Meaning |
| --- | --- | --- |
| `status` | `int` | HTTP status, `0` if the request failed |
| `headers` | `Headers` | lower-case response headers |
| `body` | `std::string` | raw response body |
| `error` | `std::string` | connection/TLS/parse error text, empty when none was recorded |
| `ok()` | `bool` | `status >= 200 && status < 300` |
| `json()` | `nlohmann::json` | parsed body, or `{}` if parsing fails |

```cpp
ani::http::Response r =
    ani::http::get("https://httpbin.org/anything", {{"Accept", "application/json"}});
if (!r.error.empty()) {
    ani::LOGE("request failed: %s", r.error.c_str());
} else {
    ani::LOGI("HTTP %d, %zu bytes", r.status, r.body.size());
    nlohmann::json data = r.json();
}
```

`r.json()` does not throw when the body is not valid JSON; it returns an empty
object, so use `r.body` if you need the raw response. Check both `r.error` and
`r.ok()` (or `r.status`) for success.

For background work, retain a task in frame state and take its result once it
is ready:

```cpp
static ani::async::Task<ani::http::Response> task;

if (ImGui::Button("GET async")) {
    task = ani::http::getAsync("https://httpbin.org/anything");
}
if (task.ready()) {
    ani::http::Response response;
    if (task.take(response)) {
        // handle response on the render/main thread
    }
    task.reset();
}

// Callback overload: callback is queued onto the render/main thread.
ani::http::getAsync("https://httpbin.org/anything",
                    [](ani::http::Response response) {
                        // handle response
                    });
```

See [HTTPS and certificates](#7-https-and-certificates).

HTTPS is real TLS, not a placeholder. See [HTTPS and certificates](#7-https-and-certificates).

### 5.10 Memory patches

```cpp
namespace KittyMemoryEx {
KittyMemoryMgr &mem();
MemoryPatch asmPatch(uintptr_t address, const std::string &asm_code);
MemoryPatch hexPatch(uintptr_t address, const std::string &hex);
MemoryPatch bytesPatch(uintptr_t address, const void *data, size_t size);
bool patchWithAsm(uintptr_t address, const std::string &asm_code);
}
```

Example flow:

```cpp
#include "ani/ui/notify.h"

MemoryPatch patch = KittyMemoryEx::asmPatch(address, "mov x0, #0\nret");
if (patch.isValid() && patch.Modify()) {
    ani::notify("patched", NotifyType::Success);
}
```

`patchWithAsm()` assembles with Keystone and applies the patch in one call.
`KittyMemoryEx::mem()` returns the shared `KittyMemoryMgr&` for the current
process. It is initialized lazily once with `getpid()`, `EK_MEM_OP_SYSCALL`
(`process_vm_readv`/`process_vm_writev`) and memory-patch support enabled, and
logs `KittyMemoryEx initialized for pid <pid>` through the engine log. The
patch helpers above use it internally; call it directly when you need the
manager for your own reads or ELF scanning. `MemoryPatch` is the KittyMemoryEx
class, not namespaced. `isValid()`, `get_PatchSize()`, `get_TargetAddress()`,
`Modify()`, `Restore()`, `get_CurrBytes()`, `get_OrigBytes()`,
`get_PatchBytes()` are available.

Assembly helpers use Keystone. Its public headers and the prebuilt archives for
all four ABIs are committed in `libs/keystone`, and both CMake and AIDE
(ndk-build) link the archive for the target ABI. There is no source build and
no `kNO_KEYSTONE` fallback, so `patchWithAsm()` and `asmPatch()` work out of
the box. `14_memory_hex_bytes.cpp` patches a live variable in the process so
you can experiment safely without assembly.

### 5.11 Keyboard helpers

```cpp
namespace ani {
void virtualKeyboard();
void keyboardTap(float x, float y);
void keyboardMove(float x, float y);
void keyboardRelease();
}
```

`virtualKeyboard()` is called by the engine after `ui_main()`; you do not need to
call it. While a text widget is active (`io.WantTextInput`), the engine draws an
on-screen keyboard at the bottom of the surface on the foreground draw list. It
opens automatically when you tap inside an `InputText`, `InputInt`, `InputFloat`
or multiline text field; tapping only the label does not focus the field. A
physical keyboard is mapped independently from evdev, so both input methods work
at the same time.

The on-screen keyboard has four rows:

1. Letters (`qwerty...`) or numbers (`1234567890` when `?123` is active).
2. Home-row letters or symbols.
3. Bottom-row letters or symbols.
4. `?123`, `Shift`, `<`, `>`, `space`, backspace and `Enter`.

The `?123` key toggles between the letter page and the symbol/number page. The
`Shift` key toggles uppercase letters on the letter page and shifted symbols on
the symbol page; it highlights while active and resets after a character or a
layout switch. `<` and `>` move the text cursor, `space` inserts a space,
`Enter` confirms, and the backspace key is labelled with a backspace icon.
Holding on-screen backspace deletes immediately, waits 450 ms, then deletes
again every 35 ms until the finger is released or moves off the key; moving
away cancels the repeat immediately.

`keyboardTap()`, `keyboardMove()` and `keyboardRelease()` feed the keyboard's
touch state and are normally called by the input path. Physical keyboards are
mapped from evdev separately: Linux key codes become ImGui keys and characters,
with left/right Shift tracked per device for uppercase letters and shifted
symbols (for example `!@#$%^&*()` and `_+{}`). Function keys and arbitrary
international layouts are not mapped. Known limits: no cursor-drag selection,
no clipboard, no IME composition.

### 5.12 Unity IL2CPP heap scanner (`unityscan`)

`ani/memory.h` includes the in-tree `unityscan` library (metadata in
`libs/unityscan/unityscan.txt`, dependency `kittymemoryex`). It is an external
scanner and method invoker for Unity IL2CPP games on rooted devices. It
resolves a class name to its `Il2CppClass*`, scans readable/writable heap
mappings for live objects whose first pointer is that class pointer, and calls
`libil2cpp.so` API functions in the target via ptrace to invoke managed methods,
create strings/arrays, resolve icalls and read static fields.

```cpp
#include "ani/memory.h"
```

#### How the scan works

1. Read every readable `global-metadata.dat` mapping in fixed-size chunks and
   collect the addresses of exact NUL-terminated class-name strings. If no
   such mapping exists, `unityscan` locates the metadata magic header in a
   writable or anonymous heap mapping instead. Metadata is never copied whole.
2. Scan writable heap mappings once for a pointer to any candidate string,
   checking anonymous mappings largest first. A hit at `A` is a candidate
   `Il2CppClass*` at `A - 0x10`; `unityscan` validates `name`, `namespaze`,
   the `byval_arg`/`this_arg` type fields (any matching valid IL2CPP type kind:
   `0x12` class, `0x11` value type, `0x0e` string, primitives, arrays, enums)
   and the `image` pointer. The scan stops at the first valid class, so
   `findClass()` also resolves types such as `System.String`, `System.Int32`
   and `UnityEngine.Mathf` for the method and array APIs.
3. Scan writable heap mappings in 64 KiB chunks for the class pointer. A hit
   is an object pointer whose first qword is the class pointer. `unityscan`
   also rejects candidates with a non-zero object monitor at `+0x8` and calls
   the optional `validate` callback. `findObject()` stops at the first accepted
   object; `findObjects()` returns all matches in address order.
4. Read static fields from `ClassInfo::staticFields + offset`; read instance
   fields from `object + offset`, or use `getStaticField<T>()` to let IL2CPP
   resolve the field by name.

Class and object addresses are only valid for the current launch. Call
`findClass()` once and cache its result, then reuse `ClassInfo::klass` with
`findObjects(klass, ...)` and `findMethod(klass, ...)` instead of repeating the
class lookup. Class lookup stops at the first validated match; full object
scans still walk the writable heap in 64 KiB chunks and can take around a
second on large games, so run them on a button or a timer, not every frame.

#### `ClassInfo` and `Scanner`

| Member | Meaning |
| --- | --- |
| `klass` | `Il2CppClass*` |
| `image` | assembly image pointer |
| `parent`, `parentName` | parent class pointer and name |
| `staticFields` | static field block; add the field offset from `dump.cs` |
| `instanceSize` | object size in bytes |
| `name`, `nameSpace` | class name and namespace |

| Function | Purpose |
| --- | --- |
| `Scanner(memory, pid)` | create a scanner and load `/proc/<pid>/maps` |
| `valid()` | true when the process and maps are usable |
| `pid()` | scanned process id |
| `refresh()` | reload maps and clear cached symbols/icalls/thread state |
| `findClass(name, nameSpace = "")` | resolve a class/struct/primitive/string type to `ClassInfo` |
| `findObjects(name, nameSpace = "", validate = {})` | find class then return object pointers |
| `findObjects(klass, validate = {})` | return object pointers for a cached class pointer |
| `findObject(...)` | first matching object pointer, or `0` |
| `findMetadataStrings(name)` | raw addresses of the class-name string in metadata |
| `read<T>(address, fallback = T{})` | read a value; returns `fallback` on failure |
| `readValue<T>(address, value)` | read into `value`; returns success as `bool` |
| `write<T>(address, value)` | write a value; returns success as `bool` |
| `readableAddr(address)` | true when `address` is inside a readable mapping |
| `findMethod(klass, name, argc = -1)` | resolve a method by name; `argc = -1` matches any overload via method iteration |
| `findMethod(klass, name, paramTypes)` | resolve an overload by parameter type names (full or short names) |
| `resolveIcall(name)` | resolve `il2cpp_resolve_icall(name)`; result cached until `refresh()` |
| `allocRemote(size)` / `freeRemote(address)` | allocate/free native memory in the target with `il2cpp_alloc`/`il2cpp_free` |
| `makeValueArg<T>(value)` | allocate target memory holding a value type and return its address for `invoke()` |
| `newString(value)` | create a managed `System.String` in the target (`il2cpp_string_new`) |
| `newArray(elementClass, length)` | create a managed array in the target (`il2cpp_array_new`) |
| `invoke(method, obj, args, result)` | invoke with exact `params` values; typed value/reference result or raw `uintptr_t` object pointer |
| `invoke(method, obj, result)` | no-argument overload |
| `invokeVoid(method, obj, args = {})` | invoke and ignore the result; exceptions still return `false` |
| `unbox<T>(object, result)` | read a trivially copyable value from a boxed object |
| `readArray<T>(array)` | read an `Il2CppArray` length and contiguous element data |
| `isAliveObject(obj)` | true when a managed `UnityEngine.Object` has a non-null `m_CachedPtr` (`+0x10` on 64-bit, `+0x08` on 32-bit) |
| `readList<T>(listObj)` | read a `System.Collections.Generic.List<T>` using `_size` (pointer-size-aware `_items`/`_size`/array data offsets) |
| `readListSize(listObj, fallback = -1)` | read only `List<T>._size`; returns `fallback` on an invalid list pointer |
| `isValidList(listObj)` | true when a readable List has `0 <= _size <= 512` and a readable backing array when non-empty |
| `readString(string)` | read an `Il2CppString` as ASCII with non-ASCII UTF-16 units mapped to `'?'` |
| `getStaticField<T>(klass, name, result)` | read a static field by name; `T = std::string` reads a managed string field |
| `getStaticField<T>(klass, name)` | value-returning static field helper |

Free functions `unityscan::findClass(memory, pid, name, nameSpace)`,
`unityscan::findObjects(...)` and `unityscan::findObject(...)` create a temporary
`Scanner` for one call.

#### Method invocation and managed values

`libil2cpp.so` symbols are resolved once per scanner from the target ELF with
`ElfScanner::findElf("libil2cpp.so")` + `findSymbol()` and cached:
`il2cpp_runtime_invoke`, `il2cpp_object_unbox`, `il2cpp_class_get_method_from_name`,
`il2cpp_class_get_methods`, `il2cpp_resolve_icall`,
`il2cpp_class_get_field_from_name`, `il2cpp_field_static_get_value`,
`il2cpp_alloc`/`il2cpp_free`, `il2cpp_string_new`, `il2cpp_array_new`, and
best-effort `il2cpp_domain_get` + `il2cpp_thread_attach`. Calls run through
`KittyMemoryMgr::trace` ptrace remote calls; a call reuses an existing
attachment or attaches and detaches around the call, and the scanner defaults
the remote-call timeout to 5000 ms when none is set.

Argument rules for `invoke(method, obj, args, result)` match
`il2cpp_runtime_invoke`'s `void** params`: each element is the value for
`params[i]`, not a pointer to the vector element.

- **Static method:** pass `obj = 0`. **Instance method:** pass the object pointer.
- **Value type argument:** pass the target address holding the value, normally
  from `makeValueArg<T>(value)` (or `allocRemote()` + `write()`); release it
  with `freeRemote()`.
- **Reference type argument:** pass the managed object pointer directly.
- **String argument:** pass `newString("text")` (managed; do not `freeRemote`).
- **Array argument:** pass `newArray(elementClass, length)` (managed; do not
  `freeRemote`). `elementClass` is the element `Il2CppClass*` from
  `findClass()`, not the array class.
- **`invoke<T>` return:** value-type returns are unboxed into trivially
  copyable `T` through `unbox<T>()` (`il2cpp_object_unbox`, fallback data
  offset `+0x10` on arm64 / `+0x08` arm32); reference returns support
  `std::string`, pointers, `uintptr_t` and `intptr_t`. The raw `uintptr_t`
  overload returns the raw object pointer. Any non-null IL2CPP exception or a
  null result when one is expected returns `false`.
- **`invokeVoid`** ignores the returned pointer but still returns `false` on an
  exception or remote-call failure.
- **`unbox<T>`**, **`readArray<T>`** (length at `+0x18`/`+0x10`, data at
  `+0x20`/`+0x10` for 64/32-bit; rejects `length <= 0` or `> 100000`), and
  **`readString`** (length at `+0x10`/`+0x08`, UTF-16 chars at `+0x14`/`+0x0C`;
  rejects `<= 0` or `> 4096`, maps non-ASCII to `'?'`).
- **`readList<T>`** reads a `System.Collections.Generic.List<T>` through its
  `_items` pointer at `+0x10`/`+0x08` and `_size` at `+0x18`/`+0x0C`
  (64/32-bit), then reads `_size` elements from the backing array's data at
  `+0x20`/`+0x10`. It respects `_size` instead of capacity, returns an empty
  vector for invalid addresses or sizes `<= 0`/`> 100000`, and requires a
  trivially copyable `T`. **`readListSize`** reads only `_size` (with a
  configurable fallback), and **`isValidList`** validates a readable list with
  `0 <= _size <= 512` plus a readable backing array when non-empty.
  **`isAliveObject`** returns true when a managed `UnityEngine.Object` has a
  non-null `m_CachedPtr` at `+0x10`/`+0x08` (64/32-bit), so destroyed Unity
  objects can be skipped safely before reading fields.

```cpp
uintptr_t list = scanner.read<uintptr_t>(registry + 0x28, 0);
if (scanner.isValidList(list)) {
    std::vector<uintptr_t> items = scanner.readList<uintptr_t>(list);
    int size = scanner.readListSize(list);
    for (uintptr_t obj : items) {
        if (!scanner.isAliveObject(obj)) continue;
        // read fields from the live object
    }
}
```

```cpp
// Static value/string return and overload resolution
auto app = scanner.findClass("Application", "UnityEngine");
auto mathf = scanner.findClass("Mathf", "UnityEngine");
auto strClass = scanner.findClass("String", "System");

uintptr_t getVersion = scanner.findMethod(app.klass, "get_version", 0);
std::string version;
if (scanner.invoke(getVersion, 0, version)) { /* "7.22.0" etc. */ }

uintptr_t absFloat = scanner.findMethod(mathf.klass, "Abs", {"float"});
uintptr_t arg = scanner.makeValueArg<float>(-2.5f);
float value = 0.0f;
bool ok = scanner.invoke(absFloat, 0, {arg}, value); // 2.5f
scanner.freeRemote(arg);

// Managed string, instance method and exception checking
uintptr_t text = scanner.newString("Hello");
uintptr_t toUpper = scanner.findMethod(strClass.klass, "ToUpper", 0);
std::string upper;
scanner.invoke(toUpper, text, upper);                  // "HELLO"

uintptr_t parseInt = scanner.findMethod(
    scanner.findClass("Int32", "System").klass, "Parse", {"string"});
int number = 0;
bool parseOk = scanner.invoke(parseInt, 0, {scanner.newString("123")}, number);
// "not a number" -> runtime exception -> false (invokeVoid also false)

// Static field by name, and managed array reading
float epsilon = 0.0f;
scanner.getStaticField<float>(mathf.klass, "Epsilon", epsilon);
uintptr_t chars = 0;
uintptr_t toCharArray = scanner.findMethod(strClass.klass, "ToCharArray", 0);
if (scanner.invoke(toCharArray, text, chars))
    std::vector<uint16_t> data = scanner.readArray<uint16_t>(chars);
```

For a complete external attach/read demo, the example below attaches to a game
process, reads the static `Variables.playerMoney` field, and counts objects of
class `AI` when you press **Scan**:

```cpp
#include "ani/ui.h"
#include "ani/memory.h"

static KittyMemoryMgr s_mem;
static unityscan::Scanner *s_scanner = nullptr;
static bool s_attached = false;

static void attachGame() {
    pid_t pid = KittyMemoryEx::getProcessID("com.example.unitygame");
    if (pid <= 0) return;
    if (!s_mem.initialize(pid, EK_MEM_OP_SYSCALL, true)) return;
    s_scanner = new unityscan::Scanner(s_mem, pid);
    s_attached = s_scanner->valid();
}

void ui_main() {
    if (!s_attached) attachGame();

    ImGui::Begin("unityscan demo");
    if (!s_attached || !s_scanner) {
        ImGui::Text("Game not attached");
        ImGui::End();
        return;
    }

    static int money = 0;
    if (ImGui::Button("Scan")) {
        unityscan::ClassInfo vars = s_scanner->findClass("Variables");
        if (vars.staticFields) {
            money = s_scanner->read<int>(vars.staticFields + 0xC);
        }

        unityscan::ClassInfo ai = s_scanner->findClass("AI");
        std::vector<uintptr_t> objects = s_scanner->findObjects(ai.klass);
        ImGui::Text("AI objects: %zu", objects.size());
    }
    ImGui::Text("money: %d", money);
    if (ImGui::Button("Exit")) ani::requestExit();
    ImGui::End();
}
```

`examples/21_unityscan_scanner.cpp` packages the attach/scan/read workflow and
the method/value APIs in a standalone menu (AIDE project
`AIDE/jni/example/21_unityscan_scanner`): attach by process name or PID,
refresh maps, resolve a class, inspect matching metadata strings, scan the
first or all objects with an optional field validator, and read/write static
and instance `int32` fields at an editable hex offset. Collapsible sections
also exercise `findMethod()` by argc or parameter types, `invoke<T>()` for
`string`/`int32`, raw boxed returns plus `unbox<float>()`, `invokeVoid()`, a
one-float value argument built with `makeValueArg()` and released with
`freeRemote()`, `getStaticField<float>()`/`getStaticField<std::string>()`,
`newString()`/`readString()`, `newArray()`/`readArray<int32_t>()`, and
`resolveIcall()`. The collapsible **unityscan API used by this demo** panel
lists the exact scanner calls behind each control.

For a gameplay-valid count, pass a `validate` callback and inspect fields with
`read<T>()`. For example, a filter for hostile, spawned, alive `AI` objects
reads `spawned` (bool), `factionNum` (int; `1` is friendly, `2`/`3` are hostile)
and `CharacterDamage.hitPoints` (float). Some games also expose an
`NPCRegistry.Npcs` `List<AI>` whose `_size` is the game's own NPC count. A player
object can own an `AI` component too, so exclude the player component when
counting enemies.

#### Limits

- **Unity IL2CPP only.** The `Il2CppClass` and IL2CPP API layouts are specific
  to IL2CPP; Mono Unity, Unreal and other engines need different logic.
- **Root required.** Reading another process's maps and memory and making
  ptrace remote calls need root or equivalent ptrace permissions; some
  anti-cheat/SELinux configurations may still block attachment.
- **Class and method must be loaded.** A class pointer can be found only after
  the game has loaded it, and code stripping can omit unused managed methods
  from metadata. Object instances exist only while alive in memory; a main
  menu may have the class but zero live instances or no `Time` class yet.
- **Static classes have no instances.** Use `ClassInfo::staticFields + offset`
  or `getStaticField()`; `findObjects()` on a static class returns nothing.
- **Possible false positives.** Heap scanning matches pointers by value; use
  `validate` and field sanity checks for reliable object lists.
- **Per-launch addresses.** ASLR changes addresses after every game launch;
  re-run `findClass()`/`findObjects()`/`findMethod()` and do not hard-code them.
- **Remote calls pause the game briefly.** `invoke*`, `findMethod`,
  `resolveIcall`, `newString`, `newArray` and `getStaticField` use ptrace and
  must stop the target thread; run them on a button/timer, not every frame.
  Keep the process attached only for short calls; keep the default timeout or
  a short timeout to avoid hangs.
- **Managed vs native lifetimes.** `newString`/`newArray` return managed GC
  objects (do not `freeRemote` them); `makeValueArg`/`allocRemote` return
  native target memory that you should `freeRemote`. Boxed value results from
  raw `invoke()` follow IL2CPP GC lifetime.
- **Invocation return limits.** Typed `invoke<T>` handles trivially copyable
  value types, `std::string`, pointers and `uintptr_t`/`intptr_t`; generic value
  types (`GENERICINST` structs) are treated as reference returns, so use raw
  `invoke()` + `unbox<T>()` if needed. `getStaticField` reads regular static
  fields (not thread-static fields) and `readString`/`readArray` enforce the
  4096-character / 100000-element bounds. Exceptions return `false` without
  exposing managed exception details.

### 5.13 Video player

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
    Player(const std::string &path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void releaseResources();
    void draw();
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
    void setSize(float height, float width);
    bool visible() const;
    bool opened() const;
    bool playing() const;
    bool separateWindow() const;
    bool audioEnabled() const;
    bool hasAudio() const;
    double position() const;
    double duration() const;
    const std::string &path() const;
    const char *error() const;
};
}
```

MP4 playback uses Android's platform decoder (`MediaExtractor` + `MediaCodec`
from `libmediandk`), not FFmpeg. When a supported audio track exists, a second
`MediaCodec` decodes PCM and OpenSL ES (`libOpenSLES`) plays it. A missing or
unsupported audio track leaves the video-only player usable and reports the
reason; H.264 inside MP4 is the safest video combination. `MediaExtractor` needs
a file path, so CMake builds embed `assets/videos/*.mp4` and materialize the
bytes to a temporary file on first use (`$TMPDIR`, executable directory, `/tmp`
or `.`); AIDE builds read runtime files directly.

- `ani::showVideo(..., false)` draws inline inside the current ImGui window every time
  it is called; call it every frame. `ani::showVideo(..., true)` opens a separate
  persistent window with titlebar minimize/collapse and close buttons; one call
  from a button click is enough. Closing hides the window even if `ani::showVideo()`
  is called every frame.
- Video drawing is capped to `ani::kMaxVideoWidth` (400 px) and
  `ani::kMaxVideoHeight` (300 px) while preserving aspect ratio, so `0`/`0`
  dimensions or large explicit sizes still open a compact window. Frames are
  converted directly to that capped size with precomputed YUV tables and
  coordinate maps, and frame buffers are reused, reducing CPU work and texture
  uploads for large or high-resolution files.
- Existing readable regular runtime files are preferred automatically. Prefix
  with `file:` or `path:` to force runtime lookup, or `asset:` or `embedded:` to
  force embedded lookup. `ani::showVideoFile(path, ...)` is a convenience wrapper
  that forces runtime lookup and works with both build systems.
- `ani::hideVideo()`/`ani::closeVideo()` match the normalized source path across inline
  and separate-window instances. Inline and separate views can coexist. A
  separate window closes from its titlebar close button (minimize/collapse stays
  in the titlebar), `ani::hideVideo()` or `ani::closeVideo()`.
- Every view has **Play/Pause**, **-10s**, **+10s** and **Audio ON/OFF** controls.
  The class methods `audioOn()` and `audioOff()` toggle audio programmatically;
  `audioEnabled()` and `hasAudio()` report its state/capability. OpenSL playback
  follows video play/pause; seeking flushes and repositions the audio decoder.
- Seeking uses `AMediaExtractor_seekTo(..., PREVIOUS_SYNC)` and decodes forward
  to the requested timestamp, so `±10s` is approximate and keyframe-limited.
- `video::Player::seekBy(seconds)` and `seekTo(seconds)` expose the same logic
  to C++. `close()` releases the decoder and GL texture; `hide()` only hides.

The info line shows `mm:ss / mm:ss`, frame size and `playing`/`paused`. Errors
identify missing runtime files (`video file not found`), missing embedded assets
(`not embedded`), missing auto-detected sources (`not found`) or decoder failures
such as `no decoder for <mime>` / `unsupported video frame format`. See
[Images and video](#8-images-and-video) for both build flows.

To keep large clips responsive, `height`/`width` (and a fixed 1280-edge /
1280x720 pixel cap) set the converted RGBA frame size, so YUV-to-RGBA conversion
downscales directly instead of uploading full-resolution frames. Each frame
decodes at most two pending buffers, drops stale frames behind the current
playback position, and skips CPU conversion while seeking past earlier frames.
CMake skips embedding any MP4 larger than `ANI_VIDEO_MAX_BYTES` (default 16 MiB
= 16,777,216 bytes) with a warning; larger MP4s are never embedded. Raising
`ANI_VIDEO_MAX_BYTES` grows the binary. Runtime files are not subject to the
embed cap, but large runtime clips are not guaranteed to render smoothly: files
much larger than 16 MiB, high-resolution or high-bitrate videos may
lag/stutter, drop frames, exhaust decoder/memory resources, or fail to
open/render depending on the device. Keep runtime clips reasonably encoded
(H.264/AAC MP4, moderate resolution/bitrate); the 1280-edge / 1280x720 limit
only caps converted frames, not input bitrate or file size.

### 5.14 Audio player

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
    Player(const std::string &path, bool separateWindow = true);
    ~Player();
    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void releaseResources();
    void draw();
    void update();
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
    void update();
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

`audio.h` is an audio-only helper separate from video and supports **MP3 only**
(`audio/mpeg` or `audio/mp3` detected with `MediaExtractor`). A platform
`MediaCodec` decodes PCM and an OpenSL ES buffer queue plays it. CMake embeds
`assets/audio/*.mp3` through `cmake/embed_audio.cmake` up to
`ANI_AUDIO_MAX_BYTES` (default 16 MiB, larger files are skipped with a warning
and loaded as runtime files) and materializes embedded bytes to a temp file;
`path` can be a runtime file, a basename under `assets/audio/`, or an embedded
asset name such as `Lana-Del-Rey.mp3`. Existing readable runtime files are
preferred; `file:`/`path:` force runtime lookup and `asset:`/`embedded:` force
embedded lookup. AIDE reads runtime files only. MP4/AAC and streaming are
rejected. Each view shows position/duration and controls **Play/Pause**,
**-10s**, **+10s** and **Audio ON/OFF**. Play/Pause pauses or resumes the
OpenSL ES queue while keeping the decoder/output open; OFF releases the decoder
and OpenSL ES resources, and ON reopens the file and restarts from the
beginning. Seeking repositions `MediaExtractor` (`SEEK_CLOSEST_SYNC`), flushes
the audio codec and resets the OpenSL ES queue to continue from the new
position (MP3-frame approximate); the same controls are exposed through
`pause()`, `resume()`, `paused()`, `seekBy(seconds)` and `seekTo(seconds)`.
The default `separateWindow = true` opens a persistent window with titlebar
minimize/collapse and close buttons; closing hides it even if `ani::showAudio()` is
called every frame. `ani::showAudio(path, false)` draws inline every time it is
called. `ani::showAudio()`/`ani::hideAudio()`/`ani::closeAudio()` manage the shared instances,
while `ani::audio::Player` exposes the same state per object. Surface
recreation releases decoder and audio output resources.

### 5.15 Fonts and languages (`font`)

`ani/font.h` exposes a lazy font registry using six bundled Noto fonts in
`assets/fonts/` (about 20 MB total, SIL OFL 1.1; license in
`assets/fonts/OFL.txt`) and the root `FontList.txt` registry. CMake embeds only
the fonts selected by literal calls; AIDE loads them at runtime.

```cpp
#include "ani/font.h"
#include "ani/ui.h"

bool init();              // optional; get() also initializes lazily
ImFont *get(const char *name);
```

| Function | Arguments | Returns | Description |
| --- | --- | --- | --- |
| `ani::font::init()` | none | `bool` | Optional idempotent initialization; returns `false` only when no ImGui context exists. |
| `ani::font::get(name)` | case-insensitive `FontList.txt` name, alias, file name/stem, or a path containing `/` | `ImFont*` or `nullptr` | Lazily adds and caches a font for the current ImGui context, or returns `nullptr` if unavailable. |

Use the returned pointer with `ImGui::PushFont(f, 0.0f)` to keep the current
font size (or pass an explicit size) and `ImGui::PopFont()` afterward. Fonts
are added on demand after the OpenGL backend has enabled ImGui's dynamic
texture support, so never call `ImFontAtlas::Build()` yourself. The cache is
reset on engine/font initialization or when a font cache reset is explicitly
requested.

| Alias | File | Face |
| --- | --- | --- |
| `latin`, `cyrillic`, `russian`, `turkish` | `NotoSans-Regular.ttf` | 0 |
| `bangla`, `bengali` | `NotoSansBengali-Regular.ttf` | 0 |
| `hindi`, `devanagari` | `NotoSansDevanagari-Regular.ttf` | 0 |
| `arabic` | `NotoSansArabic-Regular.ttf` | 0 |
| `urdu` | `NotoNastaliqUrdu-Regular.ttf` | 0 |
| `cjk`, `japanese` | `NotoSansCJK-Regular.ttc` | 0 (JP) |
| `korean` | `NotoSansCJK-Regular.ttc` | 1 (KR) |
| `chinese` | `NotoSansCJK-Regular.ttc` | 2 (SC) |

**FontList.txt registry.** The project-root `FontList.txt` is the
human-editable name-to-file registry:

```text
# name = path relative to the project root
latin = assets/fonts/NotoSans-Regular.ttf
bangla = assets/fonts/NotoSansBengali-Regular.ttf
myfont = assets/fonts/myfont.ttf
```

Blank lines and lines starting with `#` are ignored; values may be quoted.
`make font-add`, `make font-rename` and `make font-remove` update the registry
and files together. Runtime lookup trims and lowercases the requested name and:

- tries an embedded blob first in CMake builds (`ANI_HAS_EMBEDDED_FONTS`), then
  falls back to runtime lookup;
- opens names containing `/` directly when readable, otherwise resolves them
  like a listed path;
- resolves a `FontList.txt` value against the candidate roots: the compile-time
  project root (`ANI_PROJECT_ROOT_PATH`), the current working directory, the
  executable directory and up to eight ancestors, and `/data/local/tmp`.
  Absolute paths are accepted; `assets/fonts/...` and `assets/font/...` are
  interchangeable aliases, and a case-insensitive basename/stem match in those
  font directories is used as a fallback;
- matches built-in aliases, custom file names or stems (`myfont`,
  `myfont.ttf`) case-insensitively in `assets/fonts/`, `assets/font/`,
  `fonts/`, `/data/local/tmp/assets/fonts`, `/data/local/tmp/fonts` and
  `/system/fonts`.

**Readable sizing.** `src/ani/font.cpp` reads `head.unitsPerEm`,
`hhea.ascender` and `hhea.descender` from the TTF/OTF/TTC blob (using the
selected TTC face) before adding a font, both for embedded memory and runtime
files. When the ascender-to-descender height exceeds 1.6 em, the loader sets
`ImFontConfig::ExtraSizeScale` to `clamp(ratio / 1.15, 1.0, 2.5)`; near-Latin
fonts, including the CJK faces, keep scale `1.0`. This makes tall-metric
scripts such as Arabic and Urdu visually match Latin text instead of rendering
small. `core/imgui/imgui_draw.cpp` applies `ExtraSizeScale` once when baking
ascent/descent instead of multiplying it twice, and `src/ani/shaping.cpp` uses
`max(size, baked->Ascent - baked->Descent)` as the line height when
`ExtraSizeScale > 1` so shaped lines do not overlap. The base system font and
default `ani::font::get()` size use
`max(24, 30 * clamp(min(display.x, display.y) / 1080, 0.55, 4.0))`, giving a
readable 24 px minimum on a 720x1612 phone.

**CMake embedding.** The `font` feature is selected when the target source or
its local includes `ani/font.h` (directly or through `ani/ani.h`). Including it
compiles the font runtime layer, shaping code, HarfBuzz and bidi; targets that
omit the header compile no font code, HarfBuzz or bidi. Once selected, CMake
scans the target source and its local includes for literal
`ani::font::get("name")` calls and embeds only the needed font files.
`scripts/font_map.py` resolves each name through `FontList.txt` first, then
through the built-in alias table and `assets/fonts/`. Aliases that map to the
same file share one blob; a target with no literal calls (for example only
dynamic `get(name)` calls) embeds no font files. The generated registry and
assembly blob are `build/<abi>/generated/fonts_<target>.{cpp,S}` (examples use
`build/<abi>/examples-build/generated/`). `FontList.txt` and the font files are
build dependencies, so registry or file changes re-embed affected names on the
next build. Files larger than `ANI_FONT_MAX_BYTES` (default 32 MiB) are skipped
with a warning; dynamic names are not detected and can still be loaded at
runtime.

**AIDE runtime files.** AIDE/ndk-build does not embed fonts
(`ANI_HAS_EMBEDDED_FONTS` stays undefined and no font blob is generated).
Including `ani/font.h` (directly or through `ani/ani.h`) selects the `font`
feature and compiles and links `src/ani/font.cpp`, `src/ani/shaping.cpp`,
HarfBuzz and bidi. Both CMake (`${ANI_ROOT}`) and AIDE (`$(PROJECT_ROOT)`) pass
the project root as `-DANI_PROJECT_ROOT_PATH=...`, so an AIDE binary finds the
project's `FontList.txt` and `assets/fonts/` at runtime even when started from
another directory. If the project is moved or only the binary is copied, push
`FontList.txt` and `assets/fonts/` or run from a directory that contains them:

```sh
adb push FontList.txt /data/local/tmp/
adb push assets/fonts /data/local/tmp/assets/
```

The runtime reads `FontList.txt` once per process (reset on surface
recreation), so after `make font-add`, `make font-rename` or `make font-remove`
AIDE builds see the change after a restart or surface recreation without a
rebuild. Missing lookups log `font: not found: <name>` and return `nullptr`;
successful loads log `font: <name> embedded (...)` or
`font: <name> file <path> (face N)`.

**Adding, renaming and removing fonts.** Run `make font-add path/to/MyFont.ttf`
(optional `NAME=`, `FORCE=1`). It validates `.ttf`/`.otf`/`.ttc` and the font
header, lowercases the destination name, rejects reserved alias names, copies
the file into `assets/fonts/`, updates `FontList.txt`, and refuses to overwrite
without `FORCE=1`. `make font-rename OLD NEW` (or `OLD NAME=NEW`) moves a
custom font file and rewrites its registry entry (the old name stops working);
`make font-remove NAME` removes the entry and deletes the file only when no
other entry references it. Built-in Noto aliases and files are refused by all
three commands. Example 22 (`examples/22_font_languages.cpp`) demonstrates the
built-in aliases, language selection, and loading a runtime font by name.

> [!IMPORTANT]
> The `font` feature bundles HarfBuzz 15.2.0 and the MIT `bidi` library and
> hooks ImGui's text measure, wrap and render paths for complex-script and
> right-to-left text. Bangla, Devanagari, Arabic and Urdu conjuncts, ligatures,
> marks and bidi runs shape before drawing; plain Latin, Cyrillic and CJK stays
> on ImGui's fast path. Each alias loads one Noto source, so unsupported scripts
> use the fallback glyph, and `InputText` editing remains UTF-8 code-point based
> even though its text is shaped on screen.

### 5.16 Knobs (`ani/ui/knob.h`)

`ani/ui/knob.h` exposes the MIT `imgui-knobs` library under `ani::ui::knob` /
`ani::ui::knobInt` (selected by the header through
`libs/imgui-knobs/imgui-knobs.txt`):

```cpp
#include "ani/ui/knob.h"

float gain = 4.2f;
int quality = 6;
ani::ui::knob("Gain", &gain, 0.0f, 10.0f, 0.05f, "%.2f",
              ImGuiKnobVariant_Wiper);
ani::ui::knobInt("Quality", &quality, 1, 10, 0.1f, "%d",
                 ImGuiKnobVariant_Stepped);
```

Drag a knob up or down to change its value. `ani::ui::knob` wraps
`ImGuiKnobs::Knob` and takes the label, float pointer, min, max, step, optional
format string, variant and size/speed/angle options; `ani::ui::knobInt` wraps
`ImGuiKnobs::KnobInt` as the integer version. The common variants are
`ImGuiKnobVariant_Wiper`, `_Tick`, `_Dot`, `_Stepped`, `_WiperOnly`,
`_WiperDot` and `_Space`. Example 23 shows four variants and prints the
current values.

### 5.17 Spinners (`ani/ui/spinner.h`)

`ani/ui/spinner.h` exposes the header-only MIT `imgui-spinner` library
(`libs/imgui-spinner`: `imspinner.h`, `imspinner_bars.h`, `imspinner_dots.h`,
`imspinner_shapes.h`, `imspinner_text.h` and `imspinner_compat.h`; selected by
the header through `libs/imgui-spinner/imgui-spinner.txt`). All spinner
functions are re-exported into `ani::ui`; every `ani::ui::Spinner*` draws an
animated spinner at the current cursor and advances from `ImGui::GetTime()`, so
it needs no per-frame state of its own:

```cpp
#include "ani/ui/spinner.h"

const ImColor accent(0.42f, 0.78f, 0.98f, 1.0f);
const ImColor dim(0.24f, 0.28f, 0.38f, 1.0f);

ani::ui::SpinnerAng("ang", 24.0f, 4.0f, accent, dim, 2.8f);
ani::ui::SpinnerRainbow("rainbow", 24.0f, 4.0f, accent, 6.0f);
ani::ui::SpinnerBounceDots("bounce", 5.0f, 3.0f, accent, 2.8f, 3);
ani::ui::SpinnerMorphShape("morph", 20.0f, 4.0f, accent, 1.2f);
```

The first argument is the ImGui ID label, followed by the radius and thickness
(and colors/speed/counts where the spinner supports them). Example 24 shows a
3x3 grid of spinners and captions. `imgui-spinner` is header-only, so no
source is compiled or linked; only the include root is added.

For a simpler stateful loading row, use `ani::ui::spinner()` or
`ani::ui::loading()`:

```cpp
ani::ui::spinner("dots", ani::ui::SpinnerType::Dots, accent);
static bool s_loading = true;
ani::ui::loading("loading", &s_loading, "Working...", accent);
```

### 5.18 Search bar (`ani/ui/search.h`)

`ani/ui/search.h` exposes the MIT `imgui-search` library (`libs/imgui-search`)
through the `ani::ui::searchBar` helper and re-exports the low-level
`ImSearch::` functions into `ani::ui` (`BeginSearch`, `SearchBar`,
`SearchableItem`, `EndSearch`, and the scorer/push helpers). Including the
header also includes `<nlohmann/json.hpp>` for the JSON overload, so the
header-only `nlohmann` root is selected alongside `imgui-search`. The engine
creates the ImSearch context right after `ImGui::CreateContext()` and destroys
it before `ImGui::DestroyContext()` whenever the target selects `imgui-search`
(`imgui_search` token, `ANI_FEATURE_SEARCH` defined in both CMake and AIDE), so
applications never call `ImSearch::CreateContext()` themselves.

The high-level helper takes the display name as its first argument and either a
`std::vector<std::string>` or a `nlohmann::json` value as its second:

```cpp
#include "ani/ui/search.h"

std::vector<std::string> items = {"Alpha", "Bravo", "Charlie"};
int selected = -1;
if (ani::ui::searchBar("Filter items", items, &selected)) {
    // selected index is updated
}

nlohmann::json settings = {
    {"theme", "dark"},
    {"font_size", 18},
    {"touch_through", false},
};
std::string key;
std::string value;
if (ani::ui::searchBar("Filter settings", settings, &key, &value)) {
    // key/value selected from the JSON object
}
```

Vector/array rows display as their string value. JSON objects render one row
per property as `key : value`, search by key, and report the selected key and
value when tapped. The low-level API is still available when a custom row
layout is needed:

```cpp
if (ani::ui::BeginSearch()) {
    ani::ui::SearchBar("Filter items");
    ImGui::Separator();
    for (int i = 0; i < count; ++i) {
        ani::ui::SearchableItem(items[i], [i](const char *name) {
            if (ImGui::Selectable(name, selected == i)) {
                selected = i;
            }
        });
    }
    ani::ui::EndSearch();
}
```

`SearchBar` draws the filter field (with its clear/magnifier icons) and updates
the fuzzy match text. `SearchableItem` calls your draw callback only for items
matching the current query and hides the rest. Example 25 demonstrates both the
vector and JSON-object forms.

### 5.19 File browser (`ani/ui/filebrowser.h`)

`ani/ui/filebrowser.h` exposes the MIT `imgui-addons` FileBrowser as
`ani::ui::ImGuiFileBrowser` (selected through
`libs/imgui-filebrowser/imgui-filebrowser.txt`; its bundled `Dirent/dirent.h`
and `LICENSE` stay in the library folder):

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

The dialog is an ImGui popup, so opening the popup ID (`"Browse..."` here) and
calling `showFileDialog` with the same label every frame is enough.
`DialogMode::OPEN` selects an existing file, `SAVE` enters a new file name and
`SELECT` (with an empty `valid_types`) chooses a folder. The size argument is
the dialog's initial size; it is clamped to the display. `valid_types` is a
comma-separated list such as `".txt,.log,*.*"` (use `"*.*"` to show all files).
On success `selected_fn` holds the chosen name and `selected_path` the folder.
The dialog starts in `/storage/emulated/0`, falling back to `/sdcard` and then
the working directory, and accepts `setInitialPath("/some/dir")` before opening
to override that. The navigation bar has `<-` (back to the previous path),
`->` (forward again after going back) and clickable breadcrumb buttons; new
navigation clears the forward history. Example 26 offers Open/Save/Folder
modes, default and explicit-start-directory `ani::ui::pickFile` quick picks,
and prints the selection; the advanced dialog opens on start so it is visible in
fresh screenshots.

For the usual "button -> selected file path" flow use the helper in the same
header:

```cpp
std::string path;
if (ani::ui::pickFile("Pick image", path, ".png,.jpg,.jpeg")) {
    // path holds the selected file
}
```

`pickFile(buttonText, outPath, extensions, mode, startDir)` uses the first
argument as the customizable Browse button text (and popup title), keeps one
persistent `ani::ui::ImGuiFileBrowser` per button, opens and closes the popup
for you, and returns `true` once when a file is chosen. `extensions` is the same
comma-separated filter, `mode` is `FileDialogMode::Open` (default), `Save` or
`Folder` (which ignores the filter), and the optional final `startDir` argument
chooses the starting directory (omit it to use the `/storage/emulated/0` /
`/sdcard` default). Examples 16, 19 and 20 use it to pick a runtime image, video
or audio file while retaining manual path fields and embedded assets; the
advanced API above remains available.

### 5.20 Date pickers (`ani/ui/datepicker.h`, `ani/ui/datepicker_emarti.h`)

Two MIT date picker libraries are integrated as optional wrappers:

- `ani/ui/datepicker.h` selects `imgui-datepicker` (`ImGuiDatePicker.hpp/.cpp`)
  and exposes `ani::ui::datePicker(label, tm&, clampToBorder = false,
  itemSpacing = 130.0f)` and `ani::ui::datePickerEx(label, tm&, altFont,
  clampToBorder, itemSpacing)` (wrapping `ImGui::DatePicker`/`DatePickerEx`).
  It draws a combo-style calendar with month/year controls, weekday headers and
  a day grid, and returns `true` when the date changes. Use a hidden label such
  as `"##date"` to skip the inline text, or pass `itemSpacing = 0.0f` to place
  the combo right after the label. The bundled source is patched for POSIX
  `gmtime_r` and ImGui 1.93's two-argument `PushFont(font, size)`.
- `ani/ui/datepicker_emarti.h` selects the header-only `imgui-datepicker-emarti`
  (`DatePicker` class, exported as `ani::ui::DatePicker`): construct with
  `ani::ui::DatePicker picker("2026-12-29", 1)`, call `picker.Show()`, and read
  `picker.GetDate()`. `Show()` draws a clickable date button that opens a popup
  with year/month/day controls, weekday, Today and OK buttons. The vendored
  popup sizes its label and field columns from `ImGui::GetFontSize()` so the
  year, month and day values stay readable on high-DPI devices.

Both wrappers declare `header=` in their `.txt` metadata so including them
compiles only the selected library in CMake and AIDE.

### 5.21 Date and time widgets (`ani/ui/datetime.h`)

`ani/ui/datetime.h` is a header-only MIT widget set with no extra library:

```cpp
#include "ani/ui/datetime.h"
#include "ani/ui/toggle.h"

std::tm now = ani::ui::localNow();
bool ampm = true;
ani::ui::toggle("AM/PM", &ampm);
ani::ui::analogClock("clock", now, 230.0f,
                     IM_COL32(110, 190, 250, 255), ampm);
ani::ui::analogDate("date", now, 230.0f);
ani::ui::digitalDateTime("digital", now, !ampm);
```

- `analogClock(id, tm, diameter, accent, showAmPm = true)` draws a 60-tick clock
  with hour, minute and second hands, hour numbers and an optional AM/PM label.
- `analogDate(id, tm, diameter, accent)` draws a 31-day dial highlighting the
  current day and showing day, month name and year in the centre.
- `digitalDateTime(id, tm, use24Hour = true)` draws a two-column digital
  DATE/TIME table with weekday and long date; pass `false` for 12-hour
  `hh:mm:ss AM/PM` output.
- `formatDigitalTime(tm, out, size, use24Hour = true)` formats either
  24-hour or 12-hour AM/PM time; `formatDigitalDate`, `monthName`,
  `weekdayName` and `localNow` are also available.
- Example 27 has an AM/PM toggle that drives the analog clock label and the
  digital time at the same time.

### 5.22 Timers (`ani/timer.h`)

`ani/timer.h` is an opt-in lightweight timer header that selects the `timer`
feature (`src/ani/timer.cpp`, `ANI_FEATURE_TIMER`) in both CMake and AIDE.
Callbacks run on the main/render thread at the start of the frame, so they can
safely call `ani::notify()`, `ani::LOGI()`, `ani::swipe()` or update UI state.

```cpp
#include "ani/log.h"
#include "ani/timer.h"
#include "ani/ui/notify.h"

ani::TimerId oneShot = ani::after(3000, [] {
    ani::notify("3 seconds passed!", NotifyType::Success);
});

ani::TimerId loop = ani::every(2000, [] {
    ani::LOGI("Running every 2 seconds...");
});
ani::cancelTimer(loop);

static ani::Timer cooldown(5.0f);
if (ImGui::Button("Start")) cooldown.start();
if (cooldown.running()) {
    ImGui::Text("Remaining: %.1f s", cooldown.remaining());
    ImGui::ProgressBar(cooldown.progress());
}
```

| Function | Arguments | Returns | Description |
| --- | --- | --- | --- |
| `ani::after` | `int delay_ms`, `std::function<void()> callback` | `ani::TimerId` | Run the callback once on the main thread after the delay. |
| `ani::every` | `int interval_ms`, `std::function<void()> callback` | `ani::TimerId` | Run the callback repeatedly at the fixed interval on the main thread. |
| `ani::cancelTimer` | `TimerId id` | `bool` | Cancel a pending or repeating timer; `true` if it was active. |
| `ani::timerActive` | `TimerId id` | `bool` | Check whether a timer is still scheduled. |
| `ani::cancelAllTimers` | none | `void` | Cancel every scheduled timer. |

- `after()` and `every()` use milliseconds, matching the email API; `every()`
  clamps intervals below `1 ms` to `1 ms`. When a frame is slow, a repeating
  timer fires at most once for that frame instead of bursting missed ticks.
- `TimerId` is `std::uint64_t`; `ani::kInvalidTimer` (`0`) is returned for an
  empty callback and can be passed safely to `cancelTimer`/`timerActive`.
- Callbacks can call `cancelTimer()`, `after()` or `every()` themselves.
  Pending callbacks are cancelled automatically when the engine exits.
- `ani::Timer` is a stateful countdown helper using `steady_clock` and works
  without engine hooks: `Timer()`, `Timer(float seconds)`, `start()`,
  `start(seconds)`, `pause()`, `resume()`, `stop()`, `reset()`,
  `setDuration(seconds)`, `running()`, `paused()`, `finished()`, `duration()`,
  `elapsed()`, `remaining()` and `progress()` (`0.0` to `1.0`). `Timer` takes
  seconds, matching `Timer(5.0f)` in the API.
- The timer registry is thread-safe; `cancelAllTimers()` also runs when the
  engine loop shuts down. Example 28 shows delayed notifications, a repeating
  log loop and the progress helper.

`ani/ui/libs.h` includes every optional `ani/ui/*.h` library wrapper at once
for code that wants all of them; it is not included by the lightweight
`ani/ui.h`. It also exposes the included module list as
`ani::ui::uiModules()` and `ani::ui::libs()`, both returning
`const std::vector<ani::ui::UiModule> &` with `name` and `header` fields.

### 5.23 System volume (`ani/volume.h`)

`ani/volume.h` is an opt-in lightweight header that selects the `volume`
feature (`src/ani/volume.cpp`, `ANI_FEATURE_VOLUME`) in both CMake and AIDE.

```cpp
#include "ani/volume.h"

int current = ani::getVolume();
bool ok = ani::setVolume(60);
```

| Function | Arguments | Returns | Description |
| --- | --- | --- | --- |
| `ani::getVolume()` | none | `int` | Current system media volume as a percentage clamped to 1–100, or `0` on failure. |
| `ani::setVolume(volume)` | `int volume` | `bool` | Sets the media volume; values are clamped to 1–100 and mapped to the device volume steps. Returns `true` on success. |

`ani::kMinVolume` (`1`) and `ani::kMaxVolume` (`100`) expose the valid range.
The implementation runs as root on the device and calls
`/system/bin/cmd media_session volume --stream 3 --get/--set` (falling back to
`/system/bin/media volume ...`), so the command works without a JNI context.

---

## 6. Terminal input, output and logs

### Starting from a terminal

The application is a normal process with a normal terminal. Start it from an
interactive shell, not from a detached background command:

```sh
# Linux host, over adb
adb shell
su
cd /data/local/tmp
./android-native-imgui
```

```sh
# Termux or MT Manager terminal
su
cd /data/local/tmp
./android-native-imgui
```

The Android window opens while the shell remains attached to the process. Type
in that shell; `ani::readTerminal()` receives complete lines. Anything you pass to
`ani::writeTerminal()` appears in that same shell.

### Why the terminal may look empty

By design the engine does not spam the terminal with its automatic logs. You have
two independent ways to get output:

1. Call `ani::LOGI()`, `ani::LOGW()`, `ani::LOGE()` or `ani::LOGD()` in your code. They always print.
2. Call `ani::debug(true)` (or launch with `ANI_DEBUG=1`) to mirror the engine's
   automatic logs.

If neither is active, only your explicit `ani::writeTerminal()` output appears.
logcat always receives everything, regardless of the terminal settings:

```sh
adb logcat -s android-native-imgui:V
```

### Piped input

Pipes and files work because the helpers only need stdin/stdout:

```sh
printf 'first\nsecond\n' | ./example_16_image_terminal
```

In that case stdin is not a TTY, so ANSI colors and line echo come from the
terminal driver rather than the app. Use `LOGI`/`LOGE` even when piped; the
labels stay readable and the colors are skipped.

### Passwords and hidden input

`ani::readTerminal()` reads through the normal terminal line discipline. If you want
to hide typed characters, switch the terminal to no-echo mode yourself with
`termios` before reading and restore it afterwards. The helper API intentionally
does not change terminal modes because that would also affect the shell after the
app exits.

---

## 7. HTTPS and certificates

HTTPS is implemented with **mbedTLS 2.28.10**, which provides TLS 1.2 as the
maximum protocol version, X.509 chain verification and SNI. TLS 1.3 is not
supported. The same `ani::http` functions work for `http://` and `https://`
URLs.

### What is verified

- The server certificate chain must lead to a trusted root.
- The host name in the URL must match the certificate CN or SAN.
- Expiry is checked against the device clock.
- Failed verification fills `response.error` and returns no body.

### Where roots come from

Two sources are combined:

1. The Android system store: `/system/etc/security/cacerts`, plus
   `/etc/security/cacerts` and `/data/misc/keychain/cacerts-added` when present.
2. A Mozilla CA bundle embedded into the executable from
   `assets/certs/ca-bundle.pem`.

The embedded bundle is compiled in by CMake only for executables whose include
graph selects HTTP (`ani/http.h`, `ani/net.h` or the `ani/ani.h` umbrella), so
HTTPS works even if the system store is unreadable or missing on a modified
ROM. UI-only builds do not compile `net.cpp`, mbedTLS or the certificate
bundle. AIDE/ndk-build builds do not run the embed step and use only the
system store. To update the bundle, replace `assets/certs/ca-bundle.pem` with
a fresh `ca-certificates.crt` and rebuild with CMake.

### Supported behaviour

| Feature | Supported |
| --- | --- |
| GET, POST, PUT, PATCH, DELETE, HEAD | yes |
| HTTPS with TLS 1.2 (maximum) | yes |
| SNI and host verification | yes |
| Redirect following (up to 5 hops) | yes |
| Chunked responses | yes |
| Content-Length | yes |
| HTTP/2, TLS 1.3 | no |
| Cookies and cookie jar | no |
| Proxy | no |
| Asynchronous requests | yes (`*Async()` task and callback APIs) |
| Streaming requests | no |

Synchronous requests run on the calling thread and can block `ui_main()` for up
to the timeout (10 seconds by default). Use `ani::http::getAsync()`,
`postAsync()`, `putAsync()`, `patchAsync()`, `delAsync()`, `headAsync()` or
`requestAsync()` for background work. The task form stores the response for
collection on the render/main thread; callback overloads queue the callback back
through the engine. Request cancellation is checked during the HTTP/TLS path,
and engine shutdown stops the worker runtime.

### Test endpoints

```cpp
// simple GET
ani::http::Response r1 = ani::http::get("https://example.com/");

// echoes method, headers and JSON body
ani::http::Response r2 = ani::http::post(
    "https://httpbin.org/anything",
    "{\"name\":\"imgui\",\"value\":42}",
    {{"Content-Type", "application/json"}});
```

`13_http_rest.cpp` exercises all of these on the device.

---

## 8. Images and video

CMake builds can compile PNG/JPEG images and MP4 videos into the executable.
AIDE Plus builds instead load those media files from runtime paths through the
same `ani::showImage()` and `ani::showVideo()` calls.

### CMake embedded image flow

Put PNG or JPEG files in `assets/images/`, run `make`, and the CMake script
`cmake/embed_images.cmake` converts them into C++ byte arrays inside
`build/<abi>/generated/embedded_images.cpp`. The file is compiled and linked
only into executables that select the `images` library (`ani/images.h` or
`ani/ani.h`); a UI-only build does not run the embed step or compile
`libs/images/images.cpp`.

```text
assets/images/*.png|jpg|jpeg
        |
        v
cmake/embed_images.cmake
        |
        v
build/<abi>/generated/embedded_images.cpp
        |
        v
ani::showImage("sample.png", height, width, separateWindow)
```

At runtime `ani::showImage()`:

1. In CMake builds, finds an embedded image by full path, path suffix at a
   directory boundary, or file name; otherwise treats the path as a runtime file.
2. Decodes the bytes/file with stb_image (PNG/JPEG only).
3. Uploads one OpenGL texture per image and caches it by key.
4. Draws it inline in the current window (`separateWindow = false`) or in its
   own auto-sized window titled `Image <file name>` (`separateWindow = true`,
   with titlebar minimize/collapse and close buttons; close hides it even if
   `ani::showImage()` is called every frame).

Embedded images need no file after the build; you can delete or move the
original asset and the binary still works. Runtime files (including files
picked at runtime with `ani::ui::pickFile`) are opened from disk in both CMake
and AIDE builds. A successful window shows an info line like `128x128 embedded`
or `128x128 file`. A lookup miss shows `not found: <name>`; undecodable bytes
show `cannot decode: <file name>`. Textures (and the runtime image order in
AIDE builds) are released when the surface is recreated by `ani::blockSS()` or a
display size/rotation change.

Sizing rules:

| `height` | `width` | Result |
| --- | --- | --- |
| `0` | `0` | native pixel size |
| `> 0` | `0` | height fixed, width keeps aspect ratio |
| `0` | `> 0` | width fixed, height keeps aspect ratio |
| `> 0` | `> 0` | exact size |

### Runtime image files in AIDE builds

AIDE/ndk-build defines neither `ANI_HAS_EMBEDDED_IMAGES` nor
`ANI_HAS_EMBEDDED_CERTS`. On that path `ani::showImage(path, height, width, separateWindow)` treats
`path` as a real PNG/JPEG file:

```cpp
ani::showImage("/sdcard/Pictures/logo.png", 160.0f, 0.0f, false);
ani::showImage("sample.jpg", 0.0f, 240.0f, true);
```

- The file is decoded with stb_image; only PNG and JPEG are supported.
- A relative path is resolved against the process working directory, not the
  binary directory. Use an absolute path or launch from the image folder.
- Empty or missing/unreadable paths show a window with `not found: <file name>`.
- Existing files that are not valid PNG/JPEG show `cannot decode: <file name>`.
- For separate windows, the first successfully shown path gets placement slot 0,
  the next new path slot 1, and so on. Repeated calls for the same path reuse its
  slot and cached GL texture.
- The info line reads `128x128 file` (CMake embedded windows read `embedded`).
- The process needs read access to the file (normally run as root). Cached
  textures and the placement list are cleared on surface recreation, so the file
  must still exist when the image is next drawn.

The `path` parameter and `ani::showImage()` signature are identical in both builds,
so the same UI source can run in CMake and AIDE without conditional code. See
[section 5.8](#58-images) for the API summary.

### Video flow

MP4 files in `assets/videos/` are compiled by `cmake/embed_videos.cmake` into
`build/<abi>/generated/embedded_videos.cpp` and linked only into executables
selecting the `video` library (`ani/video.h` or `ani/ani.h`), built from
`libs/video/video.cpp`. On first use the embedded bytes
are extracted to a temporary file so `AMediaExtractor` can open them:

```text
assets/videos/*.mp4
        |
        v
cmake/embed_videos.cmake -> generated/embedded_videos.cpp
        |
        v
ani::showVideo("Lana-Del-Rey.mp4", height, width, separateWindow)
ani::showVideoFile("/data/local/tmp/clip.mp4", height, width, separateWindow)
        |
        v
extract to $TMPDIR / executable directory / /tmp / . -> MediaExtractor + MediaCodec
```

`cmake/embed_videos.cmake` checks the size of every MP4 before reading it.
`ANI_VIDEO_MAX_BYTES` (CMake cache option, default `16777216` = 16 MiB) limits
embedding: larger files are skipped with a warning and must be loaded from a
runtime path (for example `ani::showVideoFile("/data/local/tmp/clip.mp4", ...)` or
`file:clip.mp4`). `Lana-Del-Rey.mp4` (8,078,018 bytes) is embedded by default.
The embed target checks asset size and timestamps on each build and rewrites
`embedded_videos.cpp` when files are added, removed or replaced, so no clean
rebuild is needed. `ani::showVideo()` uses Android `MediaExtractor` and a `MediaCodec`
decoder for the video track, converts YUV420 output (planar or semi-planar) to
RGBA on the CPU with size-aware downscaling, uploads a GL texture and draws it. If the file contains a supported audio track,
a second platform `MediaCodec` decodes PCM for OpenSL ES playback. Audio can be
toggled in the controls or through `video::Player::audioOn()`/`audioOff()`; files
without supported audio remain video-only. Inline mode draws in the current
window every call; separate-window mode persists across frames and is managed by
`ani::video::Player`. Controls are **Play/Pause**, **-10s**, **+10s** and
**Audio ON/OFF**; a separate window uses titlebar minimize/collapse and close
buttons (close hides it even if `ani::showVideo()` is called every frame). Seeking
is keyframe based and approximate. CMake builds auto-prefer an existing readable runtime file, then
look for an embedded asset; use `file:`/`path:` to force runtime lookup and
`asset:`/`embedded:` to force embedded lookup. `ani::showVideoFile()` forces runtime
lookup, including in CMake. AIDE uses runtime paths. Surface recreation releases
the decoder and texture; the next draw reopens the video.

See [section 5.13](#513-video-player) for the API and player controls.

### Audio flow

Audio is separate from video. CMake embeds `assets/audio/*.mp3` through
`cmake/embed_audio.cmake` into `build/<abi>/generated/embedded_audio.cpp` and
uses `ANI_AUDIO_MAX_BYTES` (default `16777216` = 16 MiB) as the size cap:
larger MP3s are skipped with a warning and must be loaded at runtime. Embedded
bytes are extracted to a temp file so `MediaExtractor` can open them; existing
readable runtime files are tried first, and `file:`/`path:` or
`asset:`/`embedded:` force a lookup mode:

```text
assets/audio/*.mp3
        |
        v
cmake/embed_audio.cmake -> generated/embedded_audio.cpp
        |
        v
ani::showAudio("Lana-Del-Rey.mp3")                // CMake embedded asset
ani::showAudio("/data/local/tmp/song.mp3", false) // runtime file, inline controls
ani::hideAudio("/data/local/tmp/song.mp3");
ani::closeAudio("/data/local/tmp/song.mp3");
```

AIDE builds use runtime paths only. The embed target checks asset size and
timestamps on each build and regenerates on add/remove/replace changes.
`Lana-Del-Rey.mp3` (4,247,478 bytes) is the default CMake audio asset.

`libs/audio/audio.cpp` opens the runtime file, `assets/audio/<basename>`, or
materialized embedded bytes, selects the first audio track from
`MediaExtractor`, rejects
anything except MP3 MIME (`audio/mpeg` / `audio/mp3`), decodes with `MediaCodec`
and queues 16-bit PCM to OpenSL ES (`libmediandk` + `libOpenSLES`). The
separate window has titlebar minimize/collapse and close buttons when it has
content or an error; closing hides it even when `ani::showAudio()` is called every
frame. Controls mirror the video transport: **Play/Pause** pauses/resumes the
OpenSL ES queue without releasing the decoder, **-10s** and **+10s** seek by
repositioning the extractor and flushing the codec/queue, and **Audio ON/OFF**
releases the decoder/output when OFF and reopens/restarts from the start when
ON. `ani::audio::Player` exposes `pause()`, `resume()`, `paused()`,
`seekBy(seconds)` and `seekTo(seconds)` for C++ code, and example 20
demonstrates the helper.

### Build integration

CMake configures C++20; AIDE/ndk-build intentionally sets `-std=c++17` so the
same sources compile cleanly in AIDE. Keep shared source compatible with both
standards. Config code uses portable POSIX/Windows APIs and no `<filesystem>`,
so AIDE, Termux, Linux and desktop builds share the same source compatibility.
Add a new engine source to `AIDE/jni/Android.mk` only when needed, or add a
metadata-driven library under `libs/`, then regenerate the example projects
with `./scripts/sync_aide_examples.sh`.

The canonical AIDE project root is `AIDE/` (it contains `jni/`). In AIDE's file
browser, navigate to the folder that contains `jni/` and tap `Open this Native
Executable Project`; browsing into `AIDE/jni` directly gives AIDE Plus no
project to build. AIDE builds do not run the CMake embed steps, so
`ANI_HAS_EMBEDDED_IMAGES`, `ANI_HAS_EMBEDDED_VIDEOS`,
`ANI_HAS_EMBEDDED_AUDIO`, `ANI_HAS_EMBEDDED_FONTS` and
`ANI_HAS_EMBEDDED_CERTS` stay undefined: `ani::showImage()`/`ani::showVideo()`/`ani::showAudio()`
load runtime files as described above, `font` loads runtime font files, and
HTTPS uses only the Android system CA store. Use the CMake build when you need
embedded media or font bytes or the portable Mozilla CA bundle. Ready-made AIDE
projects for all examples live in `AIDE/jni/example/`; see
[AIDE/README.md](AIDE/README.md).

Both CMake and AIDE Plus builds compile the same `core/native_surface`
sources, so runtime `libgui` probing for Android 5–17 (including Android 16 QPR
and Android 17 `mirrorSurface` 3-arg and `createSurface` const-ref symbols) is
available in AIDE builds too. The AIDE module binary was verified on rooted
Android 17 (API 37).

![embedded PNG and JPEG rendered by ani::showImage()](docs/preview-images.png)

---

## 9. Every example explained

All examples are standalone files in `examples/`. Each one defines `ui_main()`.
Build one with `make ITEM=<n>` or open the interactive menu with `make`.

| # | File | Demonstrates | Libraries/functions |
| --- | --- | --- | --- |
| 1 | `01_hello_menu.cpp` | window, pid, exit | `ImGui::Begin`, `ani::requestExit` |
| 2 | `02_button_toggle.cpp` | buttons, counter, toggle | `ImGui::Button`, `ani::ui::toggle`, `setTouchThrough`, `notify` |
| 3 | `03_slider_color.cpp` | sliders, color picker, drawing | `SliderFloat`, `ColorEdit4`, `GetForegroundDrawList` |
| 4 | `04_tabs_menu.cpp` | tab bar with three pages | `BeginTabBar`, `BeginTabItem`, `notify` |
| 5 | `05_notify_menu.cpp` | all toast types | `notify` |
| 6 | `06_config_menu.cpp` | plain and password-encrypted config | `saveConfig`, `loadConfig`, `configPath` |
| 7 | `07_http_get.cpp` | HTTP/HTTPS GET and JSON | `ani::http::get`, `json()` |
| 8 | `08_memory_patch.cpp` | assemble and apply a patch | `asmPatch`, `patchWithAsm` |
| 9 | `09_keyboard_input.cpp` | text, number and multiline input | `InputText`, `InputInt`, `InputFloat` |
| 10 | `10_touch_through.cpp` | passthrough and screenshot blocking | `setTouchThrough`, `blockSS`, `ani::touchThrough` |
| 11 | `11_custom_theme.cpp` | runtime style switching | `StyleColorsDark/Light/Classic` |
| 12 | `12_multi_window.cpp` | several independent windows | `SetNextWindowPos`, `Begin` |
| 13 | `13_http_rest.cpp` | HTTPS REST methods | `get/post/put/patch/del`, `Response::json` |
| 14 | `14_memory_hex_bytes.cpp` | hex and byte patches | `hexPatch`, `bytesPatch`, `Modify` |
| 15 | `15_display_control.cpp` | screen info and display controls | `screenWidth`, `screenHeight`, `blockSS` |
| 16 | `16_image_terminal.cpp` | inline/separate PNG/JPG, `image::Viewer`, terminal I/O, colors | `showImage`, `ani::image::Viewer`, `readTerminal`, `writeTerminal`, `LOGI` |
| 17 | `17_password_terminal.cpp` | terminal password gate | `readTerminal`, `writeTerminal`, `ImGui::Begin` |
| 18 | `18_simple_library.cpp` | local library linked into the executable | `examplelibs::sum`, `InputInt`, `TextWrapped` |
| 19 | `19_video_player.cpp` | embedded/runtime MP4 playback, audio toggle, inline/separate windows | `showVideo`, `showVideoFile`, `ani::video::Player`, `audioOn`, `audioOff` |
| 20 | `20_audio_player.cpp` | MP3-only audio player with volume, music/sound helpers, Play/Pause, ±10s seek and Audio ON/OFF controls | `showAudio`, `hideAudio`, `closeAudio`, `audioVisible`, `ani::audio::Player`, `ani::music`, `ani::sound`, `setVolume` |
| 21 | `21_unityscan_scanner.cpp` | external Unity IL2CPP class/object scan, field read/write, method invocation and managed values | `unityscan::Scanner`, `findClass`, `findObjects`, `readValue`, `write`, `findMethod`, `invoke`, `invokeVoid`, `unbox`, `newString`, `newArray`, `readString`, `readArray`, `getStaticField`, `resolveIcall` |
| 22 | `22_font_languages.cpp` | bundled language fonts, alias switching and runtime font lookup | `ani::font::init`, `ani::font::get`, `PushFont(font, 0.0f)`, `PopFont` |
| 29 | `29_volume_demo.cpp` | system media volume slider, refresh and set | `ani::getVolume`, `ani::setVolume`, `SliderInt` |

`game_example/` contains four standalone ImGui mini-games, each with its own
AIDE project and CMake target (`game_<name>`):

| Game | File | Gameplay |
| --- | --- | --- |
| Snake | `game_example/snake/jni/main.cpp` | grid snake, arrows/WASD/D-pad, pause, best score |
| Hill Climb | `game_example/hill_climb/jni/main.cpp` | hill climb truck, jumps/airtime, coins, fuel, GAS/BRAKE |
| Car Traffic | `game_example/car/jni/main.cpp` | three-lane traffic dodge, keys/buttons/tap sides |
| Keypad Game | `game_example/keypad_game/jni/main.cpp` | retro keypad phone reflex game with 30s timer |

Screenshots of examples 01–20 and 22 are in the main
[README](README.md#screenshots) (example 21 needs a live Unity IL2CPP game);
each example also has an AIDE project under `AIDE/jni/example/`.

### 1–5: basic widgets

`01_hello_menu.cpp` is the smallest useful program: one window, an FPS line, an
MP4 file picker that opens the selected video in a small separate window with
`ani::showVideo(file_path.c_str(), true)`, and an Exit button that calls
`ani::requestExit()`.

`02_button_toggle.cpp` counts button taps and demonstrates `ani::ui::toggle`.
Toggling "Touch through" calls `ani::setTouchThrough()` and shows a toast.

`03_slider_color.cpp` edits floats and a color, then paints a translucent
rectangle with `ImGui::GetForegroundDrawList()`.

`04_tabs_menu.cpp` uses `BeginTabBar` / `BeginTabItem` / `EndTabItem` to build
three pages inside one window.

`05_notify_menu.cpp` has one button for each toast type: success, warning, error
and info.

### 6: config

`06_config_menu.cpp` reads a name and level, then demonstrates the
`ani::saveConfig(data, path, password)`/`ani::loadConfig(password, path)` API with editable
path and password fields (empty password saves plain JSON; non-empty saves
`ANI2`). "Load" repopulates the widgets. The path shown by `ani::configPath()` is next
to the executable, not a fixed Android path.

### 7 and 13: HTTP and HTTPS

`07_http_get.cpp` focuses on GET and JSON parsing. `13_http_rest.cpp` sends GET,
POST, PUT, PATCH and DELETE to `https://httpbin.org/anything` and prints the
returned JSON. Both go through the same `ani::http` layer and verify TLS
certificates. Examples 7 and 13 also show task and callback async variants.
Remember that `Response::json()` returns `{}` for a non-JSON body instead of
throwing; inspect `response.body` when you need the raw text.

### 8 and 14: memory

`08_memory_patch.cpp` takes a hex address and ARM64 assembly, then assembles and
patches using the prebuilt Keystone archive from `libs/keystone`; every CMake
and AIDE build links it for the target ABI, so the example works without extra
flags. `14_memory_hex_bytes.cpp` patches a live `unsigned int` in the process
using `hexPatch()` and `bytesPatch()`, so you can watch the value change without
touching another app and without Keystone.

### 9: keyboard

`09_keyboard_input.cpp` shows every text widget variant. Tap a field and the
on-screen keyboard appears at the bottom; the physical keyboard also works.

### 10 and 15: display control

`10_touch_through.cpp` and `15_display_control.cpp` toggle touch passthrough,
screenshot blocking, and read screen dimensions. They show the difference between
"menu captures this gesture" and "every touch is forwarded".

### 11: theme

`11_custom_theme.cpp` switches between the dark, light and classic ImGui styles
at runtime, with sample widgets to compare.

### 12: windows

`12_multi_window.cpp` creates three extra windows with independent visibility
flags. It is the template for building a multi-panel overlay.

### 16: images and terminal

`16_image_terminal.cpp` shows `ani::showImage()` with the bundled PNG/JPG samples
in inline mode and in a separate persistent window, plus `ani::image::Viewer`
with `show(false)` and `close()` (CMake builds use embedded bytes; AIDE builds
read `sample.png` and `sample.jpg` from the runtime path, so place them in the
working directory or edit the paths). It also echoes lines typed in the real
terminal back to that terminal and has buttons for `LOGI`, `LOGW`, `LOGE` and
`LOGD`. Run it from an interactive shell to see the terminal side.

### 17: password terminal

`17_password_terminal.cpp` does not open an ImGui window until stdin provides
`admin`. Wrong input prints an error and asks again. A successful line prints
`Congratulations!` in the terminal and opens the success window. It demonstrates
how to mix terminal input/output with an ImGui UI.

### 18: local library

`18_simple_library.cpp` includes `examplelibs/examplelibs.h`, calls
`examplelibs::sum(a, b)` and prints the result. The library lives in
`libs/examplelibs` and is compiled and linked only into executables whose
include graph reaches `examplelibs/examplelibs.h`. It is the reference for the
library recipe in [section 12](#12-add-a-new-library).

### 19: video player

`19_video_player.cpp` starts with `Lana-Del-Rey.mp4`, which CMake embeds by
default (with its AAC audio track), supports runtime paths and explicit
`file:`/`asset:` prefixes, and opens both inline and separate views for the same
source. The class API demo uses `ani::video::Player` with `show()`, `play()`,
`pause()`, `show(false)`, `audioOn()`, `audioOff()` and `close()`; its
volume control uses `setVolume()`, `volumeUp()`/`volumeDown()`, or
`ani::ui::volumeControl()`. The Play/Pause control is the
`ani::ui::toggle("Playing", ...)` widget rather than a
plain button. Each video view has
Play/Pause, `-10s`, `+10s` and Audio ON/OFF controls; separate windows have
titlebar minimize/collapse and close buttons (close stays closed even if
`ani::showVideo()` is called every frame). AIDE reads the edited runtime path
instead of embedding the asset, so push `Lana-Del-Rey.mp4` to a runtime path or
edit the path field.

### 20: audio player

`20_audio_player.cpp` is a minimal MP3 player: it starts with
`Lana-Del-Rey.mp3` (embedded in CMake, runtime file in AIDE), press **Show
audio**, and use the separate window's **Play/Pause**, **-10s**, **+10s** and
**Audio ON/OFF** controls. **Hide audio** and **Close audio** exercise
`ani::hideAudio()`/`ani::closeAudio()`, and the window reports whether the path is
visible. The separate window has titlebar minimize/collapse and close buttons;
close hides it even if `ani::showAudio()` is called every frame. Only MP3 is accepted; push `Lana-Del-Rey.mp3` for AIDE or
enter another runtime MP3 path. The same helper is available from
`ani::audio::Player` for C++ integration.

### 21: unityscan scanner

`21_unityscan_scanner.cpp` is a rooted-device external scanner demo for Unity
IL2CPP games. Enter a process name (for example `com.example.unitygame`) or a
PID and press **Attach**, then **Refresh maps** if needed. Enter a class name
and optional namespace. **Find class** resolves and caches `ClassInfo`;
**Inspect metadata** lists addresses returned by `findMetadataStrings(name)`;
**Find first object** calls `findObject(name, nameSpace, validate)`; and
**Find objects** calls `findObjects(klass, validate)` for the cached class.
The optional **Filter objects with field != 0** checkbox passes a `validate`
callback that reads `read<int32_t>(object + offset, 0) != 0`. Static fields are
read/written at `ClassInfo::staticFields + offset`; the first matching object
is read/written at `object + offset`, both as `int32`. The window shows the
class pointer, image, parent, static field block, instance size, an object
address preview and operation status. Its collapsible sections also cover the
method/value APIs:

- **Method invocation:** enter a method name, `argc` (or comma-separated
  parameter types, which override `argc`; `-1` matches any argc), and optionally
  invoke on the first scanned object. **Find method** calls `findMethod()`;
  **Invoke string/int32/void/raw** call the matching `invoke*()` overloads;
  **Unbox float** reads a boxed raw result; **Invoke float -> float** builds a
  value argument with `makeValueArg<float>()`, passes it to a one-parameter
  method (for example `Mathf.Abs(float)` after resolving class `Mathf` in
  namespace `UnityEngine`), and frees it with `freeRemote()`.
- **Static field by name:** `getStaticField<float>()` and
  `getStaticField<std::string>()` using the class resolved above.
- **Managed strings and arrays:** `newString()` + `readString()`, and
  `newArray()` for `System.Int32` + `readArray<int32_t>()`, with the managed
  address editable for reading other live strings/arrays.
- **Resolve icall:** `resolveIcall()` for a name such as
  `UnityEngine.Screen::get_width()`.

A collapsible **unityscan API used by this demo** panel lists the exact calls
(`memory.initialize`, `Scanner`, `findClass`, `findMetadataStrings`,
`findObject`, `findObjects`, `readValue`, `write`, `findMethod`, `invoke`,
`invokeVoid`, `unbox`, `getStaticField`, `newString`, `newArray`, `readString`,
`readArray`, `resolveIcall`, `refresh`). Use the offset from `dump.cs` and scan
or invoke on buttons only; addresses change every launch, remote calls briefly
pause the target, and full heap scans can take around a second on large games.
Root and ptrace access to the target process are required.

### 22: fonts and languages

`22_font_languages.cpp` is a minimal `ani/font.h` demo with a responsive
window sized to the display. Pick a language alias (`latin`, `bangla`, `hindi`,
`arabic`, `urdu`, `chinese`, `japanese` or `korean`) and it calls the matching
literal `ani::font::get()` name, then draws a sample with
`PushFont(font, 0.0f)`/`PopFont()`. CMake embeds only those literal aliases
(all six Noto files for this example), resolved through `FontList.txt`; AIDE
does not embed fonts and reads `FontList.txt` plus `assets/fonts/` from the
project root compiled in via `ANI_PROJECT_ROOT_PATH`, falling back to runtime
search paths if the project was moved. A second field accepts a custom font
name from `FontList.txt`, a file name or a path and loads it at runtime;
dynamic names are not auto-embedded in CMake. The window also shows shaped
Bangla, Hindi, Arabic and Urdu samples alongside a mixed right-to-left/number
preview using the bundled HarfBuzz/bidi layout hooks; Arabic and Urdu use the
metric-based visual scale so their text is readable at the same size as Latin.

### 23: knobs

`23_knobs_demo.cpp` includes `ani/ui/knob.h` and displays four knobs from
`imgui-knobs`: `Gain` (wiper, float), `Tone` (tick, float), `Mix` (dot,
percent) and `Quality` (`KnobInt`, stepped). Drag any knob up or down to change
it; the current values are printed below the grid. The header selects the
`imgui-knobs` library, so no other feature code is compiled.

### 24: spinners

`24_spinner_demo.cpp` includes `ani/ui/spinner.h` (header-only `imgui-spinner`) and
shows a 3x3 grid of animated loaders: Ang, Rainbow, Pulsar, Bounce dots, Fade
bars, Morph, Filling, Clock and Wiper, each labelled. No state is needed because
the spinners animate from ImGui's clock each frame. It also shows the unified
`ani::ui::spinner()` and `ani::ui::loading()` helpers. The example runs on both
CMake and AIDE builds with no extra sources.

### 25: search

`25_search_demo.cpp` includes `ani/ui/search.h` and demonstrates both
`ani::ui::searchBar()` forms: a `std::vector<std::string>` of names where
tapping a row updates `Selected: <name>`, and a `nlohmann::json` object where
rows render as `key : value`, matching searches by key, and tapping a row
updates the selected `key = value` result. The first argument is the display
name for each search bar. The engine owns the ImSearch context when
`ANI_FEATURE_SEARCH` is selected, so the example never calls
`CreateContext`/`DestroyContext`.

### 26: file browser

`26_filebrowser_demo.cpp` includes `ani/ui/filebrowser.h` and shows three mode
radio buttons (Open, Save, Folder) plus a `Browse...` button. The dialog uses
the `"Browse..."` popup ID and opens automatically on the first frame so the
screenshot shows the browser; `DialogMode::OPEN` lists files, `SAVE` adds a file
name field and `SELECT` picks a directory. The selected name and path are shown
in the host window after Open/Save is tapped. Like the other UI libraries, the
header selects `imgui-filebrowser` and its `Dirent` support files, with no
manual wiring in CMake or AIDE.

### 27: date and time

`27_datetime_demo.cpp` includes `ani/ui/datetime.h`, `ani/ui/datepicker.h` and
`ani/ui/datepicker_emarti.h`. It draws an analog clock and analog date dial side
by side, a digital date/time table with weekday and long date, the
`ImGuiDatePicker` calendar (with hour/minute/second sliders when not following
the live clock) and the emarti `DatePicker` popup button. The search feature
scanner selects both date picker libraries from the wrapper headers while
`datetime.h` adds no library source; check the result in CMake and AIDE with the
same include set. The screenshot is a real device capture.

### 28: timers

`28_timer_demo.cpp` includes `ani/timer.h` and shows a one-shot 3-second
notification (`ani::after`), a repeating 2-second log loop (`ani::every`) with
cancel buttons, and the stateful `ani::Timer` countdown with Start, Pause,
Resume, Reset and progress bar. The `timer` feature compiles and links
`src/ani/timer.cpp` only when a source includes `ani/timer.h`, and the engine
pumps timer callbacks on the main/render thread before each frame.

### 29: system volume

`29_volume_demo.cpp` includes `ani/volume.h` and controls the Android media
stream with `ani::getVolume()` and `ani::setVolume(int)`. The slider and value
use the 1–100 range (`ani::kMinVolume`/`ani::kMaxVolume`); Refresh re-reads the
current volume. The `volume` feature compiles and links `src/ani/volume.cpp`
only when a source includes `ani/volume.h`, and uses
`cmd media_session volume --stream 3 --get/--set` with a `media volume`
fallback.

---

## 10. Create a new window

A complete, copy-pasteable example:

```cpp
#include "ani/ui.h"

static bool show_details = false;

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(40.0f, 120.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(620.0f, 0.0f), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("My panel")) {
        ImGui::Text("Hello from my panel");

        if (ImGui::Button("Toggle details")) {
            show_details = !show_details;
        }

        if (show_details) {
            ImGui::Separator();
            ImGui::TextWrapped("Details are visible.");
        }
    }
    ImGui::End();
}
```

Rules:

1. Every `Begin()` needs an `End()`.
2. Use a unique title.
3. Keep state global/static.
4. Do not call `Render()` or `EndFrame()`.
5. If you return early, call `End()` first.

A second window:

```cpp
if (show_details) {
    ImGui::SetNextWindowPos(ImVec2(520.0f, 160.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Details", &show_details)) {
        ImGui::Text("Extra panel");
    }
    ImGui::End();
}
```

Passing `&show_details` as the second argument adds a close button that clears
the flag.

### Modal example

```cpp
static bool open_modal = false;

if (ImGui::Button("Open")) {
    open_modal = true;
}
if (open_modal) {
    ImGui::OpenPopup("Confirm");
    open_modal = false;
}
if (ImGui::BeginPopupModal("Confirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::Text("Are you sure?");
    if (ImGui::Button("Yes")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("No")) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}
```

---

## 11. Add an example, workspace, AIDE project or library

The easiest path is `make add-file`. It asks whether the file belongs in the
workspace (CMake build), AIDE (ndk-build build) or a new library, asks for a
name, creates the template with the MIT header, `ui_main()` and an **Exit**
button (or a library scaffold with `ani/ui/<name>.h`), and reports the matching
build command.

```sh
make add-file
make add-file KIND=workspace NAME=demo   # creates workspace/demo.cpp
make add-file KIND=aide NAME=demo        # creates AIDE/jni/demo/
make add-file KIND=lib NAME=mylib        # creates libs/mylib/ + include/ani/ui/mylib.h
make add-lib NAME=mylib                  # shorthand for KIND=lib
make remove-file KIND=workspace NAME=demo # removes workspace/demo.cpp
make remove-file KIND=aide NAME=demo      # removes AIDE/jni/demo/
make remove-file KIND=lib NAME=mylib      # removes libs/mylib/ + include/ani/ui/mylib.h
make remove-lib NAME=mylib                # shorthand for KIND=lib
```

`make remove-file` is the inverse of `make add-file`. It asks for `yes` before
deleting (`FORCE=1` skips the prompt), refuses to remove the built-in
`workspace/main.cpp` or `workspace/tmp.cpp`, and refuses to remove the bundled
`AIDE/jni/example/` projects. Removing a workspace file drops its CMake target
on the next configure; removing an added AIDE project drops it from the
`make aide` menu automatically; removing a library also deletes its
`include/ani/ui/<name>.h` header, checks `depends=` users, regenerates
`libs/libraries.cmake` / `libs/libraries.mk` and resyncs AIDE examples so
`make check` stays clean.

You can also create the file manually:

1. Create a `.cpp` file in `examples/` or `workspace/`.
2. Include `ani/ui.h` plus any specific feature header you use (avoid the
   `ani/ani.h` umbrella unless you need many features, because it pulls every
   feature and media library into the build).
3. Implement `void ui_main()`.
4. Run `make` and pick the new menu entry, or `make all`.

```cpp
#include "ani/ui.h"

void ui_main() {
    ImGui::Begin("My example");
    ImGui::Text("It was detected automatically.");
    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
```

Naming rules:

| Location | File | Output |
| --- | --- | --- |
| `workspace/main.cpp` | special | `build/<abi>/android-native-imgui` |
| `workspace/anything.cpp` | any | `build/<abi>/android-native-imgui-anything` |
| `examples/17_my_demo.cpp` | any | `build/<abi>/examples/example_17_my_demo` |
| `AIDE/jni/anything/` | `jni/<name>.cpp`, `jni/Android.mk`, `jni/Application.mk` | `build/aide/<abi>/added/anything/libs/<abi>/android-native-imgui` |
| `libs/mylib/` + `include/ani/ui/mylib.h` | library source, header, metadata and opt-in UI header | selected by including `ani/ui/mylib.h`; wiring refreshed automatically |

Workspace and example files compile with CMake and appear in the `make` menu,
`make main` and the `make push` / `make run` file menu. The AIDE choice creates
a complete standalone project folder `AIDE/jni/<name>/` containing:

```text
AIDE/jni/<name>/
  jni/
    <name>.cpp
    Android.mk        copied from AIDE/jni/Android.mk with relative root adjusted
    Application.mk    copied from AIDE/jni/Application.mk
```

The generated `Android.mk` changes `PROJECT_ROOT` to
`$(abspath $(LOCAL_PATH)/../../../..)` and its source entry to
`$(ANI_PROJECT_DIR)/<name>.cpp`. It compiles with ndk-build (`make aide`, or
`AIDE/build.sh <abi> aide:<name>`) and appears in the `make aide` menu. AIDE
targets are not listed in the `make push` / `make run` file menu; build them
with `make aide` or `AIDE/build.sh` and push the output manually if needed. In
the AIDE app's file browser, navigate to
`AIDE/jni/<name>` and tap `Open this Native Executable Project` to build only
its `jni/<name>.cpp`; AIDE writes `obj/` and
`libs/<abi>/android-native-imgui` inside that project folder. Browsing into
`jni/` or opening a file from another project does not switch the active
project. Any unbuilt target selected from the push/run menu is built
automatically first. Existing files and project folders are never overwritten
by `make add-file`.

The Library choice creates `libs/<name>/<name>.cpp`,
`libs/<name>/include/<name>/<name>.h`, `libs/<name>/<name>.txt` with
`header=include/ani/ui/<name>.h`, and the opt-in wrapper
`include/ani/ui/<name>.h`. It then runs `libs/install.sh` to regenerate
`libs/libraries.cmake` / `libs/libraries.mk` and resync AIDE examples; no manual
Makefile or CMakeLists edit is needed. See [section 12](#12-add-a-new-library)
for the metadata details.

No Makefile or CMakeLists edit is needed for workspace or example files. CMake
uses `CONFIGURE_DEPENDS` and the menu script globs the same directories. Added
AIDE projects are discovered from `AIDE/jni/*/jni/Android.mk` and built with
their own copied module files. Their command-line output lands in
`build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui`; the AIDE app
writes to `AIDE/jni/<name>/libs/<abi>/android-native-imgui` and
`AIDE/jni/<name>/obj/` inside the project folder.

---

## 12. Add a new library

A "library" here is any third-party or in-tree source tree placed under `libs/`,
plus a `.txt` metadata file. `libs/examplelibs/examplelibs.txt` is the complete
in-tree example; only `stb` and `native_surface` are wired directly without
metadata. Metadata is the single source of truth for CMake and AIDE wiring.
There is no auto-update or Git repository metadata: libraries are maintained
locally, and `repo`, `branch`, `commit`, `files` and `update` keys are not part
of the metadata format.

Adding and removing are automatic through `libs/install.sh` and
`libs/remove.sh`, or fast-track scaffolding with `make add-file KIND=lib
NAME=<name>` / `make add-lib NAME=<name>` and removal with
`make remove-file KIND=lib NAME=<name>` / `make remove-lib NAME=<name>`. They regenerate
`libs/libraries.cmake` (included by `CMakeLists.txt`) and
`libs/libraries.mk` (included by the canonical `AIDE/jni/Android.mk`). Both
build systems scan each executable's include graph (`scripts/features.py`;
AIDE falls back to `scripts/features.sh` without `python3`), so a workspace,
example or AIDE project compiles only the libraries (and transitive
`depends=`) its code reaches. A library can declare a selectable public header
with `header=<path relative to the project root>`; including that header (for
example `ani/ui/wheel.h`) selects the library even when no file under
`libs/<name>/` is included directly. Header-only libraries only add an include
directory. Never edit library sources or include paths by hand in
`CMakeLists.txt` or `AIDE/jni/Android.mk`.

### 12.1 Choose a build rule

| `compile=` | Use when | Generated wiring |
| --- | --- | --- |
| `header-only` | only `.h`/`.hpp` files | include directory added only to targets whose include graph reaches the library |
| `source-glob` | `.c`/`.cpp` files compiled from source | sources compiled into the target's feature-selected core / AIDE module only when selected |
| `source-static` | C/C++ sources that need a separate quiet static library (mbedTLS, HarfBuzz, bidi) | separate CMake static target linked only when selected; AIDE compiles its sources only when selected |
| `built-in` | code lives in `src/ani/` and is already part of the engine | feature token mapping in `scripts/features.py` plus include entry |
| `prebuilt-archive` | a prebuilt `.a` per ABI | imported CMake target / AIDE link flag emitted only when selected |

### 12.2 Metadata format

Create `libs/<name>/<name>.txt`. The actual demo metadata file is
`libs/examplelibs/examplelibs.txt`:

```ini
name=Example Libs
compile=source-glob
kind=library
path=libs/examplelibs
sources=examplelibs.cpp
includes=libs/examplelibs/include
header=libs/examplelibs/include/examplelibs/examplelibs.h
notes=Minimal in-tree example library used by example 18.
```

A generic third-party source template looks like this:

```ini
name=Example Library
compile=source-glob
kind=library
path=libs/example
sources=src/*.c
includes=libs/example/include
depends=keystone
notes=What it does and why the project needs it.
```

A prebuilt archive template (Keystone is the real example):

```ini
name=Example Prebuilt
compile=prebuilt-archive
kind=library
path=libs/example
artifact=libs-android/<abi>/libexample.a
includes=libs/example/include
notes=Prebuilt archive linked by CMake and AIDE.
```

Keys:

| Key | Required | Meaning |
| --- | --- | --- |
| `name` | yes | display name |
| `path` | yes | directory relative to the project root |
| `compile` | yes | `source-glob`, `source-static`, `header-only`, `built-in` or `prebuilt-archive` |
| `includes` | recommended | comma-separated include roots relative to the project root |
| `sources` | for source rules | comma-separated files or globs relative to `path` |
| `artifact` | for `prebuilt-archive` | comma-free path relative to `path`; `<abi>` is replaced by the target ABI |
| `depends` | optional | comma-separated library names that must exist (and cannot be removed first) |
| `header` | optional | selectable public header relative to the project root (e.g. `include/ani/ui/wheel.h`); the file must exist and including it selects the library in both feature scanners |
| `kind`, `notes` | optional | documentation only |

Unknown keys are rejected. There are no `repo`, `branch`, `commit`, `files` or
`update` metadata fields.

`libs/keystone/keystone.txt` uses `compile=prebuilt-archive` with
`artifact=libs-android/<abi>/libkeystone.a`; `libs/kittymemoryex/kittymemoryex.txt`
declares `depends=keystone`. KittyMemoryEx keeps its own relative
`Deps/Keystone/includes` headers, so no compatibility shim library is needed.
The optional UI libraries declare their opt-in headers with `header=`:
`libs/imgui-notify/imgui_notify.txt` has `header=include/ani/ui/notify.h`,
`libs/imgui-toggle/imgui_toggle.txt` has `header=include/ani/ui/toggle.h`,
`libs/imgui-wheels/imgui-wheels.txt` has
`header=include/ani/ui/wheel.h`, and the four newer UI libraries declare
`include/ani/ui/knob.h`, `spinner.h`, `search.h` and `filebrowser.h` in
`libs/imgui-knobs/imgui-knobs.txt`, `libs/imgui-spinner/imgui-spinner.txt`,
`libs/imgui-search/imgui-search.txt` and
`libs/imgui-filebrowser/imgui-filebrowser.txt`.
The header path must be relative to the project root and point to an existing
file (`scripts/libraries.py` validates it).

### 12.3 Add, update or remove a library

Put the library files under `libs/<name>/` and write the metadata file, then
register it from the `libs/` folder (or call `libs/install.sh <path>` from the
repository root):

```sh
cd libs
./install.sh mylib/mylib.txt
```

`install.sh` validates the metadata and source/artifact paths, regenerates
`libs/libraries.cmake` and `libs/libraries.mk`, and runs
`scripts/sync_aide_examples.sh` so every AIDE example project gets the updated
module include. CMake picks up the regenerated file on the next configure;
workspace and example targets select libraries automatically from their
include graph via `scripts/features.py`.

To **update an existing library**, edit its sources, public headers or
`libs/<name>/<name>.txt` metadata in place. Keep `compile=`, `path=`,
`sources=`, `includes=`, `header=`, `depends=` and `artifact=` accurate:
`sources=` is relative to `path=`, `includes=` is relative to the repository
root and `header=` is relative to the repository root and must exist. If you
add or remove source files matched by `sources=`, change any metadata key, or
change a prebuilt archive, rerun `cd libs && ./install.sh <name>/<name>.txt` so
`libs/libraries.cmake` and `libs/libraries.mk` are regenerated and AIDE examples
are re-synced. If only implementation/header content changes without changing
the file list or metadata, rebuild directly; `make check` verifies metadata and
generated wiring either way. Never hand-edit `libs/libraries.cmake`,
`libs/libraries.mk`, `CMakeLists.txt` or `AIDE/jni/Android.mk` to wire a library.

Remove a library with either its folder/name or its metadata path:

```sh
cd libs
./remove.sh mylib
./remove.sh mylib/mylib.txt   # equivalent
```

`remove.sh` refuses to remove a library that another library depends on (for
example, Keystone cannot be removed while KittyMemoryEx declares
`depends=keystone`), deletes the library directory, regenerates both wiring
files and re-syncs the AIDE examples. Git keeps the change reviewable; commit
or discard `libs/libraries.cmake` and `libs/libraries.mk` with the metadata and
sources.

### 12.4 What the generated files contain

`libs/libraries.cmake` emits per-library metadata variables, source globs,
separate static targets and imported prebuilt targets. `CMakeLists.txt` runs
`scripts/features.py` per executable source set, then reads only the variables
for selected feature/library IDs:

```cmake
set(ANI_LIB_<ID>_KIND ...)
set(ANI_LIB_<ID>_INCLUDES ...)
set(ANI_LIB_<ID>_SOURCES ...)       # source-glob / source-static
set(ANI_LIB_<ID>_TARGET ...)        # source-static / prebuilt-archive
set(ANI_LIB_<ID>_ARCHIVE ...)       # prebuilt-archive
```

CMake keeps one object-library core per unique feature-token signature, so
targets with the same include set share compilation. `libs/libraries.mk`
defines per-library source, include and link variables; the canonical
`AIDE/jni/Android.mk` filters them with the token list from
`scripts/features.py`:

```make
ANI_LIBRARY_IDS := http mbedtls imgui_notify ...
ANI_LIB_<ID>_KIND := ...
ANI_LIB_<ID>_SOURCES := ...
ANI_LIB_<ID>_INCLUDES := ...
ANI_LIB_<ID>_LDLIBS := ...
```

### 12.5 Common library mistakes

`make check` validates metadata, files, generated wiring and feature-token
selection, but it does not compile sources. A library can pass `make check`
and still fail to build when included, so run `make main`, `make all` or
`make aide` after adding or editing one with a source that includes its
header.

| Mistake | Symptom | Fix |
| --- | --- | --- |
| `#include "mylib.h"` in `mylib.cpp` | `fatal error: 'mylib.h' file not found` | `includes=` is the include root; header `libs/mylib/include/mylib/mylib.h` must be included as `#include <mylib/mylib.h>` |
| selectable UI header not declared with `header=` | including `ani/ui/mylib.h` does not select the library or compile its sources | add `header=include/ani/ui/mylib.h` to the metadata and rerun `libs/install.sh`, or scaffold with `make add-file KIND=lib NAME=mylib` |
| `includes=libs/mylib/include/mylib` | `<mylib/mylib.h>` not found by workspace, examples or AIDE | use the include root `libs/mylib/include`, with headers in `include/<name>/` |
| `sources=libs/mylib/mylib.cpp` | pattern matches nothing | `sources=` is relative to `path`, so use `sources=mylib.cpp` or `sources=src/*.cpp` |
| metadata deeper than `libs/<name>/<name>.txt` | folder reported without metadata | keep one folder level under `libs/` |
| `source-glob`/`source-static` without `sources=` | metadata rejected | add `sources=...` or use `header-only` when there are no sources |
| `header-only` with a `.cpp` | undefined reference at link time | use `source-glob`/`source-static` and list the source |
| metadata edited or folder deleted without installer | wiring out of date or missing files | rerun `libs/install.sh <name>/<name>.txt` or `libs/remove.sh <name>` |
| manual edits to `CMakeLists.txt`/`AIDE/jni/Android.mk` | CMake and AIDE drift apart | register through metadata only |
| missing `depends=` | link/include failures and removal order issues | declare `depends=...` on the libraries used |
| prebuilt archive missing for one ABI | validation fails for all ABIs | provide `artifact=` for all four ABIs |
| AIDE examples stale after pull | old AIDE wiring | after a pull run `./scripts/sync_aide_examples.sh` |

The working layout is `libs/mylib/mylib.cpp`, `libs/mylib/include/mylib/mylib.h`
and `libs/mylib/mylib.txt` with `sources=mylib.cpp`,
`includes=libs/mylib/include` and `#include <mylib/mylib.h>` in both the library
source and the consumer. Run `cd libs && ./install.sh mylib/mylib.txt` after
changing metadata.

`AIDE/jni/Android.mk` includes `$(PROJECT_ROOT)/libs/libraries.mk`, computes
`ANI_FEATURES` from the project's source plus `src/entry.cpp` with
`scripts/features.py` (or `scripts/features.sh` when `python3` is unavailable
on-device), and filters engine sources, library sources, includes and
`LOCAL_LDLIBS` before `include $(BUILD_EXECUTABLE)`. The build flow in AIDE
Plus is unchanged.

### 12.6 Verify

```sh
make check     # validates metadata, files and generated wiring
make main      # CMake compile for workspaces
make all       # CMake workspaces + every example
make aide      # AIDE/ndk-build check
```

`make check` also catches library folders left without metadata and stale
generated wiring after a library directory is deleted manually. Remove
libraries with `libs/remove.sh`; if a folder was already deleted by hand,
regenerate with `python3 scripts/libraries.py generate .`.

`libs/examplelibs` is the complete working example: one `.cpp`, one public
header, `examplelibs.txt` metadata and `examples/18_simple_library.cpp` calling
it. The same example is ready to open in AIDE Plus at
`AIDE/jni/example/18_simple_library`, and the default `AIDE/jni/main.cpp` also
shows a `examplelibs::sum()` line.

### 12.7 Real examples in this repository

- `libs/imgui-notify` — header-only, flattened from the upstream example folder;
  selected by `ani/ui/notify.h` through `header=include/ani/ui/notify.h`.
- `libs/imgui-toggle` — source-glob, four `.cpp` files; selected by
  `ani/ui/toggle.h` through `header=include/ani/ui/toggle.h`.
- `libs/imgui-wheels` — source-glob, `imgui-wheels.cpp`; selected by
  `ani/ui/wheel.h` through `header=include/ani/ui/wheel.h`. The wrapper header
  provides `wheelFloat*`/`wheelInt*` helpers with default sizing.
- `libs/imgui-knobs` — source-glob, `imgui-knobs.cpp`; selected by
  `ani/ui/knob.h` through `header=include/ani/ui/knob.h` (example 23).
- `libs/imgui-spinner` — header-only with a single include root; selected by
  `ani/ui/spinner.h` through `header=include/ani/ui/spinner.h` (example 24).
- `libs/imgui-search` — source-glob, `imsearch.cpp`; selected by
  `ani/ui/search.h` through `header=include/ani/ui/search.h`; the engine
  creates/destroys its context under `ANI_FEATURE_SEARCH` (example 25).
- `libs/imgui-filebrowser` — source-glob, `ImGuiFileBrowser.cpp` plus its
  `Dirent` support header; selected by `ani/ui/filebrowser.h` through
  `header=include/ani/ui/filebrowser.h` (example 26); the wrapper also provides
  `ani::ui::pickFile()` for one-call runtime file selection.
- `libs/imgui-datepicker` — source-glob, `ImGuiDatePicker.cpp`, selected by
  `ani/ui/datepicker.h` through `header=include/ani/ui/datepicker.h` (example 27).
- `libs/imgui-datepicker-emarti` — header-only `imgui_datepicker.h` plus
  `imgui_datepickerlang.h`, selected by `ani/ui/datepicker_emarti.h` through
  `header=include/ani/ui/datepicker_emarti.h` (example 27).
- `libs/nlohmann` — header-only, single `json.hpp`.
- `libs/kittymemoryex` — source-glob with a relocatable `KittyMemoryEx/`
  subdirectory, `depends=keystone`.
- `libs/keystone` — `prebuilt-archive`: public headers and prebuilt
  `libs-android/<abi>/libkeystone.a` for all four ABIs. No Keystone source tree
  and no Keystone compile step exist.
- `libs/mbedtls` — source-static TLS library (2.28.10) compiled through CMake
  and ndk-build.
- `libs/http` — built-in engine code with metadata that points at `src/ani`.
- `libs/examplelibs` — the small demo library used by example 18: one header under
  `include/examplelibs/`, one `.cpp` and `examplelibs.txt` metadata, wired into
  both CMake and AIDE Plus through the generated files.
- `libs/unityscan` — source-glob Unity IL2CPP heap scanner and method invoker
  with public header under `include/unityscan/`, implementation `unityscan.cpp`
  and `depends=kittymemoryex`. It is documented in
  [section 5.12](#512-unity-il2cpp-heap-scanner-unityscan) and demonstrated by
  `examples/21_unityscan_scanner.cpp` (AIDE project
  `AIDE/jni/example/21_unityscan_scanner`).

---

## 13. Add a new built-in function

A built-in is a C++ function declared in the matching lightweight header under
`include/ani/` (for example `ui.h`, `http.h`, `memory.h`) and implemented in
`src/ani/*.cpp`. Feature implementations with their own metadata and support
files, such as `images`, `video` and `audio`, live under `libs/<name>/` and are
wired through `libs/<name>/<name>.txt`. `include/ani/ani.h` is the compatibility
umbrella header: include a new feature header there too, and keep existing
`#include "ani/ani.h"` code compiling.

### Steps

1. Declare it in the matching feature header (or add a new
   `include/ani/<feature>.h` and include it from `include/ani/ani.h`), for
   example in `include/ani/ui.h`:

```cpp
std::string myHelper(const std::string &input);
```

2. Implement it in an existing file or a new `src/ani/myhelper.cpp`, including
   only the feature header and private headers it needs:

```cpp
#include "ani/ui.h"
#include "ani/internal.h"

std::string myHelper(const std::string &input) {
    return "hello " + input;
}
```

3. Register the source in `CMakeLists.txt` inside `ani_core_for_features`.
   Base/UI helpers go in `ANI_BASE_SOURCES`; feature-gated helpers go under
   the matching token check, for example:

```cmake
if("config" IN_LIST _tokens)
    list(APPEND _sources "${ANI_ROOT}/src/ani/config.cpp" "${ANI_ROOT}/src/ani/crypto.cpp")
endif()
```

4. Add the same source to the canonical `AIDE/jni/Android.mk` behind the
   matching `ANI_FEATURES` filter:

```make
$(if $(filter config,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/config.cpp $(PROJECT_ROOT)/src/ani/crypto.cpp) \
```

   If this introduces a new feature header, add its root-relative path to
   `BUILTIN_HEADERS` in `scripts/features.py` and `scripts/features.sh`, add a
   probe in `scripts/check.sh`, and add the matching `ANI_FEATURE_*` define in
   `CMakeLists.txt` and `AIDE/jni/Android.mk`. A new optional library header
   such as `ani/ui/mylib.h` instead declares `header=include/ani/ui/mylib.h` in
   that library's `.txt` metadata.

5. Regenerate the AIDE example projects:

```sh
./scripts/sync_aide_examples.sh
```

6. Add a check to `scripts/check.sh` if the file is required.
7. Build both paths:

```sh
make main
make aide
```

8. Document the signature, arguments and return value in this file and in
   `README.md` if it is user-facing.
9. Add an example if the feature is not obvious.

### Rules used by this project

- Public functions are declared in the matching header under `include/ani/`
  (`ui.h`, `keyboard.h`, `log.h`, `config.h`, `http.h`/`net.h`, `memory.h`,
  `terminal.h`, `images.h`, `video.h`, `audio.h`, `timer.h`, `font.h`) or an opt-in UI
  header under `include/ani/ui/` (`notify.h`, `toggle.h`, `wheel.h`, `knob.h`,
  `spinner.h`, `search.h`, `filebrowser.h`, `datepicker.h`, `datepicker_emarti.h`,
  `datetime.h`; `libs.h` includes the optional UI wrappers). The umbrella
  `include/ani/ani.h` includes them all.
- Keep lightweight headers lightweight: `ui.h` includes only `imgui.h` and must
  not pull in `imgui_notify.h`, `imgui_toggle.h`, `imgui-wheels.h`,
  `imgui-knobs.h`, `imspinner*.h`, `imsearch.h`, `ImGuiFileBrowser.h`,
  `ImGuiDatePicker.hpp`, `imgui_datepicker.h`, `nlohmann/json.hpp`,
  `KittyMemoryMgr.hpp` or `imgui_internal.h`; `ui/*.h`
  feature headers include only what they declare, and optional library headers
  are selected through `header=` metadata rather than compiler flags.
- Preserve existing signatures and `#include "ani/ani.h"` compatibility.
- Engine-private helpers go in `src/ani/internal.h` inside `namespace ani`.
- Include the MIT license header at the top of every source file.
- Do not add code comments except the license header.
- Prefer `std::string`, `bool`, `int` and plain structs at the public boundary.
- Log with `ani::logMessage()` for automatic engine messages, and with
  `LOGI/LOGW/LOGE` for user-visible explicit messages.

---

## 14. Build system reference

### Make targets

| Command | Result |
| --- | --- |
| `make` | interactive menu: choose target, then ABI (`0` = all ABIs) |
| `make ITEM=n` | skip the target prompt; ABI prompt still shows unless `ABI=` is set |
| `make ITEM=n ABI=x86_64` | build one menu item with no prompts |
| `make all` | both workspaces and all examples for `ABI` |
| `make main` | both workspace binaries only |
| `make examples` | alias for `make all` |
| `make build TARGET=<target>` | build one CMake target |
| `make add-file` | create a new workspace file, AIDE project or library interactively |
| `make add-file KIND=workspace NAME=x` | create `workspace/x.cpp` without prompting |
| `make add-file KIND=aide NAME=x` | create `AIDE/jni/x/jni/` project with `x.cpp`, `Android.mk`, `Application.mk` without prompting |
| `make add-file KIND=lib NAME=x` | create `libs/x/` metadata/source/header and `include/ani/ui/x.h`, then refresh wiring without prompting |
| `make add-lib NAME=x` | shorthand for `make add-file KIND=lib NAME=x` |
| `make remove-file` | remove a workspace file, added AIDE project or library interactively (prompts for `yes`) |
| `make remove-file KIND=workspace NAME=x` | remove `workspace/x.cpp` and its build output |
| `make remove-file KIND=aide NAME=x` | remove `AIDE/jni/x/` and its build output |
| `make remove-file KIND=lib NAME=x` | remove `libs/x/` and `include/ani/ui/x.h` and refresh wiring (alias: `make remove-lib NAME=x`; `FORCE=1` skips the prompt) |
| `make workspace-only` | delete examples, mode-menu, mini-games and AIDE example/added projects, keeping only workspace projects (prompts for `yes`) |
| `make workspace-only FORCE=1` | same without prompting |
| `make font-add path/myfont.ttf` | validate and copy a font into `assets/fonts/` and add it to `FontList.txt` (`NAME=` overrides the stem) |
| `make font-add path/myfont.ttf FORCE=1` | replace an existing font file/name in `assets/fonts/` and `FontList.txt` |
| `make font-rename OLD NEW` | rename a custom font file and update its `FontList.txt` entry |
| `make font-remove NAME` | remove a custom font from `FontList.txt` and delete its file when unused |
| `make allcpu` | workspace binaries for all four ABIs |
| `make ABI=x86_64` | skip the ABI prompt and select a different ABI |
| `make JOBS=2` | limit parallel jobs |
| `make aide` | AIDE menu list; builds with ndk-build under `build/aide/<abi>` |
| `make aide ITEM=n` | build one AIDE list item (0 = all, 1 = AIDE main) |
| `make push` | select target file (builds if needed) and device, push to `/data/local/tmp/` |
| `make run` | select target and device, push, chmod 755 and run as root |
| `make push DEVICE=<serial> BINARY=<name>` | skip the target and device prompts |
| `make check` | environment, NDK, libraries and compile rules |
| `make ndk` | print the detected NDK path |
| `make clean` | remove build output |
| `make help` | print the target summary |

### AIDE Plus / ndk-build projects

AIDE here means [AIDE Plus](https://t.me/aideplus); it is only used as an
on-device C++/ndk-build front-end, and there is no APK, Java layer or Gradle
project. `AIDE/build.sh <abi> [target]` runs ndk-build directly, with all output
under `build/aide/<abi>/`.

| Location | Structure | How it is built | Output |
| --- | --- | --- | --- |
| Default AIDE project (open `AIDE/` in the app) | `jni/Android.mk`, `jni/Application.mk`, `jni/main.cpp` | AIDE app or `make aide` (item 1) | `build/aide/<abi>/libs/<abi>/android-native-imgui` |
| Added AIDE project (`make add-file` → AIDE) | `AIDE/jni/<name>/jni/` with `<name>.cpp`, `Android.mk`, `Application.mk` | AIDE app (open `AIDE/jni/<name>`) or `make aide` (list entry `AIDE · <name>`) / `AIDE/build.sh <abi> aide:<name>` | app: `AIDE/jni/<name>/libs/<abi>/android-native-imgui`; CLI: `build/aide/<abi>/added/<name>/libs/<abi>/android-native-imgui` |
| Synced example project (open `AIDE/jni/example/<name>` in the app) | `jni/Android.mk`, `jni/Application.mk`, `jni/main.cpp` | AIDE app or `make aide` (list entry `Example ...`) | app: `AIDE/jni/example/<name>/libs/<abi>/android-native-imgui`; CLI: `build/aide/<abi>/examples/<name>/libs/<abi>/android-native-imgui` |
| Game project (open `game_example/<name>` in the app) | `jni/Android.mk`, `jni/Application.mk`, `jni/main.cpp` | AIDE app or `make aide` (list entry `Game ...`) / `AIDE/build.sh <abi> game:<name>` | app: `game_example/<name>/libs/<abi>/android-native-imgui`; CLI: `build/aide/<abi>/games/<name>/libs/<abi>/android-native-imgui` |

Each AIDE project's `jni/Application.mk` controls the ABI when building in the
AIDE app (`APP_ABI := arm64-v8a` by default). To build another ABI inside AIDE,
edit `APP_ABI` in that project's `jni/Application.mk` (for example
`APP_ABI := armeabi-v7a` or `APP_ABI := all`) and rebuild. Edit
`AIDE/jni/Application.mk` and run `./scripts/sync_aide_examples.sh` to update
all example copies; added projects keep their own copy. AIDE projects are
standalone Android projects and the root `Makefile` does not edit their
`Application.mk` files. Command-line `make aide ABI=...` and `AIDE/build.sh
<abi>` pass `APP_ABI` to ndk-build for that invocation without editing it.

The canonical module is `AIDE/jni/Android.mk`; `scripts/sync_aide_examples.sh`
copies it into every example project with the relative root adjusted. After
editing the canonical module or any `examples/*.cpp`, run that script (library
install/remove already runs it). Added AIDE projects are generated directly
from the canonical files in `AIDE/jni/<name>/jni/` and use
`ANI_PROJECT_DIR := .` with their own `<name>.cpp`; open `AIDE/jni/<name>` in
the AIDE app or build with `make aide`. Do not guard `LOCAL_PATH := $(call
my-dir)` with `ifndef`; AIDE pre-defines `LOCAL_PATH`, and the guard breaks
source paths. See [AIDE/README.md](AIDE/README.md) for in-app steps and
troubleshooting.

### Output layout

```text
build/<abi>/android-native-imgui                          workspace main
build/<abi>/android-native-imgui-tmp                      workspace tmp
build/<abi>/android-native-imgui-<name>                   added workspace file
build/<abi>/examples/example_XX_name                      examples
build/<abi>/generated/embedded_images.cpp                 generated image registry
build/<abi>/generated/embedded_videos.cpp                 generated video registry
build/<abi>/generated/embedded_audio.cpp                  generated audio registry
build/<abi>/generated/embedded_certs.cpp                  generated CA bundle
build/<abi>/generated/fonts_<target>.{cpp,S}              selected fonts for a root target
build/<abi>/examples-build/generated/fonts_<name>.{cpp,S}  selected fonts for an example
build/aide/<abi>/libs/<abi>/                              make aide main output
build/aide/<abi>/added/<name>/libs/<abi>/                 make aide added project output
build/aide/<abi>/examples/<name>/libs/<abi>/              make aide example output
```

`make push` and `make run` show a file menu first, including workspace files,
examples and the standalone Sniper 3D and Battle Royale mode-menu targets. AIDE targets are not included;
build them with `make aide` or `AIDE/build.sh`. The selected target is built
automatically if its binary does not exist yet.

### NDK detection

`scripts/find_ndk.sh` and `CMakeLists.txt` search environment variables,
Android Studio's SDK directory, Termux's `$PREFIX`, common `/opt` paths and
Windows/macOS defaults. `make NDK=/path` overrides the Makefile, the environment
variable `ANI_NDK` overrides detection, and CMake accepts `-DANI_NDK=/path`.
The Makefile exports the result as both `ANDROID_NDK_HOME` and
`ANDROID_NDK_ROOT`.

Defaults: `ANDROID_PLATFORM=android-21`, `ANDROID_STL=c++_static`, release build,
position-independent code. CMake configures C++20; AIDE/ndk-build intentionally
sets `-std=c++17`.

### Options

| Option | Default | Meaning |
| --- | --- | --- |
| `ABI` | `arm64-v8a` | target ABI for Make and CMake invocations |
| `JOBS` | `min(nproc, 4)` | parallel build jobs |
| `DEVICE` | auto | adb serial for `make push`/`make run` |
| `BINARY` | auto | binary number or name for `make push`/`make run` |
| `KIND` | prompt | `workspace`, `aide` or `lib` (also `1`, `2`, `3`) for `make add-file` and `make remove-file` |
| `NAME` | prompt | source file name (without `.cpp`) for `make add-file`; destination name for `make font-add`, optionally `make font-rename` and `make font-remove` |
| `FORCE` | `0` | set to `1` to overwrite an existing font file or registry name in `make font-add`, or to skip the `make workspace-only` / `make remove-file` confirmation prompt |
| `NDK` | auto | NDK path override for Make |
| `CMAKE_FLAGS` | empty | extra flags passed to CMake configure (for example `-DANI_FONT_MAX_BYTES=67108864`) |
| `ANDROID_ABI` | `arm64-v8a` | CMake ABI cache variable (set from `ABI` by Make) |
| `ANI_NDK` | auto | NDK path override for CMake |
| `ANI_BUILD_EXAMPLES` | off | include the examples subdirectory in CMake |
| `ANI_FONT_MAX_BYTES` | `33554432` | largest single font file embedded per target (32 MiB) |

### GitHub Actions

`.github/workflows/build.yaml` installs NDK r28c, runs `make check`, then runs
`make all ABI="$abi" JOBS=4` and `make aide ITEM=0 ABI="$abi" JOBS=4` for each
of the four ABIs. That builds both workspaces, all 28 examples, both
`example-mode-menu` projects, the AIDE main project and every AIDE project and
example for all four ABIs. Everything is uploaded in the
`android-native-imgui-all-abis` artifact with unique `-<abi>` file names. A tag
push also attaches every staged binary to the release.

---

## 15. Troubleshooting and FAQ

### `make check` says the NDK is missing

Install the NDK, then export one of:

```sh
export ANDROID_NDK_HOME=/path/to/android-ndk
export ANDROID_NDK_ROOT=/path/to/android-ndk
```

or run `make NDK=/path/to/android-ndk`. Run `make ndk` to see what was detected.

### `make` builds everything without asking

When stdin is not a terminal, the menu selects `0`. Run `make` from an
interactive shell, or use `make ITEM=n`.

### The app starts but touch does nothing

- Run it as root.
- Check `adb shell getevent -pl` for the touch device.
- If the coordinates are rotated, set `ANI_TOUCH_ROTATION=90`, `180` or `270`.
- Check `adb logcat -s android-native-imgui:V` for `gesture start` lines.
- Remember that a collapsed window and a window under another window do not
  receive input.

### The on-screen keyboard does not open

Tap directly inside a text field, not on its label. If a hardware keyboard is
connected, ImGui may prefer it. Check `adb logcat` for input device logs.

### The title bar minimize button does not react

The project sets `TouchExtraPadding = (0, 0)`. A large touch padding makes the
invisible resize border claim the top of the window before the collapse button.
If you re-enable padding, reduce the resize border at the same time. See
`note.md`, section 10.12.

### The terminal stays empty after launch

That is expected. Call `ani::LOGI()`/`ani::LOGW()`/`ani::LOGE()` for your own messages, or call
`ani::debug(true)` / launch with `ANI_DEBUG=1` to mirror the engine's automatic logs.
If you launched the app in the background with `&` or from a detached shell, it
may not have a usable stdin for `ani::readTerminal()`.

### `ani::readTerminal()` never returns a line

It returns only complete lines terminated by Enter. It also requires stdin to be
connected to the process. Start the app from an interactive terminal, not from a
service or a detached `nohup` process.

### HTTPS fails with a certificate error

- Check the device date and time.
- The error is in `response.error` and logcat.
- Custom/self-signed servers need their root in the system store; the embedded
  Mozilla bundle does not know private CAs.
- Only TLS 1.2 is supported. A server that requires TLS 1.3 will fail.
- Redirects are followed up to five hops; more than that returns
  `too many redirects`.

### `ani::showImage()` shows an error or no image

- `not found: <name>` appears when the file is neither embedded (CMake) nor a
  readable runtime file. Add the file to `assets/images/` (only `.png`, `.jpg`
  and `.jpeg` are indexed) and rebuild, or pass/select a valid runtime path.
  Runtime paths are relative to the process working directory unless absolute;
  use an absolute path or launch from the file's folder as root.
- `cannot decode: <name>` means the file was found but stb_image could not decode
  it; use a valid PNG or JPEG.
- Inline images (`ani::showImage(..., false)`) must be called every frame while you
  want them visible; separate windows (`true`) persist until their titlebar
  close button, `ani::hideImage()` or `ani::closeImage()`. AIDE builds have no embedded
  samples: edit example 16 paths or place the files on the device.

### Video shows an error or does not play

- CMake builds embed `assets/videos/*.mp4`; rebuild after adding a file. An
  existing readable regular file wins automatically, otherwise the embedded
  table is checked. `file:`/`path:` forces a runtime file and `asset:`/`embedded:`
  forces an embedded lookup. `ani::showVideoFile()` always selects runtime-file mode.
  AIDE builds use runtime paths. Errors are `video file not found: <path>`,
  `not embedded: <path>` or `not found: <path>` depending on lookup mode.
- The file must be an MP4 with a video track and a decoder available on the
  device. H.264 is the safest choice; unusual codecs show `no decoder for
  <mime>` or `unsupported video frame format`.
- Audio is optional. If the file has no supported audio track, the video remains
  usable and the control shows `No audio`; check logcat for the decoder warning.
  Audio playback uses platform MediaCodec + OpenSL ES. `-10s`/`+10s` are keyframe
  based and may land slightly before or after the exact timestamp.
- If the video is not visible right away, wait for the first decoded frame; a
  paused frame shows `decoding...` while the decoder warms up.
- CMake skips MP4 files larger than `ANI_VIDEO_MAX_BYTES` (default 16 MiB) with
  a warning; larger files are never embedded. Keep oversized files as runtime
  files and load them with `ani::showVideoFile()`/`file:`, but note that runtime
  files above 16 MiB are not guaranteed smooth: large/high-resolution/
  high-bitrate clips may lag, drop frames, exhaust memory/decoder resources or
  fail to render on some devices. Decoded frames follow the requested
  `height`/`width` and are capped at a 1280-pixel edge and 1280x720 pixels.

### Audio does not play

- `audio.h` accepts MP3 only (`audio/mpeg`/`audio/mp3`); MP4/AAC, WAV and other
  formats report an unsupported-MP3 error. CMake embeds `assets/audio/*.mp3`
  up to `ANI_AUDIO_MAX_BYTES` (default 16 MiB; larger files are skipped with a
  warning) and accepts embedded basenames such as `Lana-Del-Rey.mp3`. Runtime
  MP3s work when passed as an absolute path or a file reachable from the
  process working directory (or under `assets/audio/`); `file:`/`path:` force
  runtime lookup and `asset:`/`embedded:` force embedded lookup. AIDE reads
  runtime files only.
- Toggle **Audio ON** after **Audio OFF** to reopen the decoder and OpenSL ES
  output; **Play/Pause** pauses/resumes without releasing resources, and
  **-10s**/**+10s** reposition the extractor, flush the codec and restart the
  queue at approximately the requested time. Check logcat for
  `cannot create audio engine`, `no audio decoder` or `no MP3 audio track`; the
  process normally needs root/read access to the file.

### `ani::font::get()` returns `nullptr` or a script looks wrong

- CMake embeds only literal `ani::font::get("name")` calls found in the target
  source and its local includes. `get(variable)` is not detected; use a literal
  name or supply a runtime font file/search path.
- Add custom fonts with `make font-add path/font.ttf` (validated, copied to
  `assets/fonts/`, and added to `FontList.txt`) and rebuild. Rename or remove
  them with `make font-rename OLD NEW` / `make font-remove NAME`; built-in Noto
  aliases and files are protected. Files larger than `ANI_FONT_MAX_BYTES`
  (default 32 MiB) are skipped with a warning; raise it with
  `CMAKE_FLAGS="-DANI_FONT_MAX_BYTES=67108864"`.
- AIDE and runtime lookups read `FontList.txt` and resolve files from the
  project root compiled in via `ANI_PROJECT_ROOT_PATH`, then the working
  directory, the executable directory and its ancestors, `/data/local/tmp`,
  `assets/fonts`/`assets/font`/`fonts` subfolders, `/data/local/tmp/assets/fonts`,
  `/data/local/tmp/fonts` and `/system/fonts`. Push `FontList.txt` and
  `assets/fonts/` to `/data/local/tmp/` (`/data/local/tmp/assets/` for fonts)
  or run from a project folder, and check logcat for `font: not found: <name>`.
- If Arabic or Urdu text looks small or lines overlap, confirm the font goes
  through `ani::font::get()` (the metric-based `ExtraSizeScale` is applied by
  the runtime loader) and that the target rebuilds after `FontList.txt` or
  `core/imgui/imgui_draw.cpp`/`src/ani/shaping.cpp` changes.
- Shaping covers Bangla, Hindi, Arabic and Urdu conjuncts, marks, ligatures
  and bidi order in ImGui text widgets; each alias still loads a single Noto
  file, so scripts missing from that file fall back instead of merging, and
  `InputText` cursor/selection editing remains UTF-8 code-point based.

### The config is not found

The path is relative to the executable, not the current directory. Use
`ani::configPath()` to print it. Run the binary from any directory; the path still
points next to the binary.

### AIDE build fails after adding a source file

Add new engine sources to `AIDE/jni/Android.mk`. AIDE/ndk-build does not glob
`src/ani/*.cpp` automatically. User projects under `AIDE/jni/<name>/` are
separate AIDE projects whose `jni/` folder holds `Android.mk`,
`Application.mk` and `<name>.cpp`; open `AIDE/jni/<name>` in the AIDE app, or
select them from the `make aide` list / build with `make aide` or
`AIDE/build.sh <abi> aide:<name>`. If an example source changed, run
`./scripts/sync_aide_examples.sh` so its AIDE project copy is updated.

### Keystone archive is missing

Keystone is not compiled from source. CMake and ndk-build link the committed
prebuilt archive for the selected ABI at
`libs/keystone/libs-android/<abi>/libkeystone.a` and read the public headers
from `libs/keystone/include`. If configure reports
`Missing prebuilt library: .../libs/keystone/libs-android/<abi>/libkeystone.a`,
the branch or checkout is missing files from `libs/keystone`; restore that
folder. All four ABIs (`arm64-v8a`, `armeabi-v7a`, `x86`, `x86_64`) are
included in the repository.

### CI artifacts

Open the workflow run and download `android-native-imgui-all-abis`. The
artifact contains workspaces (`android-native-imgui-<abi>`,
`android-native-imgui-<name>-<abi>`), CMake examples
(`example_<name>-<abi>`), both mode-menu binaries
(`example_esp_example-<abi>`, `example_battle_royale_esp-<abi>`), AIDE main
(`aide-main-<abi>`), AIDE examples (`aide-example-<name>-<abi>`) and added AIDE
projects (`aide-project-<name>-<abi>`), each for `arm64-v8a`, `armeabi-v7a`,
`x86` and `x86_64`. `adb shell getprop ro.product.cpu.abi` prints the device
ABI.

---

## 16. Architecture and code map

```text
android-native-imgui/
  CMakeLists.txt              root build, NDK detection, targets, embed steps
  Makefile                    menu, all, main, allcpu, aide, add-file, push, run, check, clean
  README.md                   visual overview and quick reference
  docs.md                     this guide
  note.md                     developer / AI-agent hand-off notes
  FontList.txt                font name -> assets/fonts/<file> registry (name = path)
  docs/                       preview images and example screenshots
  assets/
    images/                   embedded PNG/JPG samples
    videos/                   embedded MP4 samples
    audio/                    embedded MP3 samples
    fonts/                    Noto TTF/TTC fonts + OFL.txt (listed in root FontList.txt; selective CMake embed, runtime in AIDE)
    certs/ca-bundle.pem       embedded Mozilla CA bundle
  cmake/
    embed_images.cmake        assets/images -> embedded_images.cpp
    embed_videos.cmake        assets/videos -> embedded_videos.cpp
    embed_audio.cmake         assets/audio -> embedded_audio.cpp
    embed_certs.cmake         assets/certs -> embedded_certs.cpp
  include/ani/
    ani.h                     compatibility umbrella header (includes all below)
    ui.h                      lifecycle, display, touch, exit, debug API (imgui.h only)
    ui/notify.h               NotifyType enum + notify API (selects imgui-notify)
    ui/toggle.h               opt-in ani::ui::toggle wrapper (selects imgui-toggle)
    ui/wheel.h                ani::ui::wheelFloat*/wheelInt* helpers (selects imgui-wheels)
    ui/knob.h                 ani::ui::knob/knobInt (selects imgui-knobs)
    ui/spinner.h              ani::ui::Spinner* (selects header-only imgui-spinner)
    ui/search.h               ani::ui::searchBar + ImSearch mirrors (selects imgui-search + nlohmann)
    ui/filebrowser.h          ani::ui::ImGuiFileBrowser + pickFile (selects imgui-filebrowser)
    ui/datepicker.h           ani::ui::datePicker/datePickerEx (selects imgui-datepicker)
    ui/datepicker_emarti.h    ani::ui::DatePicker popup widget (selects imgui-datepicker-emarti)
    ui/datetime.h             analog clock/date + digital date/time widgets with AM/PM (header-only)
    ui/libs.h                 aggregate of every optional ani/ui/*.h module + uiModules()/libs() vector
    keyboard.h                on-screen keyboard API
    log.h                     LOGI/LOGW/LOGE/LOGD declarations
    config.h                  JSON config save/load/path API
    http.h                    HTTP/HTTPS client API
    net.h                     compatibility wrapper including http.h
    memory.h                  KittyMemoryEx helper API and unityscan include
    terminal.h                stdin/stdout helpers API
    images.h                  image::Viewer and ani::showImage() API
    video.h                   video::Player and ani::showVideo() API
    audio.h                   audio::Player and ani::showAudio() API (MP3 only)
    font.h                    ani::font::init() and ani::font::get() API
  src/
    entry.cpp                 main()
    ani/
      engine.cpp              surface, EGL, frame loop, built-ins, logs
      input.cpp               evdev reader, uinput, gestures, touch rotation, swipe
      keyboard.cpp            on-screen keyboard
      fonts.cpp               font loading and theme
      config.cpp              JSON config path and save/load
      crypto.cpp              ChaCha20 config encryption
      net.cpp                 HTTP/1.1 + mbedTLS HTTPS client
      memory.cpp              KittyMemoryEx initialization and helpers
      terminal.cpp            non-blocking stdin/stdout helpers
      font.cpp                lazy ani::font::get() registry, FontList runtime lookup, metric-based sizing
      log.cpp                 LOGI/LOGW/LOGE/LOGD
      internal.h              engine-private declarations
  core/
    imgui/                    Dear ImGui 1.93
    native_surface/           ANativeWindowCreator
  libs/
    libraries.cmake            generated per-library CMake wiring, filtered per target
    libraries.mk               generated per-library AIDE wiring, filtered per project
    install.sh                 register a library and sync AIDE examples
    remove.sh                  unregister/delete a library and sync AIDE
    images/                    image viewer source, metadata and stb_image (libs/images/stb)
    video/                     video player source and metadata
    audio/                     MP3 player source and metadata
    harfbuzz/                  HarfBuzz 15.2.0 source-static shaping library (selected by font)
    bidi/                      Unicode bidi source-static library (selected by font)
    kittymemoryex/             memory patch library (depends=keystone)
    keystone/                  prebuilt libkeystone.a per ABI + public headers
    mbedtls/                   TLS 1.2 source build
    imgui-notify/              toast notifications (header=include/ani/ui/notify.h)
    imgui-toggle/              animated toggles (header=include/ani/ui/toggle.h)
    imgui-wheels/              drag wheels + helpers (header=include/ani/ui/wheel.h)
    imgui-knobs/               rotary knob widgets + metadata (header=include/ani/ui/knob.h)
    imgui-spinner/             header-only loading spinners + metadata (header=include/ani/ui/spinner.h)
    imgui-search/              search bar and fuzzy filter + metadata (header=include/ani/ui/search.h)
    imgui-filebrowser/         open/save/folder dialog + Dirent + metadata (header=include/ani/ui/filebrowser.h)
    imgui-datepicker/          ImGuiDatePicker source + metadata (header=include/ani/ui/datepicker.h)
    imgui-datepicker-emarti/   header-only DatePicker + metadata (header=include/ani/ui/datepicker_emarti.h)
    nlohmann/                  JSON
    http/                      metadata for the built-in HTTP layer
    examplelibs/                demo library used by example 18
    unityscan/                 Unity IL2CPP class/object scanner (depends=kittymemoryex)
  workspace/
    main.cpp                  toggle + notify + wheel workspace
    tmp.cpp                   pure ImGui scratch workspace
    jni/Android.mk            wrapper that builds workspace/main.cpp in AIDE
    jni/Application.mk        wrapper for the workspace AIDE project
  examples/                   28 standalone examples
  docs/screenshots/           real device screenshots for the README (01-20, 22-27)
  scripts/
    colors.sh                 shared terminal banner, color and status helpers
    find_ndk.sh               NDK detection
    menu.sh                   interactive CMake menu
    aide_menu.sh              interactive AIDE/ndk-build menu
    add_file.sh               creates a workspace file, AIDE project or library scaffold
    font_list.sh              POSIX helpers for reading/editing FontList.txt
    add_font.sh               validates, copies a font into assets/fonts/ and registers it
    rename_font.sh            renames a custom font file and FontList.txt entry
    remove_font.sh            removes a custom font entry and unused file
    font_map.py               FontList/built-in alias resolver for CMake embedding
    select_fonts.py           scans local includes for literal ani::font::get() names
    embed_fonts.py            generates per-target font registry + .incbin blob
    push_run.sh               target/device selection, auto-build, push and run
    libraries.py              metadata validator and wiring generator
    sync_aide_examples.sh     copies canonical module into AIDE examples
    check.sh                  environment and readiness report
  AIDE/                       ndk-build project
    build.sh                  command-line ndk-build wrapper
    jni/Android.mk            canonical BUILD_EXECUTABLE module
    jni/Application.mk        ABI, platform, STL and flags
    jni/main.cpp              default AIDE UI
    jni/<name>/               added AIDE project (cpp + Android.mk + Application.mk)
    jni/example/<name>/jni/   one openable AIDE project per example
```

### Runtime flow

1. `src/entry.cpp` calls `ani::run()`.
2. `ani::run()` creates the surface, EGL context and ImGui context.
3. `initFonts()` loads a system font and merges icons.
4. `initInput()` opens evdev devices and creates the uinput passthrough.
5. The loop calls `ui_main()` every frame. `ani::font::get()` can lazily add
   bundled or runtime fonts on first use through ImGui's dynamic font atlas.
6. Notifications and the on-screen keyboard are drawn by the engine.
7. `ani::requestExit()` or a lost surface stops the loop.
8. Shutdown releases textures, input devices, EGL and the surface.

---

## 17. Style rules and license

- License header in every source file:

```cpp
/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */
```

- No comments in project code except the license header.
- Keep `workspace/*.cpp` and `examples/*.cpp` auto-detectable; do not hard-code
  lists of examples in the build.
- AIDE build files must be updated when a new engine source or library is added.
- Third-party code keeps its own license and is not reformatted.

MIT. Copyright (c) 2026 Mahadi Bin Iqbal,
[islammdmahadi943@gmail.com](mailto:islammdmahadi943@gmail.com).
