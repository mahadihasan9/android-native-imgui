/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <memory>
#include <string>

namespace ani {

void showImage(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void showImage(const char *path, bool separateWindow);
void hideImage(const char *path);
void closeImage(const char *path);
bool imageVisible(const char *path);

}

namespace ani::image {

class Viewer {
public:
    Viewer(const char *path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    Viewer(const std::string &path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    ~Viewer();

    Viewer(const Viewer &) = delete;
    Viewer &operator=(const Viewer &) = delete;

    bool load();
    void reload();
    void show(bool visible = true);
    void hide();
    void close();
    void draw();
    void setSize(float height, float width);

    bool visible() const;
    bool loaded() const;
    bool separateWindow() const;
    const std::string &path() const;
    const char *error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
