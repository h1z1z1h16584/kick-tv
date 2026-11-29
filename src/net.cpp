/*
 * Light Kick TV for PS5 - HTTPS. SPDX-License-Identifier: MIT
 */

#include "net.hpp"

#if defined(LKT_PS5)

#include <cstdint>

// The console's own HTTPS stack. Header files for these aren't in the public
// SDK, so the prototypes are declared here (as the kit's update check does).
extern "C"
{
    int sceNetPoolCreate(const char *name, int size, int flags);
    int sceNetPoolDestroy(int pool);
    int sceSslInit(std::size_t pool_size);
    int sceSslTerm(int context);
    int sceHttpInit(int net_pool, int ssl_context, std::size_t pool_size);
    int sceHttpTerm(int context);
    int sceHttpCreateTemplate(int context, const char *user_agent, int version, int auto_proxy);
    int sceHttpDeleteTemplate(int template_id);
    int sceHttpCreateConnectionWithURL(int template_id, const char *url, int keep_alive);
    int sceHttpDeleteConnection(int connection);
    int sceHttpCreateRequestWithURL(int connection, int method, const char *url, std::uint64_t length);
    int sceHttpDeleteRequest(int request);
    int sceHttpSetAutoRedirect(int id, int enabled);
    int sceHttpSetResolveTimeOut(int id, std::uint32_t usec);
    int sceHttpSetConnectTimeOut(int id, std::uint32_t usec);
    int sceHttpSetSendTimeOut(int id, std::uint32_t usec);
    int sceHttpSetRecvTimeOut(int id, std::uint32_t usec);
    int sceHttpsEnableOption(int id, std::uint32_t flags);
    int sceHttpSendRequest(int request, const void *data, std::size_t size);
    int sceHttpGetStatusCode(int request, int *status);
    int sceHttpReadData(int request, void *data, std::size_t size);
}

namespace net
{
namespace
{
constexpr int pool_net = 1024 * 1024;
constexpr int pool_ssl = 320 * 1024;
constexpr int pool_http = 4 * 1024 * 1024;
constexpr int http_version_1_1 = 2;
constexpr int method_get = 0;
// The console's certificate checks: verify the chain, the host name and the dates.
constexpr std::uint32_t verify_flags = 0x01 | 0x04 | 0x08 | 0x10 | 0x20 | 0x80;
constexpr const char *agent = "LightKickTV/1.0 (PlayStation 5)";
} // namespace

bool available() noexcept
{
    return true;
}

Reply get(const std::string &url, int timeout_ms, std::size_t max_bytes) noexcept
{
    Reply reply;
    const std::uint32_t timeout_us = static_cast<std::uint32_t>(timeout_ms) * 1000u;
    int pool = -1, ssl = -1, http = -1, tmpl = -1, connection = -1, request = -1;
    int result = pool = sceNetPoolCreate("light-kick-tv", pool_net, 0);
    if (result >= 0)
        result = ssl = sceSslInit(pool_ssl);
    if (result >= 0)
        result = http = sceHttpInit(pool, ssl, pool_http);
    if (result >= 0)
        result = tmpl = sceHttpCreateTemplate(http, agent, http_version_1_1, 0);
    if (result >= 0)
        result = sceHttpSetAutoRedirect(tmpl, 1);
    if (result >= 0)
        result = sceHttpSetResolveTimeOut(tmpl, timeout_us);
    if (result >= 0)
        result = sceHttpSetConnectTimeOut(tmpl, timeout_us);
    if (result >= 0)
        result = sceHttpSetSendTimeOut(tmpl, timeout_us);
    if (result >= 0)
        result = sceHttpSetRecvTimeOut(tmpl, timeout_us);
    if (result >= 0)
        result = sceHttpsEnableOption(tmpl, verify_flags);
    if (result >= 0)
        result = connection = sceHttpCreateConnectionWithURL(tmpl, url.c_str(), 0);
    if (result >= 0)
        result = request = sceHttpCreateRequestWithURL(connection, method_get, url.c_str(), 0);
    if (result >= 0)
        result = sceHttpSendRequest(request, nullptr, 0);
    if (result >= 0)
        result = sceHttpGetStatusCode(request, &reply.status);

    // A body of unknown length: read until the answer ends (0 bytes) or the cap.
    std::string body;
    body.reserve(64 * 1024);
    while (result >= 0)
    {
        char chunk[32 * 1024];
        const std::size_t room = max_bytes > body.size() ? max_bytes - body.size() : 0;
        const int got = room ? sceHttpReadData(request, chunk, room)
                             : sceHttpReadData(request, chunk, 1); // one spare byte: still more to come
        if (got < 0)
        {
            result = got;
            break;
        }
        if (got == 0)
            break;
        if (!room)
        {
            body.clear(); // bigger than the app is willing to parse
            reply.status = 0;
            break;
        }
        body.append(chunk, static_cast<std::size_t>(got));
    }

    if (request >= 0)
        (void)sceHttpDeleteRequest(request);
    if (connection >= 0)
        (void)sceHttpDeleteConnection(connection);
    if (tmpl >= 0)
        (void)sceHttpDeleteTemplate(tmpl);
    if (http >= 0)
        (void)sceHttpTerm(http);
    if (ssl >= 0)
        (void)sceSslTerm(ssl);
    if (pool >= 0)
        (void)sceNetPoolDestroy(pool);

    // Shown in the interface's error note: an unknown failure on the console is
    // something to report, and the code says what it was.
    reply.error = result < 0 ? result : 0;
    reply.ok = result >= 0 && reply.status >= 200 && reply.status < 300 && !body.empty();
    if (reply.ok)
        reply.body = std::move(body);
    return reply;
}

} // namespace net

#else // a PC build: previews draw sample data instead of asking Kick

namespace net
{
bool available() noexcept
{
    return false;
}

Reply get(const std::string &, int, std::size_t) noexcept
{
    return Reply{};
}
} // namespace net

#endif
