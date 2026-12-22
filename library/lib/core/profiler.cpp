// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/inspector.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/profiler.hpp>
#include <aurore/core/util.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <list>
#include <memory>
#include <mutex>

namespace aurore
{

static const int LOG_EVERY = 120;

namespace profiler_detail
{
    struct Counter
    {
        std::string name;
        std::string unit;
        std::function<double()> read;
        // Under the state's mutex, with everything below
        std::array<double, Profiler::COUNTER_WINDOW> window {};
        uint32_t samples = 0;
        uint32_t next    = 0;
        double value     = 0;
        bool failed      = false;
    };

    struct State
    {
        std::mutex mutex;
        std::list<std::shared_ptr<Counter>> counters;
    };

    // Never destroyed: a counter's token may be freed after the statics
    State& state()
    {
        static State* instance = new State;
        return *instance;
    }

    CounterSample snapshot(const Counter& counter)
    {
        CounterSample sample;
        sample.name    = counter.name;
        sample.unit    = counter.unit;
        sample.value   = counter.value;
        sample.samples = counter.samples;
        double sum     = 0;
        for (uint32_t i = 0; i < counter.samples; i++)
        {
            sum += counter.window[i];
            sample.max = i == 0 ? counter.window[i] : std::max(sample.max, counter.window[i]);
        }
        sample.average = counter.samples ? sum / counter.samples : 0;
        return sample;
    }

    // Reads every counter once, for the frame just measured
    void sample()
    {
        std::vector<std::shared_ptr<Counter>> list;
        {
            std::lock_guard<std::mutex> lock(state().mutex);
            if (state().counters.empty())
                return;
            list.assign(state().counters.begin(), state().counters.end());
        }
        for (const auto& counter : list)
        {
            double value = 0;
            bool ok      = true;
            bool first   = false;
            try
            {
                value = counter->read();
            }
            catch (...)
            {
                ok = false;
            }
            {
                std::lock_guard<std::mutex> lock(state().mutex);
                if (ok)
                {
                    first                          = counter->samples == 0;
                    counter->value                 = value;
                    counter->window[counter->next] = value;
                    counter->next                  = (counter->next + 1) % Profiler::COUNTER_WINDOW;
                    counter->samples               = std::min(counter->samples + 1, Profiler::COUNTER_WINDOW);
                }
            }
            if (!ok)
            {
                if (!counter->failed)
                {
                    counter->failed = true;
                    Logger::warning("profile: the counter \"{}\" threw while it was read; skipped for this frame (the next ones are debug lines)", counter->name);
                }
                else
                    Logger::debug("profile: the counter \"{}\" threw again", counter->name);
            }
            else if (first)
                Logger::verbose("profile: the counter \"{}\" read {:.2f}{}{} for the first time", counter->name, value, counter->unit.empty() ? "" : " ", counter->unit);
        }
    }
} // namespace profiler_detail

HookToken Profiler::addCounter(std::string name, std::function<double()> read, std::string unit)
{
    using namespace profiler_detail;
    auto counter  = std::make_shared<Counter>();
    counter->name = std::move(name);
    counter->unit = std::move(unit);
    counter->read = std::move(read);
    std::size_t count;
    std::list<std::shared_ptr<Counter>>::iterator position;
    {
        std::lock_guard<std::mutex> lock(state().mutex);
        state().counters.push_back(counter);
        position = std::prev(state().counters.end());
        count    = state().counters.size();
    }
    Logger::debug("profile: counter \"{}\" added{}{} ({} counter(s) now)", counter->name, counter->unit.empty() ? "" : ", in ", counter->unit, count);
    return HookToken([counter, position]
        {
            std::size_t left;
            {
                std::lock_guard<std::mutex> lock(state().mutex);
                state().counters.erase(position);
                left = state().counters.size();
            }
            Logger::debug("profile: counter \"{}\" removed ({} left)", counter->name, left); });
}

std::vector<CounterSample> Profiler::getCounters()
{
    using namespace profiler_detail;
    std::lock_guard<std::mutex> lock(state().mutex);
    std::vector<CounterSample> out;
    out.reserve(state().counters.size());
    for (const auto& counter : state().counters)
        out.push_back(snapshot(*counter));
    return out;
}

void Profiler::setEnabled(bool on)
{
    enabled = on;
}

bool Profiler::isMeasuring()
{
    return enabled || Inspector::isOpen();
}

void Profiler::beginFrame()
{
#if defined(AURORE_DEV_TOOLS) && !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    static bool fromEnvironment = []
    {
        const char* value = environmentVariable("PROFILE");
        return value && *value && *value != '0';
    }();
    if (fromEnvironment && !logging)
    {
        logging = true;
        enabled = true;
    }
#endif
    if (!isMeasuring())
    {
        lastStart = 0;
        return;
    }
    current          = FrameProfile();
    frameStart       = getRealTimeUsec();
    current.interval = lastStart != 0 ? frameStart - lastStart : 0;
    lastStart        = frameStart;
    phaseStart       = frameStart;
    layoutMark       = 0;
    allocationsStart = allocationCounter ? allocationCounter() : 0;
}

void Profiler::endPhase(Phase phase)
{
    if (frameStart == 0)
        return;
    Time now = getRealTimeUsec();
    // The layout run during the phase is the layout's, not the phase's
    Time spent = (now - phaseStart) - (current.layout - layoutMark);
    if (spent < 0)
        spent = 0;
    switch (phase)
    {
        case Phase::EVENTS:
            current.events += spent;
            break;
        case Phase::INPUT:
            current.input += spent;
            break;
        case Phase::UPDATE:
            current.update += spent;
            break;
        case Phase::DRAW:
            current.draw += spent;
            break;
        case Phase::INSPECTOR:
            current.inspector += spent;
            break;
        case Phase::FLUSH:
            current.flush += spent;
            break;
        case Phase::SWAP:
            current.swap += spent;
            break;
    }
    phaseStart = now;
    layoutMark = current.layout;
}

void Profiler::endFrame(bool drawn)
{
    if (frameStart == 0)
        return;
    current.drawn       = drawn;
    current.total       = getRealTimeUsec() - frameStart;
    current.allocations = allocationCounter ? allocationCounter() - allocationsStart : 0;
    last                = current;
    frameStart          = 0;
    profiler_detail::sample();
    frameEvent.fire();

    if (!logging)
        return;
    static FrameProfile sum;
    static int frames      = 0;
    static int drawnFrames = 0;
    sum.events += last.events;
    sum.input += last.input;
    sum.update += last.update;
    sum.layout += last.layout;
    sum.draw += last.draw;
    sum.inspector += last.inspector;
    sum.flush += last.flush;
    sum.swap += last.swap;
    sum.total += last.total;
    sum.layouts += last.layouts;
    sum.viewsLaidOut += last.viewsLaidOut;
    sum.allocations += last.allocations;
    drawnFrames += last.drawn ? 1 : 0;
    if (++frames < LOG_EVERY)
        return;
    double n = frames;
    Logger::info("profile ({} frames, {} drawn), us per frame: events {:.0f} input {:.0f} update {:.0f} layout {:.0f} draw {:.0f} inspector {:.0f} flush {:.0f} swap {:.0f} total {:.0f}; per frame: {:.2f} layouts, {:.1f} views laid out, {:.1f} allocations",
        frames, drawnFrames, sum.events / n, sum.input / n, sum.update / n, sum.layout / n, sum.draw / n, sum.inspector / n, sum.flush / n, sum.swap / n, sum.total / n,
        sum.layouts / n, sum.viewsLaidOut / n, sum.allocations / n);
    if (Logger::isEnabled(LogLevel::LOG_DEBUG, "profile"))
        for (const CounterSample& counter : getCounters())
            Logger::debug("profile: counter \"{}\" over {} samples: last {:.2f}, average {:.2f}, max {:.2f}{}{}", counter.name, counter.samples, counter.value, counter.average, counter.max, counter.unit.empty() ? "" : " ", counter.unit);
    sum         = FrameProfile();
    frames      = 0;
    drawnFrames = 0;
}

void Profiler::addLayout(Time duration)
{
    if (frameStart == 0)
        return;
    current.layouts++;
    current.layout += duration;
}

void Profiler::addViewLaidOut()
{
    if (frameStart != 0)
        current.viewsLaidOut++;
}

void Profiler::setDrawStats(uint32_t drawCalls, uint32_t triangles)
{
    if (frameStart == 0)
        return;
    current.drawCalls = drawCalls;
    current.triangles = triangles;
}

} // namespace aurore
