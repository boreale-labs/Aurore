// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The debugging aids' environment variables are read only in a build with
// AURORE_DEV_TOOLS (not a release one, by default); their functions work in
// every build

#include <aurore/cadran/ui/prefs.hpp>
#include <aurore/core/animation.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/hot_reload.hpp>
#include <aurore/core/inspector.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/profiler.hpp>
#include <aurore/core/timer.hpp>
#include <aurore/test/harness.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

using aurore::test::Harness;

#ifdef AURORE_DEV_TOOLS
static const bool BUILT_IN = true;
#else
static const bool BUILT_IN = false;
#endif

AURORE_TEST(environment_turns_the_debugging_aids_on_only_when_built_in)
{
    setenv("AURORE_INSPECTOR", "1", 1);
    setenv("AURORE_HOT_RELOAD", "1", 1);
    setenv("AURORE_REDRAW_DEBUG", "1", 1);
    setenv("AURORE_PROFILE", "1", 1);
    setenv("AURORE_STILL_FOCUS", "1", 1);
    setenv("AURORE_SAFE_AREA", "10,20", 1);

    Harness harness;
    harness.step(2);
    AURORE_CHECK_EQ(aurore::Inspector::isEnabled(), BUILT_IN);
    AURORE_CHECK_EQ(aurore::HotReload::isEnabled(), BUILT_IN);
    AURORE_CHECK_EQ(aurore::Application::isRedrawDebug(), BUILT_IN);
    AURORE_CHECK_EQ(aurore::Profiler::isEnabled(), BUILT_IN);
    AURORE_CHECK_EQ(ui::env_flag("STILL_FOCUS"), BUILT_IN);
    AURORE_CHECK_EQ(aurore::Application::getSafeArea() == (aurore::Insets { 10, 20, 10, 20 }), BUILT_IN);
}

AURORE_TEST(the_debugging_aids_functions_work_in_every_build)
{
    Harness harness;
    aurore::Application::setInspectorEnabled(true);
    AURORE_CHECK(aurore::Inspector::isEnabled());
    aurore::Application::setInspectorEnabled(false);
    aurore::Profiler::setEnabled(true);
    AURORE_CHECK(aurore::Profiler::isEnabled());
    aurore::Profiler::setEnabled(false);
    aurore::Application::setRedrawDebug(true);
    AURORE_CHECK(aurore::Application::isRedrawDebug());
    aurore::Application::setRedrawDebug(false);
    const aurore::Insets notch = { 0, 48, 0, 48 };
    aurore::Application::setSafeAreaOverride(&notch);
    AURORE_CHECK(aurore::Application::getSafeArea() == notch);
    aurore::Application::setSafeAreaOverride(nullptr);
    AURORE_CHECK(aurore::Application::getSafeArea().empty());
}

// A screen settles once its animations are over; AURORE_SETTLE_FILE, built
// in, says so on every loop for a test driving the app from outside
AURORE_TEST(settle_file_says_when_the_screen_has_settled)
{
    const std::string path = "settle_file_test.txt";
    std::remove(path.c_str());
    setenv("AURORE_SETTLE_FILE", path.c_str(), 1);
    Harness harness;
    unsetenv("AURORE_SETTLE_FILE");
    AURORE_CHECK(harness.settle());
    AURORE_CHECK(aurore::Application::isSettled());

    // A repeating timer (a clock's refresh) runs as long as its screen: the
    // screen settles all the same
    aurore::RepeatingTimer clock;
    clock.setPeriod(1000);
    clock.start();
    harness.step(2);
    AURORE_CHECK(aurore::Application::isSettled());
    clock.stop();

    // The app's own work, on threads Aurore does not know
    bool working = true;
    aurore::Application::setBusyCheck([&working]()
        { return working; });
    AURORE_CHECK(!aurore::Application::isSettled());
    working = false;
    AURORE_CHECK(aurore::Application::isSettled());
    aurore::Application::setBusyCheck({});

    aurore::Animatable moving = 0.0f;
    moving.addStep(1.0f, 300);
    moving.start();
    AURORE_CHECK(!aurore::Application::isSettled());

    harness.step();
    std::ifstream during(path);
    unsigned long long loop = 0;
    int settled             = -1;
    AURORE_CHECK_EQ((bool)(during >> loop >> settled), BUILT_IN);
    if (BUILT_IN)
    {
        AURORE_CHECK(loop > 0);
        AURORE_CHECK_EQ(settled, 0);
    }

    AURORE_CHECK(harness.settle());
    AURORE_CHECK(aurore::Application::isSettled());
    std::ifstream after(path);
    unsigned long long later = 0;
    AURORE_CHECK_EQ((bool)(after >> later >> settled), BUILT_IN);
    if (BUILT_IN)
    {
        AURORE_CHECK(later > loop);
        AURORE_CHECK_EQ(settled, 1);
    }
    std::remove(path.c_str());
}

namespace
{
struct LoggedLine
{
    aurore::LogLevel level;
    std::string text;
};

bool logged(const std::vector<LoggedLine>& lines, aurore::LogLevel level, const std::string& part)
{
    for (const LoggedLine& line : lines)
        if (line.level == level && line.text.find(part) != std::string::npos)
            return true;
    return false;
}
} // namespace

AURORE_TEST(profiler_counters_are_read_once_per_measured_frame)
{
    Harness harness;
    std::vector<LoggedLine> lines;
    auto journal = aurore::Logger::addSink("counters_test", { aurore::LogLevel::LOG_VERBOSE, { "profile" } }, [&](aurore::Logger::TimePoint, aurore::LogLevel level, const std::string&, const std::string& text)
        { lines.push_back({ level, text }); });

    int reads = 0, broken = 0;
    double value = 10;
    {
        aurore::HookToken pool = aurore::Profiler::addCounter("pool", [&]() -> double
            { reads++; return value; }, "MB");
        aurore::HookToken bad  = aurore::Profiler::addCounter("bad", [&]() -> double
             { broken++; throw std::runtime_error("no"); });
        AURORE_CHECK_EQ(aurore::Profiler::getCounters().size(), 2u);
        AURORE_CHECK_EQ(aurore::Profiler::getCounters()[0].samples, 0u);
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "counter \"pool\" added, in MB (1 counter(s) now)"));

        // Nothing measures: nothing is read
        aurore::Profiler::setEnabled(false);
        harness.step(3);
        AURORE_CHECK_EQ(reads, 0);

        aurore::Profiler::setEnabled(true);
        harness.step(3);
        AURORE_CHECK(reads >= 3);
        const int first = reads;
        value           = 30;
        harness.step(1);
        AURORE_CHECK(reads > first);

        const auto counters = aurore::Profiler::getCounters();
        AURORE_CHECK_EQ(counters.size(), 2u);
        AURORE_CHECK_EQ(counters[0].name, "pool");
        AURORE_CHECK_EQ(counters[0].unit, "MB");
        AURORE_CHECK_EQ(counters[0].value, 30.0);
        AURORE_CHECK_EQ(counters[0].max, 30.0);
        AURORE_CHECK(counters[0].average > 10.0 && counters[0].average < 30.0);
        AURORE_CHECK_EQ(counters[0].samples, static_cast<uint32_t>(reads));
        // A counter that throws is skipped, the other still read
        AURORE_CHECK(broken > 0);
        AURORE_CHECK_EQ(counters[1].samples, 0u);
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_WARNING, "counter \"bad\" threw"));
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "counter \"bad\" threw again"));
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_VERBOSE, "counter \"pool\" read 10.00 MB for the first time"));
    }

    // Both tokens are gone
    AURORE_CHECK(aurore::Profiler::getCounters().empty());
    AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "counter \"pool\" removed (0 left)"));
    const int before = reads;
    harness.step(2);
    AURORE_CHECK_EQ(reads, before);
    aurore::Profiler::setEnabled(false);
}

AURORE_TEST(profiler_counter_average_covers_the_last_window)
{
    Harness harness;
    aurore::Profiler::setEnabled(true);
    int n        = 0;
    auto counter = aurore::Profiler::addCounter("n", [&]() -> double
        { return ++n; });
    harness.step(static_cast<int>(aurore::Profiler::COUNTER_WINDOW) + 30);
    const auto sample = aurore::Profiler::getCounters().at(0);
    AURORE_CHECK_EQ(sample.samples, aurore::Profiler::COUNTER_WINDOW);
    AURORE_CHECK_EQ(sample.value, static_cast<double>(n));
    AURORE_CHECK_EQ(sample.max, static_cast<double>(n));
    // The window holds the last 120 values: their mean is n - 59.5
    AURORE_CHECK(std::abs(sample.average - (n - 59.5)) < 1e-6);
    aurore::Profiler::setEnabled(false);
}

AURORE_TEST(inspector_panels_are_drawn_only_while_it_is_open)
{
    Harness harness;
    aurore::Application::setInspectorEnabled(true);
    std::vector<LoggedLine> lines;
    auto journal = aurore::Logger::addSink("panels_test", { aurore::LogLevel::LOG_VERBOSE, { "inspector" } }, [&](aurore::Logger::TimePoint, aurore::LogLevel level, const std::string&, const std::string& text)
        { lines.push_back({ level, text }); });

    int drawn = 0, thrown = 0, others = 0;
    aurore::Inspector::PanelContext seen;
    {
        aurore::HookToken panel = aurore::Inspector::addPanel("Pool", { 3 }, [&](const aurore::Inspector::PanelContext& c)
            { drawn++; seen = c; });
        aurore::HookToken bad   = aurore::Inspector::addPanel("Broken", { 1 }, [&](const aurore::Inspector::PanelContext&)
              { thrown++; throw std::runtime_error("no"); });
        aurore::HookToken after = aurore::Inspector::addPanel("After", { 1 }, [&](const aurore::Inspector::PanelContext&)
            { others++; });
        const auto names        = aurore::Inspector::getPanelNames();
        AURORE_CHECK_EQ(names.size(), 3u);
        AURORE_CHECK_EQ(names[0], "Pool");
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "panel \"Pool\" added, 3 line(s) (1 panel(s) now)"));

        harness.step(2);
        AURORE_CHECK_EQ(drawn, 0); // closed: not even asked

        aurore::Inspector::setMode(aurore::Inspector::Mode::LIVE);
        harness.step(2);
        AURORE_CHECK(drawn >= 1);
        AURORE_CHECK(seen.vg != nullptr);
        AURORE_CHECK(seen.width > 100);
        AURORE_CHECK_EQ(seen.height, 45.0f);
        AURORE_CHECK(!seen.browsing);
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "live"));
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_VERBOSE, "panel \"Pool\" drawn for the first time"));
        // A panel that throws does not stop the ones after it
        AURORE_CHECK(thrown >= 1);
        AURORE_CHECK(others >= 1);
        AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_WARNING, "panel \"Broken\" threw"));

        aurore::Inspector::setMode(aurore::Inspector::Mode::BROWSE);
        harness.step(1);
        AURORE_CHECK(seen.browsing);

        aurore::Inspector::setMode(aurore::Inspector::Mode::CLOSED);
        const int stopped = drawn;
        harness.step(2);
        AURORE_CHECK_EQ(drawn, stopped);
    }
    AURORE_CHECK(aurore::Inspector::getPanelNames().empty());
    AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_DEBUG, "panel \"Pool\" removed (0 left)"));
    aurore::Application::setInspectorEnabled(false);
}

AURORE_TEST(inspector_leaves_out_the_panels_that_do_not_fit_and_shows_the_counters)
{
    Harness harness;
    aurore::Application::setInspectorEnabled(true);
    std::vector<LoggedLine> lines;
    auto journal = aurore::Logger::addSink("room_test", { aurore::LogLevel::LOG_VERBOSE, { "inspector" } }, [&](aurore::Logger::TimePoint, aurore::LogLevel level, const std::string&, const std::string& text)
        { lines.push_back({ level, text }); });

    int small = 0, big = 0, last = 0;
    aurore::HookToken a       = aurore::Inspector::addPanel("Small", { 1 }, [&](const aurore::Inspector::PanelContext&)
              { small++; });
    aurore::HookToken b       = aurore::Inspector::addPanel("Big", { 20 }, [&](const aurore::Inspector::PanelContext&)
              { big++; });
    aurore::HookToken c       = aurore::Inspector::addPanel("Last", { 1 }, [&](const aurore::Inspector::PanelContext&)
              { last++; });
    aurore::HookToken counter = aurore::Profiler::addCounter("pool", []
        { return 1.5; }, "MB");

    aurore::Inspector::setMode(aurore::Inspector::Mode::LIVE);
    harness.step(3);
    AURORE_CHECK(small >= 1);
    // Whatever the window's height, 20 lines (and the ones after it) cannot share the half of what is under the tree
    AURORE_CHECK_EQ(big, 0);
    AURORE_CHECK_EQ(last, 0);
    AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_WARNING, "no room for the panel \"Big\""));
    AURORE_CHECK(logged(lines, aurore::LogLevel::LOG_VERBOSE, "panel \"Counters\" drawn for the first time"));
    AURORE_CHECK(aurore::Profiler::getCounters().at(0).samples >= 1u);

    aurore::Inspector::setMode(aurore::Inspector::Mode::CLOSED);
    aurore::Application::setInspectorEnabled(false);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
