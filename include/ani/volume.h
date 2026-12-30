/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

namespace ani {

constexpr int kMinVolume = 1;
constexpr int kMaxVolume = 100;

int getVolume();
bool setVolume(int volume);

}
