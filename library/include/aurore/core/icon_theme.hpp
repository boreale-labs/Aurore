// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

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
     * The SVG of a logical icon in a theme: the path of the first file found,
     * "" when the theme lacks it. Adwaita's are in `symbolic/<category>/`,
     * Breeze's in `<category>/<size>/` (the sizes tried: 22, 24, 16).
     */
    std::string find(const std::vector<std::string>& dirs, std::string_view id, std::string_view logical, Entry* entryOut = nullptr);
} // namespace icon_theme

} // namespace aurore
