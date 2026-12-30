# Battle Royale ESP - example-mode-menu/battle_royale_offline

Clean 2D ESP menu for the **offline** Unity IL2CPP game **SWAT Fire Battleground**
(in-game title: *Battle Royale League*, package
`com.offlinexgames.SwatFireBattleground`, arm64-v8a).

## Disclaimer

This folder is provided **strictly for education and research**.

- Use it only on **offline games**, on a device you own, or in a test environment
  you control.
- Do **not** use it in online or competitive games, and do not use it to gain an
  unfair advantage over other players.
- Do not redistribute game files, APKs or dump output. Game assets and code
  belong to their respective owners.
- The authors are not responsible for account bans, damaged devices, data loss
  or any other damage caused by using this example.
- If you are not the owner of the target device or you do not have permission to
  test on it, do not use this project.

## Target game

| Field | Value |
| --- | --- |
| Game | SWAT Fire Battleground / Battle Royale League |
| Package | `com.offlinexgames.SwatFireBattleground` |
| Engine | Unity 2023.2.22f1, IL2CPP, arm64-v8a |
| Version used | 0.5 (versionCode 5) |
| APK download | [Android Native ImGui Telegram](https://t.me/android_native_imgui/25) |

## Screenshot

![Battle Royale ESP overlay showing enemy boxes, health bars and distance labels](screenshot.jpg)

## What this menu does

All source and the AIDE project live in
`example-mode-menu/battle_royale_offline/` (open this folder in AIDE, it
contains `jni/`). The example source is
`example-mode-menu/battle_royale_offline/jni/main.cpp`.

- **Attach / Detach** to the running game process (root required).
- **ESP** - draws a box, HP bar, distance label and optional snapline for every
  live hostile enemy in the current mission. This example is ESP only: there is
  no aimbot or auto-aim in `jni/main.cpp`.
- **Max distance** slider (10-300 m), shown while ESP is enabled.
- **Customize** window - box, health bar, distance, line on/off, line start
  (top, bottom, center), thickness, color and Reset.
- **Block screenshot** toggle (hides the overlay from screenshots/recording).
- **Enemies detected** counter plus enemy list / alive / hostile counts.
- Collapsible **Diagnostics** section (registry, camera, Unity screen size and
  scan time) to make offset debugging easy after a game update.

The menu uses the same attach/trace/draw layout as the
[Sniper 3D example](../sniper_3d/README.md), but reads the game through
`unityscan` and `kittymemory`:

1. `KittyMemoryMgr` attaches externally to
   `com.offlinexgames.SwatFireBattleground` (`EK_MEM_OP_SYSCALL`, no
   injection) and finds `libil2cpp.so`.
2. `unityscan::Scanner` resolves the `NPCRegistry` class by name, scans the live
   `NPCRegistry` object and reads its `Npcs` (`List<AI>`) entries.
3. Each `AI` is filtered with `spawned`, `factionNum != 1` and `hitPoints > 0`.
   Its position comes from `Transform.get_position(myTransform)` and its head
   from `myTransform.y + eyeHeight`.
4. `Camera.WorldToScreenPoint` projects feet and head to screen pixels, and the
   overlay draws the 2D box, health bar, distance text and snapline.
5. The worker thread briefly attaches to the game thread once per scan
   (about 8 times per second), makes the remote calls and detaches again. The
   game is left untouched between scans.

## Offsets used (from `Dump0/dump.cs`)

| Item | Offset / RVA |
| --- | --- |
| `NPCRegistry.Npcs` (`List<AI>`) | field `+0x28` |
| `List<T>._items` / `_size` | `+0x10` / `+0x18` |
| `AI.spawned` | field `+0x20` |
| `AI.CharacterDamageComponent` | field `+0x70` |
| `AI.factionNum` (1 = friendly, 2/3 = hostile) | field `+0xF0` |
| `AI.myTransform` | field `+0x100` |
| `AI.eyeHeight` | field `+0x22C` |
| `CharacterDamage.hitPoints` / `initialHitPoints` | `+0x38` / `+0x3C` |
| `Transform.get_position()` | RVA `0x1DACDD0` |
| `Camera.get_main()` | RVA `0x1D71BF0` |
| `Camera.WorldToScreenPoint(Vector3)` | RVA `0x1D7194C` |
| `Screen.get_width()` / `get_height()` | RVA `0x1D7A074` / `0x1D7A09C` |

Target-specific offsets are kept together at the top of `jni/main.cpp`. They
match the dumped arm64 `libil2cpp.so` for this example and must be refreshed if
the game updates.

## Requirements

- Rooted Android device (Magisk is fine).
- Android NDK r25 or newer (built here with NDK r28).
- The same SWAT Fire Battleground build installed on the device.

## Build

From the repository root, build the CMake target:

```sh
make build TARGET=example_battle_royale_esp ABI=arm64-v8a
```

Output:

```text
build/arm64-v8a/examples/example_battle_royale_esp
```

AIDE project: open the folder `example-mode-menu/battle_royale_offline` in AIDE Plus.
It is a self-contained AIDE project with `jni/main.cpp` (relative `ANI_PROJECT_DIR := .`),
`jni/Android.mk` and `jni/Application.mk`. From a terminal at the repo root you can
also build it through the normal AIDE build path:

```sh
AIDE/build.sh arm64-v8a mode-menu:battle_royale_offline
```

The output binary lands in `build/aide/arm64-v8a/mode-menu/battle_royale_offline/libs/arm64-v8a/android-native-imgui`.

## Run

```sh
adb push build/arm64-v8a/examples/example_battle_royale_esp /data/local/tmp/battle_royale_esp
adb shell chmod 755 /data/local/tmp/battle_royale_esp
adb shell "su -c '/data/local/tmp/battle_royale_esp'"
```

1. Open SWAT Fire Battleground and start a mission so enemies are spawned.
2. Start the overlay; it shows **Game found**. Press **Attach to Battle Royale**.
3. Turn on **ESP** to see boxes on real enemies (enabled by default).
4. Use **Customize** for box/health/distance and the snapline style.
5. Press **Detach** or **Exit** when finished.

Touches outside the menu window are passed through to the game, so you can
still move and shoot while the overlay is open. **Touch through** is only needed
if you want every touch (including menu touches) to reach the game.

## Notes and limitations

- Process lookup, attach and detach run through `ani::async`, and enemy
  scanning runs on a background worker thread, so the overlay menu stays
  responsive. External reads/calls pause the game thread only for a few
  milliseconds per scan; short game hitches are possible on slow devices.
- ESP only shows enemies that are spawned, alive, in front of the camera and
  currently loaded by the mission.
- The box width is estimated from the projected head-to-feet height. Distance
  is the camera depth reported by `WorldToScreenPoint`.
- If the game updates, dump the new `libil2cpp.so` / `global-metadata.dat`, then
  refresh the offsets and RVAs at the top of `jni/main.cpp`.
- Switch back to a previous scene or launch a new mission: the menu detects the
  destroyed registry and re-discovers the live one.

## Author and project

- Created by **Mahadi Bin Iqbal**
- Email: `islammdmahadi943@gmail.com`
- This example is part of the **android-native-imgui** project.
