// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/icon_provider.hpp>

#include <algorithm>
#include <cstdint>

namespace aurore
{
namespace icon_provider
{
    namespace
    {
        // A logical icon: its code point in Material Icons and in the Segoe
        // icon fonts (Fluent keeps MDL2's code points). Numbers only.
        struct Icon
        {
            std::string_view name;
            char32_t material;
            char32_t segoe;
        };

        constexpr Icon ICONS[] = {
            { "home", 0xE88A, 0xE80F },
            { "settings", 0xE8B8, 0xE713 },
            { "search", 0xE8B6, 0xE721 },
            { "close", 0xE5CD, 0xE711 },
            { "check", 0xE5CA, 0xE73E },
            { "arrow_back", 0xE5C4, 0xE72B },
            { "arrow_forward", 0xE5C8, 0xE72A },
            { "more_horiz", 0xE5D3, 0xE712 },
            { "more_vert", 0xE5D4, 0xE712 },
            { "add", 0xE145, 0xE710 },
            { "remove", 0xE15B, 0xE738 },
            { "delete", 0xE872, 0xE74D },
            { "edit", 0xE3C9, 0xE70F },
            { "info", 0xE88E, 0xE946 },
            { "warning", 0xE002, 0xE7BA },
            { "error", 0xE000, 0xEA39 },
            { "help", 0xE887, 0xE897 },
            { "refresh", 0xE5D5, 0xE72C },
            { "sync", 0xE627, 0xE895 },
            { "menu", 0xE5D2, 0xE700 },
            { "star", 0xE838, 0xE734 },
            { "folder", 0xE2C7, 0xE8B7 },
            { "file_download", 0xE2C4, 0xE896 },
            { "file_upload", 0xE2C6, 0xE898 },
            { "share", 0xE80D, 0xE72D },
            { "lock", 0xE897, 0xE72E },
            { "wifi", 0xE63E, 0xE701 },
            { "play_arrow", 0xE037, 0xE768 },
            { "pause", 0xE034, 0xE769 },
            { "stop", 0xE047, 0xE71A },
            { "content_copy", 0xE14D, 0xE8C8 },
            { "save", 0xE161, 0xE74E },
            { "mail", 0xE158, 0xE715 },
            { "event", 0xE878, 0xE787 },
            { "person", 0xE7FD, 0xE77B },
            { "link", 0xE157, 0xE71B },
            { "filter_list", 0xE152, 0xE71C },
            { "sort", 0xE164, 0xE8CB },
            { "expand_more", 0xE5CF, 0xE70D },
            { "expand_less", 0xE5CE, 0xE70E },
            { "chevron_right", 0xE5CC, 0xE76C },
            { "chevron_left", 0xE5CB, 0xE76B },
            { "photo_camera", 0xE412, 0xE722 },
            { "print", 0xE8AD, 0xE749 },
            { "zoom_in", 0xE8FF, 0xE8A3 },
            { "volume_up", 0xE050, 0xE767 },
            { "volume_off", 0xE04F, 0xE74F },
            { "language", 0xE894, 0xE774 },
            { "power_settings_new", 0xE8AC, 0xE7E8 },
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

    std::string glyph(std::string_view provider, std::string_view name)
    {
        const Icon* icon = byName(name);
        if (!icon)
            return {};
        if (provider == "material")
            return utf8(icon->material);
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
