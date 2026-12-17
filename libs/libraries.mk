# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

LOCAL_SRC_FILES += \
    $(wildcard $(PROJECT_ROOT)/libs/imgui-toggle/*.cpp) \
    $(wildcard $(PROJECT_ROOT)/libs/kittymemoryex/KittyMemoryEx/*.cpp) \
    $(wildcard $(PROJECT_ROOT)/libs/mbedtls/library/*.c) \
    $(PROJECT_ROOT)/libs/simplemath/simplemath.cpp

LOCAL_C_INCLUDES += \
    $(PROJECT_ROOT)/include/ani \
    $(PROJECT_ROOT)/libs/imgui-notify \
    $(PROJECT_ROOT)/libs/imgui-toggle \
    $(PROJECT_ROOT)/libs/keystone/include \
    $(PROJECT_ROOT)/libs/kittymemoryex \
    $(PROJECT_ROOT)/libs/mbedtls/include \
    $(PROJECT_ROOT)/libs/nlohmann \
    $(PROJECT_ROOT)/libs/simplemath/include

LOCAL_LDLIBS += $(PROJECT_ROOT)/libs/keystone/libs-android/$(TARGET_ARCH_ABI)/libkeystone.a
