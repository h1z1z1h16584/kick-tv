/*
 * Light Kick TV for PS5 - interface texts. SPDX-License-Identifier: MIT
 */

#include "i18n.hpp"

#include <cstring>

namespace i18n
{
namespace
{
#include "strings.inc"

std::string g_language = "en";

int language_row(const std::string &code) noexcept
{
    for (int i = 0; i < kLangCount; ++i)
        if (code == kLangCodes[i])
            return i;
    return -1;
}

int key_index(const char *key) noexcept
{
    for (int i = 0; i < kKeyCount; ++i)
        if (std::strcmp(kKeys[i], key) == 0)
            return i;
    return -1;
}

void replace(std::string &text, const char *name, const std::string &value) noexcept
{
    const std::string placeholder = std::string("{") + name + "}";
    std::size_t at = 0;
    while ((at = text.find(placeholder, at)) != std::string::npos)
    {
        text.replace(at, placeholder.size(), value);
        at += value.size();
    }
}
} // namespace

const std::vector<Language> &languages() noexcept
{
    // The TV app's order and names, without Arabic (see i18n.hpp).
    static const std::vector<Language> list = {
        {"tr", "Türkçe"},   {"en", "English"}, {"es", "Español"},   {"pt", "Português"},
        {"de", "Deutsch"},  {"fr", "Français"}, {"ru", "Русский"},  {"pl", "Polski"},
        {"it", "Italiano"},
    };
    return list;
}

bool supported(const std::string &code) noexcept
{
    return language_row(code) >= 0;
}

void set(const std::string &code) noexcept
{
    if (supported(code))
        g_language = code;
}

const std::string &current() noexcept
{
    return g_language;
}

std::string t(const char *key) noexcept
{
    const int index = key_index(key);
    if (index < 0)
        return std::string(key);
    const int row = language_row(g_language);
    const char *value = row >= 0 ? kValues[row][index] : nullptr;
    if (!value)
        value = kValues[language_row("en")][index];
    return value ? std::string(value) : std::string(key);
}

std::string t(const char *key, const char *name1, const std::string &value1) noexcept
{
    std::string text = t(key);
    replace(text, name1, value1);
    return text;
}

std::string t(const char *key, const char *name1, const std::string &value1, const char *name2,
              const std::string &value2) noexcept
{
    std::string text = t(key);
    replace(text, name1, value1);
    replace(text, name2, value2);
    return text;
}

} // namespace i18n
