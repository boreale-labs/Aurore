// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/service_failures.hpp>

#include <algorithm>
#include <cstdio>
#include <format>
#include <mutex>

namespace aurore
{

namespace
{
    // Reached from userAppInit, before main: a function-local state is built on the first call.
    struct State
    {
        std::mutex mutex;
        std::vector<ServiceFailure> failures;
        ServiceFailures::HintProvider hints;
    };

    State& state()
    {
        static State s;
        return s;
    }
} // namespace

void ServiceFailures::report(const std::string& service, uint32_t result, bool critical)
{
    if (result == 0)
        return;
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    for (const ServiceFailure& known : s.failures)
        if (known.service == service)
            return;
    s.failures.push_back({ service, result, critical });
    // The logger may not exist yet at this point of the start-up: stdout, like userAppInit's own lines
    std::printf("service %s failed to start: %s%s\n", service.c_str(), codeText(result).c_str(), critical ? " (needed)" : "");
}

std::vector<ServiceFailure> ServiceFailures::list()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.failures;
}

bool ServiceFailures::any()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return !s.failures.empty();
}

bool ServiceFailures::anyCritical()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return std::any_of(s.failures.begin(), s.failures.end(), [](const ServiceFailure& f)
        { return f.critical; });
}

void ServiceFailures::clear()
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.failures.clear();
}

void ServiceFailures::setHintProvider(HintProvider provider)
{
    State& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    s.hints = std::move(provider);
}

std::string ServiceFailures::hintFor(const ServiceFailure& failure)
{
    HintProvider provider;
    {
        State& s = state();
        std::lock_guard<std::mutex> lock(s.mutex);
        provider = s.hints;
    }
    return provider ? provider(failure) : std::string();
}

std::string ServiceFailures::codeText(uint32_t result)
{
    const uint32_t module      = result & 0x1FF;
    const uint32_t description = (result >> 9) & 0x1FFF;
    return std::format("{:04}-{:04}", 2000 + module, description);
}

std::string ServiceFailures::describe(const std::vector<ServiceFailure>& failures)
{
    std::string text;
    for (const ServiceFailure& failure : failures)
    {
        if (!text.empty())
            text += '\n';
        text += std::format("{}: {}", failure.service, codeText(failure.result));
        const std::string hint = hintFor(failure);
        if (!hint.empty())
            text += '\n' + hint;
    }
    return text;
}

} // namespace aurore

extern "C" void aurore_report_service_failure(const char* service, uint32_t result, int critical)
{
    aurore::ServiceFailures::report(service ? service : "?", result, critical != 0);
}
