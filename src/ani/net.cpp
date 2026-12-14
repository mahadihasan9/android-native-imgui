/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/net.h"
#include "ani/internal.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>

namespace ani::http {

namespace {

struct Url {
    std::string host;
    std::string path;
    int port = 80;
    bool tls = false;
    bool valid = false;
};

Url parseUrl(const std::string &url) {
    Url result;
    std::string rest;
    if (url.rfind("http://", 0) == 0) {
        rest = url.substr(7);
    } else if (url.rfind("https://", 0) == 0) {
        rest = url.substr(8);
        result.tls = true;
    } else {
        return result;
    }

    size_t slash = rest.find('/');
    std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    result.path = slash == std::string::npos ? "/" : rest.substr(slash);

    size_t colon = authority.rfind(':');
    if (colon != std::string::npos) {
        result.host = authority.substr(0, colon);
        try {
            result.port = std::stoi(authority.substr(colon + 1));
        } catch (...) {
            return result;
        }
    } else {
        result.host = authority;
        result.port = result.tls ? 443 : 80;
    }

    result.valid = !result.host.empty();
    return result;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

int connectHost(const std::string &host, int port, int timeout_ms, std::string &error) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo *result = nullptr;
    std::string port_string = std::to_string(port);
    int rc = getaddrinfo(host.c_str(), port_string.c_str(), &hints, &result);
    if (rc != 0 || result == nullptr) {
        error = "dns: " + std::string(gai_strerror(rc));
        return -1;
    }

    int fd = -1;
    for (addrinfo *entry = result; entry != nullptr; entry = entry->ai_next) {
        fd = socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
        if (fd < 0) {
            continue;
        }

        int flags = fcntl(fd, F_GETFL, 0);
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);

        rc = connect(fd, entry->ai_addr, entry->ai_addrlen);
        if (rc == 0) {
            fcntl(fd, F_SETFL, flags);
            break;
        }
        if (errno != EINPROGRESS) {
            close(fd);
            fd = -1;
            continue;
        }

        pollfd pfd{fd, POLLOUT, 0};
        rc = poll(&pfd, 1, timeout_ms);
        if (rc > 0) {
            int so_error = 0;
            socklen_t length = sizeof(so_error);
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &length);
            if (so_error == 0) {
                fcntl(fd, F_SETFL, flags);
                break;
            }
        }

        close(fd);
        fd = -1;
    }

    freeaddrinfo(result);
    if (fd < 0) {
        error = "connect failed";
    }
    return fd;
}

std::string decodeChunked(const std::string &input) {
    std::string output;
    size_t position = 0;
    while (position < input.size()) {
        size_t line_end = input.find("\r\n", position);
        if (line_end == std::string::npos) {
            break;
        }
        std::string size_line = input.substr(position, line_end - position);
        size_t semicolon = size_line.find(';');
        if (semicolon != std::string::npos) {
            size_line = size_line.substr(0, semicolon);
        }
        size_t chunk_size = 0;
        try {
            chunk_size = std::stoul(size_line, nullptr, 16);
        } catch (...) {
            break;
        }
        position = line_end + 2;
        if (chunk_size == 0) {
            break;
        }
        if (position + chunk_size > input.size()) {
            chunk_size = input.size() - position;
        }
        output.append(input, position, chunk_size);
        position += chunk_size;
        if (input.compare(position, 2, "\r\n") == 0) {
            position += 2;
        }
    }
    return output;
}

}

nlohmann::json Response::json() const {
    try {
        return nlohmann::json::parse(body);
    } catch (...) {
        return nlohmann::json::object();
    }
}

Response request(const std::string &method, const std::string &url, const std::string &body,
                 const Headers &headers, int timeout_ms) {
    Response response;
    Url parsed = parseUrl(url);
    ani::logMessage("http %s %s", method.c_str(), url.c_str());
    if (!parsed.valid) {
        response.error = "invalid url";
        ani::logMessage("http invalid url");
        return response;
    }
    if (parsed.tls) {
        response.error = "https is not supported by the built-in client";
        ani::logMessage("http https unsupported");
        return response;
    }

    int fd = connectHost(parsed.host, parsed.port, timeout_ms, response.error);
    if (fd < 0) {
        return response;
    }

    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    std::ostringstream stream;
    stream << method << " " << parsed.path << " HTTP/1.1\r\n";
    stream << "Host: " << parsed.host;
    if ((parsed.port != 80 && !parsed.tls) || (parsed.port != 443 && parsed.tls)) {
        stream << ':' << parsed.port;
    }
    stream << "\r\n";
    stream << "User-Agent: android-native-imgui/1.0\r\n";
    stream << "Accept: */*\r\n";
    stream << "Connection: close\r\n";

    bool has_content_type = false;
    for (const auto &[key, value] : headers) {
        stream << key << ": " << value << "\r\n";
        if (lower(key) == "content-type") {
            has_content_type = true;
        }
    }
    if (!has_content_type && !body.empty()) {
        stream << "Content-Type: application/json\r\n";
    }
    if (!body.empty() || method == "POST" || method == "PUT") {
        stream << "Content-Length: " << body.size() << "\r\n";
    }
    stream << "\r\n";
    stream << body;

    std::string request_data = stream.str();
    size_t sent = 0;
    while (sent < request_data.size()) {
        ssize_t count = send(fd, request_data.data() + sent, request_data.size() - sent, 0);
        if (count <= 0) {
            response.error = "send failed";
            close(fd);
            return response;
        }
        sent += static_cast<size_t>(count);
    }

    std::string raw;
    char buffer[4096];
    while (true) {
        ssize_t count = recv(fd, buffer, sizeof(buffer), 0);
        if (count == 0) {
            break;
        }
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        raw.append(buffer, static_cast<size_t>(count));
        if (raw.size() > 16 * 1024 * 1024) {
            break;
        }
    }
    close(fd);

    size_t header_end = raw.find("\r\n\r\n");
    if (header_end == std::string::npos) {
        response.error = "malformed response";
        return response;
    }

    std::string header_block = raw.substr(0, header_end);
    response.body = raw.substr(header_end + 4);

    std::istringstream header_stream(header_block);
    std::string line;
    std::getline(header_stream, line);
    if (line.rfind("HTTP/", 0) == 0) {
        size_t space = line.find(' ');
        if (space != std::string::npos) {
            try {
                response.status = std::stoi(line.substr(space + 1, 3));
            } catch (...) {
                response.status = 0;
            }
        }
    }

    bool chunked = false;
    size_t content_length = std::string::npos;
    while (std::getline(header_stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        size_t colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        std::string key = lower(line.substr(0, colon));
        std::string value = line.substr(colon + 1);
        while (!value.empty() && value.front() == ' ') {
            value.erase(value.begin());
        }
        response.headers[key] = value;
        if (key == "transfer-encoding" && lower(value).find("chunked") != std::string::npos) {
            chunked = true;
        }
        if (key == "content-length") {
            try {
                content_length = static_cast<size_t>(std::stoul(value));
            } catch (...) {
                content_length = std::string::npos;
            }
        }
    }

    if (chunked) {
        response.body = decodeChunked(response.body);
    } else if (content_length != std::string::npos && response.body.size() > content_length) {
        response.body.resize(content_length);
    }

    ani::logMessage("http %d, %zu bytes", response.status, response.body.size());
    return response;
}

Response get(const std::string &url, const Headers &headers) {
    return request("GET", url, {}, headers);
}

Response post(const std::string &url, const std::string &body, const Headers &headers) {
    return request("POST", url, body, headers);
}

Response put(const std::string &url, const std::string &body, const Headers &headers) {
    return request("PUT", url, body, headers);
}

Response del(const std::string &url, const Headers &headers) {
    return request("DELETE", url, {}, headers);
}

}
