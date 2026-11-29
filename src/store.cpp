/*
 * Light Kick TV for PS5 - reading and writing the store file.
 * Format: one record per line, fields separated by tabs, the first field the
 * record's kind. Small enough (a few KB) to rewrite whole after each change,
 * which also keeps it readable if someone opens it by hand.
 * SPDX-License-Identifier: MIT
 */

#include "store.hpp"

#include "paths.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <sys/stat.h>

namespace store
{
namespace
{
constexpr std::size_t max_follows = 50;
constexpr std::size_t max_recents = 8;
constexpr std::size_t max_searches = 10;
constexpr std::size_t max_resume = 60;
constexpr std::size_t max_watched = 200;
constexpr std::size_t max_continue = 20;

std::vector<Channel_ref> g_follows;
std::vector<Channel_ref> g_recents;
std::vector<std::string> g_searches;
std::map<std::string, Resume> g_resume;
std::map<std::string, long long> g_watched;
std::map<std::string, Continue> g_continue;
std::string g_ui = "en";
std::string g_quality = "auto";
std::string g_sort = "featured";
std::vector<std::string> g_langs;
bool g_chat = true;

// Tabs and newlines would break the format; the app never needs them in a name.
std::string clean(const std::string &text) noexcept
{
    std::string out;
    out.reserve(text.size());
    for (const char c : text)
        out.push_back(c == '\t' || c == '\n' || c == '\r' ? ' ' : c);
    return out;
}

std::vector<std::string> split(const std::string &line) noexcept
{
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true)
    {
        const std::size_t tab = line.find('\t', start);
        if (tab == std::string::npos)
        {
            fields.push_back(line.substr(start));
            return fields;
        }
        fields.push_back(line.substr(start, tab - start));
        start = tab + 1;
    }
}

long long number(const std::string &text) noexcept
{
    return std::atoll(text.c_str());
}

long long now_seconds() noexcept
{
    return static_cast<long long>(std::time(nullptr));
}

void put(std::string &out, const std::string &text) noexcept
{
    out += clean(text);
    out += '\t';
}

void put(std::string &out, long long value) noexcept
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%lld", value);
    out += buffer;
    out += '\t';
}
} // namespace

void load() noexcept
{
    g_follows.clear();
    g_recents.clear();
    g_searches.clear();
    g_resume.clear();
    g_watched.clear();
    g_continue.clear();
    g_langs.clear();

    FILE *file = std::fopen(LKT_STORE, "r");
    if (!file)
        return;
    char line[2048];
    while (std::fgets(line, sizeof line, file))
    {
        line[std::strcspn(line, "\r\n")] = '\0';
        if (!line[0])
            continue;
        const std::vector<std::string> f = split(line);
        const std::string &kind = f[0];
        auto field = [&f](std::size_t at) -> std::string { return at < f.size() ? f[at] : std::string(); };
        if (kind == "ui" && f.size() > 1)
            g_ui = field(1);
        else if (kind == "quality" && f.size() > 1)
            g_quality = field(1);
        else if (kind == "sort" && f.size() > 1)
            g_sort = field(1);
        else if (kind == "chat" && f.size() > 1)
            g_chat = field(1) != "0";
        else if (kind == "langs" && f.size() > 1)
        {
            for (const char c : field(1))
                if (c != ',')
                    g_langs.push_back(std::string(1, c));
        }
        else if (kind == "follow" && f.size() > 2)
            g_follows.push_back(Channel_ref{field(1), field(2), field(3)});
        else if (kind == "recent" && f.size() > 2)
            g_recents.push_back(Channel_ref{field(1), field(2), field(3)});
        else if (kind == "search" && f.size() > 1 && !field(1).empty())
            g_searches.push_back(field(1));
        else if (kind == "resume" && f.size() > 4)
            g_resume[field(1)] = Resume{field(1), static_cast<int>(number(field(2))),
                                        static_cast<int>(number(field(3))), number(field(4))};
        else if (kind == "watched" && f.size() > 2)
            g_watched[field(1)] = number(field(2));
        else if (kind == "continue" && f.size() > 8)
            g_continue[field(1)] = Continue{field(1), field(2), field(3), field(4),
                                            field(5), field(6), static_cast<int>(number(field(7))),
                                            number(field(8))};
    }
    std::fclose(file);
}

void save() noexcept
{
    (void)mkdir(LKT_SYSTEM, 0777);
    (void)mkdir(LKT_DATA, 0777);
    std::string out;
    out.reserve(8 * 1024);
    put(out, "ui");
    out.pop_back();
    out += '\t' + clean(g_ui) + '\n';
    out += "quality\t" + clean(g_quality) + "\n";
    out += "sort\t" + clean(g_sort) + "\n";
    out += std::string("chat\t") + (g_chat ? "1" : "0") + "\n";
    std::string langs;
    for (const std::string &code : g_langs)
        langs += code;
    out += "langs\t" + langs + "\n";
    for (const Channel_ref &follow : g_follows)
    {
        put(out, "follow");
        put(out, follow.slug);
        put(out, follow.name);
        out += clean(follow.pic) + "\n";
    }
    for (const Channel_ref &recent : g_recents)
    {
        put(out, "recent");
        put(out, recent.slug);
        put(out, recent.name);
        out += clean(recent.pic) + "\n";
    }
    for (const std::string &search : g_searches)
        out += "search\t" + clean(search) + "\n";
    for (const auto &entry : g_resume)
    {
        put(out, "resume");
        put(out, entry.first);
        put(out, entry.second.t);
        put(out, entry.second.d);
        put(out, entry.second.at);
        out.pop_back();
        out += '\n';
    }
    for (const auto &entry : g_watched)
    {
        put(out, "watched");
        put(out, entry.first);
        put(out, entry.second);
        out.pop_back();
        out += '\n';
    }
    for (const auto &entry : g_continue)
    {
        const Continue &c = entry.second;
        put(out, "continue");
        put(out, c.id);
        put(out, c.source);
        put(out, c.title);
        put(out, c.thumb);
        put(out, c.channel);
        put(out, c.slug);
        put(out, c.duration);
        put(out, c.at);
        out.pop_back();
        out += '\n';
    }

    const std::string temporary = std::string(LKT_STORE) + ".tmp";
    FILE *file = std::fopen(temporary.c_str(), "w");
    if (!file)
        return;
    const bool written = std::fwrite(out.data(), 1, out.size(), file) == out.size();
    if (std::fclose(file) != 0 || !written)
        return;
    std::rename(temporary.c_str(), LKT_STORE);
}

// ---- Settings ----
std::string ui_language() noexcept { return g_ui; }
void set_ui_language(const std::string &code) noexcept { g_ui = code; save(); }
std::string quality() noexcept { return g_quality; }
void set_quality(const std::string &value) noexcept { g_quality = value; save(); }
bool chat() noexcept { return g_chat; }
void set_chat(bool on) noexcept { g_chat = on; save(); }
std::vector<std::string> filter_languages() noexcept { return g_langs; }
void set_filter_languages(const std::vector<std::string> &codes) noexcept
{
    g_langs = codes;
    save();
}
std::string filter_sort() noexcept { return g_sort; }
void set_filter_sort(const std::string &sort) noexcept
{
    g_sort = sort;
    save();
}

// ---- Followed channels ----
std::vector<Channel_ref> follows() noexcept { return g_follows; }

bool is_followed(const std::string &slug) noexcept
{
    for (const Channel_ref &channel : g_follows)
        if (channel.slug == slug)
            return true;
    return false;
}

void follow(const Channel_ref &channel) noexcept
{
    if (channel.slug.empty() || is_followed(channel.slug))
        return;
    g_follows.insert(g_follows.begin(), channel);
    if (g_follows.size() > max_follows)
        g_follows.resize(max_follows);
    save();
}

void unfollow(const std::string &slug) noexcept
{
    const auto end = std::remove_if(g_follows.begin(), g_follows.end(),
                                    [&slug](const Channel_ref &c) { return c.slug == slug; });
    if (end == g_follows.end())
        return;
    g_follows.erase(end, g_follows.end());
    save();
}

// ---- Recently watched ----
std::vector<Channel_ref> recents() noexcept { return g_recents; }

void add_recent(const Channel_ref &channel) noexcept
{
    if (channel.slug.empty())
        return;
    const auto end = std::remove_if(g_recents.begin(), g_recents.end(),
                                    [&channel](const Channel_ref &c) { return c.slug == channel.slug; });
    g_recents.erase(end, g_recents.end());
    g_recents.insert(g_recents.begin(), channel);
    if (g_recents.size() > max_recents)
        g_recents.resize(max_recents);
    save();
}

// ---- Recent searches ----
std::vector<std::string> searches() noexcept { return g_searches; }

void add_search(const std::string &query) noexcept
{
    std::string trimmed = query;
    while (!trimmed.empty() && trimmed.front() == ' ')
        trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && trimmed.back() == ' ')
        trimmed.pop_back();
    if (trimmed.size() < 2)
        return;
    std::string lower = trimmed;
    for (char &c : lower)
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    const auto end = std::remove_if(g_searches.begin(), g_searches.end(), [&lower](const std::string &s) {
        std::string other = s;
        for (char &c : other)
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
        return other == lower;
    });
    g_searches.erase(end, g_searches.end());
    g_searches.insert(g_searches.begin(), trimmed);
    if (g_searches.size() > max_searches)
        g_searches.resize(max_searches);
    save();
}

void clear_searches() noexcept
{
    g_searches.clear();
    save();
}

// ---- Resume points, watched marks, continue watching ----
bool resume(const std::string &id, Resume &out) noexcept
{
    const auto found = g_resume.find(id);
    if (found == g_resume.end())
        return false;
    out = found->second;
    return true;
}

void set_resume(const std::string &id, int position, int duration) noexcept
{
    if (id.empty())
        return;
    // Within the last minute counts as watched to the end: remembered as
    // watched, no resume point (it starts from the beginning next time).
    if (position >= 30 && duration && duration - position < 60)
        set_watched(id);
    if (position < 30 || (duration && duration - position < 60))
        g_resume.erase(id);
    else
        g_resume[id] = Resume{id, position, duration, now_seconds()};
    if (g_resume.size() > max_resume)
    {
        auto oldest = g_resume.begin();
        for (auto it = g_resume.begin(); it != g_resume.end(); ++it)
            if (it->second.at < oldest->second.at)
                oldest = it;
        g_resume.erase(oldest);
    }
    save();
}

bool watched(const std::string &id) noexcept
{
    return g_watched.find(id) != g_watched.end();
}

void set_watched(const std::string &id) noexcept
{
    if (id.empty())
        return;
    g_watched[id] = now_seconds();
    while (g_watched.size() > max_watched)
    {
        auto oldest = g_watched.begin();
        for (auto it = g_watched.begin(); it != g_watched.end(); ++it)
            if (it->second < oldest->second)
                oldest = it;
        g_watched.erase(oldest);
    }
    save();
}

void save_continue(const Continue &entry) noexcept
{
    if (entry.id.empty() || entry.source.empty())
        return;
    Continue copy = entry;
    copy.at = now_seconds();
    g_continue[entry.id] = copy;
    if (g_continue.size() > max_continue)
    {
        auto oldest = g_continue.begin();
        for (auto it = g_continue.begin(); it != g_continue.end(); ++it)
            if (it->second.at < oldest->second.at)
                oldest = it;
        g_continue.erase(oldest);
    }
    save();
}

std::vector<Continue> continue_list(int max) noexcept
{
    std::vector<Continue> out;
    for (const auto &entry : g_resume)
    {
        const auto found = g_continue.find(entry.first);
        if (found != g_continue.end())
            out.push_back(found->second);
    }
    std::sort(out.begin(), out.end(),
              [](const Continue &a, const Continue &b) { return a.at > b.at; });
    if (static_cast<int>(out.size()) > max)
        out.resize(static_cast<std::size_t>(max));
    return out;
}

} // namespace store
