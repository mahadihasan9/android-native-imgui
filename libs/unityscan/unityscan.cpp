/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "unityscan/unityscan.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <limits>
#include <utility>

namespace unityscan {
namespace {

constexpr size_t kChunkSize = 1u << 16;
constexpr size_t kMetadataChunkSize = 1u << 20;
constexpr size_t kMaxCStringLength = 1024;
constexpr uintptr_t kClassStructSpan = 0x1300;
constexpr uintptr_t kObjectMonitorOffset = 0x8;
constexpr uint8_t kIl2CppTypeClass = 0x12;
constexpr uintptr_t kMaxArrayLength = 100000;
constexpr int32_t kMaxStringLength = 4096;
constexpr int kDefaultRemoteTimeoutMs = 5000;

constexpr uintptr_t methodNameOffset() { return 3 * sizeof(uintptr_t); }
constexpr uintptr_t methodReturnTypeOffset() { return 5 * sizeof(uintptr_t); }
constexpr uintptr_t methodParamsOffset() { return 6 * sizeof(uintptr_t); }
constexpr uintptr_t methodParamCountOffset() {
    return 9 * sizeof(uintptr_t) + 10;
}

class TraceSession {
public:
    explicit TraceSession(KittyMemoryMgr &memory) : trace_(memory.trace) {
        if (trace_.isAttached()) {
            attached_ = true;
            return;
        }
        if (trace_.attach()) {
            attached_ = true;
            owned_ = true;
        }
    }

    ~TraceSession() {
        if (owned_) trace_.detach();
    }

    bool ok() const { return attached_; }

private:
    KittyTraceMgr &trace_;
    bool attached_ = false;
    bool owned_ = false;
};

template <size_t... I>
kitty_rp_call_t callWithArgs(KittyTraceMgr &trace, uintptr_t function,
                             const std::vector<uintptr_t> &args,
                             std::index_sequence<I...>) {
    return trace.callFunction(function, args[I]...);
}

kitty_rp_call_t dispatchCall(KittyTraceMgr &trace, uintptr_t function,
                             const std::vector<uintptr_t> &args) {
    switch (args.size()) {
    case 0: return trace.callFunction(function);
    case 1: return callWithArgs(trace, function, args, std::index_sequence<0>{});
    case 2: return callWithArgs(trace, function, args, std::index_sequence<0, 1>{});
    case 3: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2>{});
    case 4: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2, 3>{});
    case 5: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2, 3, 4>{});
    case 6: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2, 3, 4, 5>{});
    case 7: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2, 3, 4, 5, 6>{});
    case 8: return callWithArgs(trace, function, args, std::index_sequence<0, 1, 2, 3, 4, 5, 6, 7>{});
    default: return {KT_RP_CALL_INVALID_NARGS, {0}};
    }
}

std::string normalizeTypeName(const std::string &input) {
    std::string out;
    for (unsigned char c : input) {
        if (std::isspace(c)) continue;
        out.push_back(static_cast<char>(c));
    }
    if (out.rfind("global::", 0) == 0) out.erase(0, 8);
    if (out.rfind("ref", 0) == 0 && out.size() > 3) out.erase(0, 3);
    if (!out.empty() && out.front() == '&') out.erase(0, 1);
    if (!out.empty() && out.back() == '&') out.pop_back();
    return out;
}

bool containsName(const std::vector<std::string> &names,
                  const std::string &value) {
    return std::find(names.begin(), names.end(), value) != names.end();
}

void addTypeName(std::vector<std::string> &names, std::string value,
                 bool byref) {
    if (value.empty() || names.size() >= 128) return;
    if (!containsName(names, value)) names.push_back(value);
    if (byref && names.size() < 128) {
        std::string ref = value + "&";
        if (!containsName(names, ref)) names.push_back(std::move(ref));
    }
}

bool isHeapMap(const KittyMemoryEx::ProcMap &map) {
    if (!map.isValid() || !map.readable || !map.writeable) return false;

    static const char *const skip[] = {
        "dalvik", "jit", "zygote", "stack", "cfi",
        "/dev/", "dmabuf", "/memfd",
        "libil2cpp", "libunity", "global-metadata"
    };
    for (const char *part : skip) {
        if (map.pathname.find(part) != std::string::npos) return false;
    }
    return true;
}

}

Scanner::Scanner(const KittyMemoryMgr &memory, pid_t pid)
    : memory_(memory), pid_(pid) {
    refresh();
    if (memory_.isMemValid() && memory_.trace.remoteCallTimeout() == 0)
        mutableMemory().trace.setRemoteCallTimeout(kDefaultRemoteTimeoutMs);
}

KittyMemoryMgr &Scanner::mutableMemory() const {
    return const_cast<KittyMemoryMgr &>(memory_);
}

bool Scanner::valid() const {
    return pid_ > 0 && memory_.isMemValid() && !maps_.empty();
}

pid_t Scanner::pid() const {
    return pid_;
}

void Scanner::refresh() {
    maps_.clear();
    metadataRanges_.clear();
    metadataLocated_ = false;
    symbols_ = {};
    symbolsResolved_ = false;
    threadAttached_ = false;
    icallCache_.clear();
    if (pid_ <= 0) return;
    maps_ = KittyMemoryEx::getAllMaps(pid_);
    std::sort(maps_.begin(), maps_.end(),
              [](const KittyMemoryEx::ProcMap &a,
                 const KittyMemoryEx::ProcMap &b) {
                  return a.startAddress < b.startAddress;
              });
}

bool Scanner::readBytes(uintptr_t address, void *buffer, size_t length) const {
    if (!address || !buffer || !length) return false;
    return memory_.readMem(address, buffer, length) == length;
}

const KittyMemoryEx::ProcMap *Scanner::mapAt(uintptr_t address) const {
    size_t low = 0;
    size_t high = maps_.size();
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (maps_[mid].endAddress <= address)
            low = mid + 1;
        else
            high = mid;
    }
    if (low >= maps_.size()) return nullptr;
    const KittyMemoryEx::ProcMap &map = maps_[low];
    if (address < map.startAddress || address >= map.endAddress)
        return nullptr;
    return &map;
}

bool Scanner::readableAddr(uintptr_t address) const {
    const KittyMemoryEx::ProcMap *map = mapAt(address);
    return map && map->readable;
}

bool Scanner::isAliveObject(uintptr_t obj) const {
    if (!obj || !readableAddr(obj)) return false;
    if (obj > std::numeric_limits<uintptr_t>::max() - kObjectCachedPtrOffset)
        return false;
    const uintptr_t cachedPtrAddr = obj + kObjectCachedPtrOffset;
    if (!readableAddr(cachedPtrAddr)) return false;
    uintptr_t cachedPtr = 0;
    if (!readBytes(cachedPtrAddr, &cachedPtr, sizeof(cachedPtr))) return false;
    return cachedPtr != 0;
}

int Scanner::readListSize(uintptr_t listObj, int fallback) const {
    if (!listObj || !readableAddr(listObj)) return fallback;
    if (listObj > std::numeric_limits<uintptr_t>::max() - kListSizeOffset)
        return fallback;
    if (!readableAddr(listObj + kListSizeOffset)) return fallback;
    int32_t size = fallback;
    if (!readBytes(listObj + kListSizeOffset, &size, sizeof(size)))
        return fallback;
    return size;
}

bool Scanner::isValidList(uintptr_t listObj) const {
    if (!listObj || !readableAddr(listObj)) return false;
    if (listObj > std::numeric_limits<uintptr_t>::max() - kListSizeOffset)
        return false;
    uintptr_t items = 0;
    int32_t size = -1;
    if (!readBytes(listObj + kListItemsOffset, &items, sizeof(items)) ||
        !readBytes(listObj + kListSizeOffset, &size, sizeof(size)))
        return false;
    if (size < 0 || size > kMaxValidListLength) return false;
    if (size > 0) {
        if (!items || !readableAddr(items)) return false;
        if (items >
            std::numeric_limits<uintptr_t>::max() - kListArrayDataOffset)
            return false;
        if (!readableAddr(items + kListArrayDataOffset)) return false;
    }
    return true;
}

bool Scanner::readCString(uintptr_t address, std::string &value) const {
    value.clear();
    if (!address) return false;
    const KittyMemoryEx::ProcMap *map = mapAt(address);
    if (!map || !map->readable) return false;

    size_t length = static_cast<size_t>(std::min<uintptr_t>(
        kMaxCStringLength, map->endAddress - address));
    if (!length) return false;

    char buffer[kMaxCStringLength];
    if (!readBytes(address, buffer, length)) return false;
    const void *nul = std::memchr(buffer, 0, length);
    if (!nul) return false;
    value.assign(buffer,
                 static_cast<size_t>(static_cast<const char *>(nul) - buffer));
    return true;
}

const std::vector<Scanner::MetadataRange> &Scanner::metadataRanges() const {
    if (metadataLocated_) return metadataRanges_;
    metadataLocated_ = true;
    metadataRanges_.clear();

    for (const auto &map : maps_) {
        if (!map.readable || !map.length) continue;
        if (map.pathname.find("global-metadata.dat") == std::string::npos)
            continue;
        metadataRanges_.push_back(
            {map.startAddress, map.startAddress, map.endAddress});
    }
    if (!metadataRanges_.empty()) return metadataRanges_;

    static constexpr uint8_t magic[4] = {0xAF, 0x1B, 0xB1, 0xFA};
    std::vector<uint8_t> buffer(kChunkSize + 8);
    for (const auto &map : maps_) {
        if (!map.readable || !map.length) continue;
        if (!map.pathname.empty() && !isHeapMap(map)) continue;
        for (uintptr_t address = map.startAddress; address < map.endAddress;
             address += kChunkSize) {
            size_t length = static_cast<size_t>(std::min<uintptr_t>(
                kChunkSize + 8, map.endAddress - address));
            if (length < 8) break;
            if (!readBytes(address, buffer.data(), length)) continue;
            size_t primary = static_cast<size_t>(
                std::min<uintptr_t>(kChunkSize, map.endAddress - address));
            size_t pos = 0;
            while (pos + 8 <= length) {
                void *found = std::memchr(buffer.data() + pos, magic[0],
                                          length - 7 - pos);
                if (!found) break;
                size_t at = static_cast<size_t>(
                    static_cast<uint8_t *>(found) - buffer.data());
                if (at >= primary) break;
                if (std::memcmp(buffer.data() + at, magic, 4) == 0) {
                    uint32_t version = 0;
                    std::memcpy(&version, buffer.data() + at + 4,
                                sizeof(version));
                    if (version >= 1 && version <= 1000) {
                        metadataRanges_.push_back(
                            {map.startAddress, address + at, map.endAddress});
                        return metadataRanges_;
                    }
                }
                pos = at + 1;
            }
        }
    }
    return metadataRanges_;
}

std::vector<uintptr_t> Scanner::findMetadataStrings(
    const std::string &name) const {
    std::vector<uintptr_t> result;
    if (name.empty()) return result;

    const size_t nameLength = name.size();
    std::vector<char> buffer(kMetadataChunkSize + nameLength + 2);

    for (const auto &range : metadataRanges()) {
        if (range.end <= range.start) continue;
        const uintptr_t mapStart = range.mapStart;
        for (uintptr_t chunkStart = range.start;
             chunkStart < range.end;
             chunkStart += kMetadataChunkSize) {
            uintptr_t chunkEnd = chunkStart + std::min<uintptr_t>(
                kMetadataChunkSize, range.end - chunkStart);
            uintptr_t readStart =
                chunkStart > mapStart ? chunkStart - 1 : chunkStart;
            uintptr_t readEnd = std::min<uintptr_t>(
                range.end, chunkEnd + nameLength + 1);
            size_t readLength = static_cast<size_t>(readEnd - readStart);
            if (readLength < nameLength + 1) continue;
            if (!readBytes(readStart, buffer.data(), readLength)) continue;

            char *searchEnd = buffer.data() + (readLength - nameLength);
            char *cursor = buffer.data();
            while (cursor < searchEnd) {
                void *found = std::memchr(cursor, name[0],
                                          static_cast<size_t>(searchEnd -
                                                              cursor));
                if (!found) break;
                char *atPtr = static_cast<char *>(found);
                if (std::memcmp(atPtr, name.data(), nameLength) != 0) {
                    cursor = atPtr + 1;
                    continue;
                }
                size_t at = static_cast<size_t>(atPtr - buffer.data());
                uintptr_t address = readStart + at;
                if (address >= chunkStart && address < chunkEnd) {
                    bool leftOk = address == mapStart ||
                                  (at > 0 && buffer[at - 1] == 0);
                    bool rightOk = at + nameLength < readLength &&
                                   buffer[at + nameLength] == 0;
                    if (leftOk && rightOk) result.push_back(address);
                }
                cursor = atPtr + 1;
            }
        }
    }
    return result;
}

void Scanner::forEachQword(
    uintptr_t target,
    const std::function<bool(uintptr_t)> &onHit) const {
    if (!target || !onHit) return;
    std::vector<uint8_t> buffer(kChunkSize);

    for (const auto &map : maps_) {
        if (!isHeapMap(map)) continue;
        for (uintptr_t address = map.startAddress;
             address < map.endAddress;
             address += kChunkSize) {
            size_t length = static_cast<size_t>(
                std::min<uintptr_t>(kChunkSize, map.endAddress - address));
            if (!readBytes(address, buffer.data(), length)) continue;

            size_t aligned = length & ~size_t(7);
            for (size_t offset = 0; offset < aligned; offset += 8) {
                uintptr_t value = 0;
                std::memcpy(&value, buffer.data() + offset, sizeof(value));
                if (value == target) {
                    if (!onHit(address + offset)) return;
                }
            }
        }
    }
}

void Scanner::forEachQwordAny(
    const std::vector<uintptr_t> &targets,
    const std::function<bool(uintptr_t, uintptr_t)> &onHit) const {
    if (targets.empty() || !onHit) return;

    const uintptr_t lowTarget = targets.front();
    const uintptr_t highTarget = targets.back();
    std::vector<const KittyMemoryEx::ProcMap *> ordered;
    ordered.reserve(maps_.size());
    for (const auto &map : maps_) {
        if (isHeapMap(map)) ordered.push_back(&map);
    }
    std::stable_sort(
        ordered.begin(), ordered.end(),
        [](const KittyMemoryEx::ProcMap *a,
           const KittyMemoryEx::ProcMap *b) {
            bool aAnonymous = a->pathname.empty();
            bool bAnonymous = b->pathname.empty();
            if (aAnonymous != bAnonymous) return aAnonymous;
            if (aAnonymous && a->length != b->length)
                return a->length > b->length;
            return a->startAddress < b->startAddress;
        });

    std::vector<uint8_t> buffer(kChunkSize);
    for (const KittyMemoryEx::ProcMap *map : ordered) {
        for (uintptr_t address = map->startAddress;
             address < map->endAddress;
             address += kChunkSize) {
            size_t length = static_cast<size_t>(
                std::min<uintptr_t>(kChunkSize, map->endAddress - address));
            if (!readBytes(address, buffer.data(), length)) continue;

            size_t aligned = length & ~size_t(7);
            for (size_t offset = 0; offset < aligned; offset += 8) {
                uintptr_t value = 0;
                std::memcpy(&value, buffer.data() + offset, sizeof(value));
                if (value < lowTarget || value > highTarget) continue;
                auto it = std::lower_bound(targets.begin(), targets.end(),
                                           value);
                if (it == targets.end() || *it != value) continue;
                if (!onHit(address + offset, value)) return;
            }
        }
    }
}

bool Scanner::validateClass(uintptr_t hit,
                            uintptr_t nameString,
                            const std::string &name,
                            const std::string &nameSpace,
                            ClassInfo &result) const {
    if (hit < 0x10 || !nameString) return false;
    uintptr_t klass = hit - 0x10;
    if (!readableAddr(klass)) return false;
    if (read<uintptr_t>(klass + 0x10) != nameString) return false;

    uintptr_t namespacePtr = read<uintptr_t>(klass + 0x18);
    std::string actualNamespace;
    if (namespacePtr && !readCString(namespacePtr, actualNamespace))
        return false;
    if (actualNamespace != nameSpace) return false;

    // Il2CppClass::byval_arg and this_arg carry the IL2CPP type kind in
    // bits 16..23 (0x12 class, 0x11 value type, 0x0e string, primitives,
    // arrays, enums, ...). Accept any valid kind so findClass() can resolve
    // System.String, System.Int32, UnityEngine.Mathf and similar types used
    // with the method/array APIs, not only plain reference classes.
    uint32_t byvalWord = read<uint32_t>(klass + 0x28);
    uint32_t thisWord = read<uint32_t>(klass + 0x38);
    const uint32_t byvalType = (byvalWord >> 16) & 0xFF;
    const uint32_t thisType = (thisWord >> 16) & 0xFF;
    if (byvalType < 0x02 || byvalType > 0x55 || byvalType != thisType)
        return false;

    uintptr_t image = read<uintptr_t>(klass);
    if (!image || !readableAddr(image)) return false;

    result.klass = klass;
    result.image = image;
    result.parent = read<uintptr_t>(klass + 0x58);
    result.staticFields = read<uintptr_t>(klass + 0xB8);
    result.instanceSize = read<uint32_t>(klass + 0xF8);
    result.name = name;
    result.nameSpace = actualNamespace;
    result.parentName.clear();
    if (result.parent && readableAddr(result.parent)) {
        std::string parentName;
        if (readCString(read<uintptr_t>(result.parent + 0x10), parentName))
            result.parentName = std::move(parentName);
    }
    return true;
}

ClassInfo Scanner::findClass(const std::string &name,
                             const std::string &nameSpace) const {
    ClassInfo result;
    if (!valid() || name.empty()) return result;

    std::vector<uintptr_t> targets = findMetadataStrings(name);
    if (targets.empty()) return result;
    std::sort(targets.begin(), targets.end());
    targets.erase(std::unique(targets.begin(), targets.end()), targets.end());

    forEachQwordAny(targets,
                    [&](uintptr_t hit, uintptr_t nameString) {
                        ClassInfo info;
                        if (!validateClass(hit, nameString, name, nameSpace,
                                           info))
                            return true;
                        result = std::move(info);
                        return false;
                    });
    return result;
}

std::vector<uintptr_t> Scanner::findObjects(
    const std::string &name,
    const std::string &nameSpace,
    const std::function<bool(uintptr_t)> &validate) const {
    ClassInfo info = findClass(name, nameSpace);
    if (!info.klass) return {};
    return findObjects(info.klass, validate);
}

std::vector<uintptr_t> Scanner::findObjects(
    uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate) const {
    std::vector<uintptr_t> result;
    if (!valid() || !klass || !readableAddr(klass)) return result;

    forEachQword(klass, [&](uintptr_t object) {
        if (object >= klass && object < klass + kClassStructSpan)
            return true;
        if (!readableAddr(object)) return true;
        if (read<uintptr_t>(object) != klass) return true;
        if (read<uintptr_t>(object + kObjectMonitorOffset) != 0) return true;
        if (validate && !validate(object)) return true;
        result.push_back(object);
        return true;
    });

    return result;
}

uintptr_t Scanner::findObjectForClass(
    uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate) const {
    if (!valid() || !klass || !readableAddr(klass)) return 0;
    uintptr_t found = 0;

    forEachQword(klass, [&](uintptr_t object) {
        if (object >= klass && object < klass + kClassStructSpan)
            return true;
        if (!readableAddr(object)) return true;
        if (read<uintptr_t>(object) != klass) return true;
        if (read<uintptr_t>(object + kObjectMonitorOffset) != 0) return true;
        if (validate && !validate(object)) return true;
        found = object;
        return false;
    });

    return found;
}

uintptr_t Scanner::findObject(
    const std::string &name,
    const std::string &nameSpace,
    const std::function<bool(uintptr_t)> &validate) const {
    ClassInfo info = findClass(name, nameSpace);
    if (!info.klass) return 0;
    return findObjectForClass(info.klass, validate);
}

void Scanner::resolveSymbols() const {
    if (symbolsResolved_) return;
    KittyMemoryMgr &mgr = mutableMemory();
    ElfScanner elf = mgr.elfScanner.findElf("libil2cpp.so");
    if (!elf.isValid()) return;

    Symbols found;
    found.runtimeInvoke = elf.findSymbol("il2cpp_runtime_invoke");
    found.objectUnbox = elf.findSymbol("il2cpp_object_unbox");
    found.classGetMethodFromName =
        elf.findSymbol("il2cpp_class_get_method_from_name");
    found.classGetMethods = elf.findSymbol("il2cpp_class_get_methods");
    found.resolveIcall = elf.findSymbol("il2cpp_resolve_icall");
    found.classGetFieldFromName =
        elf.findSymbol("il2cpp_class_get_field_from_name");
    found.fieldStaticGetValue = elf.findSymbol("il2cpp_field_static_get_value");
    found.alloc = elf.findSymbol("il2cpp_alloc");
    found.free = elf.findSymbol("il2cpp_free");
    found.stringNew = elf.findSymbol("il2cpp_string_new");
    found.arrayNew = elf.findSymbol("il2cpp_array_new");
    found.domainGet = elf.findSymbol("il2cpp_domain_get");
    found.threadAttach = elf.findSymbol("il2cpp_thread_attach");
    symbols_ = found;
    symbolsResolved_ = true;
}

bool Scanner::remoteCall(uintptr_t function,
                         const std::vector<uintptr_t> &args,
                         uintptr_t &result) const {
    result = 0;
    if (!function || !valid()) return false;
    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return false;
    kitty_rp_call_t call = dispatchCall(mgr.trace, function, args);
    if (call.status != KT_RP_CALL_SUCCESS) return false;
    result = call.result.ptr;
    return true;
}

uintptr_t Scanner::allocRemote(size_t size) const {
    if (!size || size > std::numeric_limits<uintptr_t>::max() || !valid())
        return 0;
    resolveSymbols();
    if (!symbols_.alloc) return 0;
    uintptr_t address = 0;
    if (!remoteCall(symbols_.alloc, {static_cast<uintptr_t>(size)}, address))
        return 0;
    return address;
}

void Scanner::freeRemote(uintptr_t address) const {
    if (!address) return;
    resolveSymbols();
    if (!symbols_.free) return;
    uintptr_t ignored = 0;
    remoteCall(symbols_.free, {address}, ignored);
}

uintptr_t Scanner::writeRemoteString(const std::string &value) const {
    if (value.size() >= std::numeric_limits<uintptr_t>::max()) return 0;
    uintptr_t address = allocRemote(value.size() + 1);
    if (!address) return 0;
    std::vector<uint8_t> bytes(value.begin(), value.end());
    bytes.push_back(0);
    if (memory_.writeMem(address, bytes.data(), bytes.size()) != bytes.size()) {
        freeRemote(address);
        return 0;
    }
    return address;
}

void Scanner::ensureThreadAttached() const {
    if (threadAttached_) return;
    resolveSymbols();
    if (!symbols_.domainGet || !symbols_.threadAttach) {
        threadAttached_ = true;
        return;
    }
    uintptr_t domain = 0;
    if (!remoteCall(symbols_.domainGet, {}, domain) || !domain) return;
    uintptr_t thread = 0;
    if (!remoteCall(symbols_.threadAttach, {domain}, thread) || !thread)
        return;
    threadAttached_ = true;
}

uintptr_t Scanner::findMethod(uintptr_t klass, const std::string &name,
                              int argc) const {
    if (!valid() || !klass || !readableAddr(klass) || name.empty()) return 0;
    resolveSymbols();
    if (!symbols_.classGetMethodFromName || !symbols_.alloc ||
        !symbols_.free)
        return 0;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return 0;

    if (argc < 0 && symbols_.classGetMethods) {
        uintptr_t iterator = allocRemote(sizeof(uintptr_t));
        if (!iterator) return 0;
        uintptr_t zero = 0;
        if (memory_.writeMem(iterator, &zero, sizeof(zero)) != sizeof(zero)) {
            freeRemote(iterator);
            return 0;
        }
        uintptr_t found = 0;
        for (int guard = 0; guard < 4096; ++guard) {
            uintptr_t method = 0;
            if (!remoteCall(symbols_.classGetMethods, {klass, iterator},
                            method) ||
                !method)
                break;
            uintptr_t methodName = 0;
            std::string actualName;
            if (readBytes(method + methodNameOffset(), &methodName,
                          sizeof(methodName)) &&
                methodName &&
                readCString(methodName, actualName) && actualName == name) {
                found = method;
                break;
            }
        }
        freeRemote(iterator);
        return found;
    }

    uintptr_t nameAddr = writeRemoteString(name);
    if (!nameAddr) return 0;
    uintptr_t method = 0;
    bool ok = remoteCall(
        symbols_.classGetMethodFromName,
        {klass, nameAddr,
         static_cast<uintptr_t>(static_cast<intptr_t>(argc))},
        method);
    freeRemote(nameAddr);
    if (!ok || !method) return 0;
    return method;
}

bool Scanner::typeNamesAt(uintptr_t typeAddress, std::vector<std::string> &names,
                          int depth) const {
    if (depth > 8 || !typeAddress || !readableAddr(typeAddress)) return false;
    uintptr_t data = 0;
    uint32_t bits = 0;
    if (!readBytes(typeAddress, &data, sizeof(data))) return false;
    if (!readBytes(typeAddress + sizeof(uintptr_t), &bits, sizeof(bits)))
        return false;

    const uint32_t type = (bits >> 16) & 0xFF;
    const bool byref = ((bits >> 29) & 1u) != 0 || type == 0x10;

    if (type == 0x10) {
        std::vector<std::string> inner;
        if (!typeNamesAt(data, inner, depth + 1)) return false;
        for (const auto &n : inner) addTypeName(names, n + "&", false);
        return true;
    }

    switch (type) {
    case 0x01:
        addTypeName(names, "System.Void", byref);
        addTypeName(names, "Void", byref);
        addTypeName(names, "void", byref);
        return true;
    case 0x02:
        addTypeName(names, "System.Boolean", byref);
        addTypeName(names, "Boolean", byref);
        addTypeName(names, "bool", byref);
        return true;
    case 0x03:
        addTypeName(names, "System.Char", byref);
        addTypeName(names, "Char", byref);
        addTypeName(names, "char", byref);
        return true;
    case 0x04:
        addTypeName(names, "System.SByte", byref);
        addTypeName(names, "SByte", byref);
        addTypeName(names, "sbyte", byref);
        return true;
    case 0x05:
        addTypeName(names, "System.Byte", byref);
        addTypeName(names, "Byte", byref);
        addTypeName(names, "byte", byref);
        return true;
    case 0x06:
        addTypeName(names, "System.Int16", byref);
        addTypeName(names, "Int16", byref);
        addTypeName(names, "short", byref);
        return true;
    case 0x07:
        addTypeName(names, "System.UInt16", byref);
        addTypeName(names, "UInt16", byref);
        addTypeName(names, "ushort", byref);
        return true;
    case 0x08:
        addTypeName(names, "System.Int32", byref);
        addTypeName(names, "Int32", byref);
        addTypeName(names, "int", byref);
        return true;
    case 0x09:
        addTypeName(names, "System.UInt32", byref);
        addTypeName(names, "UInt32", byref);
        addTypeName(names, "uint", byref);
        return true;
    case 0x0a:
        addTypeName(names, "System.Int64", byref);
        addTypeName(names, "Int64", byref);
        addTypeName(names, "long", byref);
        return true;
    case 0x0b:
        addTypeName(names, "System.UInt64", byref);
        addTypeName(names, "UInt64", byref);
        addTypeName(names, "ulong", byref);
        return true;
    case 0x0c:
        addTypeName(names, "System.Single", byref);
        addTypeName(names, "Single", byref);
        addTypeName(names, "float", byref);
        return true;
    case 0x0d:
        addTypeName(names, "System.Double", byref);
        addTypeName(names, "Double", byref);
        addTypeName(names, "double", byref);
        return true;
    case 0x0e:
        addTypeName(names, "System.String", byref);
        addTypeName(names, "String", byref);
        addTypeName(names, "string", byref);
        return true;
    case 0x18:
        addTypeName(names, "System.IntPtr", byref);
        addTypeName(names, "IntPtr", byref);
        addTypeName(names, "nint", byref);
        return true;
    case 0x19:
        addTypeName(names, "System.UIntPtr", byref);
        addTypeName(names, "UIntPtr", byref);
        addTypeName(names, "nuint", byref);
        return true;
    case 0x1c:
        addTypeName(names, "System.Object", byref);
        addTypeName(names, "Object", byref);
        addTypeName(names, "object", byref);
        return true;
    case 0x11:
    case 0x12: {
        if (!data || !readableAddr(data)) return false;
        uintptr_t namePtr = 0;
        uintptr_t namespacePtr = 0;
        if (!readBytes(data + 2 * sizeof(uintptr_t), &namePtr,
                       sizeof(namePtr)) ||
            !namePtr)
            return false;
        std::string shortName;
        if (!readCString(namePtr, shortName)) return false;
        std::string nameSpace;
        if (readBytes(data + 3 * sizeof(uintptr_t), &namespacePtr,
                      sizeof(namespacePtr)) &&
            namespacePtr)
            readCString(namespacePtr, nameSpace);
        if (!nameSpace.empty())
            addTypeName(names, nameSpace + "." + shortName, byref);
        addTypeName(names, shortName, byref);
        return true;
    }
    case 0x14: {
        if (!data || !readableAddr(data)) return false;
        uintptr_t elementType = 0;
        uint8_t rank = 1;
        if (!readBytes(data, &elementType, sizeof(elementType))) return false;
        readBytes(data + sizeof(uintptr_t), &rank, sizeof(rank));
        if (!rank) rank = 1;
        std::vector<std::string> inner;
        if (!typeNamesAt(elementType, inner, depth + 1)) return false;
        std::string brackets = "[";
        for (uint8_t i = 1; i < rank; ++i) brackets += ",";
        brackets += "]";
        for (const auto &n : inner) addTypeName(names, n + brackets, byref);
        return true;
    }
    case 0x15: {
        if (!data || !readableAddr(data)) return false;
        uintptr_t defType = 0;
        uintptr_t classInst = 0;
        if (!readBytes(data, &defType, sizeof(defType)) ||
            !readBytes(data + sizeof(uintptr_t), &classInst,
                       sizeof(classInst)) ||
            !classInst)
            return false;
        std::vector<std::string> defs;
        if (!typeNamesAt(defType, defs, depth + 1)) return false;
        for (auto &d : defs) {
            size_t tick = d.find('`');
            if (tick != std::string::npos) {
                size_t end = tick + 1;
                while (end < d.size() &&
                       std::isdigit(static_cast<unsigned char>(d[end])))
                    ++end;
                d.erase(tick, end - tick);
            }
        }
        uint32_t argc = 0;
        uintptr_t argv = 0;
        if (!readBytes(classInst, &argc, sizeof(argc)) || argc == 0 ||
            argc > 16 ||
            !readBytes(classInst + sizeof(uintptr_t), &argv, sizeof(argv)) ||
            !argv)
            return false;
        std::vector<std::string> args;
        for (uint32_t i = 0; i < argc; ++i) {
            uintptr_t argType = 0;
            if (!readBytes(argv + i * sizeof(uintptr_t), &argType,
                           sizeof(argType)))
                return false;
            std::vector<std::string> argNames;
            if (!typeNamesAt(argType, argNames, depth + 1) ||
                argNames.empty())
                return false;
            args.push_back(argNames.front());
        }
        for (const auto &d : defs) {
            std::string full = d + "<";
            for (size_t i = 0; i < args.size(); ++i) {
                if (i) full += ", ";
                full += args[i];
            }
            full += ">";
            addTypeName(names, full, byref);
        }
        return true;
    }
    case 0x1d: {
        std::vector<std::string> inner;
        if (!typeNamesAt(data, inner, depth + 1)) return false;
        for (const auto &n : inner) addTypeName(names, n + "[]", byref);
        return true;
    }
    default:
        return false;
    }
}

bool Scanner::methodMatches(uintptr_t method, const std::string &name,
                            const std::vector<std::string> &paramTypes) const {
    if (!method || !readableAddr(method)) return false;
    uintptr_t namePtr = 0;
    if (!readBytes(method + methodNameOffset(), &namePtr, sizeof(namePtr)) ||
        !namePtr)
        return false;
    std::string actualName;
    if (!readCString(namePtr, actualName) || actualName != name) return false;

    uint8_t count = 0;
    if (!readBytes(method + methodParamCountOffset(), &count, sizeof(count)))
        return false;
    if (count != paramTypes.size()) return false;
    if (paramTypes.empty()) return true;

    uintptr_t params = 0;
    if (!readBytes(method + methodParamsOffset(), &params, sizeof(params)) ||
        !params)
        return false;

    for (size_t i = 0; i < paramTypes.size(); ++i) {
        uintptr_t typePtr = 0;
        if (!readBytes(params + i * sizeof(uintptr_t), &typePtr,
                       sizeof(typePtr)) ||
            !typePtr)
            return false;
        std::vector<std::string> candidates;
        if (!typeNamesAt(typePtr, candidates, 0)) return false;
        const std::string wanted = normalizeTypeName(paramTypes[i]);
        bool matched = false;
        for (const auto &candidate : candidates) {
            if (normalizeTypeName(candidate) == wanted) {
                matched = true;
                break;
            }
        }
        if (!matched) return false;
    }
    return true;
}

uintptr_t Scanner::findMethod(
    uintptr_t klass, const std::string &name,
    const std::vector<std::string> &paramTypes) const {
    if (!valid() || !klass || !readableAddr(klass) || name.empty() ||
        paramTypes.size() > 255)
        return 0;
    resolveSymbols();
    if (!symbols_.classGetMethodFromName || !symbols_.alloc ||
        !symbols_.free)
        return 0;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return 0;

    if (symbols_.classGetMethods) {
        uintptr_t iterator = allocRemote(sizeof(uintptr_t));
        if (iterator) {
            uintptr_t zero = 0;
            if (memory_.writeMem(iterator, &zero, sizeof(zero)) ==
                sizeof(zero)) {
                for (int guard = 0; guard < 4096; ++guard) {
                    uintptr_t method = 0;
                    if (!remoteCall(symbols_.classGetMethods,
                                    {klass, iterator}, method) ||
                        !method)
                        break;
                    if (methodMatches(method, name, paramTypes)) {
                        freeRemote(iterator);
                        return method;
                    }
                }
            }
            freeRemote(iterator);
        }
    }

    const int argc = static_cast<int>(paramTypes.size());
    uintptr_t nameAddr = writeRemoteString(name);
    if (!nameAddr) return 0;
    uintptr_t method = 0;
    bool ok = remoteCall(
        symbols_.classGetMethodFromName,
        {klass, nameAddr,
         static_cast<uintptr_t>(static_cast<intptr_t>(argc))},
        method);
    freeRemote(nameAddr);
    if (!ok || !method || !methodMatches(method, name, paramTypes)) return 0;
    return method;
}

uintptr_t Scanner::resolveIcall(const std::string &name) const {
    if (name.empty() || !valid()) return 0;
    auto cached = icallCache_.find(name);
    if (cached != icallCache_.end()) return cached->second;

    resolveSymbols();
    if (!symbols_.resolveIcall || !symbols_.alloc || !symbols_.free)
        return 0;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return 0;

    uintptr_t nameAddr = writeRemoteString(name);
    if (!nameAddr) return 0;
    uintptr_t function = 0;
    bool ok = remoteCall(symbols_.resolveIcall, {nameAddr}, function);
    freeRemote(nameAddr);
    if (!ok || !function) return 0;
    icallCache_.emplace(name, function);
    return function;
}

uintptr_t Scanner::newString(const std::string &value) const {
    if (!valid()) return 0;
    resolveSymbols();
    if (!symbols_.stringNew || !symbols_.alloc || !symbols_.free) return 0;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return 0;
    ensureThreadAttached();

    uintptr_t textAddr = writeRemoteString(value);
    if (!textAddr) return 0;
    uintptr_t string = 0;
    bool ok = remoteCall(symbols_.stringNew, {textAddr}, string);
    freeRemote(textAddr);
    if (!ok || !string) return 0;
    return string;
}

uintptr_t Scanner::newArray(uintptr_t elementClass, size_t length) const {
    if (!valid() || !elementClass || !readableAddr(elementClass) ||
        length > kMaxArrayLength)
        return 0;
    resolveSymbols();
    if (!symbols_.arrayNew || !symbols_.alloc || !symbols_.free) return 0;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return 0;
    ensureThreadAttached();

    uintptr_t array = 0;
    if (!remoteCall(symbols_.arrayNew,
                    {elementClass, static_cast<uintptr_t>(length)}, array))
        return 0;
    return array;
}

bool Scanner::invokeRaw(uintptr_t method, uintptr_t obj,
                        const std::vector<uintptr_t> &args,
                        uintptr_t &result, bool requireResult) const {
    result = 0;
    if (!valid() || !method || !readableAddr(method) || args.size() > 255)
        return false;
    resolveSymbols();
    if (!symbols_.runtimeInvoke || !symbols_.alloc || !symbols_.free)
        return false;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return false;
    ensureThreadAttached();

    uintptr_t paramsAddr = 0;
    if (!args.empty()) {
        const size_t bytes = args.size() * sizeof(uintptr_t);
        paramsAddr = allocRemote(bytes);
        if (!paramsAddr) return false;
        if (memory_.writeMem(paramsAddr,
                             const_cast<uintptr_t *>(args.data()),
                             bytes) != bytes) {
            freeRemote(paramsAddr);
            return false;
        }
    }

    uintptr_t excAddr = allocRemote(sizeof(uintptr_t));
    if (!excAddr) {
        if (paramsAddr) freeRemote(paramsAddr);
        return false;
    }
    uintptr_t zero = 0;
    if (memory_.writeMem(excAddr, &zero, sizeof(zero)) != sizeof(zero)) {
        if (paramsAddr) freeRemote(paramsAddr);
        freeRemote(excAddr);
        return false;
    }

    uintptr_t rawResult = 0;
    bool called = remoteCall(symbols_.runtimeInvoke,
                             {method, obj, paramsAddr, excAddr}, rawResult);
    uintptr_t exception = 0;
    bool excRead = readBytes(excAddr, &exception, sizeof(exception));
    if (paramsAddr) freeRemote(paramsAddr);
    freeRemote(excAddr);
    if (!called || !excRead || exception != 0) return false;
    if (requireResult && rawResult == 0) return false;
    result = rawResult;
    return true;
}

bool Scanner::invoke(uintptr_t method, uintptr_t obj,
                     const std::vector<uintptr_t> &args,
                     uintptr_t &result) const {
    return invokeRaw(method, obj, args, result, true);
}

bool Scanner::invoke(uintptr_t method, uintptr_t obj,
                     uintptr_t &result) const {
    static const std::vector<uintptr_t> empty;
    return invoke(method, obj, empty, result);
}

bool Scanner::invokeVoid(uintptr_t method, uintptr_t obj,
                         const std::vector<uintptr_t> &args) const {
    uintptr_t ignored = 0;
    return invokeRaw(method, obj, args, ignored, false);
}

bool Scanner::invokeVoid(uintptr_t method, uintptr_t obj) const {
    static const std::vector<uintptr_t> empty;
    return invokeVoid(method, obj, empty);
}

bool Scanner::methodReturnsValueType(uintptr_t method) const {
    if (!method || !readableAddr(method)) return false;
    uintptr_t returnType = 0;
    if (!readBytes(method + methodReturnTypeOffset(), &returnType,
                   sizeof(returnType)) ||
        !returnType || !readableAddr(returnType))
        return false;
    uint32_t bits = 0;
    if (!readBytes(returnType + sizeof(uintptr_t), &bits, sizeof(bits)))
        return false;
    const uint32_t type = (bits >> 16) & 0xFF;
    switch (type) {
    case 0x02: case 0x03: case 0x04: case 0x05:
    case 0x06: case 0x07: case 0x08: case 0x09:
    case 0x0a: case 0x0b: case 0x0c: case 0x0d:
    case 0x11: case 0x16: case 0x18: case 0x19:
    case 0x55:
        return true;
    default:
        // 0x15 (GENERICINST) is treated as a reference unless callers use the
        // raw invoke() + unbox() path; IL2CPP does not flag value generics in
        // Il2CppType bits without resolving the generic class.
        return false;
    }
}

uintptr_t Scanner::unboxedAddress(uintptr_t object) const {
    if (!object) return 0;
    resolveSymbols();
    if (symbols_.objectUnbox) {
        uintptr_t address = 0;
        if (remoteCall(symbols_.objectUnbox, {object}, address) && address &&
            readableAddr(address))
            return address;
    }
    const uintptr_t fallback = object + 2 * sizeof(uintptr_t);
    return readableAddr(fallback) ? fallback : 0;
}

bool Scanner::readStringValue(uintptr_t string, std::string &value) const {
    value.clear();
    if (!string || !readableAddr(string)) return false;
    constexpr uintptr_t kLengthOffset = 2 * sizeof(uintptr_t);
    constexpr uintptr_t kCharsOffset = kLengthOffset + 4;
    int32_t length = 0;
    if (!readBytes(string + kLengthOffset, &length, sizeof(length)))
        return false;
    if (length <= 0 || length > kMaxStringLength) return false;

    std::vector<uint16_t> chars(static_cast<size_t>(length));
    if (!readBytes(string + kCharsOffset, chars.data(),
                   chars.size() * sizeof(uint16_t)))
        return false;

    value.resize(chars.size());
    for (size_t i = 0; i < chars.size(); ++i) {
        value[i] = chars[i] < 0x80 ? static_cast<char>(chars[i]) : '?';
    }
    return true;
}

std::string Scanner::readString(uintptr_t string) const {
    std::string value;
    if (!readStringValue(string, value)) return {};
    return value;
}

bool Scanner::readStaticFieldBytes(uintptr_t klass,
                                   const std::string &fieldName, void *out,
                                   size_t size) const {
    if (!out || !size) return false;
    std::memset(out, 0, size);
    if (!valid() || !klass || !readableAddr(klass) || fieldName.empty())
        return false;
    resolveSymbols();
    if (!symbols_.classGetFieldFromName || !symbols_.fieldStaticGetValue ||
        !symbols_.alloc || !symbols_.free)
        return false;

    KittyMemoryMgr &mgr = mutableMemory();
    TraceSession session(mgr);
    if (!session.ok()) return false;
    ensureThreadAttached();

    uintptr_t nameAddr = writeRemoteString(fieldName);
    if (!nameAddr) return false;
    uintptr_t field = 0;
    bool found = remoteCall(symbols_.classGetFieldFromName,
                            {klass, nameAddr}, field);
    freeRemote(nameAddr);
    if (!found || !field || !readableAddr(field)) return false;

    size_t bufferSize = std::max<size_t>(size, 2 * sizeof(uintptr_t));
    if (bufferSize > std::numeric_limits<size_t>::max() - 16) return false;
    bufferSize = (bufferSize + 15) & ~size_t(15);
    uintptr_t buffer = allocRemote(bufferSize);
    if (!buffer) return false;
    std::vector<uint8_t> zeros(bufferSize, 0);
    if (memory_.writeMem(buffer, zeros.data(), zeros.size()) != zeros.size()) {
        freeRemote(buffer);
        return false;
    }

    uintptr_t ignored = 0;
    bool called =
        remoteCall(symbols_.fieldStaticGetValue, {field, buffer}, ignored);
    bool readOk = called && readBytes(buffer, out, size);
    freeRemote(buffer);
    return called && readOk;
}

ClassInfo findClass(const KittyMemoryMgr &memory, pid_t pid,
                    const std::string &name,
                    const std::string &nameSpace) {
    return Scanner(memory, pid).findClass(name, nameSpace);
}

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace,
    const std::function<bool(uintptr_t)> &validate) {
    return Scanner(memory, pid).findObjects(name, nameSpace, validate);
}

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate) {
    return Scanner(memory, pid).findObjects(klass, validate);
}

uintptr_t findObject(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace,
    const std::function<bool(uintptr_t)> &validate) {
    return Scanner(memory, pid).findObject(name, nameSpace, validate);
}

}
