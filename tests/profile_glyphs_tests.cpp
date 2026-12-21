// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The controller's button pictures by profile (`[behavior] glyphs`), by the
// controller in use (`glyphs = auto`), and the validate button (`confirm`).

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

using aurore::GlyphSet;
using aurore::test::Harness;

namespace
{

const char* PLAYSTATION = "[profile]\nid = ps\n[behavior]\nglyphs = playstation\nconfirm = b\n";
const char* AUTO        = "[profile]\nid = pad\n[behavior]\nglyphs = auto\n";
const char* ODD         = "[profile]\nid = odd\n[behavior]\nglyphs = gameboy\nconfirm = c\n";
const char* PLAIN       = "[profile]\nid = plain\n";

void useProfile(const char* id)
{
    aurore::Application::setUserProfile(id);
    aurore::Application::refreshProfile();
}

std::string iconA()
{
    return aurore::Hint::getKeyIcon(aurore::BUTTON_A, true);
}

} // namespace

AURORE_TEST(nintendo_glyphs_by_default)
{
    Harness h;
    useProfile("aurore");
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::NINTENDO);
    AURORE_CHECK(iconA() == "\uE0E0");
}

AURORE_TEST(profile_picks_its_glyph_set_and_confirm_button)
{
    Harness h;
    AURORE_CHECK(aurore::Application::registerProfile(PLAYSTATION));
    AURORE_CHECK(aurore::Application::registerProfile(PLAIN));
    const bool swap = aurore::Application::isSwapInputKeys();

    useProfile("ps");
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::PLAYSTATION);
    AURORE_CHECK(iconA() == "\uE2E0");
    AURORE_CHECK(aurore::Application::isSwapInputKeys());

    // A profile that says nothing: the glyphs and the buttons the platform had
    useProfile("plain");
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::NINTENDO);
    AURORE_CHECK(iconA() == "\uE0E0");
    AURORE_CHECK(aurore::Application::isSwapInputKeys() == swap);
}

AURORE_TEST(auto_glyphs_follow_the_controller)
{
    Harness h;
    AURORE_CHECK(aurore::Application::registerProfile(AUTO));
    useProfile("pad");

    // No controller: the keyboard's keys
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::KEYBOARD);
    AURORE_CHECK(iconA() == "\uE6E0");

    aurore::Application::setControllerGlyphs(GlyphSet::PLAYSTATION);
    AURORE_CHECK(iconA() == "\uE2E0");
    aurore::Application::setControllerGlyphs(GlyphSet::XBOX);
    AURORE_CHECK(iconA() == "\uE4E0");

    // Unplugged
    aurore::Application::setControllerGlyphs(std::nullopt);
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::KEYBOARD);

    // A fixed set ignores the controller
    useProfile("aurore");
    aurore::Application::setControllerGlyphs(GlyphSet::PLAYSTATION);
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::NINTENDO);
    aurore::Application::setControllerGlyphs(std::nullopt);
}

AURORE_TEST(unknown_glyphs_and_confirm_values_change_nothing)
{
    Harness h;
    AURORE_CHECK(aurore::Application::registerProfile(ODD));
    const bool swap = aurore::Application::isSwapInputKeys();
    useProfile("odd");
    AURORE_CHECK(aurore::Application::getGlyphSet() == GlyphSet::NINTENDO);
    AURORE_CHECK(aurore::Application::isSwapInputKeys() == swap);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
