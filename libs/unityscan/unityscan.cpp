/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "unityscan/unityscan.h"

#include <algorithm>
#include <cstring>

namespace unityscan {
namespace {

constexpr size_t kChunkSize = 1u << 20;
constexpr size_t kMaxHeapMapSize = 64u << 20;
constexpr uintptr_t kClassStructSpan = 0x1300;
constexpr uintptr_t kObjectMonitorOffset = 0x8;
constexpr uint8_t kIl2CppTypeClass = 0x12;

bool isHeapMap(const KittyMemoryEx::ProcMap &map) {
    if (!map.isValid() || !map.readable || !map.writeable) return false;
    if (map.length > kMaxHeapMapSize) return false;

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
}

bool Scanner::valid() const {
    return pid_ > 0 && memory_.isMemValid() && !maps_.empty();
}

pid_t Scanner::pid() const {
    return pid_;
}

void Scanner::refresh() {
    maps_.clear();
    if (pid_ <= 0) return;
    maps_ = KittyMemoryEx::getAllMaps(pid_);
}

bool Scanner::readBytes(uintptr_t address, void *buffer, size_t length) const {
    if (!address || !buffer || !length) return false;
    return memory_.readMem(address, buffer, length) == length;
}

bool Scanner::readableAddr(uintptr_t address) const {
    for (const auto &map : maps_) {
        if (address >= map.startAddress && address < map.endAddress && map.readable)
            return true;
    }
    return false;
}

std::string Scanner::readCString(uintptr_t address) const {
    if (!address) return {};
    for (const auto &map : maps_) {
        if (!map.readable || address < map.startAddress || address >= map.endAddress)
            continue;
        size_t length = static_cast<size_t>(
            std::min<uintptr_t>(127, map.endAddress - address));
        std::vector<char> buffer(length + 1, '\0');
        if (!readBytes(address, buffer.data(), length)) return {};
        return std::string(buffer.data());
    }
    return {};
}

std::vector<uintptr_t> Scanner::findMetadataStrings(const std::string &name) const {
    std::vector<uintptr_t> result;
    if (name.empty()) return result;

    for (const auto &map : maps_) {
        if (!map.readable) continue;
        if (map.pathname.find("global-metadata.dat") == std::string::npos) continue;

        std::vector<uint8_t> buffer(map.length);
        if (!readBytes(map.startAddress, buffer.data(), buffer.size())) continue;

        const size_t nameLength = name.size();
        size_t pos = 0;
        while (pos + nameLength < buffer.size()) {
            auto it = std::search(buffer.begin() + static_cast<std::ptrdiff_t>(pos),
                                  buffer.end(), name.begin(), name.end());
            if (it == buffer.end()) break;
            size_t at = static_cast<size_t>(it - buffer.begin());
            pos = at + 1;
            bool leftOk = (at == 0 || buffer[at - 1] == 0);
            bool rightOk = (buffer[at + nameLength] == 0);
            if (leftOk && rightOk)
                result.push_back(map.startAddress + at);
        }
    }
    return result;
}

void Scanner::forEachQword(uintptr_t target,
                           const std::function<void(uintptr_t)> &onHit) const {
    if (!target || !onHit) return;
    std::vector<uint8_t> buffer(kChunkSize);

    for (const auto &map : maps_) {
        if (!isHeapMap(map)) continue;
        for (uintptr_t address = map.startAddress; address < map.endAddress;
             address += kChunkSize) {
            size_t length = static_cast<size_t>(
                std::min<uintptr_t>(kChunkSize, map.endAddress - address));
            if (!readBytes(address, buffer.data(), length)) continue;

            size_t aligned = length & ~size_t(7);
            for (size_t offset = 0; offset < aligned; offset += 8) {
                uintptr_t value = 0;
                std::memcpy(&value, buffer.data() + offset, sizeof(value));
                if (value == target) onHit(address + offset);
            }
        }
    }
}

ClassInfo Scanner::tryClassFromNameString(uintptr_t nameString,
                                          const std::string &name,
                                          const std::string &nameSpace) const {
    ClassInfo result;
    if (!nameString) return result;

    forEachQword(nameString, [&](uintptr_t hit) {
        if (result.klass || hit < 0x10) return;

        uintptr_t klass = hit - 0x10;
        if (!readableAddr(klass)) return;
        if (read<uintptr_t>(klass + 0x10) != nameString) return;

        uintptr_t namespacePtr = read<uintptr_t>(klass + 0x18);
        if (nameSpace.empty()) {
            if (namespacePtr) {
                if (!readableAddr(namespacePtr)) return;
                if (!readCString(namespacePtr).empty()) return;
            }
        } else {
            if (!namespacePtr || !readableAddr(namespacePtr)) return;
            if (readCString(namespacePtr) != nameSpace) return;
        }

        uint32_t byvalWord = read<uint32_t>(klass + 0x28);
        uint32_t thisWord = read<uint32_t>(klass + 0x38);
        if (((byvalWord >> 16) & 0xFF) != kIl2CppTypeClass) return;
        if (((thisWord >> 16) & 0xFF) != kIl2CppTypeClass) return;

        uintptr_t image = read<uintptr_t>(klass);
        if (!image || !readableAddr(image)) return;

        result.klass = klass;
        result.image = image;
        result.parent = read<uintptr_t>(klass + 0x58);
        result.staticFields = read<uintptr_t>(klass + 0xB8);
        result.instanceSize = read<uint32_t>(klass + 0xF8);
        result.name = name;
        result.nameSpace = nameSpace;
        if (result.parent && readableAddr(result.parent))
            result.parentName = readCString(read<uintptr_t>(result.parent + 0x10));
    });

    return result;
}

ClassInfo Scanner::findClass(const std::string &name,
                             const std::string &nameSpace) const {
    if (!valid() || name.empty()) return {};

    for (uintptr_t nameString : findMetadataStrings(name)) {
        ClassInfo info = tryClassFromNameString(nameString, name, nameSpace);
        if (info.klass) return info;
    }
    return {};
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
        if (object >= klass && object < klass + kClassStructSpan) return;
        if (!readableAddr(object)) return;
        if (read<uintptr_t>(object) != klass) return;
        if (read<uintptr_t>(object + kObjectMonitorOffset) != 0) return;
        if (validate && !validate(object)) return;
        result.push_back(object);
    });

    return result;
}

uintptr_t Scanner::findObject(
    const std::string &name,
    const std::string &nameSpace,
    const std::function<bool(uintptr_t)> &validate) const {
    std::vector<uintptr_t> objects = findObjects(name, nameSpace, validate);
    return objects.empty() ? 0 : objects.front();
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
