// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// emoji — telling the emoji in a text, written as such or as GitHub's
// shortcodes (":robot:", emoji_codes.hpp): the console's shared font draws none
// of them, so what shows them draws a picture (resources/img/emoji/<name>.png,
// view/emoji_label.hpp) or drops them.
// An emoji is named after its code points in lowercase hex joined by a dash:
// "1f680" for 🚀, "1f1eb-1f1f7" for 🇫🇷, "1f468-200d-1f4bb" for 👨‍💻; without the
// variation selector and the skin tone, which change nothing to the picture
// shown. Header-only, plain C++.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <string_view>

#include <aurore/cadran/util/emoji_codes.hpp>
#include <aurore/cadran/util/utf8.hpp>

namespace emoji
{

/// The joiner, the variation selectors and the keycap mark: they only go with
/// the emoji before them.
inline bool is_modifier(uint32_t cp)
{
    return cp == 0x200D || (cp >= 0xFE00 && cp <= 0xFE0F) || cp == 0x20E3;
}

/// Pictographs, dingbats and the modifiers that go with them.
inline bool is_emoji(uint32_t cp)
{
    return cp >= 0x1F000 || (cp >= 0x2600 && cp <= 0x27BF) || (cp >= 0x2B00 && cp <= 0x2BFF) || (cp >= 0x231A && cp <= 0x231B) || (cp >= 0x23E9 && cp <= 0x23FA) || // ⌚ ⏱ ⏳ …
        is_modifier(cp);
}

/// An emoji found in a text: its length in bytes and its name; 0 and "": none.
struct Found
{
    size_t length = 0;
    std::string icon;
};

/// At most this many code points make one emoji (a family of four is 7, a
/// region's flag 7): what follows is another one.
constexpr int MAX_POINTS = 10;

/// The emoji written at `s[at]`, all its code points with it: a flag's two
/// letters, a keycap (1️⃣), what joiners hold together. A sign that is text
/// unless followed by U+FE0F (▶️, ℹ️, ©️) is one only then.
inline Found sequence_at(const std::string& s, size_t at)
{
    const auto read = [&s](size_t i, uint32_t* cp) -> size_t
    {
        *cp = 0;
        return i < s.size() ? utf8::decode_loose(s, i, cp) : 0;
    };
    const auto flag_letter = [](uint32_t cp)
    { return cp >= 0x1F1E6 && cp <= 0x1F1FF; };
    const auto tone = [](uint32_t cp)
    { return cp >= 0x1F3FB && cp <= 0x1F3FF; };

    Found found;
    const auto name = [&found](uint32_t cp)
    {
        char hex[12];
        std::snprintf(hex, sizeof hex, "%s%x", found.icon.empty() ? "" : "-", (unsigned)cp);
        found.icon += hex;
    };

    uint32_t cp = 0, next = 0;
    size_t i       = at;
    const size_t n = read(i, &cp);
    if (!n)
        return {};
    i += n;
    size_t m = read(i, &next);

    // 1️⃣ : a digit, "#" or "*", the selector (or not), the keycap mark.
    if ((cp >= '0' && cp <= '9') || cp == '#' || cp == '*')
    {
        if (next == 0xFE0F)
        {
            i += m;
            m = read(i, &next);
        }
        if (next != 0x20E3)
            return {};
        name(cp);
        name(next);
        found.length = i + m - at;
        return found;
    }

    const bool sign = (cp == 0xA9 || cp == 0xAE || (cp >= 0x2000 && cp < 0x3300)) && next == 0xFE0F;
    if (is_modifier(cp) || (!is_emoji(cp) && !sign))
        return {};
    name(cp);
    if (flag_letter(cp))
    {
        if (flag_letter(next))
        {
            name(next);
            i += m;
        }
        found.length = i - at;
        return found;
    }
    for (int points = 1; m && points < MAX_POINTS; points++, m = read(i, &next))
    {
        if (next == 0x200D)
        {
            uint32_t joined = 0;
            const size_t k  = read(i + m, &joined);
            if (!k || is_modifier(joined) || (!is_emoji(joined) && (joined < 0x2190 || joined >= 0x3300))) // ♂ ♀ ⚕ ➡ ↔ ↕ …
                break;
            name(next);
            name(joined);
            i += m + k;
            points++;
        }
        else if (next >= 0xE0020 && next <= 0xE007F) // 🏴󠁧󠁢󠁳󠁣󠁴󠁿 : the region's letters
        {
            name(next);
            i += m;
        }
        else if (is_modifier(next) || tone(next))
            i += m;
        else
            break;
    }
    found.length = i - at;
    return found;
}

/// The shortcode at `s[at]` (":robot:"), when it is one of GitHub's and stands
/// on its own: "12:30:45", "std::top::x" and "a:x:b" are text. `after`: where
/// the emoji before it ended, for one right after another (":bug::fire:").
inline Found code_at(const std::string& s, size_t at, size_t after = std::string::npos)
{
    constexpr size_t LONGEST = 40;
    const auto word          = [](char c)
    { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    if (at >= s.size() || s[at] != ':' || (at > 0 && at != after && (word(s[at - 1]) || s[at - 1] == ':')))
        return {};
    size_t end = at + 1;
    while (end < s.size() && end - at <= LONGEST && (word(s[end]) || s[end] == '_' || s[end] == '+' || s[end] == '-'))
        end++;
    if (end >= s.size() || s[end] != ':' || end == at + 1 || (end + 1 < s.size() && word(s[end + 1])))
        return {};
    const std::string_view name = std::string_view(s).substr(at + 1, end - at - 1);
    const Code* code            = std::lower_bound(std::begin(CODES), std::end(CODES), name, [](const Code& c, std::string_view v)
                   { return c.name < v; });
    if (code == std::end(CODES) || name != code->name)
        return {};
    return { end + 1 - at, code->icon };
}

/// The emoji at `s[at]`, written as such or as a shortcode.
inline Found at(const std::string& s, size_t at, size_t after = std::string::npos)
{
    return at < s.size() && s[at] == ':' ? code_at(s, at, after) : sequence_at(s, at);
}

/// The name of the emoji at `s[at]`: "1f680" for "🚀 Features" and for
/// ":rocket: Features". Empty when there is none there (a modifier alone is none).
inline std::string icon_at(const std::string& s, size_t at = 0)
{
    return emoji::at(s, at).icon;
}

/// The emoji `icon` names, as text: "🚀" for "1f680".
inline std::string text_of(const std::string& icon)
{
    std::string out;
    uint32_t cp = 0;
    for (size_t i = 0; i < icon.size();)
    {
        char* end = nullptr;
        cp        = (uint32_t)std::strtoul(icon.c_str() + i, &end, 16);
        utf8::append(out, cp);
        i = (size_t)(end - icon.c_str()) + 1;
    }
    if (!icon.empty() && !icon.contains('-') && !is_emoji(cp))
        utf8::append(out, 0xFE0F); // "ℹ" alone is text
    return out;
}

/// `s` without its emoji nor its shortcodes, those inside `code` aside (valid
/// UTF-8 expected: see utf8::decode_loose). A keycap leaves its digit, a sign
/// that is also text stays ("▶️" → "▶"). `codes` false: the emoji alone.
inline std::string drop(const std::string& s, bool codes = true)
{
    std::string out;
    size_t code_end = 0; // the end of the `code` being read
    size_t after    = std::string::npos;
    for (size_t i = 0; i < s.size();)
    {
        if (codes && s[i] == '`' && i >= code_end)
        {
            const size_t ticks = std::min(s.find_first_not_of('`', i), s.size()) - i;
            const size_t close = s.find(std::string(ticks, '`'), i + ticks);
            if (close != std::string::npos)
                code_end = close + ticks;
            out.append(s, i, ticks);
            i += ticks;
            continue;
        }
        const bool colon  = s[i] == ':';
        const Found found = !colon ? sequence_at(s, i) : codes && i >= code_end ? code_at(s, i, after)
                                                                                : Found {};
        uint32_t cp       = 0;
        const size_t n    = utf8::decode_loose(s, i, &cp);
        if (!is_emoji(cp) && !(colon && found.length))
            out.append(s, i, n);
        i += found.length ? found.length : n;
        after = found.length ? i : std::string::npos;
    }
    return out;
}

} // namespace emoji
