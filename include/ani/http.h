/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <map>
#include <string>
#include <type_traits>
#include <utility>

#include <nlohmann/json.hpp>

#include "ani/async.h"

namespace ani::http {

namespace detail {

template <typename Callback, typename ResponseT, typename = void>
struct IsInvocable : std::false_type {};

template <typename Callback, typename ResponseT>
struct IsInvocable<Callback, ResponseT,
                   decltype((void)std::declval<Callback &>()(std::declval<ResponseT>()))>
    : std::true_type {};

}

using Headers = std::map<std::string, std::string>;

struct Response {
    int status = 0;
    Headers headers;
    std::string body;
    std::string error;

    bool ok() const { return status >= 200 && status < 300; }
    nlohmann::json json() const;
};

Response get(const std::string &url, const Headers &headers = {});
Response post(const std::string &url, const std::string &body, const Headers &headers = {});
Response put(const std::string &url, const std::string &body, const Headers &headers = {});
Response patch(const std::string &url, const std::string &body, const Headers &headers = {});
Response del(const std::string &url, const Headers &headers = {});
Response head(const std::string &url, const Headers &headers = {});
Response request(const std::string &method, const std::string &url, const std::string &body = {},
                 const Headers &headers = {}, int timeout_ms = 10000);

ani::async::Task<Response> getAsync(const std::string &url, const Headers &headers = {});
ani::async::Task<Response> postAsync(const std::string &url, const std::string &body, const Headers &headers = {});
ani::async::Task<Response> putAsync(const std::string &url, const std::string &body, const Headers &headers = {});
ani::async::Task<Response> patchAsync(const std::string &url, const std::string &body, const Headers &headers = {});
ani::async::Task<Response> delAsync(const std::string &url, const Headers &headers = {});
ani::async::Task<Response> headAsync(const std::string &url, const Headers &headers = {});
ani::async::Task<Response> requestAsync(const std::string &method, const std::string &url, const std::string &body = {},
                            const Headers &headers = {}, int timeout_ms = 10000);

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void getAsync(const std::string &url, Callback &&callback, const Headers &headers = {}) {
    ani::async::run([url, headers] {
        return get(url, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void postAsync(const std::string &url, const std::string &body, Callback &&callback,
               const Headers &headers = {}) {
    ani::async::run([url, body, headers] {
        return post(url, body, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void putAsync(const std::string &url, const std::string &body, Callback &&callback,
              const Headers &headers = {}) {
    ani::async::run([url, body, headers] {
        return put(url, body, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void patchAsync(const std::string &url, const std::string &body, Callback &&callback,
                const Headers &headers = {}) {
    ani::async::run([url, body, headers] {
        return patch(url, body, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void delAsync(const std::string &url, Callback &&callback, const Headers &headers = {}) {
    ani::async::run([url, headers] {
        return del(url, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void headAsync(const std::string &url, Callback &&callback, const Headers &headers = {}) {
    ani::async::run([url, headers] {
        return head(url, headers);
    }, std::forward<Callback>(callback));
}

template <typename Callback,
          typename std::enable_if<
              detail::IsInvocable<Callback, Response>::value, int>::type = 0>
void requestAsync(const std::string &method, const std::string &url, const std::string &body,
                  const Headers &headers, int timeout_ms, Callback &&callback) {
    ani::async::run([method, url, body, headers, timeout_ms] {
        return request(method, url, body, headers, timeout_ms);
    }, std::forward<Callback>(callback));
}

}
