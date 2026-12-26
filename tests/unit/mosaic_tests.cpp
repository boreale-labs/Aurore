// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `mosaique` profile (docs/profiles.md, "The mosaic look"): the pieces of
// cadran/ui/mosaic.hpp on the screens they were drawn for, how the focus goes
// among them, their colours with each app's accent; and what the profile leaves
// alone in the others. The landscape is drawn here: an app's pictures are its
// own.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/cadran/ui/mosaic.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using aurore::test::Harness;
namespace mosaic = cadran::mosaic;
using mosaic::Tone;

namespace
{

// Pulka's, and its ink on light surfaces
constexpr const char *BLUE = "#4db8ff", *BLUE_INK = "#0a5c99";

// Under `mosaique`, in one theme and with one accent ("": the profile's)
struct Look
{
    explicit Look(Harness& h, bool dark = true, const std::string& accent = "")
    {
        cadran::install_theme();
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        AURORE_CHECK(aurore::Application::setProfileAccent("mosaique", accent, accent.empty() ? "" : BLUE_INK));
        aurore::Application::forceProfile("mosaique");
        aurore::Application::refreshProfile();
    }
    ~Look()
    {
        (void)aurore::Application::setProfileAccent("mosaique", "");
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

// A picture whose colour depends on how far down it is, `ridge` px of hills at its foot
int hills(bool dark)
{
    constexpr int WIDE = 640, HIGH = 310;
    std::vector<unsigned char> pixels(WIDE * HIGH * 4);
    for (int y = 0; y < HIGH; y++)
        for (int x = 0; x < WIDE; x++)
        {
            const float line   = 150 + 22 * std::sin(x * 0.021f) + 9 * std::sin(x * 0.083f + 1);
            const float down   = (float)y / HIGH;
            const bool land    = y > line && y < 202;
            const float sky[]  = { dark ? 12 + 20 * down : 200 + 40 * down, dark ? 30 + 70 * down : 215 + 10 * down, dark ? 60 + 60 * down : 245 - 20 * down };
            const float hill[] = { dark ? 16.0f : 150.0f, dark ? 50.0f : 160.0f, dark ? 70.0f : 200.0f };
            unsigned char* out = &pixels[(y * WIDE + x) * 4];
            for (int i = 0; i < 3; i++)
                out[i] = (unsigned char)(land ? hill[i] : sky[i]);
            // Gone before its foot, into the background
            out[3] = (unsigned char)(255 * std::clamp((HIGH - y) / 90.0f, 0.0f, 1.0f));
        }
    return nvgCreateImageRGBA(aurore::Application::getNVGContext(), WIDE, HIGH, 0, pixels.data());
}

mosaic::Tile* tile(const char* name, const char* icon, const char* state, Tone tone = Tone::QUIET, bool low = false)
{
    auto* t = new mosaic::Tile(name, icon, low);
    t->set_state(state, tone);
    t->registerClickAction([](aurore::View*)
        { return true; });
    return t;
}

// The frame of a screen: what is behind, a line at the top, the hints
aurore::Box* screen(const std::string& name, aurore::View* content, aurore::View* behind = mosaic::make_backdrop())
{
    auto* page = new aurore::Box(aurore::Axis::COLUMN);
    page->setThemeColor("backgroundColor", "aurore/background");
    page->addView(behind);
    aurore::Label* title = cadran::kit::display(name, 27);
    title->setHeight(84);
    title->setMargins(0, 44, 12, 44);
    page->addView(title);
    content->setGrow(1);
    content->setMargins(0, 44, 16, 44);
    page->addView(content);
    page->addView(new aurore::BottomBar());
    return page;
}

mosaic::Landscape* landscape(bool pictures)
{
    auto* behind = new mosaic::Landscape();
    if (pictures)
        behind->add_picture(0, 0, 1280, 620)->innerSetImage(hills(aurore::Application::getThemeVariant() == aurore::ThemeVariant::DARK));
    return behind;
}

struct Home
{
    mosaic::Grid* grid;
    mosaic::Stage* stage;
    std::vector<mosaic::Tile*> tiles;
    std::vector<aurore::View*> shortcuts;
};

// PlayGuard's main screen, as its mockup has it
Home guard_home(Harness& h, bool pictures = true)
{
    Home home;
    home.tiles = { tile("Activité", "activity", "Alice, Léo"), tile("Temps de jeu", "timer", "1 à vérifier", Tone::WARN),
        tile("Restrictions", "shield", "Enfant"), tile("Sécurité", "lock", "PIN non défini", Tone::DANGER),
        tile("Console", "gamepad", "À jour", Tone::ACCENT, true), tile("Préférences", "settings", "Français", Tone::QUIET, true) };
    home.stage = new mosaic::Stage("Aujourd’hui");
    home.stage->set_figure("40 min");
    home.stage->set_note("restantes sur 2 h");
    home.stage->set_offer("Temps en plus", "plus");
    home.stage->set_arc(80 / 120.0f);
    home.stage->registerClickAction([](aurore::View*)
        { return true; });
    home.grid = new mosaic::Grid();
    home.grid->add_row(364);
    home.grid->add_stack({ home.tiles[0], home.tiles[2] }, 278);
    home.grid->add(home.stage, 604);
    home.grid->add_stack({ home.tiles[1], home.tiles[3] }, 278);
    home.grid->add_row(96);
    home.grid->add(home.tiles[4]);
    home.grid->add(home.tiles[5]);
    home.grid->add_row(44);
    for (const auto& [icon, name, state] : { std::tuple { "timer", "Horloge réseau", "à régler" }, std::tuple { "history", "Historique", "" },
             std::tuple { "info", "À propos", "" } })
    {
        aurore::Box* s = mosaic::shortcut(icon, name, state);
        s->registerClickAction([](aurore::View*)
            { return true; });
        home.grid->add(s, 0);
        home.shortcuts.push_back(s);
    }
    h.push(new aurore::Activity(screen("PlayGuard", home.grid, landscape(pictures))));
    aurore::Application::giveFocus(home.stage);
    h.settle();
    return home;
}

aurore::View* focus() { return aurore::Application::getCurrentFocus(); }

} // namespace

AURORE_TEST(mosaique_main_screen)
{
    for (const bool dark : { true, false })
    {
        Harness h;
        Look look(h, dark);
        AURORE_CHECK(mosaic::wanted());
        const Home home = guard_home(h);
        AURORE_CHECK(focus() == home.stage);
        AURORE_CHECK(h.matchesReference(std::string("mosaique_home") + (dark ? "" : "_light")));
        AURORE_CHECK(h.cutTexts().empty());
        AURORE_CHECK(h.silentFocusables().empty());
    }
}

// An app's own accent; no picture, a day over, nothing to offer, a note alone
AURORE_TEST(mosaique_main_screen_in_its_other_states)
{
    for (const bool dark : { true, false })
    {
        Harness h;
        Look look(h, dark, BLUE);
        const Home home = guard_home(h, false);
        home.stage->set_offer("");
        home.stage->set_figure("0 min");
        home.stage->set_note("temps écoulé");
        home.stage->set_arc(1, Tone::WARN);
        home.tiles[0]->set_state("");
        h.tap(aurore::BUTTON_LEFT);
        AURORE_CHECK(h.settle()); // the state that went away does not scroll
        AURORE_CHECK(h.matchesReference(std::string("mosaique_home_blue") + (dark ? "" : "_light")));
        AURORE_CHECK(h.cutTexts().empty());

        home.stage->set_figure("");
        home.stage->set_note("Aucun temps de jeu n’est permis aujourd’hui sur cette console");
        home.stage->set_arc(-1);
        h.settle();
        AURORE_CHECK(!h.hasText("0 min"));
        AURORE_CHECK(h.cutTexts().empty());
    }
}

// The nearest tile that way, over rows and stacks cut differently
AURORE_TEST(mosaique_grid_navigation)
{
    Harness h;
    Look look(h);
    const Home home = guard_home(h);
    enum
    {
        ACTIVITY,
        TIMER,
        RESTRICTIONS,
        SECURITY,
        CONSOLE,
        PREFERENCES
    };
    const auto goes = [&](aurore::ControllerButton button, aurore::View* to, int line)
    {
        h.tap(button);
        if (focus() != to)
            aurore::test::reportFailure(__FILE__, line, "the focus is on " + h.focusText());
    };
    // Down the left side, then back up the same way
    goes(aurore::BUTTON_LEFT, home.tiles[ACTIVITY], __LINE__);
    goes(aurore::BUTTON_DOWN, home.tiles[RESTRICTIONS], __LINE__);
    goes(aurore::BUTTON_DOWN, home.tiles[CONSOLE], __LINE__);
    goes(aurore::BUTTON_DOWN, home.shortcuts[0], __LINE__);
    goes(aurore::BUTTON_UP, home.tiles[CONSOLE], __LINE__);
    goes(aurore::BUTTON_UP, home.tiles[RESTRICTIONS], __LINE__);
    goes(aurore::BUTTON_UP, home.tiles[ACTIVITY], __LINE__);
    // Across the stage and back, at the height of the tile left
    goes(aurore::BUTTON_DOWN, home.tiles[RESTRICTIONS], __LINE__);
    goes(aurore::BUTTON_RIGHT, home.stage, __LINE__);
    goes(aurore::BUTTON_RIGHT, home.tiles[SECURITY], __LINE__);
    goes(aurore::BUTTON_RIGHT, home.tiles[SECURITY], __LINE__); // nothing further
    goes(aurore::BUTTON_DOWN, home.tiles[PREFERENCES], __LINE__);
    goes(aurore::BUTTON_LEFT, home.tiles[CONSOLE], __LINE__);
    goes(aurore::BUTTON_DOWN, home.shortcuts[1], __LINE__);
    goes(aurore::BUTTON_LEFT, home.shortcuts[0], __LINE__);
    goes(aurore::BUTTON_DOWN, home.shortcuts[0], __LINE__);

    // A tile that hides is stepped over
    for (int i : { CONSOLE, PREFERENCES })
        home.tiles[i]->setVisibility(aurore::Visibility::GONE);
    h.settle();
    goes(aurore::BUTTON_UP, home.tiles[RESTRICTIONS], __LINE__);
    goes(aurore::BUTTON_DOWN, home.shortcuts[0], __LINE__);
}

AURORE_TEST(mosaique_tabs_and_column)
{
    Harness h;
    Look look(h);
    auto* body = new aurore::Box(aurore::Axis::ROW);
    body->setAlignItems(aurore::AlignItems::STRETCH);
    auto* column = new mosaic::Column();
    column->setWidth(300);
    column->add_group("Comptes");
    column->add("Tous", "11 h 05", mosaic::Column::Lead::ICON, "users");
    column->add("Alice", "6 h 55", mosaic::Column::Lead::INITIAL, "A");
    column->add("Léo", "4 h 10", mosaic::Column::Lead::INITIAL, "L");
    column->add_group("Période");
    column->add("Aujourd’hui", "", mosaic::Column::Lead::RADIO);
    column->add("7 derniers jours", "", mosaic::Column::Lead::RADIO);
    column->choose(0);
    column->choose(4);
    int chosen        = -1;
    column->on_choose = [&](int i)
    { chosen = i; };
    body->addView(column);

    auto* right = new aurore::Box(aurore::Axis::COLUMN);
    right->setGrow(1);
    right->setMarginLeft(36);
    right->setAlignItems(aurore::AlignItems::FLEX_START);
    auto* tabs = new mosaic::Tabs({ "Tout", "Mises à jour", "Nouveautés" });
    int shown = -1, changes = 0;
    tabs->on_change = [&](int i)
    {
        shown = i;
        changes++;
    };
    right->addView(tabs);
    body->addView(right);
    aurore::Box* page = screen("Activité", body);
    tabs->bind(page);
    h.push(new aurore::Activity(page));
    h.settle();

    // The tabs, wherever the focus is; they stop at both ends
    h.tap(aurore::BUTTON_LB);
    AURORE_CHECK_EQ(changes, 0);
    h.tap(aurore::BUTTON_RB);
    AURORE_CHECK_EQ(shown, 1);
    h.tap(aurore::BUTTON_RB, 3);
    AURORE_CHECK_EQ(shown, 2);
    AURORE_CHECK_EQ(changes, 2);
    AURORE_CHECK(h.tapView(h.findText("Mises à jour")));
    AURORE_CHECK_EQ(tabs->selected(), 1);
    // Wrapping, asked for: past the last is the first, before the first the last
    const int before = changes;
    tabs->wraps      = true;
    h.tap(aurore::BUTTON_RB, 2);
    AURORE_CHECK_EQ(tabs->selected(), 0);
    h.tap(aurore::BUTTON_LB);
    AURORE_CHECK_EQ(tabs->selected(), 2);
    tabs->select(3); // an index of no tab stays refused
    AURORE_CHECK_EQ(tabs->selected(), 2);
    tabs->wraps = false;
    tabs->select(1);
    changes = before;

    // One chosen in each group
    h.tap(aurore::BUTTON_DOWN); // back to the pad, which shows the focus again
    AURORE_CHECK(h.focusByText("Aujourd’hui"));
    h.tap(aurore::BUTTON_UP, 2);
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK_EQ(chosen, 1);
    AURORE_CHECK(column->is_chosen(1) && !column->is_chosen(0) && column->is_chosen(4));
    AURORE_CHECK(column->entry(9) == nullptr && !column->is_chosen(-1));
    column->set_count(2, "4 h 15");
    h.settle();
    AURORE_CHECK(h.hasText("4 h 15"));
    AURORE_CHECK(h.matchesReference("mosaique_column"));
    AURORE_CHECK(h.cutTexts().empty());
    AURORE_CHECK(h.silentFocusables().empty());

    // The screen's keys outlive the tabs
    right->removeView(tabs);
    h.settle();
    h.tap(aurore::BUTTON_RB);
    AURORE_CHECK_EQ(changes, 3);
}

// The first line of a sheet of actions, unless it is one that cannot be undone
AURORE_TEST(actions_open_on_a_line_that_loses_nothing)
{
    using Loss = ui::Choice::Tone;
    for (const char* profile : { "boreale", "horizon", "mosaique" })
    {
        Harness h;
        Look look(h);
        aurore::Application::forceProfile(profile);
        aurore::Application::refreshProfile();
        guard_home(h);
        const auto opened_on = [&](std::vector<ui::Choice> choices)
        {
            ui::pick_actions("Partie de test", choices);
            h.settle();
            const std::string at = h.focusText();
            h.tap(aurore::BUTTON_B);
            h.settle();
            return at;
        };
        const ui::Choice erase("Supprimer", [] {}, "trash", "", "", Loss::DANGER);
        AURORE_CHECK_EQ(opened_on({ { "Ouvrir", [] {} }, erase }), std::string("Ouvrir"));
        AURORE_CHECK_EQ(opened_on({ erase, { "Ouvrir", [] {} } }), std::string("Ouvrir"));
        AURORE_CHECK_EQ(opened_on({ erase }), std::string("Supprimer"));
    }
}

// Cadran's looks say their news under the page: nothing at the top, and one line of it
// stays over the footer's hints
AURORE_TEST(cadran_toasts_are_at_the_foot_of_the_screen)
{
    for (const char* profile : { "boreale", "horizon", "mosaique" })
    {
        Harness h;
        Look look(h);
        aurore::Application::forceProfile(profile);
        aurore::Application::refreshProfile();
        guard_home(h);
        aurore::Application::notify("Appuyez de nouveau sur B pour quitter");
        h.step(20);
        const auto& shown = aurore::Application::getNotificationManager()->getChildren();
        AURORE_CHECK_EQ(shown.size(), (size_t)1);
        if (shown.size() != 1)
            continue;
        const aurore::Rect card = shown[0]->getFrame();
        AURORE_CHECK(card.getMinY() >= aurore::Application::contentHeight - 73); // the footer's height
        AURORE_CHECK(card.getMaxY() <= aurore::Application::contentHeight);
        AURORE_CHECK(card.getWidth() < 560); // no wider than its text
        AURORE_CHECK(std::abs(card.getMidX() - aurore::Application::contentWidth / 2) < 1);
    }
}

// ui::pick() at the side of the screen, and nowhere but under this profile
AURORE_TEST(mosaique_picks_in_a_side_sheet)
{
    for (const bool dark : { true, false })
    {
        Harness h;
        Look look(h, dark);
        guard_home(h);
        h.tap(aurore::BUTTON_RIGHT); // the ring is not shown after a touch
        int picked      = -1;
        const auto open = [&]
        {
            ui::pick("Apparence", { "Boréale", "Mosaïque", "Console" }, 1, [&](int i)
                { picked = i; },
                true, { "Des listes, un menu à gauche", "De grandes tuiles", "" });
            h.settle();
        };
        open();
        AURORE_CHECK_EQ(h.focusText(), std::string("Mosaïque"));
        AURORE_CHECK(h.matchesReference(std::string("mosaique_sheet") + (dark ? "" : "_light")));
        AURORE_CHECK(h.cutTexts().empty());
        AURORE_CHECK(h.silentFocusables().empty());
        h.tap(aurore::BUTTON_DOWN);
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK_EQ(picked, 2);
        AURORE_CHECK(!h.hasText("Boréale"));

        // B, then a touch beside it, change nothing
        open();
        h.tap(aurore::BUTTON_B);
        h.settle();
        AURORE_CHECK(!h.hasText("Boréale"));
        open();
        h.tapAt(200, 300);
        h.settle();
        AURORE_CHECK(!h.hasText("Boréale"));
        AURORE_CHECK_EQ(picked, 2);
    }
}

// A list longer than the screen scrolls to the value in use
AURORE_TEST(mosaique_side_sheet_scrolls)
{
    Harness h;
    Look look(h);
    guard_home(h);
    std::vector<std::string> values;
    for (int i = 1; i <= 30; i++)
        values.push_back("Valeur " + std::to_string(i));
    ui::pick("Durée", values, 24, [](int) {});
    h.settle();
    AURORE_CHECK_EQ(h.focusText(), std::string("Valeur 25"));
    const aurore::Rect at = focus()->getFrame();
    AURORE_CHECK(at.getMinY() > 100 && at.getMaxY() < 640);
}

AURORE_TEST(mosaique_colours_can_be_read)
{
    for (const char* accent : { "", BLUE })
    {
        Harness h;
        Look look(h, true, accent);
        for (const aurore::ThemeVariant variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
            for (const std::string& line : aurore::Theme::checkContrast(variant))
                aurore::test::reportFailure(__FILE__, __LINE__, std::string(accent) + " " + line);
    }
}

// The accent an app gives is this profile's alone, and can be taken back
AURORE_TEST(mosaique_accent_stays_in_its_profile)
{
    Harness h;
    cadran::install_theme();
    const auto teal = [](const char* profile, const char* key = "cadran/teal_fill")
    {
        aurore::Application::forceProfile(profile);
        aurore::Application::refreshProfile();
        const NVGcolor c = aurore::Application::getTheme()[key];
        return ((int)std::lround(c.r * 255) << 16) | ((int)std::lround(c.g * 255) << 8) | (int)std::lround(c.b * 255);
    };
    const int before = teal("boreale");
    AURORE_CHECK_EQ(teal("mosaique"), 0x3fe0bd);
    AURORE_CHECK(aurore::Application::setProfileAccent("mosaique", BLUE));
    AURORE_CHECK_EQ(teal("mosaique"), 0x4db8ff);
    AURORE_CHECK_EQ(teal("boreale"), before);
    AURORE_CHECK(!mosaic::wanted());
    AURORE_CHECK(!aurore::Application::setProfileAccent("mosaique", "blue-ish"));
    AURORE_CHECK_EQ(teal("mosaique"), 0x4db8ff);
    // Its ink, on the light surfaces only
    AURORE_CHECK(!aurore::Application::setProfileAccent("mosaique", BLUE, "dark"));
    AURORE_CHECK(aurore::Application::setProfileAccent("mosaique", BLUE, BLUE_INK));
    h.platform()->setThemeVariant(aurore::ThemeVariant::LIGHT);
    AURORE_CHECK_EQ(teal("mosaique", "cadran/teal"), 0x0a5c99);
    AURORE_CHECK_EQ(teal("mosaique"), 0x4db8ff);
    h.platform()->setThemeVariant(aurore::ThemeVariant::DARK);
    AURORE_CHECK_EQ(teal("mosaique", "cadran/teal"), 0x4db8ff);
    AURORE_CHECK(aurore::Application::setProfileAccent("mosaique", ""));
    AURORE_CHECK_EQ(teal("mosaique"), 0x3fe0bd);
    aurore::Application::forceProfile("");
    aurore::Application::refreshProfile();
}

// The app's font is used once loaded, the usual one until then
AURORE_TEST(mosaique_takes_the_apps_font)
{
    Harness h;
    Look look(h);
    AURORE_CHECK(!mosaic::has_strong_face());
    AURORE_CHECK(!mosaic::load_strong_face("no/such/font.ttf"));
    AURORE_CHECK(!mosaic::has_strong_face());
    AURORE_CHECK(mosaic::load_strong_face(AURORE_ASSET("font/sora_bold_latin.ttf")));
    AURORE_CHECK(mosaic::has_strong_face());
    guard_home(h);
    auto* note = dynamic_cast<aurore::Label*>(h.findText("restantes sur 2 h"));
    AURORE_CHECK(note && note->getFont() == aurore::Application::getFont("cadran/strong"));
    AURORE_CHECK(h.cutTexts().empty());
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
