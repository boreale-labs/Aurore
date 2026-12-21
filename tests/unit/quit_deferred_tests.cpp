// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Application::setQuitDeferred: a quit() or a close from the platform while the exit is held back
// does not end the loop; it ends at the first frame after the hold goes off.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

AURORE_TEST(quit_while_held_back_follows_the_release)
{
    aurore::test::Harness h;
    AURORE_CHECK(!aurore::Application::isQuitDeferred());

    aurore::Application::setQuitDeferred(true);
    AURORE_CHECK(aurore::Application::isQuitDeferred());
    aurore::Application::quit();
    h.step(5); // the loop goes on (step fails the test if it ends)
    AURORE_CHECK(aurore::Application::isQuitDeferred());

    aurore::Application::setQuitDeferred(false);
    AURORE_CHECK(!aurore::Application::mainLoop()); // the exit comes now
}

AURORE_TEST(platform_close_while_held_back_follows_the_release)
{
    aurore::test::Harness h;
    aurore::Application::setQuitDeferred(true);
    h.platform()->requestClose();
    h.step(5);
    aurore::Application::setQuitDeferred(false);
    AURORE_CHECK(!aurore::Application::mainLoop());
}

AURORE_TEST(quit_without_hold_ends_at_once)
{
    aurore::test::Harness h;
    aurore::Application::quit();
    AURORE_CHECK(!aurore::Application::mainLoop());
}

AURORE_TEST(hold_without_quit_changes_nothing)
{
    aurore::test::Harness h;
    aurore::Application::setQuitDeferred(true);
    h.step(3);
    aurore::Application::setQuitDeferred(false);
    h.step(3); // still running
    AURORE_CHECK(!aurore::Application::isQuitDeferred());
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
