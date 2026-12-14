# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

SHELL := /bin/bash

ABI ?= arm64-v8a
ABIS := arm64-v8a armeabi-v7a x86 x86_64
BUILD_DIR ?= build
CMAKE ?= cmake
JOBS ?= $(shell n=$$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2); if [ "$$n" -gt 4 ]; then echo 4; else echo $$n; fi)
KEYSTONE_FROM_SOURCE ?= 0
ROOT := $(CURDIR)
NDK ?= $(shell bash "$(ROOT)/scripts/find_ndk.sh" 2>/dev/null)
ITEM ?=
TARGET ?=

CMAKE_FLAGS ?=
COMMON_FLAGS := -DCMAKE_BUILD_TYPE=Release -DANI_JOBS=$(JOBS) -DANI_KEYSTONE_FROM_SOURCE=$(KEYSTONE_FROM_SOURCE) $(CMAKE_FLAGS)

ifneq ($(strip $(NDK)),)
export ANDROID_NDK_HOME := $(NDK)
export ANDROID_NDK_ROOT := $(NDK)
endif

.DEFAULT_GOAL := menu

.PHONY: menu all main examples build allcpu aide clean update check help ndk

menu:
	@bash "$(ROOT)/scripts/menu.sh" "$(ABI)" "$(JOBS)" "$(ITEM)"

all:
	@set -e; \
	test -n "$(NDK)" || { echo "Android NDK not found. Set ANDROID_NDK_HOME or run make NDK=/path/to/ndk."; exit 1; }; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=ON $(COMMON_FLAGS); \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" -j"$(JOBS)"; \
	echo; \
	echo "Built: $(BUILD_DIR)/$(ABI)/android-native-imgui"; \
	echo "Built: $(BUILD_DIR)/$(ABI)/examples/"

main:
	@set -e; \
	test -n "$(NDK)" || { echo "Android NDK not found. Set ANDROID_NDK_HOME or run make NDK=/path/to/ndk."; exit 1; }; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=OFF $(COMMON_FLAGS); \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" --target ani_workspaces -j"$(JOBS)"; \
	echo; \
	echo "Built workspace binaries: $(BUILD_DIR)/$(ABI)/"

examples: all

build:
	@set -e; \
	test -n "$(TARGET)" || { echo "TARGET is required. Use make build TARGET=example_01_hello_menu."; exit 1; }; \
	test -n "$(NDK)" || { echo "Android NDK not found. Set ANDROID_NDK_HOME or run make NDK=/path/to/ndk."; exit 1; }; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=ON $(COMMON_FLAGS); \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" --target "$(TARGET)" -j"$(JOBS)"; \
	echo; \
	echo "Built target: $(TARGET)"

allcpu:
	@set -e; \
	for abi in $(ABIS); do \
		echo; \
		echo "=== $$abi ==="; \
		"$(MAKE)" --no-print-directory ABI=$$abi main; \
	done

aide:
	@bash "$(ROOT)/AIDE/build.sh" "$(ABI)"

ndk:
	@bash "$(ROOT)/scripts/find_ndk.sh"

update:
	@bash "$(ROOT)/scripts/update.sh"

check:
	@bash "$(ROOT)/scripts/check.sh"

clean:
	@rm -rf "$(BUILD_DIR)" dist AIDE/libs AIDE/obj workspace/libs workspace/obj
	@echo "Cleaned $(BUILD_DIR)"

help:
	@echo "make            Interactive build menu (0 = all, 1..N = one item)"
	@echo "make all        Build both workspaces and all examples for $(ABI)"
	@echo "make main       Build both workspace binaries for $(ABI)"
	@echo "make allcpu     Build both workspace binaries for every ABI"
	@echo "make examples   Alias for make all"
	@echo "make ITEM=n     Build menu item n without prompting (0 = all)"
	@echo "make build TARGET=name   Build one CMake target"
	@echo "make ABI=x86_64 Build a single ABI"
	@echo "make aide       Build with ndk-build under build/aide/$(ABI)"
	@echo "make ndk        Print the detected NDK path"
	@echo "make KEYSTONE_FROM_SOURCE=1  Compile Keystone instead of using the bundled archive"
	@echo "make update     Update vendored libraries"
	@echo "make check      Report environment and library status"
	@echo "make clean      Remove build outputs"
