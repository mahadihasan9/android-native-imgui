/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <string>

#include <nlohmann/json.hpp>

void saveConfig(const nlohmann::json &data, bool encrypted = false);
nlohmann::json loadConfig();
std::string configPath();
