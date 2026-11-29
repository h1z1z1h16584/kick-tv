/*
 * Light Kick TV for PS5 - the app's screens as pictures on a PC, with the same
 * drawing code the console runs (no controller, no network: the sample data
 * below stands in for Kick's answers).
 *
 *   ps5/tools/preview.sh    writes them into ps5/build/preview
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"
#include "cards.hpp"
#include "font.hpp"
#include "i18n.hpp"
#include "pad.hpp"
#include "paths.hpp"
#include "screen.hpp"
#include "store.hpp"

#include <cstdio>
#include <cstring>

// No controller on a PC: the preview never calls update(), these only link.
namespace starter::pad
{
bool init() noexcept { return true; }
unsigned poll() noexcept { return 0; }
Touch touch() noexcept { return Touch{false, 0, 0}; }
} // namespace starter::pad

namespace
{
bool g_failed = false;

void shot(const char *dir, const char *name) noexcept
{
    char path[512];
    std::snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    lktv::clear_scene();
    if (starter::screen::preview(lktv::draw, path))
        std::printf("wrote %s\n", path);
    else
    {
        std::fprintf(stderr, "preview: can't write %s\n", path);
        g_failed = true;
    }
}

kick::Stream stream_of(const char *slug, const char *title, const char *category,
                             long long viewers) noexcept
{
    kick::Stream stream;
    stream.slug = slug;
    stream.name = slug;
    stream.title = title;
    stream.category = category;
    stream.viewers = viewers;
    return stream;
}

// The data Kick would answer with, so the screens can be looked at offline.
void fill_sample_data() noexcept
{
    lktv::App &s = lktv::app();
    s.started = true;
    s.streams = {
        stream_of("ludwig", "Ranked grind with the boys, day 3", "Just Chatting", 24311),
        stream_of("kaicenat", "IRL walk around the city", "IRL", 88120),
        stream_of("xqc", "variety night: horror games only", "Horror", 65110),
        stream_of("hasanabi", "Reacting to the week in news", "Just Chatting", 31220),
        stream_of("pokimane", "cozy farming stream", "Stardew Valley", 9870),
        stream_of("tarik", "VALORANT ranked to radiant", "VALORANT", 41230),
        stream_of("jynxzi", "1v1s vs chat", "Rainbow Six Siege", 55410),
        stream_of("sardoche", "LEAGUE OF LEGENDS jusqu'au bout", "League of Legends", 17330),
    };
    s.streams_loaded = true;
    s.streams_next = "cursor-2";

    s.followed_live = {
        stream_of("tarik", "VALORANT ranked to radiant", "VALORANT", 41230),
        stream_of("jynxzi", "1v1s vs chat", "Rainbow Six Siege", 55410),
        stream_of("sardoche", "LEAGUE OF LEGENDS jusqu'au bout", "League of Legends", 17330),
        stream_of("kamet0", "DUO Q avec le crew", "League of Legends", 8120),
    };

    store::Continue first;
    first.id = "vod-1";
    first.source = "https://stream.kick.com/ivs/v1/1/abc1/2026/11/24/18/3/def1/media/hls/master.m3u8";
    first.title = "Full stream: 8 hours of ranked, with a 3 hour clutch ending";
    first.channel = "ludwig";
    first.slug = "ludwig";
    first.duration = 28800;
    store::Continue second;
    second.id = "vod-2";
    second.source = "https://stream.kick.com/ivs/v1/1/abc2/2026/11/23/20/11/def2/media/hls/master.m3u8";
    second.title = "Reacting to the tournament finals";
    second.channel = "hasanabi";
    second.slug = "hasanabi";
    second.duration = 9600;
    s.continue_watching = {first, second};

    s.recents = {
        store::Channel_ref{"xqc", "xQc", ""},
        store::Channel_ref{"tarik", "tarik", ""},
        store::Channel_ref{"hasanabi", "HasanAbi", ""},
        store::Channel_ref{"pokimane", "pokimane", ""},
        store::Channel_ref{"kaicenat", "Kai Cenat", ""},
    };

    s.categories = {
        kick::Category{"1", "just-chatting", "Just Chatting", "", 512000},
        kick::Category{"2", "league-of-legends", "League of Legends", "", 341000},
        kick::Category{"3", "valorant", "VALORANT", "", 289000},
        kick::Category{"4", "gta-v", "Grand Theft Auto V", "", 231000},
        kick::Category{"5", "counter-strike", "Counter-Strike 2", "", 198000},
        kick::Category{"6", "fortnite", "Fortnite", "", 176000},
        kick::Category{"7", "minecraft", "Minecraft", "", 154000},
        kick::Category{"8", "rainbow-six-siege", "Rainbow Six Siege", "", 132000},
        kick::Category{"9", "dota-2", "Dota 2", "", 118000},
        kick::Category{"10", "irl", "IRL", "", 98000},
        kick::Category{"11", "music", "Music", "", 76000},
        kick::Category{"12", "sports", "Sports", "", 64000},
    };
    s.categories_loaded = true;
    s.categories_next = true;

    s.query = "league";
    s.searched = true;
    s.results.categories = {
        kick::Category{"2", "league-of-legends", "League of Legends", "", 341000},
        kick::Category{"12", "teamfight-tactics", "Teamfight Tactics", "", 42000},
    };
    kick::Channel one;
    one.slug = "sardoche";
    one.name = "Sardoche";
    one.followers = 1200000;
    one.live = true;
    kick::Channel two;
    two.slug = "otplol_";
    two.name = "OTP LoL";
    two.followers = 84000;
    s.results.channels = {one, two};

    s.channel_slug = "tarik";
    s.channel.name = "tarik";
    s.channel.slug = "tarik";
    s.channel.followers = 2100000;
    s.channel.live = true;
    s.channel.viewers = 41230;
    s.channel.title = "VALORANT ranked to radiant — road to 1st";
    s.channel.category = "VALORANT";
    s.channel_loaded = true;

    for (int i = 0; i < 8; ++i)
    {
        kick::Vod vod;
        vod.id = "vod-" + std::to_string(i);
        vod.title = i == 0 ? "FULL STREAM: ranked to radiant, the final push"
                           : "Ranked grind, day " + std::to_string(i + 1);
        vod.duration = 7200 + i * 900;
        vod.views = 12000 * (i + 1);
        vod.created = "2026-11-2" + std::to_string(4 - (i % 4)) + " 18:03:11";
        vod.category = "VALORANT";
        s.vods.push_back(vod);
    }
    s.vods_loaded = true;

    s.follows = {
        store::Channel_ref{"tarik", "tarik", ""},
        store::Channel_ref{"jynxzi", "jynxzi", ""},
        store::Channel_ref{"sardoche", "Sardoche", ""},
    };

    s.history = {"league of legends", "valorant", "xqc", "just chatting"};

    s.category = kick::Category{"3", "valorant", "VALORANT", "", 289000};
    s.category_streams = s.streams;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: preview <fonts dir/> <output dir>\n");
        return 2;
    }
    if (!starter::font::load(argv[1]))
    {
        std::fprintf(stderr, "preview: the fonts are missing in %s\n", argv[1]);
        return 1;
    }
    i18n::set("en");
    store::load();
    fill_sample_data();

    lktv::App &s = lktv::app();
    using lktv::Page;
    using lktv::Tab;

    s.page = Page::home;
    shot(argv[2], "1_home");

    s.page = Page::channel;
    shot(argv[2], "2_channel");

    s.page = Page::search;
    shot(argv[2], "3_search");

    s.page = Page::categories;
    shot(argv[2], "4_categories");

    s.page = Page::category;
    shot(argv[2], "5_category");

    s.page = Page::settings;
    shot(argv[2], "6_settings");

    s.page = Page::home;
    s.filter_open = true;
    s.draft_languages = {"tr"};
    s.draft_sort = "viewers";
    shot(argv[2], "7_filter");
    s.filter_open = false;

    s.page = Page::player;
    s.player_channel = "tarik";
    s.player_title = s.channel.title;
    s.player_live = true;
    s.player_viewers = 41230;
    s.player_qualities = {"1080p", "720p", "480p"};
    s.player_quality = 0;
    s.player_quality_text = "1080p";
    s.player_menu = false;
    shot(argv[2], "8_player");

    // Turkish, to check a longer, non-Latin-alphabet language's texts fit.
    i18n::set("tr");
    s.page = Page::home;
    shot(argv[2], "9_home_tr");
    i18n::set("ru");
    shot(argv[2], "10_home_ru");
    i18n::set("en");

    (void)Tab::clips;
    return g_failed ? 1 : 0;
}
