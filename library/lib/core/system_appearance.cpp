// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <cctype>
#include <aurore/core/system_appearance.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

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
        return "";
    return "gnome";
}

} // namespace aurore
