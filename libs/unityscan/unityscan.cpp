/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "unityscan/unityscan.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace unityscan {
namespace {

constexpr size_t kChunkSize = 1u << 16;
constexpr size_t kMetadataChunkSize = 1u << 20;
constexpr size_t kMaxCStringLength = 1024;
constexpr uintptr_t kClassStructSpan = 0x1300;
constexpr uintptr_t kObjectMonitorOffset = 0x8;
constexpr uint8_t kIl2CppTypeClass = 0x12;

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

    uint32_t byvalWord = read<uint32_t>(klass + 0x28);
    uint32_t thisWord = read<uint32_t>(klass + 0x38);
    if (((byvalWord >> 16) & 0xFF) != kIl2CppTypeClass) return false;
    if (((thisWord >> 16) & 0xFF) != kIl2CppTypeClass) return false;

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
