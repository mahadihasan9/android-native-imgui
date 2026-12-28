/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdlib>
#include <unistd.h>

#include "ani/memory.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"

static char s_address[32] = "";
static char s_asm[256] = "ret";
static std::string s_result = "idle";

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(90, 130), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(760, 520), ImGuiCond_FirstUseEver);
    ImGui::Begin("Memory patch");

    ImGui::TextWrapped("Enter a runtime address in hex and arm64 assembly. "
                       "The assembled bytes are written to the target address.");
    ImGui::InputText("Address", s_address, sizeof(s_address));
    ImGui::InputTextMultiline("Assembly", s_asm, sizeof(s_asm), ImVec2(-1, ImGui::GetFontSize() * 4.0f));

    if (ImGui::Button("Apply")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        bool ok = KittyMemoryEx::patchWithAsm(address, s_asm);
        s_result = ok ? "patched" : "failed";
        notify(s_result.c_str(), ok ? NotifyType::Success : NotifyType::Error);
    }
    ImGui::SameLine();
    if (ImGui::Button("Assemble only")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        MemoryPatch patch = KittyMemoryEx::asmPatch(address, s_asm);
        s_result = patch.isValid() ? "assembled " + std::to_string(patch.get_PatchSize()) + " bytes"
                                   : "assembly error";
        notify(s_result.c_str(), patch.isValid() ? NotifyType::Info : NotifyType::Error);
    }

    ImGui::Text("Result: %s", s_result.c_str());
    ImGui::Text("pid: %d", getpid());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
