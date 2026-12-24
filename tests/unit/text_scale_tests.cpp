// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The text size changed while a screen is shown (Application::setTextScale):
// every view must end where it is when the screen is opened at that size, a
// list's rows inside their card, the last of them within reach of the
// scrolling, whichever way the size goes.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/test/harness.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using aurore::Application;
using aurore::test::Harness;

namespace
{

struct ForcedProfile
{
    explicit ForcedProfile(const std::string& id)
    {
        Application::forceProfile(id);
        Application::refreshProfile();
    }
    ~ForcedProfile()
    {
        Application::setTextScale(1.0f);
        Application::forceProfile("");
        Application::refreshProfile();
    }
};

struct Screen
{
    aurore::Activity* activity;
    aurore::ScrollingFrame* scroll;
    aurore::Box* column;
};

aurore::Header* header(const std::string& title)
{
    auto* view = new aurore::Header();
    view->setTitle(title);
    return view;
}

aurore::Label* note(const std::string& text)
{
    auto* label = new aurore::Label();
    label->setText(text);
    label->setFontSize(16);
    return label;
}

// Every type of row, a title or a note too long for its line among them
void fill(aurore::Box* column)
{
    column->addView(header("Preferences"));
    auto* detail = new aurore::DetailCell();
    detail->setText("Language");
    detail->setDetailText("English");
    detail->setOpens(true);
    column->addView(detail);
    auto* on = new aurore::BooleanCell();
    on->init("Reduce the motion of the screens", true, [](bool) {});
    column->addView(on);
    auto* slider = new aurore::SliderCell();
    slider->init("Volume", 0.6f, [](float) {});
    slider->setDetailText("60 %");
    column->addView(slider);
    auto* selector = new aurore::SelectorCell();
    selector->init("Theme", { "Automatic", "Dark", "Light" }, 0, [](int) {});
    column->addView(selector);
    column->addView(note("What these change is seen at once, on every screen of the app, and is kept for the next time it "
                         "is opened, on this console or on another one that has the same card in it."));
    column->addView(header("Account"));
    auto* input = new aurore::InputCell();
    input->init("Name", "Camille");
    column->addView(input);
    auto* number = new aurore::InputNumericCell();
    number->init("Minutes a day", 45, [](long) {});
    column->addView(number);
    auto* radio = new aurore::RadioCell();
    radio->title->setText("One choice");
    column->addView(radio);
    for (int i = 0; i < 4; i++)
    {
        auto* more = new aurore::DetailCell();
        more->setText("Row " + std::to_string(i));
        more->setDetailText("Value");
        column->addView(more);
    }
}

enum class Look
{
    PLAIN, ///< the rows as they are, down the column
    CARD, ///< the same, in a box of the column that is as high as they are
    CADRAN, ///< dressed by cadran::List: cards of rows
};

Screen open(Harness& h, Look look)
{
    Screen s {};
    auto* page = new aurore::Box(aurore::Axis::COLUMN);
    page->setThemeColor("backgroundColor", "aurore/background");
    s.scroll = look == Look::CADRAN ? new ScrollView() : new aurore::ScrollingFrame();
    s.scroll->setGrow(1);
    s.column = new aurore::Box(aurore::Axis::COLUMN);
    if (look == Look::CARD)
    {
        auto* card = new aurore::Box(aurore::Axis::COLUMN);
        fill(card);
        s.column->addView(card);
    }
    else
        fill(s.column);
    s.scroll->setContentView(s.column);
    page->addView(s.scroll);
    if (look == Look::CADRAN)
        cadran::List(page).apply({});
    s.activity = new aurore::Activity(page);
    h.push(s.activity);
    h.settle();
    if (look == Look::CADRAN)
        h.advance(1000); // its lines rise into place
    return s;
}

// A size and a place rounded to the pixel, one up and one down
constexpr float ROUNDED = 1.01f;

struct Placed
{
    std::string what;
    aurore::Rect frame;
};

void place(aurore::View* view, std::vector<Placed>& out)
{
    if (view->getVisibility() == aurore::Visibility::GONE)
        return;
    out.push_back({ view->describe(), view->getFrame() });
    if (auto* box = dynamic_cast<aurore::Box*>(view))
        for (aurore::View* child : box->getChildren())
            place(child, out);
}

std::vector<Placed> placed(const Screen& s)
{
    std::vector<Placed> out;
    place(s.column, out);
    return out;
}

// The views that are not where `wanted` has them
int moved(const std::string& when, const std::vector<Placed>& got, const std::vector<Placed>& wanted)
{
    if (got.size() != wanted.size())
    {
        std::fprintf(stderr, "%s: %zu views, not %zu\n", when.c_str(), got.size(), wanted.size());
        return 1;
    }
    int count = 0;
    for (size_t i = 0; i < got.size(); i++)
    {
        const aurore::Rect &a = got[i].frame, &b = wanted[i].frame;
        const float gap = std::max({ std::fabs(a.getMinX() - b.getMinX()), std::fabs(a.getMinY() - b.getMinY()),
            std::fabs(a.getWidth() - b.getWidth()), std::fabs(a.getHeight() - b.getHeight()) });
        if (gap > ROUNDED && count++ < 6)
            std::fprintf(stderr, "%s: %s at %.1f,%.1f %.1fx%.1f, not %.1f,%.1f %.1fx%.1f\n", when.c_str(), got[i].what.c_str(),
                a.getMinX(), a.getMinY(), a.getWidth(), a.getHeight(), b.getMinX(), b.getMinY(), b.getWidth(), b.getHeight());
    }
    return count;
}

// What is lower than the box it is in
int spilled(const std::string& when, aurore::Box* box)
{
    int count = 0;
    for (aurore::View* child : box->getChildren())
    {
        if (child->getVisibility() == aurore::Visibility::GONE)
            continue;
        if (child->getFrame().getMaxY() > box->getFrame().getMaxY() + ROUNDED)
        {
            count++;
            std::fprintf(stderr, "%s: %s is %.1f lower than %s\n", when.c_str(), child->describe().c_str(),
                child->getFrame().getMaxY() - box->getFrame().getMaxY(), box->describe().c_str());
        }
        if (auto* inner = dynamic_cast<aurore::Box*>(child))
            count += spilled(when, inner);
    }
    return count;
}

const std::vector<float> SIZES = { 1.0f, 1.25f, 1.5f, 1.0f, 1.5f, 1.25f, 1.0f };

void every_size(const std::string& profile, Look look)
{
    const char* const looks[] = { "", ", in a card", ", Cadran" };
    const std::string name    = profile + looks[(int)look];
    // A small window over the same 1280 units: the places count, not the pixels
    aurore::test::Options options;
    options.width  = 320;
    options.height = 180;
    Harness h(options);
    ForcedProfile forced(profile);
    std::vector<std::pair<float, std::vector<Placed>>> opened;
    for (const float size : { 1.0f, 1.25f, 1.5f })
    {
        Application::setTextScale(size);
        const Screen s = open(h, look);
        opened.push_back({ size, placed(s) });
        AURORE_CHECK_EQ(spilled(name + ", opened", s.column), 0);
        Application::popActivity(aurore::TransitionAnimation::NONE);
        h.settle();
    }
    Application::setTextScale(1.0f);
    const Screen s = open(h, look);
    for (const float size : SIZES)
    {
        Application::setTextScale(size);
        h.settle();
        const std::string when = name + ", " + std::to_string(size).substr(0, 4);
        const auto wanted      = std::find_if(opened.begin(), opened.end(), [size](const auto& o)
                 { return o.first == size; });
        AURORE_CHECK_EQ(moved(when, placed(s), wanted->second), 0);
        AURORE_CHECK_EQ(spilled(when, s.column), 0);
    }
}

} // namespace

#define LIVE_TEXT_SIZE(profile)                                                        \
    AURORE_TEST(live_text_size_##profile) { every_size(#profile, Look::PLAIN); }       \
    AURORE_TEST(live_text_size_##profile##_card) { every_size(#profile, Look::CARD); } \
    AURORE_TEST(live_text_size_##profile##_cadran) { every_size(#profile, Look::CADRAN); }

LIVE_TEXT_SIZE(boreale)
LIVE_TEXT_SIZE(mosaique)
LIVE_TEXT_SIZE(horizon)
LIVE_TEXT_SIZE(switch)
LIVE_TEXT_SIZE(windows)
LIVE_TEXT_SIZE(gnome)
LIVE_TEXT_SIZE(kde)
LIVE_TEXT_SIZE(android)

int main(int argc, char* argv[])
{
    return aurore::test::runTests(argc, argv);
}
