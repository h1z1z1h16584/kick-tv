/*
 * Light Kick TV for PS5 - the drawing and navigation helpers every screen
 * shares: text fitting, pills, cards, thumbnails, and moving the focus the way
 * a remote does (nearest item in the pressed direction).
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"

#include "imgs.hpp"

#include <cmath>
#include <cstdio>

namespace lktv
{
namespace ui
{
void line(Scene &scene, int x, int y, const std::string &text, int px, bool muted,
          bool heading) noexcept
{
    Line entry;
    entry.x = x;
    entry.y = y;
    entry.px = px;
    entry.muted = muted;
    entry.heading = heading;
    entry.text = text;
    scene.lines.push_back(std::move(entry));
}

void centred_note(Scene &scene, int y, const std::string &text, int px) noexcept
{
    Line entry;
    entry.y = y;
    entry.px = px;
    entry.muted = true;
    entry.centred = true;
    entry.text = text;
    scene.lines.push_back(std::move(entry));
}

screen::Color rgb(std::uint32_t r, std::uint32_t g, std::uint32_t b) noexcept
{
    return static_cast<screen::Color>(0xff000000u | (b << 16) | (g << 8) | r);
}

std::uint64_t now_ms() noexcept
{
    return starter::screen::now_ms();
}

/* Some of the TV app's texts carry characters its TV font had and Inter does
   not (the ✓ and ✕ in "✓  Following" and "✕  Clear history"). Drawing them
   would put a box on screen, so they are dropped here. */
std::string drawable(const std::string &label) noexcept
{
    std::string out;
    out.reserve(label.size());
    for (std::size_t at = 0; at < label.size();)
    {
        const int start = static_cast<int>(at);
        int cursor = start;
        const std::uint32_t code = font::next(label.c_str(), static_cast<int>(label.size()), cursor);
        const std::size_t length = static_cast<std::size_t>(cursor - start);
        const bool drop = (code >= 0x2700 && code <= 0x27BF) || // dingbats: ✓ ✕
                          (code >= 0x23E9 && code <= 0x23FA) || // media control squares
                          (code >= 0x1F000 && code <= 0x1FAFF); // emoji
        if (!drop)
            out.append(label, at, length);
        at += length;
    }
    // "✓  Following" became "  Following": one leading space is plenty.
    while (!out.empty() && out.front() == ' ')
        out.erase(out.begin());
    return out;
}

void text(screen::Canvas &canvas, int x, int baseline, const std::string &label, font::Face face,
          int px, screen::Color colour, float tracking) noexcept
{
    canvas.text(static_cast<float>(x), static_cast<float>(baseline), drawable(label), face, px, colour,
                255, tracking);
}

float text_width(const std::string &label, font::Face face, int px, float tracking) noexcept
{
    return screen::Canvas::text_width(drawable(label), face, px, tracking);
}

std::string ellipsize(const std::string &label, font::Face face, int px, float max_width) noexcept
{
    if (text_width(label, face, px) <= max_width)
        return label;
    const std::string dots = "…";
    std::string best;
    int lo = 0, hi = static_cast<int>(label.size());
    while (lo < hi)
    {
        const int mid = (lo + hi + 1) / 2;
        // Don't cut a UTF-8 sequence in half.
        int cut = mid;
        while (cut > 0 && cut < static_cast<int>(label.size()) &&
               (static_cast<unsigned char>(label[static_cast<std::size_t>(cut)]) & 0xC0) == 0x80)
            --cut;
        const std::string candidate = label.substr(0, static_cast<std::size_t>(cut)) + dots;
        if (text_width(candidate, face, px) <= max_width)
        {
            best = candidate;
            lo = mid;
        }
        else
            hi = mid - 1;
    }
    return best.empty() ? dots : best;
}

std::string wrap_fit(const std::string &label, font::Face face, int px, float max_width,
                     int max_lines) noexcept
{
    // One line when it fits.
    if (text_width(label, face, px) <= max_width)
        return label;
    std::string out;
    std::string line;
    int lines = 1;
    std::size_t at = 0;
    while (at < label.size())
    {
        std::size_t space = label.find(' ', at);
        if (space == std::string::npos)
            space = label.size();
        const std::string word = label.substr(at, space - at);
        at = space + 1;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (text_width(candidate, face, px) <= max_width || line.empty())
        {
            line = candidate;
            continue;
        }
        if (lines == max_lines)
        {
            out += ellipsize(line + " " + word, face, px, max_width);
            return out;
        }
        out += line + "\n";
        ++lines;
        line = word;
    }
    out += line;
    return out;
}

void pill(screen::Canvas &canvas, int x, int y, int w, int h, const std::string &label,
          screen::Color background, screen::Color label_colour, bool focused, int px) noexcept
{
    const int radius = h / 2;
    canvas.round_rect(x, y, w, h, radius, background);
    if (focused)
        canvas.round_frame(x, y, w, h, radius, 3, rgb(0x53, 0xfc, 0x18));
    const float width = text_width(label, font::Face::medium, px);
    const float baseline = static_cast<float>(y) + h / 2.0f + px * 0.36f;
    text(canvas, x + static_cast<int>((w - width) / 2.0f), static_cast<int>(baseline), label,
         font::Face::medium, px, label_colour);
}

void card_frame(screen::Canvas &canvas, const Item &item, bool focused, int radius) noexcept
{
    canvas.round_rect(item.x, item.y, item.w, item.h, radius, rgb(0x15, 0x1a, 0x1c));
    if (focused)
    {
        canvas.round_rect(item.x, item.y, item.w, item.h, radius, rgb(0x1f, 0x2a, 0x1c));
        canvas.round_frame(item.x, item.y, item.w, item.h, radius, 4, rgb(0x53, 0xfc, 0x18));
    }
}

void thumbnail(screen::Canvas &canvas, int x, int y, int w, int h, const std::string &url,
               const std::string &label, screen::Color tint) noexcept
{
    const starter::image::Image *picture = imgs::get(url);
    if (picture && picture->loaded())
    {
        canvas.image(x, y, w, h, *picture);
        return;
    }
    // A placeholder in the app's own colours: the first letter of the label on
    // a soft tint, so a slow connection still shows what is where.
    canvas.rect(x, y, w, h, tint);
    const std::string initial = label.empty() ? "?" : label.substr(0, 1);
    const int px = h / 3 < 96 ? h / 3 : 96;
    const float width = text_width(initial, font::Face::bold, px);
    canvas.text(static_cast<float>(x) + (w - width) / 2.0f,
                static_cast<float>(y) + h / 2.0f + px * 0.36f, initial, font::Face::bold, px,
                rgb(0x53, 0xfc, 0x18), 90);
}

void avatar(screen::Canvas &canvas, int x, int y, int size, const std::string &url,
            const std::string &name) noexcept
{
    const starter::image::Image *picture = imgs::get(url);
    if (picture && picture->loaded())
    {
        // Square pictures, rounded to a circle by drawing over the corners.
        canvas.image(x, y, size, size, *picture);
        return;
    }
    canvas.circle(static_cast<float>(x) + size / 2.0f, static_cast<float>(y) + size / 2.0f,
                  size / 2.0f, rgb(0x2a, 0x3a, 0x25));
    const std::string initial = name.empty() ? "?" : name.substr(0, 1);
    const int px = size / 2;
    const float width = text_width(initial, font::Face::bold, px);
    canvas.text(static_cast<float>(x) + (size - width) / 2.0f,
                static_cast<float>(y) + size / 2.0f + px * 0.36f, initial, font::Face::bold, px,
                rgb(0x53, 0xfc, 0x18));
}

void progress_bar(screen::Canvas &canvas, int x, int y, int w, float fraction) noexcept
{
    if (fraction <= 0)
        return;
    if (fraction > 1)
        fraction = 1;
    const int filled = static_cast<int>(w * fraction);
    canvas.rect(x, y, filled, 6, rgb(0x53, 0xfc, 0x18));
}

void badge(screen::Canvas &canvas, int x, int y, const std::string &label, screen::Color background,
           screen::Color label_colour) noexcept
{
    const float width = text_width(label, font::Face::bold, 20, 0.06f) + 24;
    canvas.round_rect(x, y, static_cast<int>(width), 34, 8, background);
    text(canvas, x + 12, y + 25, label, font::Face::bold, 20, label_colour, 0.06f);
}

void spinner(screen::Canvas &canvas, int cx, int cy, int radius, float phase) noexcept
{
    canvas.ring(static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(radius), 8,
                rgb(0x2a, 0x32, 0x36));
    const float angle = phase * 6.2831853f;
    canvas.circle(static_cast<float>(cx) + std::cos(angle) * radius,
                  static_cast<float>(cy) + std::sin(angle) * radius, 8, rgb(0x53, 0xfc, 0x18));
}

void heading(screen::Canvas &canvas, int x, int y, const std::string &label) noexcept
{
    text(canvas, x, y + 34, label, font::Face::bold, 34, rgb(0xee, 0xf1, 0xf2));
}

/* Moving the focus: among the items in the pressed direction, the nearest one
   wins; horizontally, items on the same row win over items further off;
   vertically, the nearest row wins and then the item closest in that row.
   (The same idea as the TV app's remote navigation.) */
int move_focus(const Scene &scene, int from, int direction) noexcept
{
    if (scene.items.empty())
        return -1;
    if (from < 0 || from >= static_cast<int>(scene.items.size()))
    {
        for (int i = 0; i < static_cast<int>(scene.items.size()); ++i)
            if (scene.items[static_cast<std::size_t>(i)].focusable)
                return i;
        return -1;
    }
    // Coordinates as drawn: the top bar doesn't scroll.
    auto top = [&scene](const Item &item) {
        return item.fixed ? item.y : item.y - scene.scroll;
    };
    const Item &current = scene.items[static_cast<std::size_t>(from)];
    const int cy = top(current) + current.h / 2;
    const int cx = current.x + current.w / 2;

    int best = -1;
    long long best_main = 0, best_cross = 0;
    bool have_row = false, have_column = false;

    for (int i = 0; i < static_cast<int>(scene.items.size()); ++i)
    {
        if (i == from)
            continue;
        const Item &other = scene.items[static_cast<std::size_t>(i)];
        if (!other.focusable)
            continue;
        if (other.kind > item_topbar && current.kind < item_topbar &&
            current.kind == kNone)
            continue;
        const int oy = top(other);
        long long main = 0, cross = 0;
        bool same_row = false, same_column = false;
        switch (direction)
        {
        case 0: // left
            if (other.x + other.w > current.x + 4)
                continue;
            main = current.x - (other.x + other.w);
            cross = std::llabs((oy + other.h / 2) - cy);
            same_row = oy < top(current) + current.h - 4 && oy + other.h > top(current) + 4;
            break;
        case 1: // right
            if (other.x < current.x + current.w - 4)
                continue;
            main = other.x - (current.x + current.w);
            cross = std::llabs((oy + other.h / 2) - cy);
            same_row = oy < top(current) + current.h - 4 && oy + other.h > top(current) + 4;
            break;
        case 2: // up
            if (oy + other.h > top(current) + 4)
                continue;
            main = top(current) - (oy + other.h);
            cross = std::llabs(other.x + other.w / 2 - cx);
            // From a wide item (the search box), go to the leftmost one below/above.
            if (current.w > other.w * 3 / 2)
                cross = std::llabs(other.x - current.x);
            same_column = other.x < current.x + current.w - 4 &&
                          other.x + other.w > current.x + 4;
            break;
        default: // down
            if (oy < top(current) + current.h - 4)
                continue;
            main = oy - (top(current) + current.h);
            cross = std::llabs(other.x + other.w / 2 - cx);
            if (current.w > other.w * 3 / 2)
                cross = std::llabs(other.x - current.x);
            same_column = other.x < current.x + current.w - 4 &&
                          other.x + other.w > current.x + 4;
            break;
        }
        if (main < 0)
            main = 0;
        // Prefer the same row / column: that's where the eye expects to land.
        const bool prefer = (direction == 0 || direction == 1) ? same_row : same_column;
        if (prefer && !(have_row && !have_column))
        {
            // First preferred candidate: take it and only compare preferred ones.
            if (!have_row || (direction == 0 || direction == 1))
            {
                have_row = true;
                best = i;
                best_main = main;
                best_cross = cross;
                continue;
            }
        }
        if (have_row && !prefer && (direction == 0 || direction == 1))
            continue;
        const long long score = main + cross * 5 / 2;
        if (best < 0 || score < best_main + best_cross * 5 / 2)
        {
            best = i;
            best_main = main;
            best_cross = cross;
        }
    }
    return best;
}

void keep_in_view(Scene &scene) noexcept
{
    if (scene.focus < 0 || scene.focus >= static_cast<int>(scene.items.size()))
        return;
    const Item &item = scene.items[static_cast<std::size_t>(scene.focus)];
    if (item.fixed)
        return;
    constexpr int view_top = 130;
    constexpr int view_bottom = 1010; // leave room for the hint line
    constexpr int pad = 40;
    if (item.y - scene.scroll < view_top + pad)
        scene.scroll = item.y - view_top - pad;
    else if (item.y + item.h - scene.scroll > view_bottom - pad)
        scene.scroll = item.y + item.h - view_bottom + pad;
    const int max_scroll = scene.content_h > view_bottom - view_top
                               ? scene.content_h - (view_bottom - view_top) + 80
                               : 0;
    if (scene.scroll > max_scroll)
        scene.scroll = max_scroll;
    if (scene.scroll < 0)
        scene.scroll = 0;
}

} // namespace ui
} // namespace lktv
