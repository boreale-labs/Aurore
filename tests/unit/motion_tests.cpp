// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The motion engine in the running library: an Animatable follows a Bezier or a
// spring, a profile's `[motion]` gives the roles their duration and curve (the
// Switch and neutral profiles keep the movements they always had), and the
// system's animation setting scales the durations, or turns them off.

#include <aurore.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <cmath>

using aurore::Animatable;
using aurore::Application;
using aurore::Motion;
using aurore::MotionCurve;
using aurore::MotionRole;
using aurore::test::Harness;

namespace
{

// An Animatable stepped by hand, without the frame clock
class Probe : public Animatable
{
  public:
    bool step(int64_t ms) { return this->onUpdate(ms); }
};

const char* FLUENT = "[profile]\nid = m_fluent\n[motion]\nshow = 200 bezier(0, 0, 0, 1)\nhide = 150 bezier(1, 0, 1, 1)\n"
                     "press = spring(3800, 1)\nscroll = 250 cubic-out\n";
const char* PLAIN  = "[profile]\nid = m_plain\n";

void useProfile(Harness& h, const char* id, std::optional<float> scale = std::nullopt)
{
    aurore::SystemAppearance appearance;
    appearance.motionScale = scale;
    h.platform()->setSystemAppearance(appearance);
    Application::setUserProfile(id);
    Application::refreshProfile();
}

} // namespace

AURORE_TEST(a_bezier_step_runs_to_its_target)
{
    Probe a;
    a.reset(0.0f);
    a.addStep(100.0f, 200, MotionCurve::fromBezier(0, 0, 0, 1));
    a.start();
    a.step(100);
    // A deceleration is ahead of the clock
    AURORE_CHECK(a.getValue() > 50.0f && a.getValue() < 100.0f);
    a.step(100);
    AURORE_CHECK(a.getValue() == 100.0f);
    AURORE_CHECK(!a.step(10)); // finished
    a.stop();
}

AURORE_TEST(a_spring_step_overshoots_then_ends_on_the_target)
{
    Probe a;
    a.reset(0.0f);
    a.addStep(1.0f, 400, MotionCurve::fromSpring(aurore::Spring::make(300.0f, 0.4f)));
    a.start();
    float peak = 0;
    for (int i = 0; i < 400; i++)
    {
        a.step(1);
        peak = std::fmax(peak, a.getValue());
    }
    AURORE_CHECK(peak > 1.05f);
    AURORE_CHECK(a.getValue() == 1.0f);
    a.stop();
}

AURORE_TEST(steps_without_time_reach_their_target_at_once)
{
    // The reduced motion: a duration of 0 is the end value, not the start
    Probe a;
    a.reset(0.0f);
    a.addStep(1.0f, 0, MotionCurve::fromBezier(0, 0, 0, 1));
    a.start();
    AURORE_CHECK(!a.step(16));
    AURORE_CHECK(a.getValue() == 1.0f);
    a.stop();
}

AURORE_TEST(an_easing_step_keeps_its_numbers)
{
    Probe a;
    a.reset(0.0f);
    a.addStep(1.0f, 100, aurore::EasingFunction::quadraticOut);
    a.start();
    a.step(50);
    AURORE_CHECK(std::fabs(a.getValue() - 0.75f) < 1e-5f); // 1 - (1 - 0.5)^2
    a.stop();
}

AURORE_TEST(a_profile_gives_the_roles_their_motion)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(FLUENT));
    useProfile(h, "m_fluent");
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 999.0f) == 200.0f);
    AURORE_CHECK(Motion::duration(MotionRole::HIDE, 999.0f) == 150.0f);
    AURORE_CHECK(Motion::curve(MotionRole::SHOW, aurore::EasingFunction::linear).kind == MotionCurve::Kind::BEZIER);
    // A spring lasts until it settles
    AURORE_CHECK(Motion::duration(MotionRole::PRESS, 999.0f) < 400.0f && Motion::duration(MotionRole::PRESS, 999.0f) > 50.0f);
    AURORE_CHECK(Motion::curve(MotionRole::SCROLL, aurore::EasingFunction::linear).easing == aurore::EasingFunction::cubicOut);
    // A role it does not name keeps the style's duration
    AURORE_CHECK(Motion::duration(MotionRole::COLLAPSE, 123.0f) == 123.0f);
}

AURORE_TEST(profiles_without_motion_keep_their_movements)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(PLAIN));
    for (const char* id : { "m_plain", "aurore" })
    {
        useProfile(h, id);
        for (int r = 0; r < aurore::MOTION_ROLE_COUNT; r++)
            AURORE_CHECK(Motion::spec((MotionRole)r) == nullptr);
    }
}

AURORE_TEST(the_switch_profile_moves_as_measured_and_leaves_the_rest)
{
    Harness h;
    useProfile(h, "switch");
    AURORE_CHECK(Motion::duration(MotionRole::SCROLL, 0.0f) == 133.0f);
    AURORE_CHECK(Motion::curve(MotionRole::SCROLL, aurore::EasingFunction::linear).easing == aurore::EasingFunction::cubicOut);
    AURORE_CHECK(Motion::duration(MotionRole::HIGHLIGHT, 0.0f) == 51.0f);
    for (MotionRole role : { MotionRole::SHOW, MotionRole::HIDE, MotionRole::PRESS, MotionRole::COLLAPSE, MotionRole::TOAST, MotionRole::SHEET })
        AURORE_CHECK(Motion::spec(role) == nullptr);
}

AURORE_TEST(a_profile_change_replaces_the_roles)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(FLUENT));
    AURORE_CHECK(Application::registerProfile(PLAIN));
    useProfile(h, "m_fluent");
    AURORE_CHECK(Motion::spec(MotionRole::SHOW) != nullptr);
    useProfile(h, "m_plain");
    AURORE_CHECK(Motion::spec(MotionRole::SHOW) == nullptr);
}

AURORE_TEST(the_native_profiles_carry_their_guides_motion)
{
    Harness h;
    for (const char* id : { "windows", "macos", "ios", "android", "gnome", "kde" })
    {
        useProfile(h, id);
        for (int r = 0; r < aurore::MOTION_ROLE_COUNT; r++)
            AURORE_CHECK(Motion::spec((MotionRole)r) != nullptr);
    }
    useProfile(h, "windows");
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 200.0f);
    useProfile(h, "kde");
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 200.0f);
}

AURORE_TEST(the_systems_animation_speed_scales_the_durations)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(FLUENT));
    useProfile(h, "m_fluent", 0.5f);
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 100.0f);
    AURORE_CHECK(!Application::getReduceMotion());
    // The platform gives nothing: back to the usual speed
    useProfile(h, "m_fluent");
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 200.0f);
}

AURORE_TEST(the_system_turning_animations_off_is_a_reduced_motion)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(FLUENT));
    AURORE_CHECK(!Application::getReduceMotion());
    useProfile(h, "m_fluent", 0.0f);
    AURORE_CHECK(Application::getReduceMotion());
    AURORE_CHECK(Motion::duration(MotionRole::SHOW, 0.0f) == 0.0f);
    useProfile(h, "m_fluent", 1.0f);
    AURORE_CHECK(!Application::getReduceMotion());
}

AURORE_TEST(a_view_hidden_and_shown_with_no_motion_is_done_at_once)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(FLUENT));
    useProfile(h, "m_fluent", 0.0f);
    auto* view = new aurore::Box();
    bool hid = false, shown = false;
    view->hide([&hid]
        { hid = true; });
    for (int i = 0; i < 3; i++)
        h.step();
    AURORE_CHECK(hid);
    view->show([&shown]
        { shown = true; });
    for (int i = 0; i < 3; i++)
        h.step();
    AURORE_CHECK(shown);
    view->freeView();
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
