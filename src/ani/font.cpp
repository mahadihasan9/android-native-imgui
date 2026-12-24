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
#include <map>
#include <string>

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
static ImGuiContext *s_context = nullptr;
static bool s_initialized = false;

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

static bool findRuntimeFont(const std::string &name, std::string &outPath, int &outFace) {
    outFace = 0;
    if (name.find('/') != std::string::npos) {
        if (readableFile(name)) {
            outPath = name;
            return true;
        }
        return false;
    }
    const Alias *alias = findAlias(name);
    std::string wanted = alias ? alias->file : name;
    if (alias) {
        outFace = alias->face;
    }
    const std::string exec_dir = executableDirectory();
    const std::string directories[] = {
        "assets/fonts",
        "fonts",
        exec_dir.empty() ? std::string() : exec_dir + "/assets/fonts",
        exec_dir.empty() ? std::string() : exec_dir + "/fonts",
        exec_dir,
        "/data/local/tmp/assets/fonts",
        "/data/local/tmp/fonts",
        "/system/fonts",
    };
    for (const std::string &directory : directories) {
        if (findInDirectory(directory, wanted, outPath)) {
            return true;
        }
    }
    if (!alias && name.find('.') == std::string::npos) {
        const char *extensions[] = {".ttf", ".otf", ".ttc"};
        for (const std::string &directory : directories) {
            if (directory.empty()) {
                continue;
            }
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
