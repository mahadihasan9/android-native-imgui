#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/scripts/colors.sh"

MODE="${1:-push}"
ABI="${2:-arm64-v8a}"
BUILD_DIR="${3:-build}"
SELECT_DEVICE="${4:-${DEVICE:-${ANDROID_SERIAL:-}}}"
SELECT_BINARY="${5:-${BINARY:-}}"
BUILD_JOBS="${6:-${JOBS:-4}}"

case "$MODE" in
    push|run) ;;
    *)
        ani_error "Unknown mode: $MODE (expected push or run)"
        exit 1
        ;;
esac

find_adb() {
    if [ -n "${ADB:-}" ]; then
        if [ -x "$ADB" ] || command -v "$ADB" >/dev/null 2>&1; then
            printf '%s\n' "$ADB"
            return 0
        fi
        return 1
    fi
    if command -v adb >/dev/null 2>&1; then
        command -v adb
        return 0
    fi
    local candidates=()
    if [ -n "${ANDROID_HOME:-}" ]; then
        candidates+=("$ANDROID_HOME/platform-tools/adb")
    fi
    if [ -n "${ANDROID_SDK_ROOT:-}" ]; then
        candidates+=("$ANDROID_SDK_ROOT/platform-tools/adb")
    fi
    candidates+=(
        "$HOME/Android/Sdk/platform-tools/adb"
        "$HOME/android-sdk/platform-tools/adb"
        "$HOME/Library/Android/sdk/platform-tools/adb"
    )
    if [ -n "${PREFIX:-}" ]; then
        candidates+=("$PREFIX/bin/adb")
    fi
    local candidate
    for candidate in "${candidates[@]}"; do
        if [ -x "$candidate" ]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

if ! ADB_BIN="$(find_adb)"; then
    ani_error "adb not found. Install Android platform-tools or add adb to PATH."
    exit 1
fi

if ! "$ADB_BIN" version >/dev/null 2>&1; then
    ani_error "adb failed to run: $ADB_BIN"
    exit 1
fi

if [[ "$BUILD_DIR" = /* ]]; then
    BUILD_ABS="$BUILD_DIR/$ABI"
else
    BUILD_ABS="$ROOT/$BUILD_DIR/$ABI"
fi

display_path() {
    local path="$1"
    if [[ "$path" == "$ROOT/"* ]]; then
        printf '%s\n' "${path#"$ROOT"/}"
    else
        printf '%s\n' "$path"
    fi
}

if [ "$MODE" = "run" ]; then
    banner_sub="Push, chmod and run as root · $ABI"
else
    banner_sub="Push binary to device · $ABI"
fi

ani_banner "android-native-imgui" "$banner_sub"

bin_keys=()
bin_labels=()
bin_paths=()
bin_rels=()
bin_kinds=()
bin_targets=()

add_target() {
    local key="$1"
    local label="$2"
    local path="$3"
    local kind="$4"
    local target="$5"
    bin_keys+=("$key")
    bin_labels+=("$label")
    bin_paths+=("$path")
    bin_rels+=("$(display_path "$path")")
    bin_kinds+=("$kind")
    bin_targets+=("$target")
}

workspace_files=()
for fixed in main.cpp tmp.cpp; do
    if [ -f "$ROOT/workspace/$fixed" ]; then
        workspace_files+=("$fixed")
    fi
done
for path in "$ROOT"/workspace/*.cpp; do
    if [ ! -f "$path" ]; then
        continue
    fi
    file="$(basename "$path")"
    if [ "$file" = "main.cpp" ] || [ "$file" = "tmp.cpp" ]; then
        continue
    fi
    workspace_files+=("$file")
done

for file in "${workspace_files[@]}"; do
    stem="${file%.cpp}"
    case "$file" in
        main.cpp)
            key="android-native-imgui"
            label="Workspace 1 - Toggle + notify design"
            ;;
        tmp.cpp)
            key="android-native-imgui-tmp"
            label="Workspace 2 - tmp.cpp (pure ImGui scratch)"
            ;;
        *)
            key="android-native-imgui-$stem"
            label="Workspace - ${stem//_/ }"
            ;;
    esac
    add_target "$key" "$label" "$BUILD_ABS/$key" "cmake" "$key"
done

for path in "$ROOT"/examples/*.cpp; do
    if [ ! -f "$path" ]; then
        continue
    fi
    stem="$(basename "$path" .cpp)"
    key="example_$stem"
    label="Example ${stem//_/ }"
    add_target "$key" "$label" "$BUILD_ABS/examples/$key" "cmake" "$key"
done

# Also register standalone mode-menu targets, which CMake places in examples/.
if [ -f "$ROOT/example-mode-menu/sniper_3d/jni/main.cpp" ]; then
    add_target "example_esp_example" "Example - Sniper 3D mode-menu" \
        "$BUILD_ABS/examples/example_esp_example" "cmake" "example_esp_example"
fi

AIDE_ABS="$ROOT/build/aide/$ABI"

if [ -f "$ROOT/AIDE/jni/main.cpp" ]; then
    add_target "aide-main" "AIDE main (AIDE/jni/main.cpp)" "$AIDE_ABS/libs/$ABI/android-native-imgui" "aide" "main"
fi

for mk in "$ROOT"/AIDE/jni/*/jni/Android.mk; do
    if [ ! -f "$mk" ]; then
        continue
    fi
    stem="$(basename "$(dirname "$(dirname "$mk")")")"
    [ "$stem" = "example" ] && continue
    add_target "aide-$stem" "AIDE - ${stem//_/ }" "$AIDE_ABS/added/$stem/libs/$ABI/android-native-imgui" "aide" "aide:$stem"
done

for path in "$ROOT"/AIDE/jni/example/*/jni/Android.mk; do
    if [ ! -f "$path" ]; then
        continue
    fi
    stem="$(basename "$(dirname "$(dirname "$path")")")"
    add_target "aide-example_$stem" "AIDE example ${stem//_/ }" "$AIDE_ABS/examples/$stem/libs/$ABI/android-native-imgui" "aide" "example:$stem"
done

count=${#bin_keys[@]}

ani_section "Files"
for i in "${!bin_keys[@]}"; do
    if [ -f "${bin_paths[$i]}" ]; then
        printf '  %s%2d)%s %-42s %s%s%s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "${bin_labels[$i]}" "$C_DIM" "${bin_rels[$i]}" "$C_RESET"
    else
        printf '  %s%2d)%s %-42s %s%s  [not built]%s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "${bin_labels[$i]}" "$C_DIM" "${bin_rels[$i]}" "$C_RESET"
    fi
done

selected_bin=-1
if [ -n "$SELECT_BINARY" ]; then
    if [[ "$SELECT_BINARY" =~ ^[0-9]+$ ]]; then
        if [ "$SELECT_BINARY" -ge 1 ] && [ "$SELECT_BINARY" -le "$count" ]; then
            selected_bin=$((SELECT_BINARY - 1))
        fi
    else
        wanted="$SELECT_BINARY"
        case "$wanted" in
            main|workspace/main|workspace/main.cpp)
                wanted="android-native-imgui"
                ;;
            tmp|workspace/tmp|workspace/tmp.cpp)
                wanted="android-native-imgui-tmp"
                ;;
            aide:main)
                wanted="aide-main"
                ;;
            aide:*)
                wanted="aide-${wanted#aide:}"
                ;;
            example:*)
                wanted="example_${wanted#example:}"
                ;;
            aide-example:*)
                wanted="aide-example_${wanted#aide-example:}"
                ;;
        esac
        for i in "${!bin_keys[@]}"; do
            if [ "$wanted" = "${bin_keys[$i]}" ] || [ "$wanted" = "${bin_rels[$i]}" ] || [ "$wanted" = "${bin_paths[$i]}" ]; then
                selected_bin="$i"
                break
            fi
        done
        if [ "$selected_bin" -eq -1 ]; then
            for i in "${!bin_keys[@]}"; do
                case "${bin_keys[$i]}" in
                    example_*)
                        if [ "$wanted" = "${bin_keys[$i]#example_}" ]; then
                            selected_bin="$i"
                            break
                        fi
                        ;;
                    aide-example_*)
                        if [ "$wanted" = "${bin_keys[$i]#aide-example_}" ]; then
                            selected_bin="$i"
                            break
                        fi
                        ;;
                    aide-*)
                        if [ "$wanted" = "${bin_keys[$i]#aide-}" ]; then
                            selected_bin="$i"
                            break
                        fi
                        ;;
                esac
            done
        fi
    fi
    if [ "$selected_bin" -eq -1 ]; then
        ani_error "Unknown target: $SELECT_BINARY"
        printf '  %sAvailable targets:%s %s\n' "$C_DIM" "$C_RESET" "${bin_keys[*]}" >&2
        exit 1
    fi
elif [ ! -t 0 ]; then
    ani_error "No terminal detected. Choose a target with BINARY=<number|name>"
    printf '  %sAvailable targets:%s %s\n' "$C_DIM" "$C_RESET" "${bin_keys[*]}" >&2
    exit 1
else
    while true; do
        printf '\n  %s%s Select file [1-%d]:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "$count" "$C_RESET"
        if ! IFS= read -r choice; then
            printf '\n'
            ani_error "No file selected"
            exit 1
        fi
        if [[ "$choice" =~ ^[0-9]+$ ]] && [ "$choice" -ge 1 ] && [ "$choice" -le "$count" ]; then
            selected_bin=$((choice - 1))
            break
        fi
        ani_error "Invalid selection: $choice"
    done
fi

sel_key="${bin_keys[$selected_bin]}"
sel_label="${bin_labels[$selected_bin]}"
sel_bin_path="${bin_paths[$selected_bin]}"
sel_bin_rel="${bin_rels[$selected_bin]}"
sel_kind="${bin_kinds[$selected_bin]}"
sel_target="${bin_targets[$selected_bin]}"
remote_path="/data/local/tmp/$sel_key"

if [ ! -f "$sel_bin_path" ]; then
    ani_heading "Build" "$sel_label is not built yet · ABI=$ABI"
    if [ "$sel_kind" = "cmake" ]; then
        make --no-print-directory -C "$ROOT" build TARGET="$sel_target" ABI="$ABI" BUILD_DIR="$BUILD_DIR" JOBS="$BUILD_JOBS"
    else
        bash "$ROOT/AIDE/build.sh" "$ABI" "$sel_target" "$BUILD_JOBS"
    fi
    if [ ! -f "$sel_bin_path" ]; then
        ani_error "Build finished but binary was not found: $sel_bin_rel"
        exit 1
    fi
fi

if ! devices_output="$("$ADB_BIN" devices -l 2>/dev/null)"; then
    ani_error "adb devices failed. Restart the adb server with: adb kill-server && adb start-server"
    exit 1
fi

device_serials=()
device_states=()
device_models=()

while IFS= read -r line; do
    if [ -z "$line" ]; then
        continue
    fi
    case "$line" in
        "List of devices attached"|"* daemon "*) continue ;;
    esac
    serial="${line%%[[:space:]]*}"
    rest="${line#"$serial"}"
    rest="${rest#"${rest%%[![:space:]]*}"}"
    state="${rest%%[[:space:]]*}"
    model=""
    for token in $rest; do
        case "$token" in
            model:*)
                model="${token#model:}"
                model="${model//_/ }"
                ;;
        esac
    done
    device_serials+=("$serial")
    device_states+=("$state")
    device_models+=("$model")
done <<< "$devices_output"

usable_indices=()
unavailable_indices=()
for i in "${!device_serials[@]}"; do
    if [ "${device_states[$i]}" = "device" ]; then
        usable_indices+=("$i")
    else
        unavailable_indices+=("$i")
    fi
done

if [ "${#usable_indices[@]}" -eq 0 ]; then
    if [ "${#device_serials[@]}" -eq 0 ]; then
        ani_error "No Android device connected"
        printf '  %sConnect a rooted device with USB debugging enabled, authorize this computer, then run: adb devices -l%s\n' "$C_DIM" "$C_RESET" >&2
        exit 1
    fi
    ani_error "No authorized Android device found"
    for i in "${unavailable_indices[@]}"; do
        printf '  %s%s%s %s (%s)\n' "$C_YELLOW" "$S_WARN" "$C_RESET" "${device_serials[$i]}" "${device_states[$i]}" >&2
    done
    printf '  %sAuthorize USB debugging on the device or reconnect it, then run: adb devices -l%s\n' "$C_DIM" "$C_RESET" >&2
    exit 1
fi

u_serial=()
u_display=()
u_android=()
u_abi=()

for index in "${usable_indices[@]}"; do
    serial="${device_serials[$index]}"
    fallback_model="${device_models[$index]}"
    props=""
    props="$("$ADB_BIN" -s "$serial" shell 'echo "$(getprop ro.product.manufacturer)|$(getprop ro.product.model)|$(getprop ro.product.marketname)|$(getprop ro.product.device)|$(getprop ro.build.version.release)|$(getprop ro.build.version.sdk)|$(getprop ro.product.cpu.abi)"' 2>/dev/null | tr -d '\r' | head -n1 || true)"
    IFS='|' read -r manuf model market codename release sdk abi <<< "$props"
    if [ -z "$model" ]; then
        model="$fallback_model"
    fi
    pretty_manuf="$manuf"
    if [[ "$manuf" =~ ^[a-z]+$ ]]; then
        pretty_manuf="${manuf^}"
    fi
    model_lc="${model,,}"
    manuf_lc="${manuf,,}"
    market_lc="${market,,}"
    display=""
    if [ -n "$market" ]; then
        display="$market"
        if [ -n "$manuf" ]; then
            case "$market_lc" in
                "$manuf_lc"*) ;;
                *) display="$pretty_manuf $market" ;;
            esac
        fi
        if [ -n "$model" ]; then
            display="$display ($model)"
        fi
    elif [ -n "$manuf" ] && [ -n "$model" ]; then
        case "$model_lc" in
            "$manuf_lc"*) display="$model" ;;
            *) display="$pretty_manuf $model" ;;
        esac
    elif [ -n "$model" ]; then
        display="$model"
    else
        display="$serial"
    fi
    if [ -n "$release" ] && [ -n "$sdk" ]; then
        android="Android $release (API $sdk)"
    elif [ -n "$release" ]; then
        android="Android $release"
    elif [ -n "$sdk" ]; then
        android="API $sdk"
    else
        android="Android unknown"
    fi
    if [ -z "$abi" ]; then
        abi="unknown"
    fi
    u_serial+=("$serial")
    u_display+=("$display")
    u_android+=("$android")
    u_abi+=("$abi")
done

ani_section "Devices"
for i in "${!u_serial[@]}"; do
    printf '  %s%2d)%s %s%s%s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "$C_BOLD" "${u_display[$i]}" "$C_RESET"
    printf '      %s%s  ·  %s  ·  %s%s\n' "$C_DIM" "${u_serial[$i]}" "${u_android[$i]}" "${u_abi[$i]}" "$C_RESET"
done
for index in "${unavailable_indices[@]}"; do
    printf '  %s%s%s %s (%s)\n' "$C_YELLOW" "$S_WARN" "$C_RESET" "${device_serials[$index]}" "${device_states[$index]}"
done
if [ "${#unavailable_indices[@]}" -gt 0 ]; then
    printf '  %sUnavailable devices cannot be selected until authorized.%s\n' "$C_DIM" "$C_RESET"
fi

selected_device=-1
if [ -n "$SELECT_DEVICE" ]; then
    for i in "${!u_serial[@]}"; do
        if [ "$SELECT_DEVICE" = "${u_serial[$i]}" ]; then
            selected_device="$i"
            break
        fi
    done
    if [ "$selected_device" -eq -1 ]; then
        ani_error "Device not found or not authorized: $SELECT_DEVICE"
        printf '  %sAvailable serials:%s %s\n' "$C_DIM" "$C_RESET" "${u_serial[*]}" >&2
        exit 1
    fi
elif [ "${#u_serial[@]}" -eq 1 ]; then
    selected_device=0
else
    if [ ! -t 0 ]; then
        ani_error "Multiple devices connected. Choose one with DEVICE=<serial>"
        printf '  %sAvailable serials:%s %s\n' "$C_DIM" "$C_RESET" "${u_serial[*]}" >&2
        exit 1
    fi
    while true; do
        printf '\n  %s%s Select device [1-%d]:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "${#u_serial[@]}" "$C_RESET"
        if ! IFS= read -r choice; then
            printf '\n'
            ani_error "No device selected"
            exit 1
        fi
        if [[ "$choice" =~ ^[0-9]+$ ]] && [ "$choice" -ge 1 ] && [ "$choice" -le "${#u_serial[@]}" ]; then
            selected_device=$((choice - 1))
            break
        fi
        ani_error "Invalid selection: $choice"
    done
fi

sel_serial="${u_serial[$selected_device]}"
sel_display="${u_display[$selected_device]}"
sel_android="${u_android[$selected_device]}"
sel_abi="${u_abi[$selected_device]}"

ani_heading "Device" "$sel_display"
ani_kv "Serial" "$sel_serial"
ani_kv "OS" "$sel_android"
ani_kv "ABI" "$sel_abi"

ani_heading "Binary" "$sel_label"
ani_kv "Local" "$sel_bin_rel"
ani_kv "Remote" "$remote_path"

ani_heading "Push" "to $remote_path"
push_output=""
if ! push_output="$("$ADB_BIN" -s "$sel_serial" push "$sel_bin_path" "$remote_path" 2>&1)"; then
    ani_error "adb push failed"
    if [ -n "$push_output" ]; then
        printf '%s\n' "$push_output" >&2
    fi
    exit 1
fi
ani_ok "Pushed" "$remote_path"

chmod_output=""
if ! chmod_output="$("$ADB_BIN" -s "$sel_serial" shell "chmod 755 $remote_path" 2>&1)"; then
    ani_error "chmod failed on device"
    if [ -n "$chmod_output" ]; then
        printf '%s\n' "$chmod_output" >&2
    fi
    exit 1
fi
ani_ok "Permissions" "755"

if [ "$MODE" = "push" ]; then
    ani_success "Push complete: $sel_display"
    printf '  %sRun as root on the device:%s su -c %s\n' "$C_DIM" "$C_RESET" "$remote_path"
    exit 0
fi

ani_heading "Run" "su -c $remote_path"
printf '  %sDevice output (close the app on the phone to return):%s\n\n' "$C_DIM" "$C_RESET"
set +e
"$ADB_BIN" -s "$sel_serial" shell "su -c $remote_path"
run_status=$?
set -e
if [ "$run_status" -ne 0 ]; then
    ani_error "Run failed with status $run_status"
    printf '  %sCheck that the device is rooted, su is available, and the binary ABI matches the device (%s).%s\n' "$C_DIM" "$sel_abi" "$C_RESET" >&2
    exit "$run_status"
fi
ani_success "Finished on $sel_display"
