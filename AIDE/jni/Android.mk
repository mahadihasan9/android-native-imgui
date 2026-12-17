# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

LOCAL_PATH := $(call my-dir)

PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)

ifndef ANI_PROJECT_DIR
ANI_PROJECT_DIR := .
endif

ifndef ANI_MAIN_FILE
ANI_MAIN_FILE := main.cpp
endif

include $(CLEAR_VARS)

LOCAL_MODULE := android-native-imgui
LOCAL_MODULE_TAGS := optional

LOCAL_SRC_FILES := \
    $(PROJECT_ROOT)/src/entry.cpp \
    $(ANI_PROJECT_DIR)/$(ANI_MAIN_FILE) \
    $(PROJECT_ROOT)/src/ani/engine.cpp \
    $(PROJECT_ROOT)/src/ani/input.cpp \
    $(PROJECT_ROOT)/src/ani/keyboard.cpp \
    $(PROJECT_ROOT)/src/ani/config.cpp \
    $(PROJECT_ROOT)/src/ani/crypto.cpp \
    $(PROJECT_ROOT)/src/ani/net.cpp \
    $(PROJECT_ROOT)/src/ani/memory.cpp \
    $(PROJECT_ROOT)/src/ani/fonts.cpp \
    $(PROJECT_ROOT)/src/ani/log.cpp \
    $(PROJECT_ROOT)/src/ani/terminal.cpp \
    $(PROJECT_ROOT)/src/ani/images.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_draw.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_tables.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_widgets.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_demo.cpp \
    $(PROJECT_ROOT)/third_party/imgui/backends/imgui_impl_opengl3.cpp

LOCAL_C_INCLUDES := \
    $(PROJECT_ROOT)/include \
    $(PROJECT_ROOT)/src \
    $(PROJECT_ROOT)/third_party/imgui \
    $(PROJECT_ROOT)/third_party/imgui/backends \
    $(PROJECT_ROOT)/third_party/native_surface \
    $(PROJECT_ROOT)/third_party/stb

LOCAL_CPPFLAGS := \
    -O2 \
    -fPIE \
    -fexceptions \
    -std=c++17 \
    -DIMGUI_IMPL_OPENGL_ES3 \
    -DIMGUI_DEFINE_MATH_OPERATORS \
    -Wno-error=format-security \
    -Wno-format-security \
    -Wno-unused-parameter \
    -Wno-missing-field-initializers

LOCAL_LDLIBS := -landroid -llog -lEGL -lGLESv3 -ldl -lz -lm
LOCAL_LDFLAGS := -pie -fPIE -Wl,--gc-sections -Wl,--exclude-libs,ALL -s

include $(PROJECT_ROOT)/libs/libraries.mk
include $(BUILD_EXECUTABLE)
