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

CMAKE_FLAGS ?=
COMMON_FLAGS := -DCMAKE_BUILD_TYPE=Release -DANI_JOBS=$(JOBS) -DANI_KEYSTONE_FROM_SOURCE=$(KEYSTONE_FROM_SOURCE) $(CMAKE_FLAGS)

.PHONY: all allcpu examples aide clean update check help

all:
	@set -e; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" $(COMMON_FLAGS); \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" -j"$(JOBS)"; \
	echo; \
	echo "Built: $(BUILD_DIR)/$(ABI)/android-native-imgui"

allcpu:
	@set -e; \
	for abi in $(ABIS); do \
		echo; \
		echo "=== $$abi ==="; \
		"$(MAKE)" --no-print-directory ABI=$$abi all; \
	done

examples:
	@set -e; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=ON $(COMMON_FLAGS); \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" -j"$(JOBS)"; \
	echo; \
	echo "Examples: $(BUILD_DIR)/$(ABI)/examples/"

update:
	@bash "$(ROOT)/scripts/update.sh"

aide:
	@bash "$(ROOT)/AIDE/build.sh" "$(ABI)"

check:
	@bash "$(ROOT)/scripts/check.sh"

clean:
	@rm -rf "$(BUILD_DIR)" AIDE/libs AIDE/obj workspace/libs workspace/obj
	@echo "Cleaned $(BUILD_DIR)"

help:
	@echo "make            Build for $(ABI) (default arm64-v8a)"
	@echo "make allcpu     Build for every supported ABI"
	@echo "make ABI=x86_64 Build a single ABI"
	@echo "make examples   Build the example executables under build/$(ABI)/examples"
	@echo "make aide       Build with ndk-build under build/aide/$(ABI)"
	@echo "make KEYSTONE_FROM_SOURCE=1  Compile Keystone instead of using the bundled archive"
	@echo "make update     Update vendored libraries"
	@echo "make check      Report environment and library status"
	@echo "make clean      Remove build outputs"
