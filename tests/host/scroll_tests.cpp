// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for how a list moves on each platform (core/scroll_physics.hpp):
// the flings, the edges and the wheel against the platforms' own formulas, the
// text a profile writes them in, and the system's wheel.
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include "check.h"

#include <aurore/core/profile.hpp>
#include <aurore/core/scroll_physics.hpp>
#include <aurore/core/system_appearance.hpp>

using namespace aurore;

static bool near(float a, float b, float eps = 0.01f)
{
    return std::fabs(a - b) <= eps;
}

static ScrollSpec read(const std::map<std::string, std::string>& table)
{
    std::vector<std::string> warnings;
    auto spec = parseScrollSpec(table, &warnings);
    CHECK(spec.has_value() && warnings.empty());
    return spec.value_or(ScrollSpec());
}

static void test_flings()
{
    // iOS: 0.998 a millisecond. 1000 px/s goes 1000 / 2.002 px in all
    ScrollFling ios { ScrollFling::Kind::DECAY, 2.002f, 1.0f };
    CHECK(near(ios.speed(1000, 0.001f), 998.0f, 0.1f));
    CHECK(near(ios.distance(1000, 100.0f), 1000.0f / 2.002f, 6.0f)); // it stops at 10 px/s
    CHECK(near(ios.distance(-1000, 0.3f), -ios.distance(1000, 0.3f)));

    // Android: OverScroller.getSplineFlingDuration() and Distance() worked by
    // hand for 3000 dp/s: l = ln(0.35 * 3000 / (0.015 * 51890.2))
    ScrollFling android { ScrollFling::Kind::SPLINE, 0.015f, 1.0f };
    const float coeff = 9.80665f * 39.37f * 160.0f * 0.84f;
    const float rate  = std::log(0.78f) / std::log(0.9f);
    const float l     = std::log(0.35f * 3000.0f / (0.015f * coeff));
    CHECK(near(android.duration(3000), std::exp(l / (rate - 1.0f)), 1e-4f));
    CHECK(near(android.distance(3000, 10.0f), 0.015f * coeff * std::exp(rate / (rate - 1.0f) * l), 0.05f));
    CHECK(near(android.distance(3000, 0.0f), 0.0f));
    // It slows down all along, from about the finger's own speed
    CHECK(near(android.speed(3000, 0.0f), 3000.0f, 150.0f));
    float last = 1e9f;
    for (float t = 0.0f; t < android.duration(3000); t += 0.05f)
    {
        CHECK(android.speed(3000, t) <= last + 0.5f);
        last = android.speed(3000, t);
    }
    // No faster than 8000 dp/s
    CHECK(near(android.distance(20000, 10.0f), android.distance(8000, 10.0f)));

    // Kirigami: 2.5 times the speed, 10000 px/s^2 against it: v^2 / 2a
    ScrollFling kde { ScrollFling::Kind::DECELERATION, 10000.0f, 2.5f };
    CHECK(near(kde.duration(1000), 0.25f));
    CHECK(near(kde.distance(1000, 1.0f), 312.5f));
    CHECK(near(kde.speed(1000, 0.25f), 0.0f));

    for (const ScrollFling& fling : { ios, android, kde })
    {
        CHECK(fling.duration(0) == 0.0f && fling.distance(0, 1.0f) == 0.0f);
        // The speed is the slope of the distance
        const float slope = (fling.distance(900, 0.1001f) - fling.distance(900, 0.0999f)) / 0.0002f;
        CHECK(near(fling.speed(900, 0.1f), slope, 25.0f));
    }
}

static void test_bounces()
{
    // GTK: critically damped, (x + (v + w x) t) exp(-w t), w = 10
    ScrollBounce gnome { ScrollBounce::Kind::SPRING, 100.0f, 1.0f, 1.0f };
    CHECK(near(gnome.at(50, 0, 0.1f), 50.0f * 2.0f * std::exp(-1.0f)));
    // AppKit: (x + 0.31 v t) exp(-12.5 t)
    ScrollBounce mac { ScrollBounce::Kind::DECAY, 12.5f, 1.0f, 0.31f };
    CHECK(near(mac.at(40, 0, 0.08f), 40.0f * std::exp(-1.0f)));
    CHECK(near(mac.at(0, 1000, 0.08f), 310.0f * 0.08f * std::exp(-1.0f)));
    // EdgeEffect: a damped spring, the impact 13 times as fast; at rest at the start
    ScrollBounce android { ScrollBounce::Kind::SPRING, 607.97f, 0.98f, 13.0f };
    CHECK(near(android.at(100, 0, 0.0f), 100.0f));
    CHECK(near((android.at(0, 100, 0.0001f)) / 0.0001f, 1300.0f, 5.0f));
    CHECK(std::fabs(android.at(100, 0, 0.5f)) < 0.1f);
}

static void test_edges()
{
    ScrollSpec spec = read({ { "overscroll", "rubber(0.55)" } });
    // (1 - 1 / (x c / d + 1)) d
    CHECK(near(spec.resist(100, 480), (1.0f - 1.0f / (100 * 0.55f / 480 + 1.0f)) * 480));
    CHECK(near(spec.resist(-100, 480), -spec.resist(100, 480)));
    CHECK(spec.resist(1e6f, 480) < 480.0f);
    for (float pull : { -300.0f, -10.0f, 0.0f, 55.0f, 900.0f })
        CHECK(near(spec.unresist(spec.resist(pull, 480), 480), pull, 0.1f));
    CHECK(near(spec.resistSlope(0, 480), 0.55f));
    CHECK(spec.resist(100, 0) == 0.0f);

    spec = read({ { "overscroll", "glow(100, 50)" } });
    CHECK(spec.resist(60, 480) == 60.0f && spec.resist(300, 480) == 100.0f);
    spec = read({ { "overscroll", "none" } });
    CHECK(spec.resist(60, 480) == 0.0f);

    // Android's EdgeEffect: 0.016 d + 0.016 (1 - exp(-d e / 0.33))
    CHECK(androidStretch(0) == 0.0f);
    CHECK(near(androidStretch(0.5f), 0.008f + 0.016f * (1.0f - std::exp(-0.5f * 2.71828f / 0.33f)), 1e-5f));
    CHECK(androidStretch(5.0f) == androidStretch(1.0f) && androidStretch(-0.5f) == androidStretch(0.5f));
}

static void test_glides()
{
    // Far from the edge: the fling alone
    ScrollSpec spec  = read({ { "fling", "decay(4)" }, { "overscroll", "glow(100, 50)" }, { "bounce", "spring(100, 1)" } });
    ScrollGlide free = ScrollGlide::fling(spec, 1000, 800, 5000, 480);
    CHECK(near(free.at(0.2f).offset, 1000 + 200 * (1 - std::exp(-0.8f)), 0.05f));
    CHECK(!free.at(0.2f).done && free.at(10).done && free.at(10).over == 0.0f);

    // Into the edge: the content stops there, the pull is never over 50, and it ends at the edge
    ScrollGlide hits = ScrollGlide::fling(spec, 100, -4000, 5000, 480);
    float peak       = 0.0f;
    for (float t = 0; t < 3.0f; t += 0.004f)
    {
        const auto state = hits.at(t);
        CHECK(state.offset >= 0.0f && state.over <= 0.0f);
        CHECK(state.over == 0.0f || state.offset == 0.0f);
        peak = std::fmin(peak, state.over);
    }
    CHECK(near(peak, -50.0f, 0.5f));
    CHECK(hits.at(3).done && hits.at(3).offset == 0.0f && hits.at(3).over == 0.0f);

    // No effect at the edge: it stops
    spec             = read({ { "fling", "decay(4)" } });
    ScrollGlide wall = ScrollGlide::fling(spec, 4900, 4000, 5000, 480);
    CHECK(wall.at(1).done && wall.at(1).offset == 5000.0f && wall.at(1).over == 0.0f);
    // From the edge itself, outwards
    CHECK(ScrollGlide::fling(spec, 0, -900, 5000, 480).at(0.05f).offset == 0.0f);

    // Let go past the end: back to it, never through it
    spec             = read({ { "overscroll", "rubber(0.55)" }, { "bounce", "decay(9.902)" } });
    ScrollGlide back = ScrollGlide::bounce(spec, 80, 0, 5000, 480);
    CHECK(near(back.at(0.07f).over, 40.0f, 0.1f) && back.at(0.07f).offset == 5000.0f); // half in 0.07 s
    CHECK(back.at(2).done);
    // Thrown inwards: it stops at the edge
    ScrollGlide thrown = ScrollGlide::bounce(spec, 20, -3000, 5000, 480);
    CHECK(thrown.at(0.1f).done && thrown.at(0.1f).over == 0.0f);
    CHECK(ScrollGlide().at(0).done);
}

static void test_wheel_and_thumb()
{
    ScrollSpec spec = read({ { "wheel", "lines(16)" } });
    CHECK(spec.wheel.step(480, 3) == 48.0f && spec.wheel.step(480, 5) == 80.0f);
    CHECK(spec.wheel.step(480, 0) == 480.0f); // a page a notch
    CHECK(read({ { "wheel", "px(64)" } }).wheel.step(480, 7) == 64.0f);
    CHECK(near(read({ { "wheel", "page(0.6667)" } }).wheel.step(512, 3), 64.0f, 0.05f)); // 512^(2/3)

    spec             = read({ { "bar_inset", "10" }, { "bar_min_length", "30" }, { "overscroll", "rubber(0.55)" } });
    ScrollThumb rest = scrollThumb(spec, 420, 840, 0, 0);
    CHECK(near(rest.position, 10) && near(rest.length, 200)); // half of the 400 px of track
    ScrollThumb end = scrollThumb(spec, 420, 840, 420, 0);
    CHECK(near(end.position + end.length, 410));
    CHECK(near(scrollThumb(spec, 420, 1e6f, 0, 0).length, 30));
    // Pulled past the end, it shrinks against it, down to 8
    ScrollThumb pulled = scrollThumb(spec, 420, 840, 420, 50);
    CHECK(near(pulled.length, 150) && near(pulled.position + pulled.length, 410));
    CHECK(near(scrollThumb(spec, 420, 840, 0, -400).length, 8));
    CHECK(scrollThumb(spec, 420, 400, 0, 0).length == 0.0f); // it fits
}

static void test_parse()
{
    CHECK(!parseScrollSpec({}).has_value()); // no section: the usual scrolling
    ScrollSpec spec = read({ { "bar_width", "3" }, { "bar_margin", "4" }, { "bar_opacity", "0.35, 0.5" }, { "bar_hide", "never" },
        { "bar_color", "ink" }, { "bar_color_hover", "accent" }, { "bar_show", "pointer" }, { "wheel_motion", "200 cubic-out" }, { "bar_fade", "none" } });
    // What the pointer changes is, unsaid, what is at rest
    CHECK(spec.bar.widthHover == 3.0f && spec.bar.marginHover == 4.0f && spec.bar.opacityHover[1] == 0.5f);
    CHECK(spec.bar.opacity[0] == 0.35f && !spec.bar.autoHide && spec.bar.ink && spec.bar.hoverAccent && spec.bar.pointerShows);
    CHECK(spec.wheelMotion.duration == 200.0f && spec.bar.fade.duration == 0.0f);
    CHECK(spec.edge == ScrollEdge::NONE);

    // What cannot be read is skipped, each with a warning; the rest stands
    const std::map<std::string, std::string> bad {
        { "fling", "decay()" }, { "overscroll", "jelly" }, { "bounce", "spring(100)" }, { "wheel", "lines(-3)" }, { "wheel_motion", "fast" },
        { "bar_width", "wide" }, { "bar_opacity", "1.5" }, { "bar_hide", "maybe" }, { "bar_delay", "1, 2" }, { "bar_track_opacity", "2" },
        { "warp", "9" }, { "bar_margin", "6" }
    };
    std::vector<std::string> warnings;
    auto kept = parseScrollSpec(bad, &warnings);
    CHECK(kept.has_value() && warnings.size() == bad.size() - 1);
    if (kept)
    {
        const ScrollSpec usual;
        CHECK(kept->bar.margin == 6.0f);
        CHECK(kept->bar.width == usual.bar.width && kept->bar.trackOpacity == usual.bar.trackOpacity && kept->fling.rate == usual.fling.rate);
    }
    for (const char* text : { "decay(2", "decay(2,)", "decay(nan)", "decay(0)", "decay(1, 2, 3)", "spline", "" })
    {
        warnings.clear();
        parseScrollSpec({ { "fling", text } }, &warnings);
        CHECK(warnings.size() == 1);
    }
}

static void test_system_wheel()
{
    CHECK(wheelLinesFromWindows(3) == 3.0f);
    CHECK(wheelLinesFromWindows(0xFFFFFFFFu) == 0.0f); // WHEEL_PAGESCROLL
    CHECK(!wheelLinesFromWindows(0) && !wheelLinesFromWindows(5000));
    CHECK(wheelLinesFromKdeglobals("[General]\nWheelScrollLines=9\n[KDE]\nAnimationDurationFactor=1\nWheelScrollLines=5\n") == 5.0f);
    CHECK(!wheelLinesFromKdeglobals("[KDE]\nWheelScrollLines=0\n") && !wheelLinesFromKdeglobals("[KDE]\n"));

    ScrollSettings::setWheelLines(5.0f);
    CHECK(ScrollSettings::wheelLines() == 5.0f);
    ScrollSettings::setWheelLines(std::nullopt);
    CHECK(ScrollSettings::wheelLines() == 3.0f);
    ScrollSettings::load({ { "wheel", "px(64)" } });
    CHECK(ScrollSettings::spec() != nullptr);
    ScrollSettings::load({});
    CHECK(ScrollSettings::spec() == nullptr);
}

// The native profiles scroll their own way; the others as they always did
static void test_profiles()
{
    for (const char* id : { "windows", "macos", "ios", "android", "gnome", "kde", "switch", "web", "ps4", "vita", "3ds" })
    {
        std::ifstream in(std::string(AURORE_SOURCE_RESOURCES) + "profiles/" + id + ".theme");
        std::stringstream text;
        text << in.rdbuf();
        ProfileParse parsed = parseProfile(text.str());
        if (!CHECK(parsed.ok))
            continue;
        std::vector<std::string> warnings;
        const bool native = std::string("windows macos ios android gnome kde").find(id) != std::string::npos;
        CHECK(parseScrollSpec(parsed.profile.scroll, &warnings).has_value() == native);
        CHECK(warnings.empty());
    }
}

int main()
{
    test_flings();
    test_bounces();
    test_edges();
    test_glides();
    test_wheel_and_thumb();
    test_parse();
    test_system_wheel();
    test_profiles();
    return CHECK_DONE("scroll");
}
