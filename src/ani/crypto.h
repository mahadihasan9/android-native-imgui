/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <string>

namespace ani {

std::string base64Encode(const std::string &data);
std::string base64Decode(const std::string &data);
std::string chaCha20(const std::string &key, const std::string &nonce, const std::string &data);
std::string sha256(const std::string &data);
std::string randomBytes(size_t size);

}
