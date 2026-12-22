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
        { "kde", { { "screens", "cadran" }, { "sidebar", "global-drawer" }, { "header", "breeze" }, { "list", "breeze" }, { "dialog", "breeze" }, { "toast", "breeze" }, { "button", "breeze" }, { "focus", "frame" }, { "page", "slide-fade" }, { "switch", "breeze" }, { "checkbox", "breeze" }, { "radio", "breeze" }, { "slider", "breeze" }, { "field", "breeze" }, { "progress", "breeze" }, { "segmented", "breeze" }, { "dropdown", "breeze" } }, "sans-serif" },
        { "android", { { "screens", "cadran" }, { "sidebar", "navigation-bar" }, { "list", "material" }, { "dialog", "material" }, { "toast", "snackbar" }, { "button", "material" }, { "menu", "material" }, { "focus", "ring-material" }, { "page", "shift" }, { "switch", "material" }, { "checkbox", "material" }, { "radio", "material" }, { "slider", "material" }, { "field", "material" }, { "progress", "material" }, { "segmented", "material" }, { "dropdown", "material" } }, "roboto" },
        { "ios", { { "screens", "cadran" }, { "sidebar", "tab-bar-bottom" }, { "header", "large-title" }, { "dialog", "sheet" }, { "button", "pill" }, { "focus", "ring-thin" }, { "page", "parallax" }, { "switch", "uikit" }, { "checkbox", "uikit" }, { "radio", "uikit" }, { "slider", "uikit" }, { "field", "uikit" }, { "progress", "uikit" }, { "segmented", "uikit" } }, "system-ui" },
        { "web", { { "screens", "cadran" } }, "inter" },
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
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("boreale"));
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
        // The menu's outline is one line of pixels, inside its edge
        AURORE_CHECK(is(open, -4, dark ? 0x4c4e51 : 0xc6c8c9));
        AURORE_CHECK(is(open, -3, dark ? 0x1c1f22 : 0xf4f5f5));
    }
}

// The colours of a real Kirigami page's bars (Breeze 6.8.4), in the middle of each part
AURORE_TEST(kde_progress_bars_are_breezes)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        ForcedProfile forced("kde");
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setPadding(40);
        auto* bar  = new aurore::ProgressBar();
        auto* busy = new aurore::ProgressBar();
        for (aurore::View* view : { (aurore::View*)bar, (aurore::View*)busy })
        {
            view->setWidth(296);
            view->setMarginBottom(20);
            box->addView(view);
        }
        bar->setValue(0.6f);
        busy->setIndeterminate(true);
        h.push(new aurore::Activity(box));
        h.step(2);
        const auto image = h.screenshot();
        const auto near  = [&image](float x, float y, int rgb)
        {
            const auto pixel = image.at((int)x, (int)y);
            for (int i = 0; i < 3; i++)
                if (std::abs((int)pixel[i] - ((rgb >> (16 - 8 * i)) & 0xff)) > 2)
                    return false;
            return true;
        };
        const float x = bar->getX(), y = bar->getY();
        for (const float row : { 0.0f, 5.0f })
        {
            AURORE_CHECK(near(x + 80, y + row, dark ? 0x447c99 : 0x84bcda));
            AURORE_CHECK(near(x + 240, y + row, dark ? 0x585a5c : 0xbbbdbe));
        }
        AURORE_CHECK(near(x + 80, y + 3, dark ? 0x3584ae : 0x72c2eb));
        AURORE_CHECK(near(x + 240, y + 3, dark ? 0x3e4144 : 0xd2d3d5));
        // Its stripes, 14 of the accent and 14 of a third of it
        int full = 0, soft = 0;
        for (int i = 10; i < 280; i++)
        {
            full += near(x + i, busy->getY() + 3, 0x3daee9);
            soft += near(x + i, busy->getY() + 3, dark ? 0x294d61 : 0xbadcef);
        }
        AURORE_CHECK(full > 110 && soft > 110);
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

namespace
{

// Android's profile in one variant, with four buttons in a row
struct MaterialRow
{
    Harness h;
    aurore::Button *first, *plain, *accent, *off;
    int clicks = 0;

    explicit MaterialRow(bool dark)
    {
        this->h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        aurore::Application::setUserProfile("android");
        aurore::Application::refreshProfile();
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        auto add = [this, box](const char* text, const aurore::ButtonStyle* style)
        {
            auto* button = new aurore::Button();
            button->setText(text);
            button->setWidth(160);
            button->setMarginRight(20);
            button->registerClickAction([this](aurore::View*)
                {
                this->clicks++;
                return true; });
            button->setStyle(style);
            box->addView(button);
            return button;
        };
        this->first  = add("First", &aurore::BUTTONSTYLE_DEFAULT);
        this->plain  = add("Tonal", &aurore::BUTTONSTYLE_DEFAULT);
        this->accent = add("Filled", &aurore::BUTTONSTYLE_PRIMARY);
        this->off    = add("Disabled", &aurore::BUTTONSTYLE_PRIMARY);
        this->off->setState(aurore::ButtonState::DISABLED);
        this->h.push(new aurore::Activity(box));
        this->h.tap(aurore::BUTTON_LEFT); // the focus shows with keys, not after a touch
        this->h.settle();
    }
    ~MaterialRow()
    {
        aurore::Application::setUserProfile("");
        aurore::Application::refreshProfile();
    }

    bool near(aurore::View* view, float x, float y, int rgb)
    {
        const aurore::Rect f = view->getFrame();
        const auto shot      = this->h.screenshot();
        const auto pixel     = shot.at((int)(f.getMinX() + x), (int)(f.getMinY() + y));
        bool same            = true;
        for (int i = 0; i < 3; i++)
            same = same && std::abs((int)pixel[i] - (rgb >> (16 - 8 * i) & 0xff)) <= 2;
        if (!same)
            std::printf("got %02x%02x%02x, wanted %06x\n", pixel[0], pixel[1], pixel[2], rgb);
        return same;
    }
};

} // namespace

// Material 3's buttons, against the pixels of Compose 1.13.0 (tests/references/guides/android.json)
AURORE_TEST(android_buttons_have_the_states_of_material)
{
    for (const bool dark : { false, true })
    {
        MaterialRow row(dark);
        AURORE_CHECK_EQ(row.first->getHeight(), 40.0f);
        AURORE_CHECK(row.near(row.plain, 20, 10, dark ? 0x4a4458 : 0xe8def8));
        AURORE_CHECK(row.near(row.accent, 20, 10, dark ? 0xd0bcff : 0x6750a4));
        AURORE_CHECK(row.near(row.off, 20, 10, dark ? 0x28272d : 0xe7e0e8));
        // The ring: 2 of secondary on the edge, 2 more of onSecondary, nothing outside
        AURORE_CHECK(row.near(row.first, 80, -1, dark ? 0x141218 : 0xfef7ff));
        AURORE_CHECK(row.near(row.first, 80, 0, dark ? 0xccc2dc : 0x625b71));
        AURORE_CHECK(row.near(row.first, 80, 1, dark ? 0xccc2dc : 0x625b71));
        AURORE_CHECK(row.near(row.first, 80, 2, dark ? 0x332d41 : 0xffffff));
        AURORE_CHECK(row.near(row.first, 80, 3, dark ? 0x332d41 : 0xffffff));
        AURORE_CHECK(row.near(row.first, 80, 5, dark ? 0x4a4458 : 0xe8def8));

        const aurore::Rect f = row.accent->getFrame();
        row.h.mouseMove(f.getMidX(), f.getMidY());
        row.h.settle();
        AURORE_CHECK(row.near(row.accent, 20, 10, dark ? 0xc3aff4 : 0x725dab));
    }
}

// Android's RippleDrawable: from the finger to the whole button, and gone once let go
AURORE_TEST(android_ripple_starts_under_the_finger)
{
    MaterialRow row(false);
    const aurore::Rect f = row.accent->getFrame();
    row.h.touchDown(f.getMinX() + 20, f.getMidY());
    row.h.advance(180);
    const auto shot = row.h.screenshot();
    const auto near = shot.at((int)f.getMinX() + 24, (int)f.getMidY() - 8), far = shot.at((int)f.getMaxX() - 24, (int)f.getMidY() - 8);
    AURORE_CHECK(near[0] > far[0] + 4);
    AURORE_CHECK(row.near(row.accent, f.getWidth() - 24, 12, 0x6750a4));
    row.h.advance(600);
    AURORE_CHECK(row.near(row.accent, 24, 12, 0x725dab)); // everywhere while it is held
    AURORE_CHECK(row.near(row.accent, f.getWidth() - 24, 12, 0x725dab));
    row.h.touchUp();
    row.h.settle();
    AURORE_CHECK(row.near(row.accent, 24, 12, 0x6750a4));
    AURORE_CHECK_EQ(row.clicks, 1); // what notes the touch leaves the click to the button

    // With the pad (its first key only shows the focus), from the middle
    row.h.tap(aurore::BUTTON_LEFT);
    row.h.settle();
    row.h.press(aurore::BUTTON_A);
    row.h.advance(400);
    AURORE_CHECK(!row.near(aurore::Application::getCurrentFocus(), 80, 8, aurore::Application::getCurrentFocus() == row.accent ? 0x6750a4 : 0xe8def8));
    row.h.release(aurore::BUTTON_A);
    row.h.settle();
    AURORE_CHECK_EQ(row.clicks, 2);
}

// The shader's numbers: from the touch to the middle halfway, 2.3 times the button at the end, and gone
AURORE_TEST(android_ripple_follows_the_shader)
{
    const aurore::RippleSpot start = aurore::rippleAt(0, 60, 80), held = aurore::rippleAt(aurore::RIPPLE_HELD, 60, 80), end = aurore::rippleAt(1, 60, 80);
    AURORE_CHECK(start.centred == 0.0f && start.opacity == 0.0f && start.outer == 0.0f);
    AURORE_CHECK(held.centred == 1.0f && std::fabs(held.opacity - 5.0f / 6.0f) < 0.001f);
    AURORE_CHECK(std::fabs((held.inner + held.outer) / 2 - 57.5f) < 0.01f); // half of 2.3 half diagonals of 50
    AURORE_CHECK(end.opacity < 0.001f && std::fabs((end.inner + end.outer) / 2 - 115.0f) < 0.01f);
    AURORE_CHECK_EQ(aurore::rippleAt(0.13f, 60, 80).opacity, 1.0f);
}

// DropdownMenu: as wide as its lines, against its anchor, its lines from edge to edge
AURORE_TEST(android_menu_is_as_wide_as_its_lines)
{
    MaterialRow row(false);
    auto width = [&row](std::initializer_list<const char*> lines, aurore::View* anchor)
    {
        auto* menu                   = new aurore::ContextMenu(anchor);
        aurore::ContextMenuItem* one = nullptr;
        for (const char* line : lines)
            one = menu->addItem(line, [] {});
        menu->open();
        row.h.settle();
        const aurore::Rect f = one->getFrame(), panel = one->getParent()->getFrame();
        AURORE_CHECK_EQ(f.getHeight(), 48.0f);
        AURORE_CHECK_EQ(f.getWidth(), panel.getWidth());
        AURORE_CHECK_EQ(panel.getHeight(), 16.0f + 48.0f * lines.size());
        AURORE_CHECK(std::fabs(panel.getMinY() - anchor->getFrame().getMaxY()) < 1.0f);
        AURORE_CHECK(std::fabs(panel.getMinX() - anchor->getFrame().getMinX()) < 1.0f);
        AURORE_CHECK(row.near(one, f.getWidth() - 4, 24, 0xf3edf7));
        row.h.tap(aurore::BUTTON_B);
        row.h.settle();
        return panel.getWidth();
    };
    // It grows from its anchor: its top stays there while it opens (from the middle, it would start 11 lower)
    auto* menu = new aurore::ContextMenu(row.first);
    auto* line = menu->addItem("Cut", [] {});
    auto* last = menu->addItem("Copy", [] {});
    menu->open();
    row.h.advance(50);
    const aurore::Rect opening = line->getParent()->getFrame();
    row.h.settle();
    const aurore::Rect open = line->getParent()->getFrame();
    AURORE_CHECK(opening.getMinY() < open.getMinY() - 0.5f && opening.getMinY() > open.getMinY() - 12.0f);
    AURORE_CHECK_EQ(last->getFrame().getMinY(), line->getFrame().getMaxY());
    row.h.tap(aurore::BUTTON_B);
    row.h.settle();
    AURORE_CHECK_EQ(width({ "Cut", "Copy" }, row.first), 112.0f);
    const float middle = width({ "Cut", "Add to the list of games" }, row.first);
    AURORE_CHECK(middle > 112.0f && middle < 280.0f);
    // Too long: it goes on under itself, in lines of 20
    menu       = new aurore::ContextMenu(row.first);
    auto* cut  = menu->addItem("Cut", [] {});
    auto* wrap = menu->addItem("A line that is far too long to be shown whole in a menu, and that goes on for a third line", [] {});
    menu->open();
    row.h.settle();
    AURORE_CHECK_EQ(wrap->getWidth(), 280.0f);
    AURORE_CHECK_EQ(cut->getHeight(), 48.0f);
    AURORE_CHECK_EQ(wrap->getHeight(), 60.0f);
    AURORE_CHECK_EQ(wrap->getParent()->getHeight(), 16.0f + 48.0f + 60.0f);
}

// Kirigami's passive notification: its sizes and its place, against its own render. The oldest
// is at the bottom, three at most, and each falls to a press
AURORE_TEST(kde_notifications_stack_as_kirigamis)
{
    const float w = aurore::Application::ORIGINAL_WINDOW_WIDTH, h = aurore::Application::ORIGINAL_WINDOW_HEIGHT;
    for (const bool dark : { false, true })
    {
        Harness ui;
        ui.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        ForcedProfile forced("kde");
        ui.push(new aurore::Activity(new aurore::Box()));
        ui.settle();
        auto shown = []
        { return aurore::Application::getNotificationManager()->getChildren(); };
        int undone = 0;
        aurore::Application::notify("Settings saved");
        aurore::Application::notify("Moved to the trash", { "Undo", [&undone]
                                                              { undone++; } });
        ui.advance(400);
        AURORE_CHECK_EQ(shown().size(), (size_t)2);
        if (shown().size() != 2)
            return;
        auto* action             = dynamic_cast<aurore::Notification*>(shown()[0]);
        const aurore::Rect above = shown()[0]->getFrame(), below = shown()[1]->getFrame();
        AURORE_CHECK_EQ(below.getHeight(), 34.0f);
        AURORE_CHECK_EQ(below.getMaxY(), h - 8);
        AURORE_CHECK(std::fabs(below.getMidX() - w / 2) <= 0.5f);
        AURORE_CHECK_EQ(above.getHeight(), 50.0f);
        AURORE_CHECK_EQ(above.getMaxY(), below.getMinY() - 4);
        const aurore::Rect button = action->getAction()->getFrame();
        AURORE_CHECK(button.getWidth() == 84.0f && button.getHeight() == 34.0f && above.getMaxX() - button.getMaxX() == 8.0f);
        AURORE_CHECK(ui.matchesReference(dark ? "kde_notifications_dark" : "kde_notifications", aurore::Rect(w / 2 - 240, h - 130, 480, 130)));
        // The fill of its render, at 90 % over the window: 3d4145 and 202326
        const auto shot      = ui.screenshot();
        const auto fill      = shot.at((int)below.getMinX() + 20, (int)below.getMinY() + 3);
        const int want[2][3] = { { 0x3d, 0x41, 0x45 }, { 0x20, 0x23, 0x26 } };
        for (int i = 0; i < 3; i++)
            AURORE_CHECK(std::abs((int)fill[i] - want[dark][i]) <= 1);

        // A long text goes on under itself, at 450
        aurore::Application::notify("The backup could not be sent to the server, it is kept on the card and will be sent again as soon as the network is back");
        ui.advance(400);
        AURORE_CHECK(shown()[0]->getWidth() == 450.0f && shown()[0]->getHeight() == 52.0f);
        // The fourth sends the oldest away
        aurore::View* oldest = shown().back();
        aurore::Application::notify("A fourth one");
        ui.advance(400);
        AURORE_CHECK_EQ(shown().size(), (size_t)3);
        AURORE_CHECK(shown().back() != oldest);

        // The button does what it says, once; a press elsewhere on one only closes it
        for (const bool onButton : { true, false })
        {
            const size_t before      = shown().size();
            auto* target             = dynamic_cast<aurore::Notification*>(shown().back());
            const aurore::Rect where = onButton ? target->getAction()->getFrame() : target->getFrame();
            ui.touchDown(where.getMinX() + 12, where.getMidY());
            ui.step(2);
            ui.touchUp();
            ui.advance(400);
            AURORE_CHECK_EQ(shown().size(), before - 1);
            AURORE_CHECK_EQ(undone, 1);
        }
        ui.advance(7500);
        AURORE_CHECK(shown().empty());
    }
}

// Its three movements, frame by frame, against the curves of the QML: 54 down in out-cubic, away
// in in-cubic, and what was over it down in in-out-cubic
AURORE_TEST(kde_notifications_move_as_kirigamis)
{
    Harness ui;
    ForcedProfile forced("kde");
    ui.push(new aurore::Activity(new aurore::Box()));
    ui.settle();
    const float h = aurore::Application::ORIGINAL_WINDOW_HEIGHT;
    aurore::Application::notify("Settings saved");
    ui.advance(1000);
    aurore::Application::notify("Another");
    const auto& shown = aurore::Application::getNotificationManager()->getChildren();
    auto *top = dynamic_cast<aurore::Notification*>(shown[0]), *low = dynamic_cast<aurore::Notification*>(shown[1]);
    int moving = 0;
    for (int i = 0; i < 16; i++)
    {
        ui.step(1);
        const float t = std::min(top->timeoutTimer.getValue(), 1.0f), left = 1.0f - t;
        AURORE_CHECK(std::fabs(top->getY() - (h - 8 - 34 - 4 - 34 - 54 * left * left * left)) < 0.6f);
        AURORE_CHECK(std::fabs(top->getAlpha() - (1 - left * left * left)) < 0.02f);
        moving += t > 0 && t < 1;
    }
    AURORE_CHECK(moving >= 8);
    ui.advance(7000 - 1000 - 16 * 17 - 100); // up to the first one's end
    moving     = 0;
    float last = top->getY();
    for (int i = 0; i < 40 && shown.size() == 2; i++)
    {
        const float t = low->timeoutTimer.getValue() - 1.0f;
        if (t > 0)
        {
            moving++;
            const float drop = t < 0.5f ? 4 * t * t * t : 1 - 4 * (1 - t) * (1 - t) * (1 - t);
            AURORE_CHECK(std::fabs(top->getY() - (h - 8 - 34 - 38 + 38 * drop)) < 0.6f);
            AURORE_CHECK(std::fabs(low->getScaleY() - (1 - t * t * t)) < 0.02f);
        }
        ui.step(1);
        AURORE_CHECK(top->getY() >= last - 0.01f); // no jump back when the other is gone
        last = top->getY();
    }
    AURORE_CHECK(moving >= 8);
    AURORE_CHECK_EQ(shown.size(), (size_t)1);
    AURORE_CHECK_EQ(top->getY(), h - 8 - 34);
}

// The mouse over it stops its time, which starts again whole
AURORE_TEST(a_platforms_notification_stays_under_the_mouse)
{
    for (const char* profile : { "kde", "windows" })
    {
        Harness ui;
        ForcedProfile forced(profile);
        ui.push(new aurore::Activity(new aurore::Box()));
        ui.settle();
        const auto& shown = aurore::Application::getNotificationManager()->getChildren();
        aurore::Application::notify("Settings saved");
        ui.advance(500);
        const aurore::Rect frame = shown.front()->getFrame();
        ui.mouseMove(frame.getMinX() + 20, frame.getMidY());
        ui.advance(12000);
        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        ui.mouseMove(100, 100);
        ui.advance(3500);
        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        ui.advance(4500);
        AURORE_CHECK(shown.empty());
    }
}

// Snackbar: 48 high and 624 wide at most, 12 over the bottom edge, gone by itself
AURORE_TEST(android_snackbar_has_the_sizes_of_material)
{
    MaterialRow row(true);
    aurore::Application::notify("Saved to the library");
    row.h.advance(600);
    const auto shot = row.h.screenshot();
    const float w = aurore::Application::ORIGINAL_WINDOW_WIDTH, h = aurore::Application::ORIGINAL_WINDOW_HEIGHT;
    auto is = [&shot](float x, float y, int rgb)
    {
        const auto pixel = shot.at((int)x, (int)y);
        for (int i = 0; i < 3; i++)
            if (std::abs((int)pixel[i] - (rgb >> (16 - 8 * i) & 0xff)) > 2)
                return false;
        return true;
    };
    AURORE_CHECK(is(w / 2 + 200, h - 12 - 2, 0xe6e0e9) && is(w / 2 + 200, h - 12 - 46, 0xe6e0e9));
    AURORE_CHECK(!is(w / 2 + 200, h - 10, 0xe6e0e9) && !is(w / 2 + 200, h - 12 - 50, 0xe6e0e9));
    AURORE_CHECK(is(w / 2 - 310, h - 36, 0xe6e0e9) && !is(w / 2 - 314, h - 36, 0xe6e0e9));
}

// One at a time: the next one waits for the first to leave. Its button is reached by a
// finger and a mouse, over the screen, and takes no focus
AURORE_TEST(android_snackbars_wait_for_their_turn)
{
    const float w = aurore::Application::ORIGINAL_WINDOW_WIDTH, h = aurore::Application::ORIGINAL_WINDOW_HEIGHT;
    for (const bool mouse : { false, true })
    {
        MaterialRow row(true);
        int undone = 0;
        auto find  = [&row]
        { return aurore::Application::getNotificationManager()->getChildren(); };
        aurore::Application::notify("Moved to the trash", { "Undo", [&undone]
                                                              { undone++; } });
        aurore::Application::notify("Saved to the library");
        row.h.advance(600);
        AURORE_CHECK_EQ(find().size(), (size_t)1);
        aurore::View* focus = row.h.focus();
        auto* shown         = dynamic_cast<aurore::Notification*>(find().front());
        AURORE_CHECK(shown != nullptr && shown->getAction() != nullptr);
        if (!shown || !shown->getAction())
            continue;
        const aurore::Rect button = shown->getAction()->getFrame();
        AURORE_CHECK_EQ(button.getHeight(), 40.0f);
        AURORE_CHECK(std::fabs(button.getMaxX() - (w / 2 + 312 - 8)) < 1.5f && std::fabs(button.getMidY() - (h - 12 - 24)) < 1.0f);
        AURORE_CHECK(row.h.matchesReference("android_snackbar_action", aurore::Rect(w / 2 - 330, h - 80, 660, 80)));
        // A button is there longer than the four seconds of a text alone
        row.h.advance(5000);
        AURORE_CHECK(find().size() == 1 && find().front() == shown);
        // Not tapAt() nor mouseClick(): they run until nothing moves, the next one is gone by then
        const aurore::Point middle(button.getMidX(), button.getMidY());
        for (const bool down : { true, false })
        {
            if (mouse)
                row.h.platform()->getHeadlessInput()->setMouse(middle, down);
            else if (down)
                row.h.touchDown(middle.x, middle.y);
            else
                row.h.touchUp();
            row.h.step(2);
        }
        row.h.advance(600);
        AURORE_CHECK_EQ(undone, 1);
        AURORE_CHECK(row.h.focus() == focus);
        AURORE_CHECK_EQ(find().size(), (size_t)1);
        auto* next = find().empty() ? nullptr : dynamic_cast<aurore::Notification*>(find().front());
        AURORE_CHECK(next != nullptr && next->getAction() == nullptr);
        row.h.advance(6000);
        AURORE_CHECK(find().empty());
    }
}

// A text of two lines: 68 high
AURORE_TEST(android_snackbar_takes_two_lines)
{
    MaterialRow row(true);
    aurore::Application::notify("The backup could not be sent to the server, it is kept on the card and will be sent again as soon as the network is back");
    row.h.advance(600);
    const auto& shown = aurore::Application::getNotificationManager()->getChildren();
    AURORE_CHECK_EQ(shown.size(), (size_t)1);
    if (!shown.empty())
        AURORE_CHECK_EQ(shown.front()->getHeight(), 68.0f);
}

// AlertDialog: its sizes, its container's colour and its buttons, against Compose's own render
AURORE_TEST(android_dialog_is_an_alert_dialog)
{
    for (const bool dark : { false, true })
    {
        MaterialRow row(dark);
        auto ask = [&row](const char* text, const char* one, const char* other)
        {
            auto* dialog = new aurore::Dialog(text);
            dialog->addButton(one, [] {});
            dialog->addButton(other, [] {});
            dialog->open();
            row.h.settle();
            return dialog;
        };
        aurore::Dialog* dialog = ask("Delete this profile?", "Cancel", "Delete");
        aurore::View *card = dialog->getAppletFrame(), *last = dialog->getView("aurore/dialog/button2");
        const aurore::Rect f = card->getFrame(), cancel = dialog->getView("aurore/dialog/button1")->getFrame(), remove = last->getFrame();
        AURORE_CHECK_EQ(f.getWidth(), 280.0f);
        AURORE_CHECK_EQ(f.getHeight(), 140.0f);
        AURORE_CHECK_EQ(card->getCornerRadius(), 28.0f);
        AURORE_CHECK_EQ(remove.getHeight(), 40.0f);
        AURORE_CHECK(std::fabs(f.getMaxX() - remove.getMaxX() - 24.0f) < 0.6f && std::fabs(remove.getMinX() - cancel.getMaxX() - 8.0f) < 0.6f);
        AURORE_CHECK(std::fabs(f.getMaxY() - remove.getMaxY() - 28.0f) < 0.6f);
        AURORE_CHECK(row.near(card, 20, 120, dark ? 0x2b2930 : 0xece6f0));
        // A text button: nothing at rest, 8 % of the accent under the pointer
        AURORE_CHECK(row.near(last, 20, 6, dark ? 0x2b2930 : 0xece6f0));
        row.h.mouseMove(remove.getMidX(), remove.getMidY());
        row.h.settle();
        AURORE_CHECK(row.near(last, 20, 6, dark ? 0x383541 : 0xe1daea));
        dialog->close();
        row.h.settle();

        // Too wide for one line: one above another at the end, the first at the bottom
        dialog                  = ask("Leave?", "Keep everything that is on the card, and what goes with it", "Delete everything that is on the card");
        const aurore::Rect keep = dialog->getView("aurore/dialog/button1")->getFrame(), all = dialog->getView("aurore/dialog/button2")->getFrame();
        AURORE_CHECK_EQ(dialog->getAppletFrame()->getWidth(), 560.0f);
        AURORE_CHECK(std::fabs(keep.getMinY() - all.getMaxY() - 8.0f) < 0.6f);
        AURORE_CHECK(std::fabs(keep.getMaxX() - all.getMaxX()) < 0.6f && keep.getMinX() < all.getMinX() - 20.0f);
        dialog->close();
        row.h.settle();
    }
}

// ListItem: the value under the title, the tint of the pointer and the ripple over the whole row
AURORE_TEST(android_rows_are_list_items)
{
    for (const bool dark : { false, true })
    {
        MaterialRow row(dark);
        auto* page   = new aurore::Box(aurore::Axis::COLUMN);
        auto* title  = new aurore::Header();
        auto* value  = new aurore::DetailCell();
        auto* alone  = new aurore::DetailCell();
        auto* choice = new aurore::RadioCell();
        page->setPadding(40);
        title->setTitle("Sound");
        value->setText("Storage");
        value->setDetailText("12 GB");
        value->registerClickAction([](aurore::View*)
            { return true; });
        alone->setText("Output");
        choice->title->setText("Mono");
        choice->setSelected(true);
        for (aurore::View* view : std::initializer_list<aurore::View*> { title, value, alone, choice })
            page->addView(view);
        row.h.push(new aurore::Activity(page));
        row.h.settle();
        AURORE_CHECK_EQ(title->getHeight(), 44.0f);
        AURORE_CHECK_EQ(value->getHeight(), 72.0f);
        AURORE_CHECK_EQ(alone->getHeight(), 56.0f);
        AURORE_CHECK_EQ(value->title->getY() - value->getY(), 18.0f); // 14 down, 4 in its line of 24
        AURORE_CHECK_EQ(value->detail->getY() - value->getY(), 41.0f); // 38 down, 3 in its line of 20
        AURORE_CHECK_EQ(value->detail->getX(), value->title->getX());
        AURORE_CHECK_EQ(choice->checkbox->getX() - choice->getX(), 18.0f);
        AURORE_CHECK_EQ(choice->title->getX() - choice->getX(), 52.0f);
        AURORE_CHECK_EQ(value->getAccessibilityValue(), std::string("12 GB"));
        value->setDetailText("");
        row.h.settle();
        AURORE_CHECK_EQ(value->getHeight(), 56.0f);
        value->detail->setText("13 GB"); // on the label itself, as an app may
        row.h.settle();
        AURORE_CHECK_EQ(value->getHeight(), 72.0f);

        const aurore::Rect f = value->getFrame();
        const int ground = dark ? 0x141218 : 0xfef7ff, hovered = dark ? 0x242228 : 0xece5ee;
        row.h.mouseMove(f.getMidX(), f.getMidY());
        row.h.settle();
        AURORE_CHECK(row.near(value, 400, 36, hovered));
        AURORE_CHECK(row.near(value, 400, 1, hovered) && row.near(value, 1, 36, hovered)); // from edge to edge
        AURORE_CHECK(row.near(value, 2, 2, ground)); // but for its corners, of 12 then
        row.h.mouseMove(10, 700);
        row.h.settle();
        AURORE_CHECK(row.near(value, 400, 36, ground));
        row.h.touchDown(f.getMinX() + 100, f.getMidY());
        row.h.advance(180);
        const auto shot = row.h.screenshot();
        const auto at = shot.at((int)f.getMinX() + 130, (int)f.getMidY()), far = shot.at((int)f.getMaxX() - 40, (int)f.getMidY());
        AURORE_CHECK(std::abs((int)at[0] - (int)far[0]) > 6);
        row.h.touchUp();
        row.h.settle();
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
