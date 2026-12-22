// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The page transitions of each platform as functions of time. Plain math, no
// window: host tests build it alone.

#include <algorithm>
#include <cmath>
#include <aurore/core/page_transition.hpp>

namespace aurore
{

namespace
{

    // WinUI's EntranceNavigationTransitionInfo: the page rises by this much
    constexpr float PAGE_ENTRANCE_RISE = 140.0f;
    // libadwaita's AdwShadowHelper: the width of the shadow beside the page
    constexpr float PAGE_SHADOW_WIDTH = 56.0f;
    // The HIG's navigation: the page below moves back by a third
    constexpr float PAGE_PARALLAX = 1.0f / 3.0f;
    // Android's activity_open_* and activity_close_*: 96dp, and an 83 ms fade
    // 50 ms after the start (35 ms when the page leaves)
    constexpr float PAGE_SHIFT       = 96.0f;
    constexpr float PAGE_SHIFT_FADE  = 83.0f;
    constexpr float PAGE_SHIFT_ENTER = 50.0f;
    constexpr float PAGE_SHIFT_LEAVE = 35.0f;
    // The StackView of KDE's desktop style: half the width
    constexpr float PAGE_HALF = 0.5f;

    float pageLinear(float ms, float start, float duration)
    {
        return std::clamp((ms - start) / duration, 0.0f, 1.0f);
    }

} // namespace

PageVariant parsePageVariant(std::string_view name)
{
    if (name == "cut")
        return PageVariant::CUT;
    if (name == "fade")
        return PageVariant::FADE;
    if (name == "entrance")
        return PageVariant::ENTRANCE;
    if (name == "slide-over")
        return PageVariant::SLIDE_OVER;
    if (name == "parallax")
        return PageVariant::PARALLAX;
    if (name == "shift")
        return PageVariant::SHIFT;
    if (name == "slide-fade")
        return PageVariant::SLIDE_FADE;
    return PageVariant::NONE;
}

float pageTransitionDuration(PageVariant variant, bool pop, const MotionSpec& in, const MotionSpec& out)
{
    const float moving = pop ? out.duration : in.duration;
    switch (variant)
    {
        case PageVariant::NONE:
        case PageVariant::CUT:
            return 0.0f;
        case PageVariant::ENTRANCE:
            return out.duration + in.duration; // one after the other
        case PageVariant::SHIFT:
            return std::max(moving, (pop ? PAGE_SHIFT_LEAVE : PAGE_SHIFT_ENTER) + PAGE_SHIFT_FADE);
        default:
            return moving;
    }
}

PageTransitionFrame pageTransitionAt(PageVariant variant, bool pop, float ms, float width, const MotionSpec& in, const MotionSpec& out)
{
    PageTransitionFrame f;
    // How far the page on top is from its place: 1 out of the screen, 0 in place
    const float p    = (pop ? out : in).progress(ms);
    const float away = pop ? p : 1.0f - p;
    switch (variant)
    {
        case PageVariant::NONE:
        case PageVariant::CUT:
            break;
        case PageVariant::FADE:
            f.top.alpha = 1.0f - away; // over the page below, that stays
            break;
        case PageVariant::ENTRANCE:
        {
            const float leave  = out.progress(ms);
            const float arrive = in.progress(ms - out.duration);
            const bool second  = ms >= out.duration;
            if (pop)
            {
                f.top   = { 0.0f, PAGE_ENTRANCE_RISE * leave, second ? 0.0f : 1.0f };
                f.below = { 0.0f, 0.0f, arrive };
            }
            else
            {
                f.top   = { 0.0f, PAGE_ENTRANCE_RISE * (1.0f - arrive), second ? 1.0f : 0.0f };
                f.below = { 0.0f, 0.0f, 1.0f - leave };
            }
            break;
        }
        case PageVariant::SLIDE_OVER:
            f.top.x  = std::round(width * away); // on whole pixels, as AdwNavigationView
            f.shade  = 1.0f - away;
            f.shadow = std::min(1.0f, (1.0f - away) * f.top.x / PAGE_SHADOW_WIDTH);
            break;
        case PageVariant::PARALLAX:
            f.top.x   = width * away;
            f.below.x = -width * PAGE_PARALLAX * (1.0f - away);
            break;
        case PageVariant::SHIFT:
            f.top.x     = PAGE_SHIFT * away;
            f.top.alpha = pop ? 1.0f - pageLinear(ms, PAGE_SHIFT_LEAVE, PAGE_SHIFT_FADE) : pageLinear(ms, PAGE_SHIFT_ENTER, PAGE_SHIFT_FADE);
            f.below.x   = -PAGE_SHIFT * (1.0f - away);
            break;
        case PageVariant::SLIDE_FADE:
            f.top   = { width * PAGE_HALF * away, 0.0f, 1.0f - away };
            f.below = { -width * PAGE_HALF * (1.0f - away), 0.0f, away };
            break;
    }
    return f;
}

} // namespace aurore
