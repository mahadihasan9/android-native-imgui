/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <memory>
#include <string>

void showAudio(const char *path, bool separateWindow = true);
void hideAudio(const char *path);
void closeAudio(const char *path);
bool audioVisible(const char *path);

namespace ani::audio {

class Player {
public:
    Player(const char *path, bool separateWindow = true);
    Player(const std::string &path, bool separateWindow = true);
    ~Player();

    Player(const Player &) = delete;
    Player &operator=(const Player &) = delete;

    bool open();
    void show(bool visible = true);
    void hide();
    void close();
    void releaseResources();
    void draw();

    void audioOn();
    void audioOff();
    void toggle();
    void pause();
    void resume();
    bool paused() const;
    void seekBy(double seconds);
    void seekTo(double seconds);

    bool visible() const;
    bool opened() const;
    bool playing() const;
    bool separateWindow() const;
    bool audioEnabled() const;
    double position() const;
    double duration() const;
    const std::string &path() const;
    const char *error() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
