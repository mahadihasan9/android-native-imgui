/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/memory.h"
#include "ani/internal.h"

#include <mutex>

#include <unistd.h>

namespace KittyMemoryEx {

#if defined(__aarch64__)
static constexpr MP_ASM_ARCH kAsmArch = MP_ASM_ARM64;
#elif defined(__arm__)
static constexpr MP_ASM_ARCH kAsmArch = MP_ASM_ARM32;
#elif defined(__x86_64__)
static constexpr MP_ASM_ARCH kAsmArch = MP_ASM_x86_64;
#else
static constexpr MP_ASM_ARCH kAsmArch = MP_ASM_x86;
#endif

KittyMemoryMgr &mem() {
    static KittyMemoryMgr manager;
    static std::once_flag once;
    std::call_once(once, [] {
        manager.initialize(getpid(), EK_MEM_OP_SYSCALL, true);
        ani::logMessage("KittyMemoryEx initialized for pid %d", getpid());
    });
    return manager;
}

#if !defined(kNO_KEYSTONE)
MemoryPatch asmPatch(uintptr_t address, const std::string &code) {
    return mem().memPatch.createWithAsm(address, kAsmArch, code);
}
#endif

MemoryPatch hexPatch(uintptr_t address, const std::string &hex) {
    return mem().memPatch.createWithHex(address, hex);
}

MemoryPatch bytesPatch(uintptr_t address, const void *data, size_t size) {
    return mem().memPatch.createWithBytes(address, data, size);
}

#if !defined(kNO_KEYSTONE)
bool patchWithAsm(uintptr_t address, const std::string &code) {
    MemoryPatch patch = asmPatch(address, code);
    bool ok = patch.isValid() && patch.Modify();
    ani::logMessage("patchWithAsm 0x%lx %s (%zu bytes)", static_cast<unsigned long>(address),
                    ok ? "applied" : "failed", patch.get_PatchSize());
    return ok;
}
#else
bool patchWithAsm(uintptr_t, const std::string &) {
    return false;
}
#endif

ani::async::Task<MemoryPatch> asmPatchAsync(uintptr_t address, const std::string &code) {
    return ani::async::run([address, code] {
        return asmPatch(address, code);
    });
}

ani::async::Task<MemoryPatch> hexPatchAsync(uintptr_t address, const std::string &hex) {
    return ani::async::run([address, hex] {
        return hexPatch(address, hex);
    });
}

ani::async::Task<MemoryPatch> bytesPatchAsync(uintptr_t address, const void *data, size_t size) {
    std::string bytes;
    if (data && size > 0) {
        bytes.assign(static_cast<const char *>(data), size);
    }
    return ani::async::run([address, bytes = std::move(bytes)] {
        return bytesPatch(address, bytes.data(), bytes.size());
    });
}

ani::async::Task<bool> patchWithAsmAsync(uintptr_t address, const std::string &code) {
    return ani::async::run([address, code] {
        return patchWithAsm(address, code);
    });
}

ani::async::Task<std::vector<uintptr_t>> findBytesAllAsync(uintptr_t start, uintptr_t end,
                                                           const char *bytes,
                                                           const std::string &mask) {
    std::string pattern;
    if (bytes && !mask.empty()) {
        pattern.assign(bytes, mask.size());
    }
    return ani::async::run([start, end, pattern = std::move(pattern), mask] {
        return mem().memScanner.findBytesAll(start, end, pattern.data(), mask);
    });
}

ani::async::Task<uintptr_t> findBytesFirstAsync(uintptr_t start, uintptr_t end,
                                                const char *bytes, const std::string &mask) {
    std::string pattern;
    if (bytes && !mask.empty()) {
        pattern.assign(bytes, mask.size());
    }
    return ani::async::run([start, end, pattern = std::move(pattern), mask] {
        return mem().memScanner.findBytesFirst(start, end, pattern.data(), mask);
    });
}

ani::async::Task<std::vector<uintptr_t>> findHexAllAsync(uintptr_t start, uintptr_t end,
                                                         const std::string &hex,
                                                         const std::string &mask) {
    return ani::async::run([start, end, hex, mask] {
        return mem().memScanner.findHexAll(start, end, hex, mask);
    });
}

ani::async::Task<uintptr_t> findHexFirstAsync(uintptr_t start, uintptr_t end,
                                              const std::string &hex, const std::string &mask) {
    return ani::async::run([start, end, hex, mask] {
        return mem().memScanner.findHexFirst(start, end, hex, mask);
    });
}

ani::async::Task<std::vector<uintptr_t>> findIdaPatternAllAsync(uintptr_t start, uintptr_t end,
                                                                const std::string &pattern) {
    return ani::async::run([start, end, pattern] {
        return mem().memScanner.findIdaPatternAll(start, end, pattern);
    });
}

ani::async::Task<uintptr_t> findIdaPatternFirstAsync(uintptr_t start, uintptr_t end,
                                                     const std::string &pattern) {
    return ani::async::run([start, end, pattern] {
        return mem().memScanner.findIdaPatternFirst(start, end, pattern);
    });
}

ani::async::Task<std::vector<uintptr_t>> findDataAllAsync(uintptr_t start, uintptr_t end,
                                                          const void *data, size_t size) {
    std::string bytes;
    if (data && size > 0) {
        bytes.assign(static_cast<const char *>(data), size);
    }
    return ani::async::run([start, end, bytes = std::move(bytes)] {
        return mem().memScanner.findDataAll(start, end, bytes.data(), bytes.size());
    });
}

ani::async::Task<uintptr_t> findDataFirstAsync(uintptr_t start, uintptr_t end,
                                               const void *data, size_t size) {
    std::string bytes;
    if (data && size > 0) {
        bytes.assign(static_cast<const char *>(data), size);
    }
    return ani::async::run([start, end, bytes = std::move(bytes)] {
        return mem().memScanner.findDataFirst(start, end, bytes.data(), bytes.size());
    });
}

}

namespace ani::unity {

ani::async::Task<unityscan::ClassInfo> findClassAsync(const unityscan::Scanner &scanner,
                                                      const std::string &name,
                                                      const std::string &nameSpace) {
    return ani::async::run([&scanner, name, nameSpace] {
        return scanner.findClass(name, nameSpace);
    });
}

ani::async::Task<std::vector<uintptr_t>> findObjectsAsync(
    const unityscan::Scanner &scanner, const std::string &name,
    const std::string &nameSpace, const std::function<bool(uintptr_t)> &validate) {
    return ani::async::run([&scanner, name, nameSpace, validate] {
        return scanner.findObjects(name, nameSpace, validate);
    });
}

ani::async::Task<std::vector<uintptr_t>> findObjectsAsync(
    const unityscan::Scanner &scanner, uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate) {
    return ani::async::run([&scanner, klass, validate] {
        return scanner.findObjects(klass, validate);
    });
}

ani::async::Task<uintptr_t> findObjectAsync(
    const unityscan::Scanner &scanner, const std::string &name,
    const std::string &nameSpace, const std::function<bool(uintptr_t)> &validate) {
    return ani::async::run([&scanner, name, nameSpace, validate] {
        return scanner.findObject(name, nameSpace, validate);
    });
}

ani::async::Task<std::vector<uintptr_t>> findMetadataStringsAsync(
    const unityscan::Scanner &scanner, const std::string &name) {
    return ani::async::run([&scanner, name] {
        return scanner.findMetadataStrings(name);
    });
}

ani::async::Task<uintptr_t> findMethodAsync(const unityscan::Scanner &scanner,
                                            uintptr_t klass, const std::string &name,
                                            int argc) {
    return ani::async::run([&scanner, klass, name, argc] {
        return scanner.findMethod(klass, name, argc);
    });
}

ani::async::Task<uintptr_t> findMethodAsync(const unityscan::Scanner &scanner,
                                            uintptr_t klass, const std::string &name,
                                            const std::vector<std::string> &paramTypes) {
    return ani::async::run([&scanner, klass, name, paramTypes] {
        return scanner.findMethod(klass, name, paramTypes);
    });
}

}
