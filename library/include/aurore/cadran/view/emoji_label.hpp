// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// emoji_label — a label that draws the emoji in its text, each a picture of
// resources/img/emoji/, since the console's font has none. It is laid out as
// any aurore::Label (it wraps, is cut, follows the text size): the pictures
// take the place of a blank glyph. A text without an emoji costs a label.
// The emoji are those written as such; a text with shortcodes (":robot:") goes
// through markdown::parse or util/emoji.hpp first.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <aurore.hpp>

namespace emoji_label
{

/// The resource path of the picture of an emoji (named as util/emoji.hpp does):
/// its own, that of a sign drawn alike (✓ as ✔️), or for joined emoji the first
/// one's. "" when there is none.
std::string picture(const std::string& icon);

/// The label. An emoji whose picture is "" is dropped, with the space it leaves.
class EmojiLabel : public aurore::Label
{
  public:
    /// `find` gives the picture of an emoji, called while setText() runs only.
    explicit EmojiLabel(std::function<std::string(const std::string&)> find = picture);

    /// The font first, if not the app's (setFont()): the text is made for it.
    void setText(const std::string& text) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override;

  protected:
    std::string getDefaultAccessibilityLabel() override { return this->source; }

  private:
    // Where a picture goes: which one, and its place from the label's corner.
    struct Spot
    {
        size_t picture = 0;
        float x        = 0;
        float y        = 0;
    };

    void place(NVGcontext* vg, float width, float height);

    std::function<std::string(const std::string&)> find;
    std::string source; // the text as given
    std::vector<std::unique_ptr<aurore::Image>> images; // one for each different emoji
    std::vector<size_t> order; // which one, in the order of the text
    std::vector<Spot> spots;
    std::string placedText; // what `spots` was made for
    float placedWidth                   = -1;
    float placedHeight                  = -1;
    float placedSize                    = -1;
    bool placedWrapped                  = false;
    aurore::HorizontalAlign placedAlign = aurore::HorizontalAlign::LEFT;
};

} // namespace emoji_label
