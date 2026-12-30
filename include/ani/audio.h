/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <memory>
#include <string>

namespace ani {

void showAudio(const char *path, bool separateWindow = true);
void hideAudio(const char *path);
void closeAudio(const char *path);
bool audioVisible(const char *path);
void setAudioVolume(const char *path, float volume);
float audioVolume(const char *path);

}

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
    void update();

    void audioOn();
    void audioOff();
    void toggle();
    void pause();
    void resume();
    bool paused() const;
    void seekBy(double seconds);
    void seekTo(double seconds);
    void setVolume(float volume);
    float volume() const;
    void volumeUp(float step = 0.1f);
    void volumeDown(float step = 0.1f);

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

namespace ani::music {

bool play(const char *path, bool showWindow = true);
void stop();
void pause();
void resume();
void toggle();
bool playing();
bool paused();
void setVolume(float volume);
float volume();
void volumeUp(float step = 0.1f);
void volumeDown(float step = 0.1f);
void mute();
void unmute();
bool muted();
void show();
void hide();

}

namespace ani::sound {

bool play(const char *path, float gain = 1.0f);
void stopAll();
void setVolume(float volume);
float volume();
void volumeUp(float step = 0.1f);
void volumeDown(float step = 0.1f);

}
