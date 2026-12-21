// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// A profile's font providers under the harness: the harness reads no system
// font (Options::systemFonts is off), so a profile that asks for one draws the
// same pictures as the neutral profile, whatever the machine has. With system
// fonts on, the text still runs (the provider's font, or Inter when the
// machine has none).

#include <aurore.hpp>
#include <aurore/test/harness.hpp>

namespace
{
const char* PROFILE = R"(schema = 1
[profile]
id = fonttest
[providers]
font = ghost-font, system-ui, segoe-ui, sans-serif, roboto
)";

aurore::test::Image firstFrame(bool profile, bool systemFonts)
{
    if (profile)
    {
        aurore::Application::registerProfile(PROFILE);
        aurore::Application::forceProfile("fonttest");
    }
    aurore::test::Options options;
    options.systemFonts = systemFonts;
    aurore::test::Image image;
    {
        aurore::test::Harness h(options);
        h.step(10);
        image = h.screenshot();
    }
    aurore::Application::forceProfile("");
    return image;
}
} // namespace

AURORE_TEST(profile_font_without_system_fonts_changes_nothing)
{
    aurore::test::Image neutral = firstFrame(false, false);
    aurore::test::Image asked   = firstFrame(true, false);
    AURORE_CHECK(!neutral.empty());
    AURORE_CHECK(neutral.rgba == asked.rgba);
}

AURORE_TEST(profile_font_with_system_fonts_still_runs)
{
    aurore::test::Image asked = firstFrame(true, true);
    AURORE_CHECK(!asked.empty());
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
