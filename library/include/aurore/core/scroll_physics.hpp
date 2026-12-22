// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// How a scrolling view moves on each platform, without a clock or a window:
// what a profile's `[scroll]` asks for, and the laws themselves (a fling, the
// edge it runs into, the wheel). views/native_scroller.hpp puts them on the
// frame's clock.

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <aurore/core/motion.hpp>

namespace aurore
{

/// How a released drag slows down (`fling = ...`).
struct ScrollFling
{
    enum class Kind
    {
        DECAY, ///< `decay(k)`: the speed falls as exp(-k t) (UIScrollView, GTK, InteractionTracker)
        SPLINE, ///< `spline(friction)`: Android's OverScroller
        DECELERATION, ///< `deceleration(px_s2, factor)`: constant, the speed multiplied first (Kirigami)
    };

    Kind kind    = Kind::DECAY;
    float rate   = 4.0f; ///< k (1/s), the friction, or the deceleration (px/s^2)
    float factor = 1.0f; ///< what the release speed is multiplied by

    /// Seconds until it stops by itself, from `velocity` (px/s)
    float duration(float velocity) const;
    /// The distance covered `seconds` after a release at `velocity`, its sign included
    float distance(float velocity, float seconds) const;
    /// The speed at that time
    float speed(float velocity, float seconds) const;

  private:
    float release(float velocity) const; // the speed it starts at
};

/// What an edge does to a drag or a fling that goes past it (`overscroll = ...`).
enum class ScrollEdge
{
    NONE, ///< it stops there
    RUBBER, ///< the content follows, less and less (macOS, iOS): `rubber(coefficient)`
    GLOW, ///< the content stays, a light grows from the edge (libadwaita): `glow(max, fling_max)`
    STRETCH, ///< the content is stretched from the edge (Android 12): `stretch`
};

/// How the edge gives back what was pulled (`bounce = ...`).
struct ScrollBounce
{
    enum class Kind
    {
        DECAY, ///< `decay(k, f)`: (x + f v t) exp(-k t)
        SPRING, ///< `spring(stiffness, ratio, f)`: a damped spring of mass 1
    };

    Kind kind        = Kind::SPRING;
    float stiffness  = 100.0f; ///< the spring's, or k (1/s)
    float ratio      = 1.0f; ///< the spring's damping ratio, at most 1
    float absorption = 1.0f; ///< f: how much of the speed of the impact is kept

    /// How far past the edge, `seconds` after `over` px at `velocity` (px/s)
    float at(float over, float velocity, float seconds) const;
};

/// How far a notch of the wheel goes (`wheel = ...`).
struct ScrollWheel
{
    enum class Kind
    {
        PX, ///< `px(n)`: n px a notch
        LINES, ///< `lines(n)`: n px a line, the system's lines a notch
        PAGE, ///< `page(e)`: the view's length to the power e (GTK)
    };

    Kind kind   = Kind::LINES;
    float value = 16.0f;

    /// Pixels a notch, in a view `viewport` long, with the system's `lines` (0 or less: a page)
    float step(float viewport, float lines) const;
};

/// The scroll bar (`bar_* = ...`), in logical px and ms.
struct ScrollBarSpec
{
    float width           = 4.0f;
    float widthHover      = 4.0f; ///< with the pointer on it
    float margin          = 2.0f; ///< from the edge of the view
    float marginHover     = 2.0f;
    float inset           = 0.0f; ///< from both ends
    float minLength       = 20.0f;
    float radius          = -1.0f; ///< less than 0: half the width
    float opacity[2]      = { 0.3f, 0.3f }; ///< of its colour, on a light and on a dark theme
    float opacityHover[2] = { 0.3f, 0.3f };
    float trackOpacity    = 0.0f; ///< of the track, shown with the pointer on it
    bool ink              = false; ///< black on a light theme and white on a dark one, not the text's colour
    bool hoverAccent      = false; ///< the accent under the pointer
    bool autoHide         = true;
    bool pointerShows     = false; ///< the pointer moving over the view shows it too, not only scrolling
    float delay           = 600.0f; ///< still for that long, it fades
    MotionSpec fade       = { 300.0f, EasingFunction::linear };
    MotionSpec fadeIn     = { 0.0f, EasingFunction::linear };
    MotionSpec resize     = { 0.0f, EasingFunction::linear }; ///< between the two widths
    float hoverDelay      = 0.0f; ///< the pointer on it for that long, it widens
    float leaveDelay      = 0.0f; ///< the pointer gone for that long, it thins
};

/// What a profile's `[scroll]` says. A profile without one scrolls as
/// ScrollingFrame always did.
struct ScrollSpec
{
    ScrollFling fling;
    ScrollEdge edge    = ScrollEdge::NONE;
    float rubber       = 0.55f; ///< rubber's coefficient
    float glowMax      = 100.0f; ///< the most a drag pulls the glow
    float glowFlingMax = 50.0f; ///< and a fling
    ScrollBounce bounce;
    ScrollWheel wheel;
    MotionSpec wheelMotion = { 0.0f, EasingFunction::linear }; ///< from notch to notch; 0: at once
    float wheelElastic     = 0.0f; ///< how much of the wheel's way past an edge is kept; 0: it stops there
    ScrollBarSpec bar;

    /// The displayed distance past an edge of a finger `pull` px past it, in a view `viewport` long
    float resist(float pull, float viewport) const;
    /// The inverse: the finger's distance for a displayed one
    float unresist(float over, float viewport) const;
    /// How fast resist() moves there (its derivative)
    float resistSlope(float pull, float viewport) const;
};

/// A `[scroll]` table. Nothing when it is empty; what cannot be read is
/// skipped and described in `warnings`.
std::optional<ScrollSpec> parseScrollSpec(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings = nullptr);

/// The scrolling of the profile in use, and the system's wheel.
class ScrollSettings
{
  public:
    static void load(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings = nullptr);
    /// nullptr when the profile has no `[scroll]`
    static const ScrollSpec* spec();
    /// The lines a notch scrolls, from the system (Windows, KDE); 0 or less: a page a notch. Nothing known: 3.
    static void setWheelLines(std::optional<float> lines);
    static float wheelLines();
};

/// A movement by itself from a release: the fling, then the edge. All in px
/// and seconds; the offsets go from 0 to `limit`.
class ScrollGlide
{
  public:
    struct State
    {
        float offset = 0.0f; ///< in [0, limit]
        float over   = 0.0f; ///< past the edge as displayed: below 0 at the start, above at the end
        bool done    = true;
    };

    ScrollGlide() = default;
    /// Released at `offset`, `velocity` px/s
    static ScrollGlide fling(const ScrollSpec& spec, float offset, float velocity, float limit, float viewport);
    /// Released `over` px past the edge it is nearest to
    static ScrollGlide bounce(const ScrollSpec& spec, float over, float velocity, float limit, float viewport);

    State at(float seconds) const;

  private:
    void startBounce(float when, float over, float velocity, float viewport);

    ScrollSpec spec;
    float start    = 0.0f;
    float velocity = 0.0f;
    float limit    = 0.0f;
    float flingEnd = 0.0f; // seconds: it stopped, or met the edge
    bool bounces   = false;
    float over0    = 0.0f; // the bounce: where, how fast, from when
    float over0V   = 0.0f;
    float cap      = 0.0f; // the most it shows, 0: no limit
    float capAt    = -1.0f; // when it meets the cap: it starts again from there, at rest
    float edge     = 0.0f; // the offset of the edge it bounces on
};

/// Where the thumb of a bar is, along a track as long as the view: from its
/// start, and how long. Past an edge (`over`) with a rubber one, it shrinks
/// against its end.
struct ScrollThumb
{
    float position = 0.0f;
    float length   = 0.0f;
};
ScrollThumb scrollThumb(const ScrollSpec& spec, float viewport, float content, float offset, float over);

/// How much Android stretches a view pulled by `pull` of its length (0 to 1):
/// the content is (1 + this) times as long
float androidStretch(float pull);

} // namespace aurore
