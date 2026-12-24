// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The emoji of a text drawn in it: every shortcode has its picture, a label
// leaves the room of one and draws it there, on the right line, and what has
// no picture leaves no gap.

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/cadran/util/emoji.hpp>
#include <aurore/cadran/util/markdown.hpp>
#include <aurore/cadran/view/emoji_label.hpp>
#include <aurore/cadran/view/markdown_view.hpp>
#include <aurore/test/harness.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using aurore::test::Harness;
using emoji_label::EmojiLabel;

namespace
{

constexpr int MARGIN = 100;

EmojiLabel* show(Harness& h, const std::string& text, float width = 0)
{
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setPadding(MARGIN);
    box->setAlignItems(aurore::AlignItems::FLEX_START);
    box->setBackgroundColor(nvgRGB(0, 0, 0));
    auto* label = new EmojiLabel();
    label->setText(text);
    label->setFontSize(30);
    label->setTextColor(nvgRGB(255, 255, 255));
    if (width > 0)
        label->setWidth(width);
    box->addView(label);
    h.push(new aurore::Activity(box));
    h.settle();
    return label;
}

// The columns (or the rows) holding a red pixel: "🔴" is drawn, text is white
struct Red
{
    int left = 1 << 20, right = -1, top = 1 << 20, bottom = -1;
    bool any() const { return this->right >= 0; }
};

Red redOf(Harness& h)
{
    Red red;
    const auto image = h.screenshot();
    for (int y = 0; y < image.height; y++)
        for (int x = 0; x < image.width; x++)
            if (const auto p = image.at(x, y); p[0] > 150 && p[1] < 80 && p[2] < 100)
            {
                red.left   = std::min(red.left, x);
                red.right  = std::max(red.right, x);
                red.top    = std::min(red.top, y);
                red.bottom = std::max(red.bottom, y);
            }
    return red;
}

} // namespace

AURORE_TEST(every_shortcode_has_its_picture)
{
    Harness h;
    for (const emoji::Code& code : emoji::CODES)
        AURORE_CHECK(emoji_label::picture(code.icon) == std::string("img/emoji/") + code.icon + ".png");
    AURORE_CHECK(emoji_label::picture("2713") == "img/emoji/2714.png"); // ✓ as ✔️
    AURORE_CHECK(emoji_label::picture("1f916-200d-1f680") == "img/emoji/1f916.png"); // unknown together: the first
    AURORE_CHECK(emoji_label::picture("1faff").empty() && emoji_label::picture("").empty() && emoji_label::picture("../x").empty());
}

AURORE_TEST(an_emoji_is_drawn_in_its_text)
{
    Harness h;
    const float before = show(h, "ab")->getWidth();
    const float after  = show(h, "cd")->getWidth();
    const float text   = show(h, "ab  cd")->getWidth();
    auto* label        = show(h, "ab \U0001F534 cd");
    const auto frame   = label->getFrame();
    AURORE_CHECK(std::abs(frame.getWidth() - text - 36) <= 2); // the room of one picture: 1.2 em
    const Red red = redOf(h);
    AURORE_CHECK(red.any());
    AURORE_CHECK(red.left > MARGIN + before && red.right < frame.getMaxX() - after);
    AURORE_CHECK(red.bottom - red.top >= 26 && red.bottom - red.top <= 34);
    AURORE_CHECK(std::abs((red.top + red.bottom) / 2.0f - frame.getMidY()) <= 2);
    AURORE_CHECK(label->getAccessibilityLabel() == "ab \U0001F534 cd");
}

AURORE_TEST(an_emoji_wraps_with_its_text)
{
    Harness h;
    auto* label      = show(h, "Some words that fill the first line and more, then \U0001F534", 400);
    const auto frame = label->getFrame();
    AURORE_CHECK(frame.getHeight() > 60);
    const Red red = redOf(h);
    AURORE_CHECK(red.any());
    AURORE_CHECK(red.top >= frame.getMinY() + 30 && red.bottom <= frame.getMaxY() + 2);
    AURORE_CHECK(red.right <= frame.getMaxX());

    // Aligned to the right, it ends the line there
    auto* right = show(h, "ab \U0001F534", 400);
    right->setHorizontalAlign(aurore::HorizontalAlign::RIGHT);
    h.settle();
    AURORE_CHECK(redOf(h).right >= MARGIN + 400 - 6);
}

AURORE_TEST(an_emoji_without_a_picture_leaves_no_gap)
{
    Harness h;
    AURORE_CHECK(show(h, "ab \U0001FAFF cd")->getFullText() == "ab cd");
    AURORE_CHECK(show(h, "\U0001FAFF cd")->getFullText() == "cd");
    AURORE_CHECK(show(h, "12:30 \u2192 ok")->getFullText() == "12:30 \u2192 ok");
}

AURORE_TEST(release_notes_with_their_emoji)
{
    Harness h;
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setPadding(40);
    box->setAlignItems(aurore::AlignItems::STRETCH);
    box->setThemeColor("backgroundColor", "aurore/background");
    markdown_view::fill(box, markdown::parse(":robot: I have created a release beep boop\n---\n\n"
                                             "### :rocket: Features\n"
                                             "- **notes:** draw :sparkles: every emoji, \U0001F468\u200D\U0001F4BB and \U0001F1EB\U0001F1F7 with them :tada:\n"
                                             "- :framed_picture: pictures, `:robot:` as code, at 12:30:45\n"
                                             "- [x] :white_check_mark: tested\n\n"
                                             "## \U0001F5BC\uFE0F Before \u2714\uFE0F After \U0001F680\n"
                                             "> [!NOTE]\n> Keep :eyes: on it, :no_such_code:\n\n"
                                             "| :key: | \u2139\uFE0F |\n|---|---|\n| :bug: fixed | 1\uFE0F\u20E3 |\n"));
    h.push(new aurore::Activity(box));
    h.settle();
    AURORE_CHECK(h.matchesReference("markdown_emoji"));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
