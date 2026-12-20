// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace aurore
{

/// A system service that refused to start (setsys, pctl, ns… on a Switch).
struct ServiceFailure
{
    /// The service's short name, as the console's libraries write it ("setsys", "psm").
    std::string service;
    /// The result the service answered with (0 is never recorded).
    uint32_t result = 0;
    /// The app cannot run without it: the screen offers only Exit.
    bool critical = false;
};

/**
 * The services that did not start, kept from the platform's start-up until the first frame.
 * Application::mainLoop shows one screen for all of them (service by service, with the error
 * code the console shows), and its Continue button when none is critical: the app then runs
 * with what it has, its own code checks what it needs. Plain C++ with no dependency on the
 * window, so a platform reports from its earliest code (before main) and tests run without one.
 *
 * An app that wants to handle a failure itself reads `list()` before the first frame, then
 * `clear()`s what it handled.
 */
class ServiceFailures
{
  public:
    /// A service answered `result` when asked to start. A zero result is a success: nothing is
    /// recorded. The same service reported twice keeps its first result. Any thread.
    static void report(const std::string& service, uint32_t result, bool critical = false);

    static std::vector<ServiceFailure> list();
    static bool any();
    static bool anyCritical();
    static void clear();

    /// A line of help for a failure (a table of known results, like boreale-kit's error hints).
    /// Empty text: no hint for this one. Unset: none.
    using HintProvider = std::function<std::string(const ServiceFailure&)>;
    static void setHintProvider(HintProvider provider);
    static std::string hintFor(const ServiceFailure& failure);

    /// The code the console shows for a result: 2000 plus the module, a dash, the description
    /// (0x2A8, module 168 and description 1, shows "2168-0001"), four digits each.
    static std::string codeText(uint32_t result);

    /// "setsys: 2168-0001" and, on the next line, its hint when there is one, for each failure.
    static std::string describe(const std::vector<ServiceFailure>& failures);
};

} // namespace aurore

extern "C"
{
    /// ServiceFailures::report for C: the Switch's start-up code (a .c file) calls it. `critical`
    /// is 0 or 1.
    void aurore_report_service_failure(const char* service, uint32_t result, int critical);
}
