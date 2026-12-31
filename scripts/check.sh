#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ABI="${1:-${ABI:-arm64-v8a}}"
source "$ROOT/scripts/colors.sh"

FAIL=0
WARN=0
CHECKS=0
PASSED=0

is_desktop_host() {
    if [ -n "${PREFIX:-}" ] && [[ "${PREFIX}" == *com.termux* ]]; then
        return 1
    fi
    if [ -f /system/build.prop ] || [ -x /system/bin/app_process ]; then
        return 1
    fi
    return 0
}

pass() {
    CHECKS=$((CHECKS + 1))
    PASSED=$((PASSED + 1))
    ani_ok "$@"
}

fail() {
    CHECKS=$((CHECKS + 1))
    FAIL=$((FAIL + 1))
    ani_fail "$@"
}

warn() {
    WARN=$((WARN + 1))
    ani_warn "$@"
}

meta_value() {
    local file="$1"
    local key="$2"
    grep -m1 "^${key}=" "$file" 2>/dev/null | cut -d= -f2- || true
}

ani_banner "android-native-imgui" "environment and library check"
ani_kv "os" "$(uname -s)"
ani_kv "arch" "$(uname -m)"
if [ -n "${PREFIX:-}" ] && [[ "${PREFIX}" == *com.termux* ]]; then
    ani_kv "environment" "Termux (${PREFIX})"
else
    ani_kv "environment" "${TERM_PROGRAM:-shell}"
fi
ani_kv "project" "$ROOT"

ani_section "Tools"
for tool in cmake ninja make python3 git; do
    if command -v "$tool" >/dev/null 2>&1; then
        pass "$tool" "$("$tool" --version 2>/dev/null | head -n1)"
    elif [ "$tool" = "cmake" ] || [ "$tool" = "make" ] || [ "$tool" = "python3" ]; then
        fail "$tool" "missing"
    else
        warn "$tool" "missing (optional)"
    fi
done

ani_section "Android NDK"
NDK="$(bash "$ROOT/scripts/find_ndk.sh" 2>/dev/null || true)"
if [ -n "$NDK" ]; then
    version="$(grep -m1 'Pkg.Revision' "$NDK/source.properties" 2>/dev/null | cut -d= -f2- | xargs || true)"
    pass "ndk" "${version:+r$version  }$NDK"
else
    fail "ndk" "not found"
    printf '      %sSet ANDROID_NDK_HOME or run: make NDK=/path/to/ndk%s\n' "$C_DIM" "$C_RESET"
fi

if is_desktop_host; then
    ani_section "VS Code"
    if [ -n "$NDK" ] && command -v python3 >/dev/null 2>&1; then
        vscode_out="$(python3 "$ROOT/scripts/vscode_config.py" "$ROOT" "$NDK" "$ABI" 2>&1)"
        vscode_status=$?
        if [ "$vscode_status" -eq 0 ]; then
            pass "VS Code config" "$vscode_out"
        else
            fail "VS Code config" "${vscode_out:-generation failed}"
        fi
    elif [ -z "$NDK" ]; then
        warn "VS Code config" "skipped (NDK not found)"
    else
        warn "VS Code config" "skipped (python3 missing)"
    fi
fi

ani_section "Libraries"
for file in "$ROOT"/core/*/*.txt "$ROOT"/libs/*/*.txt; do
    [ -f "$file" ] || continue
    grep -q '^name=' "$file" || continue
    name="$(meta_value "$file" name)"
    path="$(meta_value "$file" path)"
    compile="$(meta_value "$file" compile)"
    if [ -z "$name" ] || [ -z "$compile" ] || [ -z "$path" ] || [ ! -d "$ROOT/$path" ]; then
        fail "${name:-unnamed}" "${compile:-missing compile}  ${path:-missing path}"
    else
        pass "$name" "$(printf '%-18s %s' "$compile" "$path")"
    fi
done

VERIFY_OUTPUT="$(python3 "$ROOT/scripts/libraries.py" verify "$ROOT" 2>&1)"
VERIFY_STATUS=$?
if [ "$VERIFY_STATUS" -eq 0 ]; then
    pass "metadata and wiring" "consistent"
else
    fail "metadata and wiring" "problems found"
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        printf '      %s-%s %s%s%s\n' "$C_RED" "$C_RESET" "$C_RED" "$line" "$C_RESET"
    done <<< "$VERIFY_OUTPUT"
fi

ani_section "Library wiring"
check_file() {
    local label="$1"
    local file="$2"
    if [ -f "$ROOT/$file" ]; then
        pass "$label" "ok"
    else
        fail "$label" "missing ($file)"
    fi
}

check_file "library metadata tool" "scripts/libraries.py"
check_file "feature scanner" "scripts/features.py"
check_file "feature shell fallback" "scripts/features.sh"
check_file "VS Code config generator" "scripts/vscode_config.py"
check_file "colors and output helpers" "scripts/colors.sh"
check_file "generated CMake wiring" "libs/libraries.cmake"
check_file "generated AIDE wiring" "libs/libraries.mk"
check_file "AIDE install helper" "libs/install.sh"
check_file "AIDE remove helper" "libs/remove.sh"
check_file "keystone headers" "libs/keystone/include/keystone/keystone.h"
check_file "keystone metadata" "libs/keystone/keystone.txt"
check_file "keystone arm64-v8a" "libs/keystone/libs-android/arm64-v8a/libkeystone.a"
check_file "keystone armeabi-v7a" "libs/keystone/libs-android/armeabi-v7a/libkeystone.a"
check_file "keystone x86" "libs/keystone/libs-android/x86/libkeystone.a"
check_file "keystone x86_64" "libs/keystone/libs-android/x86_64/libkeystone.a"

ani_section "Compile rules"
check_file "imgui" "core/imgui/imgui.cpp"
check_file "imgui opengl3 backend" "core/imgui/backends/imgui_impl_opengl3.cpp"
check_file "native surface" "core/native_surface/ANativeWindowCreator.h"
check_file "android version support" "core/native_surface/AndroidVersionSupport.h"
check_file "kittymemoryex" "libs/kittymemoryex/KittyMemoryEx/KittyMemoryMgr.hpp"
check_file "keystone" "libs/keystone/include/keystone/keystone.h"
check_file "imgui notify" "libs/imgui-notify/imgui_notify.h"
check_file "imgui notify metadata" "libs/imgui-notify/imgui_notify.txt"
check_file "imgui toggle" "libs/imgui-toggle/imgui_toggle.cpp"
check_file "imgui toggle metadata" "libs/imgui-toggle/imgui_toggle.txt"
check_file "imgui wheels" "libs/imgui-wheels/imgui-wheels.cpp"
check_file "imgui wheels header" "libs/imgui-wheels/imgui-wheels.h"
check_file "imgui wheels metadata" "libs/imgui-wheels/imgui-wheels.txt"
check_file "ui base header" "include/ani/ui.h"
check_file "ui notify header" "include/ani/ui/notify.h"
check_file "ui toggle header" "include/ani/ui/toggle.h"
check_file "ui wheel header" "include/ani/ui/wheel.h"
check_file "ui knob header" "include/ani/ui/knob.h"
check_file "ui spinner header" "include/ani/ui/spinner.h"
check_file "ui search header" "include/ani/ui/search.h"
check_file "ui filebrowser header" "include/ani/ui/filebrowser.h"
check_file "imgui knobs" "libs/imgui-knobs/imgui-knobs.h"
check_file "imgui knobs source" "libs/imgui-knobs/imgui-knobs.cpp"
check_file "imgui knobs metadata" "libs/imgui-knobs/imgui-knobs.txt"
check_file "imgui spinner" "libs/imgui-spinner/imspinner.h"
check_file "imgui spinner metadata" "libs/imgui-spinner/imgui-spinner.txt"
check_file "imgui spinner license" "libs/imgui-spinner/LICENSE.txt"
check_file "imgui search" "libs/imgui-search/imsearch.h"
check_file "imgui search source" "libs/imgui-search/imsearch.cpp"
check_file "imgui search metadata" "libs/imgui-search/imgui-search.txt"
check_file "imgui filebrowser" "libs/imgui-filebrowser/ImGuiFileBrowser.h"
check_file "imgui filebrowser source" "libs/imgui-filebrowser/ImGuiFileBrowser.cpp"
check_file "imgui filebrowser metadata" "libs/imgui-filebrowser/imgui-filebrowser.txt"
check_file "imgui datepicker" "libs/imgui-datepicker/ImGuiDatePicker.hpp"
check_file "imgui datepicker source" "libs/imgui-datepicker/ImGuiDatePicker.cpp"
check_file "imgui datepicker license" "libs/imgui-datepicker/LICENSE"
check_file "imgui datepicker metadata" "libs/imgui-datepicker/imgui-datepicker.txt"
check_file "imgui emarti datepicker" "libs/imgui-datepicker-emarti/imgui_datepicker.h"
check_file "imgui emarti datepicker lang" "libs/imgui-datepicker-emarti/imgui_datepickerlang.h"
check_file "imgui emarti datepicker license" "libs/imgui-datepicker-emarti/LICENSE"
check_file "imgui emarti datepicker metadata" "libs/imgui-datepicker-emarti/imgui-datepicker-emarti.txt"
check_file "ui datepicker header" "include/ani/ui/datepicker.h"
check_file "ui emarti datepicker header" "include/ani/ui/datepicker_emarti.h"
check_file "ui datetime header" "include/ani/ui/datetime.h"
check_file "ui libs aggregate header" "include/ani/ui/libs.h"
check_file "example 27" "examples/27_datetime_demo.cpp"
check_file "AIDE example 27" "AIDE/jni/example/27_datetime_demo/jni/Android.mk"
check_file "screenshot 27 datetime" "docs/screenshots/27_datetime_demo.png"
check_file "example 28" "examples/28_timer_demo.cpp"
check_file "AIDE example 28" "AIDE/jni/example/28_timer_demo/jni/Android.mk"
check_file "example 23" "examples/23_knobs_demo.cpp"
check_file "example 24" "examples/24_spinner_demo.cpp"
check_file "example 25" "examples/25_search_demo.cpp"
check_file "example 26" "examples/26_filebrowser_demo.cpp"
check_file "AIDE example 23" "AIDE/jni/example/23_knobs_demo/jni/Android.mk"
check_file "AIDE example 24" "AIDE/jni/example/24_spinner_demo/jni/Android.mk"
check_file "AIDE example 25" "AIDE/jni/example/25_search_demo/jni/Android.mk"
check_file "AIDE example 26" "AIDE/jni/example/26_filebrowser_demo/jni/Android.mk"
check_file "nlohmann json" "libs/nlohmann/nlohmann/json.hpp"
check_file "engine" "src/ani/engine.cpp"
check_file "workspace main" "workspace/main.cpp"
check_file "workspace tmp" "workspace/tmp.cpp"
check_file "example 07" "examples/07_http_get.cpp"
check_file "example 13" "examples/13_http_rest.cpp"
check_file "example 15" "examples/15_display_control.cpp"
check_file "example 16" "examples/16_image_terminal.cpp"
check_file "example 17" "examples/17_password_terminal.cpp"
check_file "example 18" "examples/18_simple_library.cpp"
check_file "example 19" "examples/19_video_player.cpp"
check_file "example 20" "examples/20_audio_player.cpp"
check_file "example 21" "examples/21_unityscan_scanner.cpp"
check_file "example 22" "examples/22_font_languages.cpp"
check_file "AIDE example 22" "AIDE/jni/example/22_font_languages/jni/Android.mk"
check_file "font header" "include/ani/font.h"
check_file "font implementation" "src/ani/font.cpp"
check_file "shaping implementation" "src/ani/shaping.cpp"
check_file "shaping header" "src/ani/shaping.h"
check_file "harfbuzz metadata" "libs/harfbuzz/harfbuzz.txt"
check_file "harfbuzz license" "libs/harfbuzz/COPYING"
check_file "bidi metadata" "libs/bidi/bidi.txt"
check_file "bidi license" "libs/bidi/LICENSE"
check_file "font registry" "FontList.txt"
check_file "font list helpers" "scripts/font_list.sh"
check_file "font map" "scripts/font_map.py"
check_file "font scanner" "scripts/select_fonts.py"
check_file "font embed script" "scripts/embed_fonts.py"
check_file "add font script" "scripts/add_font.sh"
check_file "rename font script" "scripts/rename_font.sh"
check_file "remove font script" "scripts/remove_font.sh"
check_file "font latin" "assets/fonts/NotoSans-Regular.ttf"
check_file "font bengali" "assets/fonts/NotoSansBengali-Regular.ttf"
check_file "font devanagari" "assets/fonts/NotoSansDevanagari-Regular.ttf"
check_file "font arabic" "assets/fonts/NotoSansArabic-Regular.ttf"
check_file "font urdu" "assets/fonts/NotoNastaliqUrdu-Regular.ttf"
check_file "font cjk" "assets/fonts/NotoSansCJK-Regular.ttc"
check_file "font license" "assets/fonts/OFL.txt"
check_file "examplelibs" "libs/examplelibs/examplelibs.cpp"
check_file "examplelibs header" "libs/examplelibs/include/examplelibs/examplelibs.h"
check_file "examplelibs metadata" "libs/examplelibs/examplelibs.txt"
check_file "terminal" "src/ani/terminal.cpp"
check_file "http client" "src/ani/net.cpp"
check_file "images" "libs/images/images.cpp"
check_file "images metadata" "libs/images/images.txt"
check_file "images header" "include/ani/images.h"
check_file "images stb" "libs/images/stb/stb_image.h"
check_file "video" "libs/video/video.cpp"
check_file "video metadata" "libs/video/video.txt"
check_file "video header" "include/ani/video.h"
check_file "audio" "libs/audio/audio.cpp"
check_file "audio metadata" "libs/audio/audio.txt"
check_file "audio header" "include/ani/audio.h"
check_file "volume header" "include/ani/volume.h"
check_file "volume implementation" "src/ani/volume.cpp"
check_file "example 29" "examples/29_volume_demo.cpp"
check_file "AIDE example 29" "AIDE/jni/example/29_volume_demo/jni/Android.mk"
check_file "game snake" "game_example/snake/jni/main.cpp"
check_file "game snake AIDE" "game_example/snake/jni/Android.mk"
check_file "game hill climb" "game_example/hill_climb/jni/main.cpp"
check_file "game hill climb AIDE" "game_example/hill_climb/jni/Android.mk"
check_file "game car" "game_example/car/jni/main.cpp"
check_file "game car AIDE" "game_example/car/jni/Android.mk"
check_file "game keypad game" "game_example/keypad_game/jni/main.cpp"
check_file "game keypad game AIDE" "game_example/keypad_game/jni/Android.mk"
check_file "workspace only script" "scripts/workspace_only.sh"
check_file "remove file script" "scripts/remove_file.sh"
check_file "game snake screenshot" "docs/screenshots/game_snake.png"
check_file "game hill climb screenshot" "docs/screenshots/game_hill_climb.png"
check_file "game car traffic screenshot" "docs/screenshots/game_car_traffic.png"
check_file "game keypad game screenshot" "docs/screenshots/game_keypad_game.png"
check_pattern() {
    local label="$1"
    local file="$2"
    local pattern="$3"
    if grep -Eq -- "$pattern" "$ROOT/$file"; then
        pass "$label" "ok"
    else
        fail "$label" "missing in $file"
    fi
}
check_absent() {
    local label="$1"
    local file="$2"
    local pattern="$3"
    if grep -Eq -- "$pattern" "$ROOT/$file"; then
        fail "$label" "unexpected in $file"
    else
        pass "$label" "ok"
    fi
}
check_pattern "CMake game wiring" "CMakeLists.txt" 'game_example/\*/jni/main\.cpp|ANI_GAME_SOURCES|game_\$\{game_name\}'
check_pattern "AIDE game build wiring" "AIDE/build.sh" 'build_game|game_example|game:\*'
check_pattern "AIDE game menu targets" "scripts/aide_menu.sh" 'game_example|game:\$stem'
check_pattern "Make menu game targets" "scripts/menu.sh" 'game_example|game_\$stem'
check_pattern "push run game targets" "scripts/push_run.sh" 'game_example|game_\$stem'
check_pattern "sync game AIDE projects" "scripts/sync_aide_examples.sh" "game_example"
check_pattern "README game examples" "README.md" "game_example/"
check_pattern "docs game examples" "docs.md" "game_example/"
check_pattern "AIDE README game examples" "AIDE/README.md" "game_example/"
check_pattern "CI stages game binaries" ".github/workflows/build.yaml" 'game_example/\*/jni/main\.cpp|dist/game_\$stem-\$abi'
check_pattern "Makefile workspace-only target" "Makefile" 'workspace-only:|workspace_only\.sh'
check_pattern "workspace-only removes examples" "scripts/workspace_only.sh" 'examples example-mode-menu game_example AIDE/jni/example'
check_pattern "workspace-only confirmation" "scripts/workspace_only.sh" 'FORCE=1|Type yes'
check_pattern "README workspace-only" "README.md" 'make workspace-only'
check_pattern "docs workspace-only" "docs.md" 'make workspace-only'
check_pattern "AIDE README workspace-only" "AIDE/README.md" 'make workspace-only'
check_pattern "README game screenshots" "README.md" 'game_snake\.png|game_car_traffic\.png|Mini-game screenshots'
check_pattern "Makefile remove-file target" "Makefile" 'remove-file:|remove_file\.sh'
check_pattern "Makefile remove-lib target" "Makefile" 'remove-lib:|remove_file\.sh.*library'
check_pattern "remove-file removes workspace" "scripts/remove_file.sh" 'workspace/\$NAME\.cpp'
check_pattern "remove-file removes AIDE project" "scripts/remove_file.sh" 'AIDE/jni/\$NAME'
check_pattern "remove-file refreshes library wiring" "scripts/remove_file.sh" 'libs/remove\.sh'
check_pattern "remove-file confirmation" "scripts/remove_file.sh" 'FORCE=1|Type yes'
check_absent "remove-file no Python dependency" "scripts/remove_file.sh" "python3"
check_pattern "README remove-file" "README.md" 'make remove-file'
check_pattern "docs remove-file" "docs.md" 'make remove-file'
check_pattern "AIDE README remove-file" "AIDE/README.md" 'make remove-file'
check_pattern "video audio and file APIs" "include/ani/video.h" "showVideoFile|audioOn|audioOff|audioEnabled|hasAudio"
check_pattern "audio player and file APIs" "include/ani/audio.h" "showAudio|hideAudio|closeAudio|audioVisible|audioOn|audioOff|audioEnabled"
check_pattern "video namespace API" "include/ani/video.h" "namespace ani|void showVideo\(const char \*path, bool separateWindow\)|kMaxVideoWidth|kMaxVideoHeight"
check_pattern "audio namespace API" "include/ani/audio.h" "namespace ani|void showAudio\("
check_pattern "images namespace API" "include/ani/images.h" "namespace ani|void showImage\("
check_pattern "volume API" "include/ani/volume.h" "int getVolume\(\)|bool setVolume\(int volume\)"
check_pattern "volume example API" "examples/29_volume_demo.cpp" "ani::getVolume\(|ani::setVolume\("
check_pattern "CMake volume feature wiring" "CMakeLists.txt" "src/ani/volume\.cpp|ANI_FEATURE_VOLUME"
check_pattern "AIDE volume feature wiring" "AIDE/jni/Android.mk" "filter volume|ANI_FEATURE_VOLUME"
check_pattern "docs volume API" "docs.md" "ani/volume\.h|ani::getVolume|ani::setVolume"
check_pattern "README volume example" "README.md" "29_volume_demo\.cpp"
check_pattern "example 01 simple video" "examples/01_hello_menu.cpp" "ani::showVideo\(file_path\.c_str\(\), true\)"
check_pattern "unityscan example API" "examples/21_unityscan_scanner.cpp" "unityscan::Scanner|findClass|findObjects|readValue|write<"
check_pattern "unityscan example method and value API" "examples/21_unityscan_scanner.cpp" "findMethod\(|invoke<|invokeVoid|unbox<|getStaticField<|newString|newArray|readString|readArray|resolveIcall|makeValueArg|freeRemote"
check_pattern "AIDE example 21 method and value API" "AIDE/jni/example/21_unityscan_scanner/jni/main.cpp" "findMethod\(|invoke<|invokeVoid|unbox<|getStaticField<|newString|newArray|readString|readArray|resolveIcall|makeValueArg|freeRemote"
check_pattern "unityscan method and value API" "libs/unityscan/include/unityscan/unityscan.h" "findMethod\(.*argc|findMethod\(.*paramTypes|resolveIcall|invokeVoid|unbox|readArray|readString|getStaticField|newString|newArray|makeValueArg"
check_pattern "unityscan cached target symbols" "libs/unityscan/unityscan.cpp" "il2cpp_runtime_invoke|il2cpp_object_unbox|il2cpp_class_get_method_from_name|il2cpp_resolve_icall|il2cpp_class_get_field_from_name|il2cpp_field_static_get_value"
check_pattern "unityscan result bounds" "libs/unityscan/include/unityscan/unityscan.h" "kLengthOffset = 3 \* sizeof\(uintptr_t\)|length > 100000"
check_pattern "unityscan alive object API" "libs/unityscan/include/unityscan/unityscan.h" "bool isAliveObject\(uintptr_t obj\) const;"
check_pattern "unityscan read list API" "libs/unityscan/include/unityscan/unityscan.h" "std::vector<T> readList\(uintptr_t listObj\) const"
check_pattern "unityscan read list size API" "libs/unityscan/include/unityscan/unityscan.h" "int readListSize\(uintptr_t listObj, int fallback = -1\) const;"
check_pattern "unityscan valid list API" "libs/unityscan/include/unityscan/unityscan.h" "bool isValidList\(uintptr_t listObj\) const;"
check_pattern "unityscan list pointer-size offsets" "libs/unityscan/include/unityscan/unityscan.h" "kListItemsOffset = 2 \* sizeof\(uintptr_t\)"
check_pattern "unityscan list helper implementations" "libs/unityscan/unityscan.cpp" "Scanner::isAliveObject|Scanner::readListSize|Scanner::isValidList"
check_pattern "unityscan string bounds" "libs/unityscan/unityscan.cpp" "kMaxStringLength = 4096|kMaxArrayLength = 100000"
check_pattern "unityscan docs invocation" "docs.md" "findMethod\(klass, name, paramTypes\)|readArray<T>|getStaticField<T>"
check_absent "unityscan docs no stale no-call limit" "docs.md" "No method calls or transforms"
check_pattern "font example aliases" "examples/22_font_languages.cpp" 'font::get\("(latin|bangla|hindi|arabic|urdu|chinese|japanese|korean)"\)'
check_pattern "font API init and get" "include/ani/font.h" "bool init\(\)|ImFont \*get"
check_pattern "CMake font feature wiring" "CMakeLists.txt" "src/ani/font.cpp"
check_pattern "CMake embedded font wiring" "CMakeLists.txt" "ANI_HAS_EMBEDDED_FONTS"
check_pattern "CMake shaping wiring" "CMakeLists.txt" "src/ani/shaping.cpp"
check_pattern "CMake font size cap" "CMakeLists.txt" "ANI_FONT_MAX_BYTES.*33554432"
check_pattern "font assembly embedding" "scripts/embed_fonts.py" '\.incbin'
check_pattern "font literal scanner" "scripts/select_fonts.py" 'font::get'
check_pattern "font map CJK faces" "scripts/font_map.py" 'NotoSansCJK-Regular\.ttc'
check_pattern "AIDE font feature wiring" "AIDE/jni/Android.mk" "ANI_FEATURE_FONT"
check_pattern "AIDE shaping wiring" "AIDE/jni/Android.mk" "src/ani/shaping.cpp"
check_pattern "AIDE POSIX feature fallback" "AIDE/jni/Android.mk" "scripts/features.sh"
check_absent "AIDE no compile-all fallback" "AIDE/jni/Android.mk" "config font http images log memory terminal video audio"
check_pattern "AIDE example POSIX feature fallback" "AIDE/jni/example/01_hello_menu/jni/Android.mk" "scripts/features.sh"
check_absent "add-file no Python dependency" "scripts/add_file.sh" "python3"
check_pattern "Makefile VS Code target" "Makefile" "^vscode:"
check_pattern "check auto VS Code config" "scripts/check.sh" "vscode_config.py"
check_pattern "VS Code config skips Android" "scripts/check.sh" "is_desktop_host|com.termux|system/build.prop"
check_pattern "VS Code config NDK sysroot" "scripts/vscode_config.py" "sysroot.*usr.*include"
check_pattern "VS Code config NDK C++ headers" "scripts/vscode_config.py" 'c\+\+.*v1'
check_pattern "Makefile font-add" "Makefile" "font-add:"
check_pattern "Makefile font-rename" "Makefile" "font-rename:"
check_pattern "Makefile font-remove" "Makefile" "font-remove:"
check_absent "add-font no Python dependency" "scripts/add_font.sh" "python3"
check_absent "rename-font no Python dependency" "scripts/rename_font.sh" "python3"
check_absent "remove-font no Python dependency" "scripts/remove_font.sh" "python3"
check_absent "font-list helpers no Python dependency" "scripts/font_list.sh" "python3"
check_pattern "font-add updates FontList" "scripts/add_font.sh" "font_list_set"
check_pattern "font-rename updates FontList" "scripts/rename_font.sh" "font_list_replace_path"
check_pattern "font-remove updates FontList" "scripts/remove_font.sh" "font_list_remove"
check_pattern "font_map reads FontList" "scripts/font_map.py" "FONT_LIST_FILE|load_font_list"
check_pattern "runtime FontList loading" "src/ani/font.cpp" "loadFontList|FontList\\.txt"
check_pattern "runtime font metric scaling" "src/ani/font.cpp" "visualScaleFromMetrics|visualScaleFromFile"
check_pattern "runtime font ExtraSizeScale" "src/ani/font.cpp" "ExtraSizeScale"
check_pattern "runtime font height threshold" "src/ani/font.cpp" "kReferenceHheaRatio|kScaleThreshold"
check_pattern "runtime minimum font size" "src/ani/font.cpp" "std::max\\(24\\.0f"
check_pattern "base font minimum size" "src/ani/fonts.cpp" "std::max\\(24\\.0f"
check_pattern "shaping scaled line height" "src/ani/shaping.cpp" "fontLineHeight|ExtraSizeScale"
check_pattern "imgui baked ascent scale once" "core/imgui/imgui_draw.cpp" "ScaleFactor \\*= src->ExtraSizeScale"
check_pattern "CMake project root define" "CMakeLists.txt" 'ANI_PROJECT_ROOT_PATH=.*ANI_ROOT'
check_pattern "CMake FontList embed dependency" "CMakeLists.txt" "FontList\\.txt"
check_pattern "AIDE project root define" "AIDE/jni/Android.mk" "ANI_PROJECT_ROOT_PATH=.*PROJECT_ROOT"
check_pattern "AIDE example 22 project root define" "AIDE/jni/example/22_font_languages/jni/Android.mk" "ANI_PROJECT_ROOT_PATH=.*PROJECT_ROOT"
check_pattern "AIDE example 19 project root define" "AIDE/jni/example/19_video_player/jni/Android.mk" "ANI_PROJECT_ROOT_PATH=.*PROJECT_ROOT"
check_pattern "ui.h lightweight header" "include/ani/ui.h" '#include "imgui\.h"'
check_absent "ui.h excludes notify" "include/ani/ui.h" "imgui_notify|ani/ui/notify"
check_absent "ui.h excludes toggle" "include/ani/ui.h" "imgui_toggle|ani/ui/toggle"
check_absent "ui.h excludes wheels" "include/ani/ui.h" "imgui-wheels|ani/ui/wheel"
check_pattern "notify enum API" "include/ani/ui/notify.h" "enum class NotifyType|NotifyType::Success"
check_absent "notify no magic int API" "include/ani/ui/notify.h" "int type = 0"
check_pattern "notify enum engine mapping" "src/ani/engine.cpp" "NotifyType::Success|NotifyType::Warning|NotifyType::Error|NotifyType::Info"
check_pattern "engine notify gated" "src/ani/engine.cpp" "ifdef ANI_FEATURE_NOTIFY"
check_pattern "fonts notify gated" "src/ani/fonts.cpp" "ifdef ANI_FEATURE_NOTIFY"
check_pattern "notify metadata ui header" "libs/imgui-notify/imgui_notify.txt" "^header=include/ani/ui/notify\.h"
check_pattern "toggle metadata ui header" "libs/imgui-toggle/imgui_toggle.txt" "^header=include/ani/ui/toggle\.h"
check_pattern "wheels metadata ui header" "libs/imgui-wheels/imgui-wheels.txt" "^header=include/ani/ui/wheel\.h"
check_pattern "knobs metadata ui header" "libs/imgui-knobs/imgui-knobs.txt" "^header=include/ani/ui/knob\.h"
check_pattern "spinner metadata ui header" "libs/imgui-spinner/imgui-spinner.txt" "^header=include/ani/ui/spinner\.h"
check_pattern "search metadata ui header" "libs/imgui-search/imgui-search.txt" "^header=include/ani/ui/search\.h"
check_pattern "filebrowser metadata ui header" "libs/imgui-filebrowser/imgui-filebrowser.txt" "^header=include/ani/ui/filebrowser\.h"
check_absent "ui.h excludes knob" "include/ani/ui.h" "imgui_knobs|imgui-knobs|ani/ui/knob"
check_absent "ui.h excludes spinner" "include/ani/ui.h" "imspinner|ani/ui/spinner"
check_absent "ui.h excludes search" "include/ani/ui.h" "imsearch|ani/ui/search"
check_absent "ui.h excludes filebrowser" "include/ani/ui.h" "filebrowser|ani/ui/filebrowser"
check_pattern "ui knob header includes knobs" "include/ani/ui/knob.h" "imgui-knobs\.h"
check_pattern "ui spinner header includes imspinner" "include/ani/ui/spinner.h" "imspinner\.h"
check_pattern "ui search header includes new" "include/ani/ui/search.h" "#include <new>"
check_pattern "ui search header includes imsearch" "include/ani/ui/search.h" "imsearch\.h"
check_pattern "ui filebrowser header includes browser" "include/ani/ui/filebrowser.h" "ImGuiFileBrowser\.h"
check_pattern "timer header API" "include/ani/timer.h" "TimerId after\(|TimerId every\(|class Timer"
check_pattern "timer example API" "examples/28_timer_demo.cpp" "ani::after\(|ani::every\(|ani::Timer"
check_pattern "CMake timer feature wiring" "CMakeLists.txt" "src/ani/timer\.cpp|ANI_FEATURE_TIMER"
check_pattern "AIDE timer feature wiring" "AIDE/jni/Android.mk" "filter timer|ANI_FEATURE_TIMER"
check_pattern "engine timer gated" "src/ani/engine.cpp" "ifdef ANI_FEATURE_TIMER"
check_pattern "engine timer pump" "src/ani/engine.cpp" "pumpTimers\(\)"
check_pattern "docs timer API" "docs.md" "ani/timer\.h|ani::after|ani::Timer"
check_pattern "README timer example" "README.md" "28_timer_demo\.cpp"
check_pattern "CMake search token wiring" "CMakeLists.txt" "imgui_search.*_tokens|ANI_FEATURE_SEARCH"
check_pattern "CMake search feature flag" "CMakeLists.txt" "ANI_FEATURE_SEARCH"
check_pattern "AIDE search token wiring" "AIDE/jni/Android.mk" "filter imgui_search"
check_pattern "AIDE search feature flag" "AIDE/jni/Android.mk" "ANI_FEATURE_SEARCH"
check_pattern "app open declaration" "include/ani/ui.h" "bool appOpen\(const char \*package\)"
check_pattern "app close declaration" "include/ani/ui.h" "bool appClose\(const char \*package\)"
check_pattern "app open implementation" "src/ani/engine.cpp" "bool appOpen\(const char \*package\)"
check_pattern "app close implementation" "src/ani/engine.cpp" "bool appClose\(const char \*package\)"
check_pattern "app am launcher intent" "src/ani/engine.cpp" "android.intent.category.LAUNCHER"
check_pattern "app open resolves launcher component" "src/ani/engine.cpp" "resolve-activity|resolveLauncherComponent"
check_pattern "app open explicit component start" "src/ani/engine.cpp" '"start", "--user", "0", "-n"'
check_pattern "app am force-stop" "src/ani/engine.cpp" "force-stop"
check_pattern "app package validation" "src/ani/engine.cpp" "validPackageName"
check_pattern "CI all-ABI examples build" ".github/workflows/build.yaml" 'make all ABI="\$abi" JOBS=4'
check_pattern "CI stages CMake examples" ".github/workflows/build.yaml" 'dist/example_\$stem-\$abi'
check_pattern "CI stages mode-menu binaries" ".github/workflows/build.yaml" 'example_battle_royale_esp-\$abi'
check_absent "CI no AIDE build" ".github/workflows/build.yaml" "make aide|build/aide|dist/aide-"
check_pattern "engine search context create" "src/ani/engine.cpp" "ANI_FEATURE_SEARCH|ImSearch::CreateContext\(\)"
check_pattern "engine search context destroy" "src/ani/engine.cpp" "ImSearch::DestroyContext\(\)"
check_pattern "knobs example API" "examples/23_knobs_demo.cpp" "ani::ui::knob"
check_pattern "spinner example API" "examples/24_spinner_demo.cpp" "ani::ui::Spinner"
check_pattern "search example API" "examples/25_search_demo.cpp" "ani::ui::searchBar"
check_pattern "filebrowser example API" "examples/26_filebrowser_demo.cpp" "showFileDialog"
check_pattern "filebrowser example start directory" "examples/26_filebrowser_demo.cpp" "FileDialogMode::Folder, \"/sdcard\""
check_pattern "toggle wrapper API" "include/ani/ui/toggle.h" "inline bool toggle\("
check_pattern "video player toggle widget" "examples/19_video_player.cpp" "ani::ui::toggle\("
check_absent "video player no raw toggle button" "examples/19_video_player.cpp" 'ImGui::Button\("Toggle"\)'
check_absent "toggle wrapper only direct call" "examples/23_knobs_demo.cpp" "ImGui::Toggle"
check_absent "spinner example direct namespace" "examples/24_spinner_demo.cpp" "ImSpinner::"
check_absent "search example direct namespace" "examples/25_search_demo.cpp" "ImSearch::SearchBar"
check_absent "datepicker example direct call" "examples/27_datetime_demo.cpp" "ImGui::DatePicker"
check_pattern "notify in ani namespace" "include/ani/ui/notify.h" 'namespace ani|void notify\(const char \*message, NotifyType'
check_pattern "notify forwarding helper" "include/ani/ui/notify.h" 'ani::notify\(message, type, duration_ms\)'
check_absent "notify no nested enum alias" "include/ani/ui/notify.h" "using ::NotifyType|ani::ui::NotifyType"
check_pattern "search json overload" "include/ani/ui/search.h" "data\.is_object\(\)"
check_pattern "search json key display" "include/ani/ui/search.h" 'key \+ ": " \+ value'
check_pattern "search vector overload" "include/ani/ui/search.h" "const std::vector<std::string> &items"
check_pattern "search includes nlohmann json" "include/ani/ui/search.h" "nlohmann/json\.hpp"
check_pattern "filebrowser one-call start directory" "include/ani/ui/filebrowser.h" "const char \*startDir"
check_pattern "filebrowser back history" "libs/imgui-filebrowser/ImGuiFileBrowser.cpp" "<-|goBack"
check_pattern "filebrowser forward history" "libs/imgui-filebrowser/ImGuiFileBrowser.cpp" "->|goForward"
check_pattern "filebrowser default storage path" "libs/imgui-filebrowser/ImGuiFileBrowser.cpp" "/storage/emulated/0"
check_pattern "filebrowser sdcard fallback" "libs/imgui-filebrowser/ImGuiFileBrowser.cpp" "/sdcard"
check_pattern "datetime am pm format" "include/ani/ui/datetime.h" "use24Hour"
check_pattern "datetime analog am pm" "include/ani/ui/datetime.h" "showAmPm"
check_pattern "datetime example am pm toggle" "examples/27_datetime_demo.cpp" 'ani::ui::toggle\("AM/PM"'
check_pattern "libs module registry" "include/ani/ui/libs.h" "struct UiModule"
check_pattern "libs module vector" "include/ani/ui/libs.h" "std::vector<UiModule>"
check_pattern "libs module accessors" "include/ani/ui/libs.h" "uiModules\(\)|libs\(\)"
check_pattern "search lib depends nlohmann" "libs/imgui-search/imgui-search.txt" "^depends=nlohmann"
check_pattern "filebrowser one-call picker helper" "include/ani/ui/filebrowser.h" "inline bool pickFile\("
check_pattern "example 16 runtime image picker" "examples/16_image_terminal.cpp" "ani::ui::pickFile"
check_pattern "example 19 runtime video picker" "examples/19_video_player.cpp" "ani::ui::pickFile"
check_pattern "example 20 runtime audio picker" "examples/20_audio_player.cpp" "ani::ui::pickFile"
check_pattern "datepicker example first library" "examples/27_datetime_demo.cpp" "ani::ui::datePicker"
check_pattern "datepicker example second library" "examples/27_datetime_demo.cpp" "DatePicker s_emarti|s_emarti\.Show"
check_pattern "datetime analog clock widget" "include/ani/ui/datetime.h" "analogClock|analogDate"
check_pattern "datetime digital widget" "include/ani/ui/datetime.h" "digitalDateTime"
check_pattern "datepicker metadata ui header" "libs/imgui-datepicker/imgui-datepicker.txt" "^header=include/ani/ui/datepicker\.h"
check_pattern "emarti datepicker metadata ui header" "libs/imgui-datepicker-emarti/imgui-datepicker-emarti.txt" "^header=include/ani/ui/datepicker_emarti\.h"
check_pattern "datepicker gmtime portability" "libs/imgui-datepicker/ImGuiDatePicker.cpp" "gmtime_r"
check_pattern "emarti popup font-scaled width" "libs/imgui-datepicker-emarti/imgui_datepicker.h" "ImGui::GetFontSize\(\) \* 9\.0f"
check_pattern "libs aggregate includes datetime" "include/ani/ui/libs.h" 'ani/ui/datetime\.h'
check_absent "ui.h excludes datepicker" "include/ani/ui.h" "datepicker|datetim|libs\.h"
check_pattern "keyboard shift key" "src/ani/keyboard.cpp" '"Shift", KeyShift'
check_pattern "keyboard shift handler" "src/ani/keyboard.cpp" "case KeyShift:"
check_pattern "keyboard example shift text" "examples/09_keyboard_input.cpp" "Shift"
check_pattern "mode-menu sniper self-contained AIDE" "example-mode-menu/sniper_3d/jni/Android.mk" "^ANI_PROJECT_DIR := \.$"
check_pattern "mode-menu battle self-contained AIDE" "example-mode-menu/battle_royale_offline/jni/Android.mk" "^ANI_PROJECT_DIR := \.$"
check_absent "mode-menu sniper no wrapper include" "example-mode-menu/sniper_3d/jni/Android.mk" "include \$\(PROJECT_ROOT\)/AIDE"
check_absent "mode-menu battle no wrapper include" "example-mode-menu/battle_royale_offline/jni/Android.mk" "include \$\(PROJECT_ROOT\)/AIDE"
check_pattern "AIDE build mode-menu target" "AIDE/build.sh" "build_mode_menu|mode-menu:\*"
check_pattern "README screenshot 27" "README.md" "docs/screenshots/27_datetime_demo\.png"
check_pattern "README datepicker docs" "README.md" "datepicker\.h|DatePicker"
check_pattern "README file picker helper" "README.md" "pickFile"
check_pattern "docs shift key" "docs.md" "Shift"
check_pattern "docs file picker helper" "docs.md" "pickFile"
check_pattern "docs datepicker" "docs.md" "datepicker"
check_pattern "note datepicker" "note.md" "datepicker|DatePicker"
check_pattern "README screenshot 23" "README.md" "docs/screenshots/23_knobs_demo\\.png"
check_pattern "README screenshot 24" "README.md" "docs/screenshots/24_spinner_demo\\.png"
check_pattern "README screenshot 25" "README.md" "docs/screenshots/25_search_demo\\.png"
check_pattern "README screenshot 26" "README.md" "docs/screenshots/26_filebrowser_demo\\.png"
check_file "screenshot 23 knobs" "docs/screenshots/23_knobs_demo.png"
check_file "screenshot 24 spinners" "docs/screenshots/24_spinner_demo.png"
check_file "screenshot 25 search" "docs/screenshots/25_search_demo.png"
check_file "screenshot 26 filebrowser" "docs/screenshots/26_filebrowser_demo.png"
check_pattern "wheel helper API" "include/ani/ui/wheel.h" "wheelFloatHorizontal|wheelFloatVertical|wheelIntHorizontal|wheelIntVertical"
check_pattern "wheel helper defaults" "include/ani/ui/wheel.h" "aniWheelDefaultSize"
check_pattern "feature scanner header metadata" "scripts/features.py" "library_headers"
check_pattern "shell feature fallback header metadata" "scripts/features.sh" "lib_for_header"
check_pattern "CMake notify feature flag" "CMakeLists.txt" "ANI_FEATURE_NOTIFY"
check_pattern "CMake toggle feature flag" "CMakeLists.txt" "ANI_FEATURE_TOGGLE"
check_pattern "CMake wheels feature flag" "CMakeLists.txt" "ANI_FEATURE_WHEELS"
check_pattern "AIDE notify feature flag" "AIDE/jni/Android.mk" "ANI_FEATURE_NOTIFY"
check_pattern "AIDE toggle feature flag" "AIDE/jni/Android.mk" "ANI_FEATURE_TOGGLE"
check_pattern "AIDE wheels feature flag" "AIDE/jni/Android.mk" "ANI_FEATURE_WHEELS"
check_absent "AIDE no feature fallback" "AIDE/jni/Android.mk" "ANI_FEATURES := imgui_notify|ANI_FEATURES := imgui_notify imgui_toggle"
check_pattern "Makefile add-lib" "Makefile" "add-lib:"
check_pattern "add-file lib metadata template" "scripts/add_file.sh" "kind=library"
check_pattern "workspace clock and spinner helpers" "workspace/main.cpp" "ani::ui::analogClock|ani::ui::SpinnerType"
check_pattern "workspace notify enum" "workspace/main.cpp" "NotifyType::"
check_pattern "README FontList" "README.md" "FontList\\.txt"
check_pattern "README font-add" "README.md" "make font-add"
check_pattern "README font-rename" "README.md" "make font-rename"
check_pattern "README font-remove" "README.md" "make font-remove"
check_pattern "README AIDE project root" "README.md" "ANI_PROJECT_ROOT_PATH"
check_pattern "README screenshots 19/20/22" "README.md" "docs/screenshots/19_video_player\\.png"
check_pattern "README screenshot 20" "README.md" "docs/screenshots/20_audio_player\\.png"
check_pattern "README screenshot 22" "README.md" "docs/screenshots/22_font_languages\\.png"
check_pattern "docs FontList" "docs.md" "FontList\\.txt"
check_pattern "docs font-rename" "docs.md" "make font-rename"
check_pattern "docs ANI_PROJECT_ROOT_PATH" "docs.md" "ANI_PROJECT_ROOT_PATH"
check_pattern "AIDE README FontList" "AIDE/README.md" "FontList\\.txt"
check_pattern "AIDE README project root define" "AIDE/README.md" "ANI_PROJECT_ROOT_PATH"
check_pattern "note FontList" "note.md" "FontList\\.txt"
check_pattern "note ANI_PROJECT_ROOT_PATH" "note.md" "ANI_PROJECT_ROOT_PATH"
check_file "screenshot 19 video" "docs/screenshots/19_video_player.png"
check_file "screenshot 20 audio" "docs/screenshots/20_audio_player.png"
check_file "screenshot 22 fonts" "docs/screenshots/22_font_languages.png"
check_pattern "MP3-only audio MIME" "libs/audio/audio.cpp" "audio/mpeg"
check_pattern "MP3-only mp3 MIME" "libs/audio/audio.cpp" "audio/mp3"
check_pattern "OpenSL ES video links" "CMakeLists.txt" "mediandk OpenSLES"
check_pattern "CMake audio feature wiring" "CMakeLists.txt" "ANI_FEATURE_AUDIO"
check_pattern "CMake video feature wiring" "CMakeLists.txt" "ANI_FEATURE_VIDEO"
check_pattern "CMake images feature wiring" "CMakeLists.txt" "ANI_FEATURE_IMAGES"
check_pattern "OpenSL ES AIDE link" "AIDE/jni/Android.mk" "-lmediandk -lOpenSLES"
check_pattern "AIDE audio feature wiring" "AIDE/jni/Android.mk" "ANI_FEATURE_AUDIO"
check_pattern "AIDE video feature wiring" "AIDE/jni/Android.mk" "ANI_FEATURE_VIDEO"
check_pattern "AIDE images feature wiring" "AIDE/jni/Android.mk" "ANI_FEATURE_IMAGES"
check_absent "CMake images source not hand-wired" "CMakeLists.txt" 'images/images\.cpp|src/ani/images\.cpp'
check_absent "CMake video source not hand-wired" "CMakeLists.txt" 'video/video\.cpp|src/ani/video\.cpp'
check_absent "CMake audio source not hand-wired" "CMakeLists.txt" 'audio/audio\.cpp|src/ani/audio\.cpp'
check_absent "AIDE images source not hand-wired" "AIDE/jni/Android.mk" 'images/images\.cpp|src/ani/images\.cpp'
check_absent "AIDE video source not hand-wired" "AIDE/jni/Android.mk" 'video/video\.cpp|src/ani/video\.cpp'
check_absent "AIDE audio source not hand-wired" "AIDE/jni/Android.mk" 'audio/audio\.cpp|src/ani/audio\.cpp'
check_pattern "embedded video size cap" "CMakeLists.txt" "ANI_VIDEO_MAX_BYTES.*16777216"
check_pattern "embed script size cap" "cmake/embed_videos.cmake" "ANI_VIDEO_MAX_BYTES.*16777216"
check_pattern "embed script size skip warning" "cmake/embed_videos.cmake" "AN[I]_SIZE.*GREATER|ani_size GREATER ANI_VIDEO_MAX_BYTES"
check_pattern "embedded audio size cap" "CMakeLists.txt" "ANI_AUDIO_MAX_BYTES.*16777216"
check_pattern "embed audio script size cap" "cmake/embed_audio.cmake" "ANI_AUDIO_MAX_BYTES.*16777216"
check_pattern "embed audio script size skip warning" "cmake/embed_audio.cmake" "ani_size GREATER ANI_AUDIO_MAX_BYTES"
check_pattern "CMake embedded audio wiring" "CMakeLists.txt" "ani_embedded_audio"
check_pattern "example 19 default asset" "examples/19_video_player.cpp" "Lana-Del-Rey\\.mp4"
check_pattern "example 20 default asset" "examples/20_audio_player.cpp" "Lana-Del-Rey\\.mp3"
check_pattern "embed video asset signature" "cmake/embed_videos.cmake" "ani_signature"
check_pattern "embed audio asset signature" "cmake/embed_audio.cmake" "ani_signature"
check_pattern "video titlebar minimize and close" "libs/video/video.cpp" 'ImGui::Begin\(title\.c_str\(\), &open, ImGuiWindowFlags_AlwaysAutoResize\)'
check_pattern "audio titlebar minimize and close" "libs/audio/audio.cpp" 'ImGui::Begin\(title\.c_str\(\), &open, ImGuiWindowFlags_AlwaysAutoResize\)'
check_pattern "audio play pause controls" "libs/audio/audio.cpp" 'Button\(paused \? "Play" : "Pause"\)'
check_pattern "audio seek back control" "libs/audio/audio.cpp" 'Button\("-10s"\)'
check_pattern "audio seek forward control" "libs/audio/audio.cpp" 'Button\("\+10s"\)'
check_pattern "audio seek extractor call" "libs/audio/audio.cpp" 'AMediaExtractor_seekTo'
check_pattern "audio seek and pause APIs" "include/ani/audio.h" 'paused|seekBy|seekTo|pause|resume'
check_pattern "image titlebar minimize and close" "libs/images/images.cpp" 'ImGui::Begin\(title\.c_str\(\), &open, ImGuiWindowFlags_AlwaysAutoResize\)'
check_pattern "image runtime file fallback" "libs/images/images.cpp" "loadFileTexture"
check_pattern "image CMake embedded lookup" "libs/images/images.cpp" "ANI_HAS_EMBEDDED_IMAGES"
check_pattern "video close persistence" "libs/video/video.cpp" "dismissed && consecutive"
check_pattern "audio close persistence" "libs/audio/audio.cpp" "dismissed && consecutive"
check_pattern "image close persistence" "libs/images/images.cpp" "dismissed && consecutive"
check_absent "video no separate Exit" "libs/video/video.cpp" 'Button\("Exit"\)'
check_absent "audio no separate Exit" "libs/audio/audio.cpp" 'Button\("Exit"\)'
check_absent "image no separate Exit" "libs/images/images.cpp" 'Button\("Exit"\)'
check_file "logging" "src/ani/log.cpp"
check_file "embed script" "cmake/embed_images.cmake"
check_file "embed videos" "cmake/embed_videos.cmake"
check_file "embed audio" "cmake/embed_audio.cmake"
check_file "embed certs" "cmake/embed_certs.cmake"
check_file "mbedtls" "libs/mbedtls/include/mbedtls/ssl.h"
check_file "ca bundle" "assets/certs/ca-bundle.pem"
check_file "sample png" "assets/images/sample.png"
check_file "sample jpg" "assets/images/sample.jpg"
check_file "video asset" "assets/videos/Lana-Del-Rey.mp4"
check_file "audio asset" "assets/audio/Lana-Del-Rey.mp3"
check_file "docs" "docs.md"
check_file "readme" "README.md"
check_file "note" "note.md"

ani_section "Font registry"
if [ -f "$ROOT/FontList.txt" ]; then
    # shellcheck source=scripts/font_list.sh
    . "$ROOT/scripts/font_list.sh"
    font_entries=0
    font_missing=0
    while IFS= read -r line || [ -n "$line" ]; do
        trimmed="$(font_trim "$line")"
        case "$trimmed" in
            ""|\#*) continue ;;
        esac
        case "$trimmed" in
            *=*) ;;
            *)
                fail "FontList line" "missing '=': $trimmed"
                font_missing=1
                continue
                ;;
        esac
        lname="$(font_lower "$(font_trim "${trimmed%%=*}")")"
        lpath="$(font_trim "${trimmed#*=}")"
        if [ -z "$lname" ] || [ -z "$lpath" ]; then
            fail "FontList entry" "empty name or path"
            font_missing=1
            continue
        fi
        if [ -f "$ROOT/$lpath" ]; then
            font_entries=$((font_entries + 1))
        else
            fail "FontList $lname" "missing file $lpath"
            font_missing=1
        fi
    done < "$ROOT/FontList.txt"
    if [ "$font_missing" -eq 0 ] && [ "$font_entries" -gt 0 ]; then
        pass "FontList entries" "$font_entries entries resolve"
    elif [ "$font_entries" -eq 0 ]; then
        fail "FontList entries" "empty registry"
    fi
    for alias in $FONT_LIST_BUILTIN_NAMES; do
        alias_path="$(font_list_lookup_path "$ROOT/FontList.txt" "$alias" || true)"
        if [ -n "$alias_path" ] && [ -f "$ROOT/$alias_path" ]; then
            pass "font alias $alias" "$alias_path"
        else
            fail "font alias $alias" "missing from FontList.txt or file missing"
        fi
    done
    if command -v python3 >/dev/null 2>&1; then
        map_out="$(PYTHONPATH="$ROOT/scripts" python3 - "$ROOT" <<'PY' 2>&1
import sys
from font_map import load_font_list, resolve

root = sys.argv[1]
entries = load_font_list(root)
if not entries:
    print("empty FontList.txt")
    raise SystemExit(1)
bad = [name for name in entries if resolve(root, name) is None]
if bad:
    print("unresolved: " + ", ".join(sorted(bad)))
    raise SystemExit(1)
print(f"{len(entries)} entries")
PY
)"
        map_status=$?
        if [ "$map_status" -eq 0 ]; then
            pass "font_map resolution" "ok ($map_out)"
        else
            fail "font_map resolution" "${map_out:-failed}"
        fi
    fi
else
    fail "FontList.txt" "missing"
fi

ani_section "Selective features"
probe_features() {
    local label="$1"
    local expected="$2"
    local header="$3"
    local dir probe got
    dir="$(mktemp -d)"
    probe="$dir/probe.cpp"
    printf '#include "%s"\nvoid ui_main() {}\n' "$header" > "$probe"
    got="$(python3 "$ROOT/scripts/features.py" "$ROOT" "$probe" "$ROOT/src/entry.cpp" 2>/dev/null || true)"
    rm -rf "$dir"
    if [ "$got" = "$expected" ]; then
        pass "$label" "$got"
    else
        fail "$label" "got: ${got:-nothing}"
    fi
}

probe_features "ui.h selection" "" "ani/ui.h"
probe_features "log.h selection" "log" "ani/log.h"
probe_features "timer.h selection" "timer" "ani/timer.h"
probe_features "config.h selection" "config nlohmann" "ani/config.h"
probe_features "http.h selection" "http mbedtls nlohmann" "ani/http.h"
probe_features "memory.h selection" "keystone kittymemoryex memory unityscan" "ani/memory.h"
probe_features "terminal.h selection" "terminal" "ani/terminal.h"
probe_features "images.h selection" "images" "ani/images.h"
probe_features "video.h selection" "video" "ani/video.h"
probe_features "audio.h selection" "audio" "ani/audio.h"
probe_features "volume.h selection" "volume" "ani/volume.h"
probe_features "font.h selection" "bidi font harfbuzz" "ani/font.h"
probe_features "json header selection" "nlohmann" "nlohmann/json.hpp"
probe_features "notify header selection" "imgui_notify" "ani/ui/notify.h"
probe_features "toggle header selection" "imgui_toggle" "ani/ui/toggle.h"
probe_features "wheel header selection" "imgui_wheels" "ani/ui/wheel.h"
probe_features "knob header selection" "imgui_knobs" "ani/ui/knob.h"
probe_features "spinner header selection" "imgui_spinner" "ani/ui/spinner.h"
probe_features "search header selection" "imgui_search nlohmann" "ani/ui/search.h"
probe_features "filebrowser header selection" "imgui_filebrowser" "ani/ui/filebrowser.h"
probe_features "datepicker header selection" "imgui_datepicker" "ani/ui/datepicker.h"
probe_features "emarti datepicker header selection" "imgui_datepicker_emarti" "ani/ui/datepicker_emarti.h"
probe_features "datetime header selection" "" "ani/ui/datetime.h"
probe_features "libs aggregate selection" "imgui_datepicker imgui_datepicker_emarti imgui_filebrowser imgui_knobs imgui_notify imgui_search imgui_spinner imgui_toggle imgui_wheels nlohmann" "ani/ui/libs.h"
probe_features "examplelibs header selection" "examplelibs" "examplelibs/examplelibs.h"
probe_features "ani.h selection" "audio bidi config font harfbuzz http images imgui_datepicker imgui_datepicker_emarti imgui_filebrowser imgui_knobs imgui_notify imgui_search imgui_spinner imgui_toggle imgui_wheels keystone kittymemoryex log mbedtls memory nlohmann terminal timer unityscan video volume" "ani/ani.h"

probe_features_sh() {
    local label="$1"
    local expected="$2"
    local header="$3"
    local dir probe got
    dir="$(mktemp -d)"
    probe="$dir/probe.cpp"
    printf '#include "%s"\nvoid ui_main() {}\n' "$header" > "$probe"
    got="$(sh "$ROOT/scripts/features.sh" "$ROOT" "$probe" "$ROOT/src/entry.cpp" 2>/dev/null || true)"
    rm -rf "$dir"
    if [ "$got" = "$expected" ]; then
        pass "$label" "$got"
    else
        fail "$label" "got: ${got:-nothing}"
    fi
}

probe_features_sh "shell ui.h selection" "" "ani/ui.h"
probe_features_sh "shell font.h selection" "bidi font harfbuzz" "ani/font.h"
probe_features_sh "shell timer.h selection" "timer" "ani/timer.h"
probe_features_sh "shell volume.h selection" "volume" "ani/volume.h"
probe_features_sh "shell memory.h selection" "keystone kittymemoryex memory unityscan" "ani/memory.h"
probe_features_sh "shell notify header selection" "imgui_notify" "ani/ui/notify.h"
probe_features_sh "shell toggle header selection" "imgui_toggle" "ani/ui/toggle.h"
probe_features_sh "shell wheel header selection" "imgui_wheels" "ani/ui/wheel.h"
probe_features_sh "shell knob header selection" "imgui_knobs" "ani/ui/knob.h"
probe_features_sh "shell spinner header selection" "imgui_spinner" "ani/ui/spinner.h"
probe_features_sh "shell search header selection" "imgui_search nlohmann" "ani/ui/search.h"
probe_features_sh "shell filebrowser header selection" "imgui_filebrowser" "ani/ui/filebrowser.h"
probe_features_sh "shell datepicker header selection" "imgui_datepicker" "ani/ui/datepicker.h"
probe_features_sh "shell emarti datepicker header selection" "imgui_datepicker_emarti" "ani/ui/datepicker_emarti.h"
probe_features_sh "shell datetime header selection" "" "ani/ui/datetime.h"
probe_features_sh "shell libs aggregate selection" "imgui_datepicker imgui_datepicker_emarti imgui_filebrowser imgui_knobs imgui_notify imgui_search imgui_spinner imgui_toggle imgui_wheels nlohmann" "ani/ui/libs.h"
probe_features_sh "shell examplelibs header selection" "examplelibs" "examplelibs/examplelibs.h"
probe_features_sh "shell ani.h selection" "audio bidi config font harfbuzz http images imgui_datepicker imgui_datepicker_emarti imgui_filebrowser imgui_knobs imgui_notify imgui_search imgui_spinner imgui_toggle imgui_wheels keystone kittymemoryex log mbedtls memory nlohmann terminal timer unityscan video volume" "ani/ani.h"

ani_section "AIDE modules"
aide_root_probe() {
    make -s -f - PROBE_MK="$1" PROBE_LOCAL_PATH="$2" <<'MK' 2>/dev/null
my-dir = $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ifdef PROBE_LOCAL_PATH
LOCAL_PATH := $(PROBE_LOCAL_PATH)
endif
include $(PROBE_MK)
$(info $(PROJECT_ROOT))
all: ;
MK
}

check_aide_module() {
    local label="$1"
    local file="$2"
    if [ ! -f "$file" ]; then
        fail "$label" "missing"
        return
    fi
    if grep -q '^ifndef LOCAL_PATH$' "$file"; then
        fail "$label" "guards LOCAL_PATH"
        return
    fi
    local root
    root="$(aide_root_probe "$file" "/fake/ndk/sources/android/cpufeatures")"
    if [ "$root" != "$ROOT" ]; then
        fail "$label" "resolves ${root:-nothing}"
    else
        pass "$label" "ok"
    fi
}

if command -v make >/dev/null 2>&1; then
    check_aide_module "AIDE canonical" "$ROOT/AIDE/jni/Android.mk"
    check_aide_module "AIDE workspace" "$ROOT/workspace/jni/Android.mk"
    check_aide_module "AIDE Sniper 3D" "$ROOT/example-mode-menu/sniper_3d/jni/Android.mk"
    check_aide_module "AIDE Battle Royale" "$ROOT/example-mode-menu/battle_royale_offline/jni/Android.mk"
    for file in "$ROOT"/AIDE/jni/example/*/jni/Android.mk; do
        [ -f "$file" ] || continue
        name="$(basename "$(dirname "$(dirname "$file")")")"
        check_aide_module "AIDE example $name" "$file"
    done
    for file in "$ROOT"/AIDE/jni/*/jni/Android.mk; do
        [ -f "$file" ] || continue
        name="$(basename "$(dirname "$(dirname "$file")")")"
        [ "$name" = "example" ] && continue
        check_aide_module "AIDE project $name" "$file"
    done
    for file in "$ROOT"/game_example/*/jni/Android.mk; do
        [ -f "$file" ] || continue
        name="$(basename "$(dirname "$(dirname "$file")")")"
        check_aide_module "AIDE game $name" "$file"
    done
else
    warn "AIDE modules" "skipped (make missing)"
fi

printf '\n'
if [ "$FAIL" -eq 0 ]; then
    if [ "$WARN" -gt 0 ]; then
        ani_success "Ready ($PASSED/$CHECKS checks passed, $WARN warning$( [ "$WARN" -eq 1 ] || printf s ))"
    else
        ani_success "Ready ($PASSED/$CHECKS checks passed)"
    fi
    printf '  %sNext:%s make (arm64-v8a) or make allcpu\n' "$C_BOLD" "$C_RESET"
    exit 0
fi

printf '%s%s Not ready%s  %s(%d failed, %d/%d checks passed)%s\n' \
    "$C_RED$C_BOLD" "$S_FAIL" "$C_RESET" "$C_DIM" "$FAIL" "$PASSED" "$CHECKS" "$C_RESET"
printf '  %sFix the marked items above, then run make check again.%s\n' "$C_DIM" "$C_RESET"
exit 1
