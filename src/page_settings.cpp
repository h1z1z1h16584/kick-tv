/*
 * Light Kick TV for PS5 - Settings: the interface language, the followed
 * channels (removed from here), and About. SPDX-License-Identifier: MIT
 */

#include "app.hpp"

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

void settings_build(Scene &scene, App &s) noexcept
{
    int y = 150;

    ui::line(scene, layout::margin, y, i18n::t("uiLanguage"), 34, false, true);
    y += 60;
    int x = layout::margin;
    const auto &languages = i18n::languages();
    for (std::size_t i = 0; i < languages.size(); ++i)
    {
        const int width = static_cast<int>(ui::text_width(languages[i].name, font::Face::medium, 26)) + 60;
        if (x + width > 1920 - layout::margin)
        {
            x = layout::margin;
            y += 62 + 18;
        }
        scene.items.push_back(Item{x, y, width, 62, kLanguageChip, static_cast<int>(i), 0, true, false});
        x += width + 18;
    }
    y += 62 + 60;

    ui::line(scene, layout::margin, y, i18n::t("followedChannels"), 34, false, true);
    y += 60;
    if (s.follows.empty())
    {
        ui::line(scene, layout::margin, y + 10, i18n::t("noFollows"), 26, true);
        y += 80;
    }
    else
    {
        for (std::size_t i = 0; i < s.follows.size(); ++i)
        {
            const int chip_w = 620;
            scene.items.push_back(Item{layout::margin, y, chip_w, 76, kFollowRow,
                                       static_cast<int>(i), 0, true, false});
            const std::string remove = i18n::t("remove");
            const int remove_w = static_cast<int>(ui::text_width(remove, font::Face::semibold, 26)) + 68;
            scene.items.push_back(Item{layout::margin + chip_w + 24, y, remove_w, 76, kRemoveFollow,
                                       static_cast<int>(i), 0, true, false});
            y += 76 + 18;
        }
    }
    y += 40;

    ui::line(scene, layout::margin, y, i18n::t("about"), 34, false, true);
    y += 60;
    scene.items.push_back(Item{layout::margin, y, 620, 110, kAboutRow, 0, 0, true, false});
    const int news_w = static_cast<int>(ui::text_width(i18n::t("whatsNew"), font::Face::semibold, 26)) + 68;
    scene.items.push_back(Item{layout::margin, y + 130, news_w, 66, kWhatsNew, 0, 0, true, false});
    y += 130 + 66 + 60;

    scene.content_h = y + 120;
    (void)s;
}

void settings_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    const auto &languages = i18n::languages();
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = focused_item(scene, item);
        Item drawn = item;
        drawn.y = item.y - scene.scroll;
        switch (item.kind)
        {
        case kLanguageChip:
        {
            if (item.a >= static_cast<int>(languages.size()))
                break;
            const auto &language = languages[static_cast<std::size_t>(item.a)];
            const bool active = i18n::current() == language.code;
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, language.name,
                     active ? ui::rgb(0x2a, 0x3a, 0x25) : ui::rgb(0x1b, 0x21, 0x24),
                     active ? ui::rgb(0x53, 0xfc, 0x18) : ui::rgb(0xee, 0xf1, 0xf2), focused);
            break;
        }
        case kFollowRow:
        {
            if (item.a >= static_cast<int>(s.follows.size()))
                break;
            const store::Channel_ref &channel = s.follows[static_cast<std::size_t>(item.a)];
            canvas.round_rect(drawn.x, drawn.y, drawn.w, drawn.h, 38,
                              focused ? ui::rgb(0x1f, 0x2a, 0x1c) : ui::rgb(0x15, 0x1a, 0x1c));
            if (focused)
                canvas.round_frame(drawn.x, drawn.y, drawn.w, drawn.h, 38, 4, ui::rgb(0x53, 0xfc, 0x18));
            ui::avatar(canvas, drawn.x + 8, drawn.y + 8, 60, channel.pic, channel.name);
            ui::text(canvas, drawn.x + 84, drawn.y + 48,
                     ui::ellipsize(channel.name, font::Face::medium, 26, static_cast<float>(drawn.w - 110)),
                     font::Face::medium, 26, ui::rgb(0xee, 0xf1, 0xf2));
            break;
        }
        case kRemoveFollow:
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("remove"),
                     ui::rgb(0x1b, 0x21, 0x24), ui::rgb(0x9a, 0xa5, 0xab), focused, 26);
            break;
        case kAboutRow:
        {
            canvas.round_rect(drawn.x, drawn.y, drawn.w, drawn.h, 20,
                              focused ? ui::rgb(0x1f, 0x2a, 0x1c) : ui::rgb(0x15, 0x1a, 0x1c));
            if (focused)
                canvas.round_frame(drawn.x, drawn.y, drawn.w, drawn.h, 20, 4, ui::rgb(0x53, 0xfc, 0x18));
            ui::text(canvas, drawn.x + 28, drawn.y + 46, "Light Kick TV  ·  1.0.0", font::Face::medium,
                     28, ui::rgb(0xee, 0xf1, 0xf2));
            ui::text(canvas, drawn.x + 28, drawn.y + 84, "PlayStation 5  ·  unofficial Kick client",
                     font::Face::regular, 24, ui::rgb(0x9a, 0xa5, 0xab));
            break;
        }
        case kWhatsNew:
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("whatsNew"),
                     ui::rgb(0x1b, 0x21, 0x24), ui::rgb(0xee, 0xf1, 0xf2), focused);
            break;
        default:
            break;
        }
    }
}

} // namespace lktv::pages
