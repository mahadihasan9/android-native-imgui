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
  jni/example/01_hello_menu/jni/        complete AIDE project for example 01
  jni/example/02_button_toggle/jni/     complete AIDE project for example 02
  ...
  jni/example/18_simple_library/jni/    complete AIDE project for example 18
  build.sh                              command-line wrapper around ndk-build
```

Every folder under `AIDE/jni/example/` is a standalone AIDE project. The folder
itself is the project root because it contains `jni/`, exactly like AIDE's
`CppHelloWorld` native template.

The canonical project root is `AIDE/` itself (it contains `jni/`). Open `AIDE/`
for the default UI; open `AIDE/jni/example/<name>` for an example. Opening
`AIDE/jni` directly is wrong: AIDE looks for a `jni/` folder inside the project.

`AIDE/jni/example/<name>/jni/Android.mk` is a generated copy of the canonical
module with only `PROJECT_ROOT` adjusted:

```make
LOCAL_PATH := $(call my-dir)

PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../../../../..)

ifndef ANI_PROJECT_DIR
ANI_PROJECT_DIR := .
endif

include $(CLEAR_VARS)
LOCAL_MODULE := android-native-imgui
LOCAL_SRC_FILES := \
    $(PROJECT_ROOT)/src/entry.cpp \
    $(ANI_PROJECT_DIR)/main.cpp \
    ...
```

`PROJECT_ROOT` walks back to the repository root for the engine sources.
`ANI_PROJECT_DIR := .` keeps `main.cpp` relative to `jni/`. That relative path
is what makes the project build in AIDE; an absolute `$(LOCAL_PATH)` source path
made AIDE create deeply nested `obj/.../storage/...` folders and fail. The
canonical `AIDE/jni` project uses the same relative `main.cpp`, so it builds
like the example projects.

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

`scripts/sync_aide_examples.sh` regenerates every example project from
`examples/*.cpp` and the canonical `AIDE/jni/Android.mk`. Run it after changing
the canonical module, adding an example or adding a library:

```sh
./scripts/sync_aide_examples.sh
```

## Open and build in the AIDE app

1. Copy the repository to the device. Use AIDE's Git clone, or Termux:
   `git clone <url> android-native-imgui`.
2. For the default UI, open the project folder `.../AIDE`. For example 01, open
   `.../AIDE/jni/example/01_hello_menu`. Select the folder that contains `jni/`,
   not the `jni/` folder itself.
3. AIDE lists `jni/main.cpp`, `jni/Android.mk` and `jni/Application.mk`.
4. Press the native build/run action. AIDE runs ndk-build and writes the
   executable to:

   ```text
   AIDE/jni/example/01_hello_menu/libs/arm64-v8a/android-native-imgui
   AIDE/libs/arm64-v8a/android-native-imgui            # default AIDE/ project
   ```

5. Copy or run that binary as root. AIDE itself may not provide a root shell, so
   use Termux, MT Manager or adb:

   ```sh
   su -c /sdcard/AideProjects/android-native-imgui/AIDE/jni/example/01_hello_menu/libs/arm64-v8a/android-native-imgui
   ```

6. Repeat with any other example folder. All 18 projects use the same module and
   differ only in `jni/main.cpp`.

Use AIDE's native C++/NDK project type. The project matches AIDE's built-in
`CppHelloWorld` template (`BUILD_EXECUTABLE`). If a version of AIDE only offers
an app/APK project, that version cannot build this layout; use `make aide` or
`AIDE/build.sh` instead. The produced binary is identical.

AIDE Plus builds the module as `android-native-imgui`; the AIDE project name
shown in the UI is just the folder name.

### AIDE output versus the CMake build

AIDE does not run the CMake embed steps. `ANI_HAS_EMBEDDED_IMAGES` and
`ANI_HAS_EMBEDDED_CERTS` stay undefined, so `showImage()` has no embedded bytes
and the HTTP client uses the Android system CA store. Example 16 therefore shows
its windows without the PNG/JPG logos in an AIDE build. Use the CMake build when
you need embedded images or the portable CA bundle.

Example 17 waits for terminal input before it opens its window. Run it from an
interactive shell, or feed the password:

```sh
printf 'admin\n' | su -c ./android-native-imgui
```

## Android 17 support

The AIDE module compiles the same shared `third_party/native_surface` sources
as CMake, including `ANativeWindowCreator.h` and `AndroidVersionSupport.h`.
Runtime Android version detection and `libgui` symbol probing for Android 16
QPR and Android 17 (`mirrorSurface` 3-arg, `createSurface` const-ref
`LayerMetadata`) therefore work in AIDE Plus builds with no extra flags or
source files. Keep `$(PROJECT_ROOT)/third_party/native_surface` in
`LOCAL_C_INCLUDES` and rerun `./scripts/sync_aide_examples.sh` after pulling
updates. The AIDE module binary was verified on rooted Android 17 (API 37):
logcat showed `Android version: 17` and `mirrorSurface API arity: 3`, and the
menu rendered correctly.

## Add a library

`libs/simplemath` is the working example. It contains:

```text
libs/simplemath/
  include/simplemath/simplemath.h
  simplemath.cpp
  simplemath.txt
```

`simplemath.txt` is the metadata file (`name=Simple Math`, `compile=source-glob`,
`path=libs/simplemath`, `includes=libs/simplemath/include`). `make check` lists
it and `make update` skips it because `update=false`. The header declares
`simplemath::sum(int, int)` and the source implements it. Example 18
(`examples/18_simple_library.cpp`) and the default `AIDE/jni/main.cpp` include
the header and link the library into every executable. The ready-to-open AIDE
project for the example is `AIDE/jni/example/18_simple_library`.

To add a library the same way:

1. Create `libs/<name>/<name>.cpp`, `libs/<name>/include/<name>/<name>.h` and
   `libs/<name>/<name>.txt` metadata (copy `libs/simplemath/simplemath.txt`).
2. Add the source and include directory to the CMake build (`CMakeLists.txt`):

   ```cmake
   # in the ani_core source list
   libs/simplemath/simplemath.cpp

   # in ani_core include directories
   "${ANI_ROOT}/libs/simplemath/include"
   ```

3. Add the same two lines to the canonical `AIDE/jni/Android.mk`:

   ```make
   LOCAL_SRC_FILES += $(PROJECT_ROOT)/libs/simplemath/simplemath.cpp
   LOCAL_C_INCLUDES += $(PROJECT_ROOT)/libs/simplemath/include
   ```

4. Regenerate the AIDE example projects so every project picks up the change:

   ```sh
   ./scripts/sync_aide_examples.sh
   ```

5. Include and call it from `ui_main()`:

   ```cpp
   #include "simplemath/simplemath.h"

   int result = simplemath::sum(12, 30);
   ```

6. Build once with `make all` (CMake) and once in AIDE Plus by opening the
   example project (or with `make aide`). Both builds must see the same source
   list.

Rules that keep AIDE happy:

- List every `.cpp` explicitly in `LOCAL_SRC_FILES`; AIDE/ndk-build does not glob
  the engine tree.
- Point `LOCAL_C_INCLUDES` at the folder that contains the public header
  directory (`libs/simplemath/include`), not at the header file itself.
- Keep paths relative to `$(PROJECT_ROOT)` for engine sources and to
  `$(ANI_PROJECT_DIR)` for the example's own `main.cpp`.
- A prebuilt `.a` goes in `LOCAL_LDLIBS` or in a `PREBUILT_STATIC_LIBRARY`
  module. The Keystone archive below is an example.

## Git and auto-update in AIDE

AIDE Plus includes Git support (JGit). No background service performs an
automatic pull; "auto-update" means pulling the repository before a build.

1. Clone the repository with AIDE's Git command, or with Termux:

   ```sh
   git clone <url> android-native-imgui
   ```

2. Before building, pull the latest sources. In AIDE open the Git panel and
   choose Pull; in Termux run `git pull` in the repository root.
3. If `AIDE/jni/Android.mk` or `examples/` changed, regenerate the projects:

   ```sh
   ./scripts/sync_aide_examples.sh
   ```

4. Open the example folder again and rebuild. AIDE picks up the new
   `jni/main.cpp` and module definition.

The generated example modules are committed, so a pull normally updates them
too. Running the sync script after a pull is still the safe step when you have
local edits.

## Build from the command line

```sh
make aide                 # canonical AIDE/jni project, arm64-v8a
make aide ABI=x86_64      # one ABI
AIDE/build.sh armeabi-v7a # direct call
```

Output:

```text
build/aide/<abi>/libs/<abi>/android-native-imgui
build/aide/<abi>/obj/
```

All ndk-build output stays under `build/`; nothing is written into the source
folders.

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

`patchWithAsm()` needs Keystone. ndk-build links, in order:

```text
libs/prebuilt/<abi>/libkeystone.a
libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/libs-android/<abi>/libkeystone.a
```

The second archive ships with KittyMemoryEx, so the AIDE build has the assembler
enabled out of the box. To force your own build, place it in `libs/prebuilt/`:

```sh
make KEYSTONE_FROM_SOURCE=1 JOBS=2
cp build/arm64-v8a/keystone-build/llvm/lib/libkeystone.a \
   libs/prebuilt/arm64-v8a/libkeystone.a
```

If neither archive exists, the build still succeeds with `-DkNO_KEYSTONE`, and
`patchWithAsm()` returns `false`.

## HTTPS

`AIDE/jni/Android.mk` compiles the vendored mbedTLS sources through
`$(wildcard $(PROJECT_ROOT)/libs/mbedtls/library/*.c)` and adds
`libs/mbedtls/include`, so HTTPS works in AIDE builds as well.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| AIDE shows no build action | Open the folder that contains `jni/`, not `jni/` itself |
| `No rule to make target '.../android-ndk-aide/sources/src/entry.cpp'` | Remove any `ifndef LOCAL_PATH` guard so the module starts with `LOCAL_PATH := $(call my-dir)`; AIDE defines `LOCAL_PATH` itself |
| Same error after fixing the module | Delete the project's `obj/` and `libs/` folders, then rebuild |
| `main.cpp` not found | Keep `ANI_PROJECT_DIR` relative to `jni/` (`.` for AIDE projects, `../../workspace` in `workspace/jni/Android.mk`) |
| New engine source is missing | Add it to `AIDE/jni/Android.mk`, then rerun the sync script |
| Object folders contain the whole sdcard path | Use a relative `ANI_PROJECT_DIR` instead of an absolute path |
| Images do not appear in example 16 | AIDE builds have no embedded assets; use the CMake build |
| Example 17 shows nothing | It needs stdin; run it from a terminal or pipe `admin` |
| AIDE only offers APK projects | Use `make aide` or `AIDE/build.sh` on that AIDE version |
