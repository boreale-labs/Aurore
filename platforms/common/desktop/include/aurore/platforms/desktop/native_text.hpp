// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nanovg.h>

namespace aurore
{

/**
 * Text drawn by the system's own rasterizer, for a profile whose
 * `[providers] rasterizer` asks for `system` (docs/fonts.md): DirectWrite on
 * Windows, FreeType with the user's settings on Linux (AURORE_FREETYPE builds).
 * It draws the glyphs of nanovg's atlas; the rest (layout, fallbacks, blending)
 * stays nanovg's. Needs nanovg.h alone: tests/native_text_tests.cpp runs it
 * without a window.
 */
namespace native_text
{
    enum class Hinting
    {
        NONE,
        SLIGHT,
        MEDIUM,
        FULL,
    };

    /// How the user wants text drawn (Linux: Windows' settings are read by DirectWrite)
    struct Settings
    {
        bool antialias  = true;
        Hinting hinting = Hinting::SLIGHT;
        bool autohint   = false;
        bool likeQt     = false; ///< glyphs placed as Qt does, not as GTK (KDE)

        bool operator==(const Settings&) const = default;
    };

    /// fontconfig's settings for the user's sans-serif; the defaults above without it
    Settings systemSettings();

    /**
     * GNOME's settings over `settings`. `rendering` is its `font-rendering` (GNOME 47 on):
     * "automatic" is GTK's own choice, light hinting in gray, and the two others, its
     * `font-hinting` and `font-antialiasing`, count only without it. "" (or a value of a
     * later version) changes nothing.
     */
    Settings withGnome(Settings settings, std::string_view rendering, std::string_view hinting, std::string_view antialiasing);

    /// The rasterizer of this build ("DirectWrite", "FreeType"), nullptr when it has none
    const char* name();

    struct Font
    {
        const unsigned char* data    = nullptr; ///< read in place: it must outlive the rasterizer
        size_t size                  = 0;
        int face                     = 0; ///< in a collection
        int weight                   = 400; ///< of a variable font's `wght` axis, clamped to it
        Settings settings            = {};
        std::function<float()> scale = {}; ///< pixels per design pixel, for a font with optical sizes; 1 when empty
    };

    /// Whether a profile's `[providers] rasterizer` list asks for the system's before Aurore's own (`aurore`)
    bool wanted(const std::vector<std::string>& choices);

    /**
     * A rasterizer for nvgSetFontRasterizer(), which then owns it. Nothing, and
     * the reason in `why`, when the system cannot draw this font.
     */
    std::optional<NVGfontRasterizer> create(const Font& font, std::string* why = nullptr);

    /**
     * The coverage DirectWrite blends grayscale text with, from the raw one: more
     * contrast for dark text than for light text, then the correction of a 1.8 gamma.
     * `contrast` is the user's (1 by default), `tone` the text's luminance.
     */
    float directWriteCoverage(float coverage, float contrast, float tone);
} // namespace native_text

} // namespace aurore
