/*
 * Light Kick TV for PS5 - the app's own memory: followed channels, recently
 * watched channels, resume points, recent searches and settings. Everything
 * stays on the console, in one small text file under /data (as on the TV).
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>
#include <vector>

namespace store
{
struct Channel_ref
{
    std::string slug;
    std::string name;
    std::string pic;
};

// A past broadcast that "Continue watching" can show and play without opening
// its channel: kept for the last 20 played.
struct Continue
{
    std::string id;
    std::string source;
    std::string title;
    std::string thumb;
    std::string channel;
    std::string slug;
    int duration = 0;
    long long at = 0;
};

struct Resume
{
    std::string id;
    int t = 0;
    int d = 0;
    long long at = 0;
};

void load() noexcept; // once, at startup
void save() noexcept; // writes the file (small; called after each change)

// ---- Settings ----
[[nodiscard]] std::string ui_language() noexcept;
void set_ui_language(const std::string &code) noexcept;
[[nodiscard]] std::string quality() noexcept; // "auto" or a height, e.g. "1080"
void set_quality(const std::string &value) noexcept;
[[nodiscard]] bool chat() noexcept;
void set_chat(bool on) noexcept;
[[nodiscard]] std::vector<std::string> filter_languages() noexcept; // empty = all
void set_filter_languages(const std::vector<std::string> &codes) noexcept;
[[nodiscard]] std::string filter_sort() noexcept; // "featured" or "viewers"
void set_filter_sort(const std::string &sort) noexcept;

// ---- Followed channels (local to this console, no Kick account) ----
[[nodiscard]] std::vector<Channel_ref> follows() noexcept;
[[nodiscard]] bool is_followed(const std::string &slug) noexcept;
void follow(const Channel_ref &channel) noexcept;
void unfollow(const std::string &slug) noexcept;

// ---- Recently watched ----
[[nodiscard]] std::vector<Channel_ref> recents() noexcept;
void add_recent(const Channel_ref &channel) noexcept;

// ---- Recent searches ----
[[nodiscard]] std::vector<std::string> searches() noexcept;
void add_search(const std::string &query) noexcept;
void clear_searches() noexcept;

// ---- Resume points, watched marks, continue watching ----
[[nodiscard]] bool resume(const std::string &id, Resume &out) noexcept;
void set_resume(const std::string &id, int position, int duration) noexcept;
[[nodiscard]] bool watched(const std::string &id) noexcept;
void set_watched(const std::string &id) noexcept;
void save_continue(const Continue &entry) noexcept;
[[nodiscard]] std::vector<Continue> continue_list(int max) noexcept;
} // namespace store
