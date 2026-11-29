/*
 * Light Kick TV for PS5 - the card shapes the screens share: a stream, a past
 * broadcast, a clip and a game banner, drawn the way the TV app draws them.
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "app.hpp"
#include "kick.hpp"

namespace lktv::cards
{
// A live stream: 16:9 picture, LIVE badge, viewers, title and category.
void stream(screen::Canvas &canvas, const Item &item, const kick::Stream &stream, bool focused) noexcept;

// A past broadcast: picture, duration, NEW / WATCHED marks, progress, title and age.
void vod(screen::Canvas &canvas, const Item &item, const kick::Vod &vod, bool focused, bool is_watched,
         float progress) noexcept;

// A clip: picture, duration, views, title.
void clip(screen::Canvas &canvas, const Item &item, const kick::Clip &clip, bool focused) noexcept;

// A game / category: portrait banner, name and viewers.
void category(screen::Canvas &canvas, const Item &item, const kick::Category &category,
              bool focused) noexcept;

// The row of "Continue watching": the same card as a broadcast, with how far in.
void resume(screen::Canvas &canvas, const Item &item, const store::Continue &entry, bool focused,
            float progress) noexcept;

// "1.2K viewers", "3 days ago" and the other short texts under a title.
[[nodiscard]] std::string when(const std::string &iso) noexcept;
} // namespace lktv::cards
