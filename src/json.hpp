/*
 * Light Kick TV for PS5 - a small JSON reader for Kick's API answers.
 * Recursive descent, no allocation beyond the values themselves, no exceptions
 * (the app is built with -fno-exceptions). SPDX-License-Identifier: MIT
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace json
{
enum class Type
{
    null,
    boolean,
    number,
    string,
    array,
    object,
};

struct Value
{
    Type type = Type::null;
    bool boolean_value = false;
    double number_value = 0;
    std::string text;
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> members;

    [[nodiscard]] bool is_null() const noexcept { return type == Type::null; }
    [[nodiscard]] bool is_object() const noexcept { return type == Type::object; }
    [[nodiscard]] bool is_array() const noexcept { return type == Type::array; }
    [[nodiscard]] std::size_t size() const noexcept
    {
        return type == Type::array ? items.size() : type == Type::object ? members.size() : 0;
    }

    // nullptr when this isn't an object with that key.
    [[nodiscard]] const Value *get(std::string_view key) const noexcept;
    [[nodiscard]] const Value *at(std::size_t index) const noexcept;

    // "" / 0 / false when the value is something else.
    [[nodiscard]] std::string_view string_or(std::string_view fallback = {}) const noexcept;
    [[nodiscard]] double number_or(double fallback = 0) const noexcept;
    [[nodiscard]] long long integer_or(long long fallback = 0) const noexcept;
    [[nodiscard]] bool bool_or(bool fallback = false) const noexcept;
};

// Reads text (UTF-8). False when it isn't JSON; out is then empty.
bool parse(std::string_view text, Value &out) noexcept;

// A number as an integer, rounding like Kick's counts need (never negative here).
[[nodiscard]] long long to_integer(double value) noexcept;

} // namespace json
