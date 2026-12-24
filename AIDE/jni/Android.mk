# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

LOCAL_PATH := $(call my-dir)

PROJECT_ROOT := $(abspath $(LOCAL_PATH)/../..)

ifndef ANI_PROJECT_DIR
ANI_PROJECT_DIR := .
endif

ANI_UI_SOURCE ?= main.cpp
ANI_UI_PATH := $(abspath $(LOCAL_PATH)/$(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE))
ANI_PYTHON ?= python3

include $(PROJECT_ROOT)/libs/libraries.mk

ANI_FEATURES := $(shell "$(ANI_PYTHON)" "$(PROJECT_ROOT)/scripts/features.py" "$(PROJECT_ROOT)" "$(ANI_UI_PATH)" "$(PROJECT_ROOT)/src/entry.cpp" 2>/dev/null)
ifeq ($(strip $(ANI_FEATURES)),)
ANI_FEATURES := config font http images log memory terminal video audio $(ANI_LIBRARY_IDS)
endif

include $(CLEAR_VARS)

LOCAL_MODULE := android-native-imgui
LOCAL_MODULE_TAGS := optional

LOCAL_SRC_FILES := \
    $(PROJECT_ROOT)/src/entry.cpp \
    $(ANI_PROJECT_DIR)/$(ANI_UI_SOURCE) \
    $(PROJECT_ROOT)/src/ani/engine.cpp \
    $(PROJECT_ROOT)/src/ani/input.cpp \
    $(PROJECT_ROOT)/src/ani/keyboard.cpp \
    $(PROJECT_ROOT)/src/ani/fonts.cpp \
    $(if $(filter config,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/config.cpp $(PROJECT_ROOT)/src/ani/crypto.cpp) \
    $(if $(filter http,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/net.cpp) \
    $(if $(filter memory,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/memory.cpp) \
    $(if $(filter log,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/log.cpp) \
    $(if $(filter terminal,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/terminal.cpp) \
    $(if $(filter images,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/images.cpp) \
    $(if $(filter video,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/video.cpp) \
    $(if $(filter audio,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/audio.cpp) \
    $(if $(filter font,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/font.cpp) \
    $(if $(filter font,$(ANI_FEATURES)),$(PROJECT_ROOT)/src/ani/shaping.cpp) \
    $(PROJECT_ROOT)/core/imgui/imgui.cpp \
    $(PROJECT_ROOT)/core/imgui/imgui_draw.cpp \
    $(PROJECT_ROOT)/core/imgui/imgui_tables.cpp \
    $(PROJECT_ROOT)/core/imgui/imgui_widgets.cpp \
    $(PROJECT_ROOT)/core/imgui/imgui_demo.cpp \
    $(PROJECT_ROOT)/core/imgui/backends/imgui_impl_opengl3.cpp

LOCAL_SRC_FILES += $(foreach lib,$(filter $(ANI_LIBRARY_IDS),$(ANI_FEATURES)),$(ANI_LIB_$(lib)_SOURCES))

LOCAL_C_INCLUDES := \
    $(PROJECT_ROOT)/include \
    $(PROJECT_ROOT)/src \
    $(PROJECT_ROOT)/core/imgui \
    $(PROJECT_ROOT)/core/imgui/backends \
    $(PROJECT_ROOT)/core/native_surface \
    $(PROJECT_ROOT)/core/stb

LOCAL_C_INCLUDES += $(foreach lib,$(filter $(ANI_LIBRARY_IDS),$(ANI_FEATURES)),$(ANI_LIB_$(lib)_INCLUDES))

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

ifneq ($(filter images,$(ANI_FEATURES)),)
LOCAL_CPPFLAGS += -DANI_FEATURE_IMAGES
endif

ifneq ($(filter video,$(ANI_FEATURES)),)
LOCAL_CPPFLAGS += -DANI_FEATURE_VIDEO
endif

ifneq ($(filter audio,$(ANI_FEATURES)),)
LOCAL_CPPFLAGS += -DANI_FEATURE_AUDIO
endif

ifneq ($(filter font,$(ANI_FEATURES)),)
LOCAL_CPPFLAGS += -DANI_FEATURE_FONT
endif

LOCAL_LDLIBS := -landroid -llog -lEGL -lGLESv3 -ldl -lz -lm
ifneq ($(filter video audio,$(ANI_FEATURES)),)
LOCAL_LDLIBS += -lmediandk -lOpenSLES
endif
LOCAL_LDLIBS += $(foreach lib,$(filter $(ANI_LIBRARY_IDS),$(ANI_FEATURES)),$(ANI_LIB_$(lib)_LDLIBS))
LOCAL_LDFLAGS := -pie -fPIE -Wl,--gc-sections -Wl,--exclude-libs,ALL -s

include $(BUILD_EXECUTABLE)
