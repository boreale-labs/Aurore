// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include <aurore/core/geometry.hpp>
#include <aurore/core/view.hpp>
#include <aurore/views/control_mark.hpp>

namespace aurore
{

/**
 * What Material 3 lays over a control in the colour of its text: a tint under
 * the pointer, and the ripple of a press, which starts where the finger is and
 * comes back to the middle. The ripple is Android's own (RippleDrawable; the
 * moments are `rippleAt`, core/controls.hpp), without its grain of sparkles.
 * A view keeps one and draws it over its fill, under its text.
 */
class StateLayer
{
  public:
    /// Over the shape (x, y, width, height) with corners of `radius`, for the
    /// states of `owner`. `enabled` false: nothing, and what is running stops.
    void draw(NVGcontext* vg, View* owner, float x, float y, float width, float height, float radius, NVGcolor ink, bool enabled = true);

    /// The same with each corner of its own, clockwise from the top left
    void draw(NVGcontext* vg, View* owner, float x, float y, float width, float height, const std::array<float, 4>& radii, NVGcolor ink, bool enabled = true);

    /// Where the next press comes from; without it, the middle (a key, a gamepad)
    void setTouch(Point position) { this->touch = position; }

    /// Notes where the presses on `owner`, which keeps this, start
    void follow(View* owner);

  private:
    struct Wave
    {
        Animatable progress = 0.0f;
        std::optional<Point> from;
        bool leaving = false;
    };

    ControlTransition hover;
    std::vector<std::unique_ptr<Wave>> waves; ///< one a press, the last is the one held
    std::optional<Point> touch;
    bool held = false;
};

} // namespace aurore
