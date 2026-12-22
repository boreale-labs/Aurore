// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `kde`, `android`, `ios` and `web` profiles (resources/profiles/*.theme,
// built into the library): each is registered, picks the forms the docs name,
// writes only metrics the core has, and draws the same screen and dialog every
// time (tests/references/profile_<id>_*.png).

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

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

struct Expected
{
    std::string id;
    std::map<std::string, std::string> components;
    std::string font;
};

const std::vector<Expected>& expected()
{
    static const std::vector<Expected> table = {
        { "kde", { { "sidebar", "global-drawer" }, { "list", "breeze" }, { "dialog", "breeze" }, { "toast", "bottom-right" }, { "button", "breeze" }, { "focus", "frame" }, { "page", "slide-fade" }, { "switch", "breeze" }, { "checkbox", "breeze" }, { "radio", "breeze" }, { "slider", "breeze" }, { "field", "breeze" }, { "progress", "breeze" }, { "segmented", "breeze" }, { "dropdown", "breeze" } }, "sans-serif" },
        { "android", { { "sidebar", "navigation-bar" }, { "dialog", "sheet" }, { "toast", "bottom-center" }, { "button", "pill" }, { "focus", "fill" }, { "page", "shift" }, { "switch", "material" }, { "checkbox", "material" }, { "radio", "material" }, { "slider", "material" }, { "field", "material" }, { "progress", "material" }, { "segmented", "material" } }, "roboto" },
        { "ios", { { "sidebar", "tab-bar-bottom" }, { "header", "large-title" }, { "dialog", "sheet" }, { "button", "pill" }, { "focus", "ring-thin" }, { "page", "parallax" }, { "switch", "uikit" }, { "checkbox", "uikit" }, { "radio", "uikit" }, { "slider", "uikit" }, { "field", "uikit" }, { "progress", "uikit" }, { "segmented", "uikit" } }, "system-ui" },
        { "web", {}, "inter" },
    };
    return table;
}

aurore::TabFrame* makeTabs()
{
    auto* tabs = new aurore::TabFrame();
    for (const char* name : { "Overview", "Network", "Storage", "About" })
        tabs->addTab(name, [name]
            {
            auto* box = new aurore::Box(aurore::Axis::COLUMN);
            box->setPadding(40);
            auto* label = new aurore::Label();
            label->setText(std::string(name) + " settings");
            box->addView(label);
            auto* button = new aurore::Button();
            button->setText("Apply");
            button->setWidth(260);
            box->addView(button);
            auto* second = new aurore::Button();
            second->setText("Reset");
            second->setWidth(260);
            box->addView(second);
            return box; });
    return tabs;
}

} // namespace

AURORE_TEST(profiles_are_built_in_with_their_forms)
{
    Harness harness;
    for (const Expected& want : expected())
    {
        const aurore::Profile* profile = aurore::Application::getProfiles().find(want.id);
        AURORE_CHECK(profile != nullptr);
        if (!profile)
            continue;
        AURORE_CHECK_EQ(profile->components.size(), want.components.size());
        for (const auto& [slot, variant] : want.components)
        {
            AURORE_CHECK(profile->components.count(slot) == 1);
            if (profile->components.count(slot))
                AURORE_CHECK_EQ(profile->components.at(slot), variant);
        }
        AURORE_CHECK(profile->providers.count("accent") == 1);
        AURORE_CHECK(profile->providers.count("font") == 1);
        if (profile->providers.count("font"))
            AURORE_CHECK_EQ(profile->providers.at("font").front(), want.font);
    }
}

AURORE_TEST(profiles_write_only_metrics_the_core_has)
{
    Harness harness;
    aurore::StyleValues* values = aurore::getStyle().getValues();
    for (const Expected& want : expected())
    {
        const aurore::Profile* profile = aurore::Application::getProfiles().find(want.id);
        AURORE_CHECK(profile != nullptr);
        if (!profile)
            continue;
        for (const auto& [name, text] : profile->metrics)
        {
            AURORE_CHECK(values->hasMetric(name));
            size_t used = 0;
            float value = std::stof(text, &used);
            AURORE_CHECK(used == text.size());
            AURORE_CHECK(!std::isnan(value));
        }
    }
}

AURORE_TEST(choosing_a_profile_picks_its_variants)
{
    Harness harness;
    for (const Expected& want : expected())
    {
        ForcedProfile forced(want.id);
        AURORE_CHECK_EQ(aurore::Application::getProfileId(), want.id);
        for (const char* slot : { "sidebar", "dialog", "toast", "button", "focus" })
        {
            auto it = want.components.find(slot);
            AURORE_CHECK_EQ(aurore::Application::getVariant(slot), it == want.components.end() ? std::string() : it->second);
        }
    }
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("aurore"));
}

AURORE_TEST(web_profile_is_the_neutral_look)
{
    Harness harness;
    aurore::StyleValues* values    = aurore::getStyle().getValues();
    const aurore::Profile* profile = aurore::Application::getProfiles().find("web");
    AURORE_CHECK(profile != nullptr);
    if (!profile)
        return;
    AURORE_CHECK(profile->metrics.empty());
    float before = values->getRawMetric("aurore/button/corner_radius");
    ForcedProfile forced("web");
    AURORE_CHECK(std::fabs(values->getRawMetric("aurore/button/corner_radius") - before) < 0.0001f);
}

namespace
{

// One test per picture: a Harness is made and unmade for each
void drawScreen(const std::string& id)
{
    Harness h;
    ForcedProfile forced(id);
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_" + id + "_screen"));
}

void drawDialog(const std::string& id)
{
    Harness h;
    ForcedProfile forced(id);
    h.push(new aurore::Activity(makeTabs()));
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->addButton("Delete", [] {});
    dialog->open();
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_" + id + "_dialog"));
}

} // namespace

// Breeze's push button and menu, their states over the window's colour: what
// renderButtonFrame and drawMenuItemControl draw (breezehelper.cpp, breezestyle.cpp),
// at Plasma's default frame contrast (20 %)
AURORE_TEST(kde_buttons_and_menus_have_the_states_of_breeze)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        ForcedProfile forced("kde");
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        auto add = [box](const char* text, const aurore::ButtonStyle* style, bool enabled)
        {
            auto* button = new aurore::Button();
            button->setText(text);
            button->setMarginRight(20);
            button->registerClickAction([](aurore::View*)
                { return true; });
            if (style)
                button->setStyle(style);
            if (!enabled)
                button->setState(aurore::ButtonState::DISABLED);
            box->addView(button);
            return button;
        };
        aurore::Button* first     = add("OK", nullptr, true);
        aurore::Button* plain     = add("Close", nullptr, true);
        aurore::Button* accent    = add("Apply", &aurore::BUTTONSTYLE_PRIMARY, true);
        aurore::Button* off       = add("Off", nullptr, false);
        aurore::Button* accentOff = add("Off", &aurore::BUTTONSTYLE_PRIMARY, false);
        h.push(new aurore::Activity(box));
        h.tap(aurore::BUTTON_LEFT); // the focus shows with keys, not after a touch
        h.settle();
        AURORE_CHECK_EQ(first->getHeight(), 34.0f);
        AURORE_CHECK_EQ(first->getWidth(), 82.0f);

        auto is = [&h](aurore::View* view, float y, int rgb)
        {
            const aurore::Rect f = view->getFrame();
            const auto image     = h.screenshot();
            const auto pixel     = image.at((int)f.getMinX() + 10, (int)(f.getMinY() + y));
            bool same            = true;
            for (int i = 0; i < 3; i++)
                same = same && std::abs((int)pixel[i] - ((rgb >> (16 - 8 * i)) & 0xff)) <= 1;
            if (!same)
                std::fprintf(stderr, "  at %g: %02x%02x%02x, not %06x\n", y, pixel[0], pixel[1], pixel[2], rgb);
            return same;
        };
        // The outline, the fill, the outline again, the line of shadow, the window
        AURORE_CHECK(is(plain, 0, dark ? 0x535659 : 0xd1d1d2));
        AURORE_CHECK(is(plain, 4, dark ? 0x292c30 : 0xfcfcfc));
        AURORE_CHECK(is(plain, 33, dark ? 0x535659 : 0xd1d1d2));
        AURORE_CHECK(is(plain, 34, dark ? 0x1c1f21 : 0xd1d2d3));
        AURORE_CHECK(is(plain, 35, dark ? 0x202326 : 0xeff0f1));
        AURORE_CHECK(is(accent, 0, dark ? 0x4882a1 : 0x87c0de));
        AURORE_CHECK(is(accent, 4, dark ? 0x2d4655 : 0xd6ecf8));
        AURORE_CHECK(is(off, 4, dark ? 0x272a2e : 0xf0f0f0));
        AURORE_CHECK(is(off, 34, dark ? 0x202326 : 0xeff0f1));
        AURORE_CHECK(is(accentOff, 4, dark ? 0x25282c : 0xeeeeee));
        // The focus is the outline, in the highlight
        AURORE_CHECK(is(first, 0, 0x3daee9));
        AURORE_CHECK(is(first, 1, dark ? 0x292c30 : 0xfcfcfc));
        AURORE_CHECK(is(first, 33, 0x3daee9));
        AURORE_CHECK(is(first, -1, dark ? 0x202326 : 0xeff0f1));

        const aurore::Rect f = plain->getFrame();
        h.mouseMove(f.getMidX(), f.getMidY());
        h.settle();
        AURORE_CHECK(is(plain, 0, 0x3daee9));
        AURORE_CHECK(is(plain, 4, dark ? 0x292c30 : 0xfcfcfc));
        h.touchDown(f.getMidX(), f.getMidY());
        h.advance(400);
        AURORE_CHECK(is(plain, 4, dark ? 0x2f5368 : 0xc3e5f6));
        AURORE_CHECK(is(plain, 34, dark ? 0x202326 : 0xeff0f1));
        h.touchUp();
        h.settle();

        auto* menu                    = new aurore::ContextMenu(first);
        aurore::ContextMenuItem* open = menu->addItem("Open", [] {});
        aurore::ContextMenuItem* more = menu->addItem("Rename", [] {});
        menu->open();
        h.settle();
        h.tap(aurore::BUTTON_DOWN); // the first key shows where the focus is
        h.settle();
        AURORE_CHECK_EQ(open->getHeight(), 29.0f);
        AURORE_CHECK_EQ(more->getFrame().getMinY(), open->getFrame().getMaxY());
        AURORE_CHECK(is(open, -2, dark ? 0x1c1f22 : 0xf4f5f5));
        AURORE_CHECK(is(open, 0, dark ? 0x5abaec : 0x399acc));
        AURORE_CHECK(is(open, 4, dark ? 0x264a5e : 0xbde0f2));
        AURORE_CHECK(is(more, 4, dark ? 0x1c1f22 : 0xf4f5f5));
    }
}

AURORE_TEST(kde_draws_its_screen) { drawScreen("kde"); }
AURORE_TEST(kde_draws_its_dialog) { drawDialog("kde"); }
AURORE_TEST(android_draws_its_screen) { drawScreen("android"); }
AURORE_TEST(android_draws_its_dialog) { drawDialog("android"); }
AURORE_TEST(ios_draws_its_screen) { drawScreen("ios"); }
AURORE_TEST(ios_draws_its_dialog) { drawDialog("ios"); }
AURORE_TEST(web_draws_its_screen) { drawScreen("web"); }
AURORE_TEST(web_draws_its_dialog) { drawDialog("web"); }

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
