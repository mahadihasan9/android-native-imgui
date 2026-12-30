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
#include "ani/ui/spinner.h"

static char s_address[32] = "";
static char s_asm[256] = "ret";
static std::string s_result = "idle";
static ani::async::Task<bool> s_task;
static ani::async::Task<MemoryPatch> s_assemble_task;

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
        s_task = KittyMemoryEx::patchWithAsmAsync(address, s_asm);
        s_result = "patching...";
    }
    ImGui::SameLine();
    if (ImGui::Button("Assemble only")) {
        uintptr_t address = static_cast<uintptr_t>(std::strtoull(s_address, nullptr, 16));
        s_assemble_task = KittyMemoryEx::asmPatchAsync(address, s_asm);
        s_result = "assembling...";
    }

    if (s_task.pending()) {
        ani::ui::loading("patch_loading", true, "Patching in background...");
    } else if (s_task.valid()) {
        bool ok = false;
        s_task.take(ok);
        s_result = ok ? "patched (async)" : "failed (async)";
        ani::notify(s_result.c_str(), ok ? NotifyType::Success : NotifyType::Error);
        s_task.reset();
    }
    if (s_assemble_task.pending()) {
        ani::ui::loading("assemble_loading", true, "Assembling in background...");
    } else if (s_assemble_task.valid()) {
        MemoryPatch patch;
        if (s_assemble_task.take(patch)) {
            s_result = patch.isValid()
                           ? "assembled " + std::to_string(patch.get_PatchSize()) + " bytes"
                           : "assembly error";
            ani::notify(s_result.c_str(), patch.isValid() ? NotifyType::Info : NotifyType::Error);
        } else {
            s_result = "assembly failed";
        }
        s_assemble_task.reset();
    }
    ImGui::Text("Result: %s", s_result.c_str());
    ImGui::Text("pid: %d", getpid());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }

    ImGui::End();
}
