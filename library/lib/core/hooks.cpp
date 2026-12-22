// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <format>
#include <mutex>
#include <string>
#include <utility>

#include <aurore/core/application.hpp>
#include <aurore/core/hook_types.hpp>
#include <aurore/core/hooks.hpp>
#include <aurore/core/logger.hpp>

namespace aurore
{

namespace
{

    void traceToLogger(hooks_detail::TraceKind kind, const char* hook, std::size_t detail)
    {
        using hooks_detail::TraceKind;
        switch (kind)
        {
            case TraceKind::Subscribed:
                Logger::debug("hooks: subscriber added to {} ({} now)", hook, detail);
                break;
            case TraceKind::Unsubscribed:
                Logger::debug("hooks: subscriber removed from {} ({} left)", hook, detail);
                break;
            case TraceKind::Fired:
                Logger::verbose("hooks: {} fired to {} subscriber(s)", hook, detail);
                break;
            case TraceKind::Decided:
                if (detail == 0)
                    Logger::verbose("hooks: {} asked, nobody answered", hook);
                else
                    Logger::verbose("hooks: {} answered by subscriber {}", hook, detail);
                break;
            case TraceKind::Failed:
                Logger::warning("hooks: a subscriber of {} threw, skipped (the next ones are logged at debug level)", hook);
                break;
            case TraceKind::FailedAgain:
                Logger::debug("hooks: a subscriber of {} threw, skipped", hook);
                break;
            case TraceKind::Slow:
                Logger::warning("hooks: {} took {} us, over the {} us limit (the next ones are logged at debug level)", hook, detail, hooks_detail::slowSlot().load());
                break;
            case TraceKind::SlowAgain:
                Logger::debug("hooks: {} took {} us", hook, detail);
                break;
        }
    }

} // namespace

const char* toString(NavigationKind kind)
{
    switch (kind)
    {
        case NavigationKind::PUSH:
            return "push";
        case NavigationKind::POP:
            return "pop";
        case NavigationKind::REPLACE:
            return "replace";
    }
    return "unknown";
}

std::string toString(const InputEvent& event)
{
    if (event.kind == InputEvent::Kind::KEY)
        return std::format("key {} (modifiers {}){}", std::to_underlying(event.key), event.modifiers, event.repeating ? ", repeating" : "");
    return std::format("button {}{}", std::to_underlying(event.button), event.repeating ? ", repeating" : "");
}

const char* toString(SystemState state)
{
    switch (state)
    {
        case SystemState::FOCUS_GAINED:
            return "focus gained";
        case SystemState::FOCUS_LOST:
            return "focus lost";
        case SystemState::SCREEN_REST_WARNING:
            return "screen rest warning";
        case SystemState::SCREEN_REST_STARTED:
            return "screen rest started";
        case SystemState::SCREEN_REST_ENDED:
            return "screen rest ended";
    }
    return "unknown";
}

const char* toString(AssetKind kind)
{
    switch (kind)
    {
        case AssetKind::IMAGE:
            return "image";
        case AssetKind::FONT:
            return "font";
    }
    return "unknown";
}

const char* toString(Sound sound)
{
    switch (sound)
    {
        case SOUND_NONE:
            return "none";
        case SOUND_FOCUS_CHANGE:
            return "focus change";
        case SOUND_FOCUS_ERROR:
            return "focus error";
        case SOUND_CLICK:
            return "click";
        case SOUND_BACK:
            return "back";
        case SOUND_FOCUS_SIDEBAR:
            return "focus sidebar";
        case SOUND_CLICK_ERROR:
            return "click error";
        case SOUND_HONK:
            return "honk";
        case SOUND_CLICK_SIDEBAR:
            return "click sidebar";
        case SOUND_TOUCH_UNFOCUS:
            return "touch unfocus";
        case SOUND_TOUCH:
            return "touch";
        case SOUND_SLIDER_TICK:
            return "slider tick";
        case SOUND_SLIDER_RELEASE:
            return "slider release";
        case _SOUND_MAX:
            break;
    }
    return "unknown";
}

CoreHooks& hooks()
{
    // Never destroyed: a token kept in an app's global is freed after the statics
    static CoreHooks* instance = new CoreHooks;
    static std::once_flag wired;
    std::call_once(wired, []
        { setHookTrace(&traceToLogger); });
    return *instance;
}

CoreHooks& Application::hooks()
{
    return aurore::hooks();
}

}; // namespace aurore
