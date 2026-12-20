/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/images.h"
#include "ani/internal.h"
#include "imgui.h"

#include <cstdio>
#include <cstring>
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

#if !defined(ANI_HAS_EMBEDDED_IMAGES)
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
#endif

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

#if !defined(ANI_HAS_EMBEDDED_IMAGES)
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
#endif

void showMessage(const char *prefix, const char *name) {
    ImGui::SetNextWindowPos(ImVec2(60.0f, 120.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Image", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::TextDisabled("%s: %s", prefix, name ? name : "");
    ImGui::End();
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

void showImage(const char *path, float height, float width) {
    const char *name = ani::baseName(path);
    std::string title = "Image ";
    title += name;
    size_t index = 0;
    bool embedded = false;
    ani::Texture *texture = nullptr;

#if defined(ANI_HAS_EMBEDDED_IMAGES)
    const ani::embedded::Image *image = ani::embedded::findImage(path);
    if (!image) {
        ani::showMessage("not embedded", path ? path : "");
        return;
    }
    texture = ani::loadTexture(*image);
    if (!texture) {
        ani::showMessage("cannot decode", ani::baseName(image->path));
        return;
    }
    title = "Image ";
    title += ani::baseName(image->path);
    size_t count = 0;
    const ani::embedded::Image *list = ani::embedded::imageList(count);
    for (size_t i = 0; i < count; ++i) {
        if (&list[i] == image) {
            index = i;
            break;
        }
    }
    embedded = true;
#else
    if (!path || !*path) {
        ani::showMessage("not found", name);
        return;
    }
    std::FILE *file = std::fopen(path, "rb");
    if (!file) {
        ani::showMessage("not found", name);
        return;
    }
    std::fclose(file);
    texture = ani::loadFileTexture(path);
    if (!texture) {
        ani::showMessage("cannot decode", name);
        return;
    }
    index = ani::runtimeIndex(path);
#endif

    float draw_width = width;
    float draw_height = height;
    if (draw_width <= 0.0f && draw_height <= 0.0f) {
        draw_width = static_cast<float>(texture->width);
        draw_height = static_cast<float>(texture->height);
    } else if (draw_width <= 0.0f) {
        draw_width = draw_height * static_cast<float>(texture->width) /
                     static_cast<float>(texture->height);
    } else if (draw_height <= 0.0f) {
        draw_height = draw_width * static_cast<float>(texture->height) /
                      static_cast<float>(texture->width);
    }
    if (draw_width < 1.0f) {
        draw_width = 1.0f;
    }
    if (draw_height < 1.0f) {
        draw_height = 1.0f;
    }

    ImGuiIO &io = ImGui::GetIO();
    float cell_width = draw_width + 16.0f;
    float cell_height = draw_height + 72.0f;
    int columns = static_cast<int>((io.DisplaySize.x - 48.0f) / cell_width);
    if (columns < 1) {
        columns = 1;
    }
    int column = static_cast<int>(index) % columns;
    int row = static_cast<int>(index) / columns;
    float pos_x = io.DisplaySize.x - 24.0f - draw_width - static_cast<float>(column) * cell_width;
    if (pos_x < 24.0f) {
        pos_x = 24.0f;
    }
    float pos_y = 110.0f + static_cast<float>(row) * cell_height;
    if (pos_y + draw_height > io.DisplaySize.y - 24.0f) {
        pos_y = ImMax(24.0f, io.DisplaySize.y - draw_height - 24.0f);
    }
    ImGui::SetNextWindowPos(ImVec2(pos_x, pos_y), ImGuiCond_FirstUseEver);
    ImGui::Begin(title.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture->id)),
                 ImVec2(draw_width, draw_height));
    ImGui::TextDisabled("%dx%d %s", texture->width, texture->height,
                        embedded ? "embedded" : "file");
    ImGui::End();
}
