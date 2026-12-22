// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>

#include <algorithm>
#include <cstdint>

namespace aurore
{
namespace icon_provider
{
    namespace
    {
        // A logical icon: its code point in Material Icons (Material Symbols
        // keeps them), in the Segoe icon fonts (Fluent keeps MDL2's code
        // points) and in Phosphor. Numbers only.
        struct Icon
        {
            std::string_view name;
            char32_t material;
            char32_t segoe;
            char32_t phosphor;
        };

        constexpr Icon ICONS[] = {
            { "home", 0xE88A, 0xE80F, 0xE2C2 },
            { "settings", 0xE8B8, 0xE713, 0xE270 },
            { "search", 0xE8B6, 0xE721, 0xE30C },
            { "close", 0xE5CD, 0xE711, 0xE4F6 },
            { "check", 0xE5CA, 0xE73E, 0xE182 },
            { "arrow_back", 0xE5C4, 0xE72B, 0xE058 },
            { "arrow_forward", 0xE5C8, 0xE72A, 0xE06C },
            { "more_horiz", 0xE5D3, 0xE712, 0xE1FE },
            { "more_vert", 0xE5D4, 0xE712, 0xE208 },
            { "add", 0xE145, 0xE710, 0xE3D4 },
            { "remove", 0xE15B, 0xE738, 0xE32A },
            { "delete", 0xE872, 0xE74D, 0xE4A6 },
            { "edit", 0xE3C9, 0xE70F, 0xE3B4 },
            { "info", 0xE88E, 0xE946, 0xE2CE },
            { "warning", 0xE002, 0xE7BA, 0xE4E0 },
            { "error", 0xE000, 0xEA39, 0xE4E2 },
            { "help", 0xE887, 0xE897, 0xE3E8 },
            { "refresh", 0xE5D5, 0xE72C, 0xE036 },
            { "sync", 0xE627, 0xE895, 0xE094 },
            { "menu", 0xE5D2, 0xE700, 0xE2F0 },
            { "star", 0xE838, 0xE734, 0xE46A },
            { "folder", 0xE2C7, 0xE8B7, 0xE24A },
            { "file_download", 0xE2C4, 0xE896, 0xE20C },
            { "file_upload", 0xE2C6, 0xE898, 0xE4C0 },
            { "share", 0xE80D, 0xE72D, 0xEAF0 },
            { "lock", 0xE897, 0xE72E, 0xE2FA },
            { "wifi", 0xE63E, 0xE701, 0xE4EA },
            { "play_arrow", 0xE037, 0xE768, 0xE3D0 },
            { "pause", 0xE034, 0xE769, 0xE39E },
            { "stop", 0xE047, 0xE71A, 0xE46C },
            { "content_copy", 0xE14D, 0xE8C8, 0xE1CA },
            { "save", 0xE161, 0xE74E, 0xE248 },
            { "mail", 0xE158, 0xE715, 0xE218 },
            { "event", 0xE878, 0xE787, 0xE10A },
            { "person", 0xE7FD, 0xE77B, 0xE4C2 },
            { "link", 0xE157, 0xE71B, 0xE2E2 },
            { "filter_list", 0xE152, 0xE71C, 0xE266 },
            { "sort", 0xE164, 0xE8CB, 0xE098 },
            { "expand_more", 0xE5CF, 0xE70D, 0xE136 },
            { "expand_less", 0xE5CE, 0xE70E, 0xE13C },
            { "chevron_right", 0xE5CC, 0xE76C, 0xE13A },
            { "chevron_left", 0xE5CB, 0xE76B, 0xE138 },
            { "photo_camera", 0xE412, 0xE722, 0xE10E },
            { "print", 0xE8AD, 0xE749, 0xE3DC },
            { "zoom_in", 0xE8FF, 0xE8A3, 0xE310 },
            { "volume_up", 0xE050, 0xE767, 0xE44A },
            { "volume_off", 0xE04F, 0xE74F, 0xE45A },
            { "language", 0xE894, 0xE774, 0xE288 },
            { "power_settings_new", 0xE8AC, 0xE7E8, 0xE3DA },
        };

        std::string utf8(char32_t cp)
        {
            std::string out;
            if (cp < 0x80)
                out += (char)cp;
            else if (cp < 0x800)
            {
                out += (char)(0xC0 | (cp >> 6));
                out += (char)(0x80 | (cp & 0x3F));
            }
            else if (cp < 0x10000)
            {
                out += (char)(0xE0 | (cp >> 12));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            }
            else
            {
                out += (char)(0xF0 | (cp >> 18));
                out += (char)(0x80 | ((cp >> 12) & 0x3F));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            }
            return out;
        }

        // The one code point of a UTF-8 text, 0 when it holds none or several
        char32_t singleCodePoint(std::string_view s)
        {
            if (s.empty())
                return 0;
            auto b0  = (unsigned char)s[0];
            size_t n = b0 < 0x80 ? 1 : (b0 >> 5) == 0x6 ? 2
                : (b0 >> 4) == 0xE                      ? 3
                : (b0 >> 3) == 0x1E                     ? 4
                                                        : 0;
            if (n == 0 || s.size() != n)
                return 0;
            char32_t cp = n == 1 ? b0 : n == 2 ? (b0 & 0x1F)
                : n == 3                       ? (b0 & 0x0F)
                                               : (b0 & 0x07);
            for (size_t i = 1; i < n; i++)
            {
                auto b = (unsigned char)s[i];
                if ((b & 0xC0) != 0x80)
                    return 0;
                cp = (cp << 6) | (b & 0x3F);
            }
            return cp;
        }

        const Icon* byName(std::string_view name)
        {
            for (const auto& i : ICONS)
                if (i.name == name)
                    return &i;
            return nullptr;
        }

        const Icon* byMaterial(char32_t cp)
        {
            for (const auto& i : ICONS)
                if (i.material == cp)
                    return &i; // the first of the icons that share a code point
            return nullptr;
        }

        bool isSegoe(std::string_view id)
        {
            return id == "segoe-fluent" || id == "segoe-mdl2";
        }

        // The providers whose font ships with Aurore (resources/iconfont)
        constexpr std::string_view BUNDLED_FILES[][2] = {
            { "material-symbols", "iconfont/material-symbols.ttf" },
            { "phosphor", "iconfont/phosphor.ttf" },
        };

        std::string activeId   = "material";
        std::string activeName = "material";
    } // namespace

    bool isKnown(std::string_view id)
    {
        return std::find(std::begin(KNOWN), std::end(KNOWN), id) != std::end(KNOWN);
    }

    std::vector<std::string> expand(const std::vector<std::string>& choices, std::string_view platform, std::vector<std::string>* unknown)
    {
        std::vector<std::string> out;
        for (const auto& id : choices)
        {
            if (!isKnown(id))
            {
                if (unknown)
                    unknown->push_back(id);
                continue;
            }
            if (isSegoe(id) && platform != "windows")
                continue;
            if (icon_theme::isTheme(id) && platform != "linux")
                continue;
            if (std::find(out.begin(), out.end(), id) == out.end())
                out.push_back(id);
        }
        if (std::find(out.begin(), out.end(), "material") == out.end())
            out.push_back("material");
        return out;
    }

    std::string_view windowsFontFile(std::string_view id)
    {
        if (id == "segoe-fluent")
            return "SegoeIcons.ttf";
        if (id == "segoe-mdl2")
            return "segmdl2.ttf";
        return {};
    }

    bool isTheme(std::string_view id)
    {
        return icon_theme::isTheme(id);
    }

    std::string logicalName(std::string_view text)
    {
        const Icon* icon = nullptr;
        if (char32_t cp = singleCodePoint(text); cp >= 0xE000 && cp <= 0xF8FF)
            icon = byMaterial(cp);
        else if (!text.empty() && text.front() >= 'a' && text.front() <= 'z')
            icon = byName(text);
        return icon ? std::string(icon->name) : std::string();
    }

    std::vector<std::string> names()
    {
        std::vector<std::string> out;
        for (const auto& icon : ICONS)
            out.emplace_back(icon.name);
        return out;
    }

    std::string_view bundledFontFile(std::string_view id)
    {
        for (const auto& b : BUNDLED_FILES)
            if (b[0] == id)
                return b[1];
        return {};
    }

    std::string glyph(std::string_view provider, std::string_view name)
    {
        const Icon* icon = byName(name);
        if (!icon)
            return {};
        if (provider == "material" || provider == "material-symbols")
            return utf8(icon->material);
        if (provider == "phosphor")
            return utf8(icon->phosphor);
        if (isSegoe(provider))
            return utf8(icon->segoe);
        return {};
    }

    std::string translate(std::string_view provider, std::string_view text)
    {
        if (text.empty())
            return std::string();
        const Icon* icon = nullptr;
        if (char32_t cp = singleCodePoint(text); cp >= 0xE000 && cp <= 0xF8FF)
            icon = byMaterial(cp);
        else if (!text.empty() && text.front() >= 'a' && text.front() <= 'z')
            icon = byName(text);
        if (!icon)
            return std::string(text);
        std::string out = glyph(provider, icon->name);
        return out.empty() ? std::string(text) : out;
    }

    const std::string& active()
    {
        return activeId;
    }

    const std::string& activeFont()
    {
        return activeName;
    }

    void setActive(const std::string& id, const std::string& fontName)
    {
        activeId   = id;
        activeName = fontName;
    }
} // namespace icon_provider
} // namespace aurore
