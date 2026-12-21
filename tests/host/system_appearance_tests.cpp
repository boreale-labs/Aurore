// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/system_appearance.hpp: what each system's provider
// reads is turned into an accent, anything odd gives nothing, and the accent
// is kept visible against both backgrounds.
#include <cmath>
#include <limits>
#include <string>
#include "check.h"

#include <aurore/core/system_appearance.hpp>

using namespace aurore;

static void test_portal()
{
    CHECK(accentFromPortal(1.0, 0.0, 0.0) == 0xFF0000u);
    CHECK(accentFromPortal(0.0, 0.5, 1.0) == 0x0080FFu);
    // The portal's "none" is out of range
    CHECK(!accentFromPortal(-1.0, -1.0, -1.0));
    CHECK(!accentFromPortal(1.5, 0.0, 0.0));
    CHECK(!accentFromPortal(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0));
}

static void test_windows()
{
    // 0xAABBGGRR: red 0x11, green 0x22, blue 0x33
    CHECK(accentFromWindows(0xFF332211u) == 0x112233u);
    CHECK(accentFromWindows(0) == 0u);
}

static void test_mac()
{
    CHECK(accentFromMacIndex(4) == 0x007AFFu);
    CHECK(accentFromMacIndex(-1) == 0x989898u);
    CHECK(accentFromMacIndex(0).has_value());
    CHECK(!accentFromMacIndex(7));
    CHECK(!accentFromMacIndex(-2));
}

static void test_android()
{
    CHECK(accentFromAndroid(0xFF336699u) == 0x336699u);
    CHECK(accentFromAndroid(0x80336699u) == 0x336699u);
    CHECK(!accentFromAndroid(0x00336699u));
}

static void test_css()
{
    CHECK(accentFromCss("#0a705f") == 0x0A705Fu);
    CHECK(accentFromCss("  #0A705F ") == 0x0A705Fu);
    CHECK(accentFromCss("#abc") == 0xAABBCCu);
    CHECK(accentFromCss("rgb(10, 112, 95)") == 0x0A705Fu);
    CHECK(accentFromCss("RGB(10 112 95)") == 0x0A705Fu);
    CHECK(accentFromCss("rgb(255,255,255)") == 0xFFFFFFu);
    CHECK(!accentFromCss(""));
    CHECK(!accentFromCss("   "));
    CHECK(!accentFromCss("teal"));
    CHECK(!accentFromCss("#12345"));
    CHECK(!accentFromCss("#12345g"));
    CHECK(!accentFromCss("rgb(256, 0, 0)"));
    CHECK(!accentFromCss("rgb(1, 2)"));
    CHECK(!accentFromCss("rgb(1, 2, 3, 4)"));
    CHECK(!accentFromCss("rgb(1, 2, x)"));
    CHECK(!accentFromCss("hsl(10, 10%, 10%)"));
}

static void test_desktop_environment()
{
    CHECK(profileFromDesktopEnvironment("KDE") == "kde");
    CHECK(profileFromDesktopEnvironment("kde") == "kde");
    CHECK(profileFromDesktopEnvironment("GNOME") == "gnome");
    CHECK(profileFromDesktopEnvironment("ubuntu:GNOME") == "gnome");
    CHECK(profileFromDesktopEnvironment("X-Cinnamon:KDE") == "kde");
    CHECK(profileFromDesktopEnvironment("XFCE").empty());
    CHECK(profileFromDesktopEnvironment("").empty());
    CHECK(profileFromDesktopEnvironment(":::").empty());
}

static void test_contrast_fallback()
{
    // A light accent on a light background goes darker, a dark one on a dark background lighter
    uint32_t light = accentWithContrast(0xFFF2A0, 0xFFFFFF);
    CHECK(light != 0xFFF2A0u);
    CHECK(((light >> 16) & 0xFF) < 0xFF);
    uint32_t dark = accentWithContrast(0x101830, 0x121212);
    CHECK(dark != 0x101830u);
    CHECK(((dark >> 16) & 0xFF) > 0x10);
    // Visible already: unchanged
    CHECK(accentWithContrast(0x007AFF, 0x121212) == 0x007AFFu);
    CHECK(accentWithContrast(0x007AFF, 0xFFFFFF, 3.0f) == 0x007AFFu);
    // An unreachable ratio ends on black or white, never loops
    uint32_t extreme = accentWithContrast(0x808080, 0x808080, 30.0f);
    CHECK(extreme == 0x000000u || extreme == 0xFFFFFFu);
}

static void test_text()
{
    CHECK(colorText(0x0a0b0c) == "#0a0b0c");
    CHECK(colorText(0xFF0000) == "#ff0000");
    std::string text = accentThemeText(0x112233, 0x445566);
    CHECK(text.find("schema = 1") != std::string::npos);
    CHECK(text.find("[light]\naccent = #112233") != std::string::npos);
    CHECK(text.find("[dark]\naccent = #445566") != std::string::npos);
}

int main()
{
    test_portal();
    test_windows();
    test_mac();
    test_android();
    test_css();
    test_desktop_environment();
    test_contrast_fallback();
    test_text();
    CHECK_DONE("system_appearance");
}
