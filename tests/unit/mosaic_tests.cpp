// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `mosaique` profile (docs/profiles.md, "The mosaic look"): the pieces of
// cadran/ui/mosaic.hpp on the screens they were drawn for, how the focus goes
// among them, their colours with each app's accent; and what the profile leaves
// alone in the others. The pictures in the tiles are drawn here: the
// illustrations are the apps' own.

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

struct Rgb
{
    int r, g, b;
};

// A picture cut out of nothing: `at` gives a point's colour and how much of it
// there is, in a square from -1 to 1
int cut_out(const std::function<float(float, float, Rgb&)>& at)
{
    constexpr int SIZE = 256;
    std::vector<unsigned char> pixels(SIZE * SIZE * 4);
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
        {
            Rgb c { 0, 0, 0 };
            const float a      = std::clamp(at((x + 0.5f) / SIZE * 2 - 1, (y + 0.5f) / SIZE * 2 - 1, c), 0.0f, 1.0f);
            unsigned char* out = &pixels[(y * SIZE + x) * 4];
            out[0]             = c.r;
            out[1]             = c.g;
            out[2]             = c.b;
            out[3]             = (unsigned char)(a * 255);
        }
    return nvgCreateImageRGBA(aurore::Application::getNVGContext(), SIZE, SIZE, 0, pixels.data());
}

float inside(float distance) { return 0.5f - distance * 64; } // the edge over a pixel or two

constexpr Rgb GREY { 150, 160, 184 }, DARK { 36, 46, 66 };

// A dial: a grey case, a ring in the accent, a dark face
int dial(Rgb accent)
{
    return cut_out([accent](float x, float y, Rgb& c)
        {
        const float r = std::hypot(x, y);
        c             = r > 0.86f ? GREY : r > 0.62f ? accent
                                                     : DARK;
        if (std::abs(x) < 0.05f && y < 0.04f && y > -0.45f)
            c = { 240, 244, 250 };
        return inside(r - 0.98f); });
}

// Four bars, the second and the last in the accent
int bars(Rgb accent)
{
    return cut_out([accent](float x, float y, Rgb& c)
        {
        const int i = std::clamp((int)((x + 1) * 2), 0, 3);
        const float middle = -0.75f + i * 0.5f, top[] = { 0.25f, -0.25f, 0.0f, -0.9f };
        c = i % 2 ? accent : GREY;
        return inside(std::max(std::abs(x - middle) - 0.2f, top[i] - y)); });
}

// A cover: a slope under a sky, to its very corners
int cover(Rgb sky, Rgb ground)
{
    return cut_out([sky, ground](float x, float y, Rgb& c)
        {
        c = y > 0.2f + 0.25f * std::sin(x * 3) ? ground : sky;
        return 1.0f; });
}

mosaic::Tile* tile(mosaic::Grid* grid, const char* name, float share, const char* pill = "", Tone tone = Tone::ACCENT, int picture = 0,
    mosaic::Placement place = { 0 })
{
    auto* t = new mosaic::Tile(name);
    t->set_pill(pill, tone);
    t->registerClickAction([](aurore::View*)
        { return true; });
    if (picture)
        t->add_picture(place)->innerSetImage(picture);
    grid->add(t, share);
    return t;
}

// The frame of the look's screens: the light, a line at the top, the hints
aurore::Box* screen(const std::string& name, aurore::View* content)
{
    auto* page = new aurore::Box(aurore::Axis::COLUMN);
    page->setThemeColor("backgroundColor", "aurore/background");
    page->addView(mosaic::make_backdrop());
    aurore::Label* title = cadran::kit::display(name, 34, "cadran/teal");
    title->setMargins(28, 44, 20, 44);
    page->addView(title);
    content->setGrow(1);
    content->setMargins(0, 44, 24, 44);
    page->addView(content);
    page->addView(new aurore::BottomBar());
    return page;
}

struct Home
{
    mosaic::Grid* grid;
    std::vector<mosaic::Tile*> tiles;
    std::vector<aurore::View*> shortcuts;
};

// PlayGuard's main screen, as its mockup has it
Home guard_home(Harness& h, Rgb accent = { 43, 224, 174 })
{
    Home home;
    home.grid = new mosaic::Grid();
    home.grid->add_row(268);
    auto* today = tile(home.grid, "Aujourd’hui", 560, "", Tone::WHITE, dial(accent), { 270, -30, -40 });
    today->set_filled(true);
    today->set_figure("40 min");
    today->set_note("restantes · joué 1 h 20 sur 2 h");
    today->set_pill("Temps en plus", Tone::WHITE, "plus");
    home.tiles = { today,
        tile(home.grid, "Activité", 300, "Alice, Léo", Tone::ACCENT, bars(accent), { 200, -30, 0 }),
        tile(home.grid, "Temps\nde jeu", 300, "2 h le mardi", Tone::ACCENT, dial(accent), { 180, -60, -20 }) };
    home.grid->add_row();
    home.tiles.push_back(tile(home.grid, "Restrictions", 1, "Enfant · 12 ans", Tone::ACCENT, dial(accent), { 150, -50, -40, 8 }));
    home.tiles.push_back(tile(home.grid, "Sécurité", 1, "PIN défini", Tone::QUIET));
    home.tiles.push_back(tile(home.grid, "Console", 1, "1 à vérifier", Tone::WARN));
    home.tiles.push_back(tile(home.grid, "Préférences", 1, "Hors ligne", Tone::DANGER));
    home.grid->add_row(46);
    for (const auto& [icon, name, state] : { std::tuple { "timer", "Horloge réseau", "à régler" }, std::tuple { "history", "Historique", "" },
             std::tuple { "info", "À propos", "" } })
    {
        aurore::Box* s = mosaic::shortcut(icon, name, state);
        s->registerClickAction([](aurore::View*)
            { return true; });
        home.grid->add(s, 0);
        home.shortcuts.push_back(s);
    }
    h.push(new aurore::Activity(screen("PlayGuard", home.grid)));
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
        AURORE_CHECK(focus() == home.tiles[0]);
        AURORE_CHECK(h.matchesReference(std::string("mosaique_home") + (dark ? "" : "_light")));
        AURORE_CHECK(h.cutTexts().empty());
        AURORE_CHECK(h.silentFocusables().empty());
    }
}

// Pulka's: its own accent, covers in a tile, a filled tile that is not the first
AURORE_TEST(mosaique_main_screen_in_the_apps_own_accent)
{
    for (const bool dark : { true, false })
    {
        Harness h;
        Look look(h, dark, BLUE);
        const Rgb blue { 77, 184, 255 };
        auto* grid = new mosaic::Grid();
        grid->add_row(268);
        auto* catalog = tile(grid, "Catalogue", 540, "14 nouveaux jeux", Tone::ACCENT, bars(blue), { 250, -20, 0 });
        catalog->set_note("Étagère du salon\nsur ce réseau");
        auto* library = tile(grid, "Bibliothèque", 310, "4 mises à jour");
        for (const auto& [place, sky, ground] : { std::tuple { mosaic::Placement { 150, 90, 20, -12, 12 }, Rgb { 160, 210, 240 }, Rgb { 80, 150, 70 } },
                 std::tuple { mosaic::Placement { 150, -20, 40, 9, 12 }, Rgb { 120, 60, 50 }, Rgb { 90, 170, 60 } },
                 std::tuple { mosaic::Placement { 150, 30, -30, 2, 12 }, Rgb { 30, 24, 60 }, Rgb { 180, 80, 110 } } })
            library->add_picture(place)->innerSetImage(cover(sky, ground));
        tile(grid, "Homebrews", 310, "1 mise à jour");
        grid->add_row();
        tile(grid, "Téléchargements", 430, "2 à installer · 62 %");
        tile(grid, "Préférences", 300, "Français");
        auto* card = tile(grid, "Carte SD", 430, "libres sur 476 Go", Tone::WHITE);
        card->set_filled(true);
        card->set_figure("128,4 Go", 58);
        grid->add_row(46);
        grid->add(mosaic::shortcut("search", "Rechercher sur tous les serveurs"), 0);
        h.push(new aurore::Activity(screen("Pulka", grid)));
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("mosaique_home_blue") + (dark ? "" : "_light")));
        AURORE_CHECK(h.cutTexts().empty());
        AURORE_CHECK(h.silentFocusables().empty());
    }
}

// Up and down keep to the middle of the tile left, over rows cut differently
AURORE_TEST(mosaique_grid_navigation)
{
    Harness h;
    Look look(h);
    const Home home = guard_home(h);
    h.tap(aurore::BUTTON_DOWN);
    AURORE_CHECK(focus() == home.tiles[3] || focus() == home.tiles[4]);
    h.tap(aurore::BUTTON_UP);
    AURORE_CHECK(focus() == home.tiles[0]);

    h.tap(aurore::BUTTON_RIGHT, 2);
    AURORE_CHECK(focus() == home.tiles[2]);
    h.tap(aurore::BUTTON_DOWN);
    AURORE_CHECK(focus() == home.tiles[6]);
    h.tap(aurore::BUTTON_DOWN); // past the last shortcut: the nearest
    AURORE_CHECK(focus() == home.shortcuts.back());
    h.tap(aurore::BUTTON_UP, 2);
    AURORE_CHECK(focus() == home.tiles[2]);

    // A tile that hides is stepped over
    for (int i : { 3, 4, 5, 6 })
        home.tiles[i]->setVisibility(aurore::Visibility::GONE);
    h.settle();
    h.tap(aurore::BUTTON_DOWN);
    AURORE_CHECK(focus() == home.shortcuts.back());
    // Nothing further down: the focus stays
    h.tap(aurore::BUTTON_DOWN);
    AURORE_CHECK(focus() == home.shortcuts.back());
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
    AURORE_CHECK_EQ(teal("mosaique"), 0x2be0ae);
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
    AURORE_CHECK_EQ(teal("mosaique"), 0x2be0ae);
    aurore::Application::forceProfile("");
    aurore::Application::refreshProfile();
}

// The app's fonts are used once loaded, the usual ones until then
AURORE_TEST(mosaique_takes_the_apps_fonts)
{
    Harness h;
    Look look(h);
    AURORE_CHECK(!mosaic::has_face(mosaic::Face::STRONG));
    AURORE_CHECK(!mosaic::load_face(mosaic::Face::STRONG, "no/such/font.ttf"));
    AURORE_CHECK(!mosaic::has_face(mosaic::Face::STRONG));
    for (const mosaic::Face face : { mosaic::Face::PIXEL, mosaic::Face::MONO, mosaic::Face::STRONG })
    {
        AURORE_CHECK(mosaic::load_face(face, AURORE_ASSET("font/sora_bold_latin.ttf")));
        AURORE_CHECK(mosaic::has_face(face));
    }
    guard_home(h);
    auto* note = dynamic_cast<aurore::Label*>(h.findText("restantes · joué 1 h 20 sur 2 h"));
    AURORE_CHECK(note && note->getFont() == aurore::Application::getFont("cadran/strong"));
    AURORE_CHECK(h.cutTexts().empty());
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
