/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/ani.h"
#include "imgui_internal.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <grp.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ani::clipboard::embedded {
__attribute__((weak)) const unsigned char *dexBytes() { return nullptr; }
__attribute__((weak)) size_t dexSize() { return 0; }
}


namespace {

std::string executableDir() {
    char path[4096];
    ssize_t size = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (size <= 0) {
        return "/data/local/tmp";
    }
    path[size] = '\0';
    std::string value(path);
    size_t slash = value.rfind('/');
    return slash == std::string::npos ? "/data/local/tmp" : value.substr(0, slash);
}

std::string dexPath() {
    const char *fallbacks[] = {
        "/data/local/tmp/ani_clipboard.dex",
        "/data/local/tmp/ani-debug/ani_clipboard.dex"
    };
    for (const char *path : fallbacks) {
        if (access(path, R_OK) == 0) {
            return path;
        }
    }

    std::string dir = executableDir() + "/config";
    mkdir(dir.c_str(), 0755);
    std::string path = dir + "/ani_clipboard.dex";
    if (access(path.c_str(), R_OK) == 0) {
        return path;
    }

    const unsigned char *bytes = ani::clipboard::embedded::dexBytes();
    size_t size = ani::clipboard::embedded::dexSize();
    if (!bytes || size == 0) {
        return std::string();
    }

    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        return std::string();
    }
    size_t written = 0;
    while (written < size) {
        ssize_t count = write(fd, bytes + written, size - written);
        if (count <= 0) {
            close(fd);
            unlink(path.c_str());
            return std::string();
        }
        written += static_cast<size_t>(count);
    }
    fsync(fd);
    close(fd);
    chmod(path.c_str(), 0644);
    return path;
}

std::string runHelper(const std::string &class_name, const std::string &argument) {
    std::string dex = dexPath();
    if (dex.empty()) {
        return std::string();
    }

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        return std::string();
    }

    pid_t pid = fork();
    if (pid == 0) {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[1]);

        setgroups(0, nullptr);
        setgid(2000);
        setuid(2000);
        setenv("CLASSPATH", dex.c_str(), 1);
        if (argument.empty()) {
            execl("/system/bin/app_process", "app_process", "/system/bin", class_name.c_str(),
                  static_cast<char *>(nullptr));
        } else {
            execl("/system/bin/app_process", "app_process", "/system/bin", class_name.c_str(),
                  argument.c_str(), static_cast<char *>(nullptr));
        }
        _exit(127);
    }

    close(pipefd[1]);
    std::string output;
    char buffer[1024];
    while (true) {
        ssize_t count = read(pipefd[0], buffer, sizeof(buffer));
        if (count <= 0) {
            break;
        }
        output.append(buffer, static_cast<size_t>(count));
    }
    close(pipefd[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    return output;
}

bool asciiOnly(char c) {
    unsigned char value = static_cast<unsigned char>(c);
    return value >= 32 && value <= 126;
}

}

std::string readClipboard() {
    std::string raw = runHelper("GetClip", std::string());
    std::string result;
    result.reserve(raw.size());
    for (char c : raw) {
        if (asciiOnly(c)) {
            result.push_back(c);
        }
    }
    return result;
}

void writeClipboard(const std::string &text) {
    std::string ascii;
    ascii.reserve(text.size());
    for (char c : text) {
        if (asciiOnly(c)) {
            ascii.push_back(c);
        }
    }
    runHelper("SetClip", ascii);
}

bool pasteClipboard(std::string &text) {
    text = readClipboard();
    return !text.empty();
}

bool pasteClipboard() {
    std::string text;
    if (!pasteClipboard(text)) {
        return false;
    }

    ImGuiID active_id = ImGui::GetActiveID();
    ImGuiInputTextState *state = active_id != 0
        ? ImGui::GetInputTextState(active_id)
        : nullptr;
    if (state) {
        for (unsigned char c : text) {
            state->OnCharPressed(static_cast<unsigned int>(c));
        }
        state->EditedThisFrame = true;
        state->EditedBefore = true;
        state->WantReloadUserBuf = true;
    } else {
        ImGui::GetIO().AddInputCharactersUTF8(text.c_str());
    }
    return true;
}
