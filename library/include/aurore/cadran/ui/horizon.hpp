// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// cadran::horizon — the pieces of the `horizon` profile (docs/profiles.md): a
// main screen of a few places, named at the top between L and R, where the shore of
// a landscape shows what the app has to say: a day, how far a download is. The
// landscape itself and its reflection are mosaic::Landscape's, the names
// mosaic::Tabs'. They take the colours, the corners and the focus of the profile in
// use, whichever it is: an app asks wanted() to know whether its main screen should
// be made of them.
#pragma once

#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/cadran/ui/mosaic.hpp>

namespace cadran::horizon
{
using mosaic::Tone;

/// The profile in use has its main screen on a shore (`[components] home = horizon`).
bool wanted();

/// The places of the main screen, for top_bar(): mosaic::Tabs whose pill says which
/// one is shown. bind() gives them L and R.
mosaic::Tabs* places(const std::vector<std::string>& names, int selected = 0);

/// The line at the top of the main screen: `brand` at its left, `places` in the middle
/// of the screen, `end` at its right (a clock, a count; nullptr: nothing). A name too
/// long for its share is drawn smaller, then cut: the sides keep 210 px at least.
aurore::Box* top_bar(aurore::View* brand, aurore::View* places, aurore::View* end = nullptr);

/// The shore as a line of data, from one value to another: minutes of a day, a
/// percentage. Parts of it are filled, pictures stand on it, a light hangs over the
/// present one with its way down to the end of the line, words are written under it.
/// As wide as it is laid out; its line is dp(`above`) under its top: put it where the
/// shore of the Landscape is (mosaic::Landscape::down()). It takes no focus: a screen says the same in words.
class ShoreLine : public aurore::Box
{
  public:
    /// A part of the line, filled in the ink of its tone.
    struct Part
    {
        float from, to;
        Tone tone  = Tone::ACCENT;
        bool ahead = false; ///< still to come: a lighter fill
    };

    explicit ShoreLine(float above = 140);

    /// The values at both ends: 0 to 1 at first. The parts given after another range are
    /// shown at once.
    void set_range(float from, float to);
    /// In order; one begins where another ends without a gap between them. The line
    /// goes from what it showed to these, part by part; at once with the motion off, or
    /// when it showed none.
    /// One too short to be seen is a dot.
    void set_parts(std::vector<Part> parts);

    /// `view` (a cover, an icon; its size is its own) stands on the line at `at`. Where
    /// two would touch, only the one added last is shown: its part of the line stays.
    void add_mark(float at, aurore::View* view);
    void clear_marks();

    /// The light over the line, and a knob on it, at `at`. `way`: dots from it down to
    /// the end of the line, where the day ends.
    void set_light(float at, bool way = true);
    void clear_light();

    /// Under both ends of the line, `note` after the last one in a quieter ink.
    void set_ends(const std::string& start, const std::string& end, const std::string& note = "");
    /// Under `at`, moved aside where it would touch the others, not shown where they leave
    /// it no room. "" takes it away.
    void set_word(float at, const std::string& text);

    void removeView(aurore::View* view, bool free = true) override;
    /// The marks only: the words are the line's own.
    void clearViews(bool free = true) override;

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    struct Mark
    {
        float at;
        aurore::View* view;
    };

    float along(float at) const; ///< 0 to 1, from one end to the other
    void place(float width); ///< the marks and the word, where their values are
    void draw_light(NVGcontext* vg, float x, float line, float width, aurore::Theme theme);

    float above;
    float from = 0, to = 1;
    std::vector<Part> parts, before; ///< the parts, and those they come from
    std::vector<Mark> marks;
    float light = 0;
    bool lit = false, way = true;
    bool rescaled      = false; ///< the parts are of the range before
    aurore::Time since = 0; ///< of the change being shown
    float word_at      = 0;

    aurore::Label* start = nullptr;
    aurore::Box* last    = nullptr;
    aurore::Label* end   = nullptr;
    aurore::Label* note  = nullptr;
    aurore::Label* word  = nullptr;
};
} // namespace cadran::horizon
