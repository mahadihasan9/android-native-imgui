# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

SHELL := /bin/bash

ABI_WAS_SET := $(if $(filter command line environment,$(origin ABI)),1,0)
ABI ?= arm64-v8a
ABIS := arm64-v8a armeabi-v7a x86 x86_64
BUILD_DIR ?= build
CMAKE ?= cmake
JOBS ?= $(shell n=$$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2); if [ "$$n" -gt 4 ]; then echo 4; else echo $$n; fi)
ROOT := $(CURDIR)
NDK ?= $(shell bash "$(ROOT)/scripts/find_ndk.sh" 2>/dev/null)
ITEM ?=
TARGET ?=
DEVICE ?=
BINARY ?=
KIND ?=
NAME ?=
FONT_TARGETS := font-add font-rename font-remove
FONT_ARGS := $(wordlist 2,$(words $(MAKECMDGOALS)),$(MAKECMDGOALS))
FONT_SOURCE := $(word 1,$(FONT_ARGS))
FONT_OLD := $(if $(word 1,$(FONT_ARGS)),$(word 1,$(FONT_ARGS)),$(OLD))
FONT_NEW := $(if $(word 2,$(FONT_ARGS)),$(word 2,$(FONT_ARGS)),$(if $(strip $(NAME)),$(NAME),$(NEW)))
FONT_REMOVE_NAME := $(if $(word 1,$(FONT_ARGS)),$(word 1,$(FONT_ARGS)),$(NAME))

ifneq ($(filter $(FONT_TARGETS),$(MAKECMDGOALS)),)
ifneq ($(strip $(FONT_ARGS)),)
.PHONY: $(FONT_ARGS)
$(FONT_ARGS):
	@:
endif
endif

CMAKE_FLAGS ?=
COMMON_FLAGS := -DCMAKE_BUILD_TYPE=Release $(CMAKE_FLAGS)

ifneq ($(strip $(NDK)),)
export ANDROID_NDK_HOME := $(NDK)
export ANDROID_NDK_ROOT := $(NDK)
endif

.DEFAULT_GOAL := menu

.PHONY: menu all main examples build allcpu aide push run add-file remove-file workspace-only add-lib remove-lib font-add font-rename font-remove clean check help ndk vscode

menu:
	@bash "$(ROOT)/scripts/menu.sh" "$(ABI)" "$(JOBS)" "$(ITEM)" "$(ABI_WAS_SET)"

all:
	@source "$(ROOT)/scripts/colors.sh"; \
	set -e; \
	if [ -z "$(NDK)" ]; then ani_error "Android NDK not found. Set ANDROID_NDK_HOME or run: make NDK=/path/to/ndk"; exit 1; fi; \
	ani_banner "android-native-imgui" "CMake build · $(ABI) · workspaces + examples"; \
	ani_heading "Configure" "ABI=$(ABI) · examples=ON"; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=ON $(COMMON_FLAGS); \
	ani_heading "Build" "jobs=$(JOBS)"; \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" -j"$(JOBS)"; \
	ani_success "Build complete"; \
	printf '  %sWorkspaces%s  %s/%s/\n' "$$C_DIM" "$$C_RESET" "$(BUILD_DIR)" "$(ABI)"; \
	printf '  %sExamples%s    %s/%s/examples/\n' "$$C_DIM" "$$C_RESET" "$(BUILD_DIR)" "$(ABI)"

main:
	@source "$(ROOT)/scripts/colors.sh"; \
	set -e; \
	if [ -z "$(NDK)" ]; then ani_error "Android NDK not found. Set ANDROID_NDK_HOME or run: make NDK=/path/to/ndk"; exit 1; fi; \
	ani_banner "android-native-imgui" "CMake build · $(ABI) · workspace binaries"; \
	ani_heading "Configure" "ABI=$(ABI) · examples=OFF"; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=OFF $(COMMON_FLAGS); \
	ani_heading "Build" "target=ani_workspaces · jobs=$(JOBS)"; \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" --target ani_workspaces -j"$(JOBS)"; \
	ani_success "Workspace binaries built"; \
	printf '  %sOutput%s  %s/%s/\n' "$$C_DIM" "$$C_RESET" "$(BUILD_DIR)" "$(ABI)"

examples: all

build:
	@source "$(ROOT)/scripts/colors.sh"; \
	set -e; \
	if [ -z "$(TARGET)" ]; then ani_error "TARGET is required. Use: make build TARGET=example_01_hello_menu"; exit 1; fi; \
	if [ -z "$(NDK)" ]; then ani_error "Android NDK not found. Set ANDROID_NDK_HOME or run: make NDK=/path/to/ndk"; exit 1; fi; \
	ani_banner "android-native-imgui" "CMake build · $(ABI) · target $(TARGET)"; \
	ani_heading "Configure" "ABI=$(ABI) · examples=ON"; \
	"$(CMAKE)" -S "$(ROOT)" -B "$(BUILD_DIR)/$(ABI)" -DANDROID_ABI="$(ABI)" -DANI_BUILD_EXAMPLES=ON $(COMMON_FLAGS); \
	ani_heading "Build" "target=$(TARGET) · jobs=$(JOBS)"; \
	"$(CMAKE)" --build "$(BUILD_DIR)/$(ABI)" --target "$(TARGET)" -j"$(JOBS)"; \
	ani_success "Target built: $(TARGET)"

allcpu:
	@source "$(ROOT)/scripts/colors.sh"; \
	set -e; \
	ani_banner "android-native-imgui" "CMake build · every ABI"; \
	for abi in $(ABIS); do \
		ani_heading "ABI" "$$abi"; \
		"$(MAKE)" --no-print-directory ABI=$$abi main; \
	done; \
	ani_success "All ABIs built"

aide:
	@bash "$(ROOT)/scripts/aide_menu.sh" "$(ABI)" "$(JOBS)" "$(ITEM)"

push:
	@bash "$(ROOT)/scripts/push_run.sh" push "$(ABI)" "$(BUILD_DIR)" "$(DEVICE)" "$(BINARY)" "$(JOBS)"

run:
	@bash "$(ROOT)/scripts/push_run.sh" run "$(ABI)" "$(BUILD_DIR)" "$(DEVICE)" "$(BINARY)" "$(JOBS)"

add-file:
	@bash "$(ROOT)/scripts/add_file.sh" "$(KIND)" "$(NAME)"

remove-file:
	@bash "$(ROOT)/scripts/remove_file.sh" "$(KIND)" "$(NAME)" "$(FORCE)"

workspace-only:
	@bash "$(ROOT)/scripts/workspace_only.sh" "$(FORCE)"

add-lib:
	@bash "$(ROOT)/scripts/add_file.sh" library "$(NAME)"

remove-lib:
	@bash "$(ROOT)/scripts/remove_file.sh" library "$(NAME)" "$(FORCE)"

font-add:
	@bash "$(ROOT)/scripts/add_font.sh" "$(FONT_SOURCE)" "$(NAME)" "$(FORCE)"

font-rename:
	@bash "$(ROOT)/scripts/rename_font.sh" "$(FONT_OLD)" "$(FONT_NEW)"

font-remove:
	@bash "$(ROOT)/scripts/remove_font.sh" "$(FONT_REMOVE_NAME)"

ndk:
	@source "$(ROOT)/scripts/colors.sh"; \
	ndk="$$(bash "$(ROOT)/scripts/find_ndk.sh" 2>/dev/null || true)"; \
	if [ -n "$$ndk" ]; then ani_success "NDK: $$ndk"; else ani_error "Android NDK not found. Set ANDROID_NDK_HOME or run: make NDK=/path/to/ndk"; exit 1; fi

vscode:
	@source "$(ROOT)/scripts/colors.sh"; \
	if { [ -n "$${PREFIX:-}" ] && [[ "$$PREFIX" == *com.termux* ]]; } || [ -f /system/build.prop ] || [ -x /system/bin/app_process ]; then \
		ani_error "VS Code config is generated on desktop PC only"; exit 1; \
	fi; \
	if [ -z "$(NDK)" ]; then ani_error "Android NDK not found. Set ANDROID_NDK_HOME or run: make NDK=/path/to/ndk"; exit 1; fi; \
	out="$$(python3 "$(ROOT)/scripts/vscode_config.py" "$(ROOT)" "$(NDK)" "$(ABI)")" || exit 1; \
	ani_success "VS Code config ready"; \
	printf '  %sFile%s  %s\n' "$$C_DIM" "$$C_RESET" "$$out"

check:
	@bash "$(ROOT)/scripts/check.sh" "$(ABI)"

clean:
	@source "$(ROOT)/scripts/colors.sh"; \
	rm -rf "$(BUILD_DIR)" dist AIDE/libs AIDE/obj AIDE/jni/libs AIDE/jni/obj AIDE/jni/*/libs AIDE/jni/*/obj AIDE/jni/example/*/libs AIDE/jni/example/*/obj workspace/libs workspace/obj; \
	ani_success "Cleaned build outputs ($(BUILD_DIR), dist, AIDE, workspace)"

help:
	@source "$(ROOT)/scripts/colors.sh"; \
	ani_banner "android-native-imgui" "Make targets"; \
	ani_section "Build"; \
	ani_help_item "make" "Interactive build menu (target, then ABI; 0 = all)"; \
	ani_help_item "make all" "Build workspaces and all examples for $(ABI)"; \
	ani_help_item "make main" "Build workspace binaries for $(ABI)"; \
	ani_help_item "make allcpu" "Build workspace binaries for every ABI"; \
	ani_help_item "make examples" "Alias for make all"; \
	ani_help_item "make ITEM=n" "Build menu item n without prompting (0 = all)"; \
	ani_help_item "make build TARGET=name" "Build one CMake target"; \
	ani_help_item "make ABI=x86_64" "Select a single ABI"; \
	ani_help_item "make aide" "Show AIDE build list and build with ndk-build"; \
	ani_help_item "make aide ITEM=n" "Build AIDE menu item n (0 = all, 1 = main)"; \
	ani_section "Files"; \
	ani_help_item "make add-file" "Create a new workspace file, AIDE project or library"; \
	ani_help_item "make add-file KIND=workspace NAME=x" "Create workspace/x.cpp directly"; \
	ani_help_item "make add-file KIND=aide NAME=x" "Create AIDE/jni/x/jni/ project with cpp and mk files"; \
	ani_help_item "make add-file KIND=lib NAME=x" "Create libs/x/ with metadata and ani/ui/x.h (alias: make add-lib NAME=x)"; \
	ani_help_item "make remove-file" "Remove a workspace file, added AIDE project or library created by add-file"; \
	ani_help_item "make remove-file KIND=workspace|aide|lib NAME=x" "Remove that item and refresh CMake/AIDE wiring (FORCE=1 skips yes)"; \
	ani_help_item "make workspace-only" "Delete examples, mode-menu, games and AIDE example/added projects, keeping only workspace (FORCE=1 skips prompt)"; \
	ani_help_item "make font-add path/font.ttf" "Add a font to assets/fonts and FontList.txt (NAME=name, FORCE=1)"; \
	ani_help_item "make font-add path/font.ttf NAME=x" "Choose the get(\"x\") name explicitly"; \
	ani_help_item "make font-rename OLD NEW" "Rename a custom font file and its FontList.txt entry"; \
	ani_help_item "make font-remove NAME" "Remove a custom font from assets/fonts and FontList.txt"; \
	ani_section "Device"; \
	ani_help_item "make push" "Select file (build if needed) and device, push"; \
	ani_help_item "make run" "Select file and device, push, chmod 755 and run"; \
	ani_help_item "make push DEVICE=serial" "Skip the device prompt"; \
	ani_help_item "make run BINARY=name" "Select a target file without prompting"; \
	ani_section "Utility"; \
	ani_help_item "make check" "Validate environment, metadata and wiring"; \
	ani_help_item "make vscode" "Generate .vscode/c_cpp_properties.json for IntelliSense"; \
	ani_help_item "make ndk" "Print the detected NDK path"; \
	ani_help_item "make clean" "Remove build outputs"; \
	printf '\n  %sOptions:%s ABI=$(ABI) · JOBS=$(JOBS) · ITEM=<n> · DEVICE=<serial> · BINARY=<name> · KIND=<workspace|aide|lib> · NAME=<name> · FORCE=1 · NO_COLOR=1 disables colors\n\n' "$$C_DIM" "$$C_RESET"
