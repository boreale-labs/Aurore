// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <aurore/core/curve.hpp>

namespace aurore
{

/**
 * What a movement is for. A profile's `[motion]` gives a duration and a curve
 * to each role (`show = 200 bezier(0, 0, 0, 1)`), the way the platform's own
 * design guide does; a role the profile does not name keeps the duration of
 * the style's `aurore/animations/*` metric and the easing it always had, so
 * the `switch` profile and the neutral one move exactly as before.
 */
enum class MotionRole
{
    SHOW, ///< a view fades in (View::show)
    HIDE, ///< a view fades out (View::hide)
    HIGHLIGHT, ///< the focus highlight appears
    PRESS, ///< a press: the click animation, a switch cell's bounce
    COLLAPSE, ///< a view folds away
    SCROLL, ///< a list scrolls to its target, or snaps back
    TOAST, ///< a notification slides in and out
    DROPDOWN, ///< a dropdown's list rises
    PAGE_IN, ///< a page arrives (page_transition.hpp)
    PAGE_OUT, ///< a page leaves
    DIALOG, ///< a dialog appears
    SHEET, ///< a sheet slides in
    DIALOG_OUT, ///< a dialog goes
    DIALOG_FADE, ///< the opacity of a dialog and of the backdrop behind a sheet, both ways
    SHEET_OUT, ///< a sheet slides out
    TOGGLE, ///< a switch's knob crosses its track
    CHECK, ///< a check box fills and its check appears
    RADIO, ///< a radio button's dot appears
    SEGMENT, ///< another segment of a segmented control is selected
};

inline constexpr int MOTION_ROLE_COUNT = 19;

/// The key of `role` in `[motion]`: "show", "page_in"...
const char* motionRoleName(MotionRole role);

/// A duration (ms) and a curve. A spring with no duration of its own lasts
/// until it settles.
struct MotionSpec
{
    float duration = 0.0f;
    MotionCurve curve;

    /// The progress `ms` after the start: 0 before it, 1 from the end on
    float progress(float ms) const;
    /// When it first reaches its target, in ms: the end, or earlier for a
    /// spring that overshoots (a movement that must not come back stops there)
    float arrival() const;
};

/// A curve as a profile writes it: `bezier(x1, y1, x2, y2)` (CSS's
/// `cubic-bezier` is accepted too), `spring(stiffness, ratio)`,
/// `spring-bounce(duration_s, bounce)` (SwiftUI's), or the name of an easing
/// (`linear`, `cubic-out`, `quadraticInOut`...). Nothing for anything else.
std::optional<MotionCurve> parseMotionCurve(std::string_view text);

/// `[duration] curve` (`200 bezier(0, 0, 0, 1)`, `150ms linear`,
/// `spring(1600, 1)`). `why` receives what is wrong.
std::optional<MotionSpec> parseMotionSpec(std::string_view text, std::string* why = nullptr);

/// A curve as the text parseMotionCurve reads
std::string motionCurveText(const MotionCurve& curve);

/// The motion of the profile in use and the system's wish to move less.
class Motion
{
  public:
    /// Replaces the roles by a profile's `[motion]` table (`role -> spec`).
    /// What cannot be read is skipped and described in `warnings`.
    static void load(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings = nullptr);
    static void clear();

    /// The spec the profile gives to `role`, nothing if it names none
    static const MotionSpec* spec(MotionRole role);

    /// The system's speed for animations: 1 as usual, 0.5 twice as fast, 0 none
    /// (the "reduce motion" or "animations off" setting). Nothing known: 1.
    static void setSystemScale(float scale);
    static float systemScale();
    /// The system asks for no movement at all (scale 0)
    static bool systemReduced();

    /// `duration` (ms) at the system's speed
    static float scaled(float duration);
    /// The role's duration at the system's speed: the profile's, or `fallback`
    static float duration(MotionRole role, float fallback);
    /// The same, before the system's speed (for a caller that passes a duration on)
    static float baseDuration(MotionRole role, float fallback);
    /// The role's curve: the profile's, or `fallback`
    static MotionCurve curve(MotionRole role, const MotionCurve& fallback);
};

} // namespace aurore
