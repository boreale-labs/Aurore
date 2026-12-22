// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/**
 * Icon providers: what a profile's `[providers] icons = ...` list asks the
 * system for, in order of preference (docs/profiles.md, docs/icons.md).
 * An icon is a logical name ("settings", "more_vert"...), the Material
 * Icons names; each provider is a font whose glyphs sit at its own code
 * points. Plain code, no window: tests/host/icon_provider_tests.cpp covers it.
 *
 * Nothing proprietary is stored here but code points (numbers, not artwork):
 * the Segoe fonts are read from the system at run time, never bundled. The
 * `material-symbols` and `phosphor` fonts are free ones, cut down to these
 * icons (tools/gen/make_icon_fonts.py) and bundled in resources/iconfont. The
 * `adwaita` and `breeze` providers are SVG themes read from the system
 * (icon_theme.hpp), not fonts: they have no glyph here.
 */
namespace icon_provider
{
    /// The ids this version knows
    inline constexpr std::string_view KNOWN[] = {
        "material", // the bundled Material Icons (Apache 2.0): always there
        "segoe-fluent", // Segoe Fluent Icons, Windows 11 (SegoeIcons.ttf), read from the system
        "segoe-mdl2", // Segoe MDL2 Assets, Windows 10 (segmdl2.ttf), read from the system
        "material-symbols", // Material Symbols Outlined (Apache 2.0), the icons of Android's Material 3: bundled
        "phosphor", // Phosphor Regular (MIT), a free set close to Apple's SF Symbols: bundled
        "adwaita", // GNOME's Adwaita symbolic icons (SVG), read from the system's icon folders (Linux)
        "breeze", // KDE's Breeze icons (SVG), read from the system's icon folders (Linux)
    };

    bool isKnown(std::string_view id);

    /**
     * The ids to try on a platform, in order: unknown ids dropped (named in
     * `unknown`), repeats dropped, ids that cannot exist on the platform
     * dropped ("windows" only for the Segoe ones, "linux" for the icon themes). `material` is always the
     * last resort, added when the list does not end with it.
     */
    std::vector<std::string> expand(const std::vector<std::string>& choices, std::string_view platform,
        std::vector<std::string>* unknown = nullptr);

    /// The font file name on Windows' Fonts folder for a provider ("" for `material`)
    std::string_view windowsFontFile(std::string_view id);

    /// An SVG icon theme read from the system (icon_theme.hpp), not a font
    bool isTheme(std::string_view id);

    /**
     * The logical name of an icon given as a Material code point ("\uE8B8") or
     * as a name ("settings"); "" for anything else (other text, a glyph the
     * table does not know).
     */
    std::string logicalName(std::string_view text);

    /// The logical names of the table, in its order
    std::vector<std::string> names();

    /// The path, under the resources, of the font a provider ships with ("" for the others)
    std::string_view bundledFontFile(std::string_view id);

    /// The glyph (UTF-8) of a logical name in a provider; empty when the provider has none for it
    std::string glyph(std::string_view provider, std::string_view name);

    /**
     * Text meant for the Material font ("\uE5D4", or a logical name such as
     * "more_vert") as the active provider draws it. A text that is neither
     * one Material glyph nor a known name comes back unchanged. With the
     * `material` provider active the glyph is returned as is.
     */
    std::string translate(std::string_view provider, std::string_view text);

    /// The provider whose font draws the icons now ("material" until a platform loads another)
    const std::string& active();
    /// The name of the font (the stash's) that holds the active provider's glyphs
    const std::string& activeFont();
    void setActive(const std::string& id, const std::string& fontName);
} // namespace icon_provider

} // namespace aurore
