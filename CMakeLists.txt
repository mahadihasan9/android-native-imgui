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

project(android_native_imgui VERSION 1.0.0 LANGUAGES C CXX)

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
set(ANI_IMGUI "${ANI_ROOT}/third_party/imgui")
set(ANI_KMEX "${ANI_ROOT}/libs/kittymemoryex")
set(ANI_KEYSTONE "${ANI_ROOT}/libs/keystone")
set(ANI_NOTIFY "${ANI_ROOT}/libs/imgui-notify")
set(ANI_TOGGLE "${ANI_ROOT}/libs/imgui-toggle")
set(ANI_NLOHMANN "${ANI_ROOT}/libs/nlohmann")
set(ANI_MBEDTLS "${ANI_ROOT}/libs/mbedtls")

if(NOT EXISTS "${ANI_IMGUI}/imgui.cpp")
    message(FATAL_ERROR "Dear ImGui is missing. Run 'make update' or place sources in third_party/imgui.")
endif()
if(NOT EXISTS "${ANI_KMEX}/KittyMemoryEx/KittyMemoryMgr.hpp")
    message(FATAL_ERROR "KittyMemoryEx is missing. Run 'make update'.")
endif()
if(NOT EXISTS "${ANI_KEYSTONE}/include/keystone/keystone.h")
    message(FATAL_ERROR "Keystone is missing. Run 'make update'.")
endif()
if(NOT EXISTS "${ANI_MBEDTLS}/include/mbedtls/ssl.h")
    message(FATAL_ERROR "mbedTLS is missing. Run 'make update'.")
endif()

option(ANI_KEYSTONE_FROM_SOURCE "Build Keystone from source instead of using the bundled archive" OFF)
set(ANI_JOBS 4 CACHE STRING "Parallel jobs used for the Keystone build")

set(ANI_KEYSTONE_PREBUILT
    "${ANI_KMEX}/KittyMemoryEx/Deps/Keystone/libs-android/${ANDROID_ABI}/libkeystone.a")

if(NOT ANI_KEYSTONE_FROM_SOURCE AND EXISTS "${ANI_KEYSTONE_PREBUILT}")
    message(STATUS "Using bundled Keystone: ${ANI_KEYSTONE_PREBUILT}")
    add_library(keystone STATIC IMPORTED GLOBAL)
    set_target_properties(keystone PROPERTIES
        IMPORTED_LOCATION "${ANI_KEYSTONE_PREBUILT}"
        INTERFACE_INCLUDE_DIRECTORIES
            "${ANI_KEYSTONE}/include;${ANI_KMEX}/KittyMemoryEx/Deps/Keystone/includes"
    )
else()
    message(STATUS "Building Keystone from source (this is the heaviest step)")
    include(ExternalProject)

    get_filename_component(ANI_TOOLCHAIN "${CMAKE_TOOLCHAIN_FILE}" ABSOLUTE)
    set(ANI_KEYSTONE_BUILD "${CMAKE_BINARY_DIR}/keystone-build")
    file(MAKE_DIRECTORY "${ANI_KEYSTONE_BUILD}/NATIVE")

    ExternalProject_Add(keystone_project
        SOURCE_DIR "${ANI_KEYSTONE}"
        BINARY_DIR "${ANI_KEYSTONE_BUILD}"
        CMAKE_GENERATOR "${CMAKE_GENERATOR}"
        CMAKE_ARGS
            "-DCMAKE_TOOLCHAIN_FILE=${ANI_TOOLCHAIN}"
            "-DANDROID_ABI=${ANDROID_ABI}"
            "-DANDROID_PLATFORM=${ANDROID_PLATFORM}"
            "-DANDROID_STL=c++_static"
            "-DCMAKE_BUILD_TYPE=Release"
            "-DBUILD_LIBS_ONLY=1"
            "-DBUILD_SHARED_LIBS=OFF"
            "-DKEYSTONE_BUILD_STATIC_RUNTIME=OFF"
            "-DKEYSTONE_BUILD_TESTS=OFF"
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --target keystone --parallel ${ANI_JOBS}
        INSTALL_COMMAND ""
        UPDATE_COMMAND ""
        BUILD_BYPRODUCTS "${ANI_KEYSTONE_BUILD}/llvm/lib/libkeystone.a"
        LOG_BUILD ON
    )

    add_library(keystone STATIC IMPORTED GLOBAL)
    set_target_properties(keystone PROPERTIES
        IMPORTED_LOCATION "${ANI_KEYSTONE_BUILD}/llvm/lib/libkeystone.a"
        INTERFACE_INCLUDE_DIRECTORIES "${ANI_KEYSTONE}/include"
    )
endif()

file(GLOB ANI_MBEDTLS_SOURCES "${ANI_MBEDTLS}/library/*.c")
add_library(ani_mbedtls STATIC ${ANI_MBEDTLS_SOURCES})
target_include_directories(ani_mbedtls PUBLIC "${ANI_MBEDTLS}/include")
target_compile_options(ani_mbedtls PRIVATE -O2 -w)

set(ANI_SOURCES
    src/ani/engine.cpp
    src/ani/input.cpp
    src/ani/keyboard.cpp
    src/ani/config.cpp
    src/ani/crypto.cpp
    src/ani/net.cpp
    src/ani/memory.cpp
    src/ani/fonts.cpp
    src/ani/log.cpp
    src/ani/terminal.cpp
    src/ani/clipboard.cpp
    src/ani/images.cpp
)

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
list(APPEND ANI_SOURCES "${ANI_EMBED_OUTPUT}")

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
list(APPEND ANI_SOURCES "${ANI_CERT_OUTPUT}")

set(ANI_CLIPBOARD_INPUT "${ANI_ROOT}/assets/clipboard/ani_clipboard.dex")
set(ANI_CLIPBOARD_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_clipboard.cpp")
add_custom_command(
    OUTPUT "${ANI_CLIPBOARD_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}"
        "-DANI_CLIPBOARD_INPUT=${ANI_CLIPBOARD_INPUT}"
        "-DANI_OUTPUT=${ANI_CLIPBOARD_OUTPUT}"
        -P "${ANI_ROOT}/cmake/embed_clipboard.cmake"
    DEPENDS "${ANI_CLIPBOARD_INPUT}" "${ANI_ROOT}/cmake/embed_clipboard.cmake"
    COMMENT "Embedding the clipboard helper DEX"
    VERBATIM
)
set_source_files_properties("${ANI_CLIPBOARD_OUTPUT}" PROPERTIES GENERATED TRUE)
list(APPEND ANI_SOURCES "${ANI_CLIPBOARD_OUTPUT}")

set(ANI_IMGUI_SOURCES
    "${ANI_IMGUI}/imgui.cpp"
    "${ANI_IMGUI}/imgui_draw.cpp"
    "${ANI_IMGUI}/imgui_tables.cpp"
    "${ANI_IMGUI}/imgui_widgets.cpp"
    "${ANI_IMGUI}/imgui_demo.cpp"
    "${ANI_IMGUI}/backends/imgui_impl_opengl3.cpp"
)

file(GLOB ANI_KMEX_SOURCES "${ANI_KMEX}/KittyMemoryEx/*.cpp")

set(ANI_TOGGLE_SOURCES
    "${ANI_TOGGLE}/imgui_toggle.cpp"
    "${ANI_TOGGLE}/imgui_toggle_palette.cpp"
    "${ANI_TOGGLE}/imgui_toggle_presets.cpp"
    "${ANI_TOGGLE}/imgui_toggle_renderer.cpp"
)


add_library(ani_core OBJECT
    ${ANI_SOURCES}
    ${ANI_IMGUI_SOURCES}
    ${ANI_KMEX_SOURCES}
    ${ANI_TOGGLE_SOURCES}
)

target_include_directories(ani_core PUBLIC
    "${ANI_ROOT}/include"
    "${ANI_ROOT}/src"
    "${ANI_IMGUI}"
    "${ANI_IMGUI}/backends"
    "${ANI_ROOT}/third_party/native_surface"
    "${ANI_ROOT}/third_party/stb"
    "${ANI_KMEX}"
    "${ANI_ROOT}/libs/keystone-compat"
    "${ANI_KEYSTONE}/include"
    "${ANI_NOTIFY}"
    "${ANI_TOGGLE}"
    "${ANI_NLOHMANN}"
)

target_compile_definitions(ani_core PUBLIC
    IMGUI_IMPL_OPENGL_ES3
    IMGUI_DEFINE_MATH_OPERATORS
    GLM_FORCE_CTOR_INIT
    ANI_HAS_EMBEDDED_IMAGES
    ANI_HAS_EMBEDDED_CERTS
)

target_compile_options(ani_core PRIVATE
    -O2
    -fvisibility=hidden
    -fexceptions
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

target_link_libraries(ani_core PUBLIC
    keystone
    ani_mbedtls
    android
    log
    EGL
    GLESv3
    dl
    z
    m
)

set(ANI_LINK_OPTIONS
    -fPIE
    -pie
    -Wl,--gc-sections
    -Wl,--exclude-libs,ALL
    -s
)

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

    add_executable("${workspace_target}" "${workspace}" src/entry.cpp)
    if(TARGET keystone_project)
        add_dependencies("${workspace_target}" keystone_project)
    endif()

    target_link_libraries("${workspace_target}" PRIVATE ani_core)
    target_link_options("${workspace_target}" PRIVATE ${ANI_LINK_OPTIONS})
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
    message(STATUS "Examples: ${CMAKE_BINARY_DIR}/examples")
endif()

message(STATUS "android-native-imgui configured for ${ANDROID_ABI}")
message(STATUS "Output: ${CMAKE_BINARY_DIR}/android-native-imgui")
