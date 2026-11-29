/*
 * Light Kick TV for PS5 - the picture cache. SPDX-License-Identifier: MIT
 */

#include "imgs.hpp"

#include "app.hpp"
#include "net.hpp"
#include "stb_image.h"

#include <cstdlib>
#include <map>
#include <vector>

namespace imgs
{
namespace
{
constexpr std::size_t max_entries = 96;
constexpr std::size_t trim_to = 72;
constexpr std::size_t max_bytes = 4u << 20;

struct Entry
{
    starter::image::Image image;
    bool asked = false; // a download was started
    bool failed = false;
    std::uint64_t used_ms = 0;
};

std::map<std::string, Entry> g_entries;
std::uint64_t g_tick = 0;

starter::image::Image decode(const std::string &bytes) noexcept
{
    starter::image::Image out;
    if (bytes.size() < 32)
        return out;
    int w = 0, h = 0, channels = 0;
    // Down to at most 480 px wide: the cards never show more, and it keeps the
    // console's memory for pictures bounded.
    stbi_set_flip_vertically_on_load(0);
    unsigned char *rgba = stbi_load_from_memory(
        reinterpret_cast<const stbi_uc *>(bytes.data()), static_cast<int>(bytes.size()), &w, &h,
        &channels, 4);
    if (!rgba)
        return out;
    if (w > 480)
    {
        const int target_w = 480;
        const int target_h = h * target_w / (w > 0 ? w : 1);
        unsigned char *small =
            static_cast<unsigned char *>(std::malloc(sizeof(std::uint32_t) * target_w * target_h));
        if (small)
        {
            for (int y = 0; y < target_h; ++y)
                for (int x = 0; x < target_w; ++x)
                {
                    const int sx = x * w / target_w;
                    const int sy = y * h / target_h;
                    const unsigned char *in = rgba + 4 * (sy * w + sx);
                    unsigned char *out_px = small + 4 * (y * target_w + x);
                    out_px[0] = in[0];
                    out_px[1] = in[1];
                    out_px[2] = in[2];
                    out_px[3] = 255;
                }
            stbi_image_free(rgba);
            rgba = small;
            w = target_w;
            h = target_h;
        }
    }
    out.w = w;
    out.h = h;
    out.pixels = reinterpret_cast<std::uint32_t *>(rgba);
    return out;
}

void trim() noexcept
{
    while (g_entries.size() > max_entries)
    {
        auto oldest = g_entries.begin();
        for (auto it = g_entries.begin(); it != g_entries.end(); ++it)
            if (it->second.used_ms < oldest->second.used_ms)
                oldest = it;
        if (oldest == g_entries.end())
            return;
        starter::image::unload(oldest->second.image);
        g_entries.erase(oldest);
    }
}

void start(const std::string &url) noexcept
{
    lktv::post([url] {
        const net::Reply reply = net::get(url, 12000, max_bytes);
        starter::image::Image picture;
        bool ok = false;
        if (reply.ok)
        {
            picture = decode(reply.body);
            ok = picture.loaded();
        }
        lktv::deliver([url, picture, ok]() mutable {
            Entry &entry = g_entries[url];
            entry.asked = true;
            entry.failed = !ok;
            entry.used_ms = ++g_tick;
            if (ok)
                entry.image = picture;
            else
                starter::image::unload(picture);
        });
    });
}
} // namespace

const starter::image::Image *get(const std::string &url) noexcept
{
    if (url.empty())
        return nullptr;
    auto found = g_entries.find(url);
    if (found == g_entries.end())
    {
        Entry entry;
        entry.asked = !net::available();
        entry.failed = !net::available();
        entry.used_ms = ++g_tick;
        found = g_entries.emplace(url, std::move(entry)).first;
        if (net::available())
            start(url);
        return nullptr;
    }
    found->second.used_ms = ++g_tick;
    return found->second.image.loaded() ? &found->second.image : nullptr;
}

void update() noexcept
{
    trim();
}

void clear() noexcept
{
    for (auto &entry : g_entries)
        starter::image::unload(entry.second.image);
    g_entries.clear();
}

int count() noexcept
{
    return static_cast<int>(g_entries.size());
}

} // namespace imgs
