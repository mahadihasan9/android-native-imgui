/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"
#include "ani/internal.h"

#include <cstring>
#include <string>
#include <unordered_map>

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

const char *baseName(const char *path) {
    if (!path) {
        return "";
    }
    const char *slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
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
    cache[image.path] = texture;
    return &cache[image.path];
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
    const ani::embedded::Image *image = ani::embedded::findImage(path);
    if (!image) {
        ImGui::SetNextWindowPos(ImVec2(60.0f, 120.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Image", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextDisabled("not embedded: %s", path ? path : "");
        ImGui::End();
        return;
    }

    ani::Texture *texture = ani::loadTexture(*image);
    if (!texture) {
        ImGui::SetNextWindowPos(ImVec2(60.0f, 120.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Image", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::TextDisabled("cannot decode: %s", ani::baseName(image->path));
        ImGui::End();
        return;
    }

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

    std::string title = "Image ";
    title += ani::baseName(image->path);
    size_t count = 0;
    const ani::embedded::Image *list = ani::embedded::imageList(count);
    size_t index = 0;
    for (size_t i = 0; i < count; ++i) {
        if (&list[i] == image) {
            index = i;
            break;
        }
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
    ImGui::TextDisabled("%dx%d embedded", texture->width, texture->height);
    ImGui::End();
}
