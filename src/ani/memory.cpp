/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"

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
    return patch.isValid() && patch.Modify();
}
#else
bool patchWithAsm(uintptr_t, const std::string &) {
    return false;
}
#endif

}
