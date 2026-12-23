# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

set(ANI_LIB_EXAMPLELIBS_KIND "source-glob")
set(ANI_LIB_EXAMPLELIBS_INCLUDES "")
list(APPEND ANI_LIB_EXAMPLELIBS_INCLUDES "${ANI_ROOT}/libs/examplelibs/include")
set(ANI_LIB_EXAMPLELIBS_SOURCES "")
list(APPEND ANI_LIB_EXAMPLELIBS_SOURCES "${ANI_ROOT}/libs/examplelibs/examplelibs.cpp")

set(ANI_LIB_HTTP_KIND "built-in")
set(ANI_LIB_HTTP_INCLUDES "")
list(APPEND ANI_LIB_HTTP_INCLUDES "${ANI_ROOT}/include/ani")

set(ANI_LIB_MBEDTLS_KIND "source-static")
set(ANI_LIB_MBEDTLS_INCLUDES "")
list(APPEND ANI_LIB_MBEDTLS_INCLUDES "${ANI_ROOT}/libs/mbedtls/include")
set(ANI_LIB_MBEDTLS_SOURCES "")
file(GLOB ANI_LIB_MBEDTLS_PART_0 CONFIGURE_DEPENDS "${ANI_ROOT}/libs/mbedtls/library/*.c")
list(APPEND ANI_LIB_MBEDTLS_SOURCES ${ANI_LIB_MBEDTLS_PART_0})
add_library(ani_lib_mbedtls STATIC EXCLUDE_FROM_ALL ${ANI_LIB_MBEDTLS_SOURCES})
target_include_directories(ani_lib_mbedtls PUBLIC "${ANI_ROOT}/libs/mbedtls/include")
target_compile_options(ani_lib_mbedtls PRIVATE -O2 -w)
set(ANI_LIB_MBEDTLS_TARGET "ani_lib_mbedtls")

set(ANI_LIB_IMGUI_NOTIFY_KIND "header-only")
set(ANI_LIB_IMGUI_NOTIFY_INCLUDES "")
list(APPEND ANI_LIB_IMGUI_NOTIFY_INCLUDES "${ANI_ROOT}/libs/imgui-notify")

set(ANI_LIB_IMGUI_TOGGLE_KIND "source-glob")
set(ANI_LIB_IMGUI_TOGGLE_INCLUDES "")
list(APPEND ANI_LIB_IMGUI_TOGGLE_INCLUDES "${ANI_ROOT}/libs/imgui-toggle")
set(ANI_LIB_IMGUI_TOGGLE_SOURCES "")
file(GLOB ANI_LIB_IMGUI_TOGGLE_PART_0 CONFIGURE_DEPENDS "${ANI_ROOT}/libs/imgui-toggle/*.cpp")
list(APPEND ANI_LIB_IMGUI_TOGGLE_SOURCES ${ANI_LIB_IMGUI_TOGGLE_PART_0})

set(ANI_LIB_KEYSTONE_KIND "prebuilt-archive")
set(ANI_LIB_KEYSTONE_INCLUDES "")
list(APPEND ANI_LIB_KEYSTONE_INCLUDES "${ANI_ROOT}/libs/keystone/include")
set(ANI_LIB_KEYSTONE_ARCHIVE "${ANI_ROOT}/libs/keystone/libs-android/${ANDROID_ABI}/libkeystone.a")
if(NOT EXISTS "${ANI_LIB_KEYSTONE_ARCHIVE}")
    message(FATAL_ERROR "Missing prebuilt library: ${ANI_LIB_KEYSTONE_ARCHIVE}")
endif()
add_library(ani_lib_keystone STATIC IMPORTED GLOBAL)
set_target_properties(ani_lib_keystone PROPERTIES
    IMPORTED_LOCATION "${ANI_LIB_KEYSTONE_ARCHIVE}"
    INTERFACE_INCLUDE_DIRECTORIES "${ANI_ROOT}/libs/keystone/include"
)
set(ANI_LIB_KEYSTONE_TARGET "ani_lib_keystone")

set(ANI_LIB_KITTYMEMORYEX_KIND "source-glob")
set(ANI_LIB_KITTYMEMORYEX_INCLUDES "")
list(APPEND ANI_LIB_KITTYMEMORYEX_INCLUDES "${ANI_ROOT}/libs/kittymemoryex")
set(ANI_LIB_KITTYMEMORYEX_SOURCES "")
file(GLOB ANI_LIB_KITTYMEMORYEX_PART_0 CONFIGURE_DEPENDS "${ANI_ROOT}/libs/kittymemoryex/KittyMemoryEx/*.cpp")
list(APPEND ANI_LIB_KITTYMEMORYEX_SOURCES ${ANI_LIB_KITTYMEMORYEX_PART_0})

set(ANI_LIB_NLOHMANN_KIND "header-only")
set(ANI_LIB_NLOHMANN_INCLUDES "")
list(APPEND ANI_LIB_NLOHMANN_INCLUDES "${ANI_ROOT}/libs/nlohmann")

set(ANI_LIB_UNITYSCAN_KIND "source-glob")
set(ANI_LIB_UNITYSCAN_INCLUDES "")
list(APPEND ANI_LIB_UNITYSCAN_INCLUDES "${ANI_ROOT}/libs/unityscan/include")
set(ANI_LIB_UNITYSCAN_SOURCES "")
list(APPEND ANI_LIB_UNITYSCAN_SOURCES "${ANI_ROOT}/libs/unityscan/unityscan.cpp")
