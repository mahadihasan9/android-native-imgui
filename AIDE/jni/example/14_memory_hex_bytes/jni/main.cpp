/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

#include <unistd.h>

#include "ani/memory.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/spinner.h"

static unsigned int s_value = 0x11223344;
static char s_address[32] = "";
static char s_hex[64] = "78563412";
static std::string s_result = "idle";
static ani::async::Task<MemoryPatch> s_hex_task;
static ani::async::Task<MemoryPatch> s_bytes_task;

static void finishPatch(ani::async::Task<MemoryPatch> &task,
                        const char *success, const char *failure) {
    if (task.pending()) {
        ani::ui::loading("memory_patch_loading", true, "Patching in background...");
        return;
    }
    if (!task.valid()) {
        return;
    }
    MemoryPatch patch;
    if (task.take(patch) && patch.isValid() && patch.Modify()) {
        s_result = success;
        ani::notify(s_result.c_str(), NotifyType::Success);
    } else {
        s_result = failure;
        ani::notify(s_result.c_str(), NotifyType::Error);
    }
    task.reset();
}

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 120), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(780, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("Memory hex and bytes");

    ImGui::Text("value = 0x%08X", s_value);
    ImGui::TextWrapped("Patch the memory of this process. Hex bytes are written in order, "
                       "so 78563412 stores 0x12345678 on little-endian devices.");

    ImGui::InputText("Address", s_address, sizeof(s_address));
    if (ImGui::Button("Use value address")) {
        std::snprintf(s_address, sizeof(s_address), "%lx",
                      static_cast<unsigned long>(reinterpret_cast<uintptr_t>(&s_value)));
    }

    ImGui::Separator();
    ImGui::InputText("Hex bytes", s_hex, sizeof(s_hex));
    if (ImGui::Button("Apply hex")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        s_hex_task = KittyMemoryEx::hexPatchAsync(address, s_hex);
        s_result = "hex patching...";
    }
    finishPatch(s_hex_task, "hex patch applied", "hex patch failed");

    ImGui::Separator();
    if (ImGui::Button("Write bytes 0xAABBCCDD")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        unsigned int bytes = 0xAABBCCDD;
        s_bytes_task = KittyMemoryEx::bytesPatchAsync(address, &bytes, sizeof(bytes));
        s_result = "bytes patching...";
    }
    finishPatch(s_bytes_task, "bytes patch applied", "bytes patch failed");

    ImGui::Separator();
    ImGui::Text("value = 0x%08X", s_value);
    ImGui::Text("Result: %s", s_result.c_str());
    ImGui::Text("pid: %d", getpid());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
