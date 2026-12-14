# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

LOCAL_PATH := $(call my-dir)
ROOT := $(abspath $(LOCAL_PATH)/../..)

include $(CLEAR_VARS)

LOCAL_MODULE := android-native-imgui
LOCAL_MODULE_TAGS := optional

LOCAL_SRC_FILES := \
    $(ROOT)/src/entry.cpp \
    $(ROOT)/workspace/main.cpp \
    $(ROOT)/src/ani/engine.cpp \
    $(ROOT)/src/ani/input.cpp \
    $(ROOT)/src/ani/keyboard.cpp \
    $(ROOT)/src/ani/config.cpp \
    $(ROOT)/src/ani/crypto.cpp \
    $(ROOT)/src/ani/net.cpp \
    $(ROOT)/src/ani/memory.cpp \
    $(ROOT)/src/ani/fonts.cpp \
    $(ROOT)/src/ani/log.cpp \
    $(ROOT)/src/ani/clipboard.cpp \
    $(ROOT)/src/ani/terminal.cpp \
    $(ROOT)/src/ani/images.cpp \
    $(wildcard $(ROOT)/libs/mbedtls/library/*.c) \
    $(ROOT)/third_party/imgui/imgui.cpp \
    $(ROOT)/third_party/imgui/imgui_draw.cpp \
    $(ROOT)/third_party/imgui/imgui_tables.cpp \
    $(ROOT)/third_party/imgui/imgui_widgets.cpp \
    $(ROOT)/third_party/imgui/imgui_demo.cpp \
    $(ROOT)/third_party/imgui/backends/imgui_impl_opengl3.cpp \
    $(ROOT)/libs/imgui-toggle/imgui_toggle.cpp \
    $(ROOT)/libs/imgui-toggle/imgui_toggle_palette.cpp \
    $(ROOT)/libs/imgui-toggle/imgui_toggle_presets.cpp \
    $(ROOT)/libs/imgui-toggle/imgui_toggle_renderer.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyAsm.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyIOFile.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemOp.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemoryEx.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyMemoryMgr.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyPerfEvent.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyPtrValidator.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyScanner.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyTrace.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/KittyUtils.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/MemoryBackup.cpp \
    $(ROOT)/libs/kittymemoryex/KittyMemoryEx/MemoryPatch.cpp

LOCAL_C_INCLUDES := \
    $(ROOT)/include \
    $(ROOT)/src \
    $(ROOT)/third_party/imgui \
    $(ROOT)/third_party/imgui/backends \
    $(ROOT)/third_party/native_surface \
    $(ROOT)/third_party/stb \
    $(ROOT)/libs/kittymemoryex \
    $(ROOT)/libs/keystone-compat \
    $(ROOT)/libs/keystone/include \
    $(ROOT)/libs/imgui-notify \
    $(ROOT)/libs/imgui-toggle \
    $(ROOT)/libs/mbedtls/include \
    $(ROOT)/libs/nlohmann

LOCAL_CPPFLAGS := \
    -O2 \
    -fPIE \
    -DIMGUI_IMPL_OPENGL_ES3 \
    -DIMGUI_DEFINE_MATH_OPERATORS \
    -DGLM_FORCE_CTOR_INIT \
    -Wno-error=format-security \
    -Wno-format-security \
    -Wno-unused-parameter \
    -Wno-missing-field-initializers

LOCAL_LDLIBS := -landroid -llog -lEGL -lGLESv3 -ldl -lz -lm
LOCAL_LDFLAGS := -pie -fPIE -Wl,--gc-sections -Wl,--exclude-libs,ALL -s

KEYSTONE_LIB := $(ROOT)/libs/prebuilt/$(TARGET_ARCH_ABI)/libkeystone.a
ifeq ($(wildcard $(KEYSTONE_LIB)),)
    KEYSTONE_LIB := $(ROOT)/libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/libs-android/$(TARGET_ARCH_ABI)/libkeystone.a
    LOCAL_C_INCLUDES += $(ROOT)/libs/kittymemoryex/KittyMemoryEx/Deps/Keystone/includes
endif

ifneq ($(wildcard $(KEYSTONE_LIB)),)
    LOCAL_LDLIBS += $(KEYSTONE_LIB)
else
    LOCAL_CPPFLAGS += -DkNO_KEYSTONE
endif

include $(BUILD_EXECUTABLE)
