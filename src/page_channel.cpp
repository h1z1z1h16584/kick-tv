/*
 * Light Kick TV for PS5 - one channel: who it is, "Watch live", Follow, and the
 * two lists (past broadcasts and clips), switched with the tab pills.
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
bool focused_item(const Scene &scene, const Item &item) noexcept
{
    for (std::size_t i = 0; i < scene.items.size(); ++i)
    {
        const Item &candidate = scene.items[i];
        if (candidate.kind == item.kind && candidate.a == item.a && candidate.b == item.b &&
            candidate.x == item.x && candidate.y == item.y)
            return scene.focus == static_cast<int>(i);
    }
    return false;
}
} // namespace

void channel_build(Scene &scene, App &s) noexcept
{
    int y = 150;
    const std::string name = s.channel.name.empty() ? s.channel_name : s.channel.name;

    scene.items.push_back(Item{layout::margin, y, 180, 180, kNone, 0, 0, false, false});
    const int info_x = layout::margin + 180 + 44;
    ui::line(scene, info_x, y, name, 54, false, true);
    if (s.channel.live)
        scene.items.push_back(Item{info_x, y + 84, 96, 34, kNone, 0, 0, false, false});

    std::string meta;
    if (s.channel.followers > 0)
        meta = i18n::t("followers", "n", kick::compact(s.channel.followers));
    if (s.channel.live && s.channel.viewers > 0)
    {
        const std::string viewers = i18n::t("viewers", "n", kick::compact(s.channel.viewers));
        meta = meta.empty() ? viewers : meta + "  ·  " + viewers;
    }
    if (!s.channel_loaded)
        meta = s.channel_loading ? i18n::t("loading") : s.channel_error;
    ui::line(scene, info_x, y + 132, meta, 26, true);

    if (!s.channel.title.empty())
        ui::line(scene, info_x, y + 168,
                 ui::ellipsize(s.channel.title, font::Face::regular, 28, 1400), 28, false);

    int buttons_y = y + 206;
    int buttons_x = info_x;
    if (s.channel.live)
    {
        const std::string label = i18n::t("watchLive");
        const int width = static_cast<int>(ui::text_width(label, font::Face::semibold, 28)) + 88;
        scene.items.push_back(Item{buttons_x, buttons_y, width, 70, kWatchLive, 0, 0, true, false});
        buttons_x += width + 20;
    }
    const bool followed = !s.channel.slug.empty() && store::is_followed(s.channel.slug);
    const std::string follow_label = followed ? i18n::t("following") : i18n::t("follow");
    const int follow_w = static_cast<int>(ui::text_width(follow_label, font::Face::semibold, 28)) + 88;
    if (!s.channel.slug.empty())
        scene.items.push_back(Item{buttons_x, buttons_y, follow_w, 70, kFollowButton, 0, 0, true, false});

    y = buttons_y + 70 + 50;

    // The two lists, one at a time.
    const std::string vods_label = i18n::t("pastBroadcasts");
    const std::string clips_label = i18n::t("clips");
    const int vods_w = static_cast<int>(ui::text_width(vods_label, font::Face::medium, 28)) + 68;
    const int clips_w = static_cast<int>(ui::text_width(clips_label, font::Face::medium, 28)) + 68;
    scene.items.push_back(Item{layout::margin, y, vods_w, 66, kTabVods, 0, 0, true, false});
    scene.items.push_back(Item{layout::margin + vods_w + 18, y, clips_w, 66, kTabClips, 0, 0, true, false});
    y += 66 + 40;

    if (s.tab == Tab::vods)
    {
        if (s.vods.empty() && s.vods_loading)
            ui::centred_note(scene, y + 80, i18n::t("loading"));
        else if (s.vods.empty() && !s.vods_error.empty())
            ui::centred_note(scene, y + 80, s.vods_error);
        else if (s.vods.empty())
            ui::centred_note(scene, y + 80, i18n::t("noVods"));
        else
        {
            for (std::size_t i = 0; i < s.vods.size(); ++i)
            {
                const int column = static_cast<int>(i) % layout::per_row;
                const int row = static_cast<int>(i) / layout::per_row;
                scene.items.push_back(Item{layout::col_x(column), y + row * (layout::card_h + 36),
                                           layout::card_w, layout::card_h, kVodCard,
                                           static_cast<int>(i), 0, true, false});
            }
            const int rows = (static_cast<int>(s.vods.size()) + layout::per_row - 1) / layout::per_row;
            y += rows * (layout::card_h + 36);
        }
    }
    else
    {
        if (s.clips.empty() && s.clips_loading)
            ui::centred_note(scene, y + 80, i18n::t("loading"));
        else if (s.clips.empty() && !s.clips_error.empty())
            ui::centred_note(scene, y + 80, s.clips_error);
        else if (s.clips.empty())
            ui::centred_note(scene, y + 80, i18n::t("noClips"));
        else
        {
            for (std::size_t i = 0; i < s.clips.size(); ++i)
            {
                const int column = static_cast<int>(i) % layout::per_row;
                const int row = static_cast<int>(i) / layout::per_row;
                scene.items.push_back(Item{layout::col_x(column), y + row * (layout::card_h + 36),
                                           layout::card_w, layout::card_h, kClipCard,
                                           static_cast<int>(i), 0, true, false});
            }
            const int rows = (static_cast<int>(s.clips.size()) + layout::per_row - 1) / layout::per_row;
            y += rows * (layout::card_h + 36);
        }
    }

    scene.content_h = y + 160;
}

void channel_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    const std::string name = s.channel.name.empty() ? s.channel_name : s.channel.name;
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = focused_item(scene, item);
        Item drawn = item;
        drawn.y = item.y - scene.scroll;
        switch (item.kind)
        {
        case kNone:
            if (item.w == 180) // the avatar
                ui::avatar(canvas, drawn.x, drawn.y, 180, s.channel.pic, name);
            else // the LIVE badge
                ui::badge(canvas, drawn.x, drawn.y, i18n::t("live"), ui::rgb(0xe8, 0x13, 0x2e),
                          ui::rgb(0xff, 0xff, 0xff));
            break;
        case kWatchLive:
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("watchLive"),
                     ui::rgb(0x53, 0xfc, 0x18), ui::rgb(0x0b, 0x0e, 0x0f), focused, 28);
            break;
        case kFollowButton:
        {
            const bool followed = store::is_followed(s.channel.slug);
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h,
                     followed ? i18n::t("following") : i18n::t("follow"),
                     followed ? ui::rgb(0x2a, 0x3a, 0x25) : ui::rgb(0x1b, 0x21, 0x24),
                     followed ? ui::rgb(0x53, 0xfc, 0x18) : ui::rgb(0xee, 0xf1, 0xf2), focused, 28);
            break;
        }
        case kTabVods:
        case kTabClips:
        {
            const bool active = (item.kind == kTabVods && s.tab == Tab::vods) ||
                                (item.kind == kTabClips && s.tab == Tab::clips);
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t(item.kind == kTabVods ? "pastBroadcasts" : "clips"),
                     active ? ui::rgb(0x2a, 0x3a, 0x25) : ui::rgb(0x15, 0x1a, 0x1c),
                     active ? ui::rgb(0x53, 0xfc, 0x18) : ui::rgb(0x9a, 0xa5, 0xab), focused, 28);
            break;
        }
        case kVodCard:
            if (item.a < static_cast<int>(s.vods.size()))
            {
                const kick::Vod &vod = s.vods[static_cast<std::size_t>(item.a)];
                store::Resume resume;
                float progress = 0.f;
                if (store::resume(vod.id, resume) && vod.duration > 0)
                    progress = static_cast<float>(resume.t) / vod.duration;
                cards::vod(canvas, drawn, vod, focused, store::watched(vod.id), progress);
            }
            break;
        case kClipCard:
            if (item.a < static_cast<int>(s.clips.size()))
                cards::clip(canvas, drawn, s.clips[static_cast<std::size_t>(item.a)], focused);
            break;
        default:
            break;
        }
    }
}

} // namespace lktv::pages
