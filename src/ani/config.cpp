/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"
#include "ani/config.h"
#include "ani/crypto.h"

#include <cstdio>
#include <fstream>
#include <string>

#if defined(_WIN32)
#include <direct.h>
#include <windows.h>
#include <cstdio>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace ani {

std::string executableDir() {
#if defined(_WIN32)
    char buffer[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        std::string path(buffer, length);
        size_t slash = path.find_last_of("\\/");
        return slash == std::string::npos ? "." : path.substr(0, slash);
    }
    return ".";
#elif defined(__APPLE__)
    char buffer[4096] = {0};
    uint32_t size = sizeof(buffer);
    if (_NSGetExecutablePath(buffer, &size) == 0) {
        std::string path(buffer);
        size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? "." : path.substr(0, slash);
    }
    return ".";
#else
    char buffer[4096] = {0};
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        std::string path(buffer);
        size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? "." : path.substr(0, slash);
    }
    return "/data/local/tmp";
#endif
}

std::string configFilePath() {
    std::string dir = executableDir() + "/config";
    return dir + "/config.json";
}

static const std::string &configKey() {
    static const std::string key = sha256("android-native-imgui::config::v1");
    return key;
}

static std::string encryptConfig(const std::string &plain) {
    std::string nonce = randomBytes(12);
    std::string cipher = chaCha20(configKey(), nonce, plain);
    std::string tag = sha256(configKey() + nonce + cipher).substr(0, 16);
    return "ANI1" + base64Encode(nonce + tag + cipher);
}

static std::string decryptConfig(const std::string &encoded) {
    std::string blob = base64Decode(encoded.substr(4));
    if (blob.size() < 28) {
        return {};
    }
    std::string nonce = blob.substr(0, 12);
    std::string tag = blob.substr(12, 16);
    std::string cipher = blob.substr(28);
    std::string expected = sha256(configKey() + nonce + cipher).substr(0, 16);
    if (expected != tag) {
        return {};
    }
    return chaCha20(configKey(), nonce, cipher);
}

}

void saveConfig(const nlohmann::json &data, bool encrypted) {
    std::string file = ani::configFilePath();
    size_t slash = file.find_last_of('/');
    if (slash != std::string::npos) {
        std::string dir = file.substr(0, slash);
#if defined(_WIN32)
        _mkdir(dir.c_str());
#elif defined(__ANDROID__) || defined(__linux__) || defined(__APPLE__) || defined(__unix__)
        mkdir(dir.c_str(), 0755);
#endif
    }

    std::string plain = data.dump(2);
    std::string payload = encrypted ? ani::encryptConfig(plain) : plain;
    std::string temporary = file + ".tmp";

    std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
    if (!stream) {
        ani::logMessage("config save failed: %s", file.c_str());
        return;
    }
    stream.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    stream.close();

#if defined(_WIN32)
    bool renamed = std::rename(temporary.c_str(), file.c_str()) == 0;
    if (!renamed) {
        ::remove(temporary.c_str());
#else
    bool renamed = ::rename(temporary.c_str(), file.c_str()) == 0;
    if (!renamed) {
        ::unlink(temporary.c_str());
#endif
        ani::logMessage("config rename failed: %s", file.c_str());
        return;
    }
    ani::logMessage("config saved: %s (%zu bytes, encrypted=%d)", file.c_str(),
                    payload.size(), encrypted ? 1 : 0);
}

nlohmann::json loadConfig() {
    std::ifstream stream(ani::configFilePath(), std::ios::binary);
    if (!stream) {
        ani::logMessage("config not found: %s", ani::configFilePath().c_str());
        return nlohmann::json::object();
    }

    std::string payload((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    bool encrypted = payload.rfind("ANI1", 0) == 0;
    if (encrypted) {
        payload = ani::decryptConfig(payload);
    }
    if (payload.empty()) {
        ani::logMessage("config load failed: %s", ani::configFilePath().c_str());
        return nlohmann::json::object();
    }

    try {
        nlohmann::json data = nlohmann::json::parse(payload);
        ani::logMessage("config loaded: %s (encrypted=%d)", ani::configFilePath().c_str(),
                        encrypted ? 1 : 0);
        return data;
    } catch (...) {
        ani::logMessage("config parse failed: %s", ani::configFilePath().c_str());
        return nlohmann::json::object();
    }
}

std::string configPath() {
    return ani::configFilePath();
}
