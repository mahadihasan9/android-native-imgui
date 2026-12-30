# Sniper 3D - example-mode-menu/sniper_3d

Educational mod-menu, ESP and aimbot example for an **offline** Unity IL2CPP
game (Sniper 3D, `com.fungames.sniper3d`, arm64-v8a).

## Disclaimer

This folder is provided **strictly for education and research**.

- Use it only on **offline games**, on a device you own, or in a test environment
  you control.
- Do **not** use it in online or competitive games, and do not use it to gain an
  unfair advantage over other players.
- Do not redistribute game files, APKs or `dump.cs` output. Game assets and
  code belong to their respective owners.
- The authors are not responsible for account bans, damaged devices, data loss
  or any other damage caused by using these examples.
- If you are not the owner of the target device or you do not have permission to
  test on it, do not use this project.

## Target game

| Field | Value |
| --- | --- |
| Game | Sniper 3D Assassin (Wildlife Studios) |
| Package | `com.fungames.sniper3d` |
| Engine | Unity IL2CPP, arm64-v8a |
| Version used | 7.22.0 (versionCode 36634) |
| APK download | [Android Native ImGui Telegram](https://t.me/android_native_imgui/2) |

## Screenshot

![Sniper 3D ESP overlay showing a real enemy box, distance and aim line](screenshot.jpg)

## What this example does

All source and the AIDE project live in
`example-mode-menu/sniper_3d/` (open this folder in AIDE, it contains `jni/`).
The example source is `example-mode-menu/sniper_3d/jni/main.cpp` and is a single,
small native root overlay that shows a plain menu over Sniper 3D:

- **Attach / Detach** to the running game process.
- **ESP** - draws a box, a line and a distance label on every real enemy in the
  current mission.
- **Aimbot** - moves the player's aim toward the nearest enemy inside the
  aim-range circle (off by default).
- **Max distance** slider (shown while ESP is on) and **Aim range** slider
  (shown while Aimbot is on, 40-500 px).
- **Enemies detected** counter.
- **Customize** button (shown while ESP is on) for the aim/tracer line
  (show/hide, start from top, bottom or center, thickness and color).
- **Block screenshot** toggle (hides the overlay from screenshots/recording;
  the overlay surface is recreated once, so a brief flicker is normal).
- Collapsible window like the other ImGui example windows.

Everything is implemented with libraries already in this repository or the
standard Android/Linux NDK. No external SDK, injected `.so`, or hidden
dependency is required.

## How it works (plain overview)

1. The overlay finds `com.fungames.sniper3d` with
   `KittyMemoryEx::getProcessID()`.
2. When you press **Attach**, `KittyMemoryMgr` opens the process externally
   (`EK_MEM_OP_SYSCALL`, no injection), reads game fields with `readMem()`,
   and finds `libil2cpp.so` with `elfScanner.findElf()`.
3. A background worker briefly attaches to the game's main thread with
   `trace.attach()`, calls IL2CPP methods with `trace.callFunction()` /
   `trace.callFunctionSimd()` (`Transform.get_position`,
   `Camera.WorldToScreenPoint`), restores every integer/FP/SIMD register, and
   detaches with `trace.detach()`. The game is left untouched between scans.
4. Real enemy head/body positions are converted to screen coordinates and
   stored in a small snapshot that the ImGui overlay draws.
5. Aimbot calls the built-in `ani::swipe()` helper, which sends small swipe
   gestures through a private `/dev/uinput` virtual touch device, so the game
   sees normal touch look movement. It does **not** touch fire/shoot buttons.

Display size and touch rotation follow the Android display rotation
automatically, including when the screen rotates while the overlay is open
(the overlay surface is recreated once at the new size). No env variable is
required; `ANI_TOUCH_ROTATION=90/180/270` can still override it.
Target-specific class/method offsets are kept at the top of the file
(`kRva*` constants). They match the dumped arm64 `libil2cpp.so` for this
example and will need updating for a different game version.

## Requirements

- Rooted Android device (Magisk is fine).
- Android NDK r25 or newer (built here with NDK r28).
- The same Sniper 3D build installed on the device.
- Display size and touch rotation are auto-detected from the current display
  rotation, so you can start the overlay before opening the game and it will
  resize/remap itself when the game switches to landscape. You only need
  `ANI_TOUCH_ROTATION=90` (or `180`/`270`) as an override if your ROM reports
  the display rotation incorrectly.

## Author and project

- Created by **Mahadi Bin Iqbal**
- Email: `islammdmahadi943@gmail.com`
- This example is part of the **android-native-imgui** project.

## Build

From the repository root:

CMake target (builds the shared source in `example-mode-menu/sniper_3d/jni/main.cpp`):

```sh
make build TARGET=example_esp_example ABI=arm64-v8a
```

Output:

```text
build/arm64-v8a/examples/example_esp_example
```

AIDE project: open the folder `example-mode-menu/sniper_3d` in AIDE Plus. It is a
self-contained AIDE project with `jni/main.cpp` (relative `ANI_PROJECT_DIR := .`),
`jni/Android.mk` and `jni/Application.mk`. From a terminal at the repo root you can
also build it through the normal AIDE build path:

```sh
AIDE/build.sh arm64-v8a mode-menu:sniper_3d
```

The output binary lands in `build/aide/arm64-v8a/mode-menu/sniper_3d/libs/arm64-v8a/android-native-imgui`.

## Run

```sh
adb push build/arm64-v8a/examples/example_esp_example /data/local/tmp/esp_example
adb shell chmod 755 /data/local/tmp/esp_example
adb shell "su -c '/data/local/tmp/esp_example'"
```

1. Open Sniper 3D and start a mission.
2. The overlay says **Game found**. Press **Attach to Sniper 3D**.
3. Turn on **ESP** to see boxes on real enemies.
4. Turn on **Aimbot** to gently move aim toward the nearest enemy inside the
   circle.
5. Press **Detach** or **Exit** when finished.

## Notes and limitations

- Process lookup, attach and detach run through `ani::async`, and enemy
  scanning runs on a background worker thread, so the overlay menu stays
  responsive. External reads/calls pause the game main thread only for a few
  milliseconds per scan; short game hitches are possible on slow devices.
- ESP only shows enemies that are in front of the camera and currently loaded
  by the mission.
- Aimbot uses touch movement only; it does not shoot automatically.
- The aim line style can be changed from the **Customize** button; the window
  can be collapsed to its title bar with the arrow in the title bar.
- If the device rotates (for example portrait launcher to landscape game), the
  overlay rebuilds its surface at the new size and updates touch mapping, so
  dragging and buttons stay aligned.
- If the game updates, offsets will change and the example will stop finding
  enemies until the `kRva*` constants are refreshed.
