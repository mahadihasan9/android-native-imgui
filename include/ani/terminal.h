/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <string>

namespace ani {

std::string readTerminal();
bool readTerminal(std::string &line);
void writeTerminal(const std::string &text);
void writeTerminal(const char *text);

}
