/*
 * Light Kick TV for PS5 - Kick's public endpoints, the same ones the TV app
 * uses (app/js/api.js): live streams with a language filter, channels, past
 * broadcasts, clips, categories and search. No account is needed.
 *
 * Every call blocks on the network: run it on the app's worker thread.
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>
#include <vector>

namespace kick
{
struct Stream
{
    std::string slug;
    std::string name;
    std::string pic;
    std::string title;
    std::string category;
    std::string thumb;
    std::string started;
    long long viewers = 0;
};

struct Vod
{
    std::string id;
    std::string title;
    std::string source;
    std::string thumb;
    std::string fallback; // Kick's own picture, under the per-broadcast one
    std::string created;
    std::string category;
    int duration = 0; // seconds
    long long views = 0;
    bool ongoing = false;
};

struct Clip
{
    std::string id;
    std::string title;
    std::string source;
    std::string thumb;
    std::string created;
    std::string category;
    int duration = 0;
    long long views = 0;
};

struct Category
{
    std::string id;
    std::string slug;
    std::string name;
    std::string banner;
    long long viewers = 0;
};

struct Channel
{
    std::string id;
    std::string slug;
    std::string name;
    std::string pic;
    std::string playback;  // HLS master playlist while live
    std::string title;
    std::string category;
    std::string thumb;
    std::string chatroom;
    long long followers = 0;
    long long viewers = 0;
    bool live = false;
};

// Home screen: `sort` is "featured" or "viewers"; `languages` empty means all;
// `category` empty means every category; `after` is the previous answer's `next`.
bool livestreams(const std::string &sort, const std::vector<std::string> &languages,
                 const std::string &category, const std::string &after, std::vector<Stream> &out,
                 std::string &next) noexcept;

bool channel(const std::string &slug, Channel &out) noexcept;
bool videos(const std::string &slug, std::vector<Vod> &out) noexcept;
bool clips(const std::string &slug, std::vector<Clip> &out) noexcept;
bool categories(int page, std::vector<Category> &out, bool &has_next) noexcept;

struct Search
{
    std::vector<Channel> channels;
    std::vector<Category> categories;
};
bool search(const std::string &query, Search &out) noexcept;

// Why the last request failed, for the screens' error notes; empty after one
// that worked.
[[nodiscard]] const std::string &last_error() noexcept;

// Percent-encodes a query value.
[[nodiscard]] std::string encode(const std::string &text) noexcept;

// "12K" / "1.2M", as the interface shows counts.
[[nodiscard]] std::string compact(long long value) noexcept;
} // namespace kick
