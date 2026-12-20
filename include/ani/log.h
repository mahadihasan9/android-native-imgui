/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

void LOGI(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGW(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGE(const char *format, ...) __attribute__((format(printf, 1, 2)));
void LOGD(const char *format, ...) __attribute__((format(printf, 1, 2)));
