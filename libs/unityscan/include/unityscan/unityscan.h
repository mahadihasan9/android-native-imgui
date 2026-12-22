/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "KittyMemoryEx/KittyMemoryMgr.hpp"

namespace unityscan {

struct ClassInfo {
    uintptr_t klass = 0;
    uintptr_t image = 0;
    uintptr_t parent = 0;
    uintptr_t staticFields = 0;
    uint32_t instanceSize = 0;
    std::string parentName;
    std::string name;
    std::string nameSpace;
};

class Scanner {
public:
    Scanner(const KittyMemoryMgr &memory, pid_t pid);

    bool valid() const;
    pid_t pid() const;
    void refresh();

    ClassInfo findClass(const std::string &name,
                        const std::string &nameSpace = "") const;

    std::vector<uintptr_t> findObjects(
        const std::string &name,
        const std::string &nameSpace = "",
        const std::function<bool(uintptr_t)> &validate = {}) const;

    std::vector<uintptr_t> findObjects(
        uintptr_t klass,
        const std::function<bool(uintptr_t)> &validate = {}) const;

    uintptr_t findObject(
        const std::string &name,
        const std::string &nameSpace = "",
        const std::function<bool(uintptr_t)> &validate = {}) const;

    std::vector<uintptr_t> findMetadataStrings(const std::string &name) const;

    template <class T>
    bool readValue(uintptr_t address, T &value) const {
        return readBytes(address, &value, sizeof(T));
    }

    template <class T>
    T read(uintptr_t address, T fallback = T{}) const {
        T value{};
        if (!readBytes(address, &value, sizeof(T))) return fallback;
        return value;
    }

    template <class T>
    bool write(uintptr_t address, const T &value) const {
        return memory_.writeMem(address, const_cast<T *>(&value), sizeof(T)) == sizeof(T);
    }

    bool readableAddr(uintptr_t address) const;

private:
    const KittyMemoryMgr &memory_;
    pid_t pid_ = 0;
    std::vector<KittyMemoryEx::ProcMap> maps_;

    bool readBytes(uintptr_t address, void *buffer, size_t length) const;
    std::string readCString(uintptr_t address) const;
    void forEachQword(uintptr_t target, const std::function<void(uintptr_t)> &onHit) const;
    ClassInfo tryClassFromNameString(uintptr_t nameString,
                                     const std::string &name,
                                     const std::string &nameSpace) const;
};

ClassInfo findClass(const KittyMemoryMgr &memory, pid_t pid,
                    const std::string &name,
                    const std::string &nameSpace = "");

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});

std::vector<uintptr_t> findObjects(
    const KittyMemoryMgr &memory, pid_t pid,
    uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate = {});

uintptr_t findObject(
    const KittyMemoryMgr &memory, pid_t pid,
    const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});

}
