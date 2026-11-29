/*
 * Light Kick TV for PS5 - the player screen.
 *
 * What works in this build: opening a live stream or a past broadcast, asking
 * Kick for the playback link, reading the HLS master playlist and offering its
 * qualities. Decoding the stream is the next milestone (FFmpeg for the HLS
 * container, the console's own H.264 decoder through sceVideodec2); until it is
 * wired in, the screen draws the stream's own picture with the real on-screen
 * display over it, instead of pretending to play.
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "cards.hpp"
#include "i18n.hpp"
#include "imgs.hpp"
#include "net.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace lktv
{
namespace
{
// Reads the qualities out of an HLS master playlist (#EXT-X-STREAM-INF lines):
// "1080p", "720p", ... highest first, without duplicates.
std::vector<std::string> parse_qualities(const std::string &playlist) noexcept
{
    std::vector<std::string> out;
    std::size_t at = 0;
    while (at < playlist.size())
    {
        std::size_t end = playlist.find('\n', at);
        if (end == std::string::npos)
            end = playlist.size();
        const std::string line = playlist.substr(at, end - at);
        at = end + 1;
        if (line.rfind("#EXT-X-STREAM-INF:", 0) != 0)
            continue;
        const std::size_t resolution = line.find("RESOLUTION=");
        if (resolution == std::string::npos)
            continue;
        const std::size_t x = line.find('x', resolution);
        if (x == std::string::npos)
            continue;
        std::size_t stop = x + 1;
        while (stop < line.size() && line[stop] >= '0' && line[stop] <= '9')
            ++stop;
        const int height = std::atoi(line.substr(x + 1, stop - x - 1).c_str());
        if (height <= 0)
            continue;
        char label[16];
        std::snprintf(label, sizeof label, "%dp", height);
        if (std::find(out.begin(), out.end(), label) == out.end())
            out.push_back(label);
    }
    std::sort(out.begin(), out.end(), [](const std::string &a, const std::string &b) {
        return std::atoi(a.c_str()) > std::atoi(b.c_str());
    });
    return out;
}

void resolve(const std::string &url) noexcept
{
    App &s = app();
    s.player_quality_text = i18n::t("loadingStream");
    s.player_qualities.clear();
    post([url] {
        std::vector<std::string> qualities;
        const net::Reply reply = net::get(url, 12000, 512 * 1024);
        if (reply.ok && reply.body.rfind("#EXTM3U", 0) == 0)
            qualities = parse_qualities(reply.body);
        deliver([qualities] {
            App &state = app();
            state.player_qualities = qualities;
            if (qualities.empty())
            {
                state.player_quality_text = i18n::t("playError");
                state.player_note = i18n::t("networkError");
                return;
            }
            const std::string preferred = store::quality();
            state.player_quality = 0;
            for (std::size_t i = 0; i < qualities.size(); ++i)
                if (qualities[i] == preferred)
                    state.player_quality = static_cast<int>(i);
            state.player_quality_text = qualities[static_cast<std::size_t>(state.player_quality)];
            state.player_note.clear();
        });
    });
}
} // namespace

void open_player_live() noexcept
{
    App &s = app();
    const std::string slug = s.channel.slug;
    if (slug.empty())
        return;
    toast(i18n::t("loadingStream"));
    post([slug] {
        // A fresh answer: the playback link changes and the old one may be dead.
        kick::Channel channel;
        const bool ok = kick::channel(slug, channel);
        deliver([ok, channel] {
            App &state = app();
            if (!ok)
            {
                toast(i18n::t("loadFailed"));
                return;
            }
            if (!channel.live || channel.playback.empty())
            {
                toast(i18n::t("offline"));
                return;
            }
            state.previous = state.page;
            state.player_live = true;
            state.player_channel = channel.name;
            state.player_title = channel.title;
            state.player_viewers = channel.viewers;
            state.player_thumb = channel.thumb;
            state.player_url = channel.playback;
            state.player_menu = false;
            state.player_note.clear();
            state.page = Page::player;
            state.focus_kind = kNone;
            clear_scene();
            resolve(channel.playback);
        });
    });
}

void open_player_vod(const kick::Vod &vod) noexcept
{
    App &s = app();
    s.previous = s.page;
    s.player_live = false;
    s.player_channel = s.channel.name.empty() ? std::string("Light Kick TV") : s.channel.name;
    s.player_title = vod.title;
    s.player_viewers = 0;
    s.player_thumb = vod.thumb.empty() ? vod.fallback : vod.thumb;
    s.player_url = vod.source;
    s.player_menu = false;
    s.player_note.clear();
    s.page = Page::player;
    s.focus_kind = kNone;
    if (!vod.source.empty())
        resolve(vod.source);
}

void close_player() noexcept
{
    App &s = app();
    s.page = s.channel_slug.empty() ? Page::home : Page::channel;
    if (s.page == Page::home)
        refresh_home_rows();
    s.focus_kind = kNone;
    s.player_menu = false;
    s.player_qualities.clear();
    s.player_url.clear();
    s.player_thumb.clear();
    s.player_note.clear();
    clear_scene();
}

void player_build(Scene &scene, App &s) noexcept
{
    if (!s.player_menu)
        return;
    // The quality menu, over the picture.
    int y = 300;
    for (std::size_t i = 0; i < s.player_qualities.size(); ++i)
    {
        scene.items.push_back(Item{1400, y, 420, 62, kQuality, static_cast<int>(i), 0, true, false});
        y += 62 + 10;
    }
    if (scene.items.empty())
        s.player_menu = false;
}

void player_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    canvas.clear(ui::rgb(0, 0, 0));

    // The picture area: the stream's own picture, dimmed, while decoding is
    // still to come. Filling the frame keeps the on-screen display honest
    // about where the video will be.
    if (const starter::image::Image *image = imgs::get(s.player_thumb))
        canvas.image(0, 0, 1920, 1080, *image);
    canvas.rect(0, 0, 1920, 1080, ui::rgb(0, 0, 0), 150);

    // A spinner while the playlists are being read.
    if (s.player_qualities.empty() && s.player_note.empty())
    {
        ui::spinner(canvas, 960, 470, 44, static_cast<float>(ui::now_ms() % 1500) / 1500.f);
        const std::string label = i18n::t("loadingStream");
        ui::text(canvas, 960 - static_cast<int>(ui::text_width(label, font::Face::medium, 30) / 2), 580,
                 label, font::Face::medium, 30, ui::rgb(0xee, 0xf1, 0xf2));
    }
    else if (!s.player_qualities.empty())
    {
        // The link and its qualities are real; the picture is not decoded yet.
        // Saying so beats a black screen that looks like a bug.
        const std::string first = "Stream ready  ·  " + s.player_quality_text;
        const std::string second = "Video decoding is not part of this build yet";
        const std::string third = "(FFmpeg for HLS + the console's sceVideodec2) — the next step";
        ui::text(canvas, 960 - static_cast<int>(ui::text_width(first, font::Face::semibold, 34) / 2), 470,
                 first, font::Face::semibold, 34, ui::rgb(0xee, 0xf1, 0xf2));
        ui::text(canvas, 960 - static_cast<int>(ui::text_width(second, font::Face::regular, 28) / 2), 522,
                 second, font::Face::regular, 28, ui::rgb(0x9a, 0xa5, 0xab));
        ui::text(canvas, 960 - static_cast<int>(ui::text_width(third, font::Face::regular, 24) / 2), 562,
                 third, font::Face::regular, 24, ui::rgb(0x73, 0x65, 0x5c));
    }

    // The top of the on-screen display: channel and title.
    ui::text(canvas, 80, 96, s.player_channel, font::Face::bold, 40, ui::rgb(0xee, 0xf1, 0xf2));
    if (!s.player_title.empty())
        ui::text(canvas, 80, 138, ui::ellipsize(s.player_title, font::Face::regular, 28, 1600),
                 font::Face::regular, 28, ui::rgb(0xd5, 0xdb, 0xde));

    // The bottom row: LIVE, viewers, quality, and what the build does.
    int x = 80;
    if (s.player_live)
    {
        ui::badge(canvas, x, 940, i18n::t("live"), ui::rgb(0xe8, 0x13, 0x2e), ui::rgb(0xff, 0xff, 0xff));
        x += 110;
        if (s.player_viewers > 0)
        {
            const std::string viewers = "● " + i18n::t("viewers", "n", kick::compact(s.player_viewers));
            ui::text(canvas, x, 968, viewers, font::Face::regular, 28, ui::rgb(0xee, 0xf1, 0xf2));
            x += static_cast<int>(ui::text_width(viewers, font::Face::regular, 28)) + 30;
        }
    }
    if (!s.player_quality_text.empty())
    {
        ui::text(canvas, x, 968, s.player_quality_text, font::Face::bold, 28, ui::rgb(0x53, 0xfc, 0x18));
        x += static_cast<int>(ui::text_width(s.player_quality_text, font::Face::bold, 28)) + 30;
    }
    const std::string hint = "Triangle quality  ·  Circle back";
    ui::text(canvas, 1920 - 80 - static_cast<int>(ui::text_width(hint, font::Face::regular, 24)), 968,
             hint, font::Face::regular, 24, ui::rgb(0xe3, 0xe8, 0xea));

    if (!s.player_note.empty())
    {
        const int width = static_cast<int>(ui::text_width(s.player_note, font::Face::medium, 30)) + 80;
        canvas.round_rect(960 - width / 2, 840, width, 70, 35, ui::rgb(0x10, 0x14, 0x15), 230);
        ui::text(canvas, 960 - (width - 80) / 2, 886, s.player_note, font::Face::medium, 30,
                 ui::rgb(0x9a, 0xa5, 0xab));
    }

    // The quality menu.
    if (s.player_menu && !s.player_qualities.empty())
    {
        const int menu_h = static_cast<int>(s.player_qualities.size()) * 72 + 70;
        canvas.round_rect(1390, 290, 440, menu_h, 20, ui::rgb(0x10, 0x14, 0x15), 245);
        canvas.round_frame(1390, 290, 440, menu_h, 20, 2, ui::rgb(0x2a, 0x32, 0x36));
        ui::text(canvas, 1410, 340, i18n::t("quality"), font::Face::medium, 26, ui::rgb(0x9a, 0xa5, 0xab));
        for (const Item &item : scene.items)
        {
            if (item.kind != kQuality)
                continue;
            const bool focused = scene.focus >= 0 &&
                                 scene.focus < static_cast<int>(scene.items.size()) &&
                                 &scene.items[static_cast<std::size_t>(scene.focus)] == &item;
            const bool chosen = item.a == s.player_quality;
            canvas.round_rect(item.x, item.y, item.w, item.h, 12,
                              focused ? ui::rgb(0x1f, 0x2a, 0x1c) : ui::rgb(0x10, 0x14, 0x15));
            if (focused)
                canvas.round_frame(item.x, item.y, item.w, item.h, 12, 3, ui::rgb(0x53, 0xfc, 0x18));
            ui::text(canvas, item.x + 20, item.y + 40,
                     s.player_qualities[static_cast<std::size_t>(item.a)], font::Face::medium, 28,
                     chosen ? ui::rgb(0x53, 0xfc, 0x18) : ui::rgb(0xee, 0xf1, 0xf2));
        }
    }
}

} // namespace lktv
