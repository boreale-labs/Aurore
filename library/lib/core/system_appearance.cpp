// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <cctype>
#include <aurore/core/system_appearance.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace aurore
{

namespace
{
    struct Rgb
    {
        float r, g, b;
    };

    Rgb unpack(uint32_t rgb)
    {
        return { ((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f };
    }

    uint32_t pack(Rgb c)
    {
        auto byte = [](float v)
        { return (uint32_t)std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f); };
        return (byte(c.r) << 16) | (byte(c.g) << 8) | byte(c.b);
    }

    float channel(float c)
    {
        return c <= 0.03928f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    float luminance(uint32_t rgb)
    {
        Rgb c = unpack(rgb);
        return 0.2126f * channel(c.r) + 0.7152f * channel(c.g) + 0.0722f * channel(c.b);
    }

    float contrast(uint32_t a, uint32_t b)
    {
        float la = luminance(a), lb = luminance(b);
        return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
    }

    Rgb mix(Rgb from, Rgb to, float t)
    {
        return { from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t, from.b + (to.b - from.b) * t };
    }
}

std::optional<uint32_t> accentFromPortal(double red, double green, double blue)
{
    for (double v : { red, green, blue })
        if (!(v >= 0.0 && v <= 1.0)) // false for NaN too
            return std::nullopt;
    return pack({ (float)red, (float)green, (float)blue });
}

std::optional<uint32_t> accentFromWindows(uint32_t abgr)
{
    uint32_t r = abgr & 0xFF, g = (abgr >> 8) & 0xFF, b = (abgr >> 16) & 0xFF;
    return (r << 16) | (g << 8) | b;
}

std::optional<uint32_t> accentFromMacIndex(int index)
{
    switch (index)
    {
        case -1:
            return 0x989898; // graphite
        case 0:
            return 0xFF5257; // red
        case 1:
            return 0xF7821B; // orange
        case 2:
            return 0xFFC600; // yellow
        case 3:
            return 0x62BA46; // green
        case 4:
            return 0x007AFF; // blue
        case 5:
            return 0xA550A7; // purple
        case 6:
            return 0xF74F9E; // pink
        default:
            return std::nullopt;
    }
}

std::optional<uint32_t> accentFromAndroid(uint32_t argb)
{
    if ((argb >> 24) == 0)
        return std::nullopt;
    return argb & 0xFFFFFF;
}

std::optional<uint32_t> accentFromCss(std::string_view text)
{
    std::string clean;
    for (char c : text)
        clean += (c == '\t' || c == '\n' || c == '\r') ? ' ' : (char)std::tolower((unsigned char)c);
    size_t first = clean.find_first_not_of(' ');
    if (first == std::string::npos)
        return std::nullopt;
    clean = clean.substr(first, clean.find_last_not_of(' ') - first + 1);

    auto hex = [](char c) -> int
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    if (clean[0] == '#')
    {
        std::string digits = clean.substr(1);
        if (digits.size() != 3 && digits.size() != 6)
            return std::nullopt;
        uint32_t value = 0;
        for (char c : digits)
        {
            int d = hex(c);
            if (d < 0)
                return std::nullopt;
            value = digits.size() == 3 ? (value << 8) | (uint32_t)(d * 17) : (value << 4) | (uint32_t)d;
        }
        return value;
    }
    if (clean.rfind("rgb(", 0) == 0 && clean.back() == ')')
    {
        // "r, g, b" or "r g b": runs of spaces and commas are one separator
        std::string inside = clean.substr(4, clean.size() - 5);
        std::vector<uint32_t> parts;
        size_t i = 0;
        while (i < inside.size())
        {
            if (inside[i] == ' ' || inside[i] == ',')
            {
                i++;
                continue;
            }
            size_t end         = inside.find_first_of(" ,", i);
            std::string number = inside.substr(i, end == std::string::npos ? std::string::npos : end - i);
            if (number.size() > 3 || number.find_first_not_of("0123456789") != std::string::npos)
                return std::nullopt;
            uint32_t v = (uint32_t)std::stoul(number);
            if (v > 255 || parts.size() == 3)
                return std::nullopt;
            parts.push_back(v);
            i = end == std::string::npos ? inside.size() : end;
        }
        if (parts.size() != 3)
            return std::nullopt;
        return (parts[0] << 16) | (parts[1] << 8) | parts[2];
    }
    return std::nullopt;
}

uint32_t accentWithContrast(uint32_t accent, uint32_t background, float minimum)
{
    if (contrast(accent, background) >= minimum)
        return accent;
    // Away from the background: toward white on a dark one, black on a light one
    Rgb target = luminance(background) < 0.4f ? Rgb { 1, 1, 1 } : Rgb { 0, 0, 0 };
    Rgb from   = unpack(accent);
    for (int step = 1; step <= 20; step++)
    {
        uint32_t candidate = pack(mix(from, target, step / 20.0f));
        if (contrast(candidate, background) >= minimum)
            return candidate;
    }
    return pack(target);
}

float motionScaleFromWindows(bool animationsOn)
{
    return animationsOn ? 1.0f : 0.0f;
}

float motionScaleFromReduceMotion(bool reduce)
{
    return reduce ? 0.0f : 1.0f;
}

std::optional<float> motionScaleFromAndroid(float animatorDurationScale)
{
    if (!std::isfinite(animatorDurationScale) || animatorDurationScale < 0.0f || animatorDurationScale > 10.0f)
        return std::nullopt;
    return animatorDurationScale;
}

// A number of the `[KDE]` group of `kdeglobals`, nothing when it is absent or
// not one from `low` to `high`
static std::optional<float> numberFromKdeglobals(std::string_view text, std::string_view key, float low, float high)
{
    bool inKde = false;
    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t eol            = text.find('\n', pos);
        std::string_view line = text.substr(pos, eol == std::string_view::npos ? std::string_view::npos : eol - pos);
        pos                   = eol == std::string_view::npos ? text.size() + 1 : eol + 1;
        while (!line.empty() && std::isspace((unsigned char)line.back()))
            line.remove_suffix(1);
        if (!line.empty() && line.front() == '[')
        {
            inKde = line == "[KDE]";
            continue;
        }
        if (!inKde || line.substr(0, key.size()) != key)
            continue;
        std::string value(line.substr(key.size()));
        char* end = nullptr;
        float f   = std::strtof(value.c_str(), &end);
        if (value.empty() || *end != '\0' || !std::isfinite(f) || f < low || f > high)
            return std::nullopt;
        return f;
    }
    return std::nullopt;
}

std::optional<float> motionScaleFromKdeglobals(std::string_view text)
{
    return numberFromKdeglobals(text, "AnimationDurationFactor=", 0.0f, 10.0f);
}

std::optional<float> wheelLinesFromWindows(uint32_t lines)
{
    if (lines == 0xFFFFFFFFu)
        return 0.0f;
    if (lines == 0 || lines > 100)
        return std::nullopt;
    return (float)lines;
}

std::optional<float> wheelLinesFromKdeglobals(std::string_view text)
{
    return numberFromKdeglobals(text, "WheelScrollLines=", 1.0f, 100.0f);
}

std::string colorText(uint32_t rgb)
{
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "#%06x", (unsigned)(rgb & 0xFFFFFF));
    return buffer;
}

std::string accentThemeText(uint32_t lightAccent, uint32_t darkAccent)
{
    return "schema = 1\nname = System accent\n[light]\naccent = " + colorText(lightAccent) + "\n[dark]\naccent = " + colorText(darkAccent)
        + "\n";
}

std::string desktopProfileFor(std::string_view os, std::string_view xdgCurrentDesktop)
{
    if (os == "windows")
        return "windows";
    if (os == "macos")
        return "macos";
    if (os != "linux")
        return "";
    std::string desktop;
    for (char c : xdgCurrentDesktop)
        desktop.push_back((char)std::tolower((unsigned char)c));
    if (desktop.find("kde") != std::string::npos || desktop.find("plasma") != std::string::npos)
        return "kde";
    return "gnome";
}

} // namespace aurore
