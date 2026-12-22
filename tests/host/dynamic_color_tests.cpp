// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/dynamic_color.hpp: HCT against the values Material's
// colour utilities publish, the palettes of a seed (the baseline purple),
// the gamut, the theme text, and Windows' accent palette.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include "check.h"

#include <aurore/core/dynamic_color.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/core/system_appearance.hpp>

using namespace aurore;

static bool near(double a, double b, double eps)
{
    return std::fabs(a - b) <= eps;
}

// Each channel within `tolerance` of the other colour's
static bool closeRgb(uint32_t a, uint32_t b, int tolerance)
{
    for (int shift : { 16, 8, 0 })
        if (std::abs((int)((a >> shift) & 0xFF) - (int)((b >> shift) & 0xFF)) > tolerance)
            return false;
    return true;
}

static void test_hct_of_primaries()
{
    // The published HCT of sRGB's primaries
    Hct red = hctFromRgb(0xFF0000);
    CHECK(near(red.hue, 27.4, 0.2) && near(red.chroma, 113.4, 0.5) && near(red.tone, 53.2, 0.2));
    Hct blue = hctFromRgb(0x0000FF);
    CHECK(near(blue.hue, 282.8, 0.2) && near(blue.chroma, 87.2, 0.5) && near(blue.tone, 32.3, 0.2));
    Hct green = hctFromRgb(0x00FF00);
    CHECK(near(green.hue, 142.1, 0.2) && near(green.chroma, 108.4, 0.5) && near(green.tone, 87.7, 0.2));
    Hct white = hctFromRgb(0xFFFFFF);
    CHECK(near(white.tone, 100, 0.1) && white.chroma < 3);
    Hct black = hctFromRgb(0x000000);
    CHECK(near(black.tone, 0, 0.1));
}

static void test_round_trip()
{
    for (uint32_t color : { 0x4285F4u, 0xD0BCFFu, 0xFF0000u, 0x808090u, 0xE8B84Au, 0x0B3D2Eu })
    {
        Hct hct = hctFromRgb(color);
        CHECK(closeRgb(rgbFromHct(hct.hue, hct.chroma, hct.tone), color, 2));
    }
}

static void test_gamut_and_tone()
{
    // More chroma than the gamut has: the tone and the hue stay
    uint32_t vivid = rgbFromHct(300, 200, 80);
    Hct hct        = hctFromRgb(vivid);
    CHECK(near(hct.tone, 80, 1.0));
    CHECK(near(hct.hue, 300, 3.0));
    CHECK(hct.chroma < 200);
    // No chroma, or an extreme tone: a grey, black or white
    CHECK(rgbFromHct(120, 0, 50) == rgbFromHct(10, 0, 50));
    CHECK(rgbFromHct(120, 40, 0) == 0x000000u);
    CHECK(rgbFromHct(120, 40, 100) == 0xFFFFFFu);
    // The hue wraps
    CHECK(rgbFromHct(-60, 40, 50) == rgbFromHct(300, 40, 50));
}

static void test_core_palette()
{
    // Material 3's baseline purple: its seed is its primary at tone 40
    CorePalette purple(0x6750A4);
    CHECK(closeRgb(purple.accent1.tone(40), 0x6750A4, 1));
    CHECK(closeRgb(purple.accent1.tone(80), 0xD0BCFF, 2));
    CHECK(closeRgb(purple.accent1.tone(90), 0xEADDFF, 2));
    CHECK(purple.accent1.tone(0) == 0x000000u);
    CHECK(purple.accent1.tone(100) == 0xFFFFFFu);
    // Accent 1 has at least 48 of chroma, even from a grey seed; the neutrals stay quiet
    CorePalette grey(0x808080);
    CHECK(grey.accent1.chroma >= 48);
    CHECK(hctFromRgb(grey.neutral1.tone(50)).chroma < 8);
}

static void test_scheme()
{
    CorePalette palette(0x6750A4);
    DynamicScheme light = dynamicScheme(palette, false);
    DynamicScheme dark  = dynamicScheme(palette, true);
    CHECK(hctFromRgb(light.background).tone > hctFromRgb(light.surface).tone);
    CHECK(hctFromRgb(dark.background).tone < hctFromRgb(dark.surface).tone);
    CHECK(hctFromRgb(light.primary).tone < 50 && hctFromRgb(dark.primary).tone > 50);
    // The roles read on each other (WCAG 4.5:1 is 3:1 and more on a tone gap of 50)
    CHECK(hctFromRgb(light.onSurface).tone < 15 && hctFromRgb(dark.onSurface).tone > 85);

    std::string text = dynamicThemeText(0x6750A4);
    CHECK(text.find("schema = 1") == 0);
    CHECK(text.find("[light]\naccent = " + colorText(light.primary)) != std::string::npos);
    CHECK(text.find("[dark]\naccent = " + colorText(dark.primary)) != std::string::npos);
    CHECK(text.find("background = " + colorText(dark.background)) != std::string::npos);
    CHECK(text.find("text = " + colorText(light.onSurface)) != std::string::npos);
}

// The Android profile is written from Material's own scheme, and the system's colours rewrite every key of it
static void test_android_profile()
{
    ProfileRegistry registry;
    for (std::string_view text : builtinProfileTexts())
        registry.addText(text);
    const Profile android     = registry.resolve("android");
    const std::string dynamic = dynamicThemeText(0x00696D);
    const size_t night        = dynamic.find("[dark]");
    for (const bool dark : { false, true })
    {
        const auto& colors     = dark ? android.dark : android.light;
        const std::string text = schemeThemeText(baselineScheme(dark), dark);
        const std::string own  = dark ? dynamic.substr(night) : dynamic.substr(0, night);
        CHECK(colors.size() > 40);
        CHECK((size_t)std::count(text.begin(), text.end(), '\n') == colors.size() + 1);
        for (const auto& [key, value] : colors)
        {
            CHECK(text.find("\n" + key + " = " + value + "\n") != std::string::npos);
            CHECK(own.find("\n" + key + " = ") != std::string::npos);
        }
        // Its palettes come near the published values, but for the most colourful tones
        const DynamicScheme made = dynamicScheme(CorePalette(0x6750A4), dark);
        CHECK(closeRgb(made.surface, baselineScheme(dark).surface, 6));
        CHECK(closeRgb(made.secondaryContainer, baselineScheme(dark).secondaryContainer, 4));
        CHECK(closeRgb(made.outlineVariant, baselineScheme(dark).outlineVariant, 4));
    }
}

static void test_windows_shades()
{
    // Light 3 .. dark 3, then the eighth colour the system keeps; RGBA
    uint8_t bytes[32] = {};
    for (int i = 0; i < 8; i++)
    {
        bytes[i * 4]     = (uint8_t)(0x10 + i);
        bytes[i * 4 + 1] = (uint8_t)(0x20 + i);
        bytes[i * 4 + 2] = (uint8_t)(0x30 + i);
        bytes[i * 4 + 3] = 0xFF;
    }
    auto shades = accentShadesFromWindows(bytes, sizeof bytes);
    if (!CHECK(shades.has_value()))
        return;
    CHECK(shades->colors[0] == 0x102030u);
    CHECK(shades->colors[3] == 0x132333u);
    CHECK(shades->colors[6] == 0x162636u);
    // Fluent fills with dark 1 on light, light 2 on dark
    CHECK(shades->fill(false) == shades->colors[4]);
    CHECK(shades->fill(true) == shades->colors[1]);
    // Not 32 bytes, nothing, a transparent shade
    CHECK(!accentShadesFromWindows(bytes, 31));
    CHECK(!accentShadesFromWindows(bytes, 33));
    CHECK(!accentShadesFromWindows(nullptr, 32));
    bytes[2 * 4 + 3] = 0;
    CHECK(!accentShadesFromWindows(bytes, sizeof bytes));
}

int main()
{
    test_hct_of_primaries();
    test_round_trip();
    test_gamut_and_tone();
    test_core_palette();
    test_scheme();
    test_android_profile();
    test_windows_shades();
    return CHECK_DONE("dynamic_color");
}
