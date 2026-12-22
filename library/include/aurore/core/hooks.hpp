// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <aurore/core/audio.hpp>
#include <aurore/core/event.hpp>
#include <aurore/core/feedback.hpp>

namespace aurore
{

// The core's hooks: what an app can plug into without forking the library.
// docs/hooks.md has the whole picture; the short version:
//
// - There are two shapes, no third. A HookEvent tells every subscriber that
//   something happened and decides nothing. A HookDecision asks its
//   subscribers a question, in the order they subscribed, and the first one
//   that answers wins.
// - A hook nobody subscribed to costs one atomic load: nothing is allocated,
//   no lock is taken, no callback is built, so it may sit on the drawing path.
// - subscribe() returns a HookToken. The subscription lasts as long as the
//   token: drop it and the hook is unplugged.
// - A subscriber that throws is skipped (and, for a decision, counts as not
//   answering); the first failure of a hook is a warning, the next ones are
//   debug lines.
// - A hook of the drawing path (a frame hook) is timed when it has
//   subscribers: one that takes longer than setHookSlowLimit() (2 ms by
//   default) is a warning the first time, a debug line after.
//
// A hook is named. The name is what the log says (module "hooks").

namespace hooks_detail
{

    enum class TraceKind
    {
        Subscribed, // detail: the subscribers now
        Unsubscribed, // detail: the subscribers left
        Fired, // detail: the subscribers called
        Decided, // detail: the answering subscriber (1 for the first), 0 for none
        Failed, // a subscriber threw: the first time for this hook
        FailedAgain, // and the next times
        Slow, // a frame hook took too long: the first time (detail: microseconds)
        SlowAgain, // and the next times
    };

    using TraceFn = void (*)(TraceKind kind, const char* hook, std::size_t detail);

    inline std::atomic<TraceFn>& traceSlot()
    {
        static std::atomic<TraceFn> slot { nullptr };
        return slot;
    }

    inline void trace(TraceKind kind, const char* hook, std::size_t detail)
    {
        if (TraceFn fn = traceSlot().load(std::memory_order_acquire))
            fn(kind, hook, detail);
    }

    inline std::atomic<std::int64_t>& slowSlot()
    {
        static std::atomic<std::int64_t> slot { 2000 };
        return slot;
    }

    // Times a frame hook's call: the clock is read only when it has subscribers
    class FrameTimer
    {
      public:
        FrameTimer(bool frame, std::atomic<bool>& reported, const char* hook)
            : frame(frame && slowSlot().load(std::memory_order_relaxed) > 0)
            , reported(reported)
            , hook(hook)
        {
            if (this->frame)
                this->start = std::chrono::steady_clock::now();
        }
        FrameTimer(const FrameTimer&)            = delete;
        FrameTimer& operator=(const FrameTimer&) = delete;
        ~FrameTimer()
        {
            if (!this->frame)
                return;
            const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - this->start).count();
            if (us > slowSlot().load(std::memory_order_relaxed))
            {
                const bool first = !reported.exchange(true, std::memory_order_relaxed);
                trace(first ? TraceKind::Slow : TraceKind::SlowAgain, hook, static_cast<std::size_t>(us));
            }
        }

      private:
        bool frame;
        std::atomic<bool>& reported;
        const char* hook;
        std::chrono::steady_clock::time_point start;
    };

    // A subscriber that throws: tell the log, once loudly
    inline void failed(std::atomic<bool>& reported, const char* hook)
    {
        const bool first = !reported.exchange(true, std::memory_order_relaxed);
        trace(first ? TraceKind::Failed : TraceKind::FailedAgain, hook, 0);
    }

} // namespace hooks_detail

// Where the hooks write what they do. The library sets it (to the Logger)
// when hooks() is first called; a program that uses the hook types alone
// sets its own, or none (the default: silent). Not thread-safe against a
// hook running at the same time; call it once, at the start.
inline void setHookTrace(hooks_detail::TraceFn fn)
{
    hooks_detail::traceSlot().store(fn, std::memory_order_release);
}

// How long a frame hook may take (all its subscribers together) before the
// log says so, in microseconds; 0 turns the check off. Default 2000.
inline void setHookSlowLimit(std::int64_t microseconds)
{
    hooks_detail::slowSlot().store(microseconds, std::memory_order_relaxed);
}

// One subscription, unplugged when the token is destroyed or reset().
// Move-only. The hook must outlive its tokens (the core's hooks live as long
// as the program).
class HookToken
{
  public:
    HookToken() = default;
    explicit HookToken(std::function<void()> unplug)
        : unplug(std::move(unplug))
    {
    }
    HookToken(const HookToken&)            = delete;
    HookToken& operator=(const HookToken&) = delete;
    HookToken(HookToken&& other) noexcept
        : unplug(std::exchange(other.unplug, nullptr))
    {
    }
    HookToken& operator=(HookToken&& other) noexcept
    {
        if (this != &other)
        {
            this->reset();
            this->unplug = std::exchange(other.unplug, nullptr);
        }
        return *this;
    }
    ~HookToken() { this->reset(); }

    // Unplugs now (nothing if already done)
    void reset()
    {
        if (auto fn = std::exchange(this->unplug, nullptr))
            fn();
    }

    // Keeps the subscription for good: the token no longer unplugs it
    void detach() { this->unplug = nullptr; }

    explicit operator bool() const { return static_cast<bool>(this->unplug); }

  private:
    std::function<void()> unplug;
};

// An event: many subscribers, none decides. Fired on the thread that fires it.
template <typename... Ts>
class HookEvent
{
  public:
    using Callback = std::function<void(Ts...)>;

    // `frame`: a hook of the drawing path, timed (see setHookSlowLimit)
    explicit HookEvent(const char* name, bool frame = false)
        : name(name)
        , frame(frame)
    {
    }
    HookEvent(const HookEvent&)            = delete;
    HookEvent& operator=(const HookEvent&) = delete;

    [[nodiscard]] HookToken subscribe(Callback cb)
    {
        auto wrapped = [this, cb = std::move(cb)](Ts... args)
        {
            try
            {
                cb(args...);
            }
            catch (...)
            {
                hooks_detail::failed(this->reported, this->name);
            }
        };
        auto subscription = this->event.subscribe(std::move(wrapped));
        const auto now    = this->count.fetch_add(1, std::memory_order_relaxed) + 1;
        hooks_detail::trace(hooks_detail::TraceKind::Subscribed, this->name, now);
        return HookToken([this, subscription]
            {
                this->event.unsubscribe(subscription);
                const auto left = this->count.fetch_sub(1, std::memory_order_relaxed) - 1;
                hooks_detail::trace(hooks_detail::TraceKind::Unsubscribed, this->name, left); });
    }

    // True when someone is subscribed: guard work that only the hook needs
    [[nodiscard]] bool active() const { return this->count.load(std::memory_order_relaxed) != 0; }
    [[nodiscard]] std::size_t subscribers() const { return this->count.load(std::memory_order_relaxed); }

    // Calls every subscriber; false (and nothing else) when there are none
    bool fire(Ts... args)
    {
        if (!this->active())
            return false;
        hooks_detail::trace(hooks_detail::TraceKind::Fired, this->name, this->subscribers());
        hooks_detail::FrameTimer timer(this->frame, this->slow, this->name);
        return this->event.fire(args...);
    }

  private:
    const char* name;
    bool frame;
    Event<Ts...> event;
    std::atomic<std::size_t> count { 0 };
    std::atomic<bool> reported { false };
    std::atomic<bool> slow { false };
};

// A decision: the subscribers are asked in the order they subscribed, and the
// first one that returns a value gives the answer; nullopt passes the question
// on. Nobody answers (or nobody subscribed): nullopt, the core does what it
// always did. Asked on the thread that asks.
template <typename R, typename... Args>
class HookDecision
{
  public:
    using Callback = std::function<std::optional<R>(Args...)>;

    // `frame`: a hook of the drawing path, timed (see setHookSlowLimit)
    explicit HookDecision(const char* name, bool frame = false)
        : name(name)
        , frame(frame)
    {
    }
    HookDecision(const HookDecision&)            = delete;
    HookDecision& operator=(const HookDecision&) = delete;

    [[nodiscard]] HookToken subscribe(Callback cb)
    {
        std::size_t now = 0;
        typename std::list<Callback>::iterator it;
        {
            std::lock_guard<std::mutex> guard(this->mutex);
            this->chain.push_back(std::move(cb));
            it  = std::prev(this->chain.end());
            now = this->chain.size();
            this->count.store(now, std::memory_order_relaxed);
        }
        hooks_detail::trace(hooks_detail::TraceKind::Subscribed, this->name, now);
        return HookToken([this, it]
            {
                std::size_t left = 0;
                {
                    std::lock_guard<std::mutex> guard(this->mutex);
                    this->chain.erase(it);
                    left = this->chain.size();
                    this->count.store(left, std::memory_order_relaxed);
                }
                hooks_detail::trace(hooks_detail::TraceKind::Unsubscribed, this->name, left); });
    }

    [[nodiscard]] bool active() const { return this->count.load(std::memory_order_relaxed) != 0; }
    [[nodiscard]] std::size_t subscribers() const { return this->count.load(std::memory_order_relaxed); }

    // The first answer, nullopt when nobody gives one
    std::optional<R> decide(Args... args)
    {
        if (!this->active())
            return std::nullopt;

        hooks_detail::FrameTimer timer(this->frame, this->slow, this->name);

        // A subscriber may subscribe or unplug while it is asked: walk a copy,
        // without the lock
        std::list<Callback> snapshot;
        {
            std::lock_guard<std::mutex> guard(this->mutex);
            snapshot = this->chain;
        }
        std::size_t position = 0;
        for (Callback& cb : snapshot)
        {
            position++;
            try
            {
                if (std::optional<R> answer = cb(args...))
                {
                    hooks_detail::trace(hooks_detail::TraceKind::Decided, this->name, position);
                    return answer;
                }
            }
            catch (...)
            {
                hooks_detail::failed(this->reported, this->name);
            }
        }
        hooks_detail::trace(hooks_detail::TraceKind::Decided, this->name, 0);
        return std::nullopt;
    }

    // For a yes/no hook (a filter that consumes, a guard that refuses): true
    // when a subscriber answered true, false when none did
    bool yes(Args... args)
        requires std::is_same_v<R, bool>
    {
        return this->decide(args...).value_or(false);
    }

  private:
    const char* name;
    bool frame;
    std::mutex mutex;
    std::list<Callback> chain;
    std::atomic<std::size_t> count { 0 };
    std::atomic<bool> reported { false };
    std::atomic<bool> slow { false };
};

class Activity;
class View;
class FrameContext;
enum class TransitionAnimation;

// A change of the system around the app, as the platform reports it
enum class SystemState
{
    FOCUS_GAINED, // the window is in front again
    FOCUS_LOST, // another window (or the home menu) took the front
    SCREEN_REST_WARNING, // the screen rest is about to turn the panel off
    SCREEN_REST_STARTED, // the panel is off
    SCREEN_REST_ENDED, // the panel is back on
};

const char* toString(SystemState state);

const char* toString(Sound sound);

// What the on_sound hook answers: the sound to play and its pitch. SOUND_NONE
// mutes the sound.
struct SoundChoice
{
    Sound sound = SOUND_NONE;
    float pitch = 1.0f;
};

// What an asset is, for resolve_asset and asset_missing
enum class AssetKind
{
    IMAGE, // a picture (Image::setImageFromFile and its variants)
    FONT, // a font file (Application::loadFontFromFile)
};

const char* toString(AssetKind kind);

// An asset the core is about to read: `path` is the one the caller gave, as
// it gave it ("@res/img/x.png" for the resources built into the program, a
// file path otherwise).
struct AssetRef
{
    AssetKind kind = AssetKind::IMAGE;
    std::string path;
};

// The bytes a resolve_asset subscriber serves, shared: the core keeps them
// as long as it needs them (a font's data lives as long as the font)
using AssetBlob = std::shared_ptr<const std::vector<unsigned char>>;

// An entry of the texture cache that nothing shows and the core is about to
// free (cache_evict). `bytes` is 0 unless the cache counts them
// (TextureCache::measure, setMemoryBudget).
struct CacheEntryInfo
{
    std::string key; // the path the image was loaded from
    std::size_t bytes = 0;
};

// The arguments of the input and navigation hooks, defined in
// aurore/core/hook_types.hpp (they need the input and view headers).
struct InputEvent;
struct Navigation;
enum class NavigationKind;
struct Notice;

// What the core lets an app plug into. Each domain adds its members here
// (docs/hooks.md lists them as they come).
struct CoreHooks
{
    // Life of the app. All on the main thread.
    HookEvent<> app_initialized { "app.initialized" }; // Application::init() succeeded, before the first frame
    HookEvent<> app_exiting { "app.exiting" }; // the app is going away, everything still alive

    // Screens: the stack of activities. Fired when the change is made, not when
    // its animation ends. All on the main thread.
    HookEvent<Activity*> activity_pushed { "activity.pushed" }; // added to the stack, content view built
    HookEvent<Activity*> activity_popped { "activity.popped" }; // taken off the stack, still alive (freed after)
    HookEvent<Activity*> activity_shown { "activity.shown" }; // became the one on top and visible
    HookEvent<Activity*> activity_hidden { "activity.hidden" }; // stopped being the one on top (covered or leaving)

    // Frames. On the render thread; timed (see setHookSlowLimit).
    HookEvent<> frame_begin { "frame.begin", true }; // before a frame is drawn
    HookEvent<> frame_end { "frame.end", true }; // after it is drawn and presented

    // The system around the app. On the thread that notices it (the main
    // thread, except FOCUS_* that the platform may report from its own).
    HookEvent<SystemState> system_state { "system.state" };

    // Input. On the main thread, one press at a time.
    // Asked first for every pad button and every key bound to an action, before
    // the actions, the focus move or the error sound: answer true to consume it
    // (a parental lock, a global shortcut, a macro). Do not push or pop a screen
    // from here: queue it with aurore::sync() instead.
    HookDecision<bool, const InputEvent&> input_filter { "input.filter" };

    // Navigation: the stack of activities. On the main thread.
    // Asked before a screen leaves the stack (popActivity): answer false to keep
    // it ("unsaved changes"); popActivity then returns false and nothing
    // happens, its callback is not called. Also asked for the dialogs, pickers
    // and menus, which are screens too: look at `from`. true or no answer lets it go.
    HookDecision<bool, const Navigation&> can_leave { "navigation.can_leave" };
    // Asked before a push, a pop or a replace animates: answer another of the
    // TransitionAnimation values to use it in place of the one asked for.
    HookDecision<TransitionAnimation, const Navigation&> transition { "navigation.transition" };

    // Focus. On the main thread.
    HookEvent<View*, View*> focus_changed { "focus.changed" }; // (old, new): the view that has the focus changed; old may be null
    // On the render thread, in the frame, timed. Asked to draw the focus
    // highlight of the focused view over the screens: draw it and answer true
    // to replace the core's, nothing or false keeps it. Same as the core's
    // (drawn over the screens, under the toasts, faded when idle).
    HookDecision<bool, View*, FrameContext*> highlight_painter { "focus.highlight", true };

    // Notices. On the main thread. Asked for every Application::notify before
    // the toast is made: answer true to take it over (a bell, a journal, a
    // grouped toast of your own); the core then shows nothing and says nothing
    // to the focus announcer. A subscriber that only wants to know answers
    // nothing and the notice goes on. The `leading` view of a notice that is taken is
    // freed by the core: copy what you need.
    HookDecision<bool, const Notice&> notice_sink { "notice.sink" };

    // Sound. On the thread that plays it (the main thread, for the core's own
    // sounds). Asked before every sound reaches the AudioPlayer, from the core's
    // views as from an app calling Application::getAudioPlayer()->play(): answer a
    // SoundChoice to play another sound or another pitch (SOUND_NONE mutes it),
    // nothing keeps it.
    HookDecision<SoundChoice, Sound, float> on_sound { "sound.on_sound" };

    // Vibrations. On the main thread. Asked before Application::playHaptic asks
    // the platform for one, from the core's controls as from the app: answer false to mute it
    // (a setting of the app's), true or nothing plays it. Not asked when the profile has none.
    HookDecision<bool, Haptic> on_haptic { "haptic.on_haptic" };

    // Decorating views. On the render thread, in the frame, timed. A view is drawn
    // between the two: `view_draw_before` fires once its transform is set and
    // before its background, shadow, border and content (draw under it: a
    // glow, a backdrop); `view_draw_after` once its content is drawn (draw over
    // it: a badge, a veil). Same nanovg state as the view's own drawing (its
    // scale, its theme, its clip), and children are drawn inside it. A view
    // that is hidden or fully transparent is not reported. With no subscriber
    // the cost is one atomic load per view; ask `view->getId()` (or its class)
    // first, as these run for every view on screen, and never change the
    // view tree from here.
    HookEvent<View*, FrameContext*> view_draw_before { "view.draw_before", true };
    HookEvent<View*, FrameContext*> view_draw_after { "view.draw_after", true };

    // Resources. On the thread that loads (the main thread for images and fonts).
    // Asked before an image or a font is read from where its path says (the
    // program's resources, a file): answer the bytes to serve it from
    // somewhere else (the SD card first, a mod, an archive, a downloaded
    // theme) or nothing to let the core read it. The answer is cached like the
    // file would have been (an image under its path). Bytes that are not an
    // image or a font are a warning and the core then reads the path.
    HookDecision<AssetBlob, const AssetRef&> resolve_asset { "asset.resolve" };
    // An image or a font could not be loaded (after resolve_asset and the
    // core's own attempt): log it, fall back, count it. Nothing is decided.
    HookEvent<const AssetRef&> asset_missing { "asset.missing" };
    // Cache. On the main thread. Asked before the texture cache frees an entry
    // nothing shows, to keep to its capacity or its memory budget (see
    // TextureCache::setCapacity, setMemoryBudget): answer false to keep it
    // (the logo of the home screen), true or nothing lets it go. The cache goes
    // on to the next entry; a kept entry that fills it up lets it grow.
    HookDecision<bool, const CacheEntryInfo&> cache_evict { "cache.evict" };

    // Translations. On the thread that asks (any). Asked first for every
    // getStr, _i18n and tr() key ("cadran/save", the file then the path in it):
    // answer the text to use it in place of the catalogs' (an app's own words,
    // a language Aurore does not ship, a string it prefers to say its way),
    // nothing lets the catalogs answer (current language, then en-US). The text
    // is used as it is for getStr, whose arguments are then still formatted
    // into it. Ask Application::getLocale() for the language.
    HookDecision<std::string, const std::string&> translate { "i18n.translate" };

    // Views. On the main thread. Asked for every view made by name:
    // an XML tag ("aurore:Button", "myapp:Card") and Application::createView().
    // Answer a new view (the app's own subclass of the core's Button, a card
    // built another way) to use it in place of the one the register would make
    // for that tag; nothing, or a null pointer, lets the register answer. Asked
    // before the register, so a tag the register does not know can be served
    // too; the core takes the view as it takes the register's. A subscriber
    // answers only the tags it knows: the first one that answers wins. Views the
    // core builds in C++ (a Dialog from `new`) are not asked: the XML tags are
    // the replaceable names.
    HookDecision<View*, const std::string&> view_factory { "view.factory" };

    // The journal is not a hook: Logger::addSink (core/logger.hpp), named and
    // filtered by level and module before the line is formatted.
};

// The core's hooks. Created on first use, alive until the program ends. The
// first call also points the hook trace at the Logger (module "hooks": Debug
// when a subscriber comes or goes, Verbose for each call, Warning for a
// subscriber that throws).
CoreHooks& hooks();

}; // namespace aurore
