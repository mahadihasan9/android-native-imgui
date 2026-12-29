# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

ANI_LIBRARY_IDS :=
ANI_LIBRARY_IDS += audio
ANI_LIBRARY_IDS += bidi
ANI_LIBRARY_IDS += examplelibs
ANI_LIBRARY_IDS += harfbuzz
ANI_LIBRARY_IDS += http
ANI_LIBRARY_IDS += mbedtls
ANI_LIBRARY_IDS += images
ANI_LIBRARY_IDS += imgui_datepicker
ANI_LIBRARY_IDS += imgui_datepicker_emarti
ANI_LIBRARY_IDS += imgui_filebrowser
ANI_LIBRARY_IDS += imgui_knobs
ANI_LIBRARY_IDS += imgui_notify
ANI_LIBRARY_IDS += imgui_search
ANI_LIBRARY_IDS += imgui_spinner
ANI_LIBRARY_IDS += imgui_toggle
ANI_LIBRARY_IDS += imgui_wheels
ANI_LIBRARY_IDS += keystone
ANI_LIBRARY_IDS += kittymemoryex
ANI_LIBRARY_IDS += nlohmann
ANI_LIBRARY_IDS += unityscan
ANI_LIBRARY_IDS += video

ANI_LIB_audio_KIND := source-glob
ANI_LIB_audio_SOURCES :=
ANI_LIB_audio_INCLUDES :=
ANI_LIB_audio_LDLIBS :=
ANI_LIB_audio_SOURCES += $(PROJECT_ROOT)/libs/audio/audio.cpp
ANI_LIB_audio_INCLUDES += $(PROJECT_ROOT)/include/ani

ANI_LIB_bidi_KIND := source-static
ANI_LIB_bidi_SOURCES :=
ANI_LIB_bidi_INCLUDES :=
ANI_LIB_bidi_LDLIBS :=
ANI_LIB_bidi_SOURCES += $(PROJECT_ROOT)/libs/bidi/src/bidi.cpp
ANI_LIB_bidi_SOURCES += $(wildcard $(PROJECT_ROOT)/libs/bidi/src/detail/*.cpp)
ANI_LIB_bidi_INCLUDES += $(PROJECT_ROOT)/libs/bidi/include
ANI_LIB_bidi_INCLUDES += $(PROJECT_ROOT)/libs/bidi/src
ANI_LIB_bidi_INCLUDES += $(PROJECT_ROOT)/libs/bidi/src/detail

ANI_LIB_examplelibs_KIND := source-glob
ANI_LIB_examplelibs_SOURCES :=
ANI_LIB_examplelibs_INCLUDES :=
ANI_LIB_examplelibs_LDLIBS :=
ANI_LIB_examplelibs_SOURCES += $(PROJECT_ROOT)/libs/examplelibs/examplelibs.cpp
ANI_LIB_examplelibs_INCLUDES += $(PROJECT_ROOT)/libs/examplelibs/include

ANI_LIB_harfbuzz_KIND := source-static
ANI_LIB_harfbuzz_SOURCES :=
ANI_LIB_harfbuzz_INCLUDES :=
ANI_LIB_harfbuzz_LDLIBS :=
ANI_LIB_harfbuzz_SOURCES += $(PROJECT_ROOT)/libs/harfbuzz/src/harfbuzz.cc
ANI_LIB_harfbuzz_INCLUDES += $(PROJECT_ROOT)/libs/harfbuzz/src

ANI_LIB_http_KIND := built-in
ANI_LIB_http_SOURCES :=
ANI_LIB_http_INCLUDES :=
ANI_LIB_http_LDLIBS :=
ANI_LIB_http_INCLUDES += $(PROJECT_ROOT)/include/ani

ANI_LIB_mbedtls_KIND := source-static
ANI_LIB_mbedtls_SOURCES :=
ANI_LIB_mbedtls_INCLUDES :=
ANI_LIB_mbedtls_LDLIBS :=
ANI_LIB_mbedtls_SOURCES += $(wildcard $(PROJECT_ROOT)/libs/mbedtls/library/*.c)
ANI_LIB_mbedtls_INCLUDES += $(PROJECT_ROOT)/libs/mbedtls/include

ANI_LIB_images_KIND := source-glob
ANI_LIB_images_SOURCES :=
ANI_LIB_images_INCLUDES :=
ANI_LIB_images_LDLIBS :=
ANI_LIB_images_SOURCES += $(PROJECT_ROOT)/libs/images/images.cpp
ANI_LIB_images_INCLUDES += $(PROJECT_ROOT)/include/ani
ANI_LIB_images_INCLUDES += $(PROJECT_ROOT)/libs/images/stb

ANI_LIB_imgui_datepicker_KIND := source-glob
ANI_LIB_imgui_datepicker_SOURCES :=
ANI_LIB_imgui_datepicker_INCLUDES :=
ANI_LIB_imgui_datepicker_LDLIBS :=
ANI_LIB_imgui_datepicker_SOURCES += $(PROJECT_ROOT)/libs/imgui-datepicker/ImGuiDatePicker.cpp
ANI_LIB_imgui_datepicker_INCLUDES += $(PROJECT_ROOT)/libs/imgui-datepicker

ANI_LIB_imgui_datepicker_emarti_KIND := header-only
ANI_LIB_imgui_datepicker_emarti_SOURCES :=
ANI_LIB_imgui_datepicker_emarti_INCLUDES :=
ANI_LIB_imgui_datepicker_emarti_LDLIBS :=
ANI_LIB_imgui_datepicker_emarti_INCLUDES += $(PROJECT_ROOT)/libs/imgui-datepicker-emarti

ANI_LIB_imgui_filebrowser_KIND := source-glob
ANI_LIB_imgui_filebrowser_SOURCES :=
ANI_LIB_imgui_filebrowser_INCLUDES :=
ANI_LIB_imgui_filebrowser_LDLIBS :=
ANI_LIB_imgui_filebrowser_SOURCES += $(PROJECT_ROOT)/libs/imgui-filebrowser/ImGuiFileBrowser.cpp
ANI_LIB_imgui_filebrowser_INCLUDES += $(PROJECT_ROOT)/libs/imgui-filebrowser

ANI_LIB_imgui_knobs_KIND := source-glob
ANI_LIB_imgui_knobs_SOURCES :=
ANI_LIB_imgui_knobs_INCLUDES :=
ANI_LIB_imgui_knobs_LDLIBS :=
ANI_LIB_imgui_knobs_SOURCES += $(PROJECT_ROOT)/libs/imgui-knobs/imgui-knobs.cpp
ANI_LIB_imgui_knobs_INCLUDES += $(PROJECT_ROOT)/libs/imgui-knobs

ANI_LIB_imgui_notify_KIND := header-only
ANI_LIB_imgui_notify_SOURCES :=
ANI_LIB_imgui_notify_INCLUDES :=
ANI_LIB_imgui_notify_LDLIBS :=
ANI_LIB_imgui_notify_INCLUDES += $(PROJECT_ROOT)/libs/imgui-notify

ANI_LIB_imgui_search_KIND := source-glob
ANI_LIB_imgui_search_SOURCES :=
ANI_LIB_imgui_search_INCLUDES :=
ANI_LIB_imgui_search_LDLIBS :=
ANI_LIB_imgui_search_SOURCES += $(PROJECT_ROOT)/libs/imgui-search/imsearch.cpp
ANI_LIB_imgui_search_INCLUDES += $(PROJECT_ROOT)/libs/imgui-search

ANI_LIB_imgui_spinner_KIND := header-only
ANI_LIB_imgui_spinner_SOURCES :=
ANI_LIB_imgui_spinner_INCLUDES :=
ANI_LIB_imgui_spinner_LDLIBS :=
ANI_LIB_imgui_spinner_INCLUDES += $(PROJECT_ROOT)/libs/imgui-spinner

ANI_LIB_imgui_toggle_KIND := source-glob
ANI_LIB_imgui_toggle_SOURCES :=
ANI_LIB_imgui_toggle_INCLUDES :=
ANI_LIB_imgui_toggle_LDLIBS :=
ANI_LIB_imgui_toggle_SOURCES += $(wildcard $(PROJECT_ROOT)/libs/imgui-toggle/*.cpp)
ANI_LIB_imgui_toggle_INCLUDES += $(PROJECT_ROOT)/libs/imgui-toggle

ANI_LIB_imgui_wheels_KIND := source-glob
ANI_LIB_imgui_wheels_SOURCES :=
ANI_LIB_imgui_wheels_INCLUDES :=
ANI_LIB_imgui_wheels_LDLIBS :=
ANI_LIB_imgui_wheels_SOURCES += $(PROJECT_ROOT)/libs/imgui-wheels/imgui-wheels.cpp
ANI_LIB_imgui_wheels_INCLUDES += $(PROJECT_ROOT)/libs/imgui-wheels

ANI_LIB_keystone_KIND := prebuilt-archive
ANI_LIB_keystone_SOURCES :=
ANI_LIB_keystone_INCLUDES :=
ANI_LIB_keystone_LDLIBS :=
ANI_LIB_keystone_LDLIBS += $(PROJECT_ROOT)/libs/keystone/libs-android/$(TARGET_ARCH_ABI)/libkeystone.a
ANI_LIB_keystone_INCLUDES += $(PROJECT_ROOT)/libs/keystone/include

ANI_LIB_kittymemoryex_KIND := source-glob
ANI_LIB_kittymemoryex_SOURCES :=
ANI_LIB_kittymemoryex_INCLUDES :=
ANI_LIB_kittymemoryex_LDLIBS :=
ANI_LIB_kittymemoryex_SOURCES += $(wildcard $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/*.cpp)
ANI_LIB_kittymemoryex_INCLUDES += $(PROJECT_ROOT)/libs/kittymemoryex

ANI_LIB_nlohmann_KIND := header-only
ANI_LIB_nlohmann_SOURCES :=
ANI_LIB_nlohmann_INCLUDES :=
ANI_LIB_nlohmann_LDLIBS :=
ANI_LIB_nlohmann_INCLUDES += $(PROJECT_ROOT)/libs/nlohmann

ANI_LIB_unityscan_KIND := source-glob
ANI_LIB_unityscan_SOURCES :=
ANI_LIB_unityscan_INCLUDES :=
ANI_LIB_unityscan_LDLIBS :=
ANI_LIB_unityscan_SOURCES += $(PROJECT_ROOT)/libs/unityscan/unityscan.cpp
ANI_LIB_unityscan_INCLUDES += $(PROJECT_ROOT)/libs/unityscan/include

ANI_LIB_video_KIND := source-glob
ANI_LIB_video_SOURCES :=
ANI_LIB_video_INCLUDES :=
ANI_LIB_video_LDLIBS :=
ANI_LIB_video_SOURCES += $(PROJECT_ROOT)/libs/video/video.cpp
ANI_LIB_video_INCLUDES += $(PROJECT_ROOT)/include/ani
