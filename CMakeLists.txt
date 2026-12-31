# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

cmake_minimum_required(VERSION 3.22)

if(NOT DEFINED ANDROID_ABI OR ANDROID_ABI STREQUAL "")
    set(ANDROID_ABI "arm64-v8a" CACHE STRING "" FORCE)
endif()

function(ani_find_ndk out_var)
    set(candidates "")
    foreach(var ANDROID_NDK_HOME ANDROID_NDK_ROOT NDK_ROOT NDK_HOME ANDROID_NDK)
        if(DEFINED ENV{${var}})
            list(APPEND candidates "$ENV{${var}}")
        endif()
    endforeach()

    if(DEFINED ENV{PREFIX} AND "$ENV{PREFIX}" MATCHES "com.termux")
        file(GLOB termux_ndk "$ENV{PREFIX}/opt/android-ndk*")
        list(APPEND candidates ${termux_ndk})
    endif()

    file(GLOB home_ndk "$ENV{HOME}/android-ndk*" "$ENV{HOME}/Android/Sdk/ndk/*" "$ENV{HOME}/android-sdk/ndk/*")
    file(GLOB opt_ndk "/opt/android-ndk*" "/usr/local/android-ndk*" "/opt/android-sdk/ndk/*")
    list(APPEND candidates ${home_ndk} ${opt_ndk})

    if(WIN32)
        file(GLOB win_ndk "$ENV{LOCALAPPDATA}/Android/Sdk/ndk/*" "$ENV{USERPROFILE}/AppData/Local/Android/Sdk/ndk/*")
        list(APPEND candidates ${win_ndk})
    endif()

    if(APPLE)
        file(GLOB mac_ndk "$ENV{HOME}/Library/Android/sdk/ndk/*")
        list(APPEND candidates ${mac_ndk})
    endif()

    list(REMOVE_DUPLICATES candidates)
    list(SORT candidates COMPARE NATURAL ORDER DESCENDING)

    foreach(candidate IN LISTS candidates)
        if(EXISTS "${candidate}/source.properties" AND EXISTS "${candidate}/build/cmake/android.toolchain.cmake")
            set(${out_var} "${candidate}" PARENT_SCOPE)
            return()
        endif()
    endforeach()

    set(${out_var} "" PARENT_SCOPE)
endfunction()

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE OR CMAKE_TOOLCHAIN_FILE STREQUAL "")
    if(DEFINED ANI_NDK AND NOT ANI_NDK STREQUAL "")
        set(_ani_ndk "${ANI_NDK}")
    else()
        ani_find_ndk(_ani_ndk)
    endif()

    if(_ani_ndk STREQUAL "" OR NOT EXISTS "${_ani_ndk}/build/cmake/android.toolchain.cmake")
        message(FATAL_ERROR
            "Android NDK not found.\n"
            "Set ANDROID_NDK_HOME, ANDROID_NDK_ROOT or pass -DANI_NDK=/path/to/ndk.\n"
            "Run 'make check' to see the detected environment.")
    endif()

    set(CMAKE_TOOLCHAIN_FILE "${_ani_ndk}/build/cmake/android.toolchain.cmake" CACHE FILEPATH "" FORCE)
    message(STATUS "Using NDK: ${_ani_ndk}")
endif()

set(ANDROID_PLATFORM "android-21" CACHE STRING "" FORCE)
set(ANDROID_STL "c++_static" CACHE STRING "" FORCE)
message(STATUS "Using ABI: ${ANDROID_ABI}")

project(android_native_imgui VERSION 1.0.0 LANGUAGES C CXX ASM)

find_program(ANI_PYTHON NAMES python3 python)
if(NOT ANI_PYTHON)
    message(FATAL_ERROR "Python 3 is required for include-based feature selection.")
endif()

add_compile_options(-Wno-error=format-security -Wno-format-security)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(ANI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(ANI_IMGUI "${ANI_ROOT}/core/imgui")

if(NOT EXISTS "${ANI_IMGUI}/imgui.cpp")
    message(FATAL_ERROR "Dear ImGui is missing. Restore core/imgui.")
endif()

include("${ANI_ROOT}/libs/libraries.cmake")

set(ANI_IMAGE_DIR "${ANI_ROOT}/assets/images")
file(GLOB ANI_IMAGE_FILES CONFIGURE_DEPENDS
    "${ANI_IMAGE_DIR}/*.png"
    "${ANI_IMAGE_DIR}/*.PNG"
    "${ANI_IMAGE_DIR}/*.jpg"
    "${ANI_IMAGE_DIR}/*.JPG"
    "${ANI_IMAGE_DIR}/*.jpeg"
    "${ANI_IMAGE_DIR}/*.JPEG"
)
set(ANI_EMBED_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_images.cpp")
add_custom_command(
    OUTPUT "${ANI_EMBED_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}"
        "-DANI_IMAGE_DIR=${ANI_IMAGE_DIR}"
        "-DANI_OUTPUT=${ANI_EMBED_OUTPUT}"
        -P "${ANI_ROOT}/cmake/embed_images.cmake"
    DEPENDS ${ANI_IMAGE_FILES} "${ANI_ROOT}/cmake/embed_images.cmake"
    COMMENT "Embedding PNG/JPG images into the executable"
    VERBATIM
)
set_source_files_properties("${ANI_EMBED_OUTPUT}" PROPERTIES GENERATED TRUE)

add_library(ani_embedded_images OBJECT EXCLUDE_FROM_ALL "${ANI_EMBED_OUTPUT}")
target_include_directories(ani_embedded_images PRIVATE
    "${ANI_ROOT}/include"
    "${ANI_ROOT}/src"
    "${ANI_IMGUI}"
    "${ANI_IMGUI}/backends"
    "${ANI_ROOT}/core/native_surface"
)
target_compile_definitions(ani_embedded_images PRIVATE
    IMGUI_IMPL_OPENGL_ES3
    IMGUI_DEFINE_MATH_OPERATORS
    GLM_FORCE_CTOR_INIT
)
target_compile_options(ani_embedded_images PRIVATE
    -O2
    -fexceptions
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

set(ANI_VIDEO_DIR "${ANI_ROOT}/assets/videos")
set(ANI_VIDEO_MAX_BYTES "16777216" CACHE STRING "Largest MP4 embedded into the executable (bytes)")
set(ANI_VIDEO_EMBED_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_videos.cpp")
set_source_files_properties("${ANI_VIDEO_EMBED_OUTPUT}" PROPERTIES GENERATED TRUE)

add_library(ani_embedded_videos OBJECT EXCLUDE_FROM_ALL "${ANI_VIDEO_EMBED_OUTPUT}")
target_include_directories(ani_embedded_videos PRIVATE
    "${ANI_ROOT}/include"
    "${ANI_ROOT}/src"
    "${ANI_IMGUI}"
    "${ANI_IMGUI}/backends"
    "${ANI_ROOT}/core/native_surface"
)
target_compile_definitions(ani_embedded_videos PRIVATE
    IMGUI_IMPL_OPENGL_ES3
    IMGUI_DEFINE_MATH_OPERATORS
    GLM_FORCE_CTOR_INIT
)
target_compile_options(ani_embedded_videos PRIVATE
    -O2
    -fexceptions
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)
add_custom_target(ani_embed_videos
    COMMAND "${CMAKE_COMMAND}"
        "-DANI_VIDEO_DIR=${ANI_VIDEO_DIR}"
        "-DANI_OUTPUT=${ANI_VIDEO_EMBED_OUTPUT}"
        "-DANI_VIDEO_MAX_BYTES=${ANI_VIDEO_MAX_BYTES}"
        -P "${ANI_ROOT}/cmake/embed_videos.cmake"
    BYPRODUCTS "${ANI_VIDEO_EMBED_OUTPUT}" "${ANI_VIDEO_EMBED_OUTPUT}.inputs"
    VERBATIM
)
add_dependencies(ani_embedded_videos ani_embed_videos)

set(ANI_AUDIO_DIR "${ANI_ROOT}/assets/audio")
set(ANI_AUDIO_MAX_BYTES "16777216" CACHE STRING "Largest MP3 embedded into the executable (bytes)")
set(ANI_AUDIO_EMBED_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_audio.cpp")
set_source_files_properties("${ANI_AUDIO_EMBED_OUTPUT}" PROPERTIES GENERATED TRUE)

add_library(ani_embedded_audio OBJECT EXCLUDE_FROM_ALL "${ANI_AUDIO_EMBED_OUTPUT}")
target_include_directories(ani_embedded_audio PRIVATE
    "${ANI_ROOT}/include"
    "${ANI_ROOT}/src"
    "${ANI_IMGUI}"
    "${ANI_IMGUI}/backends"
    "${ANI_ROOT}/core/native_surface"
)
target_compile_definitions(ani_embedded_audio PRIVATE
    IMGUI_IMPL_OPENGL_ES3
    IMGUI_DEFINE_MATH_OPERATORS
    GLM_FORCE_CTOR_INIT
)
target_compile_options(ani_embedded_audio PRIVATE
    -O2
    -fexceptions
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)
add_custom_target(ani_embed_audio
    COMMAND "${CMAKE_COMMAND}"
        "-DANI_AUDIO_DIR=${ANI_AUDIO_DIR}"
        "-DANI_OUTPUT=${ANI_AUDIO_EMBED_OUTPUT}"
        "-DANI_AUDIO_MAX_BYTES=${ANI_AUDIO_MAX_BYTES}"
        -P "${ANI_ROOT}/cmake/embed_audio.cmake"
    BYPRODUCTS "${ANI_AUDIO_EMBED_OUTPUT}" "${ANI_AUDIO_EMBED_OUTPUT}.inputs"
    VERBATIM
)
add_dependencies(ani_embedded_audio ani_embed_audio)

set(ANI_CERT_INPUT "${ANI_ROOT}/assets/certs/ca-bundle.pem")
set(ANI_CERT_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_certs.cpp")
add_custom_command(
    OUTPUT "${ANI_CERT_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}"
        "-DANI_CERT_INPUT=${ANI_CERT_INPUT}"
        "-DANI_OUTPUT=${ANI_CERT_OUTPUT}"
        -P "${ANI_ROOT}/cmake/embed_certs.cmake"
    DEPENDS "${ANI_CERT_INPUT}" "${ANI_ROOT}/cmake/embed_certs.cmake"
    COMMENT "Embedding the CA certificate bundle into the executable"
    VERBATIM
)
set_source_files_properties("${ANI_CERT_OUTPUT}" PROPERTIES GENERATED TRUE)

add_library(ani_embedded_certs OBJECT EXCLUDE_FROM_ALL "${ANI_CERT_OUTPUT}")
target_compile_options(ani_embedded_certs PRIVATE -O2)

set(ANI_FONT_DIR "${ANI_ROOT}/assets/fonts")
set(ANI_FONT_MAX_BYTES "33554432" CACHE STRING "Largest font file embedded into the executable (bytes)")
file(GLOB ANI_FONT_FILES CONFIGURE_DEPENDS
    "${ANI_FONT_DIR}/*.ttf"
    "${ANI_FONT_DIR}/*.TTF"
    "${ANI_FONT_DIR}/*.otf"
    "${ANI_FONT_DIR}/*.OTF"
    "${ANI_FONT_DIR}/*.ttc"
    "${ANI_FONT_DIR}/*.TTC"
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${ANI_ROOT}/scripts/font_map.py"
    "${ANI_ROOT}/scripts/select_fonts.py"
    "${ANI_ROOT}/scripts/embed_fonts.py"
)

set(ANI_IMGUI_SOURCES
    "${ANI_IMGUI}/imgui.cpp"
    "${ANI_IMGUI}/imgui_draw.cpp"
    "${ANI_IMGUI}/imgui_tables.cpp"
    "${ANI_IMGUI}/imgui_widgets.cpp"
    "${ANI_IMGUI}/imgui_demo.cpp"
    "${ANI_IMGUI}/backends/imgui_impl_opengl3.cpp"
)

set(ANI_BASE_SOURCES
    "${ANI_ROOT}/src/ani/engine.cpp"
    "${ANI_ROOT}/src/ani/async.cpp"
    "${ANI_ROOT}/src/ani/input.cpp"
    "${ANI_ROOT}/src/ani/keyboard.cpp"
    "${ANI_ROOT}/src/ani/fonts.cpp"
)

function(ani_select_features out_var)
    set(_inputs ${ARGN})
    execute_process(
        COMMAND "${ANI_PYTHON}" "${ANI_ROOT}/scripts/features.py" "${ANI_ROOT}" ${_inputs}
        OUTPUT_VARIABLE _output
        ERROR_VARIABLE _error
        RESULT_VARIABLE _result
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "Feature scan failed: ${_error}")
    endif()
    separate_arguments(_tokens UNIX_COMMAND "${_output}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${_inputs}
        "${ANI_ROOT}/scripts/features.py"
        "${ANI_ROOT}/scripts/libraries.py"
    )
    set(${out_var} "${_tokens}" PARENT_SCOPE)
endfunction()

file(GLOB_RECURSE ANI_FEATURE_TRACKED
    "${ANI_ROOT}/include/ani/*.h"
    "${ANI_ROOT}/src/ani/*.h"
    "${ANI_ROOT}/libs/*/*.txt"
    "${ANI_ROOT}/workspace/*.h"
    "${ANI_ROOT}/examples/*.h"
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ANI_FEATURE_TRACKED})

function(ani_core_for_features out_var)
    set(_tokens ${ARGN})
    set(_sources ${ANI_BASE_SOURCES})
    foreach(item IN LISTS ANI_IMGUI_SOURCES)
        list(APPEND _sources "${item}")
    endforeach()
    set(_defs
        IMGUI_IMPL_OPENGL_ES3
        IMGUI_DEFINE_MATH_OPERATORS
        GLM_FORCE_CTOR_INIT
        ANI_PROJECT_ROOT_PATH="${ANI_ROOT}"
    )
    set(_links "")
    set(_includes "")
    if("config" IN_LIST _tokens)
        list(APPEND _sources
            "${ANI_ROOT}/src/ani/config.cpp"
            "${ANI_ROOT}/src/ani/crypto.cpp"
        )
    endif()
    if("http" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/net.cpp")
        list(APPEND _defs ANI_HAS_EMBEDDED_CERTS)
    endif()
    if("memory" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/memory.cpp")
    endif()
    if("log" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/log.cpp")
    endif()
    if("timer" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/timer.cpp")
        list(APPEND _defs ANI_FEATURE_TIMER)
    endif()
    if("terminal" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/terminal.cpp")
    endif()
    if("images" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_IMAGES ANI_HAS_EMBEDDED_IMAGES)
    endif()
    if("video" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_VIDEO ANI_HAS_EMBEDDED_VIDEOS)
        list(APPEND _links mediandk OpenSLES)
    endif()
    if("audio" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_AUDIO ANI_HAS_EMBEDDED_AUDIO)
        list(APPEND _links mediandk OpenSLES)
    endif()
    if("volume" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/volume.cpp")
        list(APPEND _defs ANI_FEATURE_VOLUME)
    endif()
    if("font" IN_LIST _tokens)
        list(APPEND _sources "${ANI_ROOT}/src/ani/font.cpp" "${ANI_ROOT}/src/ani/shaping.cpp")
        list(APPEND _defs ANI_FEATURE_FONT ANI_HAS_EMBEDDED_FONTS)
    endif()
    if("imgui_notify" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_NOTIFY)
    endif()
    if("imgui_toggle" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_TOGGLE)
    endif()
    if("imgui_wheels" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_WHEELS)
    endif()
    if("imgui_search" IN_LIST _tokens)
        list(APPEND _defs ANI_FEATURE_SEARCH)
    endif()
    foreach(token IN LISTS _tokens)
        string(TOUPPER "${token}" _up)
        if(NOT DEFINED ANI_LIB_${_up}_KIND)
            continue()
        endif()
        set(_kind "${ANI_LIB_${_up}_KIND}")
        list(APPEND _includes ${ANI_LIB_${_up}_INCLUDES})
        if(_kind STREQUAL "source-glob")
            list(APPEND _sources ${ANI_LIB_${_up}_SOURCES})
        elseif(_kind STREQUAL "source-static" OR _kind STREQUAL "prebuilt-archive")
            list(APPEND _links "${ANI_LIB_${_up}_TARGET}")
        endif()
    endforeach()
    string(REPLACE ";" "_" _suffix "${_tokens}")
    if(_suffix STREQUAL "")
        set(_suffix "base")
    endif()
    set(_target "ani_core_${_suffix}")
    if(NOT TARGET "${_target}")
        add_library("${_target}" OBJECT ${_sources})
        target_include_directories("${_target}" PUBLIC
            "${ANI_ROOT}/include"
            "${ANI_ROOT}/src"
            "${ANI_IMGUI}"
            "${ANI_IMGUI}/backends"
            "${ANI_ROOT}/core/native_surface"
            ${_includes}
        )
        target_compile_definitions("${_target}" PUBLIC ${_defs})
        target_compile_options("${_target}" PRIVATE
            -O2
            -fvisibility=hidden
            -fexceptions
            -Wno-unused-parameter
            -Wno-missing-field-initializers
        )
        target_link_libraries("${_target}" PUBLIC
            ${_links}
            android
            log
            EGL
            GLESv3
            dl
            z
            m
        )
    endif()
    set(${out_var} "${_target}" PARENT_SCOPE)
endfunction()

set(ANI_LINK_OPTIONS
    -fPIE
    -pie
    -Wl,--gc-sections
    -Wl,--exclude-libs,ALL
    -s
)

function(ani_select_fonts out_var)
    execute_process(
        COMMAND "${ANI_PYTHON}" "${ANI_ROOT}/scripts/select_fonts.py" "${ANI_ROOT}" ${ARGN}
        OUTPUT_VARIABLE _output
        ERROR_VARIABLE _error
        RESULT_VARIABLE _result
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(NOT _result EQUAL 0)
        message(FATAL_ERROR "Font scan failed: ${_error}")
    endif()
    separate_arguments(_names UNIX_COMMAND "${_output}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ARGN})
    set(${out_var} "${_names}" PARENT_SCOPE)
endfunction()

function(ani_add_embedded_fonts out_var target source)
    ani_select_fonts(_font_names "${source}" "${ANI_ROOT}/src/entry.cpp")
    set(_font_cpp "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts_${target}.cpp")
    set(_font_asm "${CMAKE_CURRENT_BINARY_DIR}/generated/fonts_${target}.S")
    add_custom_command(
        OUTPUT "${_font_cpp}" "${_font_asm}"
        COMMAND "${ANI_PYTHON}" "${ANI_ROOT}/scripts/embed_fonts.py"
            --root "${ANI_ROOT}"
            --output "${_font_cpp}"
            --asm-output "${_font_asm}"
            --max-bytes "${ANI_FONT_MAX_BYTES}"
            ${_font_names}
        DEPENDS
            "${ANI_ROOT}/scripts/embed_fonts.py"
            "${ANI_ROOT}/scripts/font_map.py"
            "${ANI_ROOT}/FontList.txt"
            ${ANI_FONT_FILES}
            "${source}"
            "${ANI_ROOT}/src/entry.cpp"
        COMMENT "Embedding selected fonts for ${target}"
        VERBATIM
    )
    set_source_files_properties("${_font_cpp}" "${_font_asm}" PROPERTIES GENERATED TRUE)
    set(_font_target "ani_embedded_fonts_${target}")
    add_library("${_font_target}" OBJECT EXCLUDE_FROM_ALL "${_font_cpp}" "${_font_asm}")
    target_include_directories("${_font_target}" PRIVATE
        "${ANI_ROOT}/include"
        "${ANI_ROOT}/src"
        "${ANI_IMGUI}"
        "${ANI_IMGUI}/backends"
        "${ANI_ROOT}/core/native_surface"
    )
    target_compile_definitions("${_font_target}" PRIVATE
        IMGUI_IMPL_OPENGL_ES3
        IMGUI_DEFINE_MATH_OPERATORS
        GLM_FORCE_CTOR_INIT
    )
    target_compile_options("${_font_target}" PRIVATE
        -O2
        -fexceptions
        -Wno-unused-parameter
        -Wno-missing-field-initializers
    )
    set(${out_var} "${_font_target}" PARENT_SCOPE)
endfunction()

function(ani_add_ui_executable target source)
    set(_scan_sources "${source}" "${ANI_ROOT}/src/entry.cpp")
    ani_select_features(_tokens ${_scan_sources})
    ani_core_for_features(_core ${_tokens})
    add_executable("${target}" "${source}" "${ANI_ROOT}/src/entry.cpp")
    target_link_libraries("${target}" PRIVATE "${_core}")
    if("http" IN_LIST _tokens)
        target_link_libraries("${target}" PRIVATE ani_embedded_certs)
    endif()
    if("images" IN_LIST _tokens)
        target_link_libraries("${target}" PRIVATE ani_embedded_images)
    endif()
    if("video" IN_LIST _tokens)
        target_link_libraries("${target}" PRIVATE ani_embedded_videos)
    endif()
    if("audio" IN_LIST _tokens)
        target_link_libraries("${target}" PRIVATE ani_embedded_audio)
    endif()
    if("font" IN_LIST _tokens)
        ani_add_embedded_fonts(_embedded_fonts "${target}" "${source}")
        target_link_libraries("${target}" PRIVATE "${_embedded_fonts}")
    endif()
    target_link_options("${target}" PRIVATE ${ANI_LINK_OPTIONS})
    message(STATUS "Features for ${target}: ${_tokens}")
endfunction()

file(GLOB ANI_WORKSPACE_SOURCES CONFIGURE_DEPENDS "${ANI_ROOT}/workspace/*.cpp")
list(SORT ANI_WORKSPACE_SOURCES)
set(ANI_WORKSPACE_TARGETS "")

foreach(workspace IN LISTS ANI_WORKSPACE_SOURCES)
    get_filename_component(workspace_name "${workspace}" NAME_WE)
    if(workspace_name STREQUAL "main")
        set(workspace_target "android-native-imgui")
    else()
        set(workspace_target "android-native-imgui-${workspace_name}")
    endif()

    ani_add_ui_executable("${workspace_target}" "${workspace}")
    set_target_properties("${workspace_target}" PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
        OUTPUT_NAME "${workspace_target}"
    )
    list(APPEND ANI_WORKSPACE_TARGETS "${workspace_target}")
endforeach()

add_custom_target(ani_workspaces DEPENDS ${ANI_WORKSPACE_TARGETS})

option(ANI_BUILD_EXAMPLES "Build every file in examples/" OFF)
if(ANI_BUILD_EXAMPLES)
    add_subdirectory(examples "${CMAKE_BINARY_DIR}/examples-build")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/example-mode-menu/sniper_3d/jni/main.cpp")
        ani_add_ui_executable(example_esp_example
            "${CMAKE_CURRENT_SOURCE_DIR}/example-mode-menu/sniper_3d/jni/main.cpp")
        set_target_properties(example_esp_example PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
        )
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/example-mode-menu/battle_royale_offline/jni/main.cpp")
        ani_add_ui_executable(example_battle_royale_esp
            "${CMAKE_CURRENT_SOURCE_DIR}/example-mode-menu/battle_royale_offline/jni/main.cpp")
        set_target_properties(example_battle_royale_esp PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
        )
    endif()
    file(GLOB ANI_GAME_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/game_example/*/jni/main.cpp"
    )
    list(SORT ANI_GAME_SOURCES)
    foreach(game_source IN LISTS ANI_GAME_SOURCES)
        get_filename_component(game_jni "${game_source}" DIRECTORY)
        get_filename_component(game_dir "${game_jni}" DIRECTORY)
        get_filename_component(game_name "${game_dir}" NAME)
        ani_add_ui_executable("game_${game_name}" "${game_source}")
        set_target_properties("game_${game_name}" PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/examples"
        )
    endforeach()
    message(STATUS "Examples: ${CMAKE_BINARY_DIR}/examples")
endif()

message(STATUS "android-native-imgui configured for ${ANDROID_ABI}")
message(STATUS "Output: ${CMAKE_BINARY_DIR}/android-native-imgui")
