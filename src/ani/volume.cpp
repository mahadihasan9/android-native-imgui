/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/volume.h"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <vector>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

bool runCapture(std::initializer_list<const char *> arguments, std::string &output) {
    int descriptors[2];
    if (pipe(descriptors) != 0) {
        return false;
    }
    pid_t pid = fork();
    if (pid < 0) {
        close(descriptors[0]);
        close(descriptors[1]);
        return false;
    }
    if (pid == 0) {
        close(descriptors[0]);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > STDERR_FILENO) {
                close(devnull);
            }
        }
        if (descriptors[1] != STDOUT_FILENO) {
            dup2(descriptors[1], STDOUT_FILENO);
            if (descriptors[1] > STDERR_FILENO) {
                close(descriptors[1]);
            }
        }
        std::vector<char *> argv;
        for (const char *argument : arguments) {
            argv.push_back(const_cast<char *>(argument));
        }
        argv.push_back(nullptr);
        execv(argv[0], argv.data());
        _exit(127);
    }

    close(descriptors[1]);
    output.clear();
    char buffer[256];
    ssize_t count = 0;
    while ((count = read(descriptors[0], buffer, sizeof(buffer))) > 0) {
        output.append(buffer, static_cast<size_t>(count));
        if (output.size() > 4096) {
            break;
        }
    }
    close(descriptors[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return false;
        }
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool queryVolumeInfo(std::string &output) {
    if (runCapture({"/system/bin/cmd", "media_session", "volume", "--stream", "3", "--get"},
                   output)) {
        return true;
    }
    return runCapture({"/system/bin/media", "volume", "--stream", "3", "--get"}, output);
}

bool setVolumeIndex(const std::string &index) {
    std::string output;
    const char *value = index.c_str();
    if (runCapture({"/system/bin/cmd", "media_session", "volume", "--stream", "3", "--set",
                    value},
                   output)) {
        return true;
    }
    return runCapture({"/system/bin/media", "volume", "--stream", "3", "--set", value},
                      output);
}

bool parseVolumeInfo(const std::string &output, int &index, int &minimum, int &maximum) {
    std::string lower;
    lower.reserve(output.size());
    for (unsigned char c : output) {
        lower.push_back(static_cast<char>(std::tolower(c)));
    }
    size_t position = lower.find("volume is ");
    if (position == std::string::npos) {
        return false;
    }
    const char *start = output.c_str() + position + 10;
    char *end = nullptr;
    long parsedIndex = std::strtol(start, &end, 10);
    if (end == start) {
        return false;
    }
    index = static_cast<int>(parsedIndex);

    position = lower.find("range [", position);
    if (position == std::string::npos) {
        minimum = 0;
        maximum = 15;
        return true;
    }
    start = output.c_str() + position + 7;
    long parsedMinimum = std::strtol(start, &end, 10);
    if (end == start || end[0] != '.' || end[1] != '.') {
        return false;
    }
    start = end + 2;
    long parsedMaximum = std::strtol(start, &end, 10);
    if (end == start) {
        return false;
    }
    minimum = static_cast<int>(parsedMinimum);
    maximum = static_cast<int>(parsedMaximum);
    return maximum > minimum;
}

int clampPercent(int volume) {
    if (volume < ani::kMinVolume) {
        return ani::kMinVolume;
    }
    if (volume > ani::kMaxVolume) {
        return ani::kMaxVolume;
    }
    return volume;
}

}

namespace ani {

int getVolume() {
    std::string output;
    if (!queryVolumeInfo(output)) {
        return 0;
    }
    int index = 0;
    int minimum = 0;
    int maximum = 0;
    if (!parseVolumeInfo(output, index, minimum, maximum)) {
        return 0;
    }
    int percent = static_cast<int>(
        static_cast<double>(index - minimum) * 100.0 / static_cast<double>(maximum - minimum) +
        0.5);
    return clampPercent(percent);
}

bool setVolume(int volume) {
    int target = clampPercent(volume);
    std::string output;
    if (!queryVolumeInfo(output)) {
        return false;
    }
    int index = 0;
    int minimum = 0;
    int maximum = 0;
    if (!parseVolumeInfo(output, index, minimum, maximum)) {
        return false;
    }
    int targetIndex = minimum + static_cast<int>(
                                   std::round(static_cast<double>(target - 1) *
                                              static_cast<double>(maximum - minimum) / 99.0));
    if (targetIndex < minimum) {
        targetIndex = minimum;
    } else if (targetIndex > maximum) {
        targetIndex = maximum;
    }
    return setVolumeIndex(std::to_string(targetIndex));
}

}
