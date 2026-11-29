/*
 * Light Kick TV for PS5 - the app itself: input, screens, the network worker.
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "i18n.hpp"
#include "imgs.hpp"
#include "keyboard.hpp"
#include "net.hpp"
#include "pad.hpp"
#include "pad_input.hpp"
#include "paths.hpp"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>

namespace lktv
{
namespace
{
App g_app;
Scene g_scene;
std::atomic<bool> g_dirty{true};

// "Could not load..." with the request's own reason, when it has one: a code
// nobody expects (0x8095f00c on the console's HTTPS, say) is worth seeing.
std::string load_failure() noexcept
{
    const std::string text = i18n::t("loadFailed");
    const std::string &why = kick::last_error();
    return why.empty() ? text : text + "  (" + why + ")";
}

std::thread g_worker;
std::mutex g_mutex;
std::condition_variable g_cv;
std::deque<std::function<void()>> g_jobs;
std::vector<std::function<void()>> g_results;
bool g_quit = false;

void worker_loop() noexcept
{
    while (true)
    {
        std::function<void()> job;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_cv.wait(lock, [] { return g_quit || !g_jobs.empty(); });
            if (g_quit)
                return;
            job = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        job();
        g_dirty = true;
    }
}

// The focus is remembered as "on which thing", then found again after a
// rebuild (lists reload, cards move: the same card stays selected).
void restore_focus() noexcept
{
    const App &app_state = g_app;
    for (int i = 0; i < static_cast<int>(g_scene.items.size()); ++i)
    {
        const Item &item = g_scene.items[static_cast<std::size_t>(i)];
        if (!item.focusable)
            continue;
        if (item.kind == app_state.focus_kind && item.a == app_state.focus_a &&
            item.b == app_state.focus_b)
        {
            g_scene.focus = i;
            return;
        }
    }
    for (int i = 0; i < static_cast<int>(g_scene.items.size()); ++i)
        if (g_scene.items[static_cast<std::size_t>(i)].focusable)
        {
            g_scene.focus = i;
            const Item &item = g_scene.items[static_cast<std::size_t>(i)];
            g_app.focus_kind = item.kind;
            g_app.focus_a = item.a;
            g_app.focus_b = item.b;
            return;
        }
    g_scene.focus = -1;
}

void remember_focus() noexcept
{
    if (g_scene.focus < 0 || g_scene.focus >= static_cast<int>(g_scene.items.size()))
        return;
    const Item &item = g_scene.items[static_cast<std::size_t>(g_scene.focus)];
    g_app.focus_kind = item.kind;
    g_app.focus_a = item.a;
    g_app.focus_b = item.b;
}

void move(int direction) noexcept
{
    const int next = ui::move_focus(g_scene, g_scene.focus, direction);
    if (next < 0 || next == g_scene.focus)
        return;
    g_scene.focus = next;
    remember_focus();
    ui::keep_in_view(g_scene);
    g_dirty = true;
}

// What OK does on the focused item: each page's items, one switch.
void activate() noexcept
{
    if (g_scene.focus < 0 || g_scene.focus >= static_cast<int>(g_scene.items.size()))
        return;
    const Item item = g_scene.items[static_cast<std::size_t>(g_scene.focus)];
    App &s = g_app;
    switch (item.kind)
    {
    case kNavLogo:
        go(Page::home);
        break;
    case kNavSearch:
        go(Page::search);
        break;
    case kNavCategories:
        go(Page::categories);
        break;
    case kNavFilter:
        s.filter_open = true;
        s.draft_languages = store::filter_languages();
        s.draft_sort = store::filter_sort();
        s.filter_langs_focus = 0;
        g_dirty = true;
        break;
    case kNavSettings:
        go(Page::settings);
        break;
    case kStreamCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.streams.size()))
            open_channel(s.streams[static_cast<std::size_t>(item.a)].slug,
                         s.streams[static_cast<std::size_t>(item.a)].name);
        break;
    case kFollowedCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.followed_live.size()))
            open_channel(s.followed_live[static_cast<std::size_t>(item.a)].slug,
                         s.followed_live[static_cast<std::size_t>(item.a)].name);
        break;
    case kContinueCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.continue_watching.size()))
        {
            const store::Continue &entry = s.continue_watching[static_cast<std::size_t>(item.a)];
            kick::Vod vod;
            vod.id = entry.id;
            vod.source = entry.source;
            vod.title = entry.title;
            vod.thumb = entry.thumb;
            vod.duration = entry.duration;
            store::Resume resume;
            if (store::resume(entry.id, resume))
                s.player_viewers = resume.t; // the player starts at the resume point
            open_player_vod(vod);
        }
        break;
    case kRecentChip:
        if (item.a >= 0 && item.a < static_cast<int>(s.recents.size()))
            open_channel(s.recents[static_cast<std::size_t>(item.a)].slug,
                         s.recents[static_cast<std::size_t>(item.a)].name);
        break;
    case kMoreStreams:
        load_streams(true);
        break;
    case kCategoryCard:
    case kSearchCategory:
    {
        const std::vector<kick::Category> &list =
            item.kind == kCategoryCard ? s.categories : s.results.categories;
        if (item.a >= 0 && item.a < static_cast<int>(list.size()))
            open_category(list[static_cast<std::size_t>(item.a)]);
        break;
    }
    case kMoreCategories:
        load_categories(true);
        break;
    case kCategoryStreamCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.category_streams.size()))
            open_channel(s.category_streams[static_cast<std::size_t>(item.a)].slug,
                         s.category_streams[static_cast<std::size_t>(item.a)].name);
        break;
    case kSearchChannel:
        if (item.a >= 0 && item.a < static_cast<int>(s.results.channels.size()))
            open_channel(s.results.channels[static_cast<std::size_t>(item.a)].slug,
                         s.results.channels[static_cast<std::size_t>(item.a)].name);
        break;
    case kSearchBox:
        s.keyboard_open = true;
        (void)starter::keyboard::open("Search", "Streamer or game", s.query.c_str(),
                                      starter::keyboard::max_length);
        g_dirty = true;
        break;
    case kHistoryChip:
        if (item.a >= 0 && item.a < static_cast<int>(s.history.size()))
        {
            s.query = s.history[static_cast<std::size_t>(item.a)];
            run_search(s.query);
        }
        break;
    case kClearHistory:
        store::clear_searches();
        s.history.clear();
        g_dirty = true;
        break;
    case kWatchLive:
        open_player_live();
        break;
    case kFollowButton:
        if (store::is_followed(s.channel.slug))
        {
            store::unfollow(s.channel.slug);
            toast(i18n::t("unfollowedToast", "name", s.channel.name));
        }
        else
        {
            store::Channel_ref ref;
            ref.slug = s.channel.slug;
            ref.name = s.channel.name;
            ref.pic = s.channel.pic;
            store::follow(ref);
            toast(i18n::t("followedToast", "name", s.channel.name));
        }
        s.follows = store::follows();
        g_dirty = true;
        break;
    case kTabVods:
        s.tab = Tab::vods;
        if (!s.vods_loaded)
            load_vods();
        g_dirty = true;
        break;
    case kTabClips:
        s.tab = Tab::clips;
        if (!s.clips_loaded)
            load_clips();
        g_dirty = true;
        break;
    case kVodCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.vods.size()))
        {
            const kick::Vod &vod = s.vods[static_cast<std::size_t>(item.a)];
            store::Continue entry;
            entry.id = vod.id;
            entry.source = vod.source;
            entry.title = vod.title;
            entry.thumb = vod.thumb;
            entry.channel = s.channel.name;
            entry.slug = s.channel.slug;
            entry.duration = vod.duration;
            store::save_continue(entry);
            open_player_vod(vod);
        }
        break;
    case kClipCard:
        if (item.a >= 0 && item.a < static_cast<int>(s.clips.size()))
        {
            kick::Vod vod;
            const kick::Clip &clip = s.clips[static_cast<std::size_t>(item.a)];
            vod.id = "clip-" + clip.id;
            vod.source = clip.source;
            vod.title = clip.title;
            vod.thumb = clip.thumb;
            vod.duration = clip.duration;
            open_player_vod(vod);
        }
        break;
    case kLanguageChip:
        if (item.a >= 0 && item.a < static_cast<int>(i18n::languages().size()))
        {
            store::set_ui_language(i18n::languages()[static_cast<std::size_t>(item.a)].code);
            i18n::set(i18n::languages()[static_cast<std::size_t>(item.a)].code);
            g_dirty = true;
        }
        break;
    case kRemoveFollow:
        if (item.a >= 0 && item.a < static_cast<int>(s.follows.size()))
        {
            store::unfollow(s.follows[static_cast<std::size_t>(item.a)].slug);
            s.follows = store::follows();
            toast(std::string("− ") + i18n::t("remove"));
            g_dirty = true;
        }
        break;
    case kFollowRow:
        if (item.a >= 0 && item.a < static_cast<int>(s.follows.size()))
            open_channel(s.follows[static_cast<std::size_t>(item.a)].slug,
                         s.follows[static_cast<std::size_t>(item.a)].name);
        break;
    case kWhatsNew:
        toast("Light Kick TV 1.0.0 for PS5");
        break;
    case kAboutRow:
        toast("Light Kick TV · PlayStation 5 · 1.0.0");
        break;
    case kFilterLanguage:
    {
        // a == 0 is "All"; otherwise a language by index in the filter list.
        std::vector<std::string> languages = s.draft_languages;
        if (item.a == 0)
            languages.clear();
        else
        {
            const auto &list = i18n::languages();
            const std::string code = list[static_cast<std::size_t>(item.a - 1)].code;
            const auto found = std::find(languages.begin(), languages.end(), code);
            if (found == languages.end())
                languages.push_back(code);
            else
                languages.erase(found);
        }
        s.draft_languages = languages;
        g_dirty = true;
        break;
    }
    case kFilterSort:
        s.draft_sort = item.a == 0 ? "featured" : "viewers";
        g_dirty = true;
        break;
    case kFilterApply:
        store::set_filter_languages(s.draft_languages);
        store::set_filter_sort(s.draft_sort);
        s.filter_open = false;
        load_streams(false);
        g_dirty = true;
        break;
    case kFilterCancel:
        s.filter_open = false;
        g_dirty = true;
        break;
    case kQuality:
        if (item.a >= 0 && item.a < static_cast<int>(s.player_qualities.size()))
        {
            s.player_quality = item.a;
            store::set_quality(s.player_qualities[static_cast<std::size_t>(item.a)]);
            s.player_quality_text = s.player_qualities[static_cast<std::size_t>(item.a)];
            s.player_menu = false;
            g_dirty = true;
        }
        break;
    default:
        break;
    }
}

void handle_keys(unsigned pressed) noexcept
{
    App &s = g_app;

    // The keyboard belongs to the search box while it is open.
    if (s.keyboard_open)
    {
        const starter::keyboard::State state = starter::keyboard::poll();
        if (state == starter::keyboard::State::accepted)
        {
            s.keyboard_open = false;
            s.query = starter::keyboard::text();
            if (!s.query.empty())
                run_search(s.query);
        }
        else if (state != starter::keyboard::State::open)
            s.keyboard_open = false;
        g_dirty = true;
        return;
    }

    if (s.page == Page::player)
    {
        if (pressed & (starter::pad::circle))
            close_player();
        else if (pressed & starter::pad::triangle)
        {
            s.player_menu = !s.player_menu;
            if (s.player_menu && s.player_qualities.empty())
                s.player_menu = false;
            g_dirty = true;
        }
        else if (s.player_menu)
        {
            if (pressed & starter::pad::up)
                move(2);
            if (pressed & starter::pad::down)
                move(3);
            if (pressed & starter::pad::cross)
                activate();
        }
        return;
    }

    // The filter is a layer over the screen: the controller belongs to it.
    if (s.filter_open)
    {
        if (pressed & starter::pad::circle)
        {
            s.filter_open = false;
            g_dirty = true;
            return;
        }
        if (pressed & starter::pad::up)
            move(2);
        if (pressed & starter::pad::down)
            move(3);
        if (pressed & starter::pad::left)
            move(0);
        if (pressed & starter::pad::right)
            move(1);
        if (pressed & starter::pad::cross)
            activate();
        return;
    }

    if (pressed & starter::pad::up)
        move(2);
    if (pressed & starter::pad::down)
        move(3);
    if (pressed & starter::pad::left)
        move(0);
    if (pressed & starter::pad::right)
        move(1);
    if (pressed & starter::pad::cross)
        activate();
    if (pressed & starter::pad::circle)
        go_back();
    if (pressed & starter::pad::triangle)
    {
        if (s.page == Page::home)
        {
            s.filter_open = true;
            s.draft_languages = store::filter_languages();
            s.draft_sort = store::filter_sort();
            g_dirty = true;
        }
        else if (s.page == Page::search && !s.query.empty())
            (void)starter::keyboard::open("Search", "Streamer or game", s.query.c_str(),
                                          starter::keyboard::max_length);
    }
}
} // namespace

App &app() noexcept { return g_app; }

void post(std::function<void()> job) noexcept
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_jobs.push_back(std::move(job));
    }
    g_cv.notify_one();
}

void deliver(std::function<void()> result) noexcept
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_results.push_back(std::move(result));
    g_dirty = true;
}

void startup() noexcept
{
    App &s = g_app;
    store::load();
    i18n::set(store::ui_language());
    s.recents = store::recents();
    s.follows = store::follows();
    s.continue_watching = store::continue_list(4);
    s.history = store::searches();
    s.draft_languages = store::filter_languages();
    s.draft_sort = store::filter_sort();
    s.started = true;

    g_worker = std::thread(worker_loop);
    load_streams(false);
    load_followed();
}

bool update() noexcept
{
    App &s = g_app;

    // Results from the worker thread, applied here (never there).
    std::vector<std::function<void()>> results;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        results.swap(g_results);
    }
    for (auto &result : results)
        result();

    // The controller: one sample a frame, then the presses since the last one.
    (void)starter::pad::poll();
    const unsigned pressed = starter::pad::input::take_presses();
    const bool keyboard_now = s.keyboard_open;
    if (pressed)
        g_dirty = true;

    build_scene(g_scene, s);
    restore_focus();

    if (pressed || keyboard_now)
    {
        handle_keys(pressed);
        // Whatever the press changed (a new screen, a layer) is laid out now,
        // so the same frame draws it.
        build_scene(g_scene, s);
        restore_focus();
        ui::keep_in_view(g_scene);
    }
    else
        ui::keep_in_view(g_scene);

    if (!s.message.empty() && ui::now_ms() > s.message_until_ms)
    {
        s.message.clear();
        g_dirty = true;
    }
    imgs::update();

    if (g_dirty)
    {
        g_dirty = false;
        return true;
    }
    // Keep drawing while something is still coming: the spinner moves.
    return s.streams_loading || s.channel_loading || s.vods_loading || s.clips_loading ||
           s.categories_loading || s.category_loading || s.searching || s.followed_loading ||
           !s.message.empty();
}

void clear_scene() noexcept
{
    g_scene.items.clear();
    g_scene.lines.clear();
    g_scene.focus = -1;
    g_scene.scroll = 0;
    g_dirty = true;
}

void draw(screen::Canvas &canvas) noexcept
{
    App &s = g_app;
    if (g_scene.items.empty())
    {
        build_scene(g_scene, s);
        restore_focus();
        ui::keep_in_view(g_scene);
    }

    canvas.clear(ui::rgb(0x0b, 0x0e, 0x0f));
    draw_scene(canvas, s, g_scene);

    // Headings and notes belong to the content, so they scroll with it.
    for (const Line &entry : g_scene.lines)
    {
        const int y = entry.y - g_scene.scroll + entry.px;
        const font::Face face = entry.heading ? font::Face::bold : font::Face::regular;
        const screen::Color colour = entry.muted ? ui::rgb(0x9a, 0xa5, 0xab)
                                                 : ui::rgb(0xee, 0xf1, 0xf2);
        int x = entry.x;
        if (entry.centred)
            x = 960 - static_cast<int>(ui::text_width(entry.text, face, entry.px) / 2);
        ui::text(canvas, x, y, entry.text, face, entry.px, colour);
    }
    if (s.page != Page::player)
    {
        draw_topbar(canvas, s, g_scene);
        draw_filter(canvas, s, g_scene);
    }
    if (!s.message.empty())
    {
        const float width = ui::text_width(s.message, font::Face::semibold, 26) + 72;
        const int x = static_cast<int>((1920 - width) / 2);
        canvas.round_rect(x, 986, static_cast<int>(width), 62, 31, ui::rgb(0x14, 0x1a, 0x1c));
        canvas.round_frame(x, 986, static_cast<int>(width), 62, 31, 2, ui::rgb(0x2a, 0x32, 0x36));
        ui::text(canvas, x + 36, 1027, s.message, font::Face::semibold, 26,
                 ui::rgb(0xee, 0xf1, 0xf2));
    }
}

void go(Page page) noexcept
{
    App &s = g_app;
    if (s.page != page)
        s.previous = s.page;
    s.page = page;
    s.focus_kind = kNone;
    s.focus_a = 0;
    s.focus_b = 0;
    g_scene.scroll = 0;
    g_scene.items.clear();
    if (page == Page::home)
        refresh_home_rows();
    if (page == Page::search)
        s.history = store::searches();
    if (page == Page::settings)
        s.follows = store::follows();
    g_dirty = true;
}

void go_back() noexcept
{
    App &s = g_app;
    switch (s.page)
    {
    case Page::channel:
    case Page::category:
    case Page::categories:
    case Page::search:
    case Page::settings:
        go(Page::home);
        break;
    case Page::player:
        close_player();
        break;
    default:
        // On the home screen Back is the console's to handle (it closes the app).
        break;
    }
}

void open_channel(const std::string &slug, const std::string &name) noexcept
{
    App &s = g_app;
    s.channel_slug = slug;
    s.channel_name = name;
    s.channel = kick::Channel{};
    s.channel_loaded = false;
    s.channel_loading = true;
    s.channel_error.clear();
    s.vods.clear();
    s.vods_loaded = false;
    s.vods_loading = false;
    s.vods_error.clear();
    s.clips.clear();
    s.clips_loaded = false;
    s.clips_loading = false;
    s.clips_error.clear();
    s.tab = Tab::vods;
    go(Page::channel);

    store::Channel_ref ref;
    ref.slug = slug;
    ref.name = name;
    store::add_recent(ref);
    s.recents = store::recents();

    post([slug] {
        kick::Channel channel;
        const bool ok = kick::channel(slug, channel);
        deliver([slug, ok, channel] {
            App &state = g_app;
            if (state.channel_slug != slug)
                return; // another channel was opened meanwhile
            state.channel_loading = false;
            state.channel_loaded = ok;
            if (!ok)
            {
                state.channel_error = load_failure();
                return;
            }
            state.channel = channel;
            state.channel_name = channel.name;
            store::Channel_ref recent;
            recent.slug = channel.slug;
            recent.name = channel.name;
            recent.pic = channel.pic;
            store::add_recent(recent);
            state.recents = store::recents();
        });
    });
    load_vods();
}

void open_category(const kick::Category &category) noexcept
{
    App &s = g_app;
    s.category = category;
    s.category_streams.clear();
    s.category_loading = true;
    s.category_error.clear();
    go(Page::category);
    const std::string id = category.id;
    const std::vector<std::string> languages = store::filter_languages();
    const std::string sort = store::filter_sort();
    post([id, languages, sort] {
        std::vector<kick::Stream> streams;
        std::string next;
        const bool ok = kick::livestreams(sort, languages, id, std::string(), streams, next);
        deliver([ok, streams] {
            App &state = g_app;
            state.category_loading = false;
            state.category_streams = streams;
            if (!ok)
                state.category_error = load_failure();
        });
    });
}

void load_streams(bool more) noexcept
{
    App &s = g_app;
    if (s.streams_loading)
        return;
    s.streams_loading = true;
    s.streams_error.clear();
    const std::string after = more ? s.streams_next : std::string();
    const std::vector<std::string> languages = store::filter_languages();
    const std::string sort = store::filter_sort();
    post([after, languages, sort] {
        std::vector<kick::Stream> streams;
        std::string next;
        const bool ok = kick::livestreams(sort, languages, std::string(), after, streams, next);
        deliver([ok, streams, next, after] {
            App &state = g_app;
            state.streams_loading = false;
            state.streams_loaded = true;
            if (!ok)
            {
                state.streams_error = load_failure();
                return;
            }
            if (after.empty())
                state.streams = streams;
            else
                state.streams.insert(state.streams.end(), streams.begin(), streams.end());
            state.streams_next = next;
        });
    });
}

void load_followed() noexcept
{
    App &s = g_app;
    const std::vector<store::Channel_ref> followed = store::follows();
    if (followed.empty())
    {
        s.followed_live.clear();
        return;
    }
    s.followed_loading = true;
    post([followed] {
        std::vector<kick::Stream> live;
        int checked = 0;
        for (const store::Channel_ref &follow : followed)
        {
            if (++checked > 12)
                break;
            kick::Channel channel;
            if (!kick::channel(follow.slug, channel) || !channel.live)
                continue;
            kick::Stream stream;
            stream.slug = channel.slug;
            stream.name = channel.name;
            stream.pic = channel.pic;
            stream.title = channel.title;
            stream.category = channel.category;
            stream.thumb = channel.thumb;
            stream.viewers = channel.viewers;
            live.push_back(std::move(stream));
        }
        deliver([live] {
            g_app.followed_live = live;
            g_app.followed_loading = false;
        });
    });
}

void refresh_home_rows() noexcept
{
    App &s = g_app;
    s.recents = store::recents();
    s.continue_watching = store::continue_list(4);
    s.follows = store::follows();
}

void run_search(const std::string &text) noexcept
{
    App &s = g_app;
    if (text.empty())
        return;
    s.query = text;
    s.searching = true;
    s.searched = true;
    s.search_error.clear();
    store::add_search(text);
    s.history = store::searches();
    post([text] {
        kick::Search found;
        const bool ok = kick::search(text, found);
        deliver([ok, found, text] {
            App &state = g_app;
            if (state.query != text)
                return;
            state.searching = false;
            if (!ok)
            {
                state.search_error = load_failure();
                return;
            }
            state.results = found;
        });
    });
}

void load_vods() noexcept
{
    App &s = g_app;
    if (s.vods_loading || s.channel_slug.empty())
        return;
    s.vods_loading = true;
    s.vods_error.clear();
    const std::string slug = s.channel_slug;
    post([slug] {
        std::vector<kick::Vod> vods;
        const bool ok = kick::videos(slug, vods);
        deliver([slug, ok, vods] {
            App &state = g_app;
            if (state.channel_slug != slug)
                return;
            state.vods_loading = false;
            state.vods_loaded = true;
            state.vods = vods;
            if (!ok)
                state.vods_error = load_failure();
        });
    });
}

void load_clips() noexcept
{
    App &s = g_app;
    if (s.clips_loading || s.channel_slug.empty())
        return;
    s.clips_loading = true;
    s.clips_error.clear();
    const std::string slug = s.channel_slug;
    post([slug] {
        std::vector<kick::Clip> clips;
        const bool ok = kick::clips(slug, clips);
        deliver([slug, ok, clips] {
            App &state = g_app;
            if (state.channel_slug != slug)
                return;
            state.clips_loading = false;
            state.clips_loaded = true;
            state.clips = clips;
            if (!ok)
                state.clips_error = load_failure();
        });
    });
}

void load_categories(bool more) noexcept
{
    App &s = g_app;
    if (s.categories_loading)
        return;
    s.categories_loading = true;
    s.categories_error.clear();
    const int page = more ? s.categories_page + 1 : 1;
    post([page] {
        std::vector<kick::Category> categories;
        bool has_next = false;
        const bool ok = kick::categories(page, categories, has_next);
        deliver([ok, page, categories, has_next] {
            App &state = g_app;
            state.categories_loading = false;
            state.categories_loaded = true;
            if (!ok)
            {
                state.categories_error = load_failure();
                return;
            }
            if (page == 1)
                state.categories = categories;
            else
                state.categories.insert(state.categories.end(), categories.begin(), categories.end());
            state.categories_page = page;
            state.categories_next = has_next;
        });
    });
}

void toast(const std::string &text) noexcept
{
    g_app.message = text;
    g_app.message_until_ms = ui::now_ms() + 3200;
    g_dirty = true;
}

// Screens.
void build_scene(Scene &scene, App &s) noexcept
{
    scene.items.clear();
    scene.content_h = 0;
    switch (s.page)
    {
    case Page::home: pages::home_build(scene, s); break;
    case Page::search: pages::search_build(scene, s); break;
    case Page::categories: pages::categories_build(scene, s); break;
    case Page::category: pages::category_build(scene, s); break;
    case Page::channel: pages::channel_build(scene, s); break;
    case Page::settings: pages::settings_build(scene, s); break;
    case Page::player: player_build(scene, s); break;
    }
    if (s.page != Page::player)
    {
        build_topbar(scene, s);
        if (s.filter_open)
            build_filter(scene, s);
    }
}

void draw_scene(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    switch (s.page)
    {
    case Page::home: pages::home_draw(canvas, s, scene); break;
    case Page::search: pages::search_draw(canvas, s, scene); break;
    case Page::categories: pages::categories_draw(canvas, s, scene); break;
    case Page::category: pages::category_draw(canvas, s, scene); break;
    case Page::channel: pages::channel_draw(canvas, s, scene); break;
    case Page::settings: pages::settings_draw(canvas, s, scene); break;
    case Page::player: player_draw(canvas, s, scene); break;
    }
}

} // namespace lktv
