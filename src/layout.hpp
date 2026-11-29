/*
 * Light Kick TV for PS5 - the measurements, taken from the TV app's stylesheet
 * (app/css/style.css) so both apps look like the same product: 80 px margins,
 * a 130 px top bar, 410 px stream cards in four columns, 263 px category
 * banners in six. SPDX-License-Identifier: MIT
 */

#pragma once

namespace layout
{
constexpr int margin = 80;
constexpr int topbar = 130;

// Stream / broadcast / clip cards: 16:9 thumbnail and two lines of title.
constexpr int card_w = 410;
constexpr int card_thumb_h = 223;
constexpr int card_body_h = 132;
constexpr int card_h = card_thumb_h + card_body_h; // 355
constexpr int card_step = 440;                     // 410 wide + 30 gap
constexpr int per_row = 4;

// Games / categories: portrait banners.
constexpr int cat_w = 263;
constexpr int cat_thumb_h = 350;
constexpr int cat_body_h = 104;
constexpr int cat_h = cat_thumb_h + cat_body_h;
constexpr int cat_step = 293;
constexpr int cat_per_row = 6;

// Channel chips (recently watched, recent searches).
constexpr int chip_h = 84;

constexpr int view_top = topbar;
constexpr int view_bottom = 1014;

constexpr int col_x(int column) noexcept { return margin + column * card_step; }
constexpr int cat_x(int column) noexcept { return margin + column * cat_step; }
constexpr int width() noexcept { return 1920 - 2 * margin; }
} // namespace layout
