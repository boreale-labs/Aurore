// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for the motion engine (core/animation.hpp's curves, core/motion.hpp):
// the Bezier and the spring against known values, the text a profile writes
// them in, the roles and the system's speed. AURORE_MOTION_DUMP=<file> writes
// the curves of every native profile as CSV (docs/profiles.md draws them).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include "check.h"

#include <aurore/core/motion.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/core/system_appearance.hpp>

using namespace aurore;

static bool near(float a, float b, float eps = 0.003f)
{
    return std::fabs(a - b) <= eps;
}

static void test_bezier()
{
    // CSS `ease`, cubic-bezier(0.25, 0.1, 0.25, 1): 0.8024 half way (the spec's own table)
    CubicBezier ease { 0.25f, 0.1f, 0.25f, 1.0f };
    CHECK(ease.at(0.0f) == 0.0f);
    CHECK(ease.at(1.0f) == 1.0f);
    CHECK(near(ease.at(0.5f), 0.8024f));
    // The straight line is the identity
    CubicBezier line { 0, 0, 1, 1 };
    for (float t : { 0.1f, 0.37f, 0.9f })
        CHECK(near(line.at(t), t, 0.0005f));
    // A deceleration is ahead of the clock and never goes back
    CubicBezier decel { 0, 0, 0, 1 };
    float last = 0;
    for (int i = 1; i <= 100; i++)
    {
        float v = decel.at(i / 100.0f);
        CHECK(v >= last - 1e-6f);
        CHECK(v >= i / 100.0f - 1e-4f);
        last = v;
    }
    // y may leave [0, 1] (an overshoot)
    CubicBezier back { 0.34f, 1.56f, 0.64f, 1.0f };
    float peak = 0;
    for (int i = 1; i < 100; i++)
        peak = std::fmax(peak, back.at(i / 100.0f));
    CHECK(peak > 1.0f);
}

static void test_spring()
{
    Spring critical = Spring::make(400.0f, 1.0f);
    CHECK(critical.at(0.0f) == 0.0f);
    CHECK(critical.settle > 0.1f && critical.settle < 1.5f);
    // Without overshoot, ends at 1
    for (float t = 0; t < 2; t += 0.01f)
        CHECK(critical.at(t) <= 1.0f + 1e-5f);
    CHECK(near(critical.at(3.0f), 1.0f, 0.0001f));
    // x(t) = 1 - (1 + w t) e^(-w t), w = 20, at 0.1 s: 1 - 3 e^-2
    CHECK(near(critical.at(0.1f), 1.0f - 3.0f * std::exp(-2.0f), 0.0005f));

    // Underdamped: rings above 1, then settles
    Spring ring = Spring::make(400.0f, 0.3f);
    float peak  = 0;
    for (float t = 0; t < ring.settle; t += 0.001f)
        peak = std::fmax(peak, ring.at(t));
    CHECK(peak > 1.2f);
    CHECK(near(ring.at(ring.settle + 0.5f), 1.0f, 0.003f));

    // Overdamped: slow, no overshoot
    Spring slow = Spring::make(400.0f, 2.0f);
    for (float t = 0; t < slow.settle; t += 0.01f)
        CHECK(slow.at(t) <= 1.0f + 1e-5f);
    CHECK(slow.settle > critical.settle);

    // Stiffer settles sooner
    CHECK(Spring::make(3800, 1).settle < Spring::make(1600, 1).settle);

    // SwiftUI's smooth spring (0.5 s, no bounce): stiffness (2 pi / 0.5)^2, 98.6 % at half a second
    Spring smooth = Spring::makeByDuration(0.5f, 0.0f);
    CHECK(near(smooth.stiffness, 157.91f, 0.1f));
    CHECK(near(smooth.ratio, 1.0f, 1e-6f));
    CHECK(near(smooth.at(0.5f), 0.9862f, 0.001f));
    Spring bouncy = Spring::makeByDuration(0.5f, 0.3f);
    CHECK(near(bouncy.ratio, 0.7f, 1e-6f));

    // Out of range is brought back to a usable spring
    Spring odd = Spring::make(-5.0f, 0.0f);
    CHECK(odd.stiffness >= 1.0f && odd.ratio > 0.0f && std::isfinite(odd.settle));
}

static void test_curve()
{
    MotionCurve spring = MotionCurve::fromSpring(Spring::make(700, 0.9f));
    CHECK(spring.at(0.0f) == 0.0f);
    CHECK(spring.at(1.0f) == 1.0f); // the end is the target
    CHECK(spring.settleMs() > 0);
    CHECK(MotionCurve(EasingFunction::linear).settleMs() == 0);
    CHECK(near(MotionCurve(EasingFunction::linear).at(0.25f), 0.25f, 1e-5f));
    // A Bezier's x is clamped: the curve stays a function of time
    CHECK(MotionCurve::fromBezier(-2, 0, 3, 1).bezier.x1 == 0.0f);
    CHECK(MotionCurve::fromBezier(-2, 0, 3, 1).bezier.x2 == 1.0f);
    // apply: from + (to - from) * progress; an easing keeps Tweeny's numbers
    CHECK(near(MotionCurve(EasingFunction::linear).apply(0.5f, 10.0f, 20.0f), 15.0f, 1e-4f));
    CHECK(near(MotionCurve::fromBezier(0, 0, 1, 1).apply(0.5f, 10.0f, 20.0f), 15.0f, 0.01f));
}

static void test_parse()
{
    auto bezier = parseMotionCurve("bezier(0.33, 0, 0.67, 1)");
    if (CHECK(bezier.has_value()))
    {
        CHECK(bezier->kind == MotionCurve::Kind::BEZIER);
        CHECK(near(bezier->bezier.x1, 0.33f, 1e-6f) && near(bezier->bezier.y2, 1.0f, 1e-6f));
    }
    CHECK(parseMotionCurve("cubic-bezier(0.2,0,0,1)").has_value());
    CHECK(parseMotionCurve("  BEZIER( 0 , 0 , 0 , 1 )  ").has_value());
    CHECK(!parseMotionCurve("bezier(0, 0, 1)")); // three numbers
    CHECK(!parseMotionCurve("bezier(1.5, 0, 0, 1)")); // x out of [0, 1]
    CHECK(!parseMotionCurve("bezier(a, 0, 0, 1)"));
    CHECK(!parseMotionCurve("bezier(0, 0, 0, 1"));
    CHECK(!parseMotionCurve("bezier(nan, 0, 0, 1)"));

    auto spring = parseMotionCurve("spring(1600, 1)");
    if (CHECK(spring.has_value()))
    {
        CHECK(spring->kind == MotionCurve::Kind::SPRING);
        CHECK(spring->spring.stiffness == 1600.0f && spring->spring.ratio == 1.0f);
    }
    CHECK(!parseMotionCurve("spring(0, 1)"));
    CHECK(!parseMotionCurve("spring(100)"));
    auto swift = parseMotionCurve("spring-bounce(0.5, 0.15)");
    if (CHECK(swift.has_value()))
        CHECK(near(swift->spring.ratio, 0.85f, 1e-6f));

    for (const char* name : { "linear", "cubic-out", "cubicOut", "Quadratic_In_Out", "bounce-out", "back-in-out" })
        CHECK(parseMotionCurve(name).has_value());
    CHECK(parseMotionCurve("cubic-out")->easing == EasingFunction::cubicOut);
    CHECK(!parseMotionCurve("wobble"));
    CHECK(!parseMotionCurve(""));

    // A spec: a duration and a curve, or a spring alone (it lasts until it settles)
    auto spec = parseMotionSpec("200 bezier(0, 0, 0, 1)");
    if (CHECK(spec.has_value()))
        CHECK(spec->duration == 200.0f);
    spec = parseMotionSpec("150ms linear");
    if (CHECK(spec.has_value()))
        CHECK(spec->duration == 150.0f && spec->curve.easing == EasingFunction::linear);
    spec = parseMotionSpec("spring(1600, 1)");
    if (CHECK(spec.has_value()))
        CHECK(spec->duration == std::round(spec->curve.settleMs()) && spec->duration > 0);
    spec = parseMotionSpec("120 spring(1600, 1)");
    if (CHECK(spec.has_value()))
        CHECK(spec->duration == 120.0f);
    std::string why;
    CHECK(!parseMotionSpec("bezier(0, 0, 0, 1)", &why)); // no duration
    CHECK(!why.empty());
    CHECK(!parseMotionSpec("200", &why)); // no curve
    CHECK(!parseMotionSpec("-5 linear", &why));
    CHECK(!parseMotionSpec("99999 linear", &why));
    CHECK(!parseMotionSpec("200 wobble", &why));
    CHECK(!parseMotionSpec("", &why));
}

static void test_text_round_trip()
{
    for (const char* text : { "bezier(0.33, 0, 0.67, 1)", "spring(1600, 1)", "cubicout", "linear" })
    {
        auto curve = parseMotionCurve(text);
        if (!CHECK(curve.has_value()))
            continue;
        auto again = parseMotionCurve(motionCurveText(*curve));
        CHECK(again.has_value() && *again == *curve);
    }
}

static void test_roles_and_scale()
{
    Motion::clear();
    Motion::setSystemScale(1.0f);
    CHECK(Motion::spec(MotionRole::SHOW) == nullptr);
    // No profile role: the caller's own duration and curve
    CHECK(Motion::duration(MotionRole::SHOW, 200.0f) == 200.0f);
    CHECK(Motion::curve(MotionRole::SHOW, EasingFunction::quadraticOut).easing == EasingFunction::quadraticOut);

    std::vector<std::string> warnings;
    Motion::load({ { "show", "167 bezier(0, 0, 0, 1)" }, { "hide", "nonsense" }, { "teleport", "100 linear" }, { "page_in", "spring(700, 0.9)" } },
        &warnings);
    CHECK(warnings.size() == 2); // hide and teleport
    CHECK(Motion::spec(MotionRole::HIDE) == nullptr);
    CHECK(Motion::duration(MotionRole::SHOW, 999.0f) == 167.0f);
    CHECK(Motion::curve(MotionRole::SHOW, EasingFunction::linear).kind == MotionCurve::Kind::BEZIER);
    CHECK(Motion::duration(MotionRole::PAGE_IN, 0.0f) > 0.0f); // the spring's own

    // The system's speed
    Motion::setSystemScale(0.5f);
    CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 83.5f);
    CHECK(Motion::scaled(200.0f) == 100.0f);
    CHECK(Motion::baseDuration(MotionRole::SHOW, 0.0f) == 167.0f);
    CHECK(!Motion::systemReduced());
    Motion::setSystemScale(0.0f);
    CHECK(Motion::systemReduced());
    CHECK(Motion::scaled(200.0f) == 0.0f);
    // Not a speed: the usual one
    Motion::setSystemScale(-1.0f);
    CHECK(Motion::systemScale() == 1.0f);
    Motion::setSystemScale(std::nanf(""));
    CHECK(Motion::systemScale() == 1.0f);

    // A reload replaces the roles
    Motion::load({});
    CHECK(Motion::spec(MotionRole::SHOW) == nullptr);
    CHECK(std::string(motionRoleName(MotionRole::PAGE_OUT)) == "page_out");
}

static void test_system_settings()
{
    CHECK(motionScaleFromWindows(true) == 1.0f && motionScaleFromWindows(false) == 0.0f);
    CHECK(motionScaleFromReduceMotion(true) == 0.0f && motionScaleFromReduceMotion(false) == 1.0f);
    CHECK(motionScaleFromAndroid(0.5f) == 0.5f);
    CHECK(motionScaleFromAndroid(0.0f) == 0.0f);
    CHECK(!motionScaleFromAndroid(-1.0f));
    CHECK(!motionScaleFromAndroid(std::nanf("")));
    CHECK(!motionScaleFromAndroid(99.0f));

    const char* kde = "[General]\nAnimationDurationFactor=9\n\n[KDE]\nSingleClick=false\nAnimationDurationFactor=0.25\n[Other]\nAnimationDurationFactor=3\n";
    CHECK(motionScaleFromKdeglobals(kde) == 0.25f);
    CHECK(motionScaleFromKdeglobals("[KDE]\nAnimationDurationFactor=0\n") == 0.0f);
    CHECK(motionScaleFromKdeglobals("[KDE]\r\nAnimationDurationFactor=2\r\n") == 2.0f);
    CHECK(!motionScaleFromKdeglobals("[KDE]\nSingleClick=true\n")); // absent
    CHECK(!motionScaleFromKdeglobals("[General]\nAnimationDurationFactor=0.5\n")); // another group
    CHECK(!motionScaleFromKdeglobals("[KDE]\nAnimationDurationFactor=fast\n"));
    CHECK(!motionScaleFromKdeglobals("[KDE]\nAnimationDurationFactor=-1\n"));
    CHECK(!motionScaleFromKdeglobals("[KDE]\nAnimationDurationFactor=\n"));
    CHECK(!motionScaleFromKdeglobals(""));
}

static std::string slurp(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// What every native profile writes in `[motion]` is a spec this engine reads
static void test_native_profiles()
{
    const char* dump = std::getenv("AURORE_MOTION_DUMP");
    FILE* csv        = dump ? std::fopen(dump, "w") : nullptr;
    if (csv)
        std::fprintf(csv, "profile,role,duration_ms,kind,position,progress\n");
    for (const char* id : { "windows", "macos", "ios", "android", "gnome", "kde" })
    {
        ProfileParse parsed = parseProfile(slurp(std::string(AURORE_SOURCE_RESOURCES) + "profiles/" + id + ".theme"));
        if (!CHECK(parsed.ok))
            continue;
        CHECK(parsed.profile.motion.size() == (size_t)MOTION_ROLE_COUNT);
        std::vector<std::string> warnings;
        Motion::load(parsed.profile.motion, &warnings);
        CHECK(warnings.empty());
        for (int r = 0; r < MOTION_ROLE_COUNT; r++)
        {
            const MotionSpec* spec = Motion::spec((MotionRole)r);
            if (!CHECK(spec != nullptr))
                continue;
            CHECK(spec->duration >= 30 && spec->duration <= 1500);
            // Ends on the target, starts at rest
            CHECK(spec->curve.at(0.0f) == 0.0f && spec->curve.at(1.0f) == 1.0f);
            if (csv && (r == (int)MotionRole::SHOW || r == (int)MotionRole::DROPDOWN || r == (int)MotionRole::COLLAPSE))
                for (int i = 0; i <= 50; i++)
                    std::fprintf(csv, "%s,%s,%g,%d,%g,%g\n", id, motionRoleName((MotionRole)r), spec->duration, (int)spec->curve.kind,
                        i / 50.0f, spec->curve.at(i / 50.0f));
        }
    }
    if (csv)
        std::fclose(csv);
    Motion::clear();
}

int main()
{
    test_bezier();
    test_spring();
    test_curve();
    test_parse();
    test_text_round_trip();
    test_roles_and_scale();
    test_system_settings();
    test_native_profiles();
    return CHECK_DONE("motion");
}
