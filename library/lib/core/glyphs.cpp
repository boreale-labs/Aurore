// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/glyphs.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>

namespace aurore
{

const char* glyphSetName(GlyphSet set)
{
    switch (set)
    {
        case GlyphSet::PLAYSTATION:
            return "playstation";
        case GlyphSet::XBOX:
            return "xbox";
        case GlyphSet::KEYBOARD:
            return "keyboard";
        default:
            return "nintendo";
    }
}

std::optional<GlyphSet> glyphSetFromName(std::string_view name)
{
    if (name == "nintendo")
        return GlyphSet::NINTENDO;
    if (name == "playstation")
        return GlyphSet::PLAYSTATION;
    if (name == "xbox")
        return GlyphSet::XBOX;
    if (name == "keyboard")
        return GlyphSet::KEYBOARD;
    return std::nullopt;
}

GlyphSet glyphSetFromControllerName(std::string_view name)
{
    std::string lower(name);
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c)
        { return static_cast<char>(std::tolower(c)); });
    auto has = [&](const char* part)
    { return lower.find(part) != std::string::npos; };

    if (has("playstation") || has("dualshock") || has("dualsense") || has("ps5") || has("ps4") || has("ps3") || has("sony"))
        return GlyphSet::PLAYSTATION;
    if (has("nintendo") || has("joy-con") || has("joycon") || has("switch"))
        return GlyphSet::NINTENDO;
    return GlyphSet::XBOX;
}

// The Switch font's code point of each button, then each set's offset from it
// (tools/gen/make_fonts.py: SET_OFFSETS).
static int baseCodePoint(ControllerButton button)
{
    switch (button)
    {
        case BUTTON_A:
            return 0xE0E0;
        case BUTTON_B:
            return 0xE0E1;
        case BUTTON_X:
            return 0xE0E2;
        case BUTTON_Y:
            return 0xE0E3;
        case BUTTON_LSB:
            return 0xE104;
        case BUTTON_RSB:
            return 0xE105;
        case BUTTON_LT:
            return 0xE0E6;
        case BUTTON_RT:
            return 0xE0E7;
        case BUTTON_LB:
            return 0xE0E4;
        case BUTTON_RB:
            return 0xE0E5;
        case BUTTON_START:
            return 0xE0EF;
        case BUTTON_BACK:
            return 0xE0F0;
        case BUTTON_LEFT:
            return 0xE0ED;
        case BUTTON_UP:
            return 0xE0EB;
        case BUTTON_RIGHT:
            return 0xE0EE;
        case BUTTON_DOWN:
            return 0xE0EC;
        default:
            return 0xE152;
    }
}

// Does `set` draw `code` (a Switch code point) with a glyph of its own?
static bool overrides(GlyphSet set, int code)
{
    switch (set)
    {
        case GlyphSet::PLAYSTATION:
            return (code >= 0xE0E0 && code <= 0xE0E7) || code == 0xE0EF || code == 0xE0F0 || code == 0xE104 || code == 0xE105;
        case GlyphSet::XBOX:
            return (code >= 0xE0E0 && code <= 0xE0E7) || code == 0xE0EF || code == 0xE0F0;
        case GlyphSet::KEYBOARD:
            return (code >= 0xE0E0 && code <= 0xE0E5) || (code >= 0xE0EB && code <= 0xE0EF) || code == 0xE0F0;
        default:
            return false;
    }
}

static int setOffset(GlyphSet set)
{
    switch (set)
    {
        case GlyphSet::PLAYSTATION:
            return 0x200;
        case GlyphSet::XBOX:
            return 0x400;
        case GlyphSet::KEYBOARD:
            return 0x600;
        default:
            return 0;
    }
}

static std::string utf8(int code)
{
    std::string out;
    out += static_cast<char>(0xE0 | (code >> 12));
    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (code & 0x3F));
    return out;
}

std::string glyphFor(GlyphSet set, ControllerButton button)
{
    int code = baseCodePoint(button);
    if (overrides(set, code))
        code += setOffset(set);
    return utf8(code);
}

} // namespace aurore
