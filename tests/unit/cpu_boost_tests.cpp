// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Application::acquireCpuBoost and CpuBoostGuard on the headless platform: the platform is told
// at the first holder and the last release only, and no more once the app closes. The counting itself is in tests/host.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

#include <string>
#include <vector>

AURORE_TEST(cpu_boost_is_counted_and_guarded)
{
    aurore::test::Harness h;
    auto* platform   = h.platform();
    const int before = platform->cpuBoostChanges;
    AURORE_CHECK(!platform->cpuBoostOn);

    {
        aurore::CpuBoostGuard outer;
        AURORE_CHECK(platform->cpuBoostOn);
        {
            aurore::CpuBoostGuard inner;
            AURORE_CHECK_EQ(aurore::Application::getCpuBoostHolders(), 2);
        }
        AURORE_CHECK(platform->cpuBoostOn); // the outer one still holds
        aurore::CpuBoostGuard off(false); // a disabled guard holds nothing
        AURORE_CHECK_EQ(aurore::Application::getCpuBoostHolders(), 1);
    }
    AURORE_CHECK(!platform->cpuBoostOn);
    AURORE_CHECK_EQ(aurore::Application::getCpuBoostHolders(), 0);
    AURORE_CHECK_EQ((int)platform->cpuBoostChanges - before, 2); // on once, off once

    aurore::Application::releaseCpuBoost(); // nobody holds: nothing
    AURORE_CHECK_EQ((int)platform->cpuBoostChanges - before, 2);
}

// A job that asks once the app is closing (its release may come after the platform is gone, or
// never) must not leave the CPU raised
AURORE_TEST(cpu_boost_is_refused_once_closing)
{
    bool heldBefore = false, onAfterExit = true;
    int holders = -1, changes = -1;
    int before = 0;
    {
        aurore::test::Harness h;
        auto* platform = h.platform();
        before         = platform->cpuBoostChanges;
        aurore::Application::acquireCpuBoost(); // still held when the app quits
        heldBefore = platform->cpuBoostOn;
        // The last event of the exit with the platform still there
        aurore::Application::getExitDoneEvent()->subscribe([&, platform]
            {
                aurore::Application::acquireCpuBoost();
                aurore::Application::acquireCpuBoost();
                onAfterExit = platform->cpuBoostOn;
                holders     = aurore::Application::getCpuBoostHolders();
                changes     = platform->cpuBoostChanges - before; });
    }
    AURORE_CHECK(heldBefore);
    AURORE_CHECK(!onAfterExit);
    AURORE_CHECK_EQ(holders, 0);
    AURORE_CHECK_EQ(changes, 2); // on for the first holder, off at the exit
    aurore::Application::releaseCpuBoost(); // too late: nothing, and no platform to reach
    AURORE_CHECK_EQ(aurore::Application::getCpuBoostHolders(), 0);
}

// Each change is said once, at debug level; a refused job is said once per run
AURORE_TEST(cpu_boost_changes_are_logged)
{
    std::vector<std::string> debug;
    auto journal = aurore::Logger::addSink("cpu_boost_test", { aurore::LogLevel::LOG_DEBUG, {} }, [&](aurore::Logger::TimePoint, aurore::LogLevel, const std::string&, const std::string& text)
        {
            if (text.find("cpu: boost") != std::string::npos)
                debug.push_back(text); });
    {
        aurore::test::Harness h;
        {
            aurore::CpuBoostGuard outer;
            aurore::CpuBoostGuard inner; // changes nothing: not said at this level
        }
        AURORE_CHECK_EQ((int)debug.size(), 2);
        aurore::Application::getExitDoneEvent()->subscribe([]
            {
                aurore::CpuBoostGuard late;
                aurore::CpuBoostGuard later; });
    }
    AURORE_CHECK_EQ((int)debug.size(), 3);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
