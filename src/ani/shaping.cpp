/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/shaping.h"
#include "imgui_internal.h"

#include "bidi/bidi.h"
#include "hb.h"
#include "hb-ot.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace ani {
namespace shape {

namespace {

struct FontEntry {
    const void *data;
    int dataSize;
    unsigned int faceIndex;
    float extraScale;
    hb_blob_t *blob;
    hb_face_t *face;
    hb_font_t *font;
    int hheaHeight;

    FontEntry()
        : data(nullptr), dataSize(0), faceIndex(0), extraScale(1.0f), blob(nullptr),
          face(nullptr), font(nullptr), hheaHeight(0) {}

    ~FontEntry() {
        if (font) {
            hb_font_destroy(font);
        }
        if (face) {
            hb_face_destroy(face);
        }
        if (blob) {
            hb_blob_destroy(blob);
        }
    }

    FontEntry(const FontEntry &) = delete;
    FontEntry &operator=(const FontEntry &) = delete;
};

struct PuaState {
    std::unordered_map<uint64_t, unsigned short> map;
    unsigned int next;

    PuaState() : next(0xE000) {}
};

struct Glyph {
    float xAdvance;
    float xOffset;
    float yOffset;
    unsigned int cluster;
    unsigned short pua;
};

struct Layout {
    std::vector<Glyph> glyphs;
    float width;

    Layout() : width(0.0f) {}
};

struct CacheKey {
    ImFont *font;
    float size;
    std::string text;

    CacheKey(ImFont *f, float s, const char *begin, const char *end)
        : font(f), size(s), text(begin, end) {}

    bool operator==(const CacheKey &other) const {
        return font == other.font && size == other.size && text == other.text;
    }
};

struct CacheKeyHash {
    size_t operator()(const CacheKey &key) const {
        uint32_t bits = 0;
        std::memcpy(&bits, &key.size, sizeof(bits));
        size_t h = std::hash<const void *>()(key.font);
        h ^= static_cast<size_t>(bits) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        size_t th = std::hash<std::string>()(key.text);
        h ^= th + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }
};

struct DecodedLine {
    std::vector<uint32_t> cps;
    std::vector<uint32_t> bytes;
};

std::unordered_map<uint64_t, std::unique_ptr<FontEntry>> g_fonts;
std::unordered_map<ImFont *, PuaState> g_pua;
std::unordered_map<CacheKey, std::unique_ptr<Layout>, CacheKeyHash> g_layouts;
Layout g_emptyLayout;

bool decodeOne(const unsigned char *p, size_t available, uint32_t *outCp, size_t *outLen) {
    if (available == 0) {
        return false;
    }
    unsigned char b = p[0];
    if (b < 0x80) {
        *outCp = b;
        *outLen = 1;
        return true;
    }
    int len = 0;
    uint32_t cp = 0;
    uint32_t minCp = 0;
    if (b >= 0xC2 && b <= 0xDF) {
        len = 2;
        cp = b & 0x1F;
        minCp = 0x80;
    } else if (b >= 0xE0 && b <= 0xEF) {
        len = 3;
        cp = b & 0x0F;
        minCp = 0x800;
    } else if (b >= 0xF0 && b <= 0xF4) {
        len = 4;
        cp = b & 0x07;
        minCp = 0x10000;
    } else {
        *outCp = 0xFFFD;
        *outLen = 1;
        return true;
    }
    if (available < static_cast<size_t>(len)) {
        *outCp = 0xFFFD;
        *outLen = available;
        return true;
    }
    for (int i = 1; i < len; ++i) {
        unsigned char c = p[i];
        if ((c & 0xC0) != 0x80) {
            *outCp = 0xFFFD;
            *outLen = static_cast<size_t>(i);
            return true;
        }
        cp = (cp << 6) | (c & 0x3F);
    }
    if (cp < minCp || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) {
        *outCp = 0xFFFD;
        *outLen = static_cast<size_t>(len);
        return true;
    }
    *outCp = cp;
    *outLen = static_cast<size_t>(len);
    return true;
}

void decodeLine(const char *begin, const char *end, DecodedLine &out) {
    out.cps.clear();
    out.bytes.clear();
    const unsigned char *base = reinterpret_cast<const unsigned char *>(begin);
    size_t length = static_cast<size_t>(end - begin);
    size_t pos = 0;
    while (pos < length) {
        uint32_t cp = 0;
        size_t len = 1;
        decodeOne(base + pos, length - pos, &cp, &len);
        out.bytes.push_back(static_cast<uint32_t>(pos));
        out.cps.push_back(cp);
        pos += len;
    }
    out.bytes.push_back(static_cast<uint32_t>(length));
}

size_t utf8CharBytes(const char *s, const char *end) {
    uint32_t cp = 0;
    size_t len = 1;
    decodeOne(reinterpret_cast<const unsigned char *>(s), static_cast<size_t>(end - s), &cp, &len);
    return len == 0 ? 1 : len;
}

bool isComplexCodepoint(uint32_t c) {
    if (c < 0x0300) {
        return false;
    }
    if (c <= 0x036F) {
        return true;
    }
    if (c >= 0x0590 && c <= 0x08FF) {
        return true;
    }
    if (c >= 0x0900 && c <= 0x0DFF) {
        return true;
    }
    if (c >= 0x0E00 && c <= 0x109F) {
        return true;
    }
    if (c >= 0x1100 && c <= 0x11FF) {
        return true;
    }
    if (c >= 0x1780 && c <= 0x18AF) {
        return true;
    }
    if (c >= 0x1A00 && c <= 0x1CFF) {
        return true;
    }
    if (c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069)) {
        return true;
    }
    if (c >= 0x20D0 && c <= 0x20FF) {
        return true;
    }
    if (c >= 0xFB1D && c <= 0xFDFF) {
        return true;
    }
    if (c >= 0xFE20 && c <= 0xFE2F) {
        return true;
    }
    if (c >= 0xFE70 && c <= 0xFEFF) {
        return true;
    }
    return false;
}

bool isBlank(uint32_t c) {
    return c == ' ' || c == '\t' || c == 0x3000;
}

bool isPunct(uint32_t c) {
    return c == '.' || c == ',' || c == ';' || c == '!' || c == '?' || c == '"' || c == 0x3001 ||
           c == 0x3002;
}

void resetState() {
    g_layouts.clear();
    g_pua.clear();
    g_fonts.clear();
}

FontEntry *ensureFontEntry(ImFont *font, int srcIdx) {
    if (!font || srcIdx < 0 || srcIdx >= font->Sources.Size) {
        return nullptr;
    }
    ImFontConfig *src = font->Sources[srcIdx];
    if (!src || !src->FontData || src->FontDataSize <= 0) {
        return nullptr;
    }
    uint64_t key = (static_cast<uint64_t>(reinterpret_cast<uintptr_t>(font)) << 8) |
                   static_cast<uint64_t>(srcIdx);
    auto it = g_fonts.find(key);
    if (it != g_fonts.end()) {
        FontEntry *entry = it->second.get();
        if (entry->data == src->FontData && entry->dataSize == src->FontDataSize &&
            entry->faceIndex == src->FontNo && entry->extraScale == src->ExtraSizeScale) {
            return entry;
        }
        resetState();
    }

    std::unique_ptr<FontEntry> entry(new FontEntry());
    entry->data = src->FontData;
    entry->dataSize = src->FontDataSize;
    entry->faceIndex = static_cast<unsigned int>(src->FontNo);
    entry->extraScale = src->ExtraSizeScale;
    entry->blob = hb_blob_create(static_cast<const char *>(src->FontData), src->FontDataSize,
                                 HB_MEMORY_MODE_READONLY, nullptr, nullptr);
    if (!entry->blob) {
        return nullptr;
    }
    entry->face = hb_face_create(entry->blob, entry->faceIndex);
    if (!entry->face) {
        return nullptr;
    }
    entry->font = hb_font_create(entry->face);
    if (!entry->font) {
        return nullptr;
    }
    hb_ot_font_set_funcs(entry->font);
    unsigned int upem = hb_face_get_upem(entry->face);
    if (upem == 0) {
        upem = 1000;
    }
    hb_font_set_scale(entry->font, static_cast<int>(upem), static_cast<int>(upem));

    entry->hheaHeight = static_cast<int>(upem);
    hb_blob_t *hhea = hb_face_reference_table(entry->face, HB_TAG('h', 'h', 'e', 'a'));
    if (hhea) {
        unsigned int hlen = 0;
        const unsigned char *hdata =
            reinterpret_cast<const unsigned char *>(hb_blob_get_data(hhea, &hlen));
        if (hdata && hlen >= 10) {
            int asc = static_cast<int16_t>((static_cast<unsigned int>(hdata[4]) << 8) | hdata[5]);
            int desc = static_cast<int16_t>((static_cast<unsigned int>(hdata[6]) << 8) | hdata[7]);
            if (asc - desc > 0) {
                entry->hheaHeight = asc - desc;
            }
        }
        hb_blob_destroy(hhea);
    }

    FontEntry *raw = entry.get();
    g_fonts.emplace(key, std::move(entry));
    return raw;
}

float fontLineHeight(ImFont *font, float size, ImFontBaked *baked) {
    float lineHeight = size;
    if (font && baked && font->Sources.Size > 0 && font->Sources[0] &&
        font->Sources[0]->ExtraSizeScale > 1.0f) {
        lineHeight = std::max(size, baked->Ascent - baked->Descent);
    }
    return lineHeight;
}

float sourcePixelPerUnit(ImFont *font, int srcIdx, const FontEntry *entry, ImFontBaked *baked) {
    ImFontConfig *src = font->Sources[srcIdx];
    float scale = 1.0f / static_cast<float>(entry->hheaHeight);
    float refSize = font->Sources[0]->SizePixels;
    if (src->MergeMode && src->SizePixels != 0.0f && refSize != 0.0f) {
        scale *= src->SizePixels / refSize;
    }
    scale *= src->ExtraSizeScale;
    return scale * baked->Size;
}

unsigned short ensurePua(ImFont *font, int srcIdx, uint32_t gid) {
    if (gid == 0 || gid > 0xFFFF) {
        return 0;
    }
    PuaState &state = g_pua[font];
    uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(srcIdx)) << 32) | gid;
    auto it = state.map.find(key);
    if (it != state.map.end()) {
        return it->second;
    }
    if (state.next > 0xF8FF) {
        return 0;
    }
    unsigned short pua = static_cast<unsigned short>(state.next++);
    state.map.emplace(key, pua);
    font->AddRemapCodepointToGlyphIndex(static_cast<ImWchar>(pua), srcIdx,
                                        static_cast<int>(gid));
    return pua;
}

bool scriptIsStrong(hb_script_t script) {
    return script != HB_SCRIPT_COMMON && script != HB_SCRIPT_INHERITED &&
           script != HB_SCRIPT_UNKNOWN && script != HB_SCRIPT_INVALID;
}

int chooseSourceForRange(ImFont *font, const std::vector<uint32_t> &cps, size_t beginCp,
                         size_t endCp) {
    int best = -1;
    int bestCount = -1;
    for (int srcIdx = 0; srcIdx < font->Sources.Size; ++srcIdx) {
        FontEntry *entry = ensureFontEntry(font, srcIdx);
        if (!entry || !entry->font) {
            continue;
        }
        int covered = 0;
        for (size_t i = beginCp; i < endCp; ++i) {
            hb_codepoint_t gid = 0;
            if (hb_font_get_nominal_glyph(entry->font, cps[i], &gid) && gid != 0) {
                ++covered;
            }
        }
        if (covered > bestCount) {
            bestCount = covered;
            best = srcIdx;
        }
    }
    if (best < 0 && font->Sources.Size > 0) {
        best = 0;
    }
    return best;
}

void shapeChunk(ImFont *font, int srcIdx, FontEntry *entry, float pxPerUnit, float metricScale,
                const char *line, int lineLen, uint32_t chunkStart, uint32_t chunkEnd, bool rtl,
                hb_script_t script, Layout &layout) {
    hb_buffer_t *buffer = hb_buffer_create();
    if (!buffer) {
        return;
    }
    hb_buffer_add_utf8(buffer, line, lineLen, chunkStart, static_cast<int>(chunkEnd - chunkStart));
    hb_buffer_guess_segment_properties(buffer);
    hb_buffer_set_direction(buffer, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    if (script != HB_SCRIPT_INVALID) {
        hb_buffer_set_script(buffer, script);
    }
    hb_shape(entry->font, buffer, nullptr, 0);
    unsigned int count = 0;
    hb_glyph_info_t *infos = hb_buffer_get_glyph_infos(buffer, &count);
    hb_glyph_position_t *positions = hb_buffer_get_glyph_positions(buffer, &count);
    float scale = pxPerUnit * metricScale;
    for (unsigned int i = 0; i < count; ++i) {
        Glyph glyph;
        glyph.xAdvance = static_cast<float>(positions[i].x_advance) * scale;
        glyph.xOffset = static_cast<float>(positions[i].x_offset) * scale;
        glyph.yOffset = static_cast<float>(positions[i].y_offset) * scale;
        glyph.cluster = infos[i].cluster;
        glyph.pua = ensurePua(font, srcIdx, infos[i].codepoint);
        layout.glyphs.push_back(glyph);
        layout.width += glyph.xAdvance;
    }
    hb_buffer_destroy(buffer);
}

std::unique_ptr<Layout> buildLayout(ImFont *font, float size, const char *begin, const char *end) {
    std::unique_ptr<Layout> layout(new Layout());
    if (!font || !font->Sources.Size || end <= begin) {
        return layout;
    }
    ImFontBaked *baked = font->GetFontBaked(size);
    if (!baked) {
        return layout;
    }
    DecodedLine decoded;
    decodeLine(begin, end, decoded);
    if (decoded.cps.empty()) {
        return layout;
    }

    hb_unicode_funcs_t *unicode = hb_unicode_funcs_get_default();
    bidi::BidiObject bidiObject;
    bidiObject.setText(std::string_view(begin, static_cast<size_t>(end - begin)));
    const bidi::AnalysisResult &analysis = bidiObject.result();
    float metricScale = (baked->Size > 0.0f) ? (size / baked->Size) : 1.0f;

    std::vector<bidi::Run> fallbackRuns;
    if (analysis.runs.empty()) {
        bidi::Run run;
        run.logicalStart = 0;
        run.logicalLength = decoded.cps.size();
        run.level = 0;
        run.direction = bidi::Direction::LTR;
        run.containsInvisible = false;
        fallbackRuns.push_back(run);
    }
    const std::vector<bidi::Run> &runs = analysis.runs.empty() ? fallbackRuns : analysis.runs;
    size_t cpCount = decoded.cps.size();
    for (size_t runIndex = 0; runIndex < runs.size(); ++runIndex) {
        const bidi::Run &run = runs[runIndex];
        if (run.logicalLength == 0 || run.logicalStart >= cpCount) {
            continue;
        }
        size_t runStart = run.logicalStart;
        size_t runLen = std::min(run.logicalLength, cpCount - runStart);
        if (runLen == 0) {
            continue;
        }
        bool rtl = (run.level & 1) != 0 || run.direction == bidi::Direction::RTL;
        std::vector<hb_script_t> effective(runLen, HB_SCRIPT_INVALID);
        std::vector<hb_script_t> strong(runLen, HB_SCRIPT_INVALID);
        for (size_t i = 0; i < runLen; ++i) {
            hb_script_t script = hb_unicode_script(unicode, decoded.cps[runStart + i]);
            if (scriptIsStrong(script)) {
                strong[i] = script;
                effective[i] = script;
            }
        }
        hb_script_t previous = HB_SCRIPT_INVALID;
        for (size_t i = 0; i < runLen; ++i) {
            if (strong[i] != HB_SCRIPT_INVALID) {
                previous = strong[i];
            } else if (previous != HB_SCRIPT_INVALID) {
                effective[i] = previous;
            }
        }
        hb_script_t nextScript = HB_SCRIPT_COMMON;
        for (size_t i = runLen; i > 0; --i) {
            size_t index = i - 1;
            if (strong[index] != HB_SCRIPT_INVALID) {
                nextScript = strong[index];
            } else if (effective[index] == HB_SCRIPT_INVALID) {
                effective[index] = nextScript;
            }
        }

        struct Chunk {
            size_t cpBegin;
            size_t cpEnd;
            hb_script_t script;
        };
        std::vector<Chunk> chunks;
        size_t chunkBegin = 0;
        for (size_t i = 1; i <= runLen; ++i) {
            if (i == runLen || effective[i] != effective[chunkBegin]) {
                Chunk chunk;
                chunk.cpBegin = chunkBegin;
                chunk.cpEnd = i;
                chunk.script = effective[chunkBegin];
                chunks.push_back(chunk);
                chunkBegin = i;
            }
        }

        for (size_t order = 0; order < chunks.size(); ++order) {
            size_t chunkIndex = rtl ? (chunks.size() - 1 - order) : order;
            const Chunk &chunk = chunks[chunkIndex];
            size_t absBegin = runStart + chunk.cpBegin;
            size_t absEnd = runStart + chunk.cpEnd;
            uint32_t chunkStart = decoded.bytes[absBegin];
            uint32_t chunkEnd = decoded.bytes[absEnd];
            if (chunkEnd <= chunkStart) {
                continue;
            }
            int srcIdx = chooseSourceForRange(font, decoded.cps, absBegin, absEnd);
            FontEntry *entry = ensureFontEntry(font, srcIdx);
            if (!entry || !entry->font) {
                continue;
            }
            float pxPerUnit = sourcePixelPerUnit(font, srcIdx, entry, baked);
            shapeChunk(font, srcIdx, entry, pxPerUnit, metricScale, begin,
                       static_cast<int>(end - begin), chunkStart, chunkEnd, rtl, chunk.script,
                       *layout);
        }
    }
    return layout;
}

const Layout *getLayout(ImFont *font, float size, const char *begin, const char *end) {
    if (!font || end <= begin) {
        return &g_emptyLayout;
    }
    CacheKey lookup(font, size, begin, end);
    auto found = g_layouts.find(lookup);
    if (found != g_layouts.end()) {
        return found->second.get();
    }
    if (g_layouts.size() >= 2048) {
        g_layouts.clear();
    }
    std::unique_ptr<Layout> layout = buildLayout(font, size, begin, end);
    const Layout *raw = layout.get();
    g_layouts.emplace(std::move(lookup), std::move(layout));
    return raw;
}

const char *shapedWrapPointer(ImFont *font, float size, const char *text, const char *text_end,
                              float wrap_width, ImDrawTextFlags flags) {
    if (wrap_width <= 0.0f || text >= text_end) {
        return text_end;
    }
    const char *newline = static_cast<const char *>(ImMemchr(text, '\n', text_end - text));
    const char *lineEnd = newline ? newline : text_end;
    if (lineEnd <= text) {
        return lineEnd;
    }
    float fullWidth = getLayout(font, size, text, lineEnd)->width;
    if (fullWidth <= wrap_width) {
        return lineEnd;
    }

    std::vector<const char *> candidates;
    int prevType = -1;
    const char *p = text;
    while (p < lineEnd) {
        const char *next = p + utf8CharBytes(p, lineEnd);
        uint32_t cp = 0;
        size_t len = 1;
        decodeOne(reinterpret_cast<const unsigned char *>(p), static_cast<size_t>(next - p), &cp,
                  &len);
        int type = isBlank(cp) ? 0 : (isPunct(cp) ? 1 : 2);
        if (type == 0 && prevType > 0 && p > text) {
            candidates.push_back(p);
        }
        if (prevType == 1 && type != 1 && !(cp >= '0' && cp <= '9') && p > text) {
            candidates.push_back(p);
        }
        prevType = type;
        p = next;
    }

    const char *best = nullptr;
    for (const char *candidate : candidates) {
        if (candidate <= text) {
            continue;
        }
        float width = getLayout(font, size, text, candidate)->width;
        if (width <= wrap_width) {
            best = candidate;
        } else {
            break;
        }
    }
    if (best) {
        return best;
    }

    const char *lastFit = nullptr;
    p = text;
    while (p < lineEnd) {
        const char *next = p + utf8CharBytes(p, lineEnd);
        float width = getLayout(font, size, text, next)->width;
        if (width <= wrap_width) {
            lastFit = next;
            p = next;
        } else {
            break;
        }
    }
    if (lastFit && lastFit > text) {
        return lastFit;
    }
    const char *first = text + utf8CharBytes(text, lineEnd);
    return first <= lineEnd ? first : lineEnd;
}

void appendQuad(ImDrawVert *&vtxWrite, ImDrawIdx *&idxWrite, unsigned int &vtxIndex,
                const ImFontGlyph *glyph, float xOrigin, float yOrigin, float xOffset,
                float yOffset, float scale, ImU32 col, ImU32 colUntinted,
                const ImVec4 &clipRect, bool cpuFineClip) {
    float x1 = xOrigin + xOffset + glyph->X0 * scale;
    float x2 = xOrigin + xOffset + glyph->X1 * scale;
    float y1 = yOrigin - yOffset + glyph->Y0 * scale;
    float y2 = yOrigin - yOffset + glyph->Y1 * scale;
    if (!(x1 <= clipRect.z && x2 >= clipRect.x)) {
        return;
    }
    float u1 = glyph->U0;
    float v1 = glyph->V0;
    float u2 = glyph->U1;
    float v2 = glyph->V1;
    if (cpuFineClip) {
        if (x1 < clipRect.x) {
            u1 = u1 + (1.0f - (x2 - clipRect.x) / (x2 - x1)) * (u2 - u1);
            x1 = clipRect.x;
        }
        if (y1 < clipRect.y) {
            v1 = v1 + (1.0f - (y2 - clipRect.y) / (y2 - y1)) * (v2 - v1);
            y1 = clipRect.y;
        }
        if (x2 > clipRect.z) {
            u2 = u1 + ((clipRect.z - x1) / (x2 - x1)) * (u2 - u1);
            x2 = clipRect.z;
        }
        if (y2 > clipRect.w) {
            v2 = v1 + ((clipRect.w - y1) / (y2 - y1)) * (v2 - v1);
            y2 = clipRect.w;
        }
        if (y1 >= y2) {
            return;
        }
    }
    ImU32 glyphCol = glyph->Colored ? colUntinted : col;
    vtxWrite[0].pos.x = x1;
    vtxWrite[0].pos.y = y1;
    vtxWrite[0].col = glyphCol;
    vtxWrite[0].uv.x = u1;
    vtxWrite[0].uv.y = v1;
    vtxWrite[1].pos.x = x2;
    vtxWrite[1].pos.y = y1;
    vtxWrite[1].col = glyphCol;
    vtxWrite[1].uv.x = u2;
    vtxWrite[1].uv.y = v1;
    vtxWrite[2].pos.x = x2;
    vtxWrite[2].pos.y = y2;
    vtxWrite[2].col = glyphCol;
    vtxWrite[2].uv.x = u2;
    vtxWrite[2].uv.y = v2;
    vtxWrite[3].pos.x = x1;
    vtxWrite[3].pos.y = y2;
    vtxWrite[3].col = glyphCol;
    vtxWrite[3].uv.x = u1;
    vtxWrite[3].uv.y = v2;
    idxWrite[0] = static_cast<ImDrawIdx>(vtxIndex);
    idxWrite[1] = static_cast<ImDrawIdx>(vtxIndex + 1);
    idxWrite[2] = static_cast<ImDrawIdx>(vtxIndex + 2);
    idxWrite[3] = static_cast<ImDrawIdx>(vtxIndex);
    idxWrite[4] = static_cast<ImDrawIdx>(vtxIndex + 2);
    idxWrite[5] = static_cast<ImDrawIdx>(vtxIndex + 3);
    vtxWrite += 4;
    vtxIndex += 4;
    idxWrite += 6;
}

} // namespace

bool hasText(const char *text, const char *text_end) {
    if (!text) {
        return false;
    }
    if (!text_end) {
        text_end = text + ImStrlen(text);
    }
    const unsigned char *p = reinterpret_cast<const unsigned char *>(text);
    const unsigned char *end = reinterpret_cast<const unsigned char *>(text_end);
    while (p < end) {
        uint32_t cp = 0;
        size_t len = 1;
        decodeOne(p, static_cast<size_t>(end - p), &cp, &len);
        if (isComplexCodepoint(cp)) {
            return true;
        }
        p += len;
    }
    return false;
}

void reset() {
    resetState();
}

bool calcWordWrap(const char *text, const char *text_end, float wrap_width,
                  ImDrawTextFlags flags, ImFont *font, float size, const char **out_pos) {
    if (!text || !out_pos || wrap_width <= 0.0f) {
        return false;
    }
    if (!text_end) {
        text_end = text + ImStrlen(text);
    }
    if (!hasText(text, text_end)) {
        return false;
    }
    *out_pos = shapedWrapPointer(font, size, text, text_end, wrap_width, flags);
    return true;
}

bool calcTextSize(float size, float max_width, float wrap_width, const char *text_begin,
                  const char *text_end_display, const char *text_end, const char **out_remaining,
                  ImVec2 *out_offset, ImDrawTextFlags flags, ImFont *font, ImVec2 *out_size) {
    if (!font || !out_size || !text_begin) {
        return false;
    }
    if (!text_end) {
        text_end = text_begin + ImStrlen(text_begin);
    }
    if (!text_end_display) {
        text_end_display = text_end;
    }
    if (!hasText(text_begin, text_end_display)) {
        return false;
    }

    ImFontBaked *baked = font->GetFontBaked(size);
    const float lineHeight = fontLineHeight(font, size, baked);
    float completedHeight = 0.0f;
    float lineWidth = 0.0f;
    float maxLineWidth = 0.0f;
    const char *s = text_begin;

    while (s < text_end_display) {
        const char *newline =
            static_cast<const char *>(ImMemchr(s, '\n', text_end_display - s));
        const char *limit = newline ? newline : text_end_display;
        bool wrapHit = false;
        if (wrap_width > 0.0f) {
            const char *wrapPos = shapedWrapPointer(font, size, s, text_end, wrap_width - lineWidth, flags);
            if (wrapPos < limit) {
                limit = wrapPos;
                wrapHit = true;
            }
        }
        if (limit > s) {
            float segmentWidth = getLayout(font, size, s, limit)->width;
            if (max_width < FLT_MAX && lineWidth + segmentWidth >= max_width) {
                const char *p = s;
                const char *best = s;
                float bestWidth = 0.0f;
                while (p < limit) {
                    const char *next = p + utf8CharBytes(p, limit);
                    float width = getLayout(font, size, s, next)->width;
                    if (lineWidth + width >= max_width) {
                        break;
                    }
                    best = next;
                    bestWidth = width;
                    p = next;
                }
                lineWidth += bestWidth;
                if (lineWidth > maxLineWidth) {
                    maxLineWidth = lineWidth;
                }
                s = best;
                break;
            }
            lineWidth += segmentWidth;
            if (lineWidth > maxLineWidth) {
                maxLineWidth = lineWidth;
            }
            s = limit;
        }
        if (s >= text_end_display) {
            break;
        }
        if (*s == '\n') {
            if (lineWidth > maxLineWidth) {
                maxLineWidth = lineWidth;
            }
            completedHeight += lineHeight;
            lineWidth = 0.0f;
            ++s;
            if (flags & ImDrawTextFlags_StopOnNewLine) {
                break;
            }
            continue;
        }
        if (wrap_width > 0.0f && wrapHit && s == limit) {
            if (lineWidth > maxLineWidth) {
                maxLineWidth = lineWidth;
            }
            completedHeight += lineHeight;
            lineWidth = 0.0f;
            const char *next = ImTextCalcWordWrapNextLineStart(s, text_end, flags);
            if (next <= s) {
                next = s + utf8CharBytes(s, text_end_display);
            }
            s = next;
            if (flags & ImDrawTextFlags_StopOnNewLine) {
                break;
            }
            continue;
        }
        if (limit == s) {
            s += utf8CharBytes(s, text_end_display);
        }
    }

    if (lineWidth > maxLineWidth) {
        maxLineWidth = lineWidth;
    }
    if (out_offset) {
        *out_offset = ImVec2(lineWidth, completedHeight + lineHeight);
    }
    float totalHeight = completedHeight;
    if (lineWidth > 0.0f || completedHeight == 0.0f) {
        totalHeight += lineHeight;
    }
    *out_size = ImVec2(maxLineWidth, totalHeight);
    if (out_remaining) {
        *out_remaining = s;
    }
    return true;
}

bool renderText(ImDrawList *draw_list, float size, const ImVec2 &pos, ImU32 col,
                const ImVec4 &clip_rect, const char *text_begin, const char *text_end,
                float wrap_width, ImDrawTextFlags flags, ImFont *font) {
    if (!draw_list || !font || !text_begin) {
        return false;
    }
    if (!text_end) {
        text_end = text_begin + ImStrlen(text_begin);
    }
    if (!hasText(text_begin, text_end)) {
        return false;
    }
    ImFontBaked *baked = font->GetFontBaked(size);
    if (!baked) {
        return false;
    }
    const float scale = size / baked->Size;
    const float lineHeight = fontLineHeight(font, size, baked);
    const bool wordWrapEnabled = wrap_width > 0.0f;
    ImDrawTextFlags renderFlags = flags | draw_list->Flags;

    for (;;) {
        float x = pos.x;
        float y = pos.y;
        if (y > clip_rect.w) {
            return true;
        }
        if ((renderFlags & ImDrawFlags_TextNoPixelSnap) == 0) {
            x = IM_TRUNC(x);
            y = IM_TRUNC(y);
        }
        const float originX = x;
        const char *s = text_begin;
        if (y + lineHeight < clip_rect.y) {
            while (y + lineHeight < clip_rect.y && s < text_end) {
                const char *lineEnd =
                    static_cast<const char *>(ImMemchr(s, '\n', text_end - s));
                if (wordWrapEnabled) {
                    s = shapedWrapPointer(font, size, s, lineEnd ? lineEnd : text_end, wrap_width,
                                          renderFlags);
                    s = ImTextCalcWordWrapNextLineStart(s, text_end, renderFlags);
                } else {
                    s = lineEnd ? lineEnd + 1 : text_end;
                }
                y += lineHeight;
            }
        }
        if (text_end - s > 10000 && !wordWrapEnabled) {
            const char *sEnd = s;
            float yEnd = y;
            while (yEnd < clip_rect.w && sEnd < text_end) {
                sEnd = static_cast<const char *>(ImMemchr(sEnd, '\n', text_end - sEnd));
                sEnd = sEnd ? sEnd + 1 : text_end;
                yEnd += lineHeight;
            }
            text_end = sEnd;
        }
        if (s == text_end) {
            return true;
        }

        const int bytesLeft = static_cast<int>(text_end - s);
        const int vtxCountMax = bytesLeft * 8 + 64;
        const int idxCountMax = bytesLeft * 12 + 96;
        const int idxExpectedSize = draw_list->IdxBuffer.Size + idxCountMax;
        draw_list->PrimReserve(idxCountMax, vtxCountMax);
        ImDrawVert *vtxWrite = draw_list->_VtxWritePtr;
        ImDrawIdx *idxWrite = draw_list->_IdxWritePtr;
        unsigned int vtxIndex = draw_list->_VtxCurrentIdx;
        const int cmdCount = draw_list->CmdBuffer.Size;
        const bool cpuFineClip = (renderFlags & ImDrawTextFlags_CpuFineClip) != 0;
        const ImU32 colUntinted = col | ~IM_COL32_A_MASK;
        const char *wordWrapEol = nullptr;
        bool retry = false;

        while (s < text_end) {
            if (wordWrapEnabled) {
                if (!wordWrapEol) {
                    wordWrapEol = shapedWrapPointer(font, size, s, text_end,
                                                    wrap_width - (x - originX), renderFlags);
                }
                if (s >= wordWrapEol) {
                    x = originX;
                    y += lineHeight;
                    if (y > clip_rect.w) {
                        break;
                    }
                    wordWrapEol = nullptr;
                    s = ImTextCalcWordWrapNextLineStart(s, text_end, renderFlags);
                    continue;
                }
            }

            const char *segmentEnd = text_end;
            if (wordWrapEol && wordWrapEol < segmentEnd) {
                segmentEnd = wordWrapEol;
            }
            const char *newline =
                static_cast<const char *>(ImMemchr(s, '\n', segmentEnd - s));
            if (newline) {
                segmentEnd = newline;
            }

            if (segmentEnd > s) {
                const Layout *layout = getLayout(font, size, s, segmentEnd);
                float penX = x;
                for (size_t i = 0; i < layout->glyphs.size(); ++i) {
                    const Glyph &g = layout->glyphs[i];
                    const ImFontGlyph *glyph = nullptr;
                    if (g.pua) {
                        glyph = baked->FindGlyph(static_cast<ImWchar>(g.pua));
                    } else {
                        glyph = baked->FindGlyph(font->FallbackChar);
                    }
                    if (glyph && glyph->Visible) {
                        appendQuad(vtxWrite, idxWrite, vtxIndex, glyph, penX, y, g.xOffset,
                                   g.yOffset, scale, col, colUntinted, clip_rect, cpuFineClip);
                    }
                    penX += g.xAdvance;
                }
                x = penX;
                s = segmentEnd;
            }

            if (s >= text_end) {
                break;
            }
            if (*s == '\n') {
                x = originX;
                y += lineHeight;
                ++s;
                wordWrapEol = nullptr;
                if (y > clip_rect.w) {
                    break;
                }
                continue;
            }
            if (wordWrapEol && s >= wordWrapEol) {
                continue;
            }
            s += utf8CharBytes(s, text_end);
        }

        if (cmdCount != draw_list->CmdBuffer.Size) {
            IM_ASSERT(draw_list->CmdBuffer[draw_list->CmdBuffer.Size - 1].ElemCount == 0);
            draw_list->CmdBuffer.pop_back();
            draw_list->PrimUnreserve(idxCountMax, vtxCountMax);
            draw_list->AddDrawCmd();
            retry = true;
        }
        if (retry) {
            continue;
        }
        draw_list->VtxBuffer.Size = static_cast<int>(vtxWrite - draw_list->VtxBuffer.Data);
        draw_list->IdxBuffer.Size = static_cast<int>(idxWrite - draw_list->IdxBuffer.Data);
        draw_list->CmdBuffer[draw_list->CmdBuffer.Size - 1].ElemCount -=
            (idxExpectedSize - draw_list->IdxBuffer.Size);
        draw_list->_VtxWritePtr = vtxWrite;
        draw_list->_IdxWritePtr = idxWrite;
        draw_list->_VtxCurrentIdx = vtxIndex;
        return true;
    }
}

}
}
