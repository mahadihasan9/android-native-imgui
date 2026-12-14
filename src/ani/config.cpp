/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/internal.h"
#include "ani/ani.h"
#include "ani/crypto.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#else
#include <unistd.h>
#endif

namespace ani {

std::string executableDir() {
    std::filesystem::path path;
#if defined(_WIN32)
    char buffer[MAX_PATH] = {0};
    DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        path = std::string(buffer, length);
    }
#elif defined(__APPLE__)
    char buffer[4096] = {0};
    uint32_t size = sizeof(buffer);
    if (_NSGetExecutablePath(buffer, &size) == 0) {
        path = buffer;
    }
#else
    char buffer[4096] = {0};
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length > 0) {
        buffer[length] = '\0';
        path = buffer;
    }
#endif
    if (path.empty()) {
        path = std::filesystem::current_path();
    }
    return path.parent_path().string();
}

std::string configFilePath() {
    std::filesystem::path dir = std::filesystem::path(executableDir()) / "config";
    return (dir / "config.json").string();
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
    std::filesystem::path file = ani::configFilePath();
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);

    std::string plain = data.dump(2);
    std::string payload = encrypted ? ani::encryptConfig(plain) : plain;

    std::filesystem::path temporary = file;
    temporary += ".tmp";

    std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
    if (!stream) {
        return;
    }
    stream.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    stream.close();

    std::filesystem::rename(temporary, file, error);
    if (error) {
        std::filesystem::remove(temporary, error);
    }
}

nlohmann::json loadConfig() {
    std::ifstream stream(ani::configFilePath(), std::ios::binary);
    if (!stream) {
        return nlohmann::json::object();
    }

    std::string payload((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    if (payload.rfind("ANI1", 0) == 0) {
        payload = ani::decryptConfig(payload);
    }
    if (payload.empty()) {
        return nlohmann::json::object();
    }

    try {
        return nlohmann::json::parse(payload);
    } catch (...) {
        return nlohmann::json::object();
    }
}

std::string configPath() {
    return ani::configFilePath();
}
