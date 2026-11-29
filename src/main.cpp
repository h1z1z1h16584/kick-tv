/*
 * Light Kick TV for PS5 - where the app starts on the console.
 * SPDX-License-Identifier: MIT
 */

#include "app.hpp"
#include "font.hpp"
#include "pad.hpp"
#include "paths.hpp"
#include "screen.hpp"

int main()
{
    // The fonts travel inside the app: /app0/assets/fonts.
    if (!starter::font::load(LKT_FONTS))
        starter::screen::notify("Light Kick TV: the app's fonts are missing");
    (void)starter::pad::init();
    lktv::startup();
    // About 60 calls a second; draws when update() says something changed.
    // Never returns: the console closes the app when you leave it.
    starter::screen::run(lktv::update, lktv::draw);
}
