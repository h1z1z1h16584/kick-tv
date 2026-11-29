/*
 * Light Kick TV for PS5 - the bar every screen shares (logo, Search,
 * Categories, filter, Settings) and the stream filter that opens over a screen.
 * The bar does not scroll and belongs to every screen, as in the TV app.
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "i18n.hpp"
#include "layout.hpp"

#include <algorithm>
#include <string>

namespace lktv
{
namespace
{
struct NavPill
{
    int kind;
    std::string label;
    bool active;
};

std::string filter_summary() noexcept
{
    const std::vector<std::string> languages = store::filter_languages();
    std::string text;
    if (languages.empty())
        text = i18n::t("allLangsShort");
    else
    {
        for (const std::string &code : languages)
        {
            if (!text.empty())
                text += ", ";
            for (const auto &language : i18n::languages())
                if (code == language.code)
                {
                    text += language.name;
                    break;
                }
        }
    }
    text += "  ·  ";
    text += i18n::t(store::filter_sort() == "viewers" ? "sortViewers" : "sortFeatured");
    return text;
}

// Left to right, as the TV app has them: Search, Categories, the filter, Settings.
std::vector<NavPill> nav_pills(const App &s) noexcept
{
    return {
        {kNavSearch, i18n::t("search"), s.page == Page::search},
        {kNavCategories, i18n::t("categories"), s.page == Page::categories || s.page == Page::category},
        {kNavFilter, filter_summary(), false},
        {kNavSettings, i18n::t("settings"), s.page == Page::settings},
    };
}
} // namespace

void build_topbar(Scene &scene, App &s) noexcept
{
    scene.items.push_back(Item{layout::margin - 15, 39, 190, 62, kNavLogo, 0, 0, true, true});

    // Placed from the right edge inwards, so the list above reads left to right.
    int right = 1920 - layout::margin;
    const std::vector<NavPill> pills = nav_pills(s);
    for (auto it = pills.rbegin(); it != pills.rend(); ++it)
    {
        const float text_w = ui::text_width(it->label, font::Face::medium, 26);
        const int width = static_cast<int>(text_w) + 60;
        right -= width;
        scene.items.push_back(Item{right, 39, width, 62, it->kind, 0, 0, true, true});
        right -= 18;
    }
}

void draw_topbar(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    const std::vector<NavPill> pills = nav_pills(s);
    for (const Item &item : scene.items)
    {
        if (item.kind != kNavLogo && (item.kind < kNavSearch || item.kind > kNavSettings))
            continue;
        const bool focused = scene.focus >= 0 &&
                             scene.focus < static_cast<int>(scene.items.size()) &&
                             &scene.items[static_cast<std::size_t>(scene.focus)] == &item;
        if (item.kind == kNavLogo)
        {
            if (focused)
                canvas.round_rect(item.x - 4, item.y - 4, item.w + 8, item.h + 8, 14,
                                  ui::rgb(0x1b, 0x21, 0x24));
            // "LIGHT" in green next to a K-shaped mark, like the app's own logo.
            ui::text(canvas, item.x + 8, item.y + 46, "KICK", font::Face::bold, 34,
                     ui::rgb(0x53, 0xfc, 0x18), 0.06f);
            ui::text(canvas, item.x + 122, item.y + 44, "LIGHT", font::Face::semibold, 24,
                     ui::rgb(0xee, 0xf1, 0xf2), 0.16f);
            continue;
        }
        for (const NavPill &pill : pills)
        {
            if (pill.kind != item.kind)
                continue;
            const screen::Color background = pill.active ? ui::rgb(0x2a, 0x3a, 0x25)
                                                         : ui::rgb(0x1b, 0x21, 0x24);
            const screen::Color label = pill.active ? ui::rgb(0x53, 0xfc, 0x18)
                                                    : ui::rgb(0xee, 0xf1, 0xf2);
            ui::pill(canvas, item.x, item.y, item.w, item.h, "", background, label, focused);
            const std::string shown = ui::ellipsize(pill.label, font::Face::medium, 26,
                                                    static_cast<float>(item.w - 56));
            const float width = ui::text_width(shown, font::Face::medium, 26);
            ui::text(canvas, item.x + static_cast<int>((item.w - width) / 2), item.y + 41, shown,
                     font::Face::medium, 26, label);
        }
    }
}

void build_filter(Scene &scene, App &s) noexcept
{
    // A layer over the screen: everything below it is dimmed and unreachable.
    for (Item &item : scene.items)
        item.focusable = false;

    const int panel_x = 340, panel_y = 120, panel_w = 1240;

    // Languages: All, then one chip per language, wrapping.
    const auto &languages = i18n::languages();
    int x = panel_x + 52, y = panel_y + 190;
    scene.items.push_back(Item{x, y, 150, 62, kFilterLanguage, 0, 0, true, true});
    x += 150 + 18;
    for (std::size_t i = 0; i < languages.size(); ++i)
    {
        const int width = static_cast<int>(ui::text_width(languages[i].name, font::Face::medium, 26)) + 60;
        if (x + width > panel_x + panel_w - 52)
        {
            x = panel_x + 52;
            y += 62 + 18;
        }
        scene.items.push_back(Item{x, y, width, 62, kFilterLanguage, static_cast<int>(i) + 1, 0, true,
                                   true});
        x += width + 18;
    }

    // Sort order, right under the last row of languages.
    int sort_y = y + 62 + 56;
    const int featured_w =
        static_cast<int>(ui::text_width(i18n::t("sortFeatured"), font::Face::medium, 26)) + 60;
    scene.items.push_back(Item{panel_x + 52, sort_y, featured_w, 62, kFilterSort, 0, 0, true, true});
    const int viewers_w =
        static_cast<int>(ui::text_width(i18n::t("sortViewers"), font::Face::medium, 26)) + 60;
    scene.items.push_back(Item{panel_x + 52 + featured_w + 18, sort_y, viewers_w, 62, kFilterSort, 1,
                               0, true, true});

    // Apply / Cancel.
    const int apply_w = static_cast<int>(ui::text_width(i18n::t("apply"), font::Face::semibold, 28)) + 80;
    const int cancel_w =
        static_cast<int>(ui::text_width(i18n::t("cancel"), font::Face::semibold, 28)) + 80;
    scene.items.push_back(Item{panel_x + 52, sort_y + 130, apply_w, 70, kFilterApply, 0, 0, true, true});
    scene.items.push_back(Item{panel_x + 52 + apply_w + 24, sort_y + 130, cancel_w, 70, kFilterCancel, 0,
                               0, true, true});

    // The panel's background, as tall as what is in it.
    const int panel_h = sort_y + 130 + 70 + 48 - panel_y;
    scene.items.push_back(Item{panel_x, panel_y, panel_w, panel_h, kNone, 0, 0, false, true});

    (void)s;
}

void draw_filter(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    if (!s.filter_open)
        return;
    // Dim everything behind the panel.
    canvas.rect(0, 0, 1920, 1080, ui::rgb(0, 0, 0), 190);
    const int panel_x = 340, panel_y = 120, panel_w = 1240;
    int panel_h = 720;
    for (const Item &item : scene.items)
        if (item.w == panel_w && item.kind == kNone)
            panel_h = item.h;
    canvas.round_rect(panel_x, panel_y, panel_w, panel_h, 28, ui::rgb(0x10, 0x14, 0x15));
    canvas.round_frame(panel_x, panel_y, panel_w, panel_h, 28, 2, ui::rgb(0x2a, 0x32, 0x36));
    ui::text(canvas, panel_x + 52, panel_y + 74, i18n::t("filterTitle"), font::Face::bold, 40,
             ui::rgb(0xee, 0xf1, 0xf2));
    ui::text(canvas, panel_x + 52, panel_y + 150, i18n::t("streamLanguage"), font::Face::medium, 26,
             ui::rgb(0x9a, 0xa5, 0xab));

    const auto &languages = i18n::languages();
    for (const Item &item : scene.items)
    {
        if (item.kind != kFilterLanguage && item.kind != kFilterSort && item.kind != kFilterApply &&
            item.kind != kFilterCancel)
            continue;
        if (item.y < panel_y || item.y > panel_y + 840)
            continue;
        const bool focused = scene.focus >= 0 &&
                             scene.focus < static_cast<int>(scene.items.size()) &&
                             &scene.items[static_cast<std::size_t>(scene.focus)] == &item;
        bool active = false;
        std::string label;
        if (item.kind == kFilterLanguage)
        {
            if (item.a == 0)
            {
                active = s.draft_languages.empty();
                label = i18n::t("allLanguages");
            }
            else
            {
                const auto &language = languages[static_cast<std::size_t>(item.a - 1)];
                active = std::find(s.draft_languages.begin(), s.draft_languages.end(), language.code) !=
                         s.draft_languages.end();
                label = language.name;
            }
        }
        else if (item.kind == kFilterSort)
        {
            active = item.a == 0 ? s.draft_sort != "viewers" : s.draft_sort == "viewers";
            label = i18n::t(item.a == 0 ? "sortFeatured" : "sortViewers");
        }
        else if (item.kind == kFilterApply)
        {
            ui::pill(canvas, item.x, item.y, item.w, item.h, i18n::t("apply"),
                     ui::rgb(0x53, 0xfc, 0x18), ui::rgb(0x0b, 0x0e, 0x0f), focused, 28);
            continue;
        }
        else
        {
            ui::pill(canvas, item.x, item.y, item.w, item.h, i18n::t("cancel"),
                     ui::rgb(0x1b, 0x21, 0x24), ui::rgb(0xee, 0xf1, 0xf2), focused, 28);
            continue;
        }
        const screen::Color background = active ? ui::rgb(0x2a, 0x3a, 0x25) : ui::rgb(0x1b, 0x21, 0x24);
        const screen::Color text_colour = active ? ui::rgb(0x53, 0xfc, 0x18) : ui::rgb(0xee, 0xf1, 0xf2);
        ui::pill(canvas, item.x, item.y, item.w, item.h, label, background, text_colour, focused);
    }

    // The labels above the chip groups and over the buttons.
    int sort_y = 0, apply_y = 0;
    for (const Item &item : scene.items)
    {
        if (item.kind == kFilterSort)
            sort_y = item.y;
        if (item.kind == kFilterApply)
            apply_y = item.y;
    }
    ui::text(canvas, panel_x + 52, sort_y - 26, i18n::t("sortBy"), font::Face::medium, 26,
             ui::rgb(0x9a, 0xa5, 0xab));
    ui::text(canvas, panel_x + 52, apply_y - 34, i18n::t("filterHint"), font::Face::regular, 22,
             ui::rgb(0x9a, 0xa5, 0xab));
}

} // namespace lktv
