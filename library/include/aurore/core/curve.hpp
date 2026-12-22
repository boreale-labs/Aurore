// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#pragma once

// The curves an Animatable moves along (animation.hpp), without the clock: the
// easings, a cubic Bezier, a damped spring.

namespace aurore
{

// The easings of Robert Penner's set, as Tweeny names them (curve.cpp
// draws them with Tweeny's)
enum class EasingFunction
{
    def,
    linear,
    stepped,
    quadraticIn,
    quadraticOut,
    quadraticInOut,
    cubicIn,
    cubicOut,
    cubicInOut,
    quarticIn,
    quarticOut,
    quarticInOut,
    quinticIn,
    quinticOut,
    quinticInOut,
    sinusoidalIn,
    sinusoidalOut,
    sinusoidalInOut,
    exponentialIn,
    exponentialOut,
    exponentialInOut,
    circularIn,
    circularOut,
    circularInOut,
    bounceIn,
    bounceOut,
    bounceInOut,
    elasticIn,
    elasticOut,
    elasticInOut,
    backIn,
    backOut,
    backInOut,
    emphasized, ///< Material's and Android's `fast_out_extra_slow_in`: two Beziers end to end
};

/// `easing`'s curve at `position` (0 to 1), from 0 to 1: what an Animatable
/// moves by, for a view that draws its own motion
float ease(EasingFunction easing, float position);

/// A CSS-style cubic Bezier easing (`cubic-bezier(x1, y1, x2, y2)`): the
/// curve the Fluent, Material and libadwaita motion tokens are written as.
/// x1 and x2 stay in [0, 1] (so the curve is a function of time); y may leave
/// it (an overshoot).
struct CubicBezier
{
    float x1 = 0.0f, y1 = 0.0f, x2 = 1.0f, y2 = 1.0f;

    /// The progress (0 to 1) at the time `position` (0 to 1)
    float at(float position) const;
};

/// A damped spring from 0 to 1, at rest at the start, mass 1: what the HIG and
/// Material 3 Expressive describe their motion with. `ratio` < 1 overshoots
/// and rings, 1 settles without overshoot, > 1 is sluggish.
struct Spring
{
    float stiffness = 100.0f; ///< N/m, with a mass of 1: the angular frequency is its square root
    float ratio     = 1.0f; ///< the damping ratio (1 - bounce in SwiftUI's terms)
    float settle    = 0.0f; ///< seconds until it stays within 0.2 % of 1, set by make()

    /// A spring and its settle time. Stiffness and ratio are clamped to a usable range.
    static Spring make(float stiffness, float ratio);
    /// SwiftUI's `spring(duration:bounce:)`: stiffness (2 pi / duration)^2, ratio 1 - bounce
    static Spring makeByDuration(float durationSeconds, float bounce);

    /// The position (0 at rest at the start, 1 at the target) `seconds` after the release
    float at(float seconds) const;
};

/// How an Animatable step moves from where it was to its target: one of the
/// easings above, a Bezier or a spring.
struct MotionCurve
{
    enum class Kind
    {
        EASING,
        BEZIER,
        SPRING,
    };

    Kind kind             = Kind::EASING;
    EasingFunction easing = EasingFunction::quadraticOut;
    CubicBezier bezier    = {};
    Spring spring         = {};

    MotionCurve() = default;
    MotionCurve(EasingFunction easing)
        : easing(easing)
    {
    }
    static MotionCurve fromBezier(float x1, float y1, float x2, float y2);
    static MotionCurve fromSpring(Spring spring);

    /// The progress at the time `position` (0 to 1) of the step: 0 to 1, a
    /// spring or a Bezier may overshoot. A spring's time is mapped on its settle time.
    float at(float position) const;
    /// A value `position` of the way from `from` to `to` (the easings keep Tweeny's own numbers)
    float apply(float position, float from, float to) const;
    /// Where a spring settles by itself, in ms (0 for the other kinds)
    float settleMs() const { return this->kind == Kind::SPRING ? this->spring.settle * 1000.0f : 0.0f; }
    bool operator==(const MotionCurve& other) const;
};

} // namespace aurore
