/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#include "ani/http.h"
#include "ani/internal.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

namespace ani::http::internal {
const char *caBundle();
size_t caBundleSize();
}

#ifndef ANI_HAS_EMBEDDED_CERTS
namespace ani::http::internal {
const char *caBundle() {
    return nullptr;
}

size_t caBundleSize() {
    return 0;
}
}
#endif

namespace ani::http {

namespace {

struct Url {
    std::string host;
    std::string path;
    int port = 80;
    bool tls = false;
    bool valid = false;
};

struct Tls {
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_x509_crt ca;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_context entropy;
    int fd = -1;
    bool ssl_init = false;
    bool conf_init = false;
    bool ca_init = false;
    bool drbg_init = false;
    bool entropy_init = false;
    bool ready = false;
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

    result.valid = !result.host.empty() && result.port > 0 && result.port < 65536;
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

        bool connected = false;
        int remaining = timeout_ms;
        while (remaining > 0) {
            if (ani::async::stopping()) {
                error = "cancelled";
                break;
            }
            int slice = std::min(remaining, 100);
            pollfd pfd{fd, POLLOUT, 0};
            rc = poll(&pfd, 1, slice);
            remaining -= slice;
            if (rc > 0) {
                int so_error = 0;
                socklen_t length = sizeof(so_error);
                getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &length);
                if (so_error == 0) {
                    fcntl(fd, F_SETFL, flags);
                    connected = true;
                }
                break;
            }
            if (rc < 0 && errno != EINTR) {
                break;
            }
        }
        if (connected) {
            break;
        }

        close(fd);
        fd = -1;
        if (ani::async::stopping()) {
            break;
        }
    }

    freeaddrinfo(result);
    if (fd < 0) {
        error = "connect failed";
    }
    return fd;
}

std::string tlsError(int code) {
    char text[256] = {0};
    mbedtls_strerror(code, text, sizeof(text));
    if (text[0] == '\0') {
        return "TLS error " + std::to_string(code);
    }
    return text;
}

void freeTls(Tls &tls) {
    if (tls.ssl_init) {
        if (tls.ready) {
            mbedtls_ssl_close_notify(&tls.ssl);
        }
        mbedtls_ssl_free(&tls.ssl);
    }
    if (tls.conf_init) {
        mbedtls_ssl_config_free(&tls.conf);
    }
    if (tls.ca_init) {
        mbedtls_x509_crt_free(&tls.ca);
    }
    if (tls.drbg_init) {
        mbedtls_ctr_drbg_free(&tls.drbg);
    }
    if (tls.entropy_init) {
        mbedtls_entropy_free(&tls.entropy);
    }
}

void loadTrustedRoots(Tls &tls) {
    const char *directories[] = {
        "/system/etc/security/cacerts",
        "/etc/security/cacerts",
        "/data/misc/keychain/cacerts-added",
    };
    for (const char *path : directories) {
        if (access(path, R_OK) == 0) {
            mbedtls_x509_crt_parse_path(&tls.ca, path);
        }
    }
    const char *bundle = internal::caBundle();
    size_t bundle_size = internal::caBundleSize();
    if (bundle != nullptr && bundle_size > 0) {
        mbedtls_x509_crt_parse(&tls.ca,
                               reinterpret_cast<const unsigned char *>(bundle),
                               bundle_size + 1);
    }
}

int tlsSend(void *context, const unsigned char *data, size_t length) {
    Tls *tls = static_cast<Tls *>(context);
    ssize_t written = send(tls->fd, data, length, MSG_NOSIGNAL);
    if (written < 0) {
        if (errno == EINTR) {
            return MBEDTLS_ERR_SSL_WANT_WRITE;
        }
        return MBEDTLS_ERR_NET_SEND_FAILED;
    }
    return static_cast<int>(written);
}

int tlsRecv(void *context, unsigned char *data, size_t length) {
    Tls *tls = static_cast<Tls *>(context);
    ssize_t received = recv(tls->fd, data, length, 0);
    if (received < 0) {
        if (errno == EINTR) {
            return MBEDTLS_ERR_SSL_WANT_READ;
        }
        return MBEDTLS_ERR_NET_RECV_FAILED;
    }
    return static_cast<int>(received);
}

bool startTls(int fd, const std::string &host, Tls &tls, std::string &error) {
    mbedtls_ssl_init(&tls.ssl);
    tls.ssl_init = true;
    mbedtls_ssl_config_init(&tls.conf);
    tls.conf_init = true;
    mbedtls_x509_crt_init(&tls.ca);
    tls.ca_init = true;
    mbedtls_ctr_drbg_init(&tls.drbg);
    tls.drbg_init = true;
    mbedtls_entropy_init(&tls.entropy);
    tls.entropy_init = true;
    tls.fd = fd;

    loadTrustedRoots(tls);
    if (tls.ca.version == 0) {
        error = "no trusted CA certificates";
        return false;
    }

    const char *personalization = "android-native-imgui";
    int rc = mbedtls_ctr_drbg_seed(&tls.drbg, mbedtls_entropy_func, &tls.entropy,
                                   reinterpret_cast<const unsigned char *>(personalization),
                                   std::strlen(personalization));
    if (rc != 0) {
        error = "tls rng: " + tlsError(rc);
        return false;
    }

    rc = mbedtls_ssl_config_defaults(&tls.conf, MBEDTLS_SSL_IS_CLIENT,
                                     MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
    if (rc != 0) {
        error = "tls config: " + tlsError(rc);
        return false;
    }

    mbedtls_ssl_conf_authmode(&tls.conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&tls.conf, &tls.ca, nullptr);
    mbedtls_ssl_conf_rng(&tls.conf, mbedtls_ctr_drbg_random, &tls.drbg);

    rc = mbedtls_ssl_setup(&tls.ssl, &tls.conf);
    if (rc != 0) {
        error = "tls setup: " + tlsError(rc);
        return false;
    }

    rc = mbedtls_ssl_set_hostname(&tls.ssl, host.c_str());
    if (rc != 0) {
        error = "tls hostname: " + tlsError(rc);
        return false;
    }

    mbedtls_ssl_set_bio(&tls.ssl, &tls, tlsSend, tlsRecv, nullptr);

    while ((rc = mbedtls_ssl_handshake(&tls.ssl)) != 0) {
        if (ani::async::stopping()) {
            error = "cancelled";
            return false;
        }
        if (rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE) {
            continue;
        }
        error = "tls handshake: " + tlsError(rc);
        return false;
    }

    uint32_t verify = mbedtls_ssl_get_verify_result(&tls.ssl);
    if (verify != 0) {
        char info[512] = {0};
        mbedtls_x509_crt_verify_info(info, sizeof(info), "", verify);
        error = "tls certificate: " + std::string(info);
        return false;
    }

    tls.ready = true;
    return true;
}

bool writeData(int fd, Tls *tls, const std::string &data, std::string &error) {
    size_t sent = 0;
    while (sent < data.size()) {
        if (ani::async::stopping()) {
            error = "cancelled";
            return false;
        }
        int written = 0;
        if (tls != nullptr) {
            written = mbedtls_ssl_write(&tls->ssl,
                                        reinterpret_cast<const unsigned char *>(data.data()) + sent,
                                        data.size() - sent);
            if (written == MBEDTLS_ERR_SSL_WANT_READ || written == MBEDTLS_ERR_SSL_WANT_WRITE) {
                continue;
            }
            if (written <= 0) {
                error = "tls write: " + tlsError(written);
                return false;
            }
        } else {
            ssize_t count = send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
            if (count < 0 && errno == EINTR) {
                continue;
            }
            if (count <= 0) {
                error = "send failed";
                return false;
            }
            written = static_cast<int>(count);
        }
        sent += static_cast<size_t>(written);
    }
    return true;
}

void readData(int fd, Tls *tls, std::string &raw) {
    char buffer[4096];
    while (true) {
        if (ani::async::stopping()) {
            break;
        }
        int count = 0;
        if (tls != nullptr) {
            count = mbedtls_ssl_read(&tls->ssl,
                                     reinterpret_cast<unsigned char *>(buffer), sizeof(buffer));
            if (count == MBEDTLS_ERR_SSL_WANT_READ || count == MBEDTLS_ERR_SSL_WANT_WRITE) {
                continue;
            }
            if (count == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || count == MBEDTLS_ERR_SSL_CONN_EOF) {
                break;
            }
            if (count <= 0) {
                break;
            }
        } else {
            ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
            if (received < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            count = static_cast<int>(received);
            if (count == 0) {
                break;
            }
        }
        raw.append(buffer, static_cast<size_t>(count));
        if (raw.size() > 16 * 1024 * 1024) {
            break;
        }
    }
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

void parseResponse(const std::string &raw, Response &response) {
    size_t header_end = raw.find("\r\n\r\n");
    if (header_end == std::string::npos) {
        response.error = "malformed response";
        return;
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
}

Response requestOnce(const std::string &method, const Url &parsed, const std::string &body,
                     const Headers &headers, int timeout_ms) {
    Response response;
    int fd = connectHost(parsed.host, parsed.port, timeout_ms, response.error);
    if (fd < 0) {
        return response;
    }

    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    Tls tls;
    bool secure = false;
    if (parsed.tls) {
        if (!startTls(fd, parsed.host, tls, response.error)) {
            freeTls(tls);
            close(fd);
            return response;
        }
        secure = true;
    }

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
    if (!body.empty() || method == "POST" || method == "PUT" || method == "PATCH") {
        stream << "Content-Length: " << body.size() << "\r\n";
    }
    stream << "\r\n";
    stream << body;

    if (!writeData(fd, secure ? &tls : nullptr, stream.str(), response.error)) {
        freeTls(tls);
        close(fd);
        return response;
    }

    std::string raw;
    readData(fd, secure ? &tls : nullptr, raw);
    if (secure) {
        freeTls(tls);
    }
    close(fd);

    parseResponse(raw, response);
    if (ani::async::stopping()) {
        response.error = "cancelled";
    }
    ani::logMessage("http %d, %zu bytes", response.status, response.body.size());
    return response;
}

std::string resolveUrl(const std::string &base, const std::string &location) {
    if (location.rfind("http://", 0) == 0 || location.rfind("https://", 0) == 0) {
        return location;
    }

    Url parsed = parseUrl(base);
    if (!parsed.valid) {
        return location;
    }

    std::string scheme = parsed.tls ? "https://" : "http://";
    std::string authority = parsed.host;
    if ((parsed.tls && parsed.port != 443) || (!parsed.tls && parsed.port != 80)) {
        authority += ":" + std::to_string(parsed.port);
    }

    if (location.rfind("//", 0) == 0) {
        return scheme + location.substr(2);
    }
    if (!location.empty() && location.front() == '/') {
        return scheme + authority + location;
    }

    size_t query = parsed.path.find('?');
    std::string path = query == std::string::npos ? parsed.path : parsed.path.substr(0, query);
    size_t slash = path.rfind('/');
    std::string directory = slash == std::string::npos ? "/" : path.substr(0, slash + 1);
    return scheme + authority + directory + location;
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
    std::string current_url = url;
    std::string current_method = method;
    std::string current_body = body;
    Headers current_headers = headers;

    for (int hop = 0; hop <= 5; ++hop) {
        if (ani::async::stopping()) {
            Response response;
            response.error = "cancelled";
            return response;
        }
        Url parsed = parseUrl(current_url);
        ani::logMessage("http %s %s", current_method.c_str(), current_url.c_str());
        if (!parsed.valid) {
            Response response;
            response.error = "invalid url";
            ani::logMessage("http invalid url");
            return response;
        }

        Response response =
            requestOnce(current_method, parsed, current_body, current_headers, timeout_ms);
        if (response.status != 301 && response.status != 302 && response.status != 303 &&
            response.status != 307 && response.status != 308) {
            return response;
        }

        auto location = response.headers.find("location");
        if (location == response.headers.end() || location->second.empty()) {
            return response;
        }
        if (hop == 5) {
            response.error = "too many redirects";
            return response;
        }

        current_url = resolveUrl(current_url, location->second);
        if (response.status == 303 ||
            ((response.status == 301 || response.status == 302) &&
             (current_method == "POST" || current_method == "PUT"))) {
            current_method = "GET";
            current_body.clear();
            current_headers.erase("Content-Type");
            current_headers.erase("content-type");
        }
        ani::logMessage("http redirect -> %s", current_url.c_str());
    }

    Response response;
    response.error = "too many redirects";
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

Response patch(const std::string &url, const std::string &body, const Headers &headers) {
    return request("PATCH", url, body, headers);
}

Response head(const std::string &url, const Headers &headers) {
    return request("HEAD", url, {}, headers);
}

ani::async::Task<Response> getAsync(const std::string &url, const Headers &headers) {
    return ani::async::run([url, headers] {
        return get(url, headers);
    });
}

ani::async::Task<Response> postAsync(const std::string &url, const std::string &body, const Headers &headers) {
    return ani::async::run([url, body, headers] {
        return post(url, body, headers);
    });
}

ani::async::Task<Response> putAsync(const std::string &url, const std::string &body, const Headers &headers) {
    return ani::async::run([url, body, headers] {
        return put(url, body, headers);
    });
}

ani::async::Task<Response> patchAsync(const std::string &url, const std::string &body, const Headers &headers) {
    return ani::async::run([url, body, headers] {
        return patch(url, body, headers);
    });
}

ani::async::Task<Response> delAsync(const std::string &url, const Headers &headers) {
    return ani::async::run([url, headers] {
        return del(url, headers);
    });
}

ani::async::Task<Response> headAsync(const std::string &url, const Headers &headers) {
    return ani::async::run([url, headers] {
        return head(url, headers);
    });
}

ani::async::Task<Response> requestAsync(const std::string &method, const std::string &url,
                            const std::string &body, const Headers &headers, int timeout_ms) {
    return ani::async::run([method, url, body, headers, timeout_ms] {
        return request(method, url, body, headers, timeout_ms);
    });
}

}
