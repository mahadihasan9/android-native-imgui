/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/images.h"
#include "ani/internal.h"
#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <GLES3/gl3.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace ani {

namespace {

struct Texture {
    unsigned int id = 0;
    int width = 0;
    int height = 0;
};

std::unordered_map<std::string, Texture> &textures() {
    static std::unordered_map<std::string, Texture> cache;
    return cache;
}

std::vector<std::string> &runtimeOrder() {
    static std::vector<std::string> order;
    return order;
}

size_t runtimeIndex(const std::string &path) {
    auto &order = runtimeOrder();
    for (size_t i = 0; i < order.size(); ++i) {
        if (order[i] == path) {
            return i;
        }
    }
    order.push_back(path);
    return order.size() - 1;
}

const char *baseName(const char *path) {
    if (!path) {
        return "";
    }
    const char *slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
}

Texture *storeTexture(const std::string &key, unsigned char *pixels, int width, int height) {
    GLuint id = 0;
    glGenTextures(1, &id);
    if (id == 0) {
        stbi_image_free(pixels);
        return nullptr;
    }
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 pixels);
    stbi_image_free(pixels);

    Texture texture;
    texture.id = id;
    texture.width = width;
    texture.height = height;
    auto &cache = textures();
    cache[key] = texture;
    return &cache[key];
}

Texture *loadTexture(const embedded::Image &image) {
    auto &cache = textures();
    auto found = cache.find(image.path);
    if (found != cache.end()) {
        return &found->second;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *pixels =
        stbi_load_from_memory(image.data, static_cast<int>(image.size), &width, &height,
                              &channels, 4);
    if (!pixels || width <= 0 || height <= 0) {
        stbi_image_free(pixels);
        return nullptr;
    }
    return storeTexture(image.path, pixels, width, height);
}

Texture *loadFileTexture(const std::string &path) {
    auto &cache = textures();
    auto found = cache.find(path);
    if (found != cache.end()) {
        return &found->second;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!pixels || width <= 0 || height <= 0) {
        stbi_image_free(pixels);
        return nullptr;
    }
    return storeTexture(path, pixels, width, height);
}

struct ResolvedTexture {
    Texture *texture = nullptr;
    bool embedded = false;
    size_t index = 0;
    std::string error;
};

bool resolveTexture(const std::string &path, ResolvedTexture &out) {
#if defined(ANI_HAS_EMBEDDED_IMAGES)
    const embedded::Image *image = embedded::findImage(path.c_str());
    if (image) {
        Texture *texture = loadTexture(*image);
        if (!texture) {
            out.error = "cannot decode: " + std::string(baseName(image->path));
            return false;
        }
        out.texture = texture;
        out.embedded = true;
        out.index = 0;
        size_t count = 0;
        const embedded::Image *list = embedded::imageList(count);
        for (size_t i = 0; i < count; ++i) {
            if (&list[i] == image) {
                out.index = i;
                break;
            }
        }
        return true;
    }
#endif
    if (path.empty()) {
        out.error = "not found: ";
        return false;
    }
    auto &cache = textures();
    auto found = cache.find(path);
    if (found != cache.end()) {
        out.texture = &found->second;
        out.embedded = false;
        out.index = runtimeIndex(path);
        return true;
    }
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (!file) {
        out.error = "not found: " + std::string(baseName(path.c_str()));
        return false;
    }
    std::fclose(file);
    Texture *texture = loadFileTexture(path);
    if (!texture) {
        out.error = "cannot decode: " + std::string(baseName(path.c_str()));
        return false;
    }
    out.texture = texture;
    out.embedded = false;
    out.index = runtimeIndex(path);
    return true;
}

void computeDrawSize(const Texture &texture, float height, float width, float &drawWidth,
                     float &drawHeight) {
    drawWidth = width;
    drawHeight = height;
    if (drawWidth <= 0.0f && drawHeight <= 0.0f) {
        drawWidth = static_cast<float>(texture.width);
        drawHeight = static_cast<float>(texture.height);
    } else if (drawWidth <= 0.0f) {
        drawWidth = drawHeight * static_cast<float>(texture.width) /
                    static_cast<float>(texture.height);
    } else if (drawHeight <= 0.0f) {
        drawHeight = drawWidth * static_cast<float>(texture.height) /
                     static_cast<float>(texture.width);
    }
    if (drawWidth < 1.0f) {
        drawWidth = 1.0f;
    }
    if (drawHeight < 1.0f) {
        drawHeight = 1.0f;
    }
}

std::vector<image::Viewer *> &activeViewers() {
    static auto *viewers = new std::vector<image::Viewer *>();
    return *viewers;
}

void registerViewer(image::Viewer *viewer) {
    auto &viewers = activeViewers();
    if (std::find(viewers.begin(), viewers.end(), viewer) == viewers.end()) {
        viewers.push_back(viewer);
    }
}

void unregisterViewer(image::Viewer *viewer) {
    auto &viewers = activeViewers();
    viewers.erase(std::remove(viewers.begin(), viewers.end(), viewer), viewers.end());
}

std::string viewerTitle(const std::string &path) {
    std::string title = "Image ";
    title += baseName(path.c_str());
    title += "###ani_image_";
    title += path;
    return title;
}

}

}

namespace ani::image {

struct Viewer::Impl {
    std::string path;
    float height = 0.0f;
    float width = 0.0f;
    bool separateWindow = false;
    bool visible = false;
    bool dismissed = false;
    unsigned int lastShowFrame = 0;
    bool failed = false;
    bool hasTexture = false;
    bool embedded = false;
    size_t index = 0;
    Texture *texture = nullptr;
    std::string error;

    bool ensureTexture() {
        if (failed) {
            return false;
        }
        ResolvedTexture resolved;
        if (!resolveTexture(path, resolved)) {
            failed = true;
            hasTexture = false;
            texture = nullptr;
            error = resolved.error;
            return false;
        }
        texture = resolved.texture;
        embedded = resolved.embedded;
        index = resolved.index;
        hasTexture = true;
        error.clear();
        return true;
    }

    void drawError() {
        if (separateWindow) {
            std::string title = viewerTitle(path);
            ImGui::SetNextWindowPos(ImVec2(60.0f, 120.0f), ImGuiCond_FirstUseEver);
            bool open = true;
            ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize);
            if (!open) {
                visible = false;
                dismissed = true;
            } else {
                ImGui::TextDisabled("%s", error.c_str());
            }
            ImGui::End();
        } else {
            ImGui::TextDisabled("%s", error.c_str());
        }
    }

    void hideViewer() {
        visible = false;
    }

    void drawCurrent();
};

void Viewer::Impl::drawCurrent() {
    if (!visible) {
        return;
    }
    if (!ensureTexture()) {
        drawError();
        return;
    }

    float drawWidth = 0.0f;
    float drawHeight = 0.0f;
    computeDrawSize(*texture, height, width, drawWidth, drawHeight);

    if (separateWindow) {
        std::string title = viewerTitle(path);
        float posX = 48.0f + static_cast<float>(index % 4) * 24.0f;
        float posY = 110.0f + static_cast<float>(index % 4) * 24.0f;
        ImGui::SetNextWindowPos(ImVec2(posX, posY), ImGuiCond_FirstUseEver);
        bool open = true;
        ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize);
        if (!open) {
            visible = false;
            dismissed = true;
        } else {
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture->id)),
                         ImVec2(drawWidth, drawHeight));
            ImGui::TextDisabled("%dx%d %s", texture->width, texture->height,
                                embedded ? "embedded" : "file");
        }
        ImGui::End();
    } else {
        ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture->id)),
                     ImVec2(drawWidth, drawHeight));
        ImGui::TextDisabled("%dx%d %s", texture->width, texture->height,
                            embedded ? "embedded" : "file");
    }
}

Viewer::Viewer(const char *path, float height, float width, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path ? path : "";
    impl_->height = height;
    impl_->width = width;
    impl_->separateWindow = separateWindow;
}

Viewer::Viewer(const std::string &path, float height, float width, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path;
    impl_->height = height;
    impl_->width = width;
    impl_->separateWindow = separateWindow;
}

Viewer::~Viewer() {
    if (impl_ && impl_->separateWindow) {
        unregisterViewer(this);
    }
}

bool Viewer::load() {
    impl_->failed = false;
    impl_->error.clear();
    return impl_->ensureTexture();
}

void Viewer::reload() {
    impl_->failed = false;
    impl_->error.clear();
}

void Viewer::show(bool visible) {
    if (!visible) {
        hide();
        return;
    }
    unsigned int frame = static_cast<unsigned int>(ImGui::GetFrameCount());
    bool consecutive = impl_->lastShowFrame != 0 && frame >= impl_->lastShowFrame &&
                       frame - impl_->lastShowFrame <= 1;
    impl_->lastShowFrame = frame;
    if (impl_->dismissed && consecutive) {
        return;
    }
    impl_->dismissed = false;
    impl_->visible = true;
    if (impl_->separateWindow) {
        registerViewer(this);
    } else {
        impl_->drawCurrent();
    }
}

void Viewer::hide() {
    impl_->visible = false;
    impl_->dismissed = false;
    impl_->lastShowFrame = 0;
    if (impl_->separateWindow) {
        unregisterViewer(this);
    }
}

void Viewer::close() {
    hide();
    impl_->failed = false;
    impl_->error.clear();
}

void Viewer::draw() {
    impl_->drawCurrent();
}

void Viewer::setSize(float height, float width) {
    impl_->height = height;
    impl_->width = width;
}

bool Viewer::visible() const {
    return impl_->visible;
}

bool Viewer::loaded() const {
    return impl_->hasTexture;
}

bool Viewer::separateWindow() const {
    return impl_->separateWindow;
}

const std::string &Viewer::path() const {
    return impl_->path;
}

const char *Viewer::error() const {
    return impl_->error.c_str();
}

}

namespace ani {

namespace {

std::unordered_map<std::string, std::unique_ptr<image::Viewer>> &managedViewers() {
    static auto *viewers =
        new std::unordered_map<std::string, std::unique_ptr<image::Viewer>>();
    return *viewers;
}

}

void resetImages() {
    for (auto &entry : textures()) {
        if (entry.second.id != 0) {
            GLuint id = entry.second.id;
            glDeleteTextures(1, &id);
        }
    }
    textures().clear();
#if !defined(ANI_HAS_EMBEDDED_IMAGES)
    runtimeOrder().clear();
#endif
}

void drawImageWindows() {
    auto viewers = activeViewers();
    for (image::Viewer *viewer : viewers) {
        if (viewer && viewer->visible()) {
            viewer->draw();
        }
    }
    auto &active = activeViewers();
    active.erase(std::remove_if(active.begin(), active.end(),
                                [](image::Viewer *viewer) {
                                    return !viewer || !viewer->visible();
                                }),
                 active.end());
}

}

namespace ani {

void showImage(const char *path, float height, float width, bool separateWindow) {
    std::string key = path ? path : "";
    auto &viewers = ani::managedViewers();
    auto found = viewers.find(key);
    if (found != viewers.end() && found->second->separateWindow() != separateWindow) {
        viewers.erase(found);
        found = viewers.end();
    }
    if (found == viewers.end()) {
        found = viewers
                    .emplace(key, std::make_unique<ani::image::Viewer>(
                                      key, height, width, separateWindow))
                    .first;
    } else {
        found->second->setSize(height, width);
    }
    found->second->show(true);
}

void showImage(const char *path, bool separateWindow) {
    showImage(path, 0.0f, 0.0f, separateWindow);
}

void hideImage(const char *path) {
    if (!path) {
        return;
    }
    auto &viewers = ani::managedViewers();
    auto found = viewers.find(path);
    if (found != viewers.end()) {
        found->second->hide();
    }
}

void closeImage(const char *path) {
    if (!path) {
        return;
    }
    ani::managedViewers().erase(path);
}

bool imageVisible(const char *path) {
    if (!path) {
        return false;
    }
    auto &viewers = ani::managedViewers();
    auto found = viewers.find(path);
    return found != viewers.end() && found->second->visible();
}

}

#ifndef ANI_HAS_EMBEDDED_IMAGES
namespace ani::embedded {
const Image *findImage(const char *) {
    return nullptr;
}
const Image *imageList(size_t &count) {
    count = 0;
    return nullptr;
}
}
#endif
