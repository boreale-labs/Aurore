// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/hooks.hpp: the event and the decision, the token, a hook nobody subscribed to.
#include "check.h"

#include <aurore/core/hooks.hpp>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using aurore::HookDecision;
using aurore::HookEvent;
using aurore::HookToken;
namespace hd = aurore::hooks_detail;

namespace
{
std::vector<std::string> g_trace;

void record(hd::TraceKind kind, const char* hook, std::size_t detail)
{
    g_trace.push_back(std::to_string(static_cast<int>(kind)) + ":" + hook + ":" + std::to_string(detail));
}
} // namespace

static void test_empty_event_does_nothing()
{
    g_trace.clear();
    aurore::setHookTrace(record);
    HookEvent<int> e("test.event");
    CHECK(!e.active());
    CHECK(!e.fire(1)); // no subscriber: false...
    CHECK(g_trace.empty()); // ...and not even a trace line
    aurore::setHookTrace(nullptr);
}

static void test_event_reaches_every_subscriber_in_order()
{
    HookEvent<int, std::string> e("test.event");
    std::string seen;
    HookToken a = e.subscribe([&](int n, std::string s)
        { seen += "a" + std::to_string(n) + s; });
    HookToken b = e.subscribe([&](int n, std::string)
        { seen += "b" + std::to_string(n); });
    CHECK(e.subscribers() == 2);
    CHECK(e.fire(7, "x"));
    CHECK(seen == "a7xb7");
}

static void test_token_unplugs()
{
    HookEvent<> e("test.event");
    int calls = 0;
    {
        HookToken t = e.subscribe([&]
            { calls++; });
        CHECK(t);
        e.fire();
        CHECK(calls == 1);
    }
    CHECK(!e.active()); // the token went out of scope
    CHECK(!e.fire());
    CHECK(calls == 1);

    HookToken t = e.subscribe([&]
        { calls++; });
    t.reset();
    t.reset(); // twice: nothing
    CHECK(!t && !e.active());

    HookToken moved = e.subscribe([&]
        { calls++; });
    HookToken other = std::move(moved);
    CHECK(!moved && other && e.subscribers() == 1); // moved from: no longer holds it
    other = HookToken(); // assigning over a token unplugs what it held
    CHECK(!e.active());

    HookToken kept = e.subscribe([&]
        { calls++; });
    kept.detach();
    CHECK(!kept);
    kept.reset();
    CHECK(e.subscribers() == 1); // detached: stays for good
}

static void test_unplug_while_firing()
{
    HookEvent<> e("test.event");
    int calls = 0;
    HookToken self;
    self            = e.subscribe([&]
        {
            calls++;
            self.reset(); // a subscriber that unplugs itself
        });
    HookToken other = e.subscribe([&]
        { calls++; });
    e.fire();
    CHECK(calls == 2);
    e.fire();
    CHECK(calls == 3);
}

static void test_event_subscriber_that_throws()
{
    g_trace.clear();
    aurore::setHookTrace(record);
    HookEvent<> e("test.event");
    int after   = 0;
    HookToken t = e.subscribe([]
        { throw 1; });
    HookToken u = e.subscribe([&]
        { after++; });
    e.fire();
    e.fire();
    CHECK(after == 2); // the next one is still called
    int failed = 0, again = 0;
    for (const std::string& line : g_trace)
    {
        failed += line.rfind("4:test.event", 0) == 0;
        again += line.rfind("5:test.event", 0) == 0;
    }
    CHECK(failed == 1 && again == 1); // the first is a warning, the next ones are quiet
    aurore::setHookTrace(nullptr);
}

static void test_decision_first_answer_wins()
{
    HookDecision<int, int> d("test.decision");
    CHECK(!d.active());
    CHECK(!d.decide(1).has_value()); // nobody: the core decides
    std::vector<int> asked;
    HookToken a = d.subscribe([&](int n) -> std::optional<int>
        {
            asked.push_back(1);
            return n > 10 ? std::optional<int>(100) : std::nullopt; // passes below 10
        });
    HookToken b = d.subscribe([&](int n) -> std::optional<int>
        {
            asked.push_back(2);
            return n * 2; });
    HookToken c = d.subscribe([&](int) -> std::optional<int>
        {
            asked.push_back(3);
            return 0; });
    auto small  = d.decide(4);
    CHECK(small && *small == 8); // a passed, b answered, c not asked
    CHECK((asked == std::vector<int> { 1, 2 }));
    asked.clear();
    auto big = d.decide(20);
    CHECK(big && *big == 100);
    CHECK((asked == std::vector<int> { 1 }));
    b.reset();
    c.reset();
    CHECK(!d.decide(4).has_value()); // a passes, nobody else
    CHECK(d.subscribers() == 1);
}

static void test_decision_yes_for_a_bool()
{
    HookDecision<bool, int> d("test.filter");
    CHECK(!d.yes(1)); // nobody: false
    HookToken t = d.subscribe([](int n) -> std::optional<bool>
        {
            if (n == 3)
                return true;
            return std::nullopt; });
    CHECK(d.yes(3));
    CHECK(!d.yes(4)); // passed on, nobody answered
    HookToken refuse = d.subscribe([](int) -> std::optional<bool>
        { return false; });
    CHECK(!d.yes(4)); // the second answers false
    CHECK(d.yes(3)); // the first still wins for 3
}

static void test_decision_subscriber_that_throws_does_not_answer()
{
    HookDecision<int> d("test.decision");
    HookToken bad  = d.subscribe([]() -> std::optional<int>
        { throw std::runtime_error("no"); });
    HookToken good = d.subscribe([]() -> std::optional<int>
        { return 5; });
    auto r         = d.decide();
    CHECK(r && *r == 5);
}

static void test_decision_changes_while_asked()
{
    HookDecision<int> d("test.decision");
    HookToken extra;
    HookToken a = d.subscribe([&]() -> std::optional<int>
        {
            extra = d.subscribe([]() -> std::optional<int>
                { return 9; }); // subscribes during the question
            return std::nullopt; });
    CHECK(!d.decide().has_value()); // the new one was not part of this question
    auto r = d.decide();
    CHECK(r && *r == 9);
}

static void test_trace_lines()
{
    g_trace.clear();
    aurore::setHookTrace(record);
    HookDecision<int> d("test.decision");
    {
        HookToken t = d.subscribe([]() -> std::optional<int>
            { return 1; });
        d.decide();
    }
    aurore::setHookTrace(nullptr);
    // subscribed (1 now), decided (answered by 1), unsubscribed (0 left)
    CHECK(g_trace.size() == 3);
    CHECK(g_trace.size() == 3 && g_trace[0] == "0:test.decision:1" && g_trace[1] == "3:test.decision:1" && g_trace[2] == "1:test.decision:0");
}

static void test_threads()
{
    HookEvent<int> e("test.event");
    std::atomic<int> sum { 0 };
    HookToken t = e.subscribe([&](int n)
        { sum += n; });
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; i++)
        threads.emplace_back([&]
            {
                for (int k = 0; k < 1000; k++)
                {
                    HookToken mine = e.subscribe([](int) { });
                    e.fire(1);
                } });
    for (auto& th : threads)
        th.join();
    CHECK(sum == 4000);
    CHECK(e.subscribers() == 1);
}

static void test_frame_hook_slow_warning()
{
    g_trace.clear();
    aurore::setHookTrace(record);
    aurore::setHookSlowLimit(1000); // 1 ms
    HookEvent<> frame("test.frame", true);
    HookEvent<> plain("test.plain"); // not a frame hook: never timed
    HookDecision<int> decision("test.frame_decision", true);
    auto a = frame.subscribe([]
        { std::this_thread::sleep_for(std::chrono::milliseconds(5)); });
    auto b = plain.subscribe([]
        { std::this_thread::sleep_for(std::chrono::milliseconds(5)); });
    auto c = decision.subscribe([]() -> std::optional<int>
        { std::this_thread::sleep_for(std::chrono::milliseconds(5)); return std::nullopt; });

    auto count = [](hd::TraceKind kind, const std::string& hook)
    {
        int n                    = 0;
        const std::string prefix = std::to_string(static_cast<int>(kind)) + ":" + hook + ":";
        for (auto& line : g_trace)
            n += line.rfind(prefix, 0) == 0;
        return n;
    };

    frame.fire();
    frame.fire();
    plain.fire();
    decision.decide();
    CHECK(count(hd::TraceKind::Slow, "test.frame") == 1); // first time loud...
    CHECK(count(hd::TraceKind::SlowAgain, "test.frame") == 1); // ...then quiet
    CHECK(count(hd::TraceKind::Slow, "test.plain") == 0);
    CHECK(count(hd::TraceKind::Slow, "test.frame_decision") == 1);

    // Off: nothing more is said
    aurore::setHookSlowLimit(0);
    g_trace.clear();
    frame.fire();
    CHECK(count(hd::TraceKind::SlowAgain, "test.frame") == 0);

    // A quick one under the limit says nothing
    aurore::setHookSlowLimit(1000000);
    frame.fire();
    CHECK(count(hd::TraceKind::SlowAgain, "test.frame") == 0);

    aurore::setHookSlowLimit(2000);
    aurore::setHookTrace(nullptr);
}

int main()
{
    test_empty_event_does_nothing();
    test_event_reaches_every_subscriber_in_order();
    test_token_unplugs();
    test_unplug_while_firing();
    test_event_subscriber_that_throws();
    test_decision_first_answer_wins();
    test_decision_yes_for_a_bool();
    test_decision_subscriber_that_throws_does_not_answer();
    test_decision_changes_while_asked();
    test_trace_lines();
    test_threads();
    test_frame_hook_slow_warning();
    return CHECK_DONE("hooks_tests");
}
