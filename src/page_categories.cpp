/*
 * Light Kick TV for PS5 - games and categories, and the live streams inside
 * one of them (most watched first, in the languages the filter chose).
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

void categories_build(Scene &scene, App &s) noexcept
{
    int y = 150;
    if (s.categories.empty() && (s.categories_loading || !s.categories_loaded))
        ui::centred_note(scene, y + 120, i18n::t("loading"));
    else if (s.categories.empty() && !s.categories_error.empty())
        ui::centred_note(scene, y + 120, s.categories_error);
    else
    {
        for (std::size_t i = 0; i < s.categories.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::cat_per_row;
            const int row = static_cast<int>(i) / layout::cat_per_row;
            scene.items.push_back(Item{layout::cat_x(column), y + row * (layout::cat_h + 36),
                                       layout::cat_w, layout::cat_h, kCategoryCard,
                                       static_cast<int>(i), 0, true, false});
        }
        const int rows =
            (static_cast<int>(s.categories.size()) + layout::cat_per_row - 1) / layout::cat_per_row;
        y += rows * (layout::cat_h + 36);
        if (s.categories_next)
        {
            const int width = 320;
            scene.items.push_back(Item{(1920 - width) / 2, y + 10, width, 62, kMoreCategories, 0, 0,
                                       true, false});
            y += 82;
        }
    }
    scene.content_h = y + 200;
}

void categories_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = focused_item(scene, item);
        Item drawn = item;
        drawn.y = item.y - scene.scroll;
        if (item.kind == kCategoryCard && item.a < static_cast<int>(s.categories.size()))
            cards::category(canvas, drawn, s.categories[static_cast<std::size_t>(item.a)], focused);
        else if (item.kind == kMoreCategories)
            ui::pill(canvas, drawn.x, drawn.y, drawn.w, drawn.h, i18n::t("loading"),
                     ui::rgb(0x1b, 0x21, 0x24), ui::rgb(0xee, 0xf1, 0xf2), focused);
    }
}

void category_build(Scene &scene, App &s) noexcept
{
    int y = 150;
    ui::line(scene, layout::margin, y, s.category.name, 44, false, true);
    const std::string viewers = i18n::t("viewers", "n", kick::compact(s.category.viewers));
    ui::line(scene, layout::margin + static_cast<int>(ui::text_width(s.category.name, font::Face::bold, 44)) + 24,
             y + 8, viewers, 26, true);
    y += 90;

    if (s.category_streams.empty() && s.category_loading)
        ui::centred_note(scene, y + 90, i18n::t("loading"));
    else if (s.category_streams.empty() && !s.category_error.empty())
        ui::centred_note(scene, y + 90, s.category_error);
    else if (s.category_streams.empty())
        ui::centred_note(scene, y + 90, i18n::t("noCategoryStreams"));
    else
    {
        for (std::size_t i = 0; i < s.category_streams.size(); ++i)
        {
            const int column = static_cast<int>(i) % layout::per_row;
            const int row = static_cast<int>(i) / layout::per_row;
            scene.items.push_back(Item{layout::col_x(column), y + row * (layout::card_h + 36),
                                       layout::card_w, layout::card_h, kCategoryStreamCard,
                                       static_cast<int>(i), 0, true, false});
        }
        const int rows =
            (static_cast<int>(s.category_streams.size()) + layout::per_row - 1) / layout::per_row;
        y += rows * (layout::card_h + 36);
    }
    scene.content_h = y + 200;
}

void category_draw(screen::Canvas &canvas, const App &s, const Scene &scene) noexcept
{
    for (const Item &item : scene.items)
    {
        if (item.fixed)
            continue;
        const bool focused = focused_item(scene, item);
        Item drawn = item;
        drawn.y = item.y - scene.scroll;
        if (item.kind == kCategoryStreamCard && item.a < static_cast<int>(s.category_streams.size()))
            cards::stream(canvas, drawn, s.category_streams[static_cast<std::size_t>(item.a)], focused);
    }
}

} // namespace lktv::pages
