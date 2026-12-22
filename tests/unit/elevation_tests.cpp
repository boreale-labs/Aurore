// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// What a native profile lifts over the screen (docs/profiles.md, "Elevation"):
// a menu with its platform's shadow, tone and material, a dialog's dim, and the
// core's own look where the profile says nothing.

#include <cmath>
#include <string>
#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>
#include <aurore/views/elevated_surface.hpp>

using aurore::test::Harness;

namespace
{

void useProfile(const std::string& id)
{
    aurore::Application::forceProfile(id);
    aurore::Application::refreshProfile();
}

// Two colours side by side, and a menu half over each
aurore::View* openMenuOverColours(Harness& h)
{
    auto* page = aurore::View::createFromXMLString(R"xml(
        <aurore:Box width="auto" height="auto" axis="column" backgroundColor="@theme/aurore/background">
            <aurore:Button id="anchor" text="Options" width="200" marginTop="40" marginLeft="300"/>
            <aurore:Box width="auto" height="400" axis="row">
                <aurore:Box width="460" height="400" backgroundColor="#c2410c"/>
                <aurore:Box width="460" height="400" backgroundColor="#0f766e"/>
            </aurore:Box>
        </aurore:Box>)xml");
    h.push(new aurore::Activity(page));
    h.settle();
    auto* menu          = new aurore::ContextMenu(h.find("anchor"));
    aurore::View* first = menu->addItem("Open", [] {});
    menu->addItem("Add to a list", [] {});
    menu->addSeparator();
    menu->addItem("Remove", [] {});
    menu->open();
    h.settle();
    return first->getParent();
}

// How far apart the colours are at both ends of the menu, in the padding under its lines
int sidesApart(Harness& h, aurore::View* panel)
{
    const aurore::Rect frame          = panel->getFrame();
    const aurore::test::Image picture = h.screenshot();
    const int y                       = (int)frame.getMaxY() - 5;
    const auto* left                  = picture.at((int)frame.getMinX() + 40, y);
    const auto* right                 = picture.at((int)frame.getMaxX() - 40, y);
    int apart                         = 0;
    for (int c = 0; c < 3; c++)
        apart = std::max(apart, std::abs((int)left[c] - (int)right[c]));
    return apart;
}

} // namespace

AURORE_TEST(menus_are_lifted_as_on_each_platform)
{
    for (const char* id : { "windows", "macos", "ios", "gnome", "kde", "android" })
    {
        Harness h;
        useProfile(id);
        aurore::View* panel               = openMenuOverColours(h);
        const aurore::ElevationSpec* spec = aurore::Elevation::spec(aurore::ElevationRole::MENU);
        AURORE_CHECK(spec != nullptr);
        AURORE_CHECK(panel->getElevation() == aurore::ElevationRole::MENU);
        // A material lets both colours through, the others are of one
        const int apart = sidesApart(h, panel);
        AURORE_CHECK(spec->material ? apart > 20 : apart == 0);
        AURORE_CHECK(h.matchesReference(std::string("elevation_menu_") + id));
        useProfile("");
    }
}

// Over the system's own material (Mica), the menu is the opaque colour Windows falls back to
AURORE_TEST(no_blur_over_the_windows_material)
{
    Harness h;
    auto* video = static_cast<aurore::HeadlessVideoContext*>(h.platform()->getVideoContext());
    video->setAvailableMaterials({ aurore::WindowMaterial::MICA });
    useProfile("windows");
    AURORE_CHECK(aurore::Application::getWindowMaterial() == aurore::WindowMaterial::MICA);
    AURORE_CHECK_EQ(sidesApart(h, openMenuOverColours(h)), 0);
    useProfile("");
}

AURORE_TEST(a_profile_without_elevation_keeps_the_core_look)
{
    Harness h;
    aurore::View* panel = openMenuOverColours(h);
    AURORE_CHECK(aurore::Elevation::spec(aurore::ElevationRole::MENU) == nullptr);
    AURORE_CHECK_EQ(sidesApart(h, panel), 0);
    const NVGcolor backdrop = nvgRGBA(1, 2, 3, 178);
    AURORE_CHECK_EQ(aurore::elevationScrim(aurore::ElevationRole::DIALOG, backdrop).a, backdrop.a);
}

AURORE_TEST(a_dialog_dims_as_much_as_its_platform)
{
    Harness h;
    useProfile("windows");
    h.push(new aurore::Activity(new aurore::Box()));
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->open();
    h.settle();
    AURORE_CHECK(std::fabs(dialog->getBackgroundColor().a - 0.3f) < 0.01f);
    // The theme gives its own dim again when it changes: the profile's stays
    dialog->onThemeChanged();
    AURORE_CHECK(std::fabs(dialog->getBackgroundColor().a - 0.3f) < 0.01f);
    useProfile("");
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
