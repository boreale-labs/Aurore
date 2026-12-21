// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/service_failures: what is kept of a service that did not start, the code the
// console shows for a result, the text of the screen, the hints an app adds.
#include <string>
#include "check.h"

#include <aurore/core/service_failures.hpp>

using aurore::ServiceFailure;
using aurore::ServiceFailures;

static void test_success_is_not_kept()
{
    ServiceFailures::clear();
    ServiceFailures::report("setsys", 0);
    CHECK(!ServiceFailures::any());
    CHECK(ServiceFailures::list().empty());
}

static void test_failures_are_kept_once_each()
{
    ServiceFailures::clear();
    ServiceFailures::report("setsys", 0x2A8);
    ServiceFailures::report("psm", 0x1234);
    ServiceFailures::report("setsys", 0x9999); // the first answer stays
    const auto list = ServiceFailures::list();
    CHECK(list.size() == 2);
    if (list.size() == 2)
    {
        CHECK(list[0].service == "setsys");
        CHECK(list[0].result == 0x2A8u);
        CHECK(list[1].service == "psm");
    }
    CHECK(ServiceFailures::any());
    CHECK(!ServiceFailures::anyCritical());
    ServiceFailures::clear();
    CHECK(!ServiceFailures::any());
}

static void test_critical_is_seen()
{
    ServiceFailures::clear();
    ServiceFailures::report("lbl", 0x1, false);
    CHECK(!ServiceFailures::anyCritical());
    ServiceFailures::report("pl", 0x1, true);
    CHECK(ServiceFailures::anyCritical());
    ServiceFailures::clear();
}

static void test_the_code_is_the_one_the_console_shows()
{
    // module 168, description 1: 2168-0001
    CHECK(ServiceFailures::codeText(168 | (1u << 9)) == "2168-0001");
    CHECK(ServiceFailures::codeText(2 | (0x6 << 9)) == "2002-0006");
    // 0x1A0A9: module 0xA9 (169), description 0xD0 (208)
    CHECK(ServiceFailures::codeText(0x1A0A9) == "2169-0208");
}

static void test_the_text_lists_each_service_with_its_hint()
{
    ServiceFailures::clear();
    ServiceFailures::setHintProvider({});
    ServiceFailures::report("setsys", 168 | (1u << 9));
    ServiceFailures::report("psm", 5 | (2u << 9));
    CHECK(ServiceFailures::describe(ServiceFailures::list()) == "setsys: 2168-0001\npsm: 2005-0002");

    ServiceFailures::setHintProvider([](const ServiceFailure& f)
        { return f.service == "psm" ? std::string("Battery service refused") : std::string(); });
    CHECK(ServiceFailures::describe(ServiceFailures::list()) == "setsys: 2168-0001\npsm: 2005-0002\nBattery service refused");
    ServiceFailures::setHintProvider({});
    ServiceFailures::clear();
}

static void test_c_entry_point()
{
    ServiceFailures::clear();
    aurore_report_service_failure("nifm", 0x42, 1);
    aurore_report_service_failure(nullptr, 0x43, 0);
    const auto list = ServiceFailures::list();
    CHECK(list.size() == 2);
    if (list.size() == 2)
    {
        CHECK(list[0].critical);
        CHECK(list[1].service == "?");
        CHECK(!list[1].critical);
    }
    ServiceFailures::clear();
}

int main()
{
    test_success_is_not_kept();
    test_failures_are_kept_once_each();
    test_critical_is_seen();
    test_the_code_is_the_one_the_console_shows();
    test_the_text_lists_each_service_with_its_hint();
    test_c_entry_point();
    return CHECK_DONE("service_failures");
}
