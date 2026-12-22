// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace aurore
{

/**
 * Dynamic colour: the tonal palettes a platform derives from one colour
 * (Material You on Android 12 and later, written from the published
 * algorithm of Material's colour utilities: the CAM16 colour appearance model
 * and the HCT space, hue, chroma, tone) and the accent shades Windows gives.
 * Colours are 0xRRGGBB. No window needed: covered by `ctest -R host_dynamic_color`.
 */

/// A colour in HCT: the CAM16 hue (0-360) and chroma, the CIE L* as tone (0-100).
struct Hct
{
    double hue    = 0;
    double chroma = 0;
    double tone   = 0;
};

/// The HCT of an sRGB colour.
Hct hctFromRgb(uint32_t rgb);

/// The sRGB colour nearest to (hue, chroma, tone) that is inside the gamut:
/// the tone and the hue are kept, the chroma gives way.
uint32_t rgbFromHct(double hue, double chroma, double tone);

/// One hue and one chroma, every tone of it.
class TonalPalette
{
  public:
    TonalPalette(double hue, double chroma)
        : hue(hue)
        , chroma(chroma)
    {
    }

    /// The colour at `tone` (0 black, 100 white)
    uint32_t tone(double tone) const { return rgbFromHct(this->hue, this->chroma, tone); }

    double hue, chroma;
};

/// The palettes of a seed colour as Android 12 builds them: accent 1 (the
/// seed's hue, at least chroma 48), accent 2 (chroma 16), neutral 1 (4) and neutral 2 (8).
struct CorePalette
{
    explicit CorePalette(uint32_t seed);

    TonalPalette accent1, accent2, neutral1, neutral2;
};

/// The colours a theme takes from a palette, for one variant (Material 3's
/// roles: primary tone 40 / 80, background 98 / 6, surface 94 / 12, on-surface 10 / 90…).
struct DynamicScheme
{
    uint32_t primary, onPrimary, primaryContainer, onPrimaryContainer;
    uint32_t secondary, onSecondary, secondaryContainer, onSecondaryContainer;
    uint32_t background, surface, surfaceHighest, onSurface; ///< `surface` is Material's surfaceContainer
    uint32_t onSurfaceVariant, outline, outlineVariant;
    uint32_t inverseSurface, inverseOnSurface, inversePrimary;
    uint32_t error, errorContainer; ///< the same whatever the seed
};

DynamicScheme dynamicScheme(const CorePalette& palette, bool dark);

/// Material 3's own scheme, without a seed (androidx, ColorLightTokens and
/// ColorDarkTokens): its published values, which the palettes of its purple only come near.
const DynamicScheme& baselineScheme(bool dark);

/// The `[light]` or `[dark]` of a theme file for a scheme: every key where
/// Material has a role, so that nothing of the colours under it is left.
std::string schemeThemeText(const DynamicScheme& scheme, bool dark);

/// A theme file's text (docs/themes.md) for `seed`: the colours of both
/// variants, from its palettes.
std::string dynamicThemeText(uint32_t seed);

/// The accent where nothing is filled with it (a text, a focus ring), as
/// libadwaita makes it: at an OKLab lightness of 0.5 at most on a light page,
/// 0.85 at least on a dark one (`--standalone-color-oklab`).
uint32_t standaloneAccent(uint32_t rgb, bool dark);

/// Windows' accent palette (the registry's `AccentPalette` value, under Explorer's Accent key)
/// (32 bytes: eight RGBA colours): the accent's seven shades the system uses,
/// light 3, 2, 1, the accent, dark 1, 2, 3.
struct AccentShades
{
    std::array<uint32_t, 7> colors; ///< light3, light2, light1, base, dark1, dark2, dark3

    /// What Fluent fills with: dark 1 on a light background, light 2 on a dark one
    uint32_t fill(bool dark) const { return dark ? this->colors[1] : this->colors[4]; }
};

/// Nothing when the value is not 32 bytes or a shade is fully transparent.
std::optional<AccentShades> accentShadesFromWindows(const uint8_t* bytes, size_t size);

} // namespace aurore
