// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The system's accent (`[providers] accent = system`): applied as a derived
// theme when the profile asks and the platform gives one, left alone when it
// gives none, when a theme is in use, or when the profile does not ask.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cmath>
#include <cstring>
#include <optional>

using aurore::test::Harness;

namespace
{

const char* TINTED = "[profile]\nid = tinted\n[providers]\naccent = system\n";
const char* PLAIN  = "[profile]\nid = plain\n";
const char* TONAL  = "[profile]\nid = tonal\n[providers]\naccent = system\npalette = tonal\n";

// The accent as the screens see it: the theme file's over the base colours
NVGcolor accentOf(Harness& h, aurore::ThemeVariant variant)
{
    aurore::Application::getPlatform()->setThemeVariant(variant);
    h.step(); // the theme is taken at the next iteration of the loop
    return aurore::Application::getTheme().getColor("aurore/accent");
}

bool same(NVGcolor a, NVGcolor b)
{
    return std::memcmp(&a, &b, sizeof(NVGcolor)) == 0;
}

void useProfile(Harness& h, const char* id, std::optional<uint32_t> accent)
{
    aurore::SystemAppearance appearance;
    appearance.accent = accent;
    h.platform()->setSystemAppearance(appearance);
    aurore::Application::setUserProfile(id);
    aurore::Application::refreshProfile();
}

} // namespace

AURORE_TEST(system_accent_is_applied_when_the_profile_asks)
{
    Harness h;
    aurore::Theme::reset();
    NVGcolor before = accentOf(h, aurore::ThemeVariant::DARK);
    AURORE_CHECK(aurore::Application::registerProfile(TINTED));
    AURORE_CHECK(aurore::Application::registerProfile(PLAIN));

    // What the same accent gives as a theme the user loaded (aurore/accent is
    // the accent made readable, not the seed itself)
    AURORE_CHECK(aurore::Theme::load(aurore::accentThemeText(0x3478F6, 0x3478F6)));
    NVGcolor expectedDark  = accentOf(h, aurore::ThemeVariant::DARK);
    NVGcolor expectedLight = accentOf(h, aurore::ThemeVariant::LIGHT);
    aurore::Theme::reset();
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), before));

    useProfile(h, "tinted", 0x3478F6);
    AURORE_CHECK(!same(accentOf(h, aurore::ThemeVariant::DARK), before));
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), expectedDark));
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::LIGHT), expectedLight));

    // The profile stops asking: the default is back
    useProfile(h, "plain", 0x3478F6);
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), before));
}

AURORE_TEST(system_accent_without_provider_changes_nothing)
{
    Harness h;
    aurore::Theme::reset();
    NVGcolor before = accentOf(h, aurore::ThemeVariant::DARK);
    AURORE_CHECK(aurore::Application::registerProfile(TINTED));
    useProfile(h, "tinted", std::nullopt);
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), before));
}

AURORE_TEST(system_accent_does_not_replace_a_chosen_theme)
{
    Harness h;
    aurore::Theme::reset();
    AURORE_CHECK(aurore::Application::registerProfile(TINTED));
    AURORE_CHECK(aurore::Theme::load("name = Mine\n[dark]\naccent = #ff00aa\n"));
    NVGcolor mine = accentOf(h, aurore::ThemeVariant::DARK);
    useProfile(h, "tinted", 0x3478F6);
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), mine));
    // ...and it stays when the profile stops asking
    useProfile(h, "plain", 0x3478F6);
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), mine));
}

AURORE_TEST(system_accent_uses_the_systems_shades)
{
    Harness h;
    aurore::Theme::reset();
    AURORE_CHECK(aurore::Application::registerProfile(TINTED));
    // Light 3 .. dark 3: the shades differ from the base accent on purpose
    uint8_t bytes[32];
    const uint32_t shades[8] = { 0xC8DBFF, 0xA0C0FF, 0x78A4FF, 0x2060E0, 0x1850C0, 0x1040A0, 0x083080, 0x000000 };
    for (int i = 0; i < 8; i++)
    {
        bytes[i * 4]     = (uint8_t)(shades[i] >> 16);
        bytes[i * 4 + 1] = (uint8_t)(shades[i] >> 8);
        bytes[i * 4 + 2] = (uint8_t)shades[i];
        bytes[i * 4 + 3] = 0xFF;
    }
    aurore::SystemAppearance appearance;
    appearance.accent       = 0x2060E0;
    appearance.accentShades = aurore::accentShadesFromWindows(bytes, sizeof bytes);
    AURORE_CHECK(appearance.accentShades.has_value());
    h.platform()->setSystemAppearance(appearance);
    aurore::Application::setUserProfile("tinted");
    aurore::Application::refreshProfile();
    NVGcolor dark  = accentOf(h, aurore::ThemeVariant::DARK);
    NVGcolor light = accentOf(h, aurore::ThemeVariant::LIGHT);

    // The same as a theme given those two shades: light 2 on dark, dark 1 on light
    AURORE_CHECK(aurore::Theme::load(aurore::accentThemeText(0x1850C0, 0xA0C0FF)));
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::DARK), dark));
    AURORE_CHECK(same(accentOf(h, aurore::ThemeVariant::LIGHT), light));
}

AURORE_TEST(system_accent_tonal_palette_derives_the_surfaces)
{
    Harness h;
    aurore::Theme::reset();
    AURORE_CHECK(aurore::Application::registerProfile(TINTED));
    AURORE_CHECK(aurore::Application::registerProfile(TONAL));
    useProfile(h, "tinted", 0x6750A4);
    NVGcolor plainBackground = aurore::Application::getTheme().getColor("aurore/background");

    useProfile(h, "tonal", 0x6750A4);
    aurore::Application::getPlatform()->setThemeVariant(aurore::ThemeVariant::DARK);
    h.step();
    NVGcolor background = aurore::Application::getTheme().getColor("aurore/background");
    AURORE_CHECK(!same(background, plainBackground));
    // Material's dark background is the neutral palette at tone 6: a dark, faintly purple grey
    AURORE_CHECK(background.r < 0.1f && background.b >= background.g);
}

// The profile's own colours (`[colors]`, `[light]`, `[dark]`): over the library's,
// under the app's and a theme file, gone with the profile
AURORE_TEST(profile_colors_go_between_the_library_and_the_app)
{
    Harness h;
    aurore::Theme::reset();
    useProfile(h, "", std::nullopt);
    aurore::Theme& light          = aurore::Theme::getLightTheme();
    const NVGcolor libraryClear   = light.getColor("aurore/clear");
    const NVGcolor libraryRing    = light.getColor("aurore/highlight/color1");
    const NVGcolor libraryDivider = light.getColor("aurore/sidebar/separator");
    const NVGcolor darkClear      = aurore::Theme::getDarkTheme().getColor("aurore/clear");
    AURORE_CHECK(aurore::Application::registerProfile("[profile]\nid = painted\n[providers]\naccent = system\n[light]\n"
                                                      "accent = #0067c0\nbackground = #f3f3f3\naurore/highlight/color1 = #1a1a1a\n"
                                                      "aurore/button/primary_enabled_text = #ffffff\nno/such/key = #000000\nsurface = nonsense\n"));

    useProfile(h, "painted", std::nullopt);
    AURORE_CHECK(same(light.getColor("aurore/clear"), nvgRGB(0xf3, 0xf3, 0xf3)));
    AURORE_CHECK(same(light.getColor("aurore/highlight/color1"), nvgRGB(0x1a, 0x1a, 0x1a)));
    AURORE_CHECK(!light.hasColor("no/such/key"));
    AURORE_CHECK(same(aurore::Theme::getDarkTheme().getColor("aurore/clear"), darkClear));

    // The system's accent moves the fills, not what the profile names itself
    const NVGcolor fill = light.getColor("aurore/button/primary_enabled_background");
    useProfile(h, "painted", 0x8E24AA);
    AURORE_CHECK(!same(light.getColor("aurore/button/primary_enabled_background"), fill));
    AURORE_CHECK(same(light.getColor("aurore/highlight/color1"), nvgRGB(0x1a, 0x1a, 0x1a)));
    AURORE_CHECK(same(light.getColor("aurore/button/primary_enabled_text"), nvgRGB(255, 255, 255)));
    // White does not read on yellow: the ink derived from the accent
    useProfile(h, "painted", 0xFFE100);
    AURORE_CHECK(aurore::Theme::contrast(light.getColor("aurore/button/primary_enabled_text"),
                     light.getColor("aurore/button/primary_enabled_background"))
        >= 4.5f);

    // Unless the profile asks for its own text down to another contrast (accent_ink)
    for (const char* ink : { "", "2.9", "none" })
    {
        const std::string id = std::string("inked") + (*ink == '2' ? "-low" : *ink ? "-wrong"
                                                                                   : "");
        AURORE_CHECK(aurore::Application::registerProfile("[profile]\nid = " + id + "\n[providers]\naccent = system\n"
            + (*ink ? std::string("[behavior]\naccent_ink = ") + ink + "\n" : std::string())
            + "[light]\naurore/button/primary_enabled_text = #ffffff\n"));
        useProfile(h, id.c_str(), 0xC88800); // 2.98:1 under white
        AURORE_CHECK_EQ(same(light.getColor("aurore/button/primary_enabled_text"), nvgRGB(255, 255, 255)), *ink == '2');
    }

    // A theme with a page of its own derives everything
    AURORE_CHECK(aurore::Theme::load("[light]\nbackground = #102030\ntext = #ffffff\naccent = #ff8800\n"));
    AURORE_CHECK(same(light.getColor("aurore/clear"), nvgRGB(0x10, 0x20, 0x30)));
    AURORE_CHECK(!same(light.getColor("aurore/highlight/color1"), nvgRGB(0x1a, 0x1a, 0x1a)));
    aurore::Theme::reset();

    // The app's own colour is over the profile's, and stays without it
    light.addColor("aurore/sidebar/separator", nvgRGB(1, 2, 3));
    useProfile(h, "painted", std::nullopt);
    AURORE_CHECK(same(light.getColor("aurore/sidebar/separator"), nvgRGB(1, 2, 3)));
    useProfile(h, "", std::nullopt);
    AURORE_CHECK(same(light.getColor("aurore/sidebar/separator"), nvgRGB(1, 2, 3)));
    light.addColor("aurore/sidebar/separator", libraryDivider);
    AURORE_CHECK(same(light.getColor("aurore/clear"), libraryClear));
    AURORE_CHECK(same(light.getColor("aurore/highlight/color1"), libraryRing));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
