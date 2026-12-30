/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace ani {

void saveConfig(const nlohmann::json &data, bool encrypted = false);
void saveConfig(const nlohmann::json &data, const char *path, const char *password);
void saveConfig(const nlohmann::json &data, const std::string &path,
                const char *password);
nlohmann::json loadConfig(const char *password = nullptr,
                          const std::string &path = std::string());
std::string configPath();

}
