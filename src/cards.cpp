/*
 * Light Kick TV for PS5 - the cards. SPDX-License-Identifier: MIT
 */

#include "cards.hpp"

#include "i18n.hpp"
#include "layout.hpp"

#include <ctime>
#include <cstdio>

namespace lktv::cards
{
namespace
{
const screen::Color bg = ui::rgb(0x15, 0x1a, 0x1c);
const screen::Color text_colour = ui::rgb(0xee, 0xf1, 0xf2);
const screen::Color muted = ui::rgb(0x9a, 0xa5, 0xab);
const screen::Color green = ui::rgb(0x53, 0xfc, 0x18);
const screen::Color live_red = ui::rgb(0xe8, 0x13, 0x2e);

std::string duration_text(int seconds) noexcept
{
    if (seconds <= 0)
        return {};
    const int hours = seconds / 3600;
    const int minutes = (seconds % 3600) / 60;
    char buffer[32];
    if (hours > 0)
        std::snprintf(buffer, sizeof buffer, "%d:%02d:%02d", hours, minutes, seconds % 60);
    else
        std::snprintf(buffer, sizeof buffer, "%d:%02d", minutes, seconds % 60);
    return buffer;
}
} // namespace

std::string when(const std::string &iso) noexcept
{
    // Kick sends "2026-11-24 18:03:11" (UTC). Days matter for broadcasts,
    // hours would be noise, so: Today / Yesterday / n days ago.
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &minute, &second) < 3)
        return {};
    std::tm then{};
    then.tm_year = year - 1900;
    then.tm_mon = month - 1;
    then.tm_mday = day;
    then.tm_hour = hour;
    then.tm_min = minute;
    then.tm_sec = second;
    const std::time_t stamp = timegm(&then);
    const std::time_t now = std::time(nullptr);
    const double days = std::difftime(now, stamp) / 86400.0;
    if (days < 1.0)
        return i18n::t("today");
    if (days < 2.0)
        return i18n::t("yesterday");
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%d", static_cast<int>(days));
    return i18n::t("daysAgo", "n", buffer);
}

void stream(screen::Canvas &canvas, const Item &item, const kick::Stream &stream, bool focused) noexcept
{
    ui::card_frame(canvas, item, focused);
    ui::thumbnail(canvas, item.x, item.y, item.w, layout::card_thumb_h, stream.thumb, stream.name,
                  ui::rgb(0x22, 0x2a, 0x2e));
    ui::badge(canvas, item.x + 12, item.y + 12, i18n::t("live"), live_red, ui::rgb(0xff, 0xff, 0xff));
    const std::string viewers = i18n::t("viewers", "n", kick::compact(stream.viewers));
    canvas.round_rect(item.x + item.w - 12 - static_cast<int>(ui::text_width(viewers, font::Face::medium, 22)) - 20,
                      item.y + layout::card_thumb_h - 46,
                      static_cast<int>(ui::text_width(viewers, font::Face::medium, 22)) + 20, 34, 8,
                      ui::rgb(0, 0, 0), 200);
    ui::text(canvas, item.x + item.w - 12 - static_cast<int>(ui::text_width(viewers, font::Face::medium, 22)) - 10,
             item.y + layout::card_thumb_h - 21, viewers, font::Face::medium, 22, text_colour);

    const std::string title = ui::wrap_fit(stream.title.empty() ? stream.name : stream.title,
                                           font::Face::regular, 24,
                                           static_cast<float>(item.w - 32), 2);
    std::size_t line_at = 0;
    int baseline = item.y + layout::card_thumb_h + 38;
    while (line_at <= title.size())
    {
        std::size_t next = title.find('\n', line_at);
        if (next == std::string::npos)
            next = title.size();
        ui::text(canvas, item.x + 16, baseline, title.substr(line_at, next - line_at),
                 font::Face::regular, 24, text_colour);
        if (next >= title.size())
            break;
        line_at = next + 1;
        baseline += 32;
    }
    const std::string sub = ui::ellipsize(stream.category.empty() ? stream.name : stream.category,
                                          font::Face::regular, 22, static_cast<float>(item.w - 32));
    ui::text(canvas, item.x + 16, item.y + item.h - 22, sub, font::Face::regular, 22, muted);
}

void vod(screen::Canvas &canvas, const Item &item, const kick::Vod &vod, bool focused, bool is_watched,
         float progress) noexcept
{
    ui::card_frame(canvas, item, focused);
    ui::thumbnail(canvas, item.x, item.y, item.w, layout::card_thumb_h,
                  vod.thumb.empty() ? vod.fallback : vod.thumb, vod.title,
                  ui::rgb(0x22, 0x2a, 0x2e));
    if (vod.ongoing)
        ui::badge(canvas, item.x + 12, item.y + 12, i18n::t("ongoing"), green, ui::rgb(0x0b, 0x0e, 0x0f));
    else if (is_watched)
        ui::badge(canvas, item.x + 12, item.y + 12, i18n::t("watched"), ui::rgb(0, 0, 0), green);
    const std::string length = duration_text(vod.duration);
    if (!length.empty())
    {
        const int width = static_cast<int>(ui::text_width(length, font::Face::medium, 22)) + 20;
        canvas.round_rect(item.x + item.w - 12 - width, item.y + layout::card_thumb_h - 46, width, 34, 8,
                          ui::rgb(0, 0, 0), 200);
        ui::text(canvas, item.x + item.w - 22 - width + 20, item.y + layout::card_thumb_h - 21, length,
                 font::Face::medium, 22, text_colour);
    }
    ui::progress_bar(canvas, item.x, item.y + layout::card_thumb_h - 6, item.w, progress);

    const std::string title = ui::wrap_fit(vod.title, font::Face::regular, 24,
                                           static_cast<float>(item.w - 32), 2);
    std::size_t line_at = 0;
    int baseline = item.y + layout::card_thumb_h + 38;
    while (line_at <= title.size())
    {
        std::size_t next = title.find('\n', line_at);
        if (next == std::string::npos)
            next = title.size();
        ui::text(canvas, item.x + 16, baseline, title.substr(line_at, next - line_at),
                 font::Face::regular, 24, text_colour);
        if (next >= title.size())
            break;
        line_at = next + 1;
        baseline += 32;
    }
    std::string sub = when(vod.created);
    if (vod.views > 0)
    {
        const std::string views = i18n::t("views", "n", kick::compact(vod.views));
        sub = sub.empty() ? views : sub + "  ·  " + views;
    }
    ui::text(canvas, item.x + 16, item.y + item.h - 22,
             ui::ellipsize(sub, font::Face::regular, 22, static_cast<float>(item.w - 32)),
             font::Face::regular, 22, muted);
}

void clip(screen::Canvas &canvas, const Item &item, const kick::Clip &clip, bool focused) noexcept
{
    ui::card_frame(canvas, item, focused);
    ui::thumbnail(canvas, item.x, item.y, item.w, layout::card_thumb_h, clip.thumb, clip.title,
                  ui::rgb(0x22, 0x2a, 0x2e));
    const std::string length = duration_text(clip.duration);
    if (!length.empty())
    {
        const int width = static_cast<int>(ui::text_width(length, font::Face::medium, 22)) + 20;
        canvas.round_rect(item.x + item.w - 12 - width, item.y + layout::card_thumb_h - 46, width, 34, 8,
                          ui::rgb(0, 0, 0), 200);
        ui::text(canvas, item.x + item.w - 22 - width + 20, item.y + layout::card_thumb_h - 21, length,
                 font::Face::medium, 22, text_colour);
    }
    const std::string title = ui::wrap_fit(clip.title, font::Face::regular, 24,
                                           static_cast<float>(item.w - 32), 2);
    std::size_t line_at = 0;
    int baseline = item.y + layout::card_thumb_h + 38;
    while (line_at <= title.size())
    {
        std::size_t next = title.find('\n', line_at);
        if (next == std::string::npos)
            next = title.size();
        ui::text(canvas, item.x + 16, baseline, title.substr(line_at, next - line_at),
                 font::Face::regular, 24, text_colour);
        if (next >= title.size())
            break;
        line_at = next + 1;
        baseline += 32;
    }
    const std::string views = i18n::t("views", "n", kick::compact(clip.views));
    ui::text(canvas, item.x + 16, item.y + item.h - 22, views, font::Face::regular, 22, muted);
}

void category(screen::Canvas &canvas, const Item &item, const kick::Category &category,
              bool focused) noexcept
{
    ui::card_frame(canvas, item, focused);
    ui::thumbnail(canvas, item.x, item.y, item.w, layout::cat_thumb_h, category.banner, category.name,
                  ui::rgb(0x22, 0x2a, 0x2e));
    ui::text(canvas, item.x + 14, item.y + layout::cat_thumb_h + 36,
             ui::ellipsize(category.name, font::Face::bold, 24, static_cast<float>(item.w - 28)),
             font::Face::bold, 24, text_colour);
    const std::string viewers = i18n::t("viewers", "n", kick::compact(category.viewers));
    ui::text(canvas, item.x + 14, item.y + layout::cat_thumb_h + 80,
             ui::ellipsize(viewers, font::Face::regular, 22, static_cast<float>(item.w - 28)),
             font::Face::regular, 22, muted);
}

void resume(screen::Canvas &canvas, const Item &item, const store::Continue &entry, bool focused,
            float progress) noexcept
{
    ui::card_frame(canvas, item, focused);
    ui::thumbnail(canvas, item.x, item.y, item.w, layout::card_thumb_h, entry.thumb, entry.title,
                  ui::rgb(0x22, 0x2a, 0x2e));
    ui::progress_bar(canvas, item.x, item.y + layout::card_thumb_h - 6, item.w, progress);
    const std::string title = ui::wrap_fit(entry.title, font::Face::regular, 24,
                                           static_cast<float>(item.w - 32), 2);
    std::size_t line_at = 0;
    int baseline = item.y + layout::card_thumb_h + 38;
    while (line_at <= title.size())
    {
        std::size_t next = title.find('\n', line_at);
        if (next == std::string::npos)
            next = title.size();
        ui::text(canvas, item.x + 16, baseline, title.substr(line_at, next - line_at),
                 font::Face::regular, 24, text_colour);
        if (next >= title.size())
            break;
        line_at = next + 1;
        baseline += 32;
    }
    ui::text(canvas, item.x + 16, item.y + item.h - 22,
             ui::ellipsize(entry.channel, font::Face::regular, 22, static_cast<float>(item.w - 32)),
             font::Face::regular, 22, muted);
}

} // namespace lktv::cards
