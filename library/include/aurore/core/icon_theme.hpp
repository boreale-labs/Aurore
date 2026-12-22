// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The icon themes of the Linux desktops are read from the system, as SVG
// files, never bundled: GNOME's Adwaita (symbolic icons) and KDE's Breeze.
// Only Linux has them (not Android, which defines __linux__ too).
#if defined(__linux__) && !defined(ANDROID)
#define AURORE_ICON_THEMES 1
#endif

namespace aurore
{

/**
 * Looking icons up in a freedesktop icon theme (its folder layout, the part
 * that matters here): `<dir>/<theme>/...`. Plain
 * code, no window: tests/host/icon_theme_tests.cpp covers it with a theme
 * written in a temporary folder.
 */
namespace icon_theme
{
    /// The ids of the theme providers (`[providers] icons`)
    bool isTheme(std::string_view id);

    /// The theme's folder name ("Adwaita" for `adwaita`, "breeze" for `breeze`)
    std::string_view folder(std::string_view id);

    /// What a logical icon is called in a theme, and how to turn it: "" when the theme has no name for it
    struct Entry
    {
        std::string file; ///< the file name, without ".svg"
        float rotate = 0; ///< a turn to draw it with, in degrees
    };
    Entry entry(std::string_view id, std::string_view logical);

    /**
     * The folders the themes are searched in, in order: `$XDG_DATA_HOME/icons`
     * (`~/.local/share/icons`), `~/.icons`, then each of `$XDG_DATA_DIRS`
     * (`/usr/local/share:/usr/share`) followed by "/icons". Arguments are the
     * environment's values (empty when unset), so a test can give its own.
     */
    std::vector<std::string> searchDirs(const std::string& dataHome, const std::string& dataDirs, const std::string& home);
    /// The same, from the process's environment
    std::vector<std::string> searchDirs();

    /// Is the theme in one of the folders (its folder exists)?
    bool available(const std::vector<std::string>& dirs, std::string_view id);

    /**
     * The `key` of the `[group]` of an ini file's text (kdeglobals, GTK's
     * settings.ini, an index.theme); "" when it is absent.
     */
    std::string iniValue(std::string_view text, std::string_view group, std::string_view key);

    /**
     * The theme folders an icon is looked up in, in order: the user's theme
     * (`userTheme`, "" when the desktop names none), what it inherits from
     * (`Inherits` of its index.theme, depth first), then the provider's stock
     * theme (Adwaita or Breeze), which has every icon of the table.
     */
    std::vector<std::string> chain(const std::vector<std::string>& dirs, std::string_view id, const std::string& userTheme);

    /// The side an icon is drawn at in a box of `size`: Breeze's icons only come in
    /// the sizes of Kirigami's `roundedIconSize` (16, 22, 32, 48), Adwaita's symbolic ones in any
    float drawnSize(std::string_view id, float size);

    /**
     * The SVG files of a logical icon, best first: for each theme of `themes`
     * (chain()), the folders of its index.theme by their distance to `size`,
     * as the freedesktop icon theme specification says; for Breeze as KDE does:
     * a larger drawing before a smaller one, those of denser screens last.
     */
    std::vector<std::string> find(const std::vector<std::string>& dirs, const std::vector<std::string>& themes,
        std::string_view id, std::string_view logical, float size, Entry* entryOut = nullptr);

    /// What a part of an icon is painted with: a colour of the interface, by its name in the theme
    enum class Ink
    {
        TEXT, ///< the colour of the text beside it
        BACKGROUND,
        HIGHLIGHT, ///< the accent
        HIGHLIGHTED_TEXT, ///< the text on the accent
        POSITIVE,
        NEUTRAL,
        NEGATIVE,
        OWN, ///< the colour written in the file
    };

    /**
     * An icon's SVG with the colours its style sheet gives by class
     * (Breeze's `ColorScheme-NegativeText`, GTK's `error`...) written as marker
     * colours an SVG parser without style sheets keeps, for inkOf() to read back.
     */
    std::string markInks(std::string_view svg, std::string_view id);

    /// The ink of a colour (0xRRGGBB) parsed from markInks()'s text. A symbolic
    /// icon (Adwaita) has no colour of its own: what is not marked is TEXT.
    Ink inkOf(uint32_t rgb, std::string_view id);

    /// The colour (0xRRGGBB) of POSITIVE, NEUTRAL and NEGATIVE: libadwaita's
    /// success, warning and error, Breeze's PositiveText, NeutralText and NegativeText
    uint32_t inkColor(Ink ink, std::string_view id, bool dark);
} // namespace icon_theme

} // namespace aurore
