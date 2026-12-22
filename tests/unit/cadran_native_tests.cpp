// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// What Cadran draws itself, under a desktop's profile: the platform's own
// buttons, chips, badges, counts and corners (docs/cadran.md); its own look
// under every other one.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/cadran/view/tab_badge.hpp>
#include <aurore/cadran/view/tool_chip.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cstdlib>
#include <string>

using aurore::test::Harness;
namespace kit = cadran::kit;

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

struct Pieces
{
    aurore::Button *primary, *plain, *remove;
    aurore::IconButton *icon, *with_icon;
    aurore::Box *chip, *pill, *warn, *card;
    ToolChip *tool, *tool_on;
};

aurore::Box* row(aurore::Box* page)
{
    auto* box = new aurore::Box(aurore::Axis::ROW);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setGap(12);
    page->addView(box);
    return box;
}

void clickable(aurore::View* view)
{
    view->registerClickAction([](aurore::View*)
        { return true; });
    view->addGestureRecognizer(new aurore::TapGestureRecognizer(view));
}

Pieces open(Harness& h)
{
    Pieces p {};
    auto* page = new aurore::Box(aurore::Axis::COLUMN);
    page->setPadding(32);
    page->setGap(16);
    page->setThemeColor("backgroundColor", "aurore/background");

    aurore::Box* buttons = row(page);
    const auto button    = [&](const char* text, cadran::Emphasis emphasis)
    {
        auto* b = new aurore::Button();
        b->setText(text);
        cadran::style_button(b, emphasis);
        clickable(b);
        buttons->addView(b);
        return b;
    };
    p.primary = button("Primary", cadran::Emphasis::PRIMARY);
    p.plain   = button("Plain", cadran::Emphasis::NONE);
    p.remove  = button("Remove", cadran::Emphasis::DANGER);
    for (const bool words : { true, false })
    {
        auto* b = new aurore::IconButton();
        b->setIconView(kit::icon("download", 22, "cadran/text"));
        b->setText(words ? "Download" : "");
        cadran::style_button(b);
        buttons->addView(b);
        (words ? p.with_icon : p.icon) = b;
    }

    aurore::Box* chips = row(page);
    p.chip             = kit::chip("15 min");
    clickable(p.chip);
    chips->addView(p.chip);
    for (const bool on : { false, true })
    {
        auto* chip = new ToolChip("list", "Sort");
        chip->set_value(on ? "Size" : "Name");
        chip->set_active(on);
        clickable(chip);
        chips->addView(chip);
        (on ? p.tool_on : p.tool) = chip;
    }

    aurore::Box* pills = row(page);
    p.pill             = kit::pill("12 days in a row", "cadran/teal");
    p.warn             = kit::pill("3 updates", "cadran/amber");
    pills->addView(p.pill);
    pills->addView(p.warn);
    for (const int count : { 3, 12 })
    {
        auto* badge = new TabBadge();
        badge->set_count(count);
        pills->addView(badge);
    }

    p.card = kit::card(false, false);
    p.card->setWidth(200);
    p.card->setHeight(80);
    page->addView(p.card);
    h.push(new aurore::Activity(page));
    h.settle();
    h.tap(aurore::BUTTON_LEFT); // the focus shows with keys
    h.advance(600); // the counts pop in
    return p;
}

int colour(Harness& h, aurore::View* view, float dx, float dy)
{
    const aurore::Rect f = view->getFrame();
    const auto image     = h.screenshot();
    const auto at        = image.at((int)(f.getMinX() + dx), (int)(f.getMinY() + dy));
    return at[0] << 16 | at[1] << 8 | at[2];
}

bool near(int got, int want)
{
    for (const int shift : { 0, 8, 16 })
        if (std::abs(((got >> shift) & 0xff) - ((want >> shift) & 0xff)) > 2)
        {
            std::printf("  #%06x, not #%06x\n", got, want);
            return false;
        }
    return true;
}

// The middle of the left side, inside the outline and before the words
int left(Harness& h, aurore::View* view) { return colour(h, view, 3, view->getHeight() / 2); }

struct Look
{
    const char* profile;
    bool dark;
    int chip, hovered, held; ///< a chip's fill
    int on; ///< a checked one's
    int remove; ///< the button that removes
    int ok, warn; ///< the badges'
};

} // namespace

AURORE_TEST(cadran_corners_follow_the_desktop)
{
    Harness h;
    struct Corners
    {
        const char* profile;
        float icon, row, card, top, modal;
    };
    for (const Corners& c : { Corners { "aurore", 12, 14, 20, 22, 24 }, Corners { "switch", 12, 14, 20, 22, 24 }, Corners { "windows", 4, 4, 8, 8, 8 },
             Corners { "gnome", 9, 12, 12, 12, 18 }, Corners { "kde", 5, 5, 5, 5, 5 } })
    {
        ForcedProfile forced(c.profile);
        AURORE_CHECK_EQ(kit::corner(kit::RADIUS_ICON), c.icon);
        AURORE_CHECK_EQ(kit::corner(kit::RADIUS_ROW), c.row);
        AURORE_CHECK_EQ(kit::corner(kit::RADIUS_CARD), c.card);
        AURORE_CHECK_EQ(kit::corner(kit::RADIUS_TOP), c.top);
        AURORE_CHECK_EQ(kit::corner(kit::RADIUS_MODAL), c.modal);
    }
}

AURORE_TEST(cadran_keeps_its_own_look_elsewhere)
{
    for (const char* profile : { "aurore", "switch" })
    {
        Harness h;
        ForcedProfile forced(profile);
        const Pieces p = open(h);
        AURORE_CHECK_EQ(p.plain->getHeight(), 56.0f);
        AURORE_CHECK_EQ(p.with_icon->getHeight(), 56.0f);
        AURORE_CHECK_EQ(p.chip->getHeight(), 48.0f);
        AURORE_CHECK_EQ(p.chip->getCornerRadius(), 24.0f);
        AURORE_CHECK_EQ(p.tool->getHeight(), 42.0f);
        AURORE_CHECK_EQ(p.pill->getHeight(), 30.0f);
        AURORE_CHECK_EQ(p.card->getCornerRadius(), 20.0f);
        AURORE_CHECK(p.card->getElevation() == aurore::ElevationRole::NONE);
    }
}

AURORE_TEST(cadran_pieces_have_the_size_of_the_desktop)
{
    struct Size
    {
        const char* profile;
        float button, icon, chip, badge;
    };
    for (const Size& s : { Size { "windows", 32, 32, 32, 20 }, Size { "gnome", 34, 34, 34, 24 }, Size { "kde", 34, 32, 28, 23 } })
    {
        Harness h;
        ForcedProfile forced(s.profile);
        const Pieces p = open(h);
        for (aurore::View* button : { (aurore::View*)p.primary, (aurore::View*)p.plain, (aurore::View*)p.remove, (aurore::View*)p.with_icon })
            AURORE_CHECK_EQ(button->getHeight(), s.button);
        AURORE_CHECK_EQ(p.icon->getHeight(), s.icon);
        AURORE_CHECK_EQ(p.icon->getWidth(), s.icon);
        for (aurore::View* chip : { (aurore::View*)p.chip, (aurore::View*)p.tool, (aurore::View*)p.tool_on })
            AURORE_CHECK_EQ(chip->getHeight(), s.chip);
        AURORE_CHECK_EQ(p.pill->getHeight(), s.badge);
        AURORE_CHECK_EQ(p.warn->getHeight(), s.badge);
    }
}

// The colours of the platforms' own renders or stylesheets, over their page
AURORE_TEST(cadran_pieces_have_the_states_of_the_desktop)
{
    for (const Look& look : {
             Look { "windows", false, 0xfbfbfb, 0xf6f6f6, 0xf5f5f5, 0x0067c0, 0xc42b1c, 0xdff6dd, 0xfff4ce },
             Look { "windows", true, 0x2d2d2d, 0x323232, 0x272727, 0x4cc2ff, 0xff99a4, 0x393d1b, 0x433519 },
             Look { "gnome", false, 0xe6e6e7, 0xdcdcdd, 0xbebec0, 0xbebec0, 0xf2d5d5, 0xd5e7de, 0xeae1d5 },
             Look { "gnome", true, 0x38383c, 0x434346, 0x646467, 0x646467, 0x433335, 0x2f403a, 0x433a2c },
             Look { "kde", false, 0xeff0f1, 0xeff0f1, 0xbadcef, 0xcbe3ef, 0xf5d7da, 0xc7e3d4, 0xf0d7c1 },
             Look { "kde", true, 0x202326, 0x202326, 0x294d61, 0x263f4d, 0x4c3237, 0x213f32, 0x4b331e } })
    {
        std::printf("%s %s\n", look.profile, look.dark ? "dark" : "light");
        Harness h;
        h.platform()->setThemeVariant(look.dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        ForcedProfile forced(look.profile);
        const Pieces p = open(h);
        AURORE_CHECK(near(left(h, p.chip), look.chip));
        AURORE_CHECK(near(left(h, p.tool_on), look.on));
        AURORE_CHECK(near(left(h, p.remove), look.remove));
        AURORE_CHECK(near(left(h, p.pill), look.ok));
        AURORE_CHECK(near(left(h, p.warn), look.warn));
        AURORE_CHECK(h.matchesReference(std::string("cadran_") + look.profile + (look.dark ? "_dark" : "")));

        const aurore::Rect at = p.chip->getFrame();
        h.mouseMove(at.getMidX(), at.getMidY());
        h.settle();
        AURORE_CHECK(near(left(h, p.chip), look.hovered));
        h.touchDown(at.getMidX(), at.getMidY());
        h.advance(400);
        AURORE_CHECK(near(left(h, p.chip), look.held));
        h.touchUp();
        h.settle();
    }
}

// A chip turned on or off fades to its other look, in the toolkit's time
AURORE_TEST(cadran_tool_chip_fades_when_checked)
{
    Harness h;
    h.platform()->setThemeVariant(aurore::ThemeVariant::LIGHT);
    ForcedProfile forced("windows");
    const Pieces p = open(h);
    const int rest = left(h, p.tool) >> 16;
    p.tool->set_active(true);
    h.advance(48);
    const int soon = left(h, p.tool) >> 16;
    h.advance(200);
    const int on = left(h, p.tool) >> 16;
    AURORE_CHECK(rest > soon && soon > on);
    AURORE_CHECK_EQ(on, 0);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
