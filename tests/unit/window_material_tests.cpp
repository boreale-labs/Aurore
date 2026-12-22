// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The window material (`[providers] window`): asked for when the system has
// it, given back when the profile, the theme or full screen wants an opaque
// window, and the layers drawn over it.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

using aurore::WindowMaterial;
using aurore::test::Harness;

namespace
{

aurore::HeadlessVideoContext* video(Harness& h)
{
    return static_cast<aurore::HeadlessVideoContext*>(h.platform()->getVideoContext());
}

void useProfile(const char* id)
{
    aurore::Application::setUserProfile(id);
    aurore::Application::refreshProfile();
}

aurore::TabFrame* makeTabs()
{
    auto* tabs = new aurore::TabFrame();
    for (const char* name : { "Home", "Library", "Settings" })
        tabs->addTab(name, [name]
            {
            auto* label = new aurore::Label();
            label->setText(std::string("Content of ") + name);
            label->setMargins(24, 32, 24, 32);
            return label; });
    return tabs;
}

// Leaves nothing to the next test
struct Restore
{
    ~Restore()
    {
        VideoContext::FULLSCREEN = false;
        aurore::Theme::reset();
        useProfile("");
    }
};

} // namespace

AURORE_TEST(material_is_asked_for_by_the_profile)
{
    Harness h;
    Restore restore;
    useProfile("windows");
    // A system without it: the opaque window
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::NONE);

    video(h)->setAvailableMaterials({ WindowMaterial::MICA });
    aurore::Application::refreshProfile();
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::MICA);
    AURORE_CHECK(video(h)->getWindowMaterial() == WindowMaterial::MICA);

    // The neutral profile asks for none
    useProfile("");
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::NONE);
    AURORE_CHECK(video(h)->getWindowMaterial() == WindowMaterial::NONE);
}

AURORE_TEST(material_takes_the_first_the_system_has)
{
    Harness h;
    Restore restore;
    AURORE_CHECK(aurore::Application::registerProfile("[profile]\nid = m_list\n[providers]\nwindow = liquid, mica-alt, acrylic, none\n"));
    video(h)->setAvailableMaterials({ WindowMaterial::MICA, WindowMaterial::ACRYLIC });
    useProfile("m_list");
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::ACRYLIC);
}

AURORE_TEST(material_follows_the_variant)
{
    Harness h;
    Restore restore;
    video(h)->setAvailableMaterials({ WindowMaterial::MICA });
    useProfile("windows");
    for (aurore::ThemeVariant variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
    {
        h.platform()->setThemeVariant(variant);
        h.step();
        AURORE_CHECK(video(h)->getWindowMaterial() == WindowMaterial::MICA);
        AURORE_CHECK_EQ(video(h)->isWindowMaterialDark(), variant == aurore::ThemeVariant::DARK);
    }
}

AURORE_TEST(material_leaves_a_themes_background)
{
    Harness h;
    Restore restore;
    video(h)->setAvailableMaterials({ WindowMaterial::MICA });
    useProfile("windows");
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::MICA);

    // An accent alone keeps the material, a background does not
    AURORE_CHECK(aurore::Theme::load("name = Accent\n[light]\naccent = #0a7a3c\n[dark]\naccent = #40d080\n"));
    h.step();
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::MICA);
    AURORE_CHECK(aurore::Theme::load("name = Mine\n[light]\nbackground = #ffeedd\n[dark]\nbackground = #102030\n"));
    h.step();
    AURORE_CHECK(video(h)->getWindowMaterial() == WindowMaterial::NONE);

    aurore::Theme::reset();
    h.step();
    AURORE_CHECK(video(h)->getWindowMaterial() == WindowMaterial::MICA);
}

AURORE_TEST(material_is_not_drawn_in_full_screen)
{
    Harness h;
    Restore restore;
    video(h)->setAvailableMaterials({ WindowMaterial::MICA });
    useProfile("windows");
    VideoContext::FULLSCREEN = true;
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::NONE);
    VideoContext::FULLSCREEN = false;
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::MICA);
}

AURORE_TEST(material_blur_is_wanted_before_the_window)
{
    Harness h;
    Restore restore;
    useProfile("windows");
    AURORE_CHECK(!aurore::Application::wantsWindowMaterial(WindowMaterial::BLUR));
    AURORE_CHECK(aurore::Application::wantsWindowMaterial(WindowMaterial::MICA));
    // Wanted whether the system has it or not: the window is made before it is known
    useProfile("kde");
    AURORE_CHECK(aurore::Application::wantsWindowMaterial(WindowMaterial::BLUR));
    AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::NONE);
}

AURORE_TEST(material_blur_keeps_a_tint_of_the_background)
{
    for (aurore::ThemeVariant variant : { aurore::ThemeVariant::DARK, aurore::ThemeVariant::LIGHT })
    {
        Harness h;
        Restore restore;
        h.platform()->setThemeVariant(variant);
        video(h)->setAvailableMaterials({ WindowMaterial::BLUR });
        useProfile("kde");
        h.push(new aurore::Activity(makeTabs()));
        h.settle();
        AURORE_CHECK(aurore::Application::getWindowMaterial() == WindowMaterial::BLUR);
        AURORE_CHECK(h.matchesReference(variant == aurore::ThemeVariant::DARK ? "window_material_blur_dark" : "window_material_blur_light"));
    }
}

AURORE_TEST(material_shows_the_layers_over_it)
{
    for (aurore::ThemeVariant variant : { aurore::ThemeVariant::DARK, aurore::ThemeVariant::LIGHT })
    {
        Harness h;
        Restore restore;
        h.platform()->setThemeVariant(variant);
        video(h)->setAvailableMaterials({ WindowMaterial::MICA });
        useProfile("windows");
        h.push(new aurore::Activity(makeTabs()));
        h.settle();
        AURORE_CHECK(h.matchesReference(variant == aurore::ThemeVariant::DARK ? "window_material_dark" : "window_material_light"));
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
