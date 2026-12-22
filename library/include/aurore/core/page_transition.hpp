// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <string_view>

#include <aurore/core/motion.hpp>

namespace aurore
{

class Activity;
class FrameContext;
class View;
enum class TransitionAnimation;

/**
 * How a page takes the place of another: the variant `page` of a profile's
 * `[components]`. Each follows what its platform does (docs/profiles.md gives
 * the sources); without one, a pushed page fades in over the other.
 */
enum class PageVariant
{
    NONE, ///< the core's own fade
    CUT, ///< macOS: at once, no transition
    FADE, ///< Switch: a cross-fade, at the speed of the profile's page roles
    ENTRANCE, ///< Windows: the page goes, then the next one rises into place
    SLIDE_OVER, ///< GNOME: the page slides over the other, which stays still, shaded
    PARALLAX, ///< iOS, macOS: the page slides over the other, which moves back by a third
    SHIFT, ///< Android: both move by the same short distance, the one on top fades quickly
    SLIDE_FADE, ///< KDE: both move by half the width and cross-fade
};

/// The variant called `name` ("cut", "fade", "entrance", "slide-over", "parallax", "shift",
/// "slide-fade"), NONE for anything else
PageVariant parsePageVariant(std::string_view name);

/// Where a page is drawn: moved by x and y, at `alpha`
struct PagePose
{
    float x     = 0.0f;
    float y     = 0.0f;
    float alpha = 1.0f;
};

/// The two pages at one moment: the one on top (it arrives on a push, leaves
/// on a pop) and the one under it
struct PageTransitionFrame
{
    PagePose top;
    PagePose below;
    float shade  = 0.0f; ///< how much of the shade covers the page below (0 to 1)
    float shadow = 0.0f; ///< the shadow at the edge of the page on top (0 to 1)
};

/// How long the transition lasts, in ms at the usual speed. `in` and `out` are
/// the roles `page_in` and `page_out`.
float pageTransitionDuration(PageVariant variant, bool pop, const MotionSpec& in, const MotionSpec& out);

/// The two pages `ms` after the start, on a screen `width` wide
PageTransitionFrame pageTransitionAt(PageVariant variant, bool pop, float ms, float width, const MotionSpec& in, const MotionSpec& out);

/**
 * The transition being played, one at most: Application starts it when a page
 * is pushed, popped or replaced, and its frame loop draws what goes under the
 * page on top. An overlay (a dialog, a dropdown: a translucent activity) is no
 * page and keeps its own animation.
 */
class PageTransition
{
  public:
    /// The profile animates this page itself, in place of `animation`
    static bool handles(Activity* page, TransitionAnimation animation);

    /// The animation to play instead of the fade asked for: none when the
    /// profile's pages change at once (`cut`)
    static TransitionAnimation resolve(Activity* page, TransitionAnimation animation);

    /// Plays it. `below` may be nullptr (nothing to move under the page).
    /// `end` runs once, after the pages are back at their place.
    static void start(bool pop, Activity* top, Activity* below, std::function<void()> end);
    static bool isRunning();
    /// How long the one just started lasts, in ms at the system's speed
    static float duration();
    /// Jumps to the end, and runs what waits for it
    static void finish();
    /// `activity` is being destroyed
    static void forget(Activity* activity);

    /// What goes between the two pages (the shade, the shadow, a ground under
    /// a page that has none), before `page` is drawn
    static void drawUnder(FrameContext* ctx, View* page);

  private:
    static void pose();
    static void settle();
};

} // namespace aurore
