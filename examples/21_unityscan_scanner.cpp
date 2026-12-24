/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "ani/memory.h"
#include "ani/ui.h"

static KittyMemoryMgr s_memory;
static std::unique_ptr<unityscan::Scanner> s_scanner;
static char s_process[128] = "com.example.unitygame";
static std::string s_attach_status = "not attached";

static char s_class_name[128] = "Player";
static char s_class_namespace[128] = "";
static char s_field_offset[32] = "0x10";
static char s_write_value[32] = "100";
static bool s_filter_nonzero = false;
static unityscan::ClassInfo s_class;
static std::vector<uintptr_t> s_objects;
static std::string s_scan_status = "idle";
static std::string s_field_status = "idle";
static std::string s_metadata_status = "idle";
static int32_t s_static_value = 0;
static int32_t s_instance_value = 0;

static std::string hexAddress(uintptr_t address) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%llx",
                  static_cast<unsigned long long>(address));
    return buffer;
}

static std::string hexInt(int32_t value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%08x",
                  static_cast<unsigned int>(static_cast<uint32_t>(value)));
    return buffer;
}

static uintptr_t fieldOffset() {
    char *end = nullptr;
    unsigned long long value = std::strtoull(s_field_offset, &end, 0);
    if (!end || end == s_field_offset) {
        return 0;
    }
    return static_cast<uintptr_t>(value);
}

static int32_t writeValue() {
    return static_cast<int32_t>(std::strtol(s_write_value, nullptr, 0));
}

static pid_t resolveProcess(const char *text) {
    if (!text || !*text) {
        return 0;
    }
    char *end = nullptr;
    long pid = std::strtol(text, &end, 10);
    if (end && end != text && *end == '\0' && pid > 0) {
        return static_cast<pid_t>(pid);
    }
    return KittyMemoryEx::getProcessID(text);
}

static void detachProcess() {
    s_scanner.reset();
    s_class = {};
    s_objects.clear();
    s_static_value = 0;
    s_instance_value = 0;
    s_scan_status = "idle";
    s_field_status = "idle";
    s_metadata_status = "idle";
    s_attach_status = "not attached";
}

static void attachProcess() {
    pid_t pid = resolveProcess(s_process);
    if (pid <= 0) {
        detachProcess();
        s_attach_status = "process not found";
        notify("process not found", 2);
        return;
    }
    if (!s_memory.initialize(pid, EK_MEM_OP_SYSCALL, true)) {
        detachProcess();
        s_attach_status = "memory initialize failed";
        notify("memory initialize failed", 2);
        return;
    }
    s_scanner = std::make_unique<unityscan::Scanner>(s_memory, pid);
    if (!s_scanner->valid()) {
        detachProcess();
        s_attach_status = "scanner not valid";
        notify("scanner not valid", 2);
        return;
    }
    s_class = {};
    s_objects.clear();
    s_static_value = 0;
    s_instance_value = 0;
    s_scan_status = "idle";
    s_field_status = "idle";
    s_metadata_status = "idle";
    s_attach_status = "attached to " + s_memory.processName() + " (" +
                      std::to_string(static_cast<long long>(pid)) + ")";
    notify("attached", 0);
}

static void findClass() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    s_class = s_scanner->findClass(s_class_name, s_class_namespace);
    s_objects.clear();
    s_static_value = 0;
    s_instance_value = 0;
    s_field_status = "idle";
    s_metadata_status = "idle";
    s_scan_status = s_class.klass ? "class found" : "class not found";
    notify(s_scan_status.c_str(), s_class.klass ? 0 : 2);
}

static void inspectMetadata() {
    if (!s_scanner) {
        s_metadata_status = "attach first";
        return;
    }
    if (!s_class_name[0]) {
        s_metadata_status = "enter class name";
        return;
    }
    std::vector<uintptr_t> strings =
        s_scanner->findMetadataStrings(s_class_name);
    if (strings.empty()) {
        s_metadata_status = "no metadata string matches";
        return;
    }
    s_metadata_status = std::to_string(strings.size()) + " string(s)";
    for (size_t i = 0; i < strings.size() && i < 2; ++i) {
        s_metadata_status += " " + hexAddress(strings[i]);
    }
}

static void findFirstObject() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    const uintptr_t offset = fieldOffset();
    uintptr_t object = 0;
    if (s_filter_nonzero) {
        object = s_scanner->findObject(
            s_class_name, s_class_namespace,
            [&](uintptr_t candidate) {
                return s_scanner->read<int32_t>(candidate + offset, 0) != 0;
            });
    } else {
        object = s_scanner->findObject(s_class_name, s_class_namespace);
    }
    s_objects.clear();
    if (object) {
        s_objects.push_back(object);
    }
    s_instance_value = 0;
    s_field_status = "idle";
    s_scan_status = object ? "first object found" : "object not found";
}

static void findObjects() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    if (!s_class.klass) {
        s_scan_status = "find class first";
        return;
    }
    const uintptr_t offset = fieldOffset();
    if (s_filter_nonzero) {
        s_objects = s_scanner->findObjects(
            s_class.klass, [&](uintptr_t object) {
                return s_scanner->read<int32_t>(object + offset, 0) != 0;
            });
    } else {
        s_objects = s_scanner->findObjects(s_class.klass);
    }
    s_instance_value = 0;
    s_scan_status = std::to_string(s_objects.size()) + " object(s) found";
}

static void readStaticField() {
    if (!s_scanner || !s_class.staticFields) {
        s_field_status = "no static fields";
        return;
    }
    int32_t value = 0;
    bool ok = s_scanner->readValue<int32_t>(
        s_class.staticFields + fieldOffset(), value);
    if (ok) {
        s_static_value = value;
    }
    s_field_status = ok ? "static field read" : "static field read failed";
}

static void writeStaticField() {
    if (!s_scanner || !s_class.staticFields) {
        s_field_status = "no static fields";
        return;
    }
    int32_t value = writeValue();
    bool ok = s_scanner->write<int32_t>(
        s_class.staticFields + fieldOffset(), value);
    if (ok) {
        s_static_value = value;
    }
    s_field_status = ok ? "static field written" : "static field write failed";
}

static void readInstanceField() {
    if (!s_scanner || s_objects.empty()) {
        s_field_status = "no objects";
        return;
    }
    int32_t value = 0;
    bool ok = s_scanner->readValue<int32_t>(
        s_objects.front() + fieldOffset(), value);
    if (ok) {
        s_instance_value = value;
    }
    s_field_status = ok ? "instance field read" : "instance field read failed";
}

static void writeInstanceField() {
    if (!s_scanner || s_objects.empty()) {
        s_field_status = "no objects";
        return;
    }
    int32_t value = writeValue();
    bool ok = s_scanner->write<int32_t>(
        s_objects.front() + fieldOffset(), value);
    if (ok) {
        s_instance_value = value;
    }
    s_field_status = ok ? "instance field written" : "instance field write failed";
}

void ui_main() {
    ImGui::SetNextWindowPos(ImVec2(30, 100), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(760, 720), ImGuiCond_FirstUseEver);
    ImGui::Begin("Unity IL2CPP scanner");

    ImGui::TextWrapped("External unityscan demo for rooted devices. Attach to a "
                       "running Unity IL2CPP game, resolve a class, then scan "
                       "live objects and read or write int32 fields.");
    ImGui::TextDisabled("1. Enter process name or PID, then press Attach.");
    ImGui::TextDisabled("2. Enter class and namespace, then press Find class.");
    ImGui::TextDisabled("3. Use field offset from dump.cs; scan on buttons only.");
    if (ImGui::CollapsingHeader("unityscan API used by this demo")) {
        ImGui::TextDisabled("memory.initialize(pid, EK_MEM_OP_SYSCALL, true)");
        ImGui::TextDisabled("scanner = Scanner(memory, pid); scanner.valid()");
        ImGui::TextDisabled("classInfo = scanner.findClass(name, nameSpace)");
        ImGui::TextDisabled("metadata = scanner.findMetadataStrings(name)");
        ImGui::TextDisabled("objects = scanner.findObjects(klass, validate)");
        ImGui::TextDisabled("first = scanner.findObject(name, nameSpace, validate)");
        ImGui::TextDisabled("ok = scanner.readValue<int32_t>(address, value)");
        ImGui::TextDisabled("ok = scanner.write<int32_t>(address, value)");
        ImGui::TextDisabled("static address = classInfo.staticFields + offset");
        ImGui::TextDisabled("instance address = object + offset");
        ImGui::TextDisabled("scanner.refresh() after scene or memory map changes");
    }

    ImGui::Separator();
    ImGui::InputText("Process", s_process, sizeof(s_process));
    if (ImGui::Button("Attach")) {
        attachProcess();
    }
    ImGui::SameLine();
    if (ImGui::Button("Detach")) {
        detachProcess();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh maps")) {
        if (s_scanner) {
            s_scanner->refresh();
            s_attach_status = "maps refreshed";
        }
    }
    ImGui::Text("Attach: %s", s_attach_status.c_str());
    if (s_scanner) {
        ImGui::TextDisabled("scanner pid: %d  valid: %s",
                            static_cast<int>(s_scanner->pid()),
                            s_scanner->valid() ? "yes" : "no");
    }

    ImGui::Separator();
    ImGui::InputText("Class", s_class_name, sizeof(s_class_name));
    ImGui::InputText("Namespace", s_class_namespace, sizeof(s_class_namespace));
    ImGui::InputText("Field offset", s_field_offset, sizeof(s_field_offset));
    ImGui::InputText("Write int32", s_write_value, sizeof(s_write_value));
    ImGui::Checkbox("Filter objects with field != 0", &s_filter_nonzero);
    if (s_filter_nonzero) {
        ImGui::TextDisabled(
            "validate(object): read<int32_t>(object + offset, 0) != 0");
    }

    if (ImGui::Button("Find class")) {
        findClass();
    }
    ImGui::SameLine();
    if (ImGui::Button("Find first object")) {
        findFirstObject();
    }
    ImGui::SameLine();
    if (ImGui::Button("Find objects")) {
        findObjects();
    }
    ImGui::SameLine();
    if (ImGui::Button("Inspect metadata")) {
        inspectMetadata();
    }
    ImGui::Text("Scan: %s", s_scan_status.c_str());
    ImGui::TextDisabled(
        "API: findClass() / findObject() / findObjects(klass, validate)");
    ImGui::Text("Metadata: %s", s_metadata_status.c_str());

    if (s_class.klass) {
        const std::string fullName =
            s_class.nameSpace.empty() ? s_class.name
                                      : s_class.nameSpace + "." + s_class.name;
        ImGui::Text("Class: %s", fullName.c_str());
        ImGui::Text("klass: %s  image: %s", hexAddress(s_class.klass).c_str(),
                    hexAddress(s_class.image).c_str());
        ImGui::Text("parent: %s %s", hexAddress(s_class.parent).c_str(),
                    s_class.parentName.empty() ? "" : s_class.parentName.c_str());
        ImGui::Text("staticFields: %s  instanceSize: %u",
                    hexAddress(s_class.staticFields).c_str(),
                    static_cast<unsigned int>(s_class.instanceSize));

        ImGui::Separator();
        ImGui::Text("Static field (%s)", hexAddress(s_class.staticFields + fieldOffset()).c_str());
        if (ImGui::Button("Read static int32")) {
            readStaticField();
        }
        ImGui::SameLine();
        if (ImGui::Button("Write static int32")) {
            writeStaticField();
        }
        ImGui::SameLine();
        ImGui::Text("= %d (%s)", static_cast<int>(s_static_value),
                    hexInt(s_static_value).c_str());
    }

    if (!s_objects.empty()) {
        ImGui::Separator();
        ImGui::Text("Objects: %zu (first address %s)", s_objects.size(),
                    hexAddress(s_objects.front()).c_str());
        if (ImGui::Button("Read first int32")) {
            readInstanceField();
        }
        ImGui::SameLine();
        if (ImGui::Button("Write first int32")) {
            writeInstanceField();
        }
        ImGui::SameLine();
        ImGui::Text("= %d (%s)", static_cast<int>(s_instance_value),
                    hexInt(s_instance_value).c_str());
        const size_t shown = s_objects.size() < 6 ? s_objects.size() : 6;
        for (size_t i = 0; i < shown; ++i) {
            ImGui::TextDisabled("object[%zu] = %s", i,
                                hexAddress(s_objects[i]).c_str());
        }
        if (s_objects.size() > shown) {
            ImGui::TextDisabled("... and %zu more", s_objects.size() - shown);
        }
    }
    ImGui::Text("Field: %s", s_field_status.c_str());

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
