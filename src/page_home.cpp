/*
 * Light Kick TV for PS5 - the home screen: followed channels that are live,
 * "Continue watching", recently watched channels, and the live streams the
 * filter chose. SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "cards.hpp"
#include "i18n.hpp"
#include "layout.hpp"

#include <algorithm>

namespace lktv::pages
{
namespace
{
constexpr int gap_after_heading = 60;
constexpr int gap_after_section = 54;

int chip_width(const std::string &label) noexcept
{
    const float width = ui::text_width(label, font::Face::medium, 24);
    return static_cast<int>(width) + 64 + 24 + 24 + 20;
}

void chips(Scene &scene, int y, const std::vector<store::Channel_ref> &list, int kind) noexcept
{
    int x = layout::margin;
    for (std::size_t i = 0; i < list.size(); ++i)
    {
        const int width = std::min(chip_width(list[i].name), 360);
        if (x + width > 1920 - layout::margin)
        {
            x = layout::margin;
            y += layout::chip_h + 18;
        }
        scene.items.push_back(Item{x, y, width, layout::chip_h, kind, static_cast<int>(i), 0, true,
                                   false});
        x += width + 24;
    }
}
} // namespace

void home_build(Scene &scene, App &s) noexcept
{
    int y = 160;

    if (!s.followed_live.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("followedLive"), 34, false, true);
        y += gap_after_heading;
        for (std::size_t i = 0; i < s.followed_live.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::per_row;
            const int row = static_cast<int>(i) / layout::per_row;
            scene.items.push_back(Item{layout::col_x(column), y + row * (layout::card_h + 36),
                                       layout::card_w, layout::card_h, kFollowedCard,
                                       static_cast<int>(i), 0, true, false});
        }
        const int rows = (static_cast<int>(s.followed_live.size()) + layout::per_row - 1) / layout::per_row;
        y += rows * (layout::card_h + 36) + gap_after_section - 36;
    }
    else if (s.followed_loading && !store::follows().empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("followedLive"), 34, false, true);
        ui::line(scene, layout::margin, y + gap_after_heading, i18n::t("loading"), 26, true);
        y += gap_after_heading + 70 + gap_after_section;
    }

    if (!s.continue_watching.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("continueWatching"), 34, false, true);
        y += gap_after_heading;
        for (std::size_t i = 0; i < s.continue_watching.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::per_row;
            scene.items.push_back(Item{layout::col_x(column), y, layout::card_w, layout::card_h,
                                       kContinueCard, static_cast<int>(i), 0, true, false});
        }
        y += layout::card_h + gap_after_section;
    }

    if (!s.recents.empty())
    {
        ui::line(scene, layout::margin, y, i18n::t("recentChannels"), 34, false, true);
        y += gap_after_heading;
        chips(scene, y, s.recents, kRecentChip);
        const int rows = (static_cast<int>(s.recents.size()) + 3) / 4; // a rough wrap count
        y += rows * (layout::chip_h + 18) + gap_after_section;
    }

    ui::line(scene, layout::margin, y, i18n::t("liveStreams"), 34, false, true);
    y += gap_after_heading;

    if (!s.streams.empty())
    {
        for (std::size_t i = 0; i < s.streams.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::per_row;
            const int row = static_cast<int>(i) / layout::per_row;
            scene.items.push_back(Item{layout::col_x(column), y + row * (layout::card_h + 36),
                                       layout::card_w, layout::card_h, kStreamCard,
                                       static_cast<int>(i), 0, true, false});
        }
        const int rows = (static_cast<int>(s.streams.size()) + layout::per_row - 1) / layout::per_row;
        y += rows * (layout::card_h + 36);
        if (!s.streams_next.empty())
        {
            const int width = 300;
            scene.items.push_back(Item{(1920 - width) / 2, y + 10, width, 62, kMoreStreams, 0, 0, true,
                                       false});
            y += 62 + 20;
        }
    }
    else if (s.streams_loading || !s.streams_loaded)
        ui::centred_note(scene, y + 80, i18n::t("loading"));
    else if (!s.streams_error.empty())
        ui::centred_note(scene, y + 80, s.streams_error);
    else
        ui::centred_note(scene, y + 80, i18n::t("nothingLive"));

    scene.content_h = y + layout::card_h;
}

void home_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = scene.focus >= 0 &&
                             scene.focus < static_cast<int>(scene.items.size()) &&
                             &scene.items[static_cast<std::size_t>(scene.focus)] == &item;
        const int y = item.y - scene.scroll;
        Item drawn = item;
        drawn.y = y;
        switch (item.kind)
        {
        case kFollowedCard:
            if (item.a < static_cast<int>(s.followed_live.size()))
                cards::stream(canvas, drawn, s.followed_live[static_cast<std::size_t>(item.a)], focused);
            break;
        case kContinueCard:
            if (item.a < static_cast<int>(s.continue_watching.size()))
            {
                const store::Continue &entry = s.continue_watching[static_cast<std::size_t>(item.a)];
                store::Resume resume;
                float progress = 0.f;
                if (store::resume(entry.id, resume) && entry.duration > 0)
                    progress = static_cast<float>(resume.t) / entry.duration;
                cards::resume(canvas, drawn, entry, focused, progress);
            }
            break;
        case kStreamCard:
            if (item.a < static_cast<int>(s.streams.size()))
                cards::stream(canvas, drawn, s.streams[static_cast<std::size_t>(item.a)], focused);
            break;
        case kRecentChip:
            if (item.a < static_cast<int>(s.recents.size()))
            {
                const store::Channel_ref &channel = s.recents[static_cast<std::size_t>(item.a)];
                canvas.round_rect(drawn.x, drawn.y, drawn.w, drawn.h, drawn.h / 2,
                                  focused ? ui::rgb(0x1f, 0x2a, 0x1c) : ui::rgb(0x15, 0x1a, 0x1c));
                if (focused)
                    canvas.round_frame(drawn.x, drawn.y, drawn.w, drawn.h, drawn.h / 2, 4,
                                       ui::rgb(0x53, 0xfc, 0x18));
                ui::avatar(canvas, drawn.x + 10, drawn.y + 10, 64, channel.pic, channel.name);
                ui::text(canvas, drawn.x + 86, drawn.y + 51,
                         ui::ellipsize(channel.name, font::Face::medium, 24,
                                       static_cast<float>(drawn.w - 110)),
                         font::Face::medium, 24, ui::rgb(0xee, 0xf1, 0xf2));
            }
            break;
        case kMoreStreams:
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("loading"), ui::rgb(0x1b, 0x21, 0x24),
                     ui::rgb(0xee, 0xf1, 0xf2), focused, 26);
            break;
        default:
            break;
        }
    }
}

} // namespace lktv::pages
