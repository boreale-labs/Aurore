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

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
