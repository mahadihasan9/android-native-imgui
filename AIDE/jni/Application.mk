# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

APP_ABI := arm64-v8a
APP_PLATFORM := android-21
APP_STL := c++_static
APP_MODULES := android-native-imgui
APP_CPPFLAGS := -std=c++20 -fexceptions -frtti
APP_CFLAGS := -O2
APP_LDFLAGS := -pie -static-libstdc++
