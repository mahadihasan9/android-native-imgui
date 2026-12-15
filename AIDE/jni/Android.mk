# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

ifndef LOCAL_PATH
LOCAL_PATH := $(call my-dir)
endif

PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)

ifndef ANI_PROJECT_DIR
ANI_PROJECT_DIR := .
endif

include $(CLEAR_VARS)

LOCAL_MODULE := android-native-imgui
LOCAL_MODULE_TAGS := optional

LOCAL_SRC_FILES := \
    $(PROJECT_ROOT)/src/entry.cpp \
    $(ANI_PROJECT_DIR)/main.cpp \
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
    $(PROJECT_ROOT)/libs/simplemath/simplemath.cpp \
    $(wildcard $(PROJECT_ROOT)/libs/mbedtls/library/*.c) \
    $(PROJECT_ROOT)/third_party/imgui/imgui.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_draw.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_tables.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_widgets.cpp \
    $(PROJECT_ROOT)/third_party/imgui/imgui_demo.cpp \
    $(PROJECT_ROOT)/third_party/imgui/backends/imgui_impl_opengl3.cpp \
    $(PROJECT_ROOT)/libs/imgui-toggle/imgui_toggle.cpp \
    $(PROJECT_ROOT)/libs/imgui-toggle/imgui_toggle_palette.cpp \
    $(PROJECT_ROOT)/libs/imgui-toggle/imgui_toggle_presets.cpp \
    $(PROJECT_ROOT)/libs/imgui-toggle/imgui_toggle_renderer.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyAsm.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyIOFile.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemOp.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemoryEx.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemoryMgr.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyPerfEvent.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyPtrValidator.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyScanner.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyTrace.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyUtils.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/MemoryBackup.cpp \
    $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/MemoryPatch.cpp

LOCAL_C_INCLUDES := \
    $(PROJECT_ROOT)/include \
    $(PROJECT_ROOT)/src \
    $(PROJECT_ROOT)/third_party/imgui \
    $(PROJECT_ROOT)/third_party/imgui/backends \
    $(PROJECT_ROOT)/third_party/native_surface \
    $(PROJECT_ROOT)/third_party/stb \
    $(PROJECT_ROOT)/libs/kittymemoryex \
    $(PROJECT_ROOT)/libs/keystone-compat \
    $(PROJECT_ROOT)/libs/keystone/include \
    $(PROJECT_ROOT)/libs/imgui-notify \
    $(PROJECT_ROOT)/libs/imgui-toggle \
    $(PROJECT_ROOT)/libs/mbedtls/include \
    $(PROJECT_ROOT)/libs/nlohmann \
    $(PROJECT_ROOT)/libs/simplemath/include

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

KEYSTONE_LIB := $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/libs-android/$(TARGET_ARCH_ABI)/libkeystone.a
ifneq ($(wildcard $(KEYSTONE_LIB)),)
LOCAL_LDLIBS += $(KEYSTONE_LIB)
LOCAL_C_INCLUDES += $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/includes
else
LOCAL_CPPFLAGS += -DkNO_KEYSTONE
endif

include $(BUILD_EXECUTABLE)
