# AIDE / ndk-build

Everything for the ndk-build path lives in this folder.

```
AIDE/
  jni/Android.mk        canonical module definition
  jni/Application.mk    ABI, platform, STL, flags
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

1. Open the `workspace` folder as an AIDE native project.
2. AIDE picks up `workspace/jni/Android.mk`, which includes `AIDE/jni/Android.mk`.
3. Keep `APP_ABI` in `AIDE/jni/Application.mk` (default `arm64-v8a`) or change it
   to the ABI you need.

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
