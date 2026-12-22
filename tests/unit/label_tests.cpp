// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// A text too long for its label: cut with "…" inside the label, at the same
// letter whatever the alignment, and never over the views beside it.

#include <algorithm>
#include <cmath>
#include <string>
#include <aurore.hpp>
#include <aurore/cadran/ui/ui.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

const std::string LONG_TEXT = "A detail far too long for the narrow label it is given on the right of its line";

const int WIDTH  = 300;
const int MARGIN = 400; // the label starts there, with room on both sides

// What is drawn, in columns or in rows: first and last (-1, -1: none)
struct Ink
{
    int first = -1;
    int last  = -1;
};

// The rows drawn on around the middle of a view, over `reach` on both sides
Ink rowsOf(const aurore::test::Image& image, const aurore::Rect& frame, int reach)
{
    Ink ink;
    const int middle = (int)frame.getMidY();
    for (int y = std::max(0, middle - reach); y < std::min(image.height, middle + reach); y++)
        for (int x = (int)frame.getMinX(); x < (int)frame.getMaxX(); x++)
            if (image.at(x, y)[0] > 60)
            {
                if (ink.first < 0)
                    ink.first = y;
                ink.last = y;
                break;
            }
    return ink;
}

// The columns drawn on, on the row of a view
Ink inkOf(const aurore::test::Image& image, const aurore::Rect& frame)
{
    Ink ink;
    for (int x = 0; x < image.width; x++)
        for (int y = (int)frame.getMinY(); y < (int)frame.getMaxY(); y++)
            if (image.at(x, y)[0] > 60)
            {
                if (ink.first < 0)
                    ink.first = x;
                ink.last = x;
                break;
            }
    return ink;
}

aurore::Label* labelOf(const std::string& text, aurore::HorizontalAlign align)
{
    auto* label = new aurore::Label();
    label->setText(text);
    label->setTextColor(nvgRGB(255, 255, 255));
    label->setFontSize(28);
    label->setSingleLine(true);
    label->setHorizontalAlign(align);
    label->setWidth(WIDTH);
    label->setMarginLeft(MARGIN);
    return label;
}

aurore::Box* blackScreen()
{
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setBackgroundColor(nvgRGB(0, 0, 0));
    return box;
}

// Every alignment, one label under the other
struct Aligned
{
    aurore::Label* left;
    aurore::Label* center;
    aurore::Label* right;

    Aligned(Harness& h, const std::string& text)
        : left(labelOf(text, aurore::HorizontalAlign::LEFT))
        , center(labelOf(text, aurore::HorizontalAlign::CENTER))
        , right(labelOf(text, aurore::HorizontalAlign::RIGHT))
    {
        auto* box = blackScreen();
        for (auto* label : { left, center, right })
            box->addView(label);
        h.push(new aurore::Activity(box));
        h.settle();
    }
};

} // namespace

AURORE_TEST(long_text_is_cut_inside_its_label)
{
    Harness h;
    Aligned labels(h, LONG_TEXT);
    const auto shot = h.screenshot();
    const Ink left  = inkOf(shot, labels.left->getFrame());
    for (auto* label : { labels.left, labels.center, labels.right })
    {
        AURORE_CHECK(label->isTruncated());
        const Ink ink = inkOf(shot, label->getFrame());
        AURORE_CHECK(ink.first >= MARGIN - 1);
        AURORE_CHECK(ink.last <= MARGIN + WIDTH);
        // The same letters as on the left: the same width drawn
        AURORE_CHECK(std::abs((ink.last - ink.first) - (left.last - left.first)) <= 1);
    }
    // Drawn against its own side
    AURORE_CHECK(inkOf(shot, labels.right->getFrame()).last >= MARGIN + WIDTH - 4);
}

AURORE_TEST(short_text_is_left_whole)
{
    Harness h;
    Aligned labels(h, "Short");
    for (auto* label : { labels.left, labels.center, labels.right })
        AURORE_CHECK(!label->isTruncated());
}

// The case met in an app: the detail went over its title and out of the card
AURORE_TEST(long_detail_stays_beside_its_title)
{
    Harness h;
    auto* cell = new aurore::DetailCell();
    cell->setText("Address");
    cell->setDetailText(LONG_TEXT);
    cell->setWidth(700);
    cell->setFocusable(false); // focused, the text scrolls by instead
    cell->title->setTextColor(nvgRGB(0, 0, 0));
    cell->detail->setTextColor(nvgRGB(255, 255, 255));
    auto* box = blackScreen();
    box->addView(cell);
    h.push(new aurore::Activity(box));
    h.settle();

    AURORE_CHECK(cell->detail->isTruncated());
    AURORE_CHECK(h.cutTexts() == std::vector<std::string> { LONG_TEXT });
    // Its free room taken, but nothing of it over the title
    const auto shot   = h.screenshot();
    const auto title  = cell->title->getFrame();
    const auto detail = cell->detail->getFrame();
    int over          = 0;
    for (int x = (int)title.getMinX(); x < (int)(title.getMinX() + cell->title->getDrawnWidth()); x++)
        for (int y = (int)detail.getMinY(); y < (int)detail.getMaxY(); y++)
            over += shot.at(x, y)[0] > 200;
    AURORE_CHECK_EQ(over, 0);
}

// Free room before the detail: a text longer than its box is drawn over it, whole
AURORE_TEST(detail_takes_the_free_room)
{
    Harness h;
    const std::string detail = "Flexbox, alignment, spacing, wrapping";
    auto* cell               = new aurore::DetailCell();
    cell->setText("Layout");
    cell->setDetailText(detail);
    cell->setWidth(700);
    cell->setFocusable(false); // focused, the text scrolls by instead
    auto* box = blackScreen();
    box->addView(cell);
    h.push(new aurore::Activity(box));
    h.settle();
    AURORE_CHECK(cell->detail->getDrawnWidth() < 400);
    AURORE_CHECK(!cell->detail->isTruncated());

    // A title that needs the room: cut again, and whole again once it is short
    cell->setText("Layout of the views of a screen, and of theirs");
    h.settle();
    AURORE_CHECK(cell->detail->isTruncated());
    cell->setText("Layout");
    h.settle();
    AURORE_CHECK(!cell->detail->isTruncated());
}

// A slider's value is never cut, at any text size
AURORE_TEST(slider_value_is_left_whole)
{
    Harness h;
    for (float scale : { 1.0f, 1.25f, 1.5f })
    {
        aurore::Application::setTextScale(scale);
        auto* cell = new aurore::SliderCell();
        cell->init("Volume", 1.0f, [](float) {});
        cell->setDetailText("100 %");
        cell->setWidth(700);
        auto* box = blackScreen();
        box->addView(cell);
        h.push(new aurore::Activity(box));
        h.settle();
        AURORE_CHECK(!cell->detail->isTruncated());
    }
    aurore::Application::setTextScale(1.0f);
}

// A text on several lines: each in the middle of the label, or against its right
// side (the space and the letter after a cut were counted in its line)
AURORE_TEST(wrapped_lines_are_aligned)
{
    Harness h;
    for (auto align : { aurore::HorizontalAlign::CENTER, aurore::HorizontalAlign::RIGHT })
    {
        auto* label = labelOf("Hum mum hem hum mum hem Hum mum hem hum mum hem Hum", align);
        label->setSingleLine(false);
        auto* box = blackScreen();
        box->addView(label);
        h.push(new aurore::Activity(box));
        h.settle();

        const auto shot  = h.screenshot();
        const auto frame = label->getFrame();
        const float line = 28 * label->getLineHeight();
        const int lines  = (int)std::lround(frame.getHeight() / line);
        AURORE_CHECK(lines >= 3);
        for (int i = 0; i < lines; i++)
        {
            const Ink ink   = inkOf(shot, aurore::Rect(frame.getMinX(), frame.getMinY() + i * line, frame.getWidth(), line));
            const int left  = ink.first - MARGIN;
            const int right = MARGIN + WIDTH - 1 - ink.last;
            AURORE_CHECK(ink.first >= MARGIN);
            if (align == aurore::HorizontalAlign::CENTER)
                AURORE_CHECK(std::abs(left - right) <= 3); // an M has more room on its left than on its right
            else
                AURORE_CHECK(right <= 3);
        }
    }
}

// A title longer than the dialog is wide was cut on one line
AURORE_TEST(long_notice_title_wraps)
{
    Harness h;
    h.push(new aurore::Activity(blackScreen()));
    const std::string title = "The console could not reach the server and will try again in a few minutes";
    ui::notice("info", ui::Check::Warn, title, "Check the network settings of the console.");
    h.settle();

    AURORE_CHECK(h.cutTexts().empty());
    auto* label = h.findText(title);
    AURORE_CHECK(label != nullptr);
    if (label)
        AURORE_CHECK(label->getHeight() > 40); // more than one line of 23 px
}

// What a platform adds after each letter: the view is as wide, a line cut to its width and a
// text whose size the profile says nothing of included
AURORE_TEST(letters_are_spaced)
{
    Harness h;
    auto* box   = blackScreen();
    auto* plain = new aurore::Label();
    auto* apart = new aurore::Label();
    auto* tight = new aurore::Label();
    for (aurore::Label* label : { plain, apart, tight })
    {
        label->setText("Ten letters");
        label->setFontSize(20);
        label->setTextColor(nvgRGB(255, 255, 255));
        label->setAlignSelf(aurore::AlignSelf::FLEX_START);
        box->addView(label);
    }
    AURORE_CHECK_EQ(plain->getLetterSpacing(20), 0.0f);
    apart->setLetterSpacing(0.5f);
    tight->applyXMLAttribute("letterSpacing", "-0.5");
    h.push(new aurore::Activity(box));
    h.settle();
    AURORE_CHECK(std::fabs(apart->getWidth() - plain->getWidth() - 5) <= 1.01f);
    AURORE_CHECK(std::fabs(plain->getWidth() - tight->getWidth() - 5) <= 1.01f);
    const Ink wide = inkOf(h.screenshot(), apart->getFrame()), usual = inkOf(h.screenshot(), plain->getFrame());
    AURORE_CHECK(std::abs(wide.last - usual.last - 5) <= 1);

    // From the profile, by size and weight
    aurore::Application::setUserProfile("android");
    aurore::Application::refreshProfile();
    AURORE_CHECK_EQ(aurore::Application::getLetterSpacing(16, 400), 0.5f);
    AURORE_CHECK_EQ(aurore::Application::getLetterSpacing(16, 500), 0.15f);
    AURORE_CHECK_EQ(aurore::Application::getLetterSpacing(20, 400), 0.0f);
    AURORE_CHECK_EQ(plain->getLetterSpacing(20), 0.0f);
    plain->setFontSize(16);
    AURORE_CHECK_EQ(plain->getLetterSpacing(16), 0.5f);
    AURORE_CHECK_EQ(apart->getLetterSpacing(20), 0.5f); // its own is kept
    AURORE_CHECK_EQ(apart->getLetterSpacing(10), 0.25f); // and follows a text drawn smaller
    aurore::Application::setUserProfile("");
    aurore::Application::refreshProfile();
    AURORE_CHECK_EQ(plain->getLetterSpacing(16), 0.0f);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}

// A font taller than its em (0.97 above the baseline, 0.29 below): its middle is on the
// label's, on one line or several, and not above
AURORE_TEST(tall_font_is_centred)
{
    Harness h;
    AURORE_CHECK(aurore::Application::loadFontFromFile("test/tall", AURORE_ASSET("font/sora_bold_latin.ttf")));
    const float size     = 60;
    const float baseline = size * (0.97f - 0.29f) / 2; // under the middle of a line
    auto* box            = blackScreen();
    auto* single         = labelOf("H", aurore::HorizontalAlign::LEFT);
    auto* roomy          = labelOf("H", aurore::HorizontalAlign::CENTER);
    auto* wrapped        = labelOf("H\nH", aurore::HorizontalAlign::LEFT);
    wrapped->setSingleLine(false);
    roomy->setHeight(100);
    for (auto* label : { single, roomy, wrapped })
    {
        label->setFont(aurore::Application::getFont("test/tall"));
        label->setFontSize(size);
        label->setLineHeight(1.5f);
        label->setMarginTop(40);
        box->addView(label);
    }
    h.push(new aurore::Activity(box));
    h.settle();

    const auto shot = h.screenshot();
    for (auto* label : { single, roomy })
        AURORE_CHECK(std::fabs(rowsOf(shot, label->getFrame(), 50).last + 1 - (label->getFrame().getMidY() + baseline)) <= 1.0f);
    // The last of two lines, from the top of the label: a line of 1 em, 1.5 em lower than the first
    AURORE_CHECK(std::fabs(rowsOf(shot, wrapped->getFrame(), 90).last + 1 - (wrapped->getFrame().getMinY() + size * 2 + baseline)) <= 1.0f);
}

// A text that scrolls by is cut on its sides, not under its letters
AURORE_TEST(scrolling_text_keeps_its_descenders)
{
    Harness h;
    AURORE_CHECK(aurore::Application::loadFontFromFile("test/tall", AURORE_ASSET("font/sora_bold_latin.ttf")));
    auto* box   = blackScreen();
    auto* still = labelOf("gypq gypq gypq gypq gypq gypq", aurore::HorizontalAlign::LEFT);
    auto* moves = labelOf("gypq gypq gypq gypq gypq gypq", aurore::HorizontalAlign::LEFT);
    for (auto* label : { still, moves })
    {
        label->setFont(aurore::Application::getFont("test/tall"));
        label->setFontSize(60);
        label->setLineHeight(1);
        label->setMarginTop(60);
        box->addView(label);
    }
    h.push(new aurore::Activity(box));
    h.settle();
    moves->setAnimated(true);
    h.advance(16);

    const auto shot = h.screenshot();
    const Ink a = rowsOf(shot, still->getFrame(), 55), b = rowsOf(shot, moves->getFrame(), 55);
    AURORE_CHECK_EQ(b.last - (int)moves->getFrame().getMidY(), a.last - (int)still->getFrame().getMidY());
    AURORE_CHECK_EQ(b.first - (int)moves->getFrame().getMidY(), a.first - (int)still->getFrame().getMidY());
    const Ink sides = inkOf(shot, moves->getFrame());
    AURORE_CHECK(sides.first >= MARGIN - 1 && sides.last <= MARGIN + WIDTH);
}
