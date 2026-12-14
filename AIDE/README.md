# AIDE / ndk-build

Everything for the native ndk-build path lives in this folder. This layout builds an executable binary; it does not create or require an APK/Java app.

```
AIDE/
  jni/Android.mk        canonical executable module definition
  jni/Application.mk    ABI, platform, STL, flags
  jni/main.cpp          default AIDE-editable UI source
  build.sh              command-line wrapper around ndk-build
```

`workspace/jni/Android.mk` and `workspace/jni/Application.mk` are thin wrappers
that include the files above, so opening `workspace` as an AIDE project also
works without duplicating the module definition.

## Build from the command line

```sh
make aide                 # arm64-v8a
make aide ABI=x86_64      # one ABI
AIDE/build.sh armeabi-v7a # direct call
```

Output:

```
build/aide/<abi>/libs/<abi>/android-native-imgui
build/aide/<abi>/obj/
```

All ndk-build output is kept under `build/`; nothing is written into the source
folders.

## Build inside AIDE

1. Open `AIDE/jni` or the `workspace` folder as an AIDE native NDK project.
   AIDE-compatible `-std=c++17` is set in `Application.mk` and `Android.mk`.
2. Edit `AIDE/jni/main.cpp` for the default executable UI.
3. Press AIDE's native build/run option; `Android.mk` builds `android-native-imgui` as a PIE executable.
4. `workspace/jni/Android.mk` also includes `AIDE/jni/Android.mk`, so `workspace` can be opened directly.
5. Keep `APP_ABI` in `AIDE/jni/Application.mk` (default `arm64-v8a`) or change it to the ABI you need.

AIDE versions differ in how they expose `BUILD_EXECUTABLE` projects. If AIDE
only offers an app/apk project, use `make aide` from Termux or a desktop shell
instead; the produced binary is identical.

## Keystone

`patchWithAsm()` needs Keystone. ndk-build links, in order:

```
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

## HTTPS and embedded assets

`AIDE/jni/Android.mk` compiles the vendored mbedTLS sources through
`$(wildcard $(ROOT)/libs/mbedtls/library/*.c)` and adds
`libs/mbedtls/include`, so HTTPS works in AIDE builds as well.

AIDE does not run the CMake embed scripts. `ANI_HAS_EMBEDDED_IMAGES` and
`ANI_HAS_EMBEDDED_CERTS` are therefore undefined, and the runtime falls back to
the non-embedded paths: `showImage()` reports that the image is not embedded,
and the HTTP client relies on the Android system CA store instead of the bundled
Mozilla roots. The clipboard helper searches for `/data/local/tmp/ani_clipboard.dex`
or `/data/local/tmp/ani-debug/ani_clipboard.dex` in AIDE builds. Use the CMake
build when you need embedded images, the portable CA bundle and the clipboard
helper DEX.
