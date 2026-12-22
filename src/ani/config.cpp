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
#include <unistd.h>
#endif
#include <sys/stat.h>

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

static std::string passwordKey(const char *password) {
    return sha256("android-native-imgui::config::v2::" +
                  std::string(password ? password : ""));
}

static std::string encryptWithKey(const std::string &plain, const std::string &key,
                                  const char *prefix) {
    std::string nonce = randomBytes(12);
    std::string cipher = chaCha20(key, nonce, plain);
    std::string tag = sha256(key + nonce + cipher).substr(0, 16);
    return std::string(prefix) + base64Encode(nonce + tag + cipher);
}

static std::string decryptWithKey(const std::string &encoded, const std::string &key) {
    std::string blob = base64Decode(encoded);
    if (blob.size() < 28) {
        return {};
    }
    std::string nonce = blob.substr(0, 12);
    std::string tag = blob.substr(12, 16);
    std::string cipher = blob.substr(28);
    std::string expected = sha256(key + nonce + cipher).substr(0, 16);
    if (expected != tag) {
        return {};
    }
    return chaCha20(key, nonce, cipher);
}

static bool validConfigFile(const std::string &file) {
    if (file.empty()) {
        return false;
    }
    char last = file.back();
    if (last == '/' || last == '\\') {
        return false;
    }
    struct stat info {};
#if defined(_WIN32)
    if (stat(file.c_str(), &info) == 0 && (info.st_mode & _S_IFMT) == _S_IFDIR) {
        return false;
    }
#else
    if (stat(file.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
        return false;
    }
#endif
    return true;
}

static void savePayload(const std::string &file, const std::string &payload,
                        bool encrypted) {
    if (!validConfigFile(file)) {
        ani::logMessage("config path must include a file name: %s", file.c_str());
        return;
    }
    size_t slash = file.find_last_of('/');
    if (slash != std::string::npos) {
        std::string dir = file.substr(0, slash);
#if defined(_WIN32)
        _mkdir(dir.c_str());
#elif defined(__ANDROID__) || defined(__linux__) || defined(__APPLE__) || defined(__unix__)
        mkdir(dir.c_str(), 0755);
#endif
    }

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

static std::string resolvePath(const char *path) {
    if (!path || !*path) {
        return configFilePath();
    }
    return path;
}

static std::string resolvePath(const std::string &path) {
    if (path.empty()) {
        return configFilePath();
    }
    return path;
}

}

void saveConfig(const nlohmann::json &data, bool encrypted) {
    std::string plain = data.dump(2);
    std::string payload =
        encrypted ? ani::encryptWithKey(plain, ani::configKey(), "ANI1") : plain;
    ani::savePayload(ani::configFilePath(), payload, encrypted);
}

void saveConfig(const nlohmann::json &data, const char *path, const char *password) {
    std::string file = ani::resolvePath(path);
    bool encrypted = password && *password;
    std::string plain = data.dump(2);
    std::string payload =
        encrypted ? ani::encryptWithKey(plain, ani::passwordKey(password), "ANI2") : plain;
    ani::savePayload(file, payload, encrypted);
}

void saveConfig(const nlohmann::json &data, const std::string &path,
                const char *password) {
    saveConfig(data, ani::resolvePath(path).c_str(), password);
}

nlohmann::json loadConfig(const char *password, const std::string &path) {
    std::string file = ani::resolvePath(path);
    if (!ani::validConfigFile(file)) {
        ani::logMessage("config path must include a file name: %s", file.c_str());
        return nlohmann::json::object();
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        ani::logMessage("config not found: %s", file.c_str());
        return nlohmann::json::object();
    }

    std::string payload((std::istreambuf_iterator<char>(stream)),
                        std::istreambuf_iterator<char>());
    bool encrypted = payload.rfind("ANI1", 0) == 0 || payload.rfind("ANI2", 0) == 0;
    bool passwordFormat = payload.rfind("ANI2", 0) == 0;
    if (payload.rfind("ANI1", 0) == 0) {
        payload = ani::decryptWithKey(payload.substr(4), ani::configKey());
    } else if (passwordFormat) {
        if (!password || !*password) {
            ani::logMessage("config password required: %s", file.c_str());
            return nlohmann::json::object();
        }
        payload = ani::decryptWithKey(payload.substr(4), ani::passwordKey(password));
    }
    if (payload.empty()) {
        ani::logMessage("config load failed: %s", file.c_str());
        return nlohmann::json::object();
    }

    try {
        nlohmann::json data = nlohmann::json::parse(payload);
        ani::logMessage("config loaded: %s (encrypted=%d)", file.c_str(),
                        encrypted ? 1 : 0);
        return data;
    } catch (...) {
        ani::logMessage("config parse failed: %s", file.c_str());
        return nlohmann::json::object();
    }
}

std::string configPath() {
    return ani::configFilePath();
}
