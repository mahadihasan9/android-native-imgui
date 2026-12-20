/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#pragma once

#include <map>
#include <string>

#include <nlohmann/json.hpp>

namespace ani::http {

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

}
