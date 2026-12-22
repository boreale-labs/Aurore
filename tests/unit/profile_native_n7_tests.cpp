// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The desktop profiles `windows`, `macos` and `gnome` (resources/profiles/*.theme,
// built into the library): they exist, say only what this version reads, ask
// the system only for what the loaders know, and draw their own look. Also the
// choice of the profile that matches the desktop (desktopProfileFor).

#include <aurore.hpp>
#include <aurore/core/font_provider.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/core/system_appearance.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cmath>
#include <cstdlib>
#include <set>
#include <string>

using aurore::test::Harness;

namespace
{

const char* const PROFILES[] = { "windows", "macos", "gnome" };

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
            box->setPadding(24);
            auto* label = new aurore::Label();
            label->setText(std::string(name) + " settings");
            box->addView(label);
            auto* button = new aurore::Button();
            button->setText("Apply");
            button->setWidth(200);
            box->addView(button);
            return box; });
    return tabs;
}

} // namespace

AURORE_TEST(desktop_profile_follows_the_system)
{
    AURORE_CHECK_EQ(aurore::desktopProfileFor("windows", ""), std::string("windows"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("macos", "anything"), std::string("macos"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", "GNOME"), std::string("gnome"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", "ubuntu:GNOME"), std::string("gnome"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", "X-Cinnamon"), std::string("gnome"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", ""), std::string("gnome")); // no variable: the common look
    // KDE and an unknown system have no profile of this lot
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", "KDE"), std::string("kde"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("linux", "plasma"), std::string("kde"));
    AURORE_CHECK_EQ(aurore::desktopProfileFor("haiku", "GNOME"), std::string(""));
}

AURORE_TEST(desktop_profiles_are_built_in_and_well_formed)
{
    Harness harness;
    aurore::StyleValues* values = aurore::getStyle().getValues();
    for (const char* id : PROFILES)
    {
        const aurore::Profile* profile = aurore::Application::getProfiles().find(id);
        AURORE_CHECK(profile != nullptr);
        if (!profile)
            continue;
        AURORE_CHECK_EQ(profile->id, std::string(id));
        AURORE_CHECK(profile->unknown.empty());
        // Every metric is a key of the core's table
        AURORE_CHECK(profile->metrics.size() > 40);
        for (const auto& [name, text] : profile->metrics)
            AURORE_CHECK(values->hasMetric(name));
        // Every slot and variant is one this version draws
        const std::set<std::string> sidebars { "list", "rail", "tabbar", "navigation-view", "navigation-sidebar" }, dialogs { "center", "sheet", "sheet-top", "fluent", "adwaita", "breeze" },
            toasts { "top-right", "bottom-center", "bottom-right", "bottom-pill", "fluent", "breeze" }, buttons { "rect", "pill", "fluent", "adwaita" },
            focuses { "ring", "ring-thin", "ring-double", "ring-inset", "fill", "hover" };
        AURORE_CHECK(sidebars.count(profile->components.at("sidebar")));
        AURORE_CHECK(dialogs.count(profile->components.at("dialog")));
        AURORE_CHECK(toasts.count(profile->components.at("toast")));
        AURORE_CHECK(buttons.count(profile->components.at("button")));
        AURORE_CHECK(focuses.count(profile->components.at("focus")));
        // The system is asked for known providers only, the accent included
        for (const auto& choice : profile->providers.at("font"))
            AURORE_CHECK(aurore::font_provider::isKnown(choice));
        AURORE_CHECK_EQ(profile->providers.at("accent").front(), std::string("system"));
        // The bundled font is the last resort
        AURORE_CHECK_EQ(profile->providers.at("font").back(), std::string("inter"));
    }
}

AURORE_TEST(desktop_profiles_each_pick_their_own_look)
{
    Harness harness;
    auto get = [](const char* id, const char* slot)
    { return aurore::Application::getProfiles().find(id)->components.at(slot); };
    AURORE_CHECK_EQ(get("windows", "toast"), std::string("fluent"));
    AURORE_CHECK_EQ(get("windows", "button"), std::string("fluent"));
    AURORE_CHECK_EQ(get("macos", "dialog"), std::string("sheet-top"));
    AURORE_CHECK_EQ(get("macos", "button"), std::string("pill"));
    AURORE_CHECK_EQ(get("gnome", "toast"), std::string("bottom-pill"));
    AURORE_CHECK_EQ(get("gnome", "button"), std::string("adwaita"));
    // The default never changes by itself
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("boreale"));
}

AURORE_TEST(desktop_profiles_change_the_metrics_and_the_variants)
{
    Harness harness;
    aurore::StyleValues* values = aurore::getStyle().getValues();
    const float neutral         = values->getRawMetric("aurore/highlight/stroke_width");
    for (const char* id : PROFILES)
    {
        {
            ForcedProfile forced(id);
            AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string(id));
            AURORE_CHECK(values->getRawMetric("aurore/highlight/stroke_width") < neutral);
            AURORE_CHECK(!aurore::Application::getVariant("button").empty());
        }
        AURORE_CHECK(std::fabs(values->getRawMetric("aurore/highlight/stroke_width") - neutral) < 0.0001f);
    }
}

AURORE_TEST(windows_look)
{
    Harness h;
    ForcedProfile forced("windows");
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_windows_tabs"));
}

AURORE_TEST(macos_look)
{
    Harness h;
    ForcedProfile forced("macos");
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    auto* dialog = new aurore::Dialog("Remove this item?");
    dialog->addButton("Cancel", [] {});
    dialog->addButton("Remove", [] {});
    dialog->open();
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_macos_tabs_sheet"));
}

AURORE_TEST(gnome_look)
{
    Harness h;
    ForcedProfile forced("gnome");
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    aurore::Application::notify("Settings saved");
    h.step(20);
    AURORE_CHECK(h.matchesReference("profile_gnome_tabs_toast"));
}

// WinUI's Button, its states over SolidBackgroundFillColorBase (the values of
// Themes/generic.xaml, tests/references/guides/windows.json)
AURORE_TEST(windows_buttons_have_the_states_of_winui)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        aurore::Application::setUserProfile("windows");
        aurore::Application::refreshProfile();
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        auto add = [box](const char* text, const aurore::ButtonStyle* style)
        {
            auto* button = new aurore::Button();
            button->setText(text);
            button->setWidth(160);
            button->setMarginRight(20);
            button->registerClickAction([](aurore::View*)
                { return true; });
            if (style)
                button->setStyle(style);
            box->addView(button);
            return button;
        };
        aurore::Button* first  = add("First", nullptr);
        aurore::Button* plain  = add("Default", nullptr);
        aurore::Button* accent = add("Primary", &aurore::BUTTONSTYLE_PRIMARY);
        aurore::Button* off    = add("Disabled", nullptr);
        off->setState(aurore::ButtonState::DISABLED);
        h.push(new aurore::Activity(box));
        h.tap(aurore::BUTTON_LEFT); // the focus shows with keys, not after a touch
        h.settle();
        AURORE_CHECK_EQ(first->getHeight(), 32.0f);

        auto shade = [&h](aurore::View* view, float y)
        {
            aurore::Rect f = view->getFrame();
            return (int)h.screenshot().at((int)f.getMinX() + 20, (int)(f.getMinY() + y))[0];
        };
        auto near = [](int got, int want)
        { return std::abs(got - want) <= 1; };
        AURORE_CHECK_EQ(shade(plain, 8), dark ? 45 : 251);
        AURORE_CHECK_EQ(shade(off, 8), dark ? 42 : 245);
        // The outline: darker at the bottom on light, lighter at the top on dark
        AURORE_CHECK(near(shade(plain, 0), dark ? 53 : 229));
        AURORE_CHECK(near(shade(plain, 31), dark ? 48 : 204));
        // The focus: 2 outside, 1 inside, against the button
        AURORE_CHECK_EQ(shade(first, -3), dark ? 255 : 26);
        AURORE_CHECK_EQ(shade(first, -2), dark ? 255 : 26);
        AURORE_CHECK(near(shade(first, -1), dark ? 10 : 251));

        aurore::Rect f = plain->getFrame();
        h.mouseMove(f.getMidX(), f.getMidY());
        h.settle();
        AURORE_CHECK_EQ(shade(plain, 8), dark ? 50 : 246);

        h.touchDown(f.getMidX(), f.getMidY());
        h.advance(400);
        AURORE_CHECK_EQ(shade(plain, 8), dark ? 39 : 245);
        h.touchUp();
        h.settle();

        f = accent->getFrame();
        h.touchDown(f.getMidX(), f.getMidY());
        h.advance(400);
        // The accent at 80 %: over 0x4c on the dark page, 0 on the light one
        AURORE_CHECK(near(shade(accent, 8), dark ? 67 : 49));
        h.touchUp();
        h.settle();
        aurore::Application::setUserProfile("");
        aurore::Application::refreshProfile();
    }
}

// libadwaita's button and .suggested-action, as GTK 4.24 draws them over the
// window's colour (tests/references/guides/gnome.json)
AURORE_TEST(gnome_buttons_have_the_states_of_libadwaita)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        aurore::Application::setUserProfile("gnome");
        aurore::Application::refreshProfile();
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        auto add = [box](const char* text, const aurore::ButtonStyle* style)
        {
            auto* button = new aurore::Button();
            button->setText(text);
            button->setWidth(160);
            button->setMarginRight(20);
            button->registerClickAction([](aurore::View*)
                { return true; });
            if (style)
                button->setStyle(style);
            box->addView(button);
            return button;
        };
        aurore::Button* first  = add("First", nullptr);
        aurore::Button* plain  = add("Default", nullptr);
        aurore::Button* accent = add("Primary", &aurore::BUTTONSTYLE_PRIMARY);
        aurore::Button* off    = add("Disabled", nullptr);
        off->setState(aurore::ButtonState::DISABLED);
        h.push(new aurore::Activity(box));
        h.tap(aurore::BUTTON_LEFT); // the focus shows with keys, not after a touch
        h.settle();
        AURORE_CHECK_EQ(first->getHeight(), 34.0f);

        auto near = [&h](aurore::View* view, float y, int rgb)
        {
            aurore::Rect f   = view->getFrame();
            const auto shot  = h.screenshot();
            const auto pixel = shot.at((int)f.getMinX() + 20, (int)(f.getMinY() + y));
            bool same        = true;
            for (int i = 0; i < 3; i++)
                same = same && std::abs((int)pixel[i] - (rgb >> (16 - 8 * i) & 0xff)) <= 2;
            if (!same)
                std::printf("got %02x%02x%02x, wanted %06x\n", pixel[0], pixel[1], pixel[2], rgb);
            return same;
        };
        AURORE_CHECK(near(plain, 8, dark ? 0x38383b : 0xe6e6e7));
        AURORE_CHECK(near(off, 8, dark ? 0x2d2d31 : 0xf0f0f1));
        AURORE_CHECK(near(accent, 8, 0x3584e4));
        // The ring is inside the button, 2 wide, and nothing is around it
        AURORE_CHECK(near(first, -1, dark ? 0x222226 : 0xfafafb));
        AURORE_CHECK(!near(first, 1, dark ? 0x38383b : 0xe6e6e7));
        AURORE_CHECK(near(first, 3, dark ? 0x38383b : 0xe6e6e7));

        aurore::Rect f = plain->getFrame();
        h.mouseMove(f.getMidX(), f.getMidY());
        h.settle();
        AURORE_CHECK(near(plain, 8, dark ? 0x434346 : 0xdddddd));
        h.touchDown(f.getMidX(), f.getMidY());
        h.advance(400);
        AURORE_CHECK(near(plain, 8, dark ? 0x646467 : 0xbebec0));
        h.touchUp();
        h.settle();

        f = accent->getFrame();
        h.mouseMove(f.getMidX(), f.getMidY());
        h.settle();
        AURORE_CHECK(near(accent, 8, 0x4990e7));
        h.touchDown(f.getMidX(), f.getMidY());
        h.advance(400);
        AURORE_CHECK(near(accent, 8, 0x2a6ab7));
        h.touchUp();
        h.settle();
        // On the accent, the ring stands 1 off: 3 around it
        h.tap(aurore::BUTTON_LEFT);
        aurore::Application::giveFocus(accent);
        h.settle();
        AURORE_CHECK(near(accent, -1, dark ? 0x222226 : 0xfafafb));
        AURORE_CHECK(near(accent, -2, dark ? 0x517993 : 0x7faddc));
        aurore::Application::setUserProfile("");
        aurore::Application::refreshProfile();
    }
}

// White reads at accent_ink at least on the nine accents of the desktop (adw-accent-color.c)
AURORE_TEST(gnome_keeps_white_on_the_accents_of_the_desktop)
{
    Harness h;
    const float asked = std::strtof(aurore::Application::getProfiles().find("gnome")->behavior.at("accent_ink").c_str(), nullptr);
    AURORE_CHECK(asked > 1.0f);
    for (uint32_t c : { 0x3584e4u, 0x2190a4u, 0x3a944au, 0xc88800u, 0xed5b00u, 0xe62d42u, 0xd56199u, 0x9141acu, 0x6f8396u })
        AURORE_CHECK(aurore::Theme::contrast(nvgRGB(255, 255, 255), nvgRGB(c >> 16, c >> 8 & 0xff, c & 0xff)) >= asked);
}

// Up from under the edge, opaque and as wide as its text; then smaller and gone
AURORE_TEST(gnome_toast_slides_up_as_a_pill)
{
    Harness h;
    ForcedProfile forced("gnome");
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    aurore::Application::notify("Settings saved");
    h.advance(600);
    aurore::Application::notify("A second one, longer than the first");
    h.advance(600);
    AURORE_CHECK(h.matchesReference("profile_gnome_toasts"));
}

// WinUI's InfoBar, one at a time at the bottom right: its sizes, its button beside the text or
// under it, and its cross
AURORE_TEST(windows_shows_an_info_bar)
{
    const float w = aurore::Application::ORIGINAL_WINDOW_WIDTH, h = aurore::Application::ORIGINAL_WINDOW_HEIGHT;
    for (const bool dark : { false, true })
    {
        Harness ui;
        ui.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        ForcedProfile forced("windows");
        ui.push(new aurore::Activity(new aurore::Box()));
        ui.settle();
        const std::string theme = dark ? "_dark" : "";
        const auto& shown       = aurore::Application::getNotificationManager()->getChildren();
        int undone              = 0;
        const auto press        = [&ui](const aurore::Rect& where)
        {
            ui.touchDown(where.getMidX(), where.getMidY());
            ui.step(2);
            ui.touchUp();
            ui.step(4);
        };
        const aurore::Rect corner(w - 540, h - 170, 540, 170);
        aurore::Application::notify("Settings saved");
        aurore::Application::notify("Moved to the trash", { "Undo", [&undone]
                                                              { undone++; } });
        aurore::Application::notify("The backup could not be sent to the server, it is kept on the card", { "Try again", [&undone]
                                                                                                              { undone++; } });
        ui.step(2);
        // There at once, 24 from the edges; the others wait
        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        auto* bar          = dynamic_cast<aurore::Notification*>(shown.front());
        aurore::Rect frame = bar->getFrame();
        AURORE_CHECK_EQ(frame.getHeight(), 53.0f);
        AURORE_CHECK(frame.getMaxX() == w - 24 && frame.getMaxY() == h - 24);
        AURORE_CHECK(ui.matchesReference("windows_info_bar" + theme, corner));
        const aurore::Rect close = bar->getClose()->getFrame();
        AURORE_CHECK(close.getWidth() == 38.0f && frame.getMaxX() - close.getMaxX() == 6.0f && close.getMinY() - frame.getMinY() == 6.0f);
        // A press on the bar is not for what is under it, and leaves it there
        press(aurore::Rect(frame.getMinX() + 40, frame.getMinY() + 10, 20, 20));
        AURORE_CHECK(!shown.empty() && shown.front() == bar);
        press(close);

        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        bar   = dynamic_cast<aurore::Notification*>(shown.front());
        frame = bar->getFrame();
        AURORE_CHECK_EQ(frame.getHeight(), 50.0f);
        AURORE_CHECK_EQ(bar->getAction()->getFrame().getMinY() - frame.getMinY(), 9.0f);
        AURORE_CHECK(ui.matchesReference("windows_info_bar_action" + theme, corner));
        press(bar->getAction()->getFrame());
        AURORE_CHECK_EQ(undone, 1);

        // 1, 14, two lines of 19, 12, 32, 18, 1
        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        bar = dynamic_cast<aurore::Notification*>(shown.front());
        AURORE_CHECK_EQ(bar->getHeight(), 116.0f);
        AURORE_CHECK(ui.matchesReference("windows_info_bar_under" + theme, corner));
        ui.advance(11000);
        AURORE_CHECK(shown.empty());
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
