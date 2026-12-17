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

if [ "$MODE" = "run" ]; then
    banner_sub="Push, chmod and run as root · $ABI"
else
    banner_sub="Push binary to device · $ABI"
fi

ani_banner "android-native-imgui" "$banner_sub"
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

bin_paths=()
bin_rels=()
bin_names=()
bin_labels=()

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
    if [ "$stem" = "main" ]; then
        target="android-native-imgui"
        label="Workspace · main"
    else
        target="android-native-imgui-$stem"
        label="Workspace · $stem"
    fi
    path="$BUILD_ABS/$target"
    if [ -f "$path" ]; then
        bin_paths+=("$path")
        bin_rels+=("$(display_path "$path")")
        bin_names+=("$target")
        bin_labels+=("$label")
    fi
done

if [ -d "$BUILD_ABS/examples" ]; then
    for path in "$BUILD_ABS"/examples/example_*; do
        if [ ! -f "$path" ]; then
            continue
        fi
        name="$(basename "$path")"
        pretty="${name#example_}"
        pretty="${pretty//_/ }"
        bin_paths+=("$path")
        bin_rels+=("$(display_path "$path")")
        bin_names+=("$name")
        bin_labels+=("Example · $pretty")
    done
fi

AIDE_ABS="$ROOT/build/aide/$ABI"
path="$AIDE_ABS/libs/$ABI/android-native-imgui"
if [ -f "$path" ]; then
    bin_paths+=("$path")
    bin_rels+=("$(display_path "$path")")
    bin_names+=("aide-main")
    bin_labels+=("AIDE · main")
fi

if [ -d "$AIDE_ABS/added" ]; then
    for path in "$AIDE_ABS"/added/*/libs/"$ABI"/android-native-imgui; do
        if [ ! -f "$path" ]; then
            continue
        fi
        stem="${path#"$AIDE_ABS/added/"}"
        stem="${stem%%/*}"
        bin_paths+=("$path")
        bin_rels+=("$(display_path "$path")")
        bin_names+=("aide-$stem")
        bin_labels+=("AIDE · $stem")
    done
fi

if [ -d "$AIDE_ABS/examples" ]; then
    for path in "$AIDE_ABS"/examples/*/libs/"$ABI"/android-native-imgui; do
        if [ ! -f "$path" ]; then
            continue
        fi
        stem="${path#"$AIDE_ABS/examples/"}"
        stem="${stem%%/*}"
        pretty="${stem//_/ }"
        bin_paths+=("$path")
        bin_rels+=("$(display_path "$path")")
        bin_names+=("aide-example_$stem")
        bin_labels+=("AIDE example · $pretty")
    done
fi

if [ "${#bin_paths[@]}" -eq 0 ]; then
    ani_error "No built binaries found for ABI=$ABI in $(display_path "$BUILD_ABS")"
    printf '  %sBuild first:%s make main ABI=%s   or   make all ABI=%s   or   make aide ABI=%s\n' "$C_DIM" "$C_RESET" "$ABI" "$ABI" "$ABI" >&2
    exit 1
fi

selected_bin=-1
if [ -n "$SELECT_BINARY" ]; then
    if [[ "$SELECT_BINARY" =~ ^[0-9]+$ ]]; then
        if [ "$SELECT_BINARY" -ge 1 ] && [ "$SELECT_BINARY" -le "${#bin_paths[@]}" ]; then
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
            aide-example:*|example:*)
                wanted="aide-example_${wanted#*:}"
                ;;
        esac
        for i in "${!bin_names[@]}"; do
            if [ "$wanted" = "${bin_names[$i]}" ] || [ "$wanted" = "${bin_rels[$i]}" ] || [ "$wanted" = "${bin_paths[$i]}" ]; then
                selected_bin="$i"
                break
            fi
        done
        if [ "$selected_bin" -eq -1 ]; then
            for i in "${!bin_names[@]}"; do
                if [ "example_$wanted" = "${bin_names[$i]}" ] || [ "$wanted" = "${bin_names[$i]#example_}" ] || [ "aide-example_$wanted" = "${bin_names[$i]}" ]; then
                    selected_bin="$i"
                    break
                fi
            done
        fi
    fi
    if [ "$selected_bin" -eq -1 ]; then
        ani_error "Unknown or unbuilt binary: $SELECT_BINARY"
        printf '  %sAvailable binaries:%s %s\n' "$C_DIM" "$C_RESET" "${bin_names[*]}" >&2
        exit 1
    fi
elif [ "${#bin_names[@]}" -eq 1 ]; then
    selected_bin=0
else
    ani_section "Binaries"
    for i in "${!bin_names[@]}"; do
        printf '  %s%2d)%s %-34s %s%s%s\n' "$C_GREEN" "$((i + 1))" "$C_RESET" "${bin_labels[$i]}" "$C_DIM" "${bin_rels[$i]}" "$C_RESET"
    done
    if [ ! -d "$BUILD_ABS/examples" ]; then
        printf '\n  %sExamples are not built for %s yet (run: make all ABI=%s).%s\n' "$C_DIM" "$ABI" "$ABI" "$C_RESET"
    fi
    if [ ! -t 0 ]; then
        ani_error "Multiple binaries available. Choose one with BINARY=<number|name>"
        printf '  %sAvailable binaries:%s %s\n' "$C_DIM" "$C_RESET" "${bin_names[*]}" >&2
        exit 1
    fi
    while true; do
        printf '\n  %s%s Select binary [1-%d]:%s ' "$C_CYAN$C_BOLD" "$S_ARROW" "${#bin_names[@]}" "$C_RESET"
        if ! IFS= read -r choice; then
            printf '\n'
            ani_error "No binary selected"
            exit 1
        fi
        if [[ "$choice" =~ ^[0-9]+$ ]] && [ "$choice" -ge 1 ] && [ "$choice" -le "${#bin_names[@]}" ]; then
            selected_bin=$((choice - 1))
            break
        fi
        ani_error "Invalid selection: $choice"
    done
fi

sel_bin_path="${bin_paths[$selected_bin]}"
sel_bin_rel="${bin_rels[$selected_bin]}"
sel_bin_name="${bin_names[$selected_bin]}"
sel_bin_label="${bin_labels[$selected_bin]}"
remote_path="/data/local/tmp/$sel_bin_name"

ani_heading "Binary" "$sel_bin_label"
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
