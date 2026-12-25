/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/font.h"
#include "ani/internal.h"
#include "ani/shaping.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include <dirent.h>
#include <unistd.h>

namespace ani {
namespace font {

struct Alias {
    const char *name;
    const char *file;
    int face;
};

static const Alias kAliases[] = {
    {"latin", "NotoSans-Regular.ttf", 0},
    {"cyrillic", "NotoSans-Regular.ttf", 0},
    {"russian", "NotoSans-Regular.ttf", 0},
    {"turkish", "NotoSans-Regular.ttf", 0},
    {"bangla", "NotoSansBengali-Regular.ttf", 0},
    {"bengali", "NotoSansBengali-Regular.ttf", 0},
    {"hindi", "NotoSansDevanagari-Regular.ttf", 0},
    {"devanagari", "NotoSansDevanagari-Regular.ttf", 0},
    {"arabic", "NotoSansArabic-Regular.ttf", 0},
    {"urdu", "NotoNastaliqUrdu-Regular.ttf", 0},
    {"cjk", "NotoSansCJK-Regular.ttc", 0},
    {"japanese", "NotoSansCJK-Regular.ttc", 0},
    {"korean", "NotoSansCJK-Regular.ttc", 1},
    {"chinese", "NotoSansCJK-Regular.ttc", 2},
};

static std::map<std::string, ImFont *> s_fonts;
static std::map<std::string, std::string> s_font_list;
static bool s_font_list_loaded = false;
static ImGuiContext *s_context = nullptr;
static bool s_initialized = false;

static const float kReferenceHheaRatio = 1.362f;
static const float kScaleThreshold = 1.6f;

static std::string lowerText(const std::string &value) {
    std::string out;
    out.reserve(value.size());
    for (unsigned char ch : value) {
        out.push_back(static_cast<char>(std::tolower(ch)));
    }
    return out;
}

static std::string trimText(const std::string &value) {
    size_t begin = 0;
    size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(begin, end - begin);
}

static bool sameText(const std::string &a, const std::string &b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

static float defaultFontSize() {
    ImVec2 size = ImGui::GetIO().DisplaySize;
    float edge = std::min(size.x, size.y);
    float scale = std::clamp(edge / 1080.0f, 0.55f, 4.0f);
    return std::max(18.0f, 28.0f * scale);
}

static const Alias *findAlias(const std::string &name) {
    for (const Alias &alias : kAliases) {
        if (sameText(alias.name, name)) {
            return &alias;
        }
    }
    return nullptr;
}

static bool readableFile(const std::string &path) {
    return !path.empty() && access(path.c_str(), R_OK) == 0;
}

static std::string executableDirectory() {
    char buffer[4096];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0) {
        return "";
    }
    buffer[length] = '\0';
    std::string path(buffer, static_cast<size_t>(length));
    size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string(".") : path.substr(0, slash);
}

static std::string fileStem(const std::string &name) {
    size_t slash = name.find_last_of("/\\");
    std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
    size_t dot = base.rfind('.');
    return dot == std::string::npos ? base : base.substr(0, dot);
}

static uint16_t readBE16(const unsigned char *p) {
    return static_cast<uint16_t>((static_cast<unsigned int>(p[0]) << 8) | p[1]);
}

static uint32_t readBE32(const unsigned char *p) {
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

static float visualScaleFromMetrics(int upem, int ascender, int descender) {
    if (upem <= 0 || ascender - descender <= 0) {
        return 1.0f;
    }
    float ratio = static_cast<float>(ascender - descender) / static_cast<float>(upem);
    if (ratio <= kScaleThreshold) {
        return 1.0f;
    }
    return std::clamp(ratio / kReferenceHheaRatio, 1.0f, 2.5f);
}

static bool findTableInDirectory(const unsigned char *directory, uint16_t numTables, uint32_t tag,
                                 uint32_t &offset, uint32_t &length) {
    for (uint16_t i = 0; i < numTables; ++i) {
        const unsigned char *record = directory + static_cast<size_t>(i) * 16;
        if (readBE32(record) == tag) {
            offset = readBE32(record + 8);
            length = readBE32(record + 12);
            return true;
        }
    }
    return false;
}

static float visualScaleFromMemory(const unsigned char *data, size_t size, int face) {
    if (!data || size < 12) {
        return 1.0f;
    }
    uint32_t dirOffset = 0;
    if (readBE32(data) == 0x74746366u) {
        if (face < 0 || size < 12 + static_cast<size_t>(face + 1) * 4) {
            return 1.0f;
        }
        uint32_t numFonts = readBE32(data + 8);
        if (static_cast<uint32_t>(face) >= numFonts) {
            return 1.0f;
        }
        dirOffset = readBE32(data + 12 + static_cast<size_t>(face) * 4);
    }
    if (static_cast<size_t>(dirOffset) + 12 > size) {
        return 1.0f;
    }
    uint16_t numTables = readBE16(data + dirOffset + 4);
    size_t records = static_cast<size_t>(numTables) * 16;
    if (static_cast<size_t>(dirOffset) + 12 + records > size) {
        return 1.0f;
    }
    const unsigned char *directory = data + dirOffset + 12;
    uint32_t headOffset = 0, headLength = 0, hheaOffset = 0, hheaLength = 0;
    if (!findTableInDirectory(directory, numTables, 0x68656164u, headOffset, headLength) ||
        !findTableInDirectory(directory, numTables, 0x68686561u, hheaOffset, hheaLength)) {
        return 1.0f;
    }
    if (headLength < 20 || hheaLength < 8 || static_cast<size_t>(headOffset) + 20 > size ||
        static_cast<size_t>(hheaOffset) + 8 > size) {
        return 1.0f;
    }
    int upem = readBE16(data + headOffset + 18);
    int ascender = static_cast<int16_t>(readBE16(data + hheaOffset + 4));
    int descender = static_cast<int16_t>(readBE16(data + hheaOffset + 6));
    return visualScaleFromMetrics(upem, ascender, descender);
}

static bool readFileAt(FILE *file, uint32_t offset, unsigned char *buffer, size_t length) {
    if (fseek(file, static_cast<long>(offset), SEEK_SET) != 0) {
        return false;
    }
    return fread(buffer, 1, length, file) == length;
}

static float visualScaleFromFile(const std::string &path, int face) {
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) {
        return 1.0f;
    }
    unsigned char header[12];
    if (fread(header, 1, sizeof(header), file) != sizeof(header)) {
        fclose(file);
        return 1.0f;
    }
    uint32_t dirOffset = 0;
    if (readBE32(header) == 0x74746366u) {
        uint32_t numFonts = readBE32(header + 8);
        if (face < 0 || static_cast<uint32_t>(face) >= numFonts) {
            fclose(file);
            return 1.0f;
        }
        unsigned char entry[4];
        if (!readFileAt(file, 12 + static_cast<uint32_t>(face) * 4, entry, sizeof(entry))) {
            fclose(file);
            return 1.0f;
        }
        dirOffset = readBE32(entry);
    }
    unsigned char dirHeader[12];
    if (!readFileAt(file, dirOffset, dirHeader, sizeof(dirHeader))) {
        fclose(file);
        return 1.0f;
    }
    uint16_t numTables = readBE16(dirHeader + 4);
    std::vector<unsigned char> records(static_cast<size_t>(numTables) * 16);
    if (!records.empty() &&
        !readFileAt(file, dirOffset + 12, records.data(), records.size())) {
        fclose(file);
        return 1.0f;
    }
    uint32_t headOffset = 0, headLength = 0, hheaOffset = 0, hheaLength = 0;
    if (!findTableInDirectory(records.data(), numTables, 0x68656164u, headOffset, headLength) ||
        !findTableInDirectory(records.data(), numTables, 0x68686561u, hheaOffset, hheaLength) ||
        headLength < 20 || hheaLength < 8) {
        fclose(file);
        return 1.0f;
    }
    unsigned char head[20];
    unsigned char hhea[8];
    if (!readFileAt(file, headOffset, head, sizeof(head)) ||
        !readFileAt(file, hheaOffset, hhea, sizeof(hhea))) {
        fclose(file);
        return 1.0f;
    }
    fclose(file);
    int upem = readBE16(head + 18);
    int ascender = static_cast<int16_t>(readBE16(hhea + 4));
    int descender = static_cast<int16_t>(readBE16(hhea + 6));
    return visualScaleFromMetrics(upem, ascender, descender);
}

static std::string projectRoot() {
#ifdef ANI_PROJECT_ROOT_PATH
    return ANI_PROJECT_ROOT_PATH;
#else
    return "";
#endif
}

static std::vector<std::string> candidateRoots() {
    std::vector<std::string> roots;
    auto add = [&roots](const std::string &path) {
        if (path.empty()) {
            return;
        }
        if (std::find(roots.begin(), roots.end(), path) == roots.end()) {
            roots.push_back(path);
        }
    };
    add(projectRoot());
    char cwd[4096];
    if (getcwd(cwd, sizeof(cwd))) {
        add(cwd);
    }
    std::string current = executableDirectory();
    for (int i = 0; i < 8 && !current.empty(); ++i) {
        add(current);
        size_t slash = current.find_last_of('/');
        if (slash == std::string::npos || slash == 0) {
            break;
        }
        current = current.substr(0, slash);
    }
    add("/data/local/tmp");
    return roots;
}

static void loadFontList() {
    if (s_font_list_loaded) {
        return;
    }
    s_font_list_loaded = true;
    s_font_list.clear();
    for (const std::string &root : candidateRoots()) {
        std::string listPath = root + "/FontList.txt";
        FILE *file = fopen(listPath.c_str(), "rb");
        if (!file) {
            continue;
        }
        char buffer[4096];
        while (fgets(buffer, sizeof(buffer), file)) {
            std::string line = trimText(buffer);
            if (line.empty() || line[0] == '#' || line[0] == ';') {
                continue;
            }
            size_t equals = line.find('=');
            if (equals == std::string::npos) {
                continue;
            }
            std::string name = lowerText(trimText(line.substr(0, equals)));
            std::string value = trimText(line.substr(equals + 1));
            if (value.size() >= 2 && value.front() == value.back() &&
                (value.front() == '"' || value.front() == '\'')) {
                value = trimText(value.substr(1, value.size() - 2));
            }
            if (!name.empty() && !value.empty()) {
                s_font_list[name] = value;
            }
        }
        fclose(file);
        if (!s_font_list.empty()) {
            break;
        }
    }
}

static bool findInDirectory(const std::string &directory, const std::string &wanted,
                            std::string &outPath) {
    if (directory.empty()) {
        return false;
    }
    std::string normalized = lowerText(wanted);
    DIR *dir = opendir(directory.c_str());
    if (!dir) {
        return false;
    }
    bool found = false;
    while (dirent *entry = readdir(dir)) {
        std::string file = entry->d_name;
        if (file == "." || file == "..") {
            continue;
        }
        std::string lower_file = lowerText(file);
        if (lower_file == normalized || lowerText(fileStem(file)) == normalized) {
            std::string candidate = directory + "/" + file;
            if (readableFile(candidate)) {
                outPath = candidate;
                found = true;
                break;
            }
        }
    }
    closedir(dir);
    return found;
}

static bool resolveListedPath(const std::string &value, std::string &outPath) {
    if (value.empty()) {
        return false;
    }
    if (value.find('/') != std::string::npos) {
        if (value[0] == '/' && readableFile(value)) {
            outPath = value;
            return true;
        }
        std::string relative = value[0] == '/' ? value.substr(1) : value;
        for (const std::string &root : candidateRoots()) {
            if (readableFile(root + "/" + relative)) {
                outPath = root + "/" + relative;
                return true;
            }
            if (relative.rfind("assets/font/", 0) == 0) {
                std::string alternate = "assets/fonts/" + relative.substr(12);
                if (readableFile(root + "/" + alternate)) {
                    outPath = root + "/" + alternate;
                    return true;
                }
            } else if (relative.rfind("assets/fonts/", 0) == 0) {
                std::string alternate = "assets/font/" + relative.substr(13);
                if (readableFile(root + "/" + alternate)) {
                    outPath = root + "/" + alternate;
                    return true;
                }
            }
        }
    } else {
        for (const std::string &root : candidateRoots()) {
            if (readableFile(root + "/assets/fonts/" + value)) {
                outPath = root + "/assets/fonts/" + value;
                return true;
            }
            if (readableFile(root + "/assets/font/" + value)) {
                outPath = root + "/assets/font/" + value;
                return true;
            }
        }
    }
    size_t slash = value.find_last_of("/\\");
    std::string base = slash == std::string::npos ? value : value.substr(slash + 1);
    std::string stem = fileStem(base);
    for (const std::string &root : candidateRoots()) {
        const char *directories[] = {"assets/fonts", "assets/font", "fonts"};
        for (const char *directory : directories) {
            std::string full = root + "/" + directory;
            if (findInDirectory(full, base, outPath) || findInDirectory(full, stem, outPath)) {
                return true;
            }
        }
    }
    return false;
}

static bool findRuntimeFont(const std::string &name, std::string &outPath, int &outFace) {
    outFace = 0;
    if (name.find('/') != std::string::npos) {
        if (readableFile(name)) {
            outPath = name;
            return true;
        }
        return resolveListedPath(name, outPath);
    }
    loadFontList();
    auto listed = s_font_list.find(name);
    if (listed != s_font_list.end()) {
        if (resolveListedPath(listed->second, outPath)) {
            const Alias *alias = findAlias(name);
            size_t slash = outPath.find_last_of("/\\");
            std::string base = slash == std::string::npos ? outPath : outPath.substr(slash + 1);
            if (alias && sameText(alias->file, base)) {
                outFace = alias->face;
            }
            return true;
        }
    }
    const Alias *alias = findAlias(name);
    std::string wanted = alias ? alias->file : name;
    if (alias) {
        outFace = alias->face;
    }
    std::vector<std::string> directories;
    auto addDirectory = [&directories](const std::string &path) {
        if (!path.empty() && std::find(directories.begin(), directories.end(), path) ==
                                 directories.end()) {
            directories.push_back(path);
        }
    };
    for (const std::string &root : candidateRoots()) {
        addDirectory(root + "/assets/fonts");
        addDirectory(root + "/assets/font");
        addDirectory(root + "/fonts");
    }
    const std::string exec_dir = executableDirectory();
    addDirectory("assets/fonts");
    addDirectory("fonts");
    addDirectory(exec_dir.empty() ? std::string() : exec_dir + "/assets/fonts");
    addDirectory(exec_dir.empty() ? std::string() : exec_dir + "/fonts");
    addDirectory(exec_dir);
    addDirectory("/data/local/tmp/assets/fonts");
    addDirectory("/data/local/tmp/fonts");
    addDirectory("/system/fonts");
    for (const std::string &directory : directories) {
        if (findInDirectory(directory, wanted, outPath)) {
            return true;
        }
    }
    if (!alias && name.find('.') == std::string::npos) {
        const char *extensions[] = {".ttf", ".otf", ".ttc"};
        for (const std::string &directory : directories) {
            for (const char *extension : extensions) {
                std::string candidate = directory + "/" + name + extension;
                if (readableFile(candidate)) {
                    outPath = candidate;
                    return true;
                }
            }
        }
    }
    return false;
}

static bool embeddedMatches(const embedded::Font &item, const std::string &key) {
    if (!item.name || !item.filename || !item.data || item.size == 0) {
        return false;
    }
    if (sameText(item.name, key) || sameText(item.filename, key) ||
        sameText(fileStem(item.filename), key)) {
        return true;
    }
    const Alias *alias = findAlias(key);
    return alias && alias->face == item.face && sameText(alias->file, item.filename);
}

static bool createEmbeddedFont(const std::string &key, float size_px, ImFont *&outFont) {
#ifdef ANI_HAS_EMBEDDED_FONTS
    size_t count = 0;
    const embedded::Font *fonts = embedded::fontList(count);
    for (size_t i = 0; i < count; ++i) {
        const embedded::Font &item = fonts[i];
        if (!embeddedMatches(item, key)) {
            continue;
        }
        ImFontConfig config;
        config.OversampleH = 2;
        config.OversampleV = 2;
        config.PixelSnapH = true;
        config.FontNo = item.face;
        config.ExtraSizeScale = visualScaleFromMemory(item.data, item.size, item.face);
        config.FontDataOwnedByAtlas = false;
        outFont = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(item.data), static_cast<int>(item.size),
            size_px, &config, nullptr);
        if (outFont) {
            ani::logMessage("font: %s embedded (%zu bytes, face %d)",
                            key.c_str(), item.size, item.face);
            return true;
        }
        return false;
    }
#else
    (void)key;
    (void)size_px;
    (void)outFont;
#endif
    return false;
}

void resetFontCache() {
    s_fonts.clear();
    s_font_list.clear();
    s_font_list_loaded = false;
    ani::shape::reset();
}

bool init() {
    ImGuiContext *ctx = ImGui::GetCurrentContext();
    if (!ctx) {
        return false;
    }
    if (ctx != s_context) {
        s_context = ctx;
        s_fonts.clear();
    }
    if (!s_initialized) {
        s_initialized = true;
        ani::logMessage("font: subsystem ready");
    }
    return true;
}

ImFont *get(const char *name) {
    if (!name || !*name || !init()) {
        return nullptr;
    }
    std::string key = lowerText(trimText(name));
    if (key.empty()) {
        return nullptr;
    }
    auto cached = s_fonts.find(key);
    if (cached != s_fonts.end()) {
        return cached->second;
    }

    ImFont *font = nullptr;
    float size_px = defaultFontSize();
    if (!createEmbeddedFont(key, size_px, font)) {
        std::string path;
        int face = 0;
        if (findRuntimeFont(key, path, face)) {
            ImFontConfig config;
            config.OversampleH = 2;
            config.OversampleV = 2;
            config.PixelSnapH = true;
            config.FontNo = face;
            config.ExtraSizeScale = visualScaleFromFile(path, face);
            font = ImGui::GetIO().Fonts->AddFontFromFileTTF(
                path.c_str(), size_px, &config, nullptr);
            if (font) {
                ani::logMessage("font: %s file %s (face %d)", key.c_str(), path.c_str(), face);
            }
        }
    }
    if (!font) {
        ani::logMessage("font: not found: %s", key.c_str());
    }
    s_fonts[key] = font;
    return font;
}

}
}
