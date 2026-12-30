/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/audio.h"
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
#include <unordered_map>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <media/NdkMediaFormat.h>

namespace ani {

namespace {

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

bool isMp3Mime(const char *mime) {
    if (!mime) {
        return false;
    }
    return std::strncmp(mime, "audio/mpeg", 10) == 0 ||
           std::strcmp(mime, "audio/mp3") == 0;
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

std::string materializeAudio(const embedded::Audio &audio, std::string &error) {
    static std::unordered_map<std::string, std::string> cache;
    auto existing = cache.find(audio.path);
    if (existing != cache.end()) {
        struct stat info {};
        if (stat(existing->second.c_str(), &info) == 0 &&
            static_cast<size_t>(info.st_size) == audio.size) {
            return existing->second;
        }
    }

    char name[64];
    std::snprintf(name, sizeof(name), "ani_audio_%016llx.mp3",
                  static_cast<unsigned long long>(fnv1a(audio.path)));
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
            static_cast<size_t>(info.st_size) == audio.size) {
            cache[audio.path] = output;
            return output;
        }

        std::FILE *file = std::fopen(output.c_str(), "wb");
        if (!file) {
            continue;
        }
        size_t written = std::fwrite(audio.data, 1, audio.size, file);
        std::fclose(file);
        if (written == audio.size) {
            cache[audio.path] = output;
            return output;
        }
        std::remove(output.c_str());
    }
    error = "cannot extract embedded audio";
    return "";
}

std::string findRuntimeAudio(const std::string &path) {
    if (readableFile(path)) {
        return path;
    }
    const char *base = baseName(path.c_str());
    if (!base || !*base) {
        return "";
    }
    std::string executableDir = executableDirectory();
    std::string candidates[] = {
        std::string("assets/audio/") + base,
        executableDir.empty() ? std::string() : executableDir + "/" + base,
        executableDir.empty() ? std::string()
                              : executableDir + "/assets/audio/" + base};
    for (const std::string &candidate : candidates) {
        if (!candidate.empty() && readableFile(candidate)) {
            return candidate;
        }
    }
    return "";
}

std::string resolveAudioPath(const std::string &raw, std::string &error) {
    bool forceFile = startsWith(raw, "file:") || startsWith(raw, "path:");
    bool forceEmbedded = startsWith(raw, "asset:") || startsWith(raw, "embedded:");
    std::string path = stripSourcePrefix(raw);
    if (!forceEmbedded) {
        std::string resolved = findRuntimeAudio(path);
        if (!resolved.empty()) {
            return resolved;
        }
    }
    if (!forceFile) {
        const embedded::Audio *audio = embedded::findAudio(path.c_str());
        if (audio) {
            return materializeAudio(*audio, error);
        }
    }
    if (forceEmbedded) {
        error = "not embedded: " + path;
    } else {
        error = "audio file not found: " + path;
    }
    return "";
}

std::string normalizedAudioSource(const char *path) {
    return stripSourcePrefix(path ? path : "");
}

std::string managedAudioKey(const char *path, bool separateWindow) {
    return std::string(separateWindow ? "1:" : "0:") + normalizedAudioSource(path);
}

std::string audioTitle(const std::string &path, const void *instance) {
    std::string title = "Audio ";
    title += baseName(path.c_str());
    title += "###ani_audio_";
    title += std::to_string(reinterpret_cast<uintptr_t>(instance));
    title += "_";
    title += path;
    return title;
}

std::vector<audio::Player *> &allPlayers() {
    static auto *players = new std::vector<audio::Player *>();
    return *players;
}

std::vector<audio::Player *> &activePlayers() {
    static auto *players = new std::vector<audio::Player *>();
    return *players;
}

std::unordered_map<std::string, std::unique_ptr<audio::Player>> &managedPlayers() {
    static auto *players =
        new std::unordered_map<std::string, std::unique_ptr<audio::Player>>();
    return *players;
}

void registerPlayer(audio::Player *player) {
    auto &players = allPlayers();
    if (std::find(players.begin(), players.end(), player) == players.end()) {
        players.push_back(player);
    }
}

void unregisterPlayer(audio::Player *player) {
    auto &players = allPlayers();
    players.erase(std::remove(players.begin(), players.end(), player), players.end());
    auto &active = activePlayers();
    active.erase(std::remove(active.begin(), active.end(), player), active.end());
}

void registerActivePlayer(audio::Player *player) {
    auto &active = activePlayers();
    if (std::find(active.begin(), active.end(), player) == active.end()) {
        active.push_back(player);
    }
}

void unregisterActivePlayer(audio::Player *player) {
    auto &active = activePlayers();
    active.erase(std::remove(active.begin(), active.end(), player), active.end());
}

bool sameSource(const audio::Player &player, const std::string &normalized) {
    return normalizedAudioSource(player.path().c_str()) == normalized;
}

}

}

namespace ani::audio {

struct Player::Impl {
    std::string path;
    bool separateWindow = true;
    bool visible = false;
    bool dismissed = false;
    unsigned int lastShowFrame = 0;
    bool enabled = true;
    bool paused = false;
    bool initialized = false;
    bool failed = false;
    bool codecStarted = false;
    bool started = false;
    bool inputEos = false;
    bool extractorEnded = false;
    bool outputFormatKnown = false;
    std::string error;
    std::string sourcePath;

    AMediaExtractor *extractor = nullptr;
    int sourceFd = -1;
    AMediaCodec *codec = nullptr;
    int trackIndex = -1;
    int sampleRate = 0;
    int channels = 0;
    int outputChannels = 0;
    int outputRate = 0;
    int32_t pcmEncoding = kAudioPcm16Bit;
    double durationUs = 0.0;
    double positionUs = 0.0;
    bool hasLastTick = false;
    std::chrono::steady_clock::time_point lastTick {};

    std::atomic<bool> eos{false};
    std::atomic<bool> outputReady{false};
    std::atomic<bool> queueStarted{false};
    std::atomic<bool> playStatePlaying{false};
    std::atomic<bool> playingFlag{false};
    std::atomic<float> volume{1.0f};
    std::recursive_mutex audioMutex;
    std::vector<unsigned char> ring;
    size_t ringHead = 0;
    size_t ringSize = 0;
    std::array<std::vector<unsigned char>, kAudioBufferCount> buffers;
    size_t nextBuffer = 0;

    SLObjectItf engineObject = nullptr;
    SLEngineItf engine = nullptr;
    SLObjectItf outputMix = nullptr;
    SLObjectItf playerObject = nullptr;
    SLPlayItf play = nullptr;
    SLAndroidSimpleBufferQueueItf bufferQueue = nullptr;

    void fail(const std::string &message) {
        error = message;
        failed = true;
        releaseDecoder();
    }

    size_t readRingLocked(unsigned char *out, size_t size) {
        size_t got = std::min(size, ringSize);
        if (got == 0 || ring.empty()) {
            return 0;
        }
        size_t first = std::min(got, ring.size() - ringHead);
        std::memcpy(out, ring.data() + ringHead, first);
        if (got > first) {
            std::memcpy(out + first, ring.data(), got - first);
        }
        ringHead = (ringHead + got) % ring.size();
        ringSize -= got;
        return got;
    }

    void writeRingLocked(const unsigned char *data, size_t size) {
        if (ring.empty() || size == 0) {
            return;
        }
        size_t room = ring.size() - ringSize;
        size_t count = std::min(size, room);
        if (count == 0) {
            return;
        }
        size_t tail = (ringHead + ringSize) % ring.size();
        size_t first = std::min(count, ring.size() - tail);
        std::memcpy(ring.data() + tail, data, first);
        if (count > first) {
            std::memcpy(ring.data(), data + first, count - first);
        }
        ringSize += count;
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

    void fillBufferLocked(size_t index) {
        auto &buffer = buffers[index];
        if (buffer.empty()) {
            return;
        }
        size_t got = readRingLocked(buffer.data(), buffer.size());
        if (got < buffer.size()) {
            std::memset(buffer.data() + got, 0, buffer.size() - got);
        }
        applyVolume(buffer.data(), buffer.size());
    }

    static void callbackEntry(SLAndroidSimpleBufferQueueItf, void *context) {
        if (context) {
            static_cast<Impl *>(context)->onBufferConsumed();
        }
    }

    void onBufferConsumed() {
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        if (!queueStarted.load() || !outputReady.load() || !bufferQueue) {
            return;
        }
        size_t index = nextBuffer % kAudioBufferCount;
        ++nextBuffer;
        if (eos.load() && ringSize == 0) {
            queueStarted.store(false);
            playStatePlaying.store(false);
            playingFlag.store(false);
            return;
        }
        auto &buffer = buffers[index];
        if (buffer.empty()) {
            return;
        }
        fillBufferLocked(index);
        (*bufferQueue)
            ->Enqueue(bufferQueue, buffer.data(),
                      static_cast<SLuint32>(buffer.size()));
    }

    void destroyOutput() {
        {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            queueStarted.store(false);
            playStatePlaying.store(false);
            nextBuffer = 0;
            ringHead = 0;
            ringSize = 0;
        }
        if (play) {
            (*play)->SetPlayState(play, SL_PLAYSTATE_STOPPED);
        }
        if (playerObject) {
            (*playerObject)->Destroy(playerObject);
            playerObject = nullptr;
        }
        play = nullptr;
        bufferQueue = nullptr;
        if (outputMix) {
            (*outputMix)->Destroy(outputMix);
            outputMix = nullptr;
        }
        if (engineObject) {
            (*engineObject)->Destroy(engineObject);
            engineObject = nullptr;
        }
        engine = nullptr;
        outputReady.store(false);
        outputRate = 0;
        outputChannels = 0;
        for (auto &buffer : buffers) {
            buffer.clear();
        }
    }

    bool ensureOutput() {
        if (outputReady.load()) {
            return true;
        }
        if (sampleRate <= 0 || channels <= 0) {
            return false;
        }
        int wantedChannels = channels >= 2 ? 2 : 1;
        SLresult result =
            slCreateEngine(&engineObject, 0, nullptr, 0, nullptr, nullptr);
        if (result != SL_RESULT_SUCCESS || !engineObject) {
            error = "cannot create audio engine";
            destroyOutput();
            return false;
        }
        if ((*engineObject)->Realize(engineObject, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*engineObject)->GetInterface(engineObject, SL_IID_ENGINE, &engine) !=
                SL_RESULT_SUCCESS) {
            error = "cannot initialize audio engine";
            destroyOutput();
            return false;
        }
        if ((*engine)->CreateOutputMix(engine, &outputMix, 0, nullptr, nullptr) !=
                SL_RESULT_SUCCESS ||
            !outputMix ||
            (*outputMix)->Realize(outputMix, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) {
            error = "cannot create audio output";
            destroyOutput();
            return false;
        }
        SLDataLocator_AndroidSimpleBufferQueue queueLocator = {
            SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,
            static_cast<SLuint32>(kAudioBufferCount)};
        SLDataFormat_PCM pcmFormat = {};
        pcmFormat.formatType = SL_DATAFORMAT_PCM;
        pcmFormat.numChannels = static_cast<SLuint32>(wantedChannels);
        pcmFormat.samplesPerSec = static_cast<SLuint32>(sampleRate) * 1000;
        pcmFormat.bitsPerSample = SL_PCMSAMPLEFORMAT_FIXED_16;
        pcmFormat.containerSize = 16;
        pcmFormat.channelMask =
            wantedChannels == 1
                ? SL_SPEAKER_FRONT_CENTER
                : (SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT);
        pcmFormat.endianness = SL_BYTEORDER_LITTLEENDIAN;
        SLDataSource source = {&queueLocator, &pcmFormat};
        SLDataLocator_OutputMix outputLocator = {SL_DATALOCATOR_OUTPUTMIX, outputMix};
        SLDataSink sink = {&outputLocator, nullptr};
        const SLInterfaceID interfaceIds[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean interfaceRequired[] = {SL_BOOLEAN_TRUE};
        result = (*engine)
                     ->CreateAudioPlayer(engine, &playerObject, &source, &sink, 1,
                                         interfaceIds, interfaceRequired);
        if (result != SL_RESULT_SUCCESS || !playerObject ||
            (*playerObject)->Realize(playerObject, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*playerObject)->GetInterface(playerObject, SL_IID_PLAY, &play) !=
                SL_RESULT_SUCCESS ||
            (*playerObject)
                    ->GetInterface(playerObject, SL_IID_ANDROIDSIMPLEBUFFERQUEUE,
                                   &bufferQueue) != SL_RESULT_SUCCESS ||
            !play || !bufferQueue) {
            error = "cannot create audio player";
            destroyOutput();
            return false;
        }
        (*bufferQueue)->RegisterCallback(bufferQueue, &Impl::callbackEntry, this);
        for (auto &buffer : buffers) {
            buffer.resize(kAudioBufferBytes);
        }
        outputReady.store(true);
        outputRate = sampleRate;
        outputChannels = wantedChannels;
        return true;
    }

    void resetQueue() {
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        queueStarted.store(false);
        playStatePlaying.store(false);
        playingFlag.store(false);
        nextBuffer = 0;
        ringHead = 0;
        ringSize = 0;
        if (play) {
            (*play)->SetPlayState(play, SL_PLAYSTATE_PAUSED);
        }
        if (bufferQueue) {
            (*bufferQueue)->Clear(bufferQueue);
        }
    }

    void pauseInternal() {
        if (!enabled || paused) {
            return;
        }
        paused = true;
        hasLastTick = false;
        playingFlag.store(false);
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        playStatePlaying.store(false);
        if (play) {
            (*play)->SetPlayState(play, SL_PLAYSTATE_PAUSED);
        }
    }

    void resumeInternal() {
        if (!enabled || !paused) {
            return;
        }
        paused = false;
        hasLastTick = false;
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        if (outputReady.load() && play && queueStarted.load()) {
            (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
            playStatePlaying.store(true);
            playingFlag.store(true);
        }
    }

    bool seekInternal(double targetUs) {
        if (!enabled || !initialized || !extractor || !codec) {
            return false;
        }
        if (targetUs < 0.0) {
            targetUs = 0.0;
        }
        if (durationUs > 0.0 && targetUs > durationUs) {
            targetUs = durationUs;
        }
        if (AMediaExtractor_seekTo(extractor, static_cast<int64_t>(targetUs),
                                   AMEDIAEXTRACTOR_SEEK_CLOSEST_SYNC) != AMEDIA_OK) {
            error = "cannot seek audio";
            hasLastTick = false;
            return false;
        }
        AMediaCodec_flush(codec);
        resetQueue();
        inputEos = false;
        extractorEnded = false;
        started = false;
        eos.store(false);
        hasLastTick = false;
        positionUs = targetUs;
        return true;
    }

    void seekByInternal(double seconds) {
        if (!seekInternal(positionUs + seconds * 1000000.0)) {
            return;
        }
    }

    void startQueue() {
        if (!outputReady.load() || !play || !bufferQueue) {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        (*bufferQueue)->Clear(bufferQueue);
        nextBuffer = 0;
        for (size_t i = 0; i < static_cast<size_t>(kAudioBufferCount); ++i) {
            fillBufferLocked(i);
            (*bufferQueue)
                ->Enqueue(bufferQueue, buffers[i].data(),
                          static_cast<SLuint32>(buffers[i].size()));
        }
        queueStarted.store(true);
        (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
        playStatePlaying.store(true);
        started = true;
        playingFlag.store(true);
        hasLastTick = false;
    }

    void readOutputFormat() {
        if (!codec) {
            return;
        }
        AMediaFormat *format = AMediaCodec_getOutputFormat(codec);
        if (!format) {
            return;
        }
        int32_t value = 0;
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_SAMPLE_RATE, &value) &&
            value > 0) {
            sampleRate = value;
        }
        if (AMediaFormat_getInt32(format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &value) &&
            value > 0) {
            channels = value;
        }
        if (AMediaFormat_getInt32(format, "pcm-encoding", &value) && value > 0) {
            pcmEncoding = value;
        }
        AMediaFormat_delete(format);
        outputFormatKnown = true;
        if (pcmEncoding != kAudioPcm16Bit && pcmEncoding != kAudioPcm8Bit &&
            pcmEncoding != kAudioPcmFloat) {
            error = "unsupported audio PCM encoding";
            failed = true;
            outputReady.store(false);
            return;
        }
        int wantedChannels = channels >= 2 ? 2 : 1;
        if (outputReady.load() &&
            (sampleRate != outputRate || wantedChannels != outputChannels)) {
            resetQueue();
            destroyOutput();
        }
    }

    void appendPcm(const unsigned char *data, size_t size) {
        if (!data || size == 0 || channels <= 0) {
            return;
        }
        if (!ensureOutput()) {
            return;
        }
        int wantedChannels = channels >= 2 ? 2 : 1;
        std::vector<unsigned char> converted;
        const unsigned char *pcm = data;
        size_t pcmSize = 0;
        if (pcmEncoding == kAudioPcmFloat) {
            size_t frameBytes = sizeof(float) * static_cast<size_t>(channels);
            if (frameBytes == 0) {
                return;
            }
            size_t frames = size / frameBytes;
            converted.resize(frames * static_cast<size_t>(wantedChannels) * 2);
            for (size_t frame = 0; frame < frames; ++frame) {
                for (int channel = 0; channel < wantedChannels; ++channel) {
                    int sourceChannel = channel < channels ? channel : 0;
                    float sample = 0.0f;
                    std::memcpy(&sample,
                                data + frame * frameBytes +
                                    static_cast<size_t>(sourceChannel) * sizeof(float),
                                sizeof(float));
                    sample = sample < -1.0f ? -1.0f : (sample > 1.0f ? 1.0f : sample);
                    int16_t value = static_cast<int16_t>(
                        sample >= 0.0f ? sample * 32767.0f : sample * 32768.0f);
                    std::memcpy(converted.data() +
                                    (frame * static_cast<size_t>(wantedChannels) + channel) * 2,
                                &value, 2);
                }
            }
            pcm = converted.data();
            pcmSize = converted.size();
        } else if (pcmEncoding == kAudioPcm8Bit) {
            size_t frames = size / static_cast<size_t>(channels);
            converted.resize(frames * static_cast<size_t>(wantedChannels) * 2);
            for (size_t frame = 0; frame < frames; ++frame) {
                for (int channel = 0; channel < wantedChannels; ++channel) {
                    int sourceChannel = channel < channels ? channel : 0;
                    int sample = static_cast<int>(
                                     data[frame * static_cast<size_t>(channels) +
                                          static_cast<size_t>(sourceChannel)]) -
                                 128;
                    int16_t value = static_cast<int16_t>(sample << 8);
                    std::memcpy(converted.data() +
                                    (frame * static_cast<size_t>(wantedChannels) + channel) * 2,
                                &value, 2);
                }
            }
            pcm = converted.data();
            pcmSize = converted.size();
        } else if (channels <= 4) {
            size_t frameBytes = static_cast<size_t>(channels) * 2;
            size_t frames = size / frameBytes;
            if (channels <= 2) {
                pcmSize = frames * frameBytes;
            } else {
                converted.resize(frames * static_cast<size_t>(wantedChannels) * 2);
                for (size_t frame = 0; frame < frames; ++frame) {
                    for (int channel = 0; channel < wantedChannels; ++channel) {
                        int sourceChannel = channel < channels ? channel : 0;
                        const unsigned char *source =
                            data + (frame * static_cast<size_t>(channels) +
                                    static_cast<size_t>(sourceChannel)) * 2;
                        unsigned char *target =
                            converted.data() +
                            (frame * static_cast<size_t>(wantedChannels) +
                             static_cast<size_t>(channel)) *
                                2;
                        std::memcpy(target, source, 2);
                    }
                }
                pcm = converted.data();
                pcmSize = converted.size();
            }
        }
        if (pcmSize == 0) {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(audioMutex);
        writeRingLocked(pcm, pcmSize);
    }

    bool decodeChunkOnce() {
        if (!codec || !extractor || eos.load()) {
            return false;
        }
        bool progressed = false;
        for (int n = 0; n < 6 && !inputEos; ++n) {
            ssize_t inputIndex = AMediaCodec_dequeueInputBuffer(codec, 0);
            if (inputIndex < 0) {
                break;
            }
            size_t inputSize = 0;
            unsigned char *inputBuffer =
                AMediaCodec_getInputBuffer(codec, static_cast<size_t>(inputIndex),
                                           &inputSize);
            if (!inputBuffer) {
                AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(inputIndex), 0, 0,
                                             0, 0);
                continue;
            }
            if (extractorEnded) {
                AMediaCodec_queueInputBuffer(
                    codec, static_cast<size_t>(inputIndex), 0, 0, 0,
                    AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                inputEos = true;
                progressed = true;
                break;
            }
            ssize_t sampleSize =
                AMediaExtractor_readSampleData(extractor, inputBuffer, inputSize);
            if (sampleSize < 0) {
                AMediaCodec_queueInputBuffer(
                    codec, static_cast<size_t>(inputIndex), 0, 0, 0,
                    AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
                inputEos = true;
                progressed = true;
                break;
            }
            int64_t ptsUs = AMediaExtractor_getSampleTime(extractor);
            AMediaCodec_queueInputBuffer(codec, static_cast<size_t>(inputIndex), 0,
                                         static_cast<size_t>(sampleSize),
                                         static_cast<uint64_t>(ptsUs), 0);
            if (!AMediaExtractor_advance(extractor)) {
                extractorEnded = true;
            }
            progressed = true;
        }
        for (int n = 0; n < 8; ++n) {
            AMediaCodecBufferInfo info {};
            ssize_t outputIndex = AMediaCodec_dequeueOutputBuffer(codec, &info, 0);
            if (outputIndex == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
                readOutputFormat();
                if (failed) {
                    return false;
                }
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
                AMediaCodec_releaseOutputBuffer(codec, static_cast<size_t>(outputIndex),
                                                false);
                eos.store(true);
                progressed = true;
                break;
            }
            size_t outputSize = 0;
            unsigned char *outputBuffer =
                AMediaCodec_getOutputBuffer(codec, static_cast<size_t>(outputIndex),
                                            &outputSize);
            bool wrote = false;
            if (outputBuffer && info.size > 0 &&
                static_cast<size_t>(info.offset) + static_cast<size_t>(info.size) <=
                    outputSize) {
                appendPcm(outputBuffer + info.offset, static_cast<size_t>(info.size));
                wrote = true;
                progressed = true;
            }
            AMediaCodec_releaseOutputBuffer(codec, static_cast<size_t>(outputIndex),
                                            false);
            if (wrote) {
                return true;
            }
        }
        return progressed;
    }

    void fillRing() {
        if (!enabled || !initialized || !codec) {
            return;
        }
        for (int i = 0; i < 24 && !eos.load(); ++i) {
            size_t freeBytes = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(audioMutex);
                freeBytes = ring.size() - ringSize;
            }
            if (freeBytes < kAudioDecodeMargin) {
                break;
            }
            if (!decodeChunkOnce()) {
                break;
            }
        }
    }

    void updatePosition() {
        if (!playingFlag.load() || !queueStarted.load()) {
            hasLastTick = false;
            return;
        }
        auto now = std::chrono::steady_clock::now();
        if (!hasLastTick) {
            lastTick = now;
            hasLastTick = true;
            return;
        }
        double elapsed = static_cast<double>(
            std::chrono::duration_cast<std::chrono::microseconds>(now - lastTick).count());
        lastTick = now;
        positionUs += elapsed;
        if (durationUs > 0.0 && positionUs > durationUs) {
            positionUs = durationUs;
        }
    }

    void updatePlayback() {
        if (!enabled || !initialized) {
            return;
        }
        if (paused) {
            hasLastTick = false;
            return;
        }
        if (eos.load() && !queueStarted.load()) {
            size_t buffered = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(audioMutex);
                buffered = ringSize;
            }
            if (buffered == 0) {
                enabled = false;
                paused = false;
                playingFlag.store(false);
                hasLastTick = false;
                if (durationUs > 0.0) {
                    positionUs = durationUs;
                }
                releaseDecoder();
                return;
            }
        }
        fillRing();
        if (!outputReady.load()) {
            if (!ensureOutput()) {
                return;
            }
        }
        if (!queueStarted.load()) {
            size_t buffered = 0;
            {
                std::lock_guard<std::recursive_mutex> lock(audioMutex);
                buffered = ringSize;
            }
            if (eos.load() && buffered == 0) {
                return;
            }
            startQueue();
        } else if (!playStatePlaying.load()) {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            if (play) {
                (*play)->SetPlayState(play, SL_PLAYSTATE_PLAYING);
                playStatePlaying.store(true);
                playingFlag.store(true);
            }
        }
        updatePosition();
    }

    void releaseDecoder() {
        destroyOutput();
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
        trackIndex = -1;
        sampleRate = 0;
        channels = 0;
        outputFormatKnown = false;
        inputEos = false;
        extractorEnded = false;
        initialized = false;
        started = false;
        paused = false;
        playingFlag.store(false);
        hasLastTick = false;
        eos.store(false);
        queueStarted.store(false);
        playStatePlaying.store(false);
        {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            ringHead = 0;
            ringSize = 0;
            ring.clear();
        }
        sourcePath.clear();
    }

    bool openInternal() {
        if (initialized) {
            return true;
        }
        releaseDecoder();
        error.clear();
        failed = false;
        enabled = true;
        positionUs = 0.0;
        durationUs = 0.0;

        std::string resolved = resolveAudioPath(path, error);
        if (resolved.empty()) {
            failed = true;
            return false;
        }
        sourcePath = resolved;
        extractor = AMediaExtractor_new();
        if (!extractor) {
            fail("cannot create audio extractor");
            return false;
        }
        sourceFd = ::open(sourcePath.c_str(), O_RDONLY);
        if (sourceFd < 0) {
            fail("cannot open audio: " + sourcePath);
            return false;
        }
        struct stat sourceInfo {};
        if (fstat(sourceFd, &sourceInfo) != 0 || sourceInfo.st_size <= 0) {
            fail("cannot open audio: " + sourcePath);
            return false;
        }
        if (AMediaExtractor_setDataSourceFd(extractor, sourceFd, 0,
                                            static_cast<off64_t>(sourceInfo.st_size)) !=
            AMEDIA_OK) {
            fail("cannot open audio: " + sourcePath);
            return false;
        }

        AMediaFormat *trackFormat = nullptr;
        std::string mime;
        size_t trackCount = AMediaExtractor_getTrackCount(extractor);
        for (size_t i = 0; i < trackCount; ++i) {
            AMediaFormat *candidate = AMediaExtractor_getTrackFormat(extractor, i);
            if (!candidate) {
                continue;
            }
            const char *trackMime = nullptr;
            bool hasMime =
                AMediaFormat_getString(candidate, AMEDIAFORMAT_KEY_MIME, &trackMime) &&
                trackMime;
            bool isAudio = hasMime && std::strncmp(trackMime, "audio/", 6) == 0;
            if (!isAudio) {
                AMediaFormat_delete(candidate);
                continue;
            }
            if (!isMp3Mime(trackMime)) {
                error = std::string("MP3 only: ") + trackMime;
                AMediaFormat_delete(candidate);
                fail(error);
                return false;
            }
            trackFormat = candidate;
            trackIndex = static_cast<int>(i);
            mime = trackMime;
            break;
        }
        if (!trackFormat || trackIndex < 0) {
            fail("no MP3 audio track");
            return false;
        }
        if (AMediaExtractor_selectTrack(extractor, static_cast<size_t>(trackIndex)) !=
            AMEDIA_OK) {
            AMediaFormat_delete(trackFormat);
            fail("cannot select audio track");
            return false;
        }
        int32_t value = 0;
        int64_t duration = 0;
        if (AMediaFormat_getInt32(trackFormat, AMEDIAFORMAT_KEY_SAMPLE_RATE, &value) &&
            value > 0) {
            sampleRate = value;
        }
        if (AMediaFormat_getInt32(trackFormat, AMEDIAFORMAT_KEY_CHANNEL_COUNT, &value) &&
            value > 0) {
            channels = value;
        }
        if (AMediaFormat_getInt64(trackFormat, AMEDIAFORMAT_KEY_DURATION, &duration) &&
            duration > 0) {
            durationUs = static_cast<double>(duration);
        }
        pcmEncoding = kAudioPcm16Bit;

        codec = AMediaCodec_createDecoderByType(mime.c_str());
        if (!codec) {
            AMediaFormat_delete(trackFormat);
            fail("no audio decoder for " + mime);
            return false;
        }
        if (AMediaCodec_configure(codec, trackFormat, nullptr, nullptr, 0) != AMEDIA_OK) {
            AMediaFormat_delete(trackFormat);
            fail("cannot configure audio decoder");
            return false;
        }
        AMediaFormat_delete(trackFormat);
        if (AMediaCodec_start(codec) != AMEDIA_OK) {
            fail("cannot start audio decoder");
            return false;
        }
        codecStarted = true;
        inputEos = false;
        extractorEnded = false;
        outputFormatKnown = false;
        started = false;
        eos.store(false);
        queueStarted.store(false);
        playStatePlaying.store(false);
        playingFlag.store(false);
        {
            std::lock_guard<std::recursive_mutex> lock(audioMutex);
            ring.assign(kAudioRingCapacity, 0);
            ringHead = 0;
            ringSize = 0;
        }
        initialized = true;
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

    void audioOnInternal() {
        if (enabled && initialized) {
            return;
        }
        enabled = true;
        failed = false;
        error.clear();
        releaseDecoder();
        ensureOpen();
    }

    void audioOffInternal() {
        if (!enabled && !initialized) {
            return;
        }
        enabled = false;
        failed = false;
        error.clear();
        positionUs = 0.0;
        paused = false;
        releaseDecoder();
    }

    void drawError() {
        if (separateWindow) {
            std::string title = audioTitle(path, this);
            ImGui::SetNextWindowPos(ImVec2(120.0f, 180.0f), ImGuiCond_FirstUseEver);
            bool open = true;
            ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize);
            if (!open) {
                visible = false;
                dismissed = true;
            } else {
                ImGui::TextDisabled("%s", error.empty() ? "audio unavailable" : error.c_str());
            }
            ImGui::End();
        } else {
            ImGui::TextDisabled("%s", error.empty() ? "audio unavailable" : error.c_str());
        }
    }

    void drawCurrent() {
        if (!visible) {
            return;
        }
        if (enabled) {
            if (!ensureOpen()) {
                drawError();
                return;
            }
            updatePlayback();
            if (failed) {
                drawError();
                return;
            }
        }

        auto drawControls = [&]() {
            ImGui::TextDisabled("MP3 audio only");
            if (error.empty()) {
                double seconds = durationUs > 0.0 ? durationUs / 1000000.0 : 0.0;
                double position = positionUs / 1000000.0;
                int posMinutes = static_cast<int>(position) / 60;
                int posSeconds = static_cast<int>(position) % 60;
                int durMinutes = static_cast<int>(seconds) / 60;
                int durSeconds = static_cast<int>(seconds) % 60;
                ImGui::TextDisabled("%02d:%02d / %02d:%02d",
                                    posMinutes, posSeconds, durMinutes, durSeconds);
            }
            ImGui::Separator();
            if (enabled) {
                if (ImGui::Button(paused ? "Play" : "Pause")) {
                    if (paused) {
                        resumeInternal();
                    } else {
                        pauseInternal();
                    }
                }
            } else {
                ImGui::BeginDisabled();
                ImGui::Button("Play");
                ImGui::EndDisabled();
            }
            ImGui::SameLine();
            bool canSeek = enabled && durationUs > 0.0;
            if (!canSeek) {
                ImGui::BeginDisabled();
            }
            if (ImGui::Button("-10s")) {
                seekByInternal(-10.0);
            }
            ImGui::SameLine();
            if (ImGui::Button("+10s")) {
                seekByInternal(10.0);
            }
            if (!canSeek) {
                ImGui::EndDisabled();
            }
            ImGui::SameLine();
            if (ImGui::Button(enabled ? "Audio ON" : "Audio OFF")) {
                if (enabled) {
                    audioOffInternal();
                } else {
                    audioOnInternal();
                }
            }
            float currentVolume = volume.load();
            if (ani::ui::volumeControl("Volume", &currentVolume)) {
                volume.store(ani::ui::clampVolume(currentVolume));
            }
            if (!error.empty()) {
                ImGui::TextDisabled("%s", error.c_str());
            }
        };

        if (separateWindow) {
            std::string title = audioTitle(path, this);
            uint64_t slot = fnv1a(path) % 4;
            float posX = 100.0f + static_cast<float>(slot) * 24.0f;
            float posY = 160.0f + static_cast<float>(slot) * 24.0f;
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

Player::Player(const char *path, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path ? path : "";
    impl_->separateWindow = separateWindow;
    registerPlayer(this);
}

Player::Player(const std::string &path, bool separateWindow)
    : impl_(std::make_unique<Impl>()) {
    impl_->path = path;
    impl_->separateWindow = separateWindow;
    registerPlayer(this);
}

Player::~Player() {
    close();
    unregisterPlayer(this);
}

bool Player::open() {
    impl_->failed = false;
    impl_->error.clear();
    impl_->enabled = true;
    impl_->paused = false;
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
        registerActivePlayer(this);
    } else {
        impl_->drawCurrent();
    }
}

void Player::hide() {
    impl_->visible = false;
    impl_->dismissed = false;
    impl_->lastShowFrame = 0;
    if (impl_->separateWindow) {
        unregisterActivePlayer(this);
    }
}

void Player::close() {
    hide();
    impl_->enabled = true;
    impl_->failed = false;
    impl_->error.clear();
    impl_->positionUs = 0.0;
    impl_->durationUs = 0.0;
    impl_->releaseDecoder();
}

void Player::releaseResources() {
    impl_->playingFlag.store(false);
    impl_->hasLastTick = false;
    impl_->positionUs = 0.0;
    impl_->releaseDecoder();
}

void Player::draw() {
    impl_->drawCurrent();
}

void Player::update() {
    if (!impl_->enabled) {
        return;
    }
    if (!impl_->ensureOpen()) {
        return;
    }
    impl_->updatePlayback();
}

void Player::audioOn() {
    impl_->audioOnInternal();
}

void Player::audioOff() {
    impl_->audioOffInternal();
}

void Player::toggle() {
    if (impl_->enabled) {
        impl_->audioOffInternal();
    } else {
        impl_->audioOnInternal();
    }
}

void Player::pause() {
    impl_->pauseInternal();
}

void Player::resume() {
    impl_->resumeInternal();
}

bool Player::paused() const {
    return impl_->paused;
}

void Player::seekBy(double seconds) {
    impl_->seekByInternal(seconds);
}

void Player::seekTo(double seconds) {
    impl_->seekInternal(seconds * 1000000.0);
}

void Player::setVolume(float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    } else if (volume > 1.0f) {
        volume = 1.0f;
    }
    impl_->volume.store(volume);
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

bool Player::visible() const {
    return impl_->visible;
}

bool Player::opened() const {
    return impl_->initialized;
}

bool Player::playing() const {
    return impl_->enabled && impl_->playingFlag.load();
}

bool Player::separateWindow() const {
    return impl_->separateWindow;
}

bool Player::audioEnabled() const {
    return impl_->enabled;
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

namespace ani::music {

namespace {
struct MusicState {
    std::unique_ptr<audio::Player> player;
    std::string path;
    float volume = 1.0f;
    bool muted = false;
    bool window = true;
};

MusicState &state() {
    static MusicState value;
    return value;
}

float effectiveVolume(const MusicState &s) {
    return s.muted ? 0.0f : s.volume;
}

void applyVolume(MusicState &s) {
    if (s.player) {
        s.player->setVolume(effectiveVolume(s));
    }
}
}

bool play(const char *path, bool showWindow) {
    if (!path || !*path) {
        return false;
    }
    MusicState &s = state();
    s.player.reset();
    s.path = path;
    s.window = showWindow;
    s.player = std::make_unique<audio::Player>(path, showWindow);
    applyVolume(s);
    bool ok = s.player->open();
    if (ok && showWindow) {
        s.player->show(true);
    }
    return ok;
}

void stop() {
    MusicState &s = state();
    if (s.player) {
        s.player->close();
        s.player.reset();
    }
    s.path.clear();
}

void pause() {
    if (state().player) {
        state().player->pause();
    }
}

void resume() {
    if (state().player) {
        state().player->resume();
    }
}

void toggle() {
    if (!state().player) {
        return;
    }
    if (state().player->paused()) {
        state().player->resume();
    } else {
        state().player->pause();
    }
}

bool playing() {
    return state().player && state().player->playing();
}

bool paused() {
    return state().player && state().player->paused();
}

void setVolume(float value) {
    MusicState &s = state();
    if (value < 0.0f) {
        value = 0.0f;
    } else if (value > 1.0f) {
        value = 1.0f;
    }
    s.volume = value;
    if (value > 0.0f && s.muted) {
        s.muted = false;
    }
    applyVolume(s);
}

float volume() {
    return state().volume;
}

void volumeUp(float step) {
    setVolume(volume() + step);
}

void volumeDown(float step) {
    setVolume(volume() - step);
}

void mute() {
    MusicState &s = state();
    s.muted = true;
    applyVolume(s);
}

void unmute() {
    MusicState &s = state();
    s.muted = false;
    applyVolume(s);
}

bool muted() {
    return state().muted;
}

void show() {
    MusicState &s = state();
    if (s.player) {
        s.player->show(true);
    }
}

void hide() {
    MusicState &s = state();
    if (s.player) {
        s.player->hide();
    }
}

}

namespace ani::sound {

namespace {
struct SoundEntry {
    std::unique_ptr<audio::Player> player;
};

struct SoundState {
    std::vector<SoundEntry> active;
    float volume = 1.0f;
};

SoundState &state() {
    static SoundState value;
    return value;
}

void applyVolume(SoundState &s) {
    for (auto &entry : s.active) {
        if (entry.player) {
            entry.player->setVolume(s.volume);
        }
    }
}

void update() {
    SoundState &s = state();
    for (auto it = s.active.begin(); it != s.active.end();) {
        if (!it->player) {
            it = s.active.erase(it);
            continue;
        }
        it->player->update();
        if (!it->player->opened() || !it->player->audioEnabled()) {
            it->player->close();
            it = s.active.erase(it);
        } else {
            ++it;
        }
    }
}
}

bool play(const char *path, float gain) {
    if (!path || !*path) {
        return false;
    }
    SoundState &s = state();
    auto player = std::make_unique<audio::Player>(path, false);
    player->setVolume(s.volume * (gain < 0.0f ? 0.0f : gain));
    if (!player->open()) {
        return false;
    }
    s.active.push_back(SoundEntry{std::move(player)});
    return true;
}

void stopAll() {
    SoundState &s = state();
    for (auto &entry : s.active) {
        if (entry.player) {
            entry.player->close();
        }
    }
    s.active.clear();
}

void setVolume(float value) {
    SoundState &s = state();
    if (value < 0.0f) {
        value = 0.0f;
    } else if (value > 1.0f) {
        value = 1.0f;
    }
    s.volume = value;
    applyVolume(s);
}

float volume() {
    return state().volume;
}

void volumeUp(float step) {
    setVolume(volume() + step);
}

void volumeDown(float step) {
    setVolume(volume() - step);
}

}

namespace ani {

namespace {
void updateAudioHelpers() {
    ani::music::MusicState &music = ani::music::state();
    if (music.player && !music.player->visible()) {
        music.player->update();
    }
    ani::sound::update();
}
}

void resetAudios() {
    auto players = allPlayers();
    for (audio::Player *player : players) {
        if (player) {
            player->releaseResources();
        }
    }
}

void drawAudioWindows() {
    updateAudioHelpers();
    auto players = activePlayers();
    for (audio::Player *player : players) {
        if (player && player->visible()) {
            player->draw();
        }
    }
    auto &active = activePlayers();
    active.erase(std::remove_if(active.begin(), active.end(),
                                [](audio::Player *player) {
                                    return !player || !player->visible();
                                }),
                 active.end());
}

}

namespace ani {

void showAudio(const char *path, bool separateWindow) {
    std::string key = ani::managedAudioKey(path, separateWindow);
    auto &players = ani::managedPlayers();
    auto found = players.find(key);
    if (found == players.end()) {
        found = players
                    .emplace(key, std::make_unique<ani::audio::Player>(
                                      path ? path : "", separateWindow))
                    .first;
    }
    found->second->show(true);
}

void hideAudio(const char *path) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedAudioSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameSource(*entry.second, normalized)) {
            entry.second->hide();
        }
    }
}

void closeAudio(const char *path) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedAudioSource(path);
    auto &players = ani::managedPlayers();
    for (auto it = players.begin(); it != players.end();) {
        if (it->second && ani::sameSource(*it->second, normalized)) {
            it = players.erase(it);
        } else {
            ++it;
        }
    }
}

bool audioVisible(const char *path) {
    if (!path) {
        return false;
    }
    std::string normalized = ani::normalizedAudioSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameSource(*entry.second, normalized) &&
            entry.second->visible()) {
            return true;
        }
    }
    return false;
}

void setAudioVolume(const char *path, float volume) {
    if (!path) {
        return;
    }
    std::string normalized = ani::normalizedAudioSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameSource(*entry.second, normalized)) {
            entry.second->setVolume(volume);
        }
    }
}

float audioVolume(const char *path) {
    if (!path) {
        return 1.0f;
    }
    std::string normalized = ani::normalizedAudioSource(path);
    auto &players = ani::managedPlayers();
    for (auto &entry : players) {
        if (entry.second && ani::sameSource(*entry.second, normalized)) {
            return entry.second->volume();
        }
    }
    return 1.0f;
}

}

#ifndef ANI_HAS_EMBEDDED_AUDIO
namespace ani::embedded {
const Audio *findAudio(const char *) {
    return nullptr;
}
const Audio *audioList(size_t &count) {
    count = 0;
    return nullptr;
}
}
#endif
