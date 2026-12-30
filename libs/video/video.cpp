/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/video.h"
#include "ani/internal.h"
#include "imgui.h"
#include "ani/ui/volume.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <GLES3/gl3.h>
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>

namespace ani {

namespace {

constexpr int32_t kColorFormatYuv420Planar = 19;
constexpr int32_t kColorFormatYuv420PackedPlanar = 20;
constexpr int32_t kColorFormatYuv420SemiPlanar = 21;
constexpr int32_t kColorFormatYuv420PackedSemiPlanar = 39;
constexpr int32_t kColorFormatYuv420Flexible = 0x7F420888;

constexpr int32_t kMaxVideoDecodeEdge = 1280;
constexpr int64_t kMaxVideoDecodePixels = 1280LL * 720LL;
constexpr int kVideoDecodeBudget = 2;

constexpr int kAudioBufferCount = 4;
constexpr size_t kAudioBufferBytes = 4096;
constexpr size_t kAudioRingCapacity = 262144;
constexpr size_t kAudioDecodeMargin = 65536;
constexpr int32_t kAudioPcm16Bit = 2;
constexpr int32_t kAudioPcm8Bit = 3;
constexpr int32_t kAudioPcmFloat = 4;

bool readableFile(const std::string &path) {
    if (path.empty()) {
        return false;
    }
    struct stat info {};
    if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) {
        return false;
    }
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return false;
    }
    std::fclose(file);
    return true;
}

bool startsWith(const std::string &text, const char *prefix) {
    size_t length = std::strlen(prefix);
    return text.size() >= length && text.compare(0, length, prefix) == 0;
}

std::string stripSourcePrefix(const std::string &path) {
    if (startsWith(path, "file:")) {
        return path.substr(5);
    }
    if (startsWith(path, "path:")) {
        return path.substr(5);
    }
    if (startsWith(path, "asset:")) {
        return path.substr(6);
    }
    if (startsWith(path, "embedded:")) {
        return path.substr(9);
    }
    return path;
}

const char *baseName(const char *path) {
    if (!path) {
        return "";
    }
    const char *slash = std::strrchr(path, '/');
    return slash ? slash + 1 : path;
}

uint64_t fnv1a(const std::string &text) {
    uint64_t hash = 1469598103934665603ULL;
    for (unsigned char c : text) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

int32_t normalizeRotation(int32_t degrees) {
    int32_t rotation = ((degrees % 360) + 360) % 360;
    if (rotation < 45) {
        return 0;
    }
    if (rotation < 135) {
        return 90;
    }
    if (rotation < 225) {
        return 180;
    }
    if (rotation < 315) {
        return 270;
    }
    return 0;
}

std::string executableDirectory() {
    char buffer[4096];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0) {
        return "";
    }
    buffer[length] = '\0';
    std::string path(buffer);
    size_t slash = path.find_last_of('/');
    if (slash == std::string::npos) {
        return "";
    }
    return path.substr(0, slash);
}

std::string materializeVideo(const embedded::Video &video, std::string &error) {
    static std::unordered_map<std::string, std::string> cache;
    auto existing = cache.find(video.path);
    if (existing != cache.end()) {
        struct stat info {};
        if (stat(existing->second.c_str(), &info) == 0 &&
            static_cast<size_t>(info.st_size) == video.size) {
            return existing->second;
        }
    }

    char name[64];
    std::snprintf(name, sizeof(name), "ani_video_%016llx.mp4",
                  static_cast<unsigned long long>(fnv1a(video.path)));
    std::string executableDir = executableDirectory();
    const char *directories[] = {std::getenv("TMPDIR"), executableDir.c_str(), "/tmp", "."};
    for (const char *directory : directories) {
        if (!directory || !*directory) {
            continue;
        }
        std::string output = directory;
        if (output.back() != '/') {
            output += '/';
        }
        output += name;

        struct stat info {};
        if (stat(output.c_str(), &info) == 0 &&
            static_cast<size_t>(info.st_size) == video.size) {
            cache[video.path] = output;
            return output;
        }

        std::FILE *file = std::fopen(output.c_str(), "wb");
        if (!file) {
            continue;
        }
        size_t written = std::fwrite(video.data, 1, video.size, file);
        std::fclose(file);
        if (written == video.size) {
            cache[video.path] = output;
            return output;
        }
        std::remove(output.c_str());
    }
    error = "cannot extract embedded video";
    return "";
}

std::string findRuntimeVideo(const std::string &path) {
    if (readableFile(path)) {
        return path;
    }
    const char *base = baseName(path.c_str());
    if (!base || !*base) {
        return "";
    }
    std::string executableDir = executableDirectory();
    std::string candidates[] = {
        std::string("assets/videos/") + base,
        executableDir.empty() ? std::string() : executableDir + "/" + base,
        executableDir.empty() ? std::string()
                              : executableDir + "/assets/videos/" + base};
    for (const std::string &candidate : candidates) {
        if (!candidate.empty() && readableFile(candidate)) {
            return candidate;
        }
    }
    return "";
}

std::string resolveSourcePath(const std::string &raw, std::string &error) {
    bool forceFile = startsWith(raw, "file:") || startsWith(raw, "path:");
    bool forceEmbedded = startsWith(raw, "asset:") || startsWith(raw, "embedded:");
    std::string path = stripSourcePrefix(raw);
    if (forceFile) {
        std::string resolved = findRuntimeVideo(path);
        if (resolved.empty()) {
            error = "video file not found: " + path;
            return "";
        }
        return resolved;
    }
    if (!forceEmbedded) {
        std::string resolved = findRuntimeVideo(path);
        if (!resolved.empty()) {
            return resolved;
        }
    }
    const embedded::Video *video = embedded::findVideo(path.c_str());
    if (video) {
        return materializeVideo(*video, error);
    }
    if (forceEmbedded) {
        error = "not embedded: " + path;
    } else if (path.empty()) {
        error = "not found: ";
    } else {
        error = "not found: " + path;
    }
    return "";
}

void computeDrawSize(int sourceWidth, int sourceHeight, float height, float width,
                     float &drawWidth, float &drawHeight) {
    if (sourceWidth <= 0) {
        sourceWidth = 320;
    }
    if (sourceHeight <= 0) {
        sourceHeight = 240;
    }
    drawWidth = width;
    drawHeight = height;
    if (drawWidth <= 0.0f && drawHeight <= 0.0f) {
        drawWidth = static_cast<float>(sourceWidth);
        drawHeight = static_cast<float>(sourceHeight);
    } else if (drawWidth <= 0.0f) {
        drawWidth = drawHeight * static_cast<float>(sourceWidth) /
                    static_cast<float>(sourceHeight);
    } else if (drawHeight <= 0.0f) {
        drawHeight = drawWidth * static_cast<float>(sourceHeight) /
                     static_cast<float>(sourceWidth);
    }
    if (drawWidth < 1.0f) {
        drawWidth = 1.0f;
    }
    if (drawHeight < 1.0f) {
        drawHeight = 1.0f;
    }
    if (drawWidth > ani::kMaxVideoWidth || drawHeight > ani::kMaxVideoHeight) {
        float scale = 1.0f;
        if (drawWidth > ani::kMaxVideoWidth) {
            scale = ani::kMaxVideoWidth / drawWidth;
        }
        if (drawHeight * scale > ani::kMaxVideoHeight) {
            scale = ani::kMaxVideoHeight / drawHeight;
        }
        drawWidth *= scale;
        drawHeight *= scale;
    }
}

inline unsigned char clampByte(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return static_cast<unsigned char>(value);
}

struct YuvTables {
    int y[256];
    int rv[256];
    int gu[256];
    int gv[256];
    int bu[256];

    YuvTables() {
        for (int i = 0; i < 256; ++i) {
            int chroma = i - 128;
            y[i] = 298 * (i - 16) + 128;
            rv[i] = 409 * chroma;
            gu[i] = -100 * chroma;
            gv[i] = -208 * chroma;
            bu[i] = 516 * chroma;
        }
    }
};

const YuvTables &yuvTables() {
    static const YuvTables tables;
    return tables;
}

inline void writeRgba(unsigned char *dst, unsigned char luma, unsigned char u,
                      unsigned char v, const YuvTables &tables) {
    int yy = tables.y[luma];
    dst[0] = clampByte((yy + tables.rv[v]) >> 8);
    dst[1] = clampByte((yy + tables.gu[u] + tables.gv[v]) >> 8);
    dst[2] = clampByte((yy + tables.bu[u]) >> 8);
    dst[3] = 255;
}

std::string playerTitle(const std::string &path, const void *instance) {
    std::string title = "Video ";
    title += baseName(path.c_str());
    title += "###ani_video_";
    title += std::to_string(reinterpret_cast<uintptr_t>(instance));
    title += "_";
    title += path;
    return title;
}

std::vector<video::Player *> &allPlayers() {
    static auto *players = new std::vector<video::Player *>();
    return *players;
}

std::vector<video::Player *> &activePlayers() {
    static auto *players = new std::vector<video::Player *>();
    return *players;
}

std::unordered_map<std::string, std::unique_ptr<video::Player>> &managedPlayers() {
    static auto *players =
        new std::unordered_map<std::string, std::unique_ptr<video::Player>>();
    return *players;
}

void registerPlayer(video::Player *player) {
    auto &players = allPlayers();
    if (std::find(players.begin(), players.end(), player) == players.end()) {
        players.push_back(player);
    }
}

void unregisterActivePlayer(video::Player *player) {
    auto &players = activePlayers();
    players.erase(std::remove(players.begin(), players.end(), player), players.end());
}

void unregisterPlayer(video::Player *player) {
    auto &players = allPlayers();
    players.erase(std::remove(players.begin(), players.end(), player), players.end());
    unregisterActivePlayer(player);
}

void registerActivePlayer(video::Player *player) {
    auto &players = activePlayers();
    if (std::find(players.begin(), players.end(), player) == players.end()) {
        players.push_back(player);
    }
}

}

}

namespace ani::video {

struct Frame {
    std::vector<unsigned char> rgba;
    int width = 0;
    int height = 0;
    int64_t ptsUs = 0;
};

struct Player::Impl {
    std::string path;
    float height = 0.0f;
    float width = 0.0f;
    bool separateWindow = false;
    bool visible = false;
    bool dismissed = false;
    unsigned int lastShowFrame = 0;
    bool initialized = false;
    bool codecStarted = false;
    bool failed = false;
    std::string error;
    std::string sourcePath;

    AMediaExtractor *extractor = nullptr;
    int sourceFd = -1;
    AMediaCodec *codec = nullptr;
    AMediaFormat *format = nullptr;
    int videoTrack = -1;

    int32_t videoFormatWidth = 0;
    int32_t videoFormatHeight = 0;
    int32_t rotationDegrees = 0;
    int32_t colorFormat = kColorFormatYuv420SemiPlanar;
    int32_t stride = 0;
    int32_t sliceHeight = 0;
    int32_t cropLeft = 0;
    int32_t cropTop = 0;
    int32_t cropRight = 0;
    int32_t cropBottom = 0;
    bool outputFormatReady = false;

    bool inputEos = false;
    bool extractorEnded = false;
    bool eos = false;

    double durationUs = 0.0;
    double frameIntervalUs = 33333.333;
    double positionUs = 0.0;
    double wallPositionUs = 0.0;
    double lastPtsUs = 0.0;
    double resumePositionUs = 0.0;
    bool playing = false;
    bool hasLastTick = false;
    std::chrono::steady_clock::time_point lastTick {};

    bool hasFrame = false;
    bool textureDirty = false;
    bool hasPending = false;
    Frame pending;
    std::vector<unsigned char> rgba;
    std::vector<int> mapX;
    std::vector<int> chromaX;
    std::vector<int> mapY;
    std::vector<int> chromaY;
    int frameWidth = 0;
    int frameHeight = 0;

    GLuint texture = 0;
    int texWidth = 0;
    int texHeight = 0;

    bool hasAudioTrack = false;
    bool audioAvailable = false;
    bool audioEnabled = true;
    std::atomic<float> volume{1.0f};
    std::string audioError;
    AMediaExtractor *audioExtractor = nullptr;
    int audioFd = -1;
    AMediaCodec *audioCodec = nullptr;
    int audioTrack = -1;
    bool audioCodecStarted = false;
    int audioSampleRate = 0;
    int audioChannels = 0;
    double audioDurationUs = 0.0;
    int audioPcmEncoding = kAudioPcm16Bit;
    bool audioInputEos = false;
    bool audioExtractorEnded = false;
    std::atomic<bool> audioEos{false};
    std::atomic<bool> audioOutputReady{false};
    int audioOutputRate = 0;
    int audioOutputChannels = 0;
    std::atomic<bool> audioQueueStarted{false};
    std::atomic<bool> audioPlayStatePlaying{false};
    size_t audioNextBuffer = 0;
    std::recursive_mutex audioMutex;
    std::vector<unsigned char> audioRing;
    size_t audioRingHead = 0;
    size_t audioRingSize = 0;
    std::array<std::vector<unsigned char>, kAudioBufferCount> audioBuffers;
    SLObjectItf slEngineObject = nullptr;
    SLEngineItf slEngine = nullptr;
    SLObjectItf slOutputMix = nullptr;
    SLObjectItf slPlayerObject = nullptr;
    SLPlayItf slPlay = nullptr;
    SLAndroidSimpleBufferQueueItf slBufferQueue = nullptr;

    void fail(const std::string &message) {
        error = message;
        failed = true;
        releaseCodec();
    }

    void releaseCodec() {
        destroyAudioOutput();
        releaseAudioCodec();
        hasAudioTrack = false;
        audioError.clear();
        if (codec) {
            if (codecStarted) {
                AMediaCodec_stop(codec);
            }
            AMediaCodec_delete(codec);
            codec = nullptr;
        }
        codecStarted = false;
        if (extractor) {
            AMediaExtractor_delete(extractor);
            extractor = nullptr;
        }
        if (sourceFd >= 0) {
            ::close(sourceFd);
            sourceFd = -1;
        }
        if (format) {
            AMediaFormat_delete(format);
            format = nullptr;
        }
        videoTrack = -1;
        initialized = false;
        outputFormatReady = false;
        inputEos = false;
        extractorEnded = false;
        eos = false;
        hasPending = false;
        pending = Frame{};
        sourcePath.clear();
    }

    void releaseTexture() {
        if (texture != 0) {
            GLuint id = texture;
            glDeleteTextures(1, &id);
            texture = 0;
        }
        texWidth = 0;
        texHeight = 0;
        textureDirty = hasFrame;
    }

    size_t readRingLocked(unsigned char *out, size_t size) {
        size_t got = std::min(size, audioRingSize);
        if (got == 0 || audioRing.empty()) {
            return 0;
        }
        size_t first = std::min(got, audioRing.size() - audioRingHead);
        std::memcpy(out, audioRing.data() + audioRingHead, first);
        if (got > first) {
            std::memcpy(out + first, audioRing.data(), got - first);
        }
        audioRingHead = (audioRingHead + got) % audioRing.size();
        audioRingSize -= got;
        return got;
    }

    void writeRingLocked(const unsigned char *data, size_t size) {
        if (audioRing.empty() || size == 0) {
            return;
        }
        size_t room = audioRing.size() - audioRingSize;
        size_t count = std::min(size, room);
        if (count == 0) {
            return;
        }
        size_t tail = (audioRingHead + audioRingSize) % audioRing.size();
        size_t first = std::min(count, audioRing.size() - tail);
        std::memcpy(audioRing.data() + tail, data, first);
        if (count > first) {
            std::memcpy(audioRing.data(), data + first, count - first);
        }
        audioRingSize += count;
    }

    void applyVolume(unsigned char *data, size_t size) {
        float gain = volume.load();
        if (gain >= 0.999f) {
            return;
        }
        if (gain <= 0.0f) {
            std::memset(data, 0, size);
            return;
        }
        size_t samples = size / 2;
        for (size_t i = 0; i < samples; ++i) {
            int16_t sample = 0;
            std::memcpy(&sample, data + i * 2, 2);
            sample = static_cast<int16_t>(static_cast<float>(sample) * gain);
            std::memcpy(data + i * 2, &sample, 2);
        }
    }

    void fillAudioBufferLocked(size_t index) {
        auto &buffer = audioBuffers[index];
        if (buffer.empty()) {
            return;
        }
        size_t got = readRingLocked(buffer.data(), buffer.size());
        if (got < buffer.size()) {
            std::memset(buffer.data() + got, 0, buffer.size() - got);
        }
        applyVolume(buffer.data(), buffer.size());
    }

    static void audioCallbackEntry(SLAndroidSimpleBufferQueueItf, void *context) {
        if (context) {
            static_cast<Impl *>(context)->onAudioBufferConsumed();
        }
    }

    void onAudioBufferConsumed() {
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        if (!audioQueueStarted || !audioOutputReady || !slBufferQueue) {
            return;
        }
        size_t index = audioNextBuffer % kAudioBufferCount;
        ++audioNextBuffer;
        if (audioEos.load() && audioRingSize == 0) {
            audioQueueStarted = false;
            audioPlayStatePlaying = false;
            return;
        }
        auto &buffer = audioBuffers[index];
        if (buffer.empty()) {
            return;
        }
        fillAudioBufferLocked(index);
        (*slBufferQueue)
            ->Enqueue(slBufferQueue, buffer.data(), static_cast<SLuint32>(buffer.size()));
    }

    void destroyAudioOutput() {
        {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            audioQueueStarted = false;
            audioPlayStatePlaying = false;
            audioNextBuffer = 0;
            audioRingHead = 0;
            audioRingSize = 0;
        }
        if (slPlay) {
            (*slPlay)->SetPlayState(slPlay, SL_PLAYSTATE_STOPPED);
        }
        if (slPlayerObject) {
            (*slPlayerObject)->Destroy(slPlayerObject);
            slPlayerObject = nullptr;
        }
        slPlay = nullptr;
        slBufferQueue = nullptr;
        if (slOutputMix) {
            (*slOutputMix)->Destroy(slOutputMix);
            slOutputMix = nullptr;
        }
        if (slEngineObject) {
            (*slEngineObject)->Destroy(slEngineObject);
            slEngineObject = nullptr;
        }
        slEngine = nullptr;
        audioOutputReady = false;
        audioOutputRate = 0;
        audioOutputChannels = 0;
        for (auto &buffer : audioBuffers) {
            buffer.clear();
        }
    }

    bool ensureAudioOutput() {
        if (audioOutputReady) {
            return true;
        }
        if (audioSampleRate <= 0 || audioChannels <= 0) {
            return false;
        }
        int channels = audioChannels >= 2 ? 2 : 1;
        SLresult result =
            slCreateEngine(&slEngineObject, 0, nullptr, 0, nullptr, nullptr);
        if (result != SL_RESULT_SUCCESS || !slEngineObject) {
            audioError = "cannot create audio engine";
            destroyAudioOutput();
            audioAvailable = false;
            return false;
        }
        if ((*slEngineObject)->Realize(slEngineObject, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*slEngineObject)->GetInterface(slEngineObject, SL_IID_ENGINE, &slEngine) !=
                SL_RESULT_SUCCESS) {
            audioError = "cannot initialize audio engine";
            destroyAudioOutput();
            audioAvailable = false;
            return false;
        }
        if ((*slEngine)->CreateOutputMix(slEngine, &slOutputMix, 0, nullptr, nullptr) !=
                SL_RESULT_SUCCESS ||
            !slOutputMix ||
            (*slOutputMix)->Realize(slOutputMix, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) {
            audioError = "cannot create audio output";
            destroyAudioOutput();
            audioAvailable = false;
            return false;
        }

        SLDataLocator_AndroidSimpleBufferQueue queueLocator = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
            static_cast<SLuint32>(kAudioBufferCount)};
        SLDataFormat_PCM pcmFormat = {};
        pcmFormat.formatType = SL_DATAFORMAT_PCM;
        pcmFormat.numChannels = static_cast<SLuint32>(channels);
        pcmFormat.samplesPerSec = static_cast<SLuint32>(audioSampleRate) * 1000;
        pcmFormat.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
        pcmFormat.containerSize = 16;
        pcmFormat.channelMask =
            channels == 1 ? SL_SPEAKER_FRONT_CENTER
                          : (SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT);
        pcmFormat.endianness = SL_BYTEORDER_LITTLEENDIAN;
        SLDataSource source = {&queueLocator, &pcmFormat};
        SLDataLocator_OutputMix outputLocator = {SL_DATALOCATOR_OUTPUTMIX, slOutputMix};
        SLDataSink sink = {&outputLocator, nullptr};
        const SLInterfaceID interfaceIds[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean interfaceRequired[] = {SL_BOOLEAN_TRUE};
        result = (*slEngine)
                     ->CreateAudioPlayer(slEngine, &slPlayerObject, &source, &sink, 1,
                                         interfaceIds, interfaceRequired);
        if (result != SL_RESULT_SUCCESS || !slPlayerObject ||
            (*slPlayerObject)->Realize(slPlayerObject, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*slPlayerObject)->GetInterface(slPlayerObject, SL_IID_PLAY, &slPlay) !=
                SL_RESULT_SUCCESS ||
            (*slPlayerObject)
                    ->GetInterface(slPlayerObject, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &slBufferQueue) !=
                SL_RESULT_SUCCESS ||
            !slPlay || !slBufferQueue) {
            audioError = "cannot create audio player";
            destroyAudioOutput();
            audioAvailable = false;
            return false;
        }
        (*slBufferQueue)->RegisterCallback(slBufferQueue, &Impl::audioCallbackEntry, this);
        for (auto &buffer : audioBuffers) {
            buffer.resize(kAudioBufferBytes);
        }
        audioOutputReady = true;
        audioOutputRate = audioSampleRate;
        audioOutputChannels = channels;
        return true;
    }

    void pauseAudioOutput() {
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        if (slPlay && audioPlayStatePlaying) {
            (*slPlay)->SetPlayState(slPlay, SL_PLAYSTATE_PAUSED);
        }
        audioPlayStatePlaying = false;
    }

    void resetAudioQueueAndRing() {
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        audioQueueStarted = false;
        audioPlayStatePlaying = false;
        audioNextBuffer = 0;
        audioRingHead = 0;
        audioRingSize = 0;
        if (slPlay) {
            (*slPlay)->SetPlayState(slPlay, SL_PLAYSTATE_PAUSED);
        }
        if (slBufferQueue) {
            (*slBufferQueue)->Clear(slBufferQueue);
        }
    }

    void startAudioQueue() {
        if (!audioOutputReady || !slPlay || !slBufferQueue) {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        (*slBufferQueue)->Clear(slBufferQueue);
        audioNextBuffer = 0;
        for (size_t i = 0; i < static_cast<size_t>(kAudioBufferCount); ++i) {
            fillAudioBufferLocked(i);
            (*slBufferQueue)
                ->Enqueue(slBufferQueue, audioBuffers[i].data(),
                          static_cast<SLuint32>(audioBuffers[i].size()));
        }
        audioQueueStarted = true;
        (*slPlay)->SetPlayState(slPlay, SL_PLAYSTATE_PLAYING);
        audioPlayStatePlaying = true;
    }

    void readAudioOutputFormat() {
        if (!audioCodec) {
            return;
        }
        AMediaFormat *outputFormat = AMediaCodec_getOutputFormat(audioCodec);
        if (!outputFormat) {
            return;
        }
        int32_t value = 0;
        if (AMediaFormat_getInt32(outputFormat, AMEDIAFORMAT_KEY_SAMPLE_RATE, &value) &&
            value > 0) {
            audioSampleRate = value;
        }
        if (AMediaFormat_getInt32(outputFormat, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &value) &&
            value > 0) {
            audioChannels = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "pcm-encoding", &value) && value > 0) {
            audioPcmEncoding = value;
        }
        AMediaFormat_delete(outputFormat);
        if (audioPcmEncoding != kAudioPcm16Bit && audioPcmEncoding != kAudioPcm8Bit &&
            audioPcmEncoding != kAudioPcmFloat) {
            audioError = "unsupported audio PCM encoding";
            audioAvailable = false;
            return;
        }
        int channels = audioChannels >= 2 ? 2 : 1;
        if (audioOutputReady &&
            (audioSampleRate != audioOutputRate || channels != audioOutputChannels)) {
            resetAudioQueueAndRing();
            destroyAudioOutput();
        }
    }

    void releaseAudioCodec() {
        if (audioCodec) {
            if (audioCodecStarted) {
                AMediaCodec_stop(audioCodec);
            }
            AMediaCodec_delete(audioCodec);
            audioCodec = nullptr;
        }
        audioCodecStarted = false;
        if (audioExtractor) {
            AMediaExtractor_delete(audioExtractor);
            audioExtractor = nullptr;
        }
        if (audioFd >= 0) {
            ::close(audioFd);
            audioFd = -1;
        }
        audioTrack = -1;
        audioSampleRate = 0;
        audioChannels = 0;
        audioDurationUs = 0.0;
        audioPcmEncoding = kAudioPcm16Bit;
        audioInputEos = false;
        audioExtractorEnded = false;
        audioEos = false;
        audioAvailable = false;
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        audioRingHead = 0;
        audioRingSize = 0;
        audioRing.clear();
    }

    bool setupAudioDecoder() {
        audioExtractor = AMediaExtractor_new();
        if (!audioExtractor) {
            audioError = "cannot create audio extractor";
            return false;
        }
        audioFd = ::open(sourcePath.c_str(), O_RDONLY);
        if (audioFd < 0) {
            audioError = "cannot open audio source";
            releaseAudioCodec();
            return false;
        }
        struct stat sourceInfo {};
        if (fstat(audioFd, &sourceInfo) != 0 || sourceInfo.st_size <= 0 ||
            AMediaExtractor_setDataSourceFd(audioExtractor, audioFd, 0,
                                            static_cast<off64_t>(sourceInfo.st_size)) !=
                AMEDIA_OK) {
            audioError = "cannot read audio source";
            releaseAudioCodec();
            return false;
        }

        AMediaFormat *trackFormat = nullptr;
        std::string mime;
        size_t count = AMediaExtractor_getTrackCount(audioExtractor);
        for (size_t i = 0; i < count; ++i) {
            AMediaFormat *candidate = AMediaExtractor_getTrackFormat(audioExtractor, i);
            if (!candidate) {
                continue;
            }
            const char *trackMime = nullptr;
            bool isAudio =
                AMediaFormat_getString(candidate, AMEDIAFORMAT_KEY_MIME, &trackMime) &&
                trackMime && std::strncmp(trackMime, "audio/", 6) == 0;
            if (isAudio && !trackFormat) {
                trackFormat = candidate;
                audioTrack = static_cast<int>(i);
                mime = trackMime;
            } else {
                AMediaFormat_delete(candidate);
            }
        }
        if (!trackFormat) {
            audioError = "no audio track";
            releaseAudioCodec();
            return false;
        }
        if (AMediaExtractor_selectTrack(audioExtractor, static_cast<size_t>(audioTrack)) !=
            AMEDIA_OK) {
            AMediaFormat_delete(trackFormat);
            audioError = "cannot select audio track";
            releaseAudioCodec();
            return false;
        }
        int32_t value = 0;
        int64_t audioDuration = 0;
        if (AMediaFormat_getInt32(trackFormat, AMEDIAFORMAT_KEY_SAMPLE_RATE, &value) &&
            value > 0) {
            audioSampleRate = value;
        }
        if (AMediaFormat_getInt32(trackFormat, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &value) &&
            value > 0) {
            audioChannels = value;
        }
        if (AMediaFormat_getInt64(trackFormat, AMEDIAFORMAT_KEY_DURATION, &audioDuration) &&
            audioDuration > 0) {
            audioDurationUs = static_cast<double>(audioDuration);
        }
        audioPcmEncoding = kAudioPcm16Bit;

        audioCodec = AMediaCodec_createDecoderByType(mime.c_str());
        if (!audioCodec) {
            AMediaFormat_delete(trackFormat);
            audioError = "no audio decoder for " + mime;
            releaseAudioCodec();
            return false;
        }
        if (AMediaCodec_configure(audioCodec, trackFormat, nullptr, nullptr, 0) != AMEDIA_OK) {
            AMediaFormat_delete(trackFormat);
            audioError = "cannot configure audio decoder";
            releaseAudioCodec();
            return false;
        }
        AMediaFormat_delete(trackFormat);
        if (AMediaCodec_start(audioCodec) != AMEDIA_OK) {
            audioError = "cannot start audio decoder";
            releaseAudioCodec();
            return false;
        }
        audioCodecStarted = true;
        audioInputEos = false;
        audioExtractorEnded = false;
        audioEos = false;
        {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            audioRing.assign(kAudioRingCapacity, 0);
            audioRingHead = 0;
            audioRingSize = 0;
        }
        audioAvailable = true;
        return true;
    }

    void appendPcm(const unsigned char *data, size_t size) {
        if (!data || size == 0 || !audioAvailable) {
            return;
        }
        int channels = audioChannels > 0 ? audioChannels : 1;
        int outputChannels = channels >= 2 ? 2 : 1;
        if (!ensureAudioOutput()) {
            return;
        }
        std::vector<unsigned char> converted;
        const unsigned char *pcm = data;
        size_t pcmSize = 0;
        if (audioPcmEncoding == kAudioPcmFloat) {
            size_t frameBytes = sizeof(float) * static_cast<size_t>(channels);
            size_t frames = size / frameBytes;
            converted.resize(frames * static_cast<size_t>(outputChannels) * 2);
            for (size_t frame = 0; frame < frames; ++frame) {
                for (int channel = 0; channel < outputChannels; ++channel) {
                    float sample = 0.0f;
                    std::memcpy(&sample,
                                data + frame * frameBytes + static_cast<size_t>(channel) * sizeof(float),
                                sizeof(float));
                    sample = sample < -1.0f ? -1.0f : (sample > 1.0f ? 1.0f : sample);
                    int16_t value = static_cast<int16_t>(
                        sample >= 0.0f ? sample * 32767.0f : sample * 32768.0f);
                    std::memcpy(converted.data() +
                                    (frame * static_cast<size_t>(outputChannels) + channel) * 2,
                                &value, 2);
                }
            }
            pcm = converted.data();
            pcmSize = converted.size();
        } else if (audioPcmEncoding == kAudioPcm8Bit) {
            size_t frames = size / static_cast<size_t>(channels);
            converted.resize(frames * static_cast<size_t>(outputChannels) * 2);
            for (size_t frame = 0; frame < frames; ++frame) {
                for (int channel = 0; channel < outputChannels; ++channel) {
                    int sample = static_cast<int>(data[frame * channels + channel]) - 128;
                    int16_t value = static_cast<int16_t>(sample << 8);
                    std::memcpy(converted.data() +
                                    (frame * static_cast<size_t>(outputChannels) + channel) * 2,
                                &value, 2);
                }
            }
            pcm = converted.data();
            pcmSize = converted.size();
        } else if (channels <= 2) {
            size_t frameBytes = static_cast<size_t>(channels) * 2;
            pcmSize = (size / frameBytes) * frameBytes;
        } else {
            size_t frames = size / (static_cast<size_t>(channels) * 2);
            converted.resize(frames * static_cast<size_t>(outputChannels) * 2);
            for (size_t frame = 0; frame < frames; ++frame) {
                for (int channel = 0; channel < outputChannels; ++channel) {
                    const unsigned char *source =
                        data + (frame * channels + channel) * 2;
                    unsigned char *target =
                        converted.data() +
                        (frame * static_cast<size_t>(outputChannels) + channel) * 2;
                    std::memcpy(target, source, 2);
                }
            }
            pcm = converted.data();
            pcmSize = converted.size();
        }
        if (pcmSize == 0) {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        writeRingLocked(pcm, pcmSize);
    }

    bool decodeAudioChunkOnce() {
        if (!audioCodec || !audioExtractor || audioEos) {
            return false;
        }
        bool progressed = false;
        for (int n = 0; n < 6 && !audioInputEos; ++n) {
            ssize_t inputIndex = AMediaCodec_dequeueInputBuffer(audioCodec, 0);
            if (inputIndex < 0) {
                break;
            }
            size_t inputSize = 0;
            unsigned char *inputBuffer =
                AMediaCodec_getInputBuffer(audioCodec, static_cast<size_t>(inputIndex),
                                           &inputSize);
            if (!inputBuffer) {
                AMediaCodec_queueInputBuffer(audioCodec, static_cast<size_t>(inputIndex), 0, 0,
                                             0, 0);
                continue;
            }
            if (audioExtractorEnded) {
                AMediaCodec_queueInputBuffer(
                    audioCodec, static_cast<size_t>(inputIndex), 0, 0, 0,
                    AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                audioInputEos = true;
                progressed = true;
                break;
            }
            ssize_t sampleSize =
                AMediaExtractor_readSampleData(audioExtractor, inputBuffer, inputSize);
            if (sampleSize < 0) {
                AMediaCodec_queueInputBuffer(
                    audioCodec, static_cast<size_t>(inputIndex), 0, 0, 0,
                    AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                audioInputEos = true;
                progressed = true;
                break;
            }
            int64_t ptsUs = AMediaExtractor_getSampleTime(audioExtractor);
            AMediaCodec_queueInputBuffer(audioCodec, static_cast<size_t>(inputIndex), 0,
                                         static_cast<size_t>(sampleSize),
                                         static_cast<uint64_t>(ptsUs), 0);
            if (!AMediaExtractor_advance(audioExtractor)) {
                audioExtractorEnded = true;
            }
            progressed = true;
        }

        for (int n = 0; n < 8; ++n) {
            AMediaCodecBufferInfo info {};
            ssize_t outputIndex = AMediaCodec_dequeueOutputBuffer(audioCodec, &info, 0);
            if (outputIndex == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
                readAudioOutputFormat();
                progressed = true;
                continue;
            }
            if (outputIndex == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
                continue;
            }
            if (outputIndex == AMEDIACODEC_INFO_TRY_AGAIN_LATER) {
                break;
            }
            if (outputIndex < 0) {
                break;
            }
            if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) {
                AMediaCodec_releaseOutputBuffer(audioCodec, static_cast<size_t>(outputIndex),
                                                false);
                audioEos = true;
                progressed = true;
                break;
            }
            size_t outputSize = 0;
            unsigned char *outputBuffer =
                AMediaCodec_getOutputBuffer(audioCodec, static_cast<size_t>(outputIndex),
                                            &outputSize);
            bool wrote = false;
            if (outputBuffer && info.size > 0 &&
                static_cast<size_t>(info.offset) + static_cast<size_t>(info.size) <=
                    outputSize) {
                appendPcm(outputBuffer + info.offset, static_cast<size_t>(info.size));
                wrote = true;
                progressed = true;
            }
            AMediaCodec_releaseOutputBuffer(audioCodec, static_cast<size_t>(outputIndex),
                                            false);
            if (wrote) {
                return true;
            }
        }
        return progressed;
    }

    void fillAudioRing() {
        if (!audioAvailable || !audioEnabled || !audioCodec) {
            return;
        }
        if (!ensureAudioOutput()) {
            return;
        }
        for (int i = 0; i < 24 && !audioEos; ++i) {
            size_t freeBytes = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(audioMutex);
                freeBytes = audioRing.size() - audioRingSize;
            }
            if (freeBytes < kAudioDecodeMargin) {
                break;
            }
            if (!decodeAudioChunkOnce()) {
                break;
            }
        }
    }

    void updateAudioPlayback() {
        if (!audioAvailable || !audioEnabled) {
            return;
        }
        fillAudioRing();
        if (!audioOutputReady) {
            return;
        }
        if (!audioQueueStarted) {
            size_t bufferedBytes = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(audioMutex);
                bufferedBytes = audioRingSize;
            }
            if (audioEos.load() && bufferedBytes == 0) {
                return;
            }
            startAudioQueue();
            return;
        }
        if (!audioPlayStatePlaying) {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            if (slPlay) {
                (*slPlay)->SetPlayState(slPlay, SL_PLAYSTATE_PLAYING);
                audioPlayStatePlaying = true;
            }
        }
    }

    void seekAudioTo(double targetUs) {
        if (!audioAvailable || !audioCodec || !audioExtractor) {
            return;
        }
        resetAudioQueueAndRing();
        AMediaCodec_flush(audioCodec);
        audioInputEos = false;
        audioExtractorEnded = false;
        audioEos = false;
        int64_t target = static_cast<int64_t>(std::max(0.0, targetUs));
        if (AMediaExtractor_seekTo(audioExtractor, target,
                                   AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC) != AMEDIA_OK) {
            audioError = "cannot seek audio";
            audioAvailable = false;
        }
    }

    void audioOnInternal() {
        if (!audioAvailable || audioEnabled) {
            return;
        }
        audioEnabled = true;
        if (initialized) {
            seekAudioTo(positionUs);
        }
    }

    void audioOffInternal() {
        if (!audioEnabled) {
            return;
        }
        audioEnabled = false;
        resetAudioQueueAndRing();
    }

    void readOutputFormat() {
        AMediaFormat *outputFormat = AMediaCodec_getOutputFormat(codec);
        if (!outputFormat) {
            return;
        }
        int32_t value = 0;
        if (AMediaFormat_getInt32(outputFormat, AMEDIAFORMAT_KEY_WIDTH, &value) && value > 0) {
            videoFormatWidth = value;
        }
        if (AMediaFormat_getInt32(outputFormat, AMEDIAFORMAT_KEY_HEIGHT, &value) && value > 0) {
            videoFormatHeight = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "color-format", &value)) {
            colorFormat = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "stride", &value) && value > 0) {
            stride = value;
        } else {
            stride = videoFormatWidth;
        }
        if (AMediaFormat_getInt32(outputFormat, "slice-height", &value) && value > 0) {
            sliceHeight = value;
        } else {
            sliceHeight = videoFormatHeight;
        }
        if (AMediaFormat_getInt32(outputFormat, "rotation-degrees", &value)) {
            rotationDegrees = normalizeRotation(value);
        }

        cropLeft = 0;
        cropTop = 0;
        cropRight = videoFormatWidth - 1;
        cropBottom = videoFormatHeight - 1;
        if (AMediaFormat_getInt32(outputFormat, "crop-left", &value)) {
            cropLeft = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "crop-top", &value)) {
            cropTop = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "crop-right", &value)) {
            cropRight = value;
        }
        if (AMediaFormat_getInt32(outputFormat, "crop-bottom", &value)) {
            cropBottom = value;
        }
        if (stride <= 0) {
            stride = std::max(videoFormatWidth, cropRight + 1);
        }
        if (sliceHeight <= 0) {
            sliceHeight = std::max(videoFormatHeight, cropBottom + 1);
        }
        outputFormatReady = true;
        AMediaFormat_delete(outputFormat);
    }

    void computeTargetSize(int nativeWidth, int nativeHeight, int &outputWidth,
                           int &outputHeight) const {
        if (nativeWidth <= 0 || nativeHeight <= 0) {
            outputWidth = 0;
            outputHeight = 0;
            return;
        }
        int nativeMax = std::max(nativeWidth, nativeHeight);
        float drawWidth = 0.0f;
        float drawHeight = 0.0f;
        computeDrawSize(nativeWidth, nativeHeight,
                        std::isfinite(height) ? height : 0.0f,
                        std::isfinite(width) ? width : 0.0f,
                        drawWidth, drawHeight);
        double scaleX = static_cast<double>(drawWidth) / static_cast<double>(nativeWidth);
        double scaleY = static_cast<double>(drawHeight) / static_cast<double>(nativeHeight);
        double scale = std::min(scaleX, scaleY);
        double edgeScale = static_cast<double>(kMaxVideoDecodeEdge) /
                           static_cast<double>(nativeMax);
        double pixelScale = std::sqrt(static_cast<double>(kMaxVideoDecodePixels) /
                                      (static_cast<double>(nativeWidth) *
                                       static_cast<double>(nativeHeight)));
        scale = std::min(scale, std::min(edgeScale, pixelScale));
        if (!(scale > 0.0) || !std::isfinite(scale)) {
            scale = 1.0;
        }
        int targetWidth = static_cast<int>(std::lround(static_cast<double>(nativeWidth) * scale));
        int targetHeight =
            static_cast<int>(std::lround(static_cast<double>(nativeHeight) * scale));
        outputWidth = std::max(1, std::min(nativeWidth, targetWidth));
        outputHeight = std::max(1, std::min(nativeHeight, targetHeight));
    }

    bool convertLayout(const unsigned char *data, size_t size, bool semiPlanar, int64_t ptsUs,
                       Frame &out) {
        int32_t croppedWidth = cropRight - cropLeft + 1;
        int32_t croppedHeight = cropBottom - cropTop + 1;
        if (croppedWidth <= 0 || croppedHeight <= 0) {
            croppedWidth = videoFormatWidth;
            croppedHeight = videoFormatHeight;
            cropLeft = 0;
            cropTop = 0;
            cropRight = croppedWidth - 1;
            cropBottom = croppedHeight - 1;
        }
        if (croppedWidth <= 0 || croppedHeight <= 0) {
            return false;
        }

        int32_t rowStride = stride > 0 ? stride : videoFormatWidth;
        int32_t rows = sliceHeight > 0 ? sliceHeight : videoFormatHeight;
        if (rowStride < cropRight + 1) {
            rowStride = cropRight + 1;
        }
        if (rows < cropBottom + 1) {
            rows = cropBottom + 1;
        }
        if (rowStride <= 0 || rows <= 0) {
            return false;
        }

        int32_t chromaRows = (rows + 1) / 2;
        size_t uvStart = static_cast<size_t>(rowStride) * static_cast<size_t>(rows);
        size_t required = 0;
        int32_t chromaStride = 0;
        size_t vStart = 0;
        if (semiPlanar) {
            required = uvStart + static_cast<size_t>(rowStride) *
                                     static_cast<size_t>(chromaRows);
        } else {
            chromaStride = (rowStride + 1) / 2;
            vStart = uvStart + static_cast<size_t>(chromaStride) *
                                   static_cast<size_t>(chromaRows);
            required = vStart + static_cast<size_t>(chromaStride) *
                                    static_cast<size_t>(chromaRows);
        }
        if (size < required) {
            return false;
        }

        bool swapAxes = rotationDegrees == 90 || rotationDegrees == 270;
        int nativeWidth = swapAxes ? croppedHeight : croppedWidth;
        int nativeHeight = swapAxes ? croppedWidth : croppedHeight;
        int outputWidth = 0;
        int outputHeight = 0;
        computeTargetSize(nativeWidth, nativeHeight, outputWidth, outputHeight);
        out.width = outputWidth;
        out.height = outputHeight;
        out.ptsUs = ptsUs;
        out.rgba.resize(static_cast<size_t>(outputWidth) * static_cast<size_t>(outputHeight) * 4);

        mapX.resize(static_cast<size_t>(outputWidth));
        chromaX.resize(static_cast<size_t>(outputWidth));
        mapY.resize(static_cast<size_t>(outputHeight));
        chromaY.resize(static_cast<size_t>(outputHeight));

        if (!swapAxes) {
            for (int x = 0; x < outputWidth; ++x) {
                int rotatedX = static_cast<int>(
                    static_cast<int64_t>(x) * static_cast<int64_t>(nativeWidth) /
                    static_cast<int64_t>(outputWidth));
                int sx = rotationDegrees == 180 ? croppedWidth - 1 - rotatedX : rotatedX;
                int sourceX = cropLeft + sx;
                if (sourceX < 0) {
                    sourceX = 0;
                } else if (sourceX >= rowStride) {
                    sourceX = rowStride - 1;
                }
                mapX[static_cast<size_t>(x)] = sourceX;
                chromaX[static_cast<size_t>(x)] = sourceX / 2;
            }
            for (int y = 0; y < outputHeight; ++y) {
                int rotatedY = static_cast<int>(
                    static_cast<int64_t>(y) * static_cast<int64_t>(nativeHeight) /
                    static_cast<int64_t>(outputHeight));
                int sy = rotationDegrees == 180 ? croppedHeight - 1 - rotatedY : rotatedY;
                int sourceY = cropTop + sy;
                if (sourceY < 0) {
                    sourceY = 0;
                } else if (sourceY >= rows) {
                    sourceY = rows - 1;
                }
                mapY[static_cast<size_t>(y)] = sourceY;
                chromaY[static_cast<size_t>(y)] = sourceY / 2;
            }
        } else {
            for (int x = 0; x < outputWidth; ++x) {
                int rotatedX = static_cast<int>(
                    static_cast<int64_t>(x) * static_cast<int64_t>(nativeWidth) /
                    static_cast<int64_t>(outputWidth));
                int sy = rotationDegrees == 90 ? croppedHeight - 1 - rotatedX : rotatedX;
                int sourceY = cropTop + sy;
                if (sourceY < 0) {
                    sourceY = 0;
                } else if (sourceY >= rows) {
                    sourceY = rows - 1;
                }
                mapX[static_cast<size_t>(x)] = sourceY;
                chromaX[static_cast<size_t>(x)] = sourceY / 2;
            }
            for (int y = 0; y < outputHeight; ++y) {
                int rotatedY = static_cast<int>(
                    static_cast<int64_t>(y) * static_cast<int64_t>(nativeHeight) /
                    static_cast<int64_t>(outputHeight));
                int sx = rotationDegrees == 90 ? rotatedY : croppedWidth - 1 - rotatedY;
                int sourceX = cropLeft + sx;
                if (sourceX < 0) {
                    sourceX = 0;
                } else if (sourceX >= rowStride) {
                    sourceX = rowStride - 1;
                }
                mapY[static_cast<size_t>(y)] = sourceX;
                chromaY[static_cast<size_t>(y)] = sourceX / 2;
            }
        }

        const YuvTables &tables = yuvTables();
        size_t outputStride = static_cast<size_t>(outputWidth) * 4;
        if (!swapAxes) {
            for (int y = 0; y < outputHeight; ++y) {
                int sourceY = mapY[static_cast<size_t>(y)];
                int chromaRow = chromaY[static_cast<size_t>(y)];
                const unsigned char *yRow = data + static_cast<size_t>(sourceY) * rowStride;
                unsigned char *dst = out.rgba.data() + static_cast<size_t>(y) * outputStride;
                if (semiPlanar) {
                    const unsigned char *uvRow =
                        data + uvStart + static_cast<size_t>(chromaRow) * rowStride;
                    for (int x = 0; x < outputWidth; ++x) {
                        size_t xi = static_cast<size_t>(x);
                        unsigned char luma = yRow[mapX[xi]];
                        size_t chromaOffset = static_cast<size_t>(chromaX[xi]) * 2;
                        writeRgba(dst, luma, uvRow[chromaOffset], uvRow[chromaOffset + 1], tables);
                        dst += 4;
                    }
                } else {
                    const unsigned char *uRow =
                        data + uvStart + static_cast<size_t>(chromaRow) * chromaStride;
                    const unsigned char *vRow =
                        data + vStart + static_cast<size_t>(chromaRow) * chromaStride;
                    for (int x = 0; x < outputWidth; ++x) {
                        size_t xi = static_cast<size_t>(x);
                        unsigned char luma = yRow[mapX[xi]];
                        size_t chromaOffset = static_cast<size_t>(chromaX[xi]);
                        writeRgba(dst, luma, uRow[chromaOffset], vRow[chromaOffset], tables);
                        dst += 4;
                    }
                }
            }
        } else {
            for (int y = 0; y < outputHeight; ++y) {
                int sourceX = mapY[static_cast<size_t>(y)];
                int chromaCol = chromaY[static_cast<size_t>(y)];
                unsigned char *dst = out.rgba.data() + static_cast<size_t>(y) * outputStride;
                if (semiPlanar) {
                    for (int x = 0; x < outputWidth; ++x) {
                        size_t xi = static_cast<size_t>(x);
                        int sourceY = mapX[xi];
                        int chromaRow = chromaX[xi];
                        const unsigned char *yRow =
                            data + static_cast<size_t>(sourceY) * rowStride;
                        size_t chromaOffset =
                            uvStart + static_cast<size_t>(chromaRow) * rowStride +
                            static_cast<size_t>(chromaCol) * 2;
                        writeRgba(dst, yRow[sourceX], data[chromaOffset],
                                  data[chromaOffset + 1], tables);
                        dst += 4;
                    }
                } else {
                    for (int x = 0; x < outputWidth; ++x) {
                        size_t xi = static_cast<size_t>(x);
                        int sourceY = mapX[xi];
                        int chromaRow = chromaX[xi];
                        const unsigned char *yRow =
                            data + static_cast<size_t>(sourceY) * rowStride;
                        size_t chromaOffset = static_cast<size_t>(chromaRow) * chromaStride +
                                              static_cast<size_t>(chromaCol);
                        writeRgba(dst, yRow[sourceX], data[uvStart + chromaOffset],
                                  data[vStart + chromaOffset], tables);
                        dst += 4;
                    }
                }
            }
        }
        return true;
    }

    bool convertFrame(const unsigned char *data, size_t size, int64_t ptsUs, Frame &out) {
        bool fixedSemiPlanar = colorFormat == kColorFormatYuv420SemiPlanar ||
                               colorFormat == kColorFormatYuv420PackedSemiPlanar;
        bool fixedPlanar = colorFormat == kColorFormatYuv420Planar ||
                           colorFormat == kColorFormatYuv420PackedPlanar;
        if (fixedSemiPlanar) {
            return convertLayout(data, size, true, ptsUs, out);
        }
        if (fixedPlanar) {
            return convertLayout(data, size, false, ptsUs, out);
        }
        if (colorFormat == kColorFormatYuv420Flexible) {
            if (convertLayout(data, size, true, ptsUs, out)) {
                return true;
            }
            return convertLayout(data, size, false, ptsUs, out);
        }
        if (convertLayout(data, size, true, ptsUs, out)) {
            return true;
        }
        return convertLayout(data, size, false, ptsUs, out);
    }

    bool decodeNextFrame(Frame &out, int64_t timeoutUs, int64_t discardBeforeUs = -1) {
        if (!initialized || !codec) {
            return false;
        }
        auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::microseconds(std::max<int64_t>(timeoutUs, 0));
        while (true) {
            if (!inputEos) {
                for (int n = 0; n < 2 && !inputEos; ++n) {
                    ssize_t inputIndex = AMediaCodec_dequeueInputBuffer(codec, 0);
                    if (inputIndex < 0) {
                        break;
                    }
                    size_t inputSize = 0;
                    unsigned char *inputBuffer =
                        AMediaCodec_getInputBuffer(codec, static_cast<size_t>(inputIndex),
                                                   &inputSize);
                    if (!inputBuffer) {
                        AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(inputIndex), 0,
                                                     0, 0, 0);
                        continue;
                    }
                    if (extractorEnded) {
                        AMediaCodec_queueInputBuffer(
                            codec, static_cast<size_t>(inputIndex), 0, 0, 0,
                            AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                        inputEos = true;
                        break;
                    }
                    ssize_t sampleSize =
                        AMediaExtractor_readSampleData(extractor, inputBuffer, inputSize);
                    if (sampleSize < 0) {
                        AMediaCodec_queueInputBuffer(
                            codec, static_cast<size_t>(inputIndex), 0, 0, 0,
                            AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                        inputEos = true;
                        break;
                    }
                    int64_t ptsUs = AMediaExtractor_getSampleTime(extractor);
                    AMediaCodec_queueInputBuffer(
                        codec, static_cast<size_t>(inputIndex), 0,
                        static_cast<size_t>(sampleSize), static_cast<uint64_t>(ptsUs), 0);
                    if (!AMediaExtractor_advance(extractor)) {
                        extractorEnded = true;
                    }
                }
            }

            for (int n = 0; n < 8; ++n) {
                AMediaCodecBufferInfo info {};
                ssize_t outputIndex = AMediaCodec_dequeueOutputBuffer(codec, &info, 0);
                if (outputIndex == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
                    readOutputFormat();
                    continue;
                }
                if (outputIndex == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED) {
                    continue;
                }
                if (outputIndex == AMEDIACODEC_INFO_TRY_AGAIN_LATER) {
                    break;
                }
                if (outputIndex < 0) {
                    break;
                }
                size_t outputSize = 0;
                unsigned char *outputBuffer =
                    AMediaCodec_getOutputBuffer(codec, static_cast<size_t>(outputIndex),
                                                &outputSize);
                if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) {
                    AMediaCodec_releaseOutputBuffer(codec, static_cast<size_t>(outputIndex),
                                                    false);
                    eos = true;
                    return false;
                }
                bool converted = false;
                bool discard = static_cast<int64_t>(info.presentationTimeUs) < discardBeforeUs;
                if (!discard && outputBuffer) {
                    size_t offset = static_cast<size_t>(info.offset);
                    size_t length = static_cast<size_t>(info.size);
                    if (offset + length <= outputSize) {
                        converted = convertFrame(outputBuffer + offset, length,
                                                 static_cast<int64_t>(info.presentationTimeUs),
                                                 out);
                    }
                }
                AMediaCodec_releaseOutputBuffer(codec, static_cast<size_t>(outputIndex), false);
                if (discard) {
                    continue;
                }
                if (!converted) {
                    error = "unsupported video frame format";
                    return false;
                }
                return true;
            }

            if (std::chrono::steady_clock::now() >= deadline) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    void applyFrame(Frame &frame) {
        rgba.swap(frame.rgba);
        frameWidth = frame.width;
        frameHeight = frame.height;
        hasFrame = true;
        textureDirty = true;
    }

    void uploadTexture() {
        if (!hasFrame || rgba.empty() || frameWidth <= 0 || frameHeight <= 0) {
            return;
        }
        if (texture == 0) {
            GLuint id = 0;
            glGenTextures(1, &id);
            if (id == 0) {
                return;
            }
            texture = id;
            glBindTexture(GL_TEXTURE_2D, texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frameWidth, frameHeight, 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, rgba.data());
            texWidth = frameWidth;
            texHeight = frameHeight;
        } else {
            glBindTexture(GL_TEXTURE_2D, texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            if (texWidth != frameWidth || texHeight != frameHeight) {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, frameWidth, frameHeight, 0, GL_RGBA,
                             GL_UNSIGNED_BYTE, rgba.data());
                texWidth = frameWidth;
                texHeight = frameHeight;
            } else {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, frameWidth, frameHeight, GL_RGBA,
                                GL_UNSIGNED_BYTE, rgba.data());
            }
        }
        textureDirty = false;
    }

    bool seekToInternal(double targetUs) {
        if (!initialized || !extractor || !codec) {
            return false;
        }
        if (durationUs > 0.0) {
            if (targetUs < 0.0) {
                targetUs = 0.0;
            }
            double lastFrameUs = std::max(0.0, durationUs - frameIntervalUs);
            if (targetUs > lastFrameUs) {
                targetUs = lastFrameUs;
            }
        } else if (targetUs < 0.0) {
            targetUs = 0.0;
        }

        if (AMediaExtractor_seekTo(extractor, static_cast<int64_t>(targetUs),
                                   AMEDIAEXTRACTOR_SEEK_PREVIOUS_SYNC) != AMEDIA_OK) {
            error = "cannot seek video";
            return false;
        }
        AMediaCodec_flush(codec);
        inputEos = false;
        extractorEnded = false;
        eos = false;
        hasPending = false;
        pending = Frame{};
        positionUs = targetUs;
        wallPositionUs = targetUs;
        seekAudioTo(targetUs);

        int skipped = 0;
        while (skipped < 900) {
            Frame frame;
            if (!decodeNextFrame(frame, 50000, static_cast<int64_t>(targetUs) - 1000)) {
                break;
            }
            if (frame.ptsUs < static_cast<int64_t>(targetUs) - 1000) {
                ++skipped;
                continue;
            }
            applyFrame(frame);
            positionUs = static_cast<double>(frame.ptsUs);
            wallPositionUs = positionUs;
            lastPtsUs = positionUs;
            hasLastTick = false;
            return true;
        }
        return hasFrame;
    }

    bool openInternal() {
        if (initialized) {
            return true;
        }
        releaseCodec();
        error.clear();
        audioError.clear();
        hasAudioTrack = false;

        std::string resolved = resolveSourcePath(path, error);
        if (resolved.empty()) {
            failed = true;
            return false;
        }
        sourcePath = resolved;

        extractor = AMediaExtractor_new();
        if (!extractor) {
            fail("cannot create extractor");
            return false;
        }
        sourceFd = ::open(sourcePath.c_str(), O_RDONLY);
        if (sourceFd < 0) {
            fail("cannot open video: " + sourcePath);
            return false;
        }
        struct stat sourceInfo {};
        if (fstat(sourceFd, &sourceInfo) != 0 || sourceInfo.st_size <= 0) {
            fail("cannot open video: " + sourcePath);
            return false;
        }
        if (AMediaExtractor_setDataSourceFd(extractor, sourceFd, 0,
                                            static_cast<off64_t>(sourceInfo.st_size)) !=
            AMEDIA_OK) {
            fail("cannot open video: " + sourcePath);
            return false;
        }

        std::string mime;
        size_t trackCount = AMediaExtractor_getTrackCount(extractor);
        for (size_t i = 0; i < trackCount; ++i) {
            AMediaFormat *trackFormat = AMediaExtractor_getTrackFormat(extractor, i);
            if (!trackFormat) {
                continue;
            }
            const char *trackMime = nullptr;
            bool hasMime = AMediaFormat_getString(trackFormat, AMEDIAFORMAT_KEY_MIME, &trackMime) &&
                           trackMime;
            bool isVideo = hasMime && std::strncmp(trackMime, "video/", 6) == 0;
            bool isAudio = hasMime && std::strncmp(trackMime, "audio/", 6) == 0;
            if (isAudio) {
                hasAudioTrack = true;
            }
            if (isVideo && !format) {
                format = trackFormat;
                videoTrack = static_cast<int>(i);
                mime = trackMime;
            } else {
                AMediaFormat_delete(trackFormat);
            }
        }
        if (!format || videoTrack < 0) {
            fail("no video track");
            return false;
        }
        if (AMediaExtractor_selectTrack(extractor, static_cast<size_t>(videoTrack)) !=
            AMEDIA_OK) {
            fail("cannot select video track");
            return false;
        }

        durationUs = 0.0;
        int64_t duration = 0;
        if (AMediaFormat_getInt64(format, AMEDIAFORMAT_KEY_DURATION, &duration) && duration > 0) {
            durationUs = static_cast<double>(duration);
        }
        frameIntervalUs = 33333.333;
        float frameRate = 0.0f;
        if (AMediaFormat_getFloat(format, AMEDIAFORMAT_KEY_FRAME_RATE, &frameRate) &&
            frameRate > 0.1f) {
            frameIntervalUs = 1000000.0 / static_cast<double>(frameRate);
        }

        int32_t value = 0;
        videoFormatWidth = 0;
        videoFormatHeight = 0;
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_WIDTH, &value) && value > 0) {
            videoFormatWidth = value;
        }
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_HEIGHT, &value) && value > 0) {
            videoFormatHeight = value;
        }
        rotationDegrees = 0;
        if (AMediaFormat_getInt32(format, "rotation-degrees", &value)) {
            rotationDegrees = normalizeRotation(value);
        }

        stride = videoFormatWidth;
        sliceHeight = videoFormatHeight;
        cropLeft = 0;
        cropTop = 0;
        cropRight = std::max(0, videoFormatWidth - 1);
        cropBottom = std::max(0, videoFormatHeight - 1);
        colorFormat = kColorFormatYuv420SemiPlanar;
        outputFormatReady = false;

        codec = AMediaCodec_createDecoderByType(mime.c_str());
        if (!codec) {
            fail("no decoder for " + mime);
            return false;
        }
        if (AMediaCodec_configure(codec, format, nullptr, nullptr, 0) != AMEDIA_OK) {
            fail("cannot configure decoder");
            return false;
        }
        if (AMediaCodec_start(codec) != AMEDIA_OK) {
            fail("cannot start decoder");
            return false;
        }
        codecStarted = true;
        initialized = true;

        if (hasAudioTrack) {
            if (!setupAudioDecoder()) {
                ani::logMessage("video audio unavailable: %s", audioError.c_str());
            } else if (audioDurationUs > durationUs) {
                durationUs = audioDurationUs;
            }
        }

        inputEos = false;
        extractorEnded = false;
        eos = false;
        hasPending = false;
        pending = Frame{};
        hasFrame = false;
        rgba.clear();
        textureDirty = false;

        double startUs = resumePositionUs > 0.0 ? resumePositionUs : 0.0;
        resumePositionUs = 0.0;
        if (!seekToInternal(startUs)) {
            Frame frame;
            if (decodeNextFrame(frame, 150000)) {
                applyFrame(frame);
                positionUs = static_cast<double>(frame.ptsUs);
                wallPositionUs = positionUs;
                lastPtsUs = positionUs;
            } else {
                fail("cannot decode video");
                return false;
            }
        }
        failed = false;
        return true;
    }

    bool ensureOpen() {
        if (initialized) {
            return true;
        }
        if (failed) {
            return false;
        }
        return openInternal();
    }

    void updatePlayback() {
        if (!initialized) {
            return;
        }
        auto now = std::chrono::steady_clock::now();
        if (playing) {
            if (!hasLastTick) {
                lastTick = now;
                hasLastTick = true;
            }
            double elapsed = static_cast<double>(
                std::chrono::duration_cast<std::chrono::microseconds>(now - lastTick).count());
            lastTick = now;
            wallPositionUs += elapsed;
        } else {
            hasLastTick = false;
        }

        if (playing) {
            updateAudioPlayback();
        }

        if (!hasFrame && !hasPending && !eos) {
            if (decodeNextFrame(pending, 100000)) {
                applyFrame(pending);
                positionUs = static_cast<double>(pending.ptsUs);
                wallPositionUs = positionUs;
                lastPtsUs = positionUs;
            }
        }

        if (!playing) {
            return;
        }

        int budget = kVideoDecodeBudget;
        int64_t discardBefore = static_cast<int64_t>(
            std::max(0.0, wallPositionUs - std::max(frameIntervalUs * 2.0, 50000.0)));
        while (budget-- > 0) {
            if (!hasPending) {
                if (!decodeNextFrame(pending, 0, discardBefore)) {
                    if (eos) {
                        playing = false;
                        hasLastTick = false;
                        if (durationUs > 0.0) {
                            positionUs = durationUs;
                        }
                    }
                    break;
                }
                hasPending = true;
            }
            if (static_cast<double>(pending.ptsUs) <= wallPositionUs + 1000.0) {
                applyFrame(pending);
                positionUs = static_cast<double>(pending.ptsUs);
                lastPtsUs = positionUs;
                hasPending = false;
                continue;
            }
            break;
        }
    }

    void playInternal() {
        if (!ensureOpen()) {
            return;
        }
        bool atEnd = eos || (durationUs > 0.0 && positionUs >= durationUs - 10000.0);
        if (atEnd) {
            seekToInternal(0.0);
        }
        playing = true;
        hasLastTick = false;
        wallPositionUs = positionUs;
    }

    void pauseInternal() {
        playing = false;
        hasLastTick = false;
        pauseAudioOutput();
    }

    void seekByInternal(double seconds) {
        if (!ensureOpen()) {
            return;
        }
        double targetUs = positionUs + seconds * 1000000.0;
        if (targetUs < 0.0) {
            targetUs = 0.0;
        }
        if (durationUs > 0.0 && targetUs > durationUs) {
            targetUs = durationUs;
        }
        if (seekToInternal(targetUs)) {
            hasLastTick = false;
            wallPositionUs = positionUs;
        }
    }

    void drawError() {
        if (separateWindow) {
            std::string title = playerTitle(path, this);
            ImGui::SetNextWindowPos(ImVec2(100.0f, 150.0f), ImGuiCond_FirstUseEver);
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

    void drawCurrent() {
        if (!visible) {
            return;
        }
        if (!ensureOpen()) {
            drawError();
            return;
        }
        updatePlayback();
        if (hasFrame && (textureDirty || texture == 0)) {
            uploadTexture();
        }

        int sourceWidth = frameWidth > 0 ? frameWidth : videoFormatWidth;
        int sourceHeight = frameHeight > 0 ? frameHeight : videoFormatHeight;
        float drawWidth = 0.0f;
        float drawHeight = 0.0f;
        computeDrawSize(sourceWidth, sourceHeight, height, width, drawWidth, drawHeight);

        auto drawControls = [&]() {
            if (hasFrame && texture != 0) {
                ImGui::Image(ImTextureRef(static_cast<ImTextureID>(texture)),
                             ImVec2(drawWidth, drawHeight));
            } else {
                ImGui::Dummy(ImVec2(drawWidth, drawHeight));
                ImGui::TextDisabled("decoding...");
            }

            double seconds = durationUs > 0.0 ? durationUs / 1000000.0 : 0.0;
            double position = positionUs / 1000000.0;
            int posMinutes = static_cast<int>(position) / 60;
            int posSeconds = static_cast<int>(position) % 60;
            int durMinutes = static_cast<int>(seconds) / 60;
            int durSeconds = static_cast<int>(seconds) % 60;
            ImGui::TextDisabled("%02d:%02d / %02d:%02d  %dx%d  %s", posMinutes, posSeconds,
                                durMinutes, durSeconds, sourceWidth, sourceHeight,
                                playing ? "playing" : "paused");
            if (!error.empty()) {
                ImGui::TextDisabled("%s", error.c_str());
            } else if (hasAudioTrack && !audioAvailable && !audioError.empty()) {
                ImGui::TextDisabled("%s", audioError.c_str());
            }
            ImGui::Separator();

            if (ImGui::Button(playing ? "Pause" : "Play")) {
                if (playing) {
                    pauseInternal();
                } else {
                    playInternal();
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("-10s")) {
                seekByInternal(-10.0);
            }
            ImGui::SameLine();
            if (ImGui::Button("+10s")) {
                seekByInternal(10.0);
            }
            ImGui::SameLine();
            if (audioAvailable) {
                if (ImGui::Button(audioEnabled ? "Audio ON" : "Audio OFF")) {
                    if (audioEnabled) {
                        audioOffInternal();
                    } else {
                        audioOnInternal();
                    }
                }
            } else {
                ImGui::BeginDisabled();
                ImGui::Button("No audio");
                ImGui::EndDisabled();
            }
            float currentVolume = volume.load();
            if (ani::ui::volumeControl("Volume", &currentVolume)) {
                volume.store(ani::ui::clampVolume(currentVolume));
            }
        };

        if (separateWindow) {
            std::string title = playerTitle(path, this);
            uint64_t slot = fnv1a(path) % 4;
            float posX = 80.0f + static_cast<float>(slot) * 24.0f;
            float posY = 140.0f + static_cast<float>(slot) * 24.0f;
            ImGui::SetNextWindowPos(ImVec2(posX, posY), ImGuiCond_FirstUseEver);
            bool open = true;
            ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize);
            if (!open) {
                visible = false;
                dismissed = true;
            } else {
                drawControls();
            }
            ImGui::End();
        } else {
            drawControls();
        }
    }
};

Player::Player(const char *path, float height, float width, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path ? path : "";
    impl_->height = height;
    impl_->width = width;
    impl_->separateWindow = separateWindow;
    ani::registerPlayer(this);
}

Player::Player(const std::string &path, float height, float width, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path;
    impl_->height = height;
    impl_->width = width;
    impl_->separateWindow = separateWindow;
    ani::registerPlayer(this);
}

Player::~Player() {
    close();
    ani::unregisterPlayer(this);
}

bool Player::open() {
    impl_->failed = false;
    impl_->error.clear();
    return impl_->ensureOpen();
}

void Player::show(bool visible) {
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
        ani::registerActivePlayer(this);
    } else {
        impl_->drawCurrent();
    }
}

void Player::hide() {
    impl_->visible = false;
    impl_->dismissed = false;
    impl_->lastShowFrame = 0;
    if (impl_->separateWindow) {
        ani::unregisterActivePlayer(this);
    }
}

void Player::close() {
    hide();
    impl_->releaseCodec();
    impl_->releaseTexture();
    impl_->failed = false;
    impl_->error.clear();
    impl_->hasFrame = false;
    impl_->hasPending = false;
    impl_->pending = Frame{};
    impl_->rgba.clear();
    impl_->textureDirty = false;
    impl_->playing = false;
    impl_->hasLastTick = false;
    impl_->positionUs = 0.0;
    impl_->wallPositionUs = 0.0;
    impl_->resumePositionUs = 0.0;
    impl_->lastPtsUs = 0.0;
}

void Player::releaseResources() {
    if (impl_->initialized) {
        impl_->resumePositionUs = impl_->positionUs;
    }
    impl_->releaseCodec();
    impl_->releaseTexture();
    impl_->failed = false;
    impl_->error.clear();
    impl_->hasFrame = false;
    impl_->hasPending = false;
    impl_->pending = Frame{};
    impl_->rgba.clear();
    impl_->textureDirty = false;
    impl_->hasLastTick = false;
    impl_->positionUs = 0.0;
    impl_->wallPositionUs = 0.0;
}

void Player::draw() {
    impl_->drawCurrent();
}

void Player::play() {
    impl_->playInternal();
}

void Player::pause() {
    impl_->pauseInternal();
}

void Player::toggle() {
    if (impl_->playing) {
        impl_->pauseInternal();
    } else {
        impl_->playInternal();
    }
}

void Player::seekBy(double seconds) {
    impl_->seekByInternal(seconds);
}

void Player::seekTo(double seconds) {
    impl_->seekByInternal(seconds - impl_->positionUs / 1000000.0);
}

void Player::audioOn() {
    impl_->audioOnInternal();
}

void Player::audioOff() {
    impl_->audioOffInternal();
}

void Player::setVolume(float value) {
    if (value < 0.0f) {
        value = 0.0f;
    } else if (value > 1.0f) {
        value = 1.0f;
    }
    impl_->volume.store(value);
}

float Player::volume() const {
    return impl_->volume.load();
}

void Player::volumeUp(float step) {
    setVolume(volume() + step);
}

void Player::volumeDown(float step) {
    setVolume(volume() - step);
}

bool Player::audioEnabled() const {
    return impl_->audioAvailable && impl_->audioEnabled;
}

bool Player::hasAudio() const {
    return impl_->audioAvailable;
}

void Player::setSize(float height, float width) {
    impl_->height = height;
    impl_->width = width;
}

bool Player::visible() const {
    return impl_->visible;
}

bool Player::opened() const {
    return impl_->initialized;
}

bool Player::playing() const {
    return impl_->playing;
}

bool Player::separateWindow() const {
    return impl_->separateWindow;
}

double Player::position() const {
    return impl_->positionUs / 1000000.0;
}

double Player::duration() const {
    return impl_->durationUs / 1000000.0;
}

const std::string &Player::path() const {
    return impl_->path;
}

const char *Player::error() const {
    return impl_->error.c_str();
}

}

namespace ani {

std::string normalizedVideoSource(const char *path) {
    return stripSourcePrefix(path ? path : "");
}

std::string managedVideoKey(const char *path, bool separateWindow) {
    std::string source = path ? path : "";
    const char *selection = "auto:";
    if (startsWith(source, "file:") || startsWith(source, "path:")) {
        selection = "file:";
    } else if (startsWith(source, "asset:") || startsWith(source, "embedded:")) {
        selection = "asset:";
    }
    return std::string(separateWindow ? "1:" : "0:") + selection +
           normalizedVideoSource(path);
}

std::string forcedVideoFile(const char *path) {
    return "file:" + normalizedVideoSource(path);
}

bool sameVideoSource(const video::Player &player, const std::string &normalized) {
    return stripSourcePrefix(player.path()) == normalized;
}

void resetVideos() {
    auto players = allPlayers();
    for (video::Player *player : players) {
        if (player) {
            player->releaseResources();
        }
    }
}

void drawVideoWindows() {
    auto players = activePlayers();
    for (video::Player *player : players) {
        if (player && player->visible()) {
            player->draw();
        }
    }
    auto &active = activePlayers();
    active.erase(std::remove_if(active.begin(), active.end(),
                                [](video::Player *player) {
                                    return !player || !player->visible();
                                }),
                 active.end());
}

}

namespace ani {

void showVideo(const char *path, float height, float width, bool separateWindow) {
    std::string key = ani::managedVideoKey(path, separateWindow);
    auto &players = ani::managedPlayers();
    auto found = players.find(key);
    if (found == players.end()) {
        found = players
                    .emplace(key, std::make_unique<ani::video::Player>(
                                      path ? path : "", height, width, separateWindow))
                    .first;
    } else {
        found->second->setSize(height, width);
    }
    found->second->show(true);
}

void showVideo(const char *path, bool separateWindow) {
    showVideo(path, 0.0f, 0.0f, separateWindow);
}

void showVideoFile(const char *path, float height, float width, bool separateWindow) {
    std::string source = ani::forcedVideoFile(path);
    showVideo(source.c_str(), height, width, separateWindow);
}

void showVideoFile(const char *path, bool separateWindow) {
    showVideoFile(path, 0.0f, 0.0f, separateWindow);
}

void hideVideo(const char *path) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedVideoSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameVideoSource(*entry.second, normalized)) {
            entry.second->hide();
        }
    }
}

void closeVideo(const char *path) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedVideoSource(path);
    auto &players = ani::managedPlayers();
    for (auto it = players.begin(); it != players.end();) {
        if (it->second && ani::sameVideoSource(*it->second, normalized)) {
            it = players.erase(it);
        } else {
            ++it;
        }
    }
}

void setVideoVolume(const char *path, float volume) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedVideoSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameVideoSource(*entry.second, normalized)) {
            entry.second->setVolume(volume);
        }
    }
}

float videoVolume(const char *path) {
    if (!path) {
        return 1.0f;
    }
    std::string normalized = ani::normalizedVideoSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameVideoSource(*entry.second, normalized)) {
            return entry.second->volume();
        }
    }
    return 1.0f;
}

bool videoVisible(const char *path) {
    if (!path) {
        return false;
    }
    std::string normalized = ani::normalizedVideoSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameVideoSource(*entry.second, normalized) &&
            entry.second->visible()) {
            return true;
        }
    }
    return false;
}

}

#ifndef ANI_HAS_EMBEDDED_VIDEOS
namespace ani::embedded {
const Video *findVideo(const char *) {
    return nullptr;
}
const Video *videoList(size_t &count) {
    count = 0;
    return nullptr;
}
}
#endif
