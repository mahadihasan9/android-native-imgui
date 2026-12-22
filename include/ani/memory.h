/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <cstdint>
#include <string>

#include "KittyMemoryEx/KittyMemoryMgr.hpp"
#include "unityscan/unityscan.h"

namespace KittyMemoryEx {
KittyMemoryMgr &mem();
MemoryPatch asmPatch(uintptr_t address, const std::string &code);
MemoryPatch hexPatch(uintptr_t address, const std::string &hex);
MemoryPatch bytesPatch(uintptr_t address, const void *data, size_t size);
bool patchWithAsm(uintptr_t address, const std::string &code);
}
