// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// What Cadran draws as the desktop's own toolkit does under its profile (the
// `button` slot at `fluent`, `adwaita` or `breeze`): its chips, its badges, its
// corners. Anywhere else, Cadran's own look. Internal: not installed.
#pragma once

#include <string>
#include <aurore.hpp>

#include <aurore/core/controls.hpp>
#include <aurore/views/control_mark.hpp>

class CadranIcon;

namespace cadran::kit
{
class Mark;
}

namespace cadran::native
{

/// The desktop toolkit in use; ControlKit::NONE: Cadran's own look
aurore::ControlKit kit();

/// What a badge says, in the toolkits' words: information, success, caution, error
enum class Tone
{
    QUIET,
    OK,
    WARN,
    DANGER,
};
/// The tone of a mark's colour ("cadran/teal", "cadran/amber"…)
Tone tone_of(const std::string& color_key);

struct ToneColors
{
    NVGcolor fill, border, ink;
};
ToneColors tone_colors(aurore::ControlKit kit, Tone tone, aurore::FrameContext* ctx);

/// The face of a chip, under what is in it: its states fade as the toolkit's do
class ChipFace
{
  public:
    void draw(NVGcontext* vg, aurore::Box* chip, float x, float y, float width, float height, aurore::FrameContext* ctx);
    bool checked = false;

  private:
    aurore::ControlTransition hover, press, on;
};

/// A state in a word or two. Cadran's own look is what its maker gives it;
/// fit() gives it the toolkit's, which it then draws itself.
class Badge : public aurore::Box
{
  public:
    Badge();
    /// Its words, and what is before them (an icon, a mark; may be null). `lines`:
    /// the words may wrap. False, and nothing done, without a toolkit.
    bool fit(aurore::Label* words, aurore::View* mark, bool lines = false);
    void set_tone(Tone tone) { this->tone = tone; }
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override;

  private:
    aurore::ControlKit toolkit = aurore::ControlKit::NONE; ///< once fitted
    Tone tone                  = Tone::QUIET;
    aurore::Label* words       = nullptr;
    CadranIcon* icon           = nullptr;
    kit::Mark* mark            = nullptr; ///< its colour says the tone
};

/// A count, centred on (cx, cy): `docked` 0 in a row, 1 on the corner of an icon
void draw_count(NVGcontext* vg, aurore::FrameContext* ctx, float cx, float cy, const std::string& text, float docked, float alpha);

/// A card on the page: the platform's shadow, and no outline where it has none
void lift_card(aurore::Box* card);
} // namespace cadran::native
