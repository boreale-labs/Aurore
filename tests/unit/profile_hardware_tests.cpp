// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `vita`, `3ds` and `ps4` profiles (resources/profiles/*.theme, built into
// the library): each is registered, picks the forms and the glyph set of its
// hardware, every metric it writes is one the core has, and a screen drawn
// with it at the console's own size matches its reference picture.

#include <aurore.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/test/harness.hpp>

#include <string>

using aurore::test::Harness;

namespace
{

struct ForcedProfile
{
    explicit ForcedProfile(const std::string& id)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~ForcedProfile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

aurore::TabFrame* makeTabs()
{
    auto* tabs = new aurore::TabFrame();
    for (const char* name : { "Overview", "Network", "Storage", "About" })
        tabs->addTab(name, [name]
            {
            auto* box = new aurore::Box(aurore::Axis::COLUMN);
            box->setPadding(20);
            auto* label = new aurore::Label();
            label->setText(std::string(name) + " settings");
            box->addView(label);
            auto* button = new aurore::Button();
            button->setText("Apply");
            button->setWidth(160);
            box->addView(button);
            return box; });
    return tabs;
}

void checkProfile(const std::string& id, const std::string& sidebar, const std::string& focus, aurore::GlyphSet glyphs)
{
    Harness h;
    const aurore::Profile* profile = aurore::Application::getProfiles().find(id);
    AURORE_CHECK(profile != nullptr);
    if (!profile)
        return;
    AURORE_CHECK_EQ(profile->components.at("sidebar"), sidebar);
    AURORE_CHECK_EQ(profile->components.at("focus"), focus);
    AURORE_CHECK(!profile->metrics.empty());
    aurore::StyleValues* values = aurore::getStyle().getValues();
    for (const auto& [name, text] : profile->metrics)
        AURORE_CHECK(values->hasMetric(name));
    {
        ForcedProfile forced(id);
        AURORE_CHECK_EQ(aurore::Application::getProfileId(), id);
        AURORE_CHECK_EQ(aurore::Application::getVariant("sidebar"), sidebar);
        AURORE_CHECK(aurore::Application::getGlyphSet() == glyphs);
    }
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("boreale"));
}

void drawScreen(Harness& h, const std::string& id, int width, int height, bool small)
{
    h.resize(width, height);
    if (small)
        aurore::Application::usePreset(aurore::PRESET_SMALL_SCREEN);
    ForcedProfile forced(id);
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_" + id));
    if (small)
        aurore::Application::usePreset(aurore::PRESET_STANDARD);
}

} // namespace

AURORE_TEST(vita_profile_is_built_in)
{
    checkProfile("vita", "list", "fill", aurore::GlyphSet::PLAYSTATION);
}

AURORE_TEST(ps4_profile_is_built_in)
{
    checkProfile("ps4", "tabbar", "fill", aurore::GlyphSet::PLAYSTATION);
}

AURORE_TEST(profile_3ds_is_built_in)
{
    checkProfile("3ds", "list", "fill", aurore::GlyphSet::NINTENDO);
}

AURORE_TEST(profile_3ds_dialog_is_a_sheet_and_toast_at_the_bottom)
{
    Harness h;
    ForcedProfile forced("3ds");
    AURORE_CHECK_EQ(aurore::Application::getVariant("dialog"), std::string("sheet"));
    AURORE_CHECK_EQ(aurore::Application::getVariant("toast"), std::string("bottom-center"));
}

AURORE_TEST(vita_screen_matches_its_reference)
{
    Harness h;
    drawScreen(h, "vita", 960, 544, false);
}

AURORE_TEST(ps4_screen_matches_its_reference)
{
    Harness h;
    drawScreen(h, "ps4", 1920, 1080, false);
}

AURORE_TEST(profile_3ds_screen_matches_its_reference)
{
    Harness h;
    drawScreen(h, "3ds", 320, 240, true);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
