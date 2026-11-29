/*
 * Light Kick TV for PS5 - Kick's public endpoints. SPDX-License-Identifier: MIT
 */

#include "kick.hpp"

#include "json.hpp"
#include "net.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace kick
{
namespace
{
using json::Type;
using json::Value;

std::string text_of(const Value *value) noexcept
{
    return value && value->type == Type::string ? value->text : std::string();
}

// Kick sends some counts as numbers and some as strings (a channel's
// followers_count is "1885513"): both are read here, thousands separators and
// all.
long long count_of(const Value *value) noexcept
{
    if (!value)
        return 0;
    if (value->type == Type::string)
    {
        long long number = 0;
        bool started = false;
        for (char c : value->text)
        {
            if (c >= '0' && c <= '9')
            {
                number = number * 10 + (c - '0');
                started = true;
            }
            else if (c == ',' || c == ' ' || c == '_')
                continue; // 1,885,513
            else if (started)
                break;
        }
        return number;
    }
    return value->integer_or(0);
}

// Kick sends pictures either as a URL or as an object with a srcset
// ("url 320w, url 640w") or a single src. Pick the width closest to `wanted`.
std::string pick_image(const Value *image, int wanted = 480) noexcept
{
    if (!image || image->is_null())
        return {};
    if (image->type == Type::string)
        return image->text;
    const Value *set = image->get("srcset");
    if (!set)
        set = image->get("responsive");
    if (set && set->type == Type::string && !set->text.empty())
    {
        std::string best, best_text;
        long long best_diff = -1;
        std::size_t at = 0;
        const std::string &all = set->text;
        while (at < all.size())
        {
            std::size_t comma = all.find(',', at);
            if (comma == std::string::npos)
                comma = all.size();
            std::string part = all.substr(at, comma - at);
            at = comma + 1;
            while (!part.empty() && (part.front() == ' ' || part.front() == '\t'))
                part.erase(part.begin());
            while (!part.empty() && (part.back() == ' ' || part.back() == '\t'))
                part.pop_back();
            if (part.empty())
                continue;
            const std::size_t space = part.find_last_of(" \t");
            std::string url = part, size;
            if (space != std::string::npos)
            {
                url = part.substr(0, space);
                size = part.substr(space + 1);
            }
            if (!size.empty() && size.back() == 'w')
                size.pop_back();
            const long long width = std::atoll(size.c_str());
            const long long diff = width > 0 ? std::llabs(width - wanted) : 1000000;
            if (best_diff < 0 || diff < best_diff)
            {
                best_diff = diff;
                best = url;
            }
        }
        if (!best.empty())
            return best;
    }
    if (const Value *src = image->get("src"))
        if (src->type == Type::string && !src->text.empty())
            return src->text;
    if (const Value *url = image->get("url"))
        if (url->type == Type::string)
            return url->text;
    return {};
}

std::string profile_pic(const Value *user) noexcept
{
    if (!user)
        return {};
    if (const Value *pic = user->get("profile_pic"))
        if (pic->type == Type::string)
            return pic->text;
    if (const Value *pic = user->get("profilepic"))
        if (pic->type == Type::string)
            return pic->text;
    return {};
}

// Why the last request failed ("HTTPS error 0x8095f00c", "HTTP 429"...).
// Empty after one that worked. Read by the screens' error notes.
std::string failure;

Value fetch(const std::string &url) noexcept
{
    Value out;
    const net::Reply reply = net::get(url);
    if (!reply.ok)
    {
        char code[64];
        if (reply.status > 0)
            std::snprintf(code, sizeof code, "HTTP %d", reply.status);
        else if (reply.error != 0)
            std::snprintf(code, sizeof code, "HTTPS error 0x%08x",
                          static_cast<unsigned>(reply.error));
        else
            std::snprintf(code, sizeof code, "no answer");
        failure = code;
        return out;
    }
    if (!json::parse(reply.body, out))
    {
        out = Value{};
        failure = "unexpected answer";
        return out;
    }
    failure.clear();
    return out;
}

/* Past-broadcast previews. Kick's API returns the channel's current thumbnail
   for every broadcast, while each broadcast still has its own preview on
   images.kick.com, addressed by the two ids in its video URL:
     stream.kick.com/.../ivs/v1/<account>/<contentId>/<y>/<m>/<d>/<h>/<min>/<sessionId>/media/hls/master.m3u8
     -> images.kick.com/video_thumbnails/<contentId>/<sessionId>/480.webp            */
bool vod_thumb(const std::string &source, std::string &thumb, std::string &) noexcept
{
    if (source.empty())
        return false;
    // /ivs/v1/<acct>/<content>/<y>/<m>/<d>/<h>/<min>/<session>/media/
    const char *marker = "/ivs/v1/";
    const std::size_t start = source.find(marker);
    if (start == std::string::npos)
        return false;
    std::vector<std::string> parts;
    std::size_t at = start + std::char_traits<char>::length(marker);
    while (at < source.size() && parts.size() < 9)
    {
        std::size_t slash = source.find('/', at);
        if (slash == std::string::npos)
            slash = source.size();
        parts.push_back(source.substr(at, slash - at));
        at = slash + 1;
    }
    if (parts.size() < 8 || parts[1].empty() || parts[7].empty())
        return false;
    thumb = "https://images.kick.com/video_thumbnails/" + parts[1] + "/" + parts[7] + "/480.webp";
    return true;
}

Category category_item(const Value *item) noexcept
{
    Category category;
    if (!item)
        return category;
    if (const Value *id = item->get("id"))
        category.id = std::to_string(id->integer_or(0));
    category.slug = text_of(item->get("slug"));
    category.name = text_of(item->get("name"));
    if (category.name.empty())
        category.name = category.slug;
    category.viewers = count_of(item->get("viewers"));
    category.banner = pick_image(item->get("banner"), 285);
    return category;
}
} // namespace

std::string encode(const std::string &text) noexcept
{
    static const char *hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size());
    for (const unsigned char c : text)
    {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
            c == '_' || c == '.' || c == '~')
            out.push_back(static_cast<char>(c));
        else
        {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 15]);
        }
    }
    return out;
}

std::string compact(long long value) noexcept
{
    char buffer[32];
    if (value >= 1000000)
        std::snprintf(buffer, sizeof buffer, "%.1fM", static_cast<double>(value) / 1000000.0);
    else if (value >= 1000)
        std::snprintf(buffer, sizeof buffer, "%.1fK", static_cast<double>(value) / 1000.0);
    else
        std::snprintf(buffer, sizeof buffer, "%lld", value);
    // 12.0K reads as 12K.
    std::string out(buffer);
    const std::size_t dot = out.find(".0");
    if (dot != std::string::npos)
        out.erase(dot, 2);
    return out;
}

const std::string &last_error() noexcept
{
    return failure;
}

bool livestreams(const std::string &sort, const std::vector<std::string> &languages,
                 const std::string &category, const std::string &after, std::vector<Stream> &out,
                 std::string &next) noexcept
{
    std::string url = "https://web.kick.com/api/v1/livestreams?limit=24&sort=";
    url += sort == "viewers" ? "viewer_count_desc" : "featured";
    if (!category.empty())
        url += "&category_id=" + encode(category);
    for (const std::string &code : languages)
        url += "&language=" + encode(code);
    if (!after.empty())
        url += "&after=" + encode(after);

    const Value root = fetch(url);
    const Value *data = root.get("data");
    if (!data)
        return false;
    out.clear();
    next.clear();
    if (const Value *pagination = data->get("pagination"))
        next = text_of(pagination->get("next_cursor"));
    const Value *list = data->get("livestreams");
    if (!list || !list->is_array())
        return true;
    for (const Value &item : list->items)
    {
        const Value *channel = item.get("channel");
        if (!channel)
            continue;
        Stream stream;
        stream.slug = text_of(channel->get("slug"));
        if (stream.slug.empty())
            continue;
        stream.name = text_of(channel->get("username"));
        if (stream.name.empty())
            stream.name = stream.slug;
        stream.pic = profile_pic(channel);
        stream.title = text_of(item.get("title"));
        stream.viewers = count_of(item.get("viewer_count"));
        stream.started = text_of(item.get("start_time"));
        if (const Value *cat = item.get("category"))
            stream.category = text_of(cat->get("name"));
        stream.thumb = pick_image(item.get("thumbnail"), 480);
        out.push_back(std::move(stream));
    }
    return true;
}

bool channel(const std::string &slug, Channel &out) noexcept
{
    const Value root = fetch("https://kick.com/api/v2/channels/" + encode(slug));
    if (!root.is_object())
        return false;
    out = Channel{};
    if (const Value *id = root.get("id"))
        out.id = std::to_string(id->integer_or(0));
    out.slug = text_of(root.get("slug"));
    if (out.slug.empty())
        out.slug = slug;
    const Value *user = root.get("user");
    out.name = text_of(user ? user->get("username") : nullptr);
    if (out.name.empty())
        out.name = out.slug;
    out.pic = profile_pic(user);
    out.followers = count_of(root.get("followers_count"));
    out.playback = text_of(root.get("playback_url"));
    if (const Value *chatroom = root.get("chatroom"))
        out.chatroom = text_of(chatroom->get("id"));
    const Value *live = root.get("livestream");
    if (live && !live->is_null() && !out.playback.empty())
    {
        out.live = true;
        out.title = text_of(live->get("session_title"));
        out.viewers = count_of(live->get("viewer_count"));
        out.thumb = pick_image(live->get("thumbnail"), 480);
        if (const Value *cats = live->get("categories"))
            if (const Value *first = cats->at(0))
                out.category = text_of(first->get("name"));
    }
    return true;
}

bool videos(const std::string &slug, std::vector<Vod> &out) noexcept
{
    const Value root = fetch("https://kick.com/api/v2/channels/" + encode(slug) + "/videos");
    const Value *list = root.is_array() ? &root : root.get("data");
    if (!list || !list->is_array())
        return false;
    out.clear();
    for (const Value &item : list->items)
    {
        Vod vod;
        if (const Value *video = item.get("video"))
            vod.id = text_of(video->get("uuid"));
        if (vod.id.empty())
            if (const Value *id = item.get("id"))
                vod.id = std::to_string(id->integer_or(0));
        vod.source = text_of(item.get("source"));
        if (vod.source.empty())
            continue;
        vod.title = text_of(item.get("session_title"));
        vod.duration = static_cast<int>(count_of(item.get("duration")) / 1000);
        vod.ongoing = item.get("is_live") && item.get("is_live")->bool_or(false);
        vod.created = text_of(item.get("start_time"));
        if (vod.created.empty())
            vod.created = text_of(item.get("created_at"));
        vod.thumb = pick_image(item.get("thumbnail"), 480);
        if (const Value *video = item.get("video"))
            vod.views = count_of(video->get("views"));
        if (!vod.views)
            vod.views = count_of(item.get("views"));
        if (const Value *cats = item.get("categories"))
            if (const Value *first = cats->at(0))
                vod.category = text_of(first->get("name"));
        // The per-broadcast preview goes over Kick's own picture as a fallback.
        std::string per_broadcast;
        vod.fallback = vod.thumb;
        if (vod_thumb(vod.source, per_broadcast, vod.fallback))
            vod.thumb = per_broadcast;
        out.push_back(std::move(vod));
    }
    return true;
}

bool clips(const std::string &slug, std::vector<Clip> &out) noexcept
{
    const std::string base = "https://kick.com/api/v2/channels/" + encode(slug) + "/clips?sort=view&time=";
    auto read = [&out](const Value &root) {
        const Value *list = root.get("clips");
        if (!list || !list->is_array())
            return;
        for (const Value &item : list->items)
        {
            Clip clip;
            if (const Value *id = item.get("id"))
                clip.id = std::to_string(id->integer_or(0));
            clip.title = text_of(item.get("title"));
            clip.source = text_of(item.get("video_url"));
            if (clip.source.empty())
                clip.source = text_of(item.get("clip_url"));
            if (clip.source.empty())
                continue;
            clip.thumb = text_of(item.get("thumbnail_url"));
            clip.duration = static_cast<int>(count_of(item.get("duration")));
            clip.views = count_of(item.get("views"));
            if (!clip.views)
                clip.views = count_of(item.get("view_count"));
            clip.created = text_of(item.get("created_at"));
            if (const Value *cat = item.get("category"))
                clip.category = text_of(cat->get("name"));
            out.push_back(std::move(clip));
        }
    };
    out.clear();
    const Value month = fetch(base + "month");
    read(month);
    if (!out.empty())
        return true;
    read(fetch(base + "all"));
    return true;
}

bool categories(int page, std::vector<Category> &out, bool &has_next) noexcept
{
    const Value root = fetch("https://kick.com/api/v1/subcategories?limit=24&page=" +
                             std::to_string(page < 1 ? 1 : page));
    const Value *list = root.get("data");
    if (!list || !list->is_array())
        return false;
    out.clear();
    for (const Value &item : list->items)
    {
        Category category = category_item(&item);
        if (!category.id.empty())
            out.push_back(std::move(category));
    }
    has_next = !root.get("next_page_url")->is_null() && root.get("next_page_url") != nullptr;
    return true;
}

bool search(const std::string &query, Search &out) noexcept
{
    const Value root = fetch("https://kick.com/api/search?searched_word=" + encode(query));
    if (!root.is_object())
        return false;
    out.channels.clear();
    out.categories.clear();
    if (const Value *list = root.get("channels"))
        for (const Value &item : list->items)
        {
            Channel channel;
            channel.slug = text_of(item.get("slug"));
            if (channel.slug.empty())
                continue;
            const Value *user = item.get("user");
            channel.name = text_of(user ? user->get("username") : nullptr);
            if (channel.name.empty())
                channel.name = channel.slug;
            channel.pic = profile_pic(user);
            channel.followers = count_of(item.get("followers_count"));
            const Value *live = item.get("isLive");
            if (!live)
                live = item.get("is_live");
            channel.live = live && live->bool_or(false);
            out.channels.push_back(std::move(channel));
        }
    if (const Value *list = root.get("categories"))
        for (const Value &item : list->items)
        {
            Category category = category_item(&item);
            if (!category.id.empty())
                out.categories.push_back(std::move(category));
        }
    return true;
}

} // namespace kick
