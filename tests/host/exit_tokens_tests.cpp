// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host test: HookTokens kept in an app's globals, freed after every static the
// library makes on first use. The lists they unplug from (the core's hooks, the
// Profiler's counters, the inspector's panels, the Logger's sinks) must still be
// there. What it checks happens after main(): built with AddressSanitizer where
// the compiler has it, which ends the program with an error on a double free.
#include "check.h"

#include <aurore/core/hook_types.hpp>
#include <aurore/core/hooks.hpp>
#include <aurore/core/inspector.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/profiler.hpp>

#include <vector>

namespace
{
// Made before main(), so before the lists: destroyed after them
std::vector<aurore::HookToken> g_tokens;
} // namespace

int main()
{
    // The lines a token logs when it goes are part of what runs at exit
    aurore::Logger::setLogLevel(aurore::LogLevel::LOG_VERBOSE);

    // Two of each: the second unplugged links to the first in the list
    for (int i = 0; i < 2; i++)
    {
        g_tokens.push_back(aurore::hooks().frame_begin.subscribe([] {}));
        g_tokens.push_back(aurore::hooks().can_leave.subscribe([](const aurore::Navigation&) -> std::optional<bool>
            { return std::nullopt; }));
        g_tokens.push_back(aurore::Profiler::addCounter("exit.counter", []
            { return 1.0; }));
        g_tokens.push_back(aurore::Inspector::addPanel("exit.panel", {}, [](const aurore::Inspector::PanelContext&) {}));
        g_tokens.push_back(aurore::Logger::addSink("exit.sink", {}, [](auto&&...) {}));
    }

    CHECK(aurore::hooks().frame_begin.subscribers() == 2);
    CHECK(aurore::Profiler::getCounters().size() == 2);
    CHECK(aurore::Inspector::getPanelNames().size() == 2);
    CHECK(aurore::Logger::getSinkNames().size() == 2);
    return CHECK_DONE("exit_tokens_tests: the tokens go after main()");
}
