/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/terminal.h"

#include <cerrno>
#include <cstdio>
#include <poll.h>
#include <string>
#include <unistd.h>

namespace {

std::string &pending() {
    static std::string buffer;
    return buffer;
}

bool takeLine(std::string &line) {
    std::string &buffer = pending();
    size_t newline = buffer.find('\n');
    if (newline == std::string::npos) {
        return false;
    }
    line = buffer.substr(0, newline);
    buffer.erase(0, newline + 1);
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return true;
}

void fillBuffer() {
    std::string &buffer = pending();
    char chunk[1024];
    while (true) {
        pollfd descriptor{STDIN_FILENO, POLLIN, 0};
        int ready = poll(&descriptor, 1, 0);
        if (ready <= 0) {
            break;
        }
        ssize_t count = read(STDIN_FILENO, chunk, sizeof(chunk));
        if (count > 0) {
            buffer.append(chunk, static_cast<size_t>(count));
            continue;
        }
        if (count < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        }
        break;
    }
}

}

namespace ani {

std::string readTerminal() {
    fillBuffer();
    std::string line;
    if (takeLine(line)) {
        return line;
    }
    return {};
}

bool readTerminal(std::string &line) {
    fillBuffer();
    return takeLine(line);
}

void writeTerminal(const std::string &text) {
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void writeTerminal(const char *text) {
    if (text) {
        writeTerminal(std::string(text));
    }
}

}
