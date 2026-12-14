# AIDE / ndk-build

The ndk-build project files live in `workspace/jni/`:

- `workspace/jni/Android.mk`
- `workspace/jni/Application.mk`

Open the `workspace` folder as an AIDE native project, or run ndk-build from the
repository root:

```sh
ndk-build NDK_PROJECT_PATH=workspace APP_BUILD_SCRIPT=workspace/jni/Android.mk
```

The module is a standalone executable named `android-native-imgui`.

## Keystone

`patchWithAsm()` needs Keystone. ndk-build links, in order:

```
libs/prebuilt/<abi>/libkeystone.a
libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/libs-android/<abi>/libkeystone.a
```

The second archive ships with KittyMemoryEx, so the AIDE build has the assembler
enabled out of the box. To force your own build, place it in `libs/prebuilt/`:

```sh
cmake -S . -B build/arm64-v8a -DANDROID_ABI=arm64-v8a
cmake --build build/arm64-v8a --target keystone
mkdir -p libs/prebuilt/arm64-v8a
cp build/arm64-v8a/keystone/llvm/lib/libkeystone.a libs/prebuilt/arm64-v8a/
```

If neither archive exists, the build still succeeds with `-DkNO_KEYSTONE`, and
`patchWithAsm()` returns `false`. `make` always compiles Keystone from source.
