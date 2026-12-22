// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/animation.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/view.hpp>

namespace aurore
{

/// The colours a platform's controls are drawn with, from the theme in use
struct ControlColors
{
    bool dark; ///< a light text on a dark page
    NVGcolor text, background;
    NVGcolor fill, onFill; ///< what is on: the accent and what is drawn on it
    NVGcolor outline, mutedInk; ///< Material's outline and on-surface-variant
    NVGcolor container, onContainer; ///< Material's secondary container and its ink
    NVGcolor highest; ///< Material's highest surface
    NVGcolor surface, secondary; ///< Material's surface container and secondary colour

    static ControlColors of(ControlKit kit, FrameContext* ctx);
};

/**
 * A value that follows its target: moved by the platform's own motion, at
 * once when the app or the system asks for less of it.
 */
class ControlTransition
{
  public:
    /// Goes to `target` in `duration` ms (0: at once)
    void to(float target, float duration, const MotionCurve& curve);
    /// Is at `target`
    void set(float target);
    float get() { return this->value; }

  private:
    Animatable value = 0.0f;
    float target     = 0.0f;
};

/**
 * The mark of a control, drawn as a platform's toolkit does: a switch, a
 * check box or a radio button (the `switch`, `checkbox` and `radio` slots of a
 * profile, docs/profiles.md). It takes no focus and no click: a cell owns it,
 * tells it its state, and lends it its own (hovered, pressed).
 */
class ControlMark : public View
{
  public:
    enum class Kind
    {
        TOGGLE,
        CHECKBOX,
        RADIO,
    };

    explicit ControlMark(Kind kind);

    /// The kit the profile names for `kind`
    static ControlKit kitOf(Kind kind);

    ControlKit getKit() const { return this->kit; }
    Kind getKind() const { return this->kind; }

    void setOn(bool on, bool animated = true);
    bool isOn() const { return this->on; }

    /// The view whose hover and press it shows, the cell it is in
    void setOwner(View* owner);

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  private:
    Kind kind;
    ControlKit kit;
    bool on     = false;
    View* owner = nullptr;

    ControlTransition position; ///< 0 off, 1 on: the knob, the check, the dot
    ControlTransition colour; ///< the same for the colours, where they have a time of their own
    ControlTransition hover, press;

    void drawSwitch(NVGcontext* vg, float x, float y, const ControlColors& colors);
    void drawCheckBox(NVGcontext* vg, float x, float y, const ControlColors& colors);
    void drawRadio(NVGcontext* vg, float x, float y, const ControlColors& colors);
};

/// The track of a slider `width` wide at (x, y), its thumb's centre at `centre`
void drawSliderTrack(NVGcontext* vg, ControlKit kit, const ControlColors& colors, float x, float y, float width, float centre, float alpha);
/// Its thumb, centred on (cx, cy); `hover` and `press` from 0 to 1
void drawSliderThumb(NVGcontext* vg, ControlKit kit, const ControlColors& colors, float cx, float cy, float hover, float press, float alpha);

} // namespace aurore
