/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include "imgui.h"

namespace ani {
namespace shape {

bool calcTextSize(float size, float max_width, float wrap_width, const char *text_begin,
                  const char *text_end_display, const char *text_end, const char **out_remaining,
                  ImVec2 *out_offset, ImDrawTextFlags flags, ImFont *font, ImVec2 *out_size);
bool calcWordWrap(const char *text, const char *text_end, float wrap_width,
                  ImDrawTextFlags flags, ImFont *font, float size, const char **out_pos);
bool renderText(ImDrawList *draw_list, float size, const ImVec2 &pos, ImU32 col,
                const ImVec4 &clip_rect, const char *text_begin, const char *text_end,
                float wrap_width, ImDrawTextFlags flags, ImFont *font);
void reset();

bool hasText(const char *text, const char *text_end);

}
}
