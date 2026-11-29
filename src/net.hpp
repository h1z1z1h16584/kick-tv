/*
 * Light Kick TV for PS5 - HTTPS for the two places the app runs.
 * On the console it uses the system's sceHttp/sceSsl (the sequence the
 * ps5-native-app-boilerplate update-check uses, proven on hardware); on a PC
 * build there is no network: previews draw sample data.
 *
 * Every call blocks: use it from a worker thread (app.cpp has one), never from
 * the drawing loop. SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstddef>
#include <string>

namespace net
{
struct Reply
{
    bool ok = false;   // a complete answer arrived
    int status = 0;    // HTTP status, 0 when the request itself failed
    int error = 0;     // the console's own error code when the request failed
    std::string body;
};

// False when this build can't make requests (the PC preview).
[[nodiscard]] bool available() noexcept;

// A GET. Answers bigger than max_bytes are refused rather than truncated.
Reply get(const std::string& url, int timeout_ms = 15000,
          std::size_t max_bytes = 6u << 20) noexcept;
} // namespace net
