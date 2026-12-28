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

static unsigned int s_value = 0x11223344;
static char s_address[32] = "";
static char s_hex[64] = "78563412";
static std::string s_result = "idle";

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
        MemoryPatch patch = KittyMemoryEx::hexPatch(address, s_hex);
        bool ok = patch.isValid() && patch.Modify();
        s_result = ok ? "hex patch applied" : "hex patch failed";
        notify(s_result.c_str(), ok ? NotifyType::Success : NotifyType::Error);
    }

    ImGui::Separator();
    if (ImGui::Button("Write bytes 0xAABBCCDD")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        unsigned int bytes = 0xAABBCCDD;
        MemoryPatch patch = KittyMemoryEx::bytesPatch(address, &bytes, sizeof(bytes));
        bool ok = patch.isValid() && patch.Modify();
        s_result = ok ? "bytes patch applied" : "bytes patch failed";
        notify(s_result.c_str(), ok ? NotifyType::Success : NotifyType::Error);
    }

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
