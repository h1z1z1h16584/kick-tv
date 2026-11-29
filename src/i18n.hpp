/*
 * Light Kick TV for PS5 - the interface texts, in the same languages as the TV
 * app. The table is generated from app/js/i18n.js (ps5/tools/gen_strings.py),
 * so a text fixed there is fixed here too.
 *
 * Arabic is left out of the picker: its script needs an Arabic font and
 * shaping, neither of which this build carries yet, so it would draw as
 * missing glyphs. SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>
#include <vector>

namespace i18n
{
struct Language
{
    const char *code;
    const char *name; // in its own language, as the TV app shows it
};

// The languages the app can show, in the TV app's order.
[[nodiscard]] const std::vector<Language> &languages() noexcept;

[[nodiscard]] bool supported(const std::string &code) noexcept;

// The chosen language; falls back to the console's when it is one of ours,
// otherwise English (loaded once at startup).
void set(const std::string &code) noexcept;
[[nodiscard]] const std::string &current() noexcept;

// A text by key, with {name} placeholders filled in when given.
[[nodiscard]] std::string t(const char *key) noexcept;
[[nodiscard]] std::string t(const char *key, const char *name1, const std::string &value1) noexcept;
[[nodiscard]] std::string t(const char *key, const char *name1, const std::string &value1,
                            const char *name2, const std::string &value2) noexcept;
} // namespace i18n
