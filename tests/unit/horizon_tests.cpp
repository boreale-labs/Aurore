// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `horizon` profile (docs/profiles.md, "The horizon look"): the demo's main
// screen under it, in both themes and in every language with the text larger; the
// line, its light, its words and what stands on it; the reflection in the lake; and
// what the profile leaves alone in the others.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "activity/horizon_activity.hpp"
#include "activity/main_activity.hpp"
#include "demo_app.hpp"
#include "view/cover_art.hpp"

using aurore::test::Harness;
namespace horizon = cadran::horizon;
namespace mosaic  = cadran::mosaic;
using horizon::Tone;

namespace
{

struct Look
{
    explicit Look(Harness& h, bool dark = true)
    {
        cadran::install_theme();
        demo::registerViews();
        h.platform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
        aurore::Application::forceProfile("horizon");
        aurore::Application::refreshProfile();
    }
    ~Look()
    {
        aurore::Application::setTextScale(1.0f);
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

aurore::test::Options in(const std::string& locale)
{
    aurore::test::Options options;
    options.locale = locale;
    // AURORE_HORIZON_LOOK=<folder>: the pictures of every language, to look at
    options.systemFonts = std::getenv("AURORE_HORIZON_LOOK") != nullptr;
    return options;
}

// A page with a line across it, whose line is at 300
aurore::Box* page_with(horizon::ShoreLine* line)
{
    auto* page = new aurore::Box(aurore::Axis::COLUMN);
    page->setThemeColor("backgroundColor", "aurore/background");
    page->setFocusable(true);
    line->setMargins(160, 140, 0, 140);
    page->addView(line);
    return page;
}

aurore::Box* mark()
{
    auto* box = new aurore::Box();
    box->setWidth(50);
    box->setHeight(50);
    box->setCornerRadius(12);
    box->setThemeColor("backgroundColor", "cadran/surf2");
    return box;
}

float middle(aurore::View* view) { return view->getFrame().getMidX(); }

// The colour at (x, y) of the screen
std::vector<int> pixel(Harness& h, int x, int y)
{
    const aurore::test::Image shot = h.screenshot();
    const unsigned char* at        = shot.at(x, y);
    return { at[0], at[1], at[2] };
}

int apart(const std::vector<int>& a, const std::vector<int>& b)
{
    int most = 0;
    for (int i = 0; i < 3; i++)
        most = std::max(most, std::abs(a[i] - b[i]));
    return most;
}

} // namespace

// In a process of its own each: a texture kept from a window that is gone is not one
void main_screen(bool dark)
{
    Harness h(in("fr"));
    Look look(h, dark);
    AURORE_CHECK(horizon::wanted() && mosaic::has_backdrop() && !mosaic::wanted());
    const std::string theme = dark ? "" : "_light";
    h.push(demo::makeMain());
    h.settle();
    AURORE_CHECK_EQ(h.focusText(), "+" + library::playtime(15));
    AURORE_CHECK(h.matchesReference("horizon_day" + theme));
    AURORE_CHECK(h.cutTexts().empty());
    AURORE_CHECK(h.silentFocusables().empty());
    // What a button would add is shown before it is pressed
    AURORE_CHECK(h.hasText("16:55"));
    h.tap(aurore::BUTTON_RIGHT, 2);
    AURORE_CHECK(h.hasText("17:40") && !h.hasText("16:55"));

    // L and R, wherever the focus is
    h.tap(aurore::BUTTON_RB);
    h.settle();
    AURORE_CHECK(h.matchesReference("horizon_download" + theme));
    AURORE_CHECK(h.cutTexts().empty());
    h.tap(aurore::BUTTON_RB);
    h.settle();
    AURORE_CHECK(h.matchesReference("horizon_game" + theme));
    AURORE_CHECK(h.cutTexts().empty());
    h.tap(aurore::BUTTON_RB); // the last one
    AURORE_CHECK_EQ(h.focusText(), std::string("Mettre à jour"));
    h.tap(aurore::BUTTON_LB, 2);
    AURORE_CHECK_EQ(h.focusText(), "+" + library::playtime(15));
    AURORE_CHECK(h.tapView(h.findText("Jeux")));
    AURORE_CHECK(h.hasText("Mettre à jour"));
}

AURORE_TEST(horizon_main_screen) { main_screen(true); }
AURORE_TEST(horizon_main_screen_at_dawn) { main_screen(false); }

// Nothing cut, nothing over anything else, in any language with the text a quarter larger
void every_place(const char* locale)
{
    const char* folder = std::getenv("AURORE_HORIZON_LOOK");
    Harness h(in(locale));
    Look look(h, locale[0] != 'p');
    for (const float scale : { 1.0f, 1.25f })
    {
        aurore::Application::setTextScale(scale);
        for (int place = 0; place < 3; place++)
        {
            h.push(demo::makeHorizon(place));
            h.settle();
            const std::string where = std::string(locale) + " " + std::to_string(scale) + " " + std::to_string(place);
            for (const std::string& cut : h.cutTexts())
                aurore::test::reportFailure(__FILE__, __LINE__, where + ": cut: " + cut);
            std::vector<aurore::View*> shown;
            for (const std::string& words : h.texts())
                if (aurore::View* view = h.findText(words); view && !words.empty() && std::ranges::find(shown, view) == shown.end())
                    shown.push_back(view);
            for (size_t i = 0; i < shown.size(); i++)
            {
                const aurore::Rect a = shown[i]->getFrame();
                if (a.getMinX() < 0 || a.getMaxX() > 1280)
                    aurore::test::reportFailure(__FILE__, __LINE__, where + ": out of the screen: " + aurore::test::viewText(shown[i]));
                for (size_t j = i + 1; j < shown.size(); j++)
                {
                    const aurore::Rect b = shown[j]->getFrame();
                    if (a.getMinX() < b.getMaxX() - 1 && b.getMinX() < a.getMaxX() - 1 && a.getMinY() < b.getMaxY() - 4 && b.getMinY() < a.getMaxY() - 4)
                        aurore::test::reportFailure(__FILE__, __LINE__, where + ": " + aurore::test::viewText(shown[i]) + " over " + aurore::test::viewText(shown[j]));
                }
            }
            if (folder)
                AURORE_CHECK(h.screenshot().savePng(std::string(folder) + "/" + locale + (scale > 1 ? "-large-" : "-") + std::to_string(place) + ".png"));
        }
    }
}

AURORE_TEST(horizon_in_de) { every_place("de"); }
AURORE_TEST(horizon_in_en_us) { every_place("en-US"); }
AURORE_TEST(horizon_in_es) { every_place("es"); }
AURORE_TEST(horizon_in_es_419) { every_place("es-419"); }
AURORE_TEST(horizon_in_fr) { every_place("fr"); }
AURORE_TEST(horizon_in_fr_ca) { every_place("fr-CA"); }
AURORE_TEST(horizon_in_it) { every_place("it"); }
AURORE_TEST(horizon_in_ja) { every_place("ja"); }
AURORE_TEST(horizon_in_ko) { every_place("ko"); }
AURORE_TEST(horizon_in_nl) { every_place("nl"); }
AURORE_TEST(horizon_in_pt) { every_place("pt"); }
AURORE_TEST(horizon_in_pt_br) { every_place("pt-BR"); }
AURORE_TEST(horizon_in_ru) { every_place("ru"); }
AURORE_TEST(horizon_in_zh_hans) { every_place("zh-Hans"); }
AURORE_TEST(horizon_in_zh_hant) { every_place("zh-Hant"); }

AURORE_TEST(horizon_line_places_what_it_has)
{
    Harness h;
    Look look(h);
    auto* line = new horizon::ShoreLine(140);
    line->set_range(100, 200);
    line->set_ends("100", "200", "the end");
    line->set_word(150, "150");
    line->set_light(150);
    std::vector<aurore::Box*> marks { mark(), mark(), mark(), mark() };
    line->add_mark(100, marks[0]);
    line->add_mark(140, marks[1]);
    line->add_mark(142, marks[2]); // over the one before
    line->add_mark(900, marks[3]); // past the end
    line->set_parts({ { 110, 120 }, { 130, 150 }, { 150, 160, Tone::ACCENT, true }, { 160, 170, Tone::WARN }, { 180, 180.1f, Tone::DANGER } });
    h.push(new aurore::Activity(page_with(line)));
    h.settle();
    AURORE_CHECK(h.matchesReference("horizon_line", aurore::Rect(100, 120, 1080, 260)));

    // 1000 px from one end to the other
    const auto near = [](float a, float b)
    { return std::abs(a - b) < 1.5f; };
    AURORE_CHECK(near(middle(h.findText("150")), 640));
    AURORE_CHECK(near(marks[0]->getFrame().getMinX(), 140)); // whole at the ends
    AURORE_CHECK(near(marks[3]->getFrame().getMaxX(), 1140));
    AURORE_CHECK(near(middle(marks[2]), 560));
    AURORE_CHECK(marks[1]->getVisibility() == aurore::Visibility::INVISIBLE);
    AURORE_CHECK(marks[2]->getVisibility() == aurore::Visibility::VISIBLE);

    // Moved aside by the words at the ends, never over them
    line->set_word(200, "200!");
    h.settle();
    AURORE_CHECK(h.findText("200!")->getFrame().getMaxX() < h.findText("200")->getFrame().getMinX());
    line->set_word(0, "0!");
    h.settle();
    AURORE_CHECK(h.findText("0!")->getFrame().getMinX() > h.findText("100")->getFrame().getMaxX());
    line->set_word(0, "");
    line->clear_marks();
    line->clear_light();
    line->set_parts({});
    line->set_ends("", "");
    AURORE_CHECK(h.settle());
    // A range of nothing draws no less
    line->set_range(5, 5);
    line->set_parts({ { 5, 5 } });
    line->set_light(5);
    AURORE_CHECK(h.settle());
}

// From one state to the other in a third of a second, at once with the motion reduced
AURORE_TEST(horizon_line_moves_unless_the_motion_is_reduced)
{
    for (const bool reduced : { false, true })
    {
        Harness h;
        Look look(h);
        aurore::Application::setReduceMotion(reduced);
        auto* line = new horizon::ShoreLine(140);
        line->set_parts({ { 0, 0.2f } });
        h.push(new aurore::Activity(page_with(line)));
        h.settle();
        const std::vector<int> filled = pixel(h, 200, 300), empty = pixel(h, 1000, 300);
        AURORE_CHECK(apart(filled, empty) > 60);
        line->set_parts({ { 0, 0.9f } });
        h.step(2);
        AURORE_CHECK_EQ(apart(pixel(h, 1000, 300), filled) < 8, reduced);
        h.advance(400);
        AURORE_CHECK(apart(pixel(h, 1000, 300), filled) < 8);
        aurore::Application::setReduceMotion(false);
    }
}

// The edges of the line: another scale, parts of nothing or out of it, views taken away
AURORE_TEST(horizon_line_keeps_to_what_it_is_told)
{
    Harness h;
    Look look(h);
    auto* line = new horizon::ShoreLine(140);
    line->set_parts({ { 0.8f, 0.9f } });
    h.push(new aurore::Activity(page_with(line)));
    h.settle();
    const std::vector<int> filled = pixel(h, 990, 300), empty = pixel(h, 640, 300);
    AURORE_CHECK(apart(filled, empty) > 60);

    // On another scale at once: nothing comes from where the last one had it
    line->set_range(0, 100);
    line->set_parts({ { 0, 30 } });
    h.step(2);
    AURORE_CHECK(apart(pixel(h, 400, 300), filled) < 8);
    AURORE_CHECK(apart(pixel(h, 990, 300), empty) < 8);

    // Out of the range, nothing; an empty one before another leaves it its round end
    line->set_parts({ { -20, -10 }, { 0, 0 }, { 0, 50 }, { 50, 50 }, { 50, 60 }, { 120, 130 } });
    h.advance(400);
    AURORE_CHECK(apart(pixel(h, 1136, 300), empty) < 8);
    AURORE_CHECK(apart(pixel(h, 141, 295), filled) > 60);
    AURORE_CHECK(apart(pixel(h, 640, 295), filled) < 8); // no notch between the two

    // What is taken away by the usual calls is not looked for again
    aurore::Box* first = mark();
    line->add_mark(20, first);
    line->add_mark(60, mark());
    line->removeView(first);
    h.settle();
    line->clearViews();
    line->set_ends("0", "100");
    h.settle();
    AURORE_CHECK(h.findText("100") != nullptr);
    line->setWidth(1);
    line->set_parts({ { 10, 11 } });
    h.settle();
}

// Nothing moves by itself: a screen at rest draws no frame but the one a second
AURORE_TEST(horizon_costs_no_frame_at_rest)
{
    Harness h(in("fr"));
    Look look(h);
    const auto rests = [&h]
    {
        h.settle();
        h.advance(1500);
        const uint64_t drawn = aurore::Application::getDrawnFrameCount();
        h.advance(900);
        return aurore::Application::getDrawnFrameCount() - drawn <= 1;
    };
    aurore::Application::setRedrawOnDemand(true);
    for (int place = 0; place < 3; place++)
    {
        h.push(demo::makeHorizon(place));
        AURORE_CHECK(rests());
    }

    auto* line = new horizon::ShoreLine(140);
    line->set_word(0.3f, "now");
    line->set_parts({ { 0, 0.3f } });
    h.push(new aurore::Activity(page_with(line)));
    AURORE_CHECK(rests());
    const float at = middle(h.findText("now"));
    // The same word elsewhere is drawn there
    line->set_word(0.6f, "now");
    h.step(2);
    AURORE_CHECK(middle(h.findText("now")) > at + 200);
    AURORE_CHECK(rests());
    line->set_parts({ { 0, 0.6f } });
    const uint64_t drawn = aurore::Application::getDrawnFrameCount();
    h.advance(200);
    AURORE_CHECK(aurore::Application::getDrawnFrameCount() - drawn > 5);
    AURORE_CHECK(rests());
    aurore::Application::setRedrawOnDemand(false);
}

// The line stays on the shore of the picture in a window of another shape
AURORE_TEST(horizon_line_follows_the_shore)
{
    aurore::test::Options options = in("fr");
    options.height                = 800;
    Harness h(options);
    Look look(h);
    h.push(demo::makeHorizon(0));
    h.settle();
    const auto find = [](auto& self, aurore::View* view) -> horizon::ShoreLine*
    {
        if (auto* line = dynamic_cast<horizon::ShoreLine*>(view))
            return line;
        if (auto* box = dynamic_cast<aurore::Box*>(view))
            for (aurore::View* child : box->getChildren())
                if (auto* line = self(self, child))
                    return line;
        return nullptr;
    };
    horizon::ShoreLine* line = find(find, h.top()->getContentView());
    AURORE_CHECK(line != nullptr);
    if (line)
        AURORE_CHECK(std::abs(line->getFrame().getMinY() + 150 - (446 * 800 / 720.0f + 18)) < 1.5f);
    if (const char* folder = std::getenv("AURORE_HORIZON_LOOK"))
        AURORE_CHECK(h.screenshot().savePng(std::string(folder) + "/800.png"));
}

// The same texture upside down under the shore, fading; without a picture, hills
AURORE_TEST(horizon_lake_reflects_the_picture)
{
    Harness h;
    Look look(h);
    auto* page = new aurore::Box();
    page->setFocusable(true);
    auto* lake = new mosaic::Landscape();
    page->addView(lake);
    h.push(new aurore::Activity(page));

    lake->set_shore(400);
    h.settle();
    const std::vector<int> plain = pixel(h, 640, 440), ground = pixel(h, 640, 700);
    AURORE_CHECK(apart(pixel(h, 640, 380), pixel(h, 640, 200)) > 8); // hills

    // Red over blue
    std::vector<unsigned char> pixels(64 * 64 * 4);
    for (int i = 0; i < 64 * 64; i++)
    {
        const bool low    = i >= 64 * 48;
        pixels[i * 4]     = low ? 0 : 230;
        pixels[i * 4 + 2] = low ? 230 : 0;
        pixels[i * 4 + 3] = 255;
    }
    aurore::Image* picture = lake->add_picture(0, 0, 1280, 400);
    picture->setImageFromRGBA(pixels.data(), 64, 64);
    h.settle();
    AURORE_CHECK(apart(pixel(h, 640, 440), plain) < 3); // not before it is asked for
    lake->reflect(picture);
    h.settle();
    const std::vector<int> close = pixel(h, 640, 420), far = pixel(h, 640, 530), deep = pixel(h, 640, 700);
    AURORE_CHECK(close[2] > close[0] + 40); // the foot of the picture first
    AURORE_CHECK(far[0] > far[2]); // then what is over it
    AURORE_CHECK(apart(deep, ground) < 4); // and the background

    lake->set_veil(0.9f);
    h.settle();
    AURORE_CHECK(pixel(h, 4, 250)[0] < 60 && pixel(h, 1270, 250)[0] > 220);

    // Gone with its picture
    lake->clear_pictures();
    lake->set_veil(0);
    h.settle();
    AURORE_CHECK(apart(pixel(h, 640, 440), plain) < 3);

    // Nor looked for once it is taken away by the usual call
    picture = lake->add_picture(0, 0, 1280, 400);
    picture->setImageFromRGBA(pixels.data(), 64, 64);
    lake->reflect(picture);
    h.settle();
    AURORE_CHECK(apart(pixel(h, 640, 440), plain) > 8);
    lake->removeView(picture);
    h.settle();
    AURORE_CHECK(apart(pixel(h, 640, 440), plain) < 3);
}

AURORE_TEST(horizon_colours_can_be_read)
{
    Harness h;
    Look look(h);
    for (const aurore::ThemeVariant variant : { aurore::ThemeVariant::LIGHT, aurore::ThemeVariant::DARK })
        for (const std::string& line : aurore::Theme::checkContrast(variant))
            aurore::test::reportFailure(__FILE__, __LINE__, line);
}

// The other screens keep their form; the other profiles keep their main screen
AURORE_TEST(horizon_leaves_the_rest_alone)
{
    Harness h(in("fr"));
    {
        Look look(h);
        h.push(demo::makeMain());
        h.settle();
        AURORE_CHECK(dynamic_cast<MainActivity*>(h.top()) == nullptr);
        h.tap(aurore::BUTTON_START);
        h.settle();
        AURORE_CHECK(dynamic_cast<MainActivity*>(h.top()) != nullptr);
        AURORE_CHECK(h.matchesReference("horizon_settings"));
    }
    for (const char* id : { "boreale", "aurore", "mosaique" })
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
        AURORE_CHECK(!horizon::wanted());
        AURORE_CHECK_EQ(mosaic::has_backdrop(), mosaic::wanted());
    }
    aurore::Application::forceProfile("");
    aurore::Application::refreshProfile();
}

int main(int argc, char** argv)
{
    demo::installHooks();
    return aurore::test::runTests(argc, argv);
}
