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
#include "ani/ui/notify.h"
#include "ani/ui/spinner.h"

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
static ani::async::Task<unityscan::ClassInfo> s_async_class;
static ani::async::Task<std::vector<uintptr_t>> s_async_objects;
static ani::async::Task<std::vector<uintptr_t>> s_async_metadata;
static ani::async::Task<uintptr_t> s_async_object;
static ani::async::Task<uintptr_t> s_async_method;
static ani::async::Task<unityscan::ClassInfo> s_async_int32_class;
static size_t s_async_array_length = 0;
static std::string s_scan_status = "idle";
static std::string s_field_status = "idle";
static std::string s_metadata_status = "idle";
static int32_t s_static_value = 0;
static int32_t s_instance_value = 0;

static char s_method_name[128] = "get_version";
static char s_method_argc[16] = "0";
static char s_param_types[128] = "";
static char s_float_arg[32] = "-2.5";
static bool s_instance_call = false;
static uintptr_t s_method = 0;
static uintptr_t s_boxed_result = 0;
static std::string s_method_status = "idle";
static std::string s_method_result = "-";
static char s_named_field[128] = "Epsilon";
static std::string s_named_field_status = "idle";
static std::string s_named_field_result = "-";
static char s_managed_text[128] = "Hello";
static char s_managed_address[32] = "0x0";
static char s_array_length[16] = "8";
static std::string s_managed_status = "idle";
static std::string s_managed_result = "-";
static char s_icall_name[192] = "UnityEngine.Screen::get_width()";
static std::string s_icall_status = "idle";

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

static std::string formatFloat(float value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.6g", static_cast<double>(value));
    return buffer;
}

static bool parseLong(const char *text, long &value) {
    if (!text || !*text) return false;
    char *end = nullptr;
    long parsed = std::strtol(text, &end, 0);
    if (!end || end == text || *end != '\0') return false;
    value = parsed;
    return true;
}

static bool parseFloat(const char *text, float &value) {
    if (!text || !*text) return false;
    char *end = nullptr;
    float parsed = std::strtof(text, &end);
    if (!end || end == text || *end != '\0') return false;
    value = parsed;
    return true;
}

static uintptr_t managedAddress() {
    if (!s_managed_address[0]) return 0;
    char *end = nullptr;
    unsigned long long value = std::strtoull(s_managed_address, &end, 0);
    if (!end || end == s_managed_address || *end != '\0') return 0;
    return static_cast<uintptr_t>(value);
}

static void setManagedAddress(uintptr_t address) {
    std::snprintf(s_managed_address, sizeof(s_managed_address), "0x%llx",
                  static_cast<unsigned long long>(address));
}

static std::vector<std::string> parseParamTypes() {
    std::vector<std::string> types;
    const char *p = s_param_types;
    while (p && *p) {
        while (*p == ' ' || *p == ',') ++p;
        const char *start = p;
        while (*p && *p != ',') ++p;
        const char *end = p;
        while (end > start && end[-1] == ' ') --end;
        if (end > start) types.emplace_back(start, end);
    }
    return types;
}

static void resetClassState() {
    s_objects.clear();
    s_static_value = 0;
    s_instance_value = 0;
    s_field_status = "idle";
    s_metadata_status = "idle";
    s_method = 0;
    s_boxed_result = 0;
    s_method_status = "idle";
    s_method_result = "-";
    s_named_field_status = "idle";
    s_named_field_result = "-";
}

static void resetManagedState() {
    std::snprintf(s_managed_address, sizeof(s_managed_address), "0x0");
    s_managed_status = "idle";
    s_managed_result = "-";
    s_icall_status = "idle";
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
    if (s_async_objects.pending()) {
        s_scan_status = "async scan running";
        return;
    }
    s_scanner.reset();
    s_class = {};
    resetClassState();
    resetManagedState();
    s_scan_status = "idle";
    s_attach_status = "not attached";
}

static void attachProcess() {
    if (s_async_objects.pending()) {
        s_scan_status = "async scan running";
        return;
    }
    pid_t pid = resolveProcess(s_process);
    if (pid <= 0) {
        detachProcess();
        s_attach_status = "process not found";
        ani::notify("process not found", NotifyType::Error);
        return;
    }
    if (!s_memory.initialize(pid, EK_MEM_OP_SYSCALL, true)) {
        detachProcess();
        s_attach_status = "memory initialize failed";
        ani::notify("memory initialize failed", NotifyType::Error);
        return;
    }
    s_scanner = std::make_unique<unityscan::Scanner>(s_memory, pid);
    if (!s_scanner->valid()) {
        detachProcess();
        s_attach_status = "scanner not valid";
        ani::notify("scanner not valid", NotifyType::Error);
        return;
    }
    s_class = {};
    resetClassState();
    resetManagedState();
    s_scan_status = "idle";
    s_attach_status = "attached to " + s_memory.processName() + " (" +
                      std::to_string(static_cast<long long>(pid)) + ")";
    ani::notify("attached", NotifyType::Success);
}

static void findClass() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    s_async_class = ani::unity::findClassAsync(*s_scanner, s_class_name, s_class_namespace);
    s_scan_status = "finding class in background...";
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
    s_async_metadata = ani::unity::findMetadataStringsAsync(*s_scanner, s_class_name);
    s_metadata_status = "inspecting metadata in background...";
}

static void findFirstObject() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    const uintptr_t offset = fieldOffset();
    unityscan::Scanner *scanner = s_scanner.get();
    if (s_filter_nonzero) {
        s_async_object = ani::unity::findObjectAsync(
            *scanner, s_class_name, s_class_namespace,
            [scanner, offset](uintptr_t candidate) {
                return scanner->read<int32_t>(candidate + offset, 0) != 0;
            });
    } else {
        s_async_object =
            ani::unity::findObjectAsync(*scanner, s_class_name, s_class_namespace);
    }
    s_scan_status = "finding first object in background...";
}

static void findObjects() {
    if (!s_scanner) {
        s_scan_status = "attach first";
        return;
    }
    if (s_async_objects.pending()) {
        s_scan_status = "async scan running";
        return;
    }
    if (!s_class.klass) {
        s_scan_status = "find class first";
        return;
    }
    const uintptr_t offset = fieldOffset();
    unityscan::Scanner *scanner = s_scanner.get();
    if (s_filter_nonzero) {
        s_async_objects = ani::unity::findObjectsAsync(
            *scanner, s_class.klass,
            [scanner, offset](uintptr_t object) {
                return scanner->read<int32_t>(object + offset, 0) != 0;
            });
    } else {
        s_async_objects = ani::unity::findObjectsAsync(*scanner, s_class.klass);
    }
    s_scan_status = "scanning in background...";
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

static bool resolveMethodTarget(uintptr_t &target) {
    if (!s_scanner) {
        s_method_status = "attach first";
        return false;
    }
    if (!s_class.klass) {
        s_method_status = "find class first";
        return false;
    }
    if (!s_method) {
        s_method_status = "find method first";
        return false;
    }
    if (s_instance_call) {
        if (s_objects.empty()) {
            s_method_status = "no first object; scan first";
            return false;
        }
        target = s_objects.front();
    } else {
        target = 0;
    }
    return true;
}

static void findMethodAction() {
    if (!s_scanner || !s_class.klass) {
        s_method_status = "find class first";
        return;
    }
    std::vector<std::string> types = parseParamTypes();
    if (!types.empty()) {
        s_async_method =
            ani::unity::findMethodAsync(*s_scanner, s_class.klass, s_method_name, types);
        s_method_status = "finding method in background...";
    } else {
        long argc = 0;
        if (!parseLong(s_method_argc, argc)) {
            s_method_status = "invalid argc";
            return;
        }
        s_async_method = ani::unity::findMethodAsync(
            *s_scanner, s_class.klass, s_method_name, static_cast<int>(argc));
        s_method_status = "finding method in background...";
    }
    s_boxed_result = 0;
    s_method_result = "-";
}

static void invokeStringAction() {
    uintptr_t target = 0;
    if (!resolveMethodTarget(target)) return;
    std::string value;
    bool ok = s_scanner->invoke<std::string>(s_method, target, value);
    s_method_status = ok ? "invoke<std::string> ok"
                         : "invoke<std::string> failed/exception";
    s_method_result = ok ? ("\"" + value + "\"") : "-";
}

static void invokeIntAction() {
    uintptr_t target = 0;
    if (!resolveMethodTarget(target)) return;
    int32_t value = 0;
    bool ok = s_scanner->invoke<int32_t>(s_method, target, value);
    s_method_status = ok ? "invoke<int32_t> ok"
                         : "invoke<int32_t> failed/exception";
    s_method_result = ok ? std::to_string(static_cast<long long>(value)) : "-";
}

static void invokeVoidAction() {
    uintptr_t target = 0;
    if (!resolveMethodTarget(target)) return;
    bool ok = s_scanner->invokeVoid(s_method, target);
    s_method_status = ok ? "invokeVoid ok" : "invokeVoid failed/exception";
    s_method_result = "-";
}

static void invokeRawAction() {
    uintptr_t target = 0;
    if (!resolveMethodTarget(target)) return;
    uintptr_t raw = 0;
    bool ok = s_scanner->invoke(s_method, target, raw);
    s_boxed_result = ok ? raw : 0;
    s_method_status = ok ? "raw invoke ok" : "raw invoke failed/exception";
    s_method_result = ok ? hexAddress(raw) : "-";
}

static void unboxFloatAction() {
    if (!s_scanner) {
        s_method_status = "attach first";
        return;
    }
    if (!s_boxed_result) {
        s_method_status = "invoke raw first";
        return;
    }
    float value = 0.0f;
    bool ok = s_scanner->unbox<float>(s_boxed_result, value);
    s_method_status = ok ? "unbox<float> ok" : "unbox<float> failed";
    s_method_result = ok ? formatFloat(value) : "-";
}

static void invokeFloatArgAction() {
    uintptr_t target = 0;
    if (!resolveMethodTarget(target)) return;
    float argument = 0.0f;
    if (!parseFloat(s_float_arg, argument)) {
        s_method_status = "invalid float arg";
        return;
    }
    uintptr_t arg = s_scanner->makeValueArg<float>(argument);
    if (!arg) {
        s_method_status = "makeValueArg failed";
        return;
    }
    float value = 0.0f;
    bool ok = s_scanner->invoke<float>(s_method, target, {arg}, value);
    s_scanner->freeRemote(arg);
    s_method_status = ok ? "invoke<float> with float arg ok"
                         : "invoke<float> with arg failed/exception";
    s_method_result = ok ? formatFloat(value) : "-";
}

static void readNamedFieldFloatAction() {
    if (!s_scanner || !s_class.klass) {
        s_named_field_status = "find class first";
        return;
    }
    float value = 0.0f;
    bool ok = s_scanner->getStaticField<float>(
        s_class.klass, s_named_field, value);
    s_named_field_status = ok ? "getStaticField<float> ok"
                              : "getStaticField<float> failed";
    s_named_field_result = ok ? formatFloat(value) : "-";
}

static void readNamedFieldStringAction() {
    if (!s_scanner || !s_class.klass) {
        s_named_field_status = "find class first";
        return;
    }
    std::string value;
    bool ok = s_scanner->getStaticField<std::string>(
        s_class.klass, s_named_field, value);
    s_named_field_status = ok ? "getStaticField<std::string> ok"
                              : "getStaticField<std::string> failed";
    s_named_field_result = ok ? ("\"" + value + "\"") : "-";
}

static std::string intArrayPreview(const std::vector<int32_t> &values) {
    if (values.empty()) return "(empty or invalid)";
    std::string out;
    const size_t shown = values.size() < 12 ? values.size() : 12;
    for (size_t i = 0; i < shown; ++i) {
        if (i) out += " ";
        out += std::to_string(static_cast<long long>(values[i]));
    }
    if (values.size() > shown) out += " ...";
    return out;
}

static void newStringAction() {
    if (!s_scanner) {
        s_managed_status = "attach first";
        return;
    }
    uintptr_t text = s_scanner->newString(s_managed_text);
    if (!text) {
        s_managed_status = "newString failed";
        s_managed_result = "-";
        return;
    }
    setManagedAddress(text);
    std::string readBack = s_scanner->readString(text);
    s_managed_status = "newString ok; readString ok";
    s_managed_result = "\"" + readBack + "\"";
}

static void readStringAction() {
    if (!s_scanner) {
        s_managed_status = "attach first";
        return;
    }
    uintptr_t address = managedAddress();
    if (!address) {
        s_managed_status = "enter a managed string address";
        s_managed_result = "-";
        return;
    }
    std::string value = s_scanner->readString(address);
    s_managed_status = value.empty() ? "readString: empty or invalid"
                                     : "readString ok";
    s_managed_result = "\"" + value + "\"";
}

static void newArrayAction() {
    if (!s_scanner) {
        s_managed_status = "attach first";
        return;
    }
    long length = 0;
    if (!parseLong(s_array_length, length) || length <= 0 || length > 100000) {
        s_managed_status = "array length must be 1..100000";
        s_managed_result = "-";
        return;
    }
    s_async_int32_class = ani::unity::findClassAsync(*s_scanner, "Int32", "System");
    s_async_array_length = static_cast<size_t>(length);
    s_managed_status = "finding System.Int32 in background...";
}

static void readIntArrayAction() {
    if (!s_scanner) {
        s_managed_status = "attach first";
        return;
    }
    uintptr_t address = managedAddress();
    if (!address) {
        s_managed_status = "enter a managed array address";
        s_managed_result = "-";
        return;
    }
    std::vector<int32_t> values = s_scanner->readArray<int32_t>(address);
    s_managed_status = values.empty() ? "readArray<int32_t>: empty or invalid"
                                      : "readArray<int32_t> ok";
    s_managed_result = intArrayPreview(values);
}

static void resolveIcallAction() {
    if (!s_scanner) {
        s_icall_status = "attach first";
        return;
    }
    uintptr_t address = s_scanner->resolveIcall(s_icall_name);
    if (!address) {
        s_icall_status = "not resolved";
        return;
    }
    s_icall_status = "resolved " + hexAddress(address) +
                     (s_scanner->readableAddr(address) ? " (readable)"
                                                       : " (not readable)");
}

static void pumpUnityAsyncTasks() {
    if (s_async_class.pending()) {
        ani::ui::loading("unity_class", true, "Finding class in background...");
    } else if (s_async_class.valid()) {
        unityscan::ClassInfo result;
        if (s_async_class.take(result)) {
            s_class = result;
            resetClassState();
            s_scan_status = s_class.klass ? "class found" : "class not found";
            ani::notify(s_scan_status.c_str(), s_class.klass ? NotifyType::Success : NotifyType::Error);
        }
        s_async_class.reset();
    }

    if (s_async_metadata.pending()) {
        ani::ui::loading("unity_metadata", true, "Inspecting metadata...");
    } else if (s_async_metadata.valid()) {
        std::vector<uintptr_t> strings;
        if (s_async_metadata.take(strings) && !strings.empty()) {
            s_metadata_status = std::to_string(strings.size()) + " string(s)";
            for (size_t i = 0; i < strings.size() && i < 2; ++i) {
                s_metadata_status += " " + hexAddress(strings[i]);
            }
        } else {
            s_metadata_status = "no metadata string matches";
        }
        s_async_metadata.reset();
    }

    if (s_async_object.pending()) {
        ani::ui::loading("unity_object", true, "Finding object...");
    } else if (s_async_object.valid()) {
        uintptr_t object = 0;
        s_async_object.take(object);
        s_objects.clear();
        if (object) {
            s_objects.push_back(object);
        }
        s_instance_value = 0;
        s_field_status = "idle";
        s_scan_status = object ? "first object found" : "object not found";
        s_async_object.reset();
    }

    if (s_async_method.pending()) {
        ani::ui::loading("unity_method", true, "Finding method...");
    } else if (s_async_method.valid()) {
        uintptr_t method = 0;
        s_async_method.take(method);
        s_method = method;
        s_method_status = s_method ? "method found" : "method not found";
        s_boxed_result = 0;
        s_method_result = "-";
        s_async_method.reset();
    }

    if (s_async_int32_class.pending()) {
        ani::ui::loading("unity_int32", true, "Finding System.Int32...");
    } else if (s_async_int32_class.valid()) {
        unityscan::ClassInfo int32Class;
        if (s_async_int32_class.take(int32Class) && int32Class.klass) {
            uintptr_t array = s_scanner->newArray(int32Class.klass, s_async_array_length);
            if (!array) {
                s_managed_status = "newArray failed";
                s_managed_result = "-";
            } else {
                setManagedAddress(array);
                std::vector<int32_t> values = s_scanner->readArray<int32_t>(array);
                s_managed_status = "newArray(int32) ok; readArray " +
                                   std::to_string(values.size()) + " element(s)";
                s_managed_result = intArrayPreview(values);
            }
        } else {
            s_managed_status = "System.Int32 not found";
            s_managed_result = "-";
        }
        s_async_array_length = 0;
        s_async_int32_class.reset();
    }
}

void ui_main() {
    pumpUnityAsyncTasks();
    ImGui::SetNextWindowPos(ImVec2(30, 100), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(760, 760), ImGuiCond_FirstUseEver);
    ImGui::Begin("Unity IL2CPP scanner");

    ImGui::TextWrapped("External unityscan demo for rooted devices. Attach to a "
                       "running Unity IL2CPP game, resolve a class, scan live "
                       "objects, read or write int32 fields, invoke methods and "
                       "read managed values through remote libil2cpp calls.");
    ImGui::TextDisabled("1. Enter process name or PID, then press Attach.");
    ImGui::TextDisabled("2. Enter class and namespace, then press Find class.");
    ImGui::TextDisabled("3. Scan on buttons only; remote calls briefly pause the target.");
    ImGui::TextDisabled("4. Use method args only for matching no-arg/float-arg methods.");
    if (ImGui::CollapsingHeader("unityscan API used by this demo")) {
        ImGui::TextDisabled("memory.initialize(pid, EK_MEM_OP_SYSCALL, true)");
        ImGui::TextDisabled("scanner = Scanner(memory, pid); scanner.valid()");
        ImGui::TextDisabled("classInfo = scanner.findClass(name, nameSpace)");
        ImGui::TextDisabled("metadata = scanner.findMetadataStrings(name)");
        ImGui::TextDisabled("objects = scanner.findObjects(klass, validate)");
        ImGui::TextDisabled("first = scanner.findObject(name, nameSpace, validate)");
        ImGui::TextDisabled("ok = scanner.readValue<int32_t>(address, value)");
        ImGui::TextDisabled("ok = scanner.write<int32_t>(address, value)");
        ImGui::TextDisabled("method = scanner.findMethod(klass, name, argc | paramTypes)");
        ImGui::TextDisabled("arg = scanner.makeValueArg<float>(value); freeRemote(arg)");
        ImGui::TextDisabled("ok = scanner.invoke<T>(method, obj, args, result)");
        ImGui::TextDisabled("ok = scanner.invoke(method, obj, rawBoxed)");
        ImGui::TextDisabled("ok = scanner.invokeVoid(method, obj)");
        ImGui::TextDisabled("ok = scanner.unbox<float>(boxedObject, result)");
        ImGui::TextDisabled("field = scanner.getStaticField<T>(klass, fieldName, result)");
        ImGui::TextDisabled("str = scanner.newString(text); scanner.readString(str)");
        ImGui::TextDisabled("arr = scanner.newArray(elementKlass, length)");
        ImGui::TextDisabled("values = scanner.readArray<int32_t>(array)");
        ImGui::TextDisabled("alive = scanner.isAliveObject(obj) // m_CachedPtr != 0");
        ImGui::TextDisabled("items = scanner.readList<uintptr_t>(list); size = scanner.readListSize(list)");
        ImGui::TextDisabled("ok = scanner.isValidList(list) // readable, size <= 512");
        ImGui::TextDisabled("address = scanner.resolveIcall(name)");
        ImGui::TextDisabled("static address = classInfo.staticFields + offset");
        ImGui::TextDisabled("instance address = object + offset");
        ImGui::TextDisabled("scanner.refresh() clears maps, symbols, icalls and thread state");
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
    if (s_async_objects.pending()) {
        ani::ui::loading("unity_scan", true, "Scanning objects in background...");
    } else if (s_async_objects.valid()) {
        std::vector<uintptr_t> result;
        if (s_async_objects.take(result)) {
            s_objects = std::move(result);
            s_instance_value = 0;
            s_scan_status = std::to_string(s_objects.size()) + " object(s) found (async)";
        } else {
            s_scan_status = "async scan failed";
        }
        s_async_objects.reset();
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

        if (ImGui::CollapsingHeader("Method invocation")) {
            ImGui::InputText("Method", s_method_name, sizeof(s_method_name));
            ImGui::InputText("Argc", s_method_argc, sizeof(s_method_argc));
            ImGui::InputText("Param types", s_param_types, sizeof(s_param_types));
            ImGui::TextDisabled(
                "Param types are comma-separated full/short names and override Argc; -1 matches any argc.");
            ImGui::Checkbox("Invoke on first object (instance)", &s_instance_call);
            if (ImGui::Button("Find method")) findMethodAction();
            ImGui::SameLine();
            if (ImGui::Button("Invoke string")) invokeStringAction();
            ImGui::SameLine();
            if (ImGui::Button("Invoke int32")) invokeIntAction();
            ImGui::SameLine();
            if (ImGui::Button("Invoke void")) invokeVoidAction();
            if (ImGui::Button("Invoke raw")) invokeRawAction();
            ImGui::SameLine();
            if (ImGui::Button("Unbox float")) unboxFloatAction();
            ImGui::TextDisabled(
                "Raw invoke returns a boxed value object; Unbox float reads it with unbox<float>.");
            ImGui::InputText("Float arg", s_float_arg, sizeof(s_float_arg));
            ImGui::SameLine();
            if (ImGui::Button("Invoke float -> float")) invokeFloatArgAction();
            ImGui::Text("Method: %s",
                        s_method ? hexAddress(s_method).c_str() : "0x0");
            ImGui::TextWrapped("Status: %s", s_method_status.c_str());
            ImGui::TextWrapped("Result: %s", s_method_result.c_str());
        }

        if (ImGui::CollapsingHeader("Static field by name")) {
            ImGui::InputText("Field name", s_named_field, sizeof(s_named_field));
            if (ImGui::Button("Read static float")) readNamedFieldFloatAction();
            ImGui::SameLine();
            if (ImGui::Button("Read static string")) readNamedFieldStringAction();
            ImGui::TextDisabled(
                "Uses getStaticField<float> / getStaticField<std::string>.");
            ImGui::TextWrapped("Status: %s", s_named_field_status.c_str());
            ImGui::TextWrapped("Result: %s", s_named_field_result.c_str());
        }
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

    if (s_scanner) {
        ImGui::Separator();
        if (ImGui::CollapsingHeader("Managed strings and arrays")) {
            ImGui::InputText("Text", s_managed_text, sizeof(s_managed_text));
            ImGui::SameLine();
            if (ImGui::Button("newString")) newStringAction();
            ImGui::InputText("Managed address", s_managed_address,
                             sizeof(s_managed_address));
            ImGui::SameLine();
            if (ImGui::Button("Read string")) readStringAction();
            ImGui::InputText("Array length", s_array_length,
                             sizeof(s_array_length));
            ImGui::SameLine();
            if (ImGui::Button("newArray int32")) newArrayAction();
            ImGui::SameLine();
            if (ImGui::Button("Read int32 array")) readIntArrayAction();
            ImGui::TextDisabled(
                "newArray uses System.Int32; readArray<int32_t> reads the current address.");
            ImGui::TextWrapped("Status: %s", s_managed_status.c_str());
            ImGui::TextWrapped("Result: %s", s_managed_result.c_str());
        }
        if (ImGui::CollapsingHeader("Resolve icall")) {
            ImGui::InputText("Icall", s_icall_name, sizeof(s_icall_name));
            if (ImGui::Button("Resolve")) resolveIcallAction();
            ImGui::TextWrapped("Status: %s", s_icall_status.c_str());
        }
    }

    ImGui::Separator();
    if (ImGui::Button("Exit")) {
        ani::requestExit();
    }
    ImGui::End();
}
