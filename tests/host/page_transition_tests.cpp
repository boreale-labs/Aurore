// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for the page transitions (core/page_transition.hpp): where each
// platform's own code puts its two pages, at the moments that code names.
#include <cmath>
#include "check.h"

#include <aurore/core/page_transition.hpp>

using namespace aurore;

static bool near(float a, float b, float eps = 0.01f)
{
    return std::fabs(a - b) <= eps;
}

static constexpr float WIDTH = 1000.0f;

static MotionSpec spec(const char* text)
{
    auto parsed = parseMotionSpec(text);
    CHECK(parsed.has_value());
    return parsed.value_or(MotionSpec {});
}

static void test_names()
{
    CHECK(parsePageVariant("cut") == PageVariant::CUT);
    CHECK(parsePageVariant("fade") == PageVariant::FADE);
    CHECK(parsePageVariant("entrance") == PageVariant::ENTRANCE);
    CHECK(parsePageVariant("slide-over") == PageVariant::SLIDE_OVER);
    CHECK(parsePageVariant("parallax") == PageVariant::PARALLAX);
    CHECK(parsePageVariant("shift") == PageVariant::SHIFT);
    CHECK(parsePageVariant("slide-fade") == PageVariant::SLIDE_FADE);
    // Absent, or of a later version: the core's fade
    CHECK(parsePageVariant("") == PageVariant::NONE);
    CHECK(parsePageVariant("cube") == PageVariant::NONE);
}

// Whatever the platform, a push ends with its page in place, and a pop starts from there
static void test_ends()
{
    const MotionSpec in = spec("300 cubic-out"), out = spec("150 cubic-in");
    for (PageVariant v : { PageVariant::FADE, PageVariant::ENTRANCE, PageVariant::SLIDE_OVER, PageVariant::PARALLAX, PageVariant::SHIFT, PageVariant::SLIDE_FADE })
    {
        const float push = pageTransitionDuration(v, false, in, out), pop = pageTransitionDuration(v, true, in, out);
        CHECK(push > 0 && pop > 0);
        const PageTransitionFrame shown = pageTransitionAt(v, false, push, WIDTH, in, out);
        const PageTransitionFrame first = pageTransitionAt(v, true, 0, WIDTH, in, out);
        for (const PageTransitionFrame& f : { shown, first })
            CHECK(f.top.x == 0 && f.top.y == 0 && f.top.alpha == 1);
        const PageTransitionFrame before = pageTransitionAt(v, false, 0, WIDTH, in, out);
        const PageTransitionFrame back   = pageTransitionAt(v, true, pop, WIDTH, in, out);
        for (const PageTransitionFrame& f : { before, back })
        {
            CHECK(f.below.x == 0 && f.below.y == 0 && f.below.alpha == 1);
            CHECK(f.shade == 0 && f.shadow == 0);
            // The page on top is out of sight: transparent, or past the edge
            CHECK(f.top.alpha == 0 || f.top.x >= WIDTH);
        }
    }
    CHECK(pageTransitionDuration(PageVariant::NONE, false, in, out) == 0);
    CHECK(pageTransitionDuration(PageVariant::CUT, false, in, out) == 0);
}

// WinUI, EntranceNavigationTransitionInfo::CreateStoryboards
static void test_entrance()
{
    const MotionSpec in = spec("300 bezier(0.1, 0.9, 0.2, 1)"), out = spec("150 bezier(0.7, 0, 1, 0.5)");
    CHECK(pageTransitionDuration(PageVariant::ENTRANCE, false, in, out) == 450);
    // The first 150 ms: the page leaves, the next one is not there yet
    PageTransitionFrame f = pageTransitionAt(PageVariant::ENTRANCE, false, 149, WIDTH, in, out);
    // (the curve ends upright: 11% are left one millisecond before the end)
    CHECK(f.top.alpha == 0 && f.below.alpha > 0.05f && f.below.alpha < 0.15f);
    // Then it is there at once, 140 lower, and rises
    f = pageTransitionAt(PageVariant::ENTRANCE, false, 150, WIDTH, in, out);
    CHECK(f.top.alpha == 1 && f.top.y == 140 && f.below.alpha == 0);
    f = pageTransitionAt(PageVariant::ENTRANCE, false, 300, WIDTH, in, out);
    CHECK(f.top.y > 0 && f.top.y < 10);
    // Back: it drops and goes, the one before fades in where it is
    f = pageTransitionAt(PageVariant::ENTRANCE, true, 75, WIDTH, in, out);
    CHECK(f.top.y > 0 && f.top.y < 70 && f.top.alpha == 1 && f.below.alpha == 0);
    f = pageTransitionAt(PageVariant::ENTRANCE, true, 200, WIDTH, in, out);
    CHECK(f.top.alpha == 0 && f.below.alpha > 0.5f && f.below.y == 0);
}

// libadwaita, AdwNavigationView: critically damped, stiffness 1000, over a page that stays
static void test_slide_over()
{
    const MotionSpec s = spec("spring(1000, 1)");
    for (float ms : { 20.0f, 60.0f, 120.0f })
    {
        const float w = std::sqrt(1000.0f) * ms / 1000.0f, gone = (1 + w) * std::exp(-w);
        PageTransitionFrame f = pageTransitionAt(PageVariant::SLIDE_OVER, false, ms, WIDTH, s, s);
        CHECK(near(f.top.x, WIDTH * gone, 1.0f));
        CHECK(f.top.x == std::round(f.top.x));
        CHECK(f.below.x == 0 && f.below.alpha == 1);
        CHECK(near(f.shade, 1 - gone));
        // The way back is the same, the other way round
        PageTransitionFrame b = pageTransitionAt(PageVariant::SLIDE_OVER, true, ms, WIDTH, s, s);
        CHECK(near(b.top.x, WIDTH * (1 - gone), 1.0f));
        CHECK(near(b.shade, gone));
    }
}

static void test_parallax()
{
    const MotionSpec s    = spec("100 linear");
    PageTransitionFrame f = pageTransitionAt(PageVariant::PARALLAX, false, 50, 900, s, s);
    CHECK(near(f.top.x, 450) && near(f.below.x, -150));
    f = pageTransitionAt(PageVariant::PARALLAX, true, 25, 900, s, s);
    CHECK(near(f.top.x, 225) && near(f.below.x, -225));
}

// AOSP, activity_{open,close}_{enter,exit}.xml
static void test_shift()
{
    const MotionSpec s = spec("450 emphasized");
    CHECK(pageTransitionDuration(PageVariant::SHIFT, false, s, s) == 450);
    PageTransitionFrame f = pageTransitionAt(PageVariant::SHIFT, false, 0, WIDTH, s, s);
    CHECK(f.top.x == 96 && f.below.x == 0);
    CHECK(pageTransitionAt(PageVariant::SHIFT, false, 50, WIDTH, s, s).top.alpha == 0);
    CHECK(near(pageTransitionAt(PageVariant::SHIFT, false, 91.5f, WIDTH, s, s).top.alpha, 0.5f));
    CHECK(pageTransitionAt(PageVariant::SHIFT, false, 133, WIDTH, s, s).top.alpha == 1);
    CHECK(pageTransitionAt(PageVariant::SHIFT, true, 35, WIDTH, s, s).top.alpha == 1);
    CHECK(pageTransitionAt(PageVariant::SHIFT, true, 118, WIDTH, s, s).top.alpha == 0);
    // Both pages always move together, 96 apart
    for (float ms : { 40.0f, 75.0f, 200.0f })
    {
        f = pageTransitionAt(PageVariant::SHIFT, false, ms, WIDTH, s, s);
        CHECK(near(f.top.x - f.below.x, 96));
    }
    // The point where the interpolator's two curves meet: 0.166666, 0.4
    CHECK(near(s.progress(75), 0.4f));
    CHECK(near(pageTransitionAt(PageVariant::SHIFT, false, 75, WIDTH, s, s).below.x, -96 * 0.4f, 0.1f));
}

// KDE's desktop style, StackView.qml
static void test_slide_fade()
{
    const MotionSpec s    = spec("200 linear");
    PageTransitionFrame f = pageTransitionAt(PageVariant::SLIDE_FADE, false, 50, WIDTH, s, s);
    CHECK(near(f.top.x, 375) && near(f.top.alpha, 0.25f) && near(f.below.x, -125) && near(f.below.alpha, 0.75f));
    f = pageTransitionAt(PageVariant::SLIDE_FADE, true, 50, WIDTH, s, s);
    CHECK(near(f.top.x, 125) && near(f.top.alpha, 0.75f) && near(f.below.x, -375) && near(f.below.alpha, 0.25f));
}

// A spring that closes stops the first time it is there (libadwaita's `clamp`)
static void test_arrival()
{
    const MotionSpec sheet = spec("spring(500, 0.62)");
    const float arrival    = sheet.arrival();
    CHECK(arrival > 100 && arrival < 160 && arrival < sheet.duration);
    CHECK(sheet.progress(arrival - 2) < 1 && sheet.progress(arrival) >= 1);
    CHECK(sheet.progress(arrival + 40) > 1.02f); // it overshoots on the way in
    const MotionSpec plain = spec("200 bezier(0, 0, 0, 1)");
    CHECK(plain.arrival() == 200);
    CHECK(plain.progress(-5) == 0 && plain.progress(500) == 1);
    CHECK((MotionSpec { 0, EasingFunction::linear }).progress(0) == 1); // no time: done
}

int main()
{
    test_names();
    test_ends();
    test_entrance();
    test_slide_over();
    test_parallax();
    test_shift();
    test_slide_fade();
    test_arrival();
    return CHECK_DONE("page transition");
}
