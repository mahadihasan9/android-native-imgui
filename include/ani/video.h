/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <memory>
#include <string>

namespace ani {

constexpr float kMaxVideoWidth = 400.0f;
constexpr float kMaxVideoHeight = 300.0f;

void showVideo(const char *path, float height = 0.0f, float width = 0.0f,
               bool separateWindow = false);
void showVideo(const char *path, bool separateWindow);
void showVideoFile(const char *path, float height = 0.0f, float width = 0.0f,
                   bool separateWindow = false);
void showVideoFile(const char *path, bool separateWindow);
void hideVideo(const char *path);
void closeVideo(const char *path);
bool videoVisible(const char *path);
void setVideoVolume(const char *path, float volume);
float videoVolume(const char *path);

}

namespace ani::video {

class Player {
public:
    Player(const char *path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    Player(const std::string &path, float height = 0.0f, float width = 0.0f,
           bool separateWindow = false);
    ~Player();

    Player(const Player &) = delete;
    Player &operator=(const Player &) = delete;

    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void releaseResources();
    void draw();

    void play();
    void pause();
    void toggle();
    void seekBy(double seconds);
    void seekTo(double seconds);
    void audioOn();
    void audioOff();
    void setVolume(float volume);
    float volume() const;
    void volumeUp(float step = 0.1f);
    void volumeDown(float step = 0.1f);
    void setSize(float height, float width);

    bool visible() const;
    bool opened() const;
    bool playing() const;
    bool separateWindow() const;
    bool audioEnabled() const;
    bool hasAudio() const;
    double position() const;
    double duration() const;
    const std::string &path() const;
    const char *error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
