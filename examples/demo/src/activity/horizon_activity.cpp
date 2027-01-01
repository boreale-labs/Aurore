// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include "activity/horizon_activity.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <aurore/cadran.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/ui/text_size.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>

#include "activity/main_activity.hpp"
#include "view/cover_art.hpp"

namespace horizon = cadran::horizon;
namespace mosaic  = cadran::mosaic;
using horizon::Tone;
using namespace aurore::literals;

namespace
{
constexpr float SIDES = 64;
// The shore on a screen of 720 px: the pictures' own (tools/gen/make_landscapes.py),
// and where a game's picture meets the lake
constexpr float SHORE = 446, GAME_SHORE = 452;
constexpr float ABOVE = 150; // of the line, for what stands on it
constexpr float BAR   = 84; // horizon::top_bar()'s

// The made-up day, in minutes
constexpr int WAKE = 6 * 60, BED = 21 * 60, NOW = 16 * 60, LEFT = 40, PLAYED = 80;

// From a height of that screen to one of what is under the bar
float underBar(float y) { return mosaic::Landscape::down(y) - aurore::dp(BAR); }

bool dark() { return aurore::Application::getThemeVariant() == aurore::ThemeVariant::DARK; }

std::string clockAt(int minutes)
{
    const std::string rest = std::to_string(minutes % 60);
    return (minutes < 600 ? "0" : "") + std::to_string(minutes / 60) + (rest.size() < 2 ? ":0" : ":") + rest;
}

aurore::Label* text(const std::string& words, float size, const char* ink, bool strong = false)
{
    aurore::Label* label = cadran::kit::label(words, size, ink);
    label->setSingleLine(true);
    label->setShrinkToFit(true);
    label->setShrinkToFitMin(17);
    if (strong)
        mosaic::make_strong(label);
    return label;
}

// A house by the lake and its trees: where the day ends
class House : public aurore::View
{
  public:
    House()
    {
        this->setFocusable(false);
        this->setPositionType(aurore::PositionType::ABSOLUTE);
        this->setWidth(230);
        this->setHeight(90);
    }

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext*) override
    {
        const NVGcolor walls = dark() ? nvgRGB(0x19, 0x32, 0x5a) : nvgRGB(0x3a, 0x56, 0x88);
        const NVGcolor roof  = dark() ? nvgRGB(0x05, 0x0b, 0x18) : nvgRGB(0x22, 0x37, 0x5f);
        const NVGcolor lit   = dark() ? nvgRGB(0xff, 0xc9, 0x83) : nvgRGB(0xff, 0xe0, 0xa3);
        nvgSave(vg);
        nvgTranslate(vg, x + width * 0.62f, y + height);
        nvgScale(vg, 0.8f, 0.8f);
        const auto shape = [vg](std::initializer_list<std::pair<float, float>> points, NVGcolor color)
        {
            nvgBeginPath(vg);
            for (const auto& [px, py] : points)
                px == points.begin()->first&& py == points.begin()->second ? nvgMoveTo(vg, px, py) : nvgLineTo(vg, px, py);
            nvgClosePath(vg);
            nvgFillColor(vg, color);
            nvgFill(vg);
        };
        for (const auto& [px, tall] : { std::pair { -150.0f, 84.0f }, std::pair { -172.0f, 54.0f }, std::pair { 118.0f, 66.0f } })
            this->pine(vg, px, tall, roof);
        NVGcolor glow = nvgRGB(0xff, 0xb4, 0x5e), gone = glow;
        glow.a = 0.45f;
        gone.a = 0;
        nvgBeginPath(vg);
        nvgRect(vg, -140, -120, 200, 120);
        nvgFillPaint(vg, nvgRadialGradient(vg, -40, -30, 0, 95, glow, gone));
        nvgFill(vg);
        shape({ { 52.0f, -88.0f }, { 65.0f, -88.0f }, { 65.0f, -60.0f }, { 52.0f, -60.0f } }, roof);
        shape({ { -92.0f, -34.0f }, { -70.0f, -72.0f }, { 80.0f, -72.0f }, { 102.0f, -34.0f } }, roof);
        shape({ { -82.0f, -34.0f }, { 92.0f, -34.0f }, { 92.0f, 0.0f }, { -82.0f, 0.0f } }, walls);
        shape({ { -92.0f, -34.0f }, { -40.0f, -90.0f }, { 12.0f, -34.0f } }, roof);
        shape({ { -74.0f, -35.0f }, { -40.0f, -76.0f }, { -6.0f, -35.0f }, { -6.0f, 0.0f }, { -74.0f, 0.0f } }, walls);
        shape({ { 18.0f, -28.0f }, { 33.0f, -28.0f }, { 33.0f, 0.0f }, { 18.0f, 0.0f } }, roof);
        shape({ { -62.0f, -6.0f }, { -62.0f, -36.0f }, { -40.0f, -62.0f }, { -18.0f, -36.0f }, { -18.0f, -6.0f } }, lit);
        shape({ { 49.0f, -26.0f }, { 76.0f, -26.0f }, { 76.0f, -12.0f }, { 49.0f, -12.0f } }, lit);
        shape({ { -41.5f, -62.0f }, { -38.5f, -62.0f }, { -38.5f, -6.0f }, { -41.5f, -6.0f } }, walls);
        shape({ { -62.0f, -33.0f }, { -18.0f, -33.0f }, { -18.0f, -30.0f }, { -62.0f, -30.0f } }, walls);
        shape({ { 61.0f, -26.0f }, { 64.0f, -26.0f }, { 64.0f, -12.0f }, { 61.0f, -12.0f } }, walls);
        nvgRestore(vg);
    }

  private:
    static void pine(NVGcontext* vg, float x, float tall, NVGcolor color)
    {
        constexpr int TIERS = 6;
        nvgBeginPath(vg);
        nvgMoveTo(vg, x, -tall);
        for (const int side : { 1, -1 })
            for (int i = 1; i <= TIERS; i++)
            {
                // Down one side, then up the other
                const float k = (float)(side > 0 ? i : TIERS + 1 - i) / TIERS, wide = tall * 0.165f * std::pow(k, 0.85f);
                const float at = -tall + tall * 0.9f * std::pow(k, 0.92f);
                nvgLineTo(vg, x + (float)side * (side > 0 ? wide : wide * 0.45f), at);
                nvgLineTo(vg, x + (float)side * (side > 0 ? wide * 0.45f : wide), at - (side > 0 ? 2.0f : 0.0f));
            }
        nvgClosePath(vg);
        nvgRect(vg, x - 1.5f, -tall * 0.12f, 3, tall * 0.12f);
        nvgFillColor(vg, color);
        nvgFill(vg);
    }
};

class HorizonScreen : public aurore::Box
{
  public:
    explicit HorizonScreen(int first)
        : aurore::Box(aurore::Axis::COLUMN)
    {
        this->setThemeColor("backgroundColor", "aurore/background");
        this->landscape = new mosaic::Landscape();
        this->addView(this->landscape);

        auto* brand = new aurore::Box(aurore::Axis::ROW);
        brand->setAlignItems(aurore::AlignItems::CENTER);
        auto* mark = new aurore::Image();
        mark->setImageFromRes("img/aurore_96.png");
        mark->setWidth(38);
        mark->setHeight(38);
        mark->setMarginRight(12);
        brand->addView(mark);
        brand->addView(cadran::kit::display("Aurore", 25));

        this->tabs = horizon::places({ "demo/horizon/today"_i18n, "demo/horizon/downloads"_i18n, "demo/horizon/games"_i18n }, first);
        this->tabs->bind(this);
        this->tabs->on_change = [this](int)
        { this->showPlace(); };
        auto* news = new aurore::Box(aurore::Axis::ROW);
        news->setAlignItems(aurore::AlignItems::CENTER);
        news->setGap(8);
        news->addView(cadran::kit::icon("bell", 22, "cadran/text"));
        news->addView(text("6", 19, "cadran/text", true));
        aurore::Box* bar = horizon::top_bar(brand, this->tabs, news);
        bar->setMargins(0, SIDES, 0, SIDES);
        this->addView(bar);

        this->content = new aurore::Box(aurore::Axis::COLUMN);
        this->content->setGrow(1);
        this->content->setAlignItems(aurore::AlignItems::STRETCH);
        this->addView(this->content);
        this->addView(new aurore::BottomBar());

        this->registerAction("demo/horizon/settings"_i18n, aurore::BUTTON_START, [](aurore::View*)
            {
            aurore::Application::pushActivity(new MainActivity());
            return true; });
        this->showPlace();
    }

    // Back from the other screens, where the theme may have changed
    void willAppear(bool resetState) override
    {
        aurore::Box::willAppear(resetState);
        if (this->painted != aurore::Application::getThemeVariant())
            this->paint();
    }

  private:
    // The sky of the place shown
    void paint()
    {
        this->painted = aurore::Application::getThemeVariant();
        this->landscape->clear_pictures();
        const bool game = this->tabs->selected() == 2;
        this->landscape->set_shore(game ? GAME_SHORE : SHORE);
        if (game)
        {
            aurore::Image* banner = this->landscape->add_picture(0, -134, 1280, 720);
            banner->setImageFromRes("img/landscape/banner.jpg");
            this->landscape->reflect(banner);
        }
        else
            this->landscape->add_picture(0, 0, 1280, 585)->setImageFromRes(dark() ? "img/landscape/night.jpg" : "img/landscape/dawn.jpg");
        // A game's picture may be of any colour: more of it is behind a veil
        this->landscape->set_veil(game ? 0.92f : 0.62f, game ? 0.85f : 0.52f);
    }

    void showPlace()
    {
        this->content->clearViews();
        this->line = nullptr;
        this->paint();
        switch (this->tabs->selected())
        {
            case 0:
                this->showDay();
                break;
            case 1:
                this->showDownload();
                break;
            default:
                this->showGame();
                break;
        }
        aurore::Application::giveFocus(this->content);
    }

    // The large words of a place, from the top of the content
    void head(const std::string& figure, float size, const std::string& title, const std::string& note, bool strong = true)
    {
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        box->setPositionType(aurore::PositionType::ABSOLUTE);
        box->setPositionTop(14);
        box->setPositionLeft(SIDES);
        box->setWidth(720);
        box->setHeight(250);
        auto* large = new CadranDigits();
        large->setFontSize(size);
        large->setSmallUnits(false);
        large->setFitWidth(720);
        large->setThemeColor("textColor", "cadran/text");
        large->setText(figure);
        box->addView(large);
        aurore::Label* under = text(title, strong ? 26 : 23, "cadran/text", strong);
        under->setMarginTop(size > 100 ? -6 : 10);
        under->setShrink(0);
        box->addView(under);
        aurore::Label* last = text(note, 20, "cadran/text2");
        last->setMarginTop(6);
        last->setShrink(0);
        box->addView(last);
        this->content->addView(box);
    }

    // The line, on the shore of the picture
    horizon::ShoreLine* shoreLine()
    {
        auto* shore = new horizon::ShoreLine(ABOVE);
        shore->setPositionType(aurore::PositionType::ABSOLUTE);
        shore->setPositionTop(underBar(SHORE) + 18 - aurore::dp(ABOVE));
        shore->setPositionLeft(SIDES);
        shore->setPositionRight(SIDES);
        return shore;
    }

    aurore::Box* row(float top)
    {
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setAlignItems(aurore::AlignItems::CENTER);
        box->setGap(14);
        box->setPositionType(aurore::PositionType::ABSOLUTE);
        box->setPositionTop(underBar(top));
        box->setPositionLeft(SIDES);
        box->setPositionRight(SIDES);
        this->content->addView(box);
        return box;
    }

    static aurore::Box* action(aurore::Box* row, const char* icon, const std::string& name)
    {
        aurore::Box* button = mosaic::shortcut(icon, name, "", 54);
        button->registerClickAction([](aurore::View*)
            { return true; });
        row->addView(button);
        return button;
    }

    static void gap(aurore::Box* row)
    {
        auto* room = new aurore::Box();
        room->setGrow(1);
        row->addView(room);
    }

    static CoverArt* cover(int game, float size)
    {
        auto* art = new CoverArt();
        art->setGame(&library::games()[(size_t)game]);
        art->setTitleShown(false);
        art->setWidth(size);
        art->setHeight(size);
        return art;
    }

    void showDay()
    {
        this->head(library::playtime(LEFT), 124, "demo/horizon/left"_i18n,
            aurore::getStr("demo/horizon/played", library::playtime(PLAYED), library::playtime(PLAYED + LEFT)));
        auto* house = new House();
        house->setPositionRight(SIDES - 48);
        house->setPositionTop(underBar(SHORE) - 90);
        this->content->addView(house);

        this->line = this->shoreLine();
        this->line->set_range(WAKE, BED);
        this->line->set_light(NOW);
        this->line->set_ends(clockAt(WAKE), clockAt(BED), "demo/horizon/bedtime"_i18n);
        this->line->add_mark(7 * 60 + 30, cover(3, 54));
        this->line->add_mark(12 * 60 + 38, cover(8, 54));
        this->line->add_mark(15 * 60 + 30, cover(5, 54));
        this->content->addView(this->line);

        aurore::Box* buttons = this->row(532);
        aurore::Label* more  = text("demo/horizon/more"_i18n, 21, "cadran/text", true);
        more->setShrink(1);
        more->setMarginRight(6);
        buttons->addView(more);
        this->until = text("", 19, "cadran/text2");
        for (const int minutes : { 15, 30, 60 })
        {
            aurore::Box* one = action(buttons, "", "+" + library::playtime(minutes));
            one->setShrink(0);
            // What it would do is on the line before it is chosen
            one->getFocusEvent()->subscribe([this, minutes](aurore::View*)
                { this->preview(minutes); });
        }
        gap(buttons);
        action(buttons, "check", "demo/horizon/done"_i18n)->getFocusEvent()->subscribe([this](aurore::View*)
            { this->preview(0); });

        aurore::Box* under = this->row(606);
        under->addView(this->until);
        this->preview(15);
    }

    void preview(int minutes)
    {
        this->line->set_parts({ { 7 * 60 + 20, 7 * 60 + 40 }, { 12 * 60 + 30, 12 * 60 + 45 }, { 15 * 60 + 15, NOW },
            { NOW, NOW + LEFT, Tone::ACCENT, true }, { NOW + LEFT, (float)(NOW + LEFT + minutes), Tone::WARN } });
        const std::string end = clockAt(NOW + LEFT + minutes);
        this->line->set_word((float)(NOW + LEFT + minutes), end);
        this->until->setText(minutes ? aurore::getStr("demo/horizon/until", library::playtime(minutes), end) : "");
    }

    void showDownload()
    {
        const library::Game& game = library::games()[5];
        this->head("62 %", 124, game.title, "demo/horizon/installing"_i18n + std::string(". ") + aurore::getStr("demo/horizon/remaining", library::playtime(3)));
        this->line = this->shoreLine();
        this->line->set_range(0, 100);
        this->line->set_parts({ { 0, 62 } });
        this->line->add_mark(62, cover(5, 84));
        this->line->set_ends("0 %", "100 %");
        this->content->addView(this->line);
        action(this->row(532), "", "demo/horizon/pause"_i18n);
    }

    void showGame()
    {
        this->head("Orbit Runner", 72, "demo/horizon/line"_i18n, library::playtime(28 * 60), false);
        aurore::Box* buttons = this->row(330);
        action(buttons, "download", "demo/horizon/update"_i18n);
        action(buttons, "", "demo/horizon/page"_i18n);
        aurore::Box* games = this->row(492);
        for (int i = 0; i < 7; i++)
            games->addView(cover(i + 9, 146));
    }

    mosaic::Landscape* landscape = nullptr;
    mosaic::Tabs* tabs           = nullptr;
    aurore::Box* content         = nullptr;
    horizon::ShoreLine* line     = nullptr; ///< the day's or the download's
    aurore::Label* until         = nullptr; ///< the day's
    aurore::ThemeVariant painted = aurore::ThemeVariant::DARK;
};
} // namespace

aurore::Activity* demo::makeHorizon(int place)
{
    // The names and the figures of the look in a bolder face than the text's
    if (!mosaic::has_strong_face())
        (void)mosaic::load_strong_face(AURORE_ASSET("font/sora_bold_latin.ttf"));
    return new aurore::Activity(new HorizonScreen(place));
}

aurore::Activity* demo::makeMain()
{
    if (horizon::wanted())
        return makeHorizon();
    return new MainActivity();
}
