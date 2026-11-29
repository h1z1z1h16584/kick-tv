/*
 * Light Kick TV for PS5 - the app's state and the shape every screen shares.
 *
 * A screen is built as a list of items (rectangles plus what they are), first
 * in update() and then drawn; the same list is what the direction buttons move
 * through, so layout and navigation can never disagree. Network work happens on
 * one worker thread; results are applied here, on the drawing thread.
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "kick.hpp"
#include "screen.hpp"
#include "store.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lktv
{
// The kit's drawing surface and fonts, under the names the app's code uses.
namespace screen = starter::screen;
namespace font = starter::font;

enum class Page
{
    home,
    search,
    categories,
    category,
    channel,
    settings,
    player,
};

enum class Tab
{
    vods,
    clips,
};

// What an item is. The page files build and draw their own kinds.
enum Kind : int
{
    kNone = 0,
    // the top bar (shared by every screen except the player)
    kNavLogo,
    kNavSearch,
    kNavCategories,
    kNavFilter,
    kNavSettings,
    // home
    kFollowedCard,
    kContinueCard,
    kRecentChip,
    kStreamCard,
    kMoreStreams,
    // search
    kSearchBox,
    kHistoryChip,
    kClearHistory,
    kSearchCategory,
    kSearchChannel,
    // categories
    kCategoryCard,
    kMoreCategories,
    kCategoryStreamCard,
    // channel
    kWatchLive,
    kFollowButton,
    kTabVods,
    kTabClips,
    kVodCard,
    kClipCard,
    // settings
    kLanguageChip,
    kFollowRow,
    kRemoveFollow,
    kAboutRow,
    kWhatsNew,
    // the stream filter (a layer over the screen)
    kFilterLanguage,
    kFilterSort,
    kFilterApply,
    kFilterCancel,
    // the player
    kQuality,
};

struct Item
{
    int x = 0, y = 0, w = 0, h = 0; // content coordinates
    int kind = kNone;
    int a = 0; // first payload: an index into the page's list
    int b = 0; // second payload
    bool focusable = false;
    bool fixed = false; // drawn without scrolling (the top bar)
};

// A heading or a note: drawn as it is, never focused.
struct Line
{
    int x = 0, y = 0; // content coordinates
    int px = 26;
    bool muted = false;
    bool centred = false;
    bool heading = false;
    std::string text;
};

struct Scene
{
    std::vector<Item> items;
    std::vector<Line> lines;
    int focus = -1;   // index into items
    int scroll = 0;   // pixels scrolled, always kept in range
    int content_h = 0;
};

struct App
{
    Page page = Page::home;
    Page previous = Page::home;
    bool started = false;

    // Focus is remembered as "what it was on", not where it was, so a list
    // that reloads keeps the same card selected.
    int focus_kind = kNone;
    int focus_a = 0;
    int focus_b = 0;

    // ---- home ----
    std::vector<kick::Stream> streams;
    std::string streams_next;
    bool streams_loading = false;
    bool streams_loaded = false;
    std::string streams_error; // empty when fine
    std::vector<kick::Stream> followed_live;
    bool followed_loading = false;
    std::vector<store::Continue> continue_watching;
    std::vector<store::Channel_ref> recents;

    // ---- the stream filter ----
    bool filter_open = false;
    std::vector<std::string> draft_languages;
    std::string draft_sort;
    int filter_langs_focus = 0; // 0 = All, then one per language

    // ---- search ----
    std::string query;
    bool keyboard_open = false;
    bool searching = false;
    bool searched = false;
    std::string search_error;
    kick::Search results;
    std::vector<std::string> history;

    // ---- categories ----
    std::vector<kick::Category> categories;
    int categories_page = 1;
    bool categories_next = false;
    bool categories_loading = false;
    bool categories_loaded = false;
    std::string categories_error;

    // ---- one category ----
    kick::Category category;
    std::vector<kick::Stream> category_streams;
    bool category_loading = false;
    std::string category_error;

    // ---- one channel ----
    kick::Channel channel;
    std::string channel_slug;
    std::string channel_name; // what the page shows while it loads
    bool channel_loading = false;
    bool channel_loaded = false;
    std::string channel_error;
    std::vector<kick::Vod> vods;
    bool vods_loading = false;
    bool vods_loaded = false;
    std::string vods_error;
    std::vector<kick::Clip> clips;
    bool clips_loading = false;
    bool clips_loaded = false;
    std::string clips_error;
    Tab tab = Tab::vods;

    // ---- settings ----
    std::vector<store::Channel_ref> follows;

    // ---- a short message at the bottom ----
    std::string message;
    std::uint64_t message_until_ms = 0;

    // ---- the player ----
    std::string player_url;
    std::string player_thumb;
    std::string player_title;
    std::string player_channel;
    std::string player_quality_text;
    std::string player_note;
    std::vector<std::string> player_qualities;
    int player_quality = 0;
    bool player_menu = false;
    bool player_live = false;
    long long player_viewers = 0;

    std::uint64_t last_second_ms = 0;
};

App &app() noexcept;

// The app's worker thread: one job at a time, results applied on the drawing thread.
void post(std::function<void()> job) noexcept;
void deliver(std::function<void()> result) noexcept;

// Called about 60 times a second: keyboard and network results first, then the
// scene is rebuilt. Returns true when something changed and the screen must be
// drawn again.
bool update() noexcept;
void draw(screen::Canvas &canvas) noexcept;

// Startup, once: texts, saved state, the channel list's first page.
void startup() noexcept;

// Navigation between screens.
void go(Page page) noexcept;
void go_back() noexcept;
void open_channel(const std::string &slug, const std::string &name) noexcept;
void open_category(const kick::Category &category) noexcept;

// Home screen data.
void load_streams(bool more) noexcept;
void load_followed() noexcept;
void refresh_home_rows() noexcept;

// Search.
void run_search(const std::string &text) noexcept;

// Channel page data.
void load_vods() noexcept;
void load_clips() noexcept;

// Categories.
void load_categories(bool more) noexcept;

// Player.
void open_player_live() noexcept;
void open_player_vod(const kick::Vod &vod) noexcept;
void close_player() noexcept;

// A message at the bottom of the screen.
void toast(const std::string &text) noexcept;

// Drops the built items so the next frame lays the screen out again (a page
// change made from inside a worker result).
void clear_scene() noexcept;

// The shared top bar and the filter layer, built and drawn from ui.cpp.
void build_topbar(Scene &scene, App &app) noexcept;
void draw_topbar(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void build_filter(Scene &scene, App &app) noexcept;
void draw_filter(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;

// Per screen: build its items, draw them, and act on OK.
void build_scene(Scene &scene, App &app) noexcept;
void draw_scene(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;

namespace pages
{
void home_build(Scene &scene, App &app) noexcept;
void home_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void search_build(Scene &scene, App &app) noexcept;
void search_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void categories_build(Scene &scene, App &app) noexcept;
void categories_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void category_build(Scene &scene, App &app) noexcept;
void category_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void channel_build(Scene &scene, App &app) noexcept;
void channel_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
void settings_build(Scene &scene, App &app) noexcept;
void settings_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
} // namespace pages

// The player screen (player.cpp).
void player_build(Scene &scene, App &app) noexcept;
void player_draw(screen::Canvas &canvas, const App &app, const Scene &scene) noexcept;
bool player_open_stream() noexcept; // starts resolving the stream, true when there is one

// Shared drawing helpers (ui.cpp).
namespace ui
{
void line(Scene &scene, int x, int y, const std::string &text, int px = 26, bool muted = false,
          bool heading = false) noexcept;
void centred_note(Scene &scene, int y, const std::string &text, int px = 28) noexcept;
screen::Color rgb(std::uint32_t r, std::uint32_t g, std::uint32_t b) noexcept;
void text(screen::Canvas &canvas, int x, int baseline, const std::string &text, font::Face face,
          int px, screen::Color colour, float tracking = 0) noexcept;
float text_width(const std::string &text, font::Face face, int px, float tracking = 0) noexcept;
std::string ellipsize(const std::string &text, font::Face face, int px, float max_width) noexcept;
std::string wrap_fit(const std::string &text, font::Face face, int px, float max_width,
                     int max_lines) noexcept;
void pill(screen::Canvas &canvas, int x, int y, int w, int h, const std::string &label,
          screen::Color background, screen::Color label_colour, bool focused, int px = 26) noexcept;
void card_frame(screen::Canvas &canvas, const Item &item, bool focused, int radius = 16) noexcept;
void thumbnail(screen::Canvas &canvas, int x, int y, int w, int h, const std::string &url,
               const std::string &label, screen::Color tint) noexcept;
void avatar(screen::Canvas &canvas, int x, int y, int size, const std::string &url,
            const std::string &name) noexcept;
void progress_bar(screen::Canvas &canvas, int x, int y, int w, float fraction) noexcept;
void badge(screen::Canvas &canvas, int x, int y, const std::string &label, screen::Color background,
           screen::Color label_colour) noexcept;
void spinner(screen::Canvas &canvas, int cx, int cy, int radius, float phase) noexcept;
void heading(screen::Canvas &canvas, int x, int y, const std::string &text) noexcept;
int move_focus(const Scene &scene, int from, int direction) noexcept; // -1 when nothing there
void keep_in_view(Scene &scene) noexcept;
std::uint64_t now_ms() noexcept;
} // namespace ui

// Item kinds each page owns, so draw_scene knows what to call.
constexpr int item_topbar = 100; // kinds below this are the page's own
} // namespace lktv
