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
#include "ani/async.h"
#include "unityscan/unityscan.h"

namespace KittyMemoryEx {
KittyMemoryMgr &mem();
MemoryPatch asmPatch(uintptr_t address, const std::string &code);
MemoryPatch hexPatch(uintptr_t address, const std::string &hex);
MemoryPatch bytesPatch(uintptr_t address, const void *data, size_t size);
bool patchWithAsm(uintptr_t address, const std::string &code);

ani::async::Task<MemoryPatch> asmPatchAsync(uintptr_t address, const std::string &code);
ani::async::Task<MemoryPatch> hexPatchAsync(uintptr_t address, const std::string &hex);
ani::async::Task<MemoryPatch> bytesPatchAsync(uintptr_t address, const void *data, size_t size);
ani::async::Task<bool> patchWithAsmAsync(uintptr_t address, const std::string &code);

ani::async::Task<std::vector<uintptr_t>> findBytesAllAsync(uintptr_t start, uintptr_t end,
                                                           const char *bytes,
                                                           const std::string &mask);
ani::async::Task<uintptr_t> findBytesFirstAsync(uintptr_t start, uintptr_t end,
                                                const char *bytes, const std::string &mask);
ani::async::Task<std::vector<uintptr_t>> findHexAllAsync(uintptr_t start, uintptr_t end,
                                                         const std::string &hex,
                                                         const std::string &mask);
ani::async::Task<uintptr_t> findHexFirstAsync(uintptr_t start, uintptr_t end,
                                              const std::string &hex, const std::string &mask);
ani::async::Task<std::vector<uintptr_t>> findIdaPatternAllAsync(uintptr_t start, uintptr_t end,
                                                                const std::string &pattern);
ani::async::Task<uintptr_t> findIdaPatternFirstAsync(uintptr_t start, uintptr_t end,
                                                     const std::string &pattern);
ani::async::Task<std::vector<uintptr_t>> findDataAllAsync(uintptr_t start, uintptr_t end,
                                                          const void *data, size_t size);
ani::async::Task<uintptr_t> findDataFirstAsync(uintptr_t start, uintptr_t end,
                                               const void *data, size_t size);
}

namespace ani::unity {
ani::async::Task<unityscan::ClassInfo> findClassAsync(const unityscan::Scanner &scanner,
                                                      const std::string &name,
                                                      const std::string &nameSpace = "");
ani::async::Task<std::vector<uintptr_t>> findObjectsAsync(
    const unityscan::Scanner &scanner, const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});
ani::async::Task<std::vector<uintptr_t>> findObjectsAsync(
    const unityscan::Scanner &scanner, uintptr_t klass,
    const std::function<bool(uintptr_t)> &validate = {});
ani::async::Task<uintptr_t> findObjectAsync(
    const unityscan::Scanner &scanner, const std::string &name,
    const std::string &nameSpace = "",
    const std::function<bool(uintptr_t)> &validate = {});
ani::async::Task<std::vector<uintptr_t>> findMetadataStringsAsync(
    const unityscan::Scanner &scanner, const std::string &name);
ani::async::Task<uintptr_t> findMethodAsync(const unityscan::Scanner &scanner,
                                            uintptr_t klass, const std::string &name,
                                            int argc = -1);
ani::async::Task<uintptr_t> findMethodAsync(const unityscan::Scanner &scanner,
                                            uintptr_t klass, const std::string &name,
                                            const std::vector<std::string> &paramTypes);
}
