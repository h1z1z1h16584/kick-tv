/*
 * Light Kick TV for PS5 - the JSON reader. SPDX-License-Identifier: MIT
 */

#include "json.hpp"

#include <cmath>
#include <cstdlib>

namespace json
{
namespace
{
// Deep enough for Kick's answers, shallow enough that a broken file can't run
// the stack out.
constexpr int max_depth = 64;

struct Parser
{
    std::string_view text;
    std::size_t at = 0;
    bool ok = true;

    void skip_space() noexcept
    {
        while (at < text.size())
        {
            const char c = text[at];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                ++at;
            else
                break;
        }
    }

    bool literal(std::string_view word) noexcept
    {
        if (text.size() - at < word.size() || text.substr(at, word.size()) != word)
            return false;
        at += word.size();
        return true;
    }

    void append_utf8(std::string &out, unsigned code) noexcept
    {
        if (code < 0x80)
            out.push_back(static_cast<char>(code));
        else if (code < 0x800)
        {
            out.push_back(static_cast<char>(0xC0 | (code >> 6)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
        else if (code < 0x10000)
        {
            out.push_back(static_cast<char>(0xE0 | (code >> 12)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
        else
        {
            out.push_back(static_cast<char>(0xF0 | (code >> 18)));
            out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
    }

    unsigned hex4() noexcept
    {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i)
        {
            if (at >= text.size())
            {
                ok = false;
                return 0;
            }
            const char c = text[at++];
            value <<= 4;
            if (c >= '0' && c <= '9')
                value |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f')
                value |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                value |= static_cast<unsigned>(c - 'A' + 10);
            else
                ok = false;
        }
        return value;
    }

    bool string(std::string &out) noexcept
    {
        if (at >= text.size() || text[at] != '"')
            return false;
        ++at;
        out.clear();
        while (at < text.size())
        {
            const char c = text[at++];
            if (c == '"')
                return true;
            if (c != '\\')
            {
                out.push_back(c);
                continue;
            }
            if (at >= text.size())
                return false;
            const char esc = text[at++];
            switch (esc)
            {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u':
            {
                unsigned code = hex4();
                if (!ok)
                    return false;
                if (code >= 0xD800 && code < 0xDC00 && at + 1 < text.size() && text[at] == '\\' &&
                    text[at + 1] == 'u')
                {
                    at += 2;
                    const unsigned low = hex4();
                    if (!ok)
                        return false;
                    if (low >= 0xDC00 && low < 0xE000)
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    else
                        append_utf8(out, 0xFFFD);
                }
                append_utf8(out, code);
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    bool value(Value &out, int depth) noexcept
    {
        if (depth > max_depth)
            return false;
        skip_space();
        if (at >= text.size())
            return false;
        const char c = text[at];
        if (c == '{')
        {
            ++at;
            out.type = Type::object;
            skip_space();
            if (at < text.size() && text[at] == '}')
            {
                ++at;
                return true;
            }
            while (true)
            {
                skip_space();
                std::string key;
                if (!string(key))
                    return false;
                skip_space();
                if (at >= text.size() || text[at] != ':')
                    return false;
                ++at;
                out.members.emplace_back(std::move(key), Value{});
                if (!value(out.members.back().second, depth + 1))
                    return false;
                skip_space();
                if (at >= text.size())
                    return false;
                if (text[at] == ',')
                {
                    ++at;
                    continue;
                }
                if (text[at] == '}')
                {
                    ++at;
                    return true;
                }
                return false;
            }
        }
        if (c == '[')
        {
            ++at;
            out.type = Type::array;
            skip_space();
            if (at < text.size() && text[at] == ']')
            {
                ++at;
                return true;
            }
            while (true)
            {
                out.items.emplace_back();
                if (!value(out.items.back(), depth + 1))
                    return false;
                skip_space();
                if (at >= text.size())
                    return false;
                if (text[at] == ',')
                {
                    ++at;
                    continue;
                }
                if (text[at] == ']')
                {
                    ++at;
                    return true;
                }
                return false;
            }
        }
        if (c == '"')
        {
            out.type = Type::string;
            return string(out.text);
        }
        if (literal("true"))
        {
            out.type = Type::boolean;
            out.boolean_value = true;
            return true;
        }
        if (literal("false"))
        {
            out.type = Type::boolean;
            out.boolean_value = false;
            return true;
        }
        if (literal("null"))
        {
            out.type = Type::null;
            return true;
        }
        // A number. strtod needs a terminated string, so copy the run.
        const std::size_t start = at;
        if (at < text.size() && (text[at] == '-' || text[at] == '+'))
            ++at;
        while (at < text.size())
        {
            const char d = text[at];
            if ((d >= '0' && d <= '9') || d == '.' || d == 'e' || d == 'E' || d == '+' || d == '-')
                ++at;
            else
                break;
        }
        if (at == start)
            return false;
        char buffer[48];
        const std::size_t length = at - start < sizeof buffer - 1 ? at - start : sizeof buffer - 1;
        for (std::size_t i = 0; i < length; ++i)
            buffer[i] = text[start + i];
        buffer[length] = '\0';
        out.type = Type::number;
        out.number_value = std::strtod(buffer, nullptr);
        return true;
    }
};
} // namespace

const Value *Value::get(std::string_view key) const noexcept
{
    if (type != Type::object)
        return nullptr;
    for (const auto &member : members)
        if (member.first == key)
            return &member.second;
    return nullptr;
}

const Value *Value::at(std::size_t index) const noexcept
{
    return type == Type::array && index < items.size() ? &items[index] : nullptr;
}

std::string_view Value::string_or(std::string_view fallback) const noexcept
{
    return type == Type::string ? std::string_view(text) : fallback;
}

double Value::number_or(double fallback) const noexcept
{
    return type == Type::number ? number_value : fallback;
}

long long Value::integer_or(long long fallback) const noexcept
{
    return type == Type::number ? to_integer(number_value) : fallback;
}

bool Value::bool_or(bool fallback) const noexcept
{
    return type == Type::boolean ? boolean_value : fallback;
}

long long to_integer(double value) noexcept
{
    if (!std::isfinite(value))
        return 0;
    return static_cast<long long>(value < 0 ? value - 0.5 : value + 0.5);
}

bool parse(std::string_view text, Value &out) noexcept
{
    out = Value{};
    Parser parser{text, 0, true};
    if (!parser.value(out, 0))
    {
        out = Value{};
        return false;
    }
    parser.skip_space();
    return parser.at >= text.size();
}

} // namespace json
