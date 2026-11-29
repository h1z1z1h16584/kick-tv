/*
 * Light Kick TV for PS5 - search: the box (the console's own keyboard), recent
 * searches, and Kick's own results: games and categories above channels.
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "cards.hpp"
#include "i18n.hpp"
#include "layout.hpp"

namespace lktv::pages
{
namespace
{
constexpr int channels_per_row = 3;

int channel_card_w() noexcept { return 560; }
int channel_card_h() noexcept { return 140; }
int channel_step() noexcept { return 580; }
} // namespace

void search_build(Scene &scene, App &s) noexcept
{
    int y = 150;
    scene.items.push_back(Item{layout::margin, y, layout::width(), 90, kSearchBox, 0, 0, true, false});
    y += 90 + 44;

    if (!s.history.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("recentSearches"), 34, false, true);
        y += 60;
        int x = layout::margin;
        for (std::size_t i = 0; i < s.history.size(); ++i)
        {
            const int width =
                static_cast<int>(ui::text_width(s.history[i], font::Face::medium, 26)) + 60;
            if (x + width > 1920 - layout::margin)
            {
                x = layout::margin;
                y += 62 + 18;
            }
            scene.items.push_back(Item{x, y, width, 62, kHistoryChip, static_cast<int>(i), 0, true, false});
            x += width + 18;
        }
        const int clear_w = static_cast<int>(ui::text_width(i18n::t("clearHistory"), font::Face::medium, 26)) + 60;
        if (x + clear_w > 1920 - layout::margin)
        {
            x = layout::margin;
            y += 62 + 18;
        }
        scene.items.push_back(Item{x, y, clear_w, 62, kClearHistory, 0, 0, true, false});
        y += 62 + 50;
    }

    if (s.searching)
    {
        ui::centred_note(scene, y + 60, i18n::t("loading"));
        scene.content_h = y + 200;
        return;
    }
    if (!s.search_error.empty())
    {
        ui::centred_note(scene, y + 60, s.search_error);
        scene.content_h = y + 200;
        return;
    }
    if (s.searched && s.results.channels.empty() && s.results.categories.empty())
    {
        ui::centred_note(scene, y + 60, i18n::t("noResults"));
        scene.content_h = y + 200;
        return;
    }
    if (!s.searched)
    {
        ui::centred_note(scene, y + 40, i18n::t("searchHint"));
        scene.content_h = y + 200;
        return;
    }

    if (!s.results.categories.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("gamesAndCategories"), 34, false, true);
        y += 60;
        for (std::size_t i = 0; i < s.results.categories.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::cat_per_row;
            const int row = static_cast<int>(i) / layout::cat_per_row;
            scene.items.push_back(Item{layout::cat_x(column), y + row * (layout::cat_h + 36),
                                       layout::cat_w, layout::cat_h, kSearchCategory,
                                       static_cast<int>(i), 0, true, false});
        }
        const int rows =
            (static_cast<int>(s.results.categories.size()) + layout::cat_per_row - 1) / layout::cat_per_row;
        y += rows * (layout::cat_h + 36) + 20;
    }

    if (!s.results.channels.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("channelsTitle"), 34, false, true);
        y += 60;
        for (std::size_t i = 0; i < s.results.channels.size(); ++i)
        {
            const int column = static_cast<int>(i) % channels_per_row;
            const int row = static_cast<int>(i) / channels_per_row;
            scene.items.push_back(Item{layout::margin + column * channel_step(),
                                       y + row * (channel_card_h() + 24), channel_card_w(),
                                       channel_card_h(), kSearchChannel, static_cast<int>(i), 0, true,
                                       false});
        }
        const int rows =
            (static_cast<int>(s.results.channels.size()) + channels_per_row - 1) / channels_per_row;
        y += rows * (channel_card_h() + 24);
    }

    scene.content_h = y + 80;
}

void search_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = scene.focus >= 0 &&
                             scene.focus < static_cast<int>(scene.items.size()) &&
                             &scene.items[static_cast<std::size_t>(scene.focus)] == &item;
        Item drawn = item;
        drawn.y = item.y - scene.scroll;
        switch (item.kind)
        {
        case kSearchBox:
        {
            canvas.round_rect(drawn.x, drawn.y, drawn.w, drawn.h, 20,
                              focused ? ui::rgb(0x21, 0x28, 0x2c) : ui::rgb(0x1b, 0x21, 0x24));
            if (focused)
                canvas.round_frame(drawn.x, drawn.y, drawn.w, drawn.h, 20, 4, ui::rgb(0x53, 0xfc, 0x18));
            const std::string shown = s.query.empty() ? i18n::t("searchPlaceholder") : s.query;
            ui::text(canvas, drawn.x + 32, drawn.y + 58, shown, font::Face::regular, 34,
                     s.query.empty() ? ui::rgb(0x9a, 0xa5, 0xab) : ui::rgb(0xee, 0xf1, 0xf2));
            // A magnifier, drawn as two circles' worth of shapes.
            const int cx = drawn.x + drawn.w - 52;
            const int cy = drawn.y + drawn.h / 2;
            canvas.ring(static_cast<float>(cx), static_cast<float>(cy), 16, 4, ui::rgb(0x9a, 0xa5, 0xab));
            canvas.circle(static_cast<float>(cx) + 14, static_cast<float>(cy) + 14, 4,
                          ui::rgb(0x9a, 0xa5, 0xab));
            break;
        }
        case kHistoryChip:
            if (item.a < static_cast<int>(s.history.size()))
                ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, s.history[static_cast<std::size_t>(item.a)],
                         ui::rgb(0x15, 0x1a, 0x1c), ui::rgb(0xee, 0xf1, 0xf2), focused);
            break;
        case kClearHistory:
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("clearHistory"),
                     ui::rgb(0x15, 0x1a, 0x1c), ui::rgb(0x9a, 0xa5, 0xab), focused);
            break;
        case kSearchCategory:
            if (item.a < static_cast<int>(s.results.categories.size()))
                cards::category(canvas, drawn, s.results.categories[static_cast<std::size_t>(item.a)], focused);
            break;
        case kSearchChannel:
            if (item.a < static_cast<int>(s.results.channels.size()))
            {
                const kick::Channel &channel = s.results.channels[static_cast<std::size_t>(item.a)];
                ui::card_frame(canvas, drawn, focused);
                ui::avatar(canvas, drawn.x + 22, drawn.y + 22, 96, channel.pic, channel.name);
                if (channel.live)
                    ui::badge(canvas, drawn.x + 130, drawn.y + 24, i18n::t("live"), ui::rgb(0xe8, 0x13, 0x2e),
                              ui::rgb(0xff, 0xff, 0xff));
                ui::text(canvas, drawn.x + 130, drawn.y + 82,
                         ui::ellipsize(channel.name, font::Face::bold, 30,
                                       static_cast<float>(drawn.w - 160)),
                         font::Face::bold, 30, ui::rgb(0xee, 0xf1, 0xf2));
                const std::string followers = i18n::t("followers", "n", kick::compact(channel.followers));
                ui::text(canvas, drawn.x + 130, drawn.y + 118, followers, font::Face::regular, 22,
                         ui::rgb(0x9a, 0xa5, 0xab));
            }
            break;
        default:
            break;
        }
    }
}

} // namespace lktv::pages
