// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The screen for services that did not start (ServiceFailures, shown by the first frame): the
// codes, the hints, Continue only when no service is needed, Exit always. Each case runs in a
// process of its own (ctest), the first frame being the only one that looks. The plain parts are in
// tests/host.

#include <aurore.hpp>
#include <aurore/core/service_failures.hpp>
#include <aurore/test/harness.hpp>

using aurore::ServiceFailure;
using aurore::ServiceFailures;
using aurore::test::Harness;

AURORE_TEST(nothing_failed_nothing_shown)
{
    Harness h;
    h.settle();
    AURORE_CHECK(h.top() == nullptr || dynamic_cast<aurore::Dialog*>(h.top()->getContentView()) == nullptr);
}

AURORE_TEST(optional_failures_offer_to_continue)
{
    // An app has its own screen under the dialog (the first activity is never popped)
    Harness h;
    h.push(new aurore::Activity(new aurore::Box(aurore::Axis::COLUMN)));
    h.settle();
    ServiceFailures::report("setsys", 168 | (1u << 9));
    ServiceFailures::report("psm", 5 | (2u << 9));
    ServiceFailures::setHintProvider([](const ServiceFailure& f)
        { return f.service == "psm" ? std::string("The battery level will not show.") : std::string(); });
    aurore::Application::showServiceFailures();
    h.settle();
    AURORE_CHECK(dynamic_cast<aurore::Dialog*>(h.top()->getContentView()) != nullptr);
    AURORE_CHECK(h.matchesReference("service_failures_optional"));

    // Continue (the first button) closes the dialog and the app goes on
    h.tap(aurore::BUTTON_A);
    h.advance(1000);
    AURORE_CHECK(dynamic_cast<aurore::Dialog*>(h.top()->getContentView()) == nullptr);
}

AURORE_TEST(a_needed_service_leaves_only_exit)
{
    ServiceFailures::report("pl", 0x1A0A9, true);
    Harness h;
    h.settle();
    AURORE_CHECK(dynamic_cast<aurore::Dialog*>(h.top()->getContentView()) != nullptr);
    AURORE_CHECK(h.matchesReference("service_failures_critical"));

    // B does not close it: nothing to go on with
    h.tap(aurore::BUTTON_B);
    h.settle();
    AURORE_CHECK(dynamic_cast<aurore::Dialog*>(h.top()->getContentView()) != nullptr);
    // (Exit, the one button, quits: the harness ends its loop with it, so it is not pressed here)
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
