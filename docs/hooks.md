# Hooks

What an app can plug into Aurore without forking it. The core's hooks live in `core/hooks.hpp`; Cadran's older ones (`ui::hooks`, [Cadran](cadran.md)) stay as they are.

## Two shapes

There are two kinds of hook and no third.

**An event** (`HookEvent<Ts...>`) tells every subscriber that something happened. Subscribers run in the order they subscribed; none of them decides anything.

**A decision** (`HookDecision<R, Args...>`) asks a question. Subscribers are asked in the order they subscribed, and the first one that returns a value gives the answer; returning `std::nullopt` passes the question on. When nobody answers (or nobody subscribed) the result is `nullopt` and the core does what it always did. A yes/no hook (a filter that consumes an input, a guard that refuses to leave a screen) is a `HookDecision<bool, …>`, read with `yes(…)`: true only when a subscriber answered true.

```cpp
#include <aurore/core/hooks.hpp>

// an event
HookEvent<int> changed("my.changed");
aurore::HookToken a = changed.subscribe([](int n) { /* … */ });
changed.fire(3);

// a decision
HookDecision<bool, const Notice&> sink("my.sink");
aurore::HookToken b = sink.subscribe([](const Notice& n) -> std::optional<bool> {
    if (n.isNoise()) return true;      // taken care of
    return std::nullopt;               // not mine: ask the next one
});
bool taken = sink.yes(notice);
```

## The token

`subscribe` returns a `HookToken`. The subscription lasts as long as the token: let it go out of scope, `reset()` it, or move another token over it, and the subscriber is unplugged. Keep the token in the object that owns the subscriber, so the two end together. `detach()` keeps the subscription for good (for a subscriber that lives as long as the program). A token is move-only and must not outlive its hook; the core's hooks, the Logger's sinks, the Profiler's counters and the inspector's panels are never destroyed, so a token kept in a global of the app may be freed at exit.

A subscriber may subscribe, unplug itself or unplug another while it is called: the question or the event runs on a copy of the list.

## A hook nobody subscribed to costs nothing

`fire` and `decide` start with one atomic load. With no subscriber they return at once: no lock, no allocation, no callback built, no log line. A hook may therefore sit on the drawing path. When building the argument costs something, ask first: `if (hook.active()) …`.

## Threads

A subscriber runs on the thread that fires the event or asks the question; the hook's own documentation says which thread that is. Hooks of the drawing path run on the render thread; subscribing and unplugging are safe from any thread.

## Errors

A subscriber that throws is skipped, and the others still run; in a decision it counts as not answering. The first failure of a hook is a warning in the log, the next ones are debug lines.

## The log

The core's hooks write to the [Logger](../library/include/aurore/core/logger.hpp), each line starting with `hooks:`:

- Debug: a subscriber added to or removed from a hook (with how many are left), a subscriber that threw again.
- Verbose: each event fired (to how many subscribers), each decision asked (answered by which subscriber, or by none). A hook nobody subscribed to writes nothing.
- Warning: the first subscriber that throws, per hook; the first frame hook that takes too long, per hook.

The lines come from a trace function, `setHookTrace`, that `aurore::hooks()` points at the Logger on first use. A hook built by an app (as in the examples above) writes to it too once `aurore::hooks()` has been called, which `Application::init()` does.

## The registry

`aurore::hooks()` (also `Application::hooks()`) returns the `CoreHooks` the library offers. Each area adds its members there as it is opened to apps, and this page lists them. The order is lifecycle and system events, then input and navigation, then the log, notices and sound, then style, resources, views, the tools (inspector and profiler) and Cadran (`ui::hooks`, below).

A hook added never changes a behaviour while no app subscribes to it: the reference screenshots and the benchmark stay as they are. A signature that has to change meaning is a `BREAKING CHANGE`. The core's hooks do not depend on Cadran (Apache 2.0); Cadran's own (GPLv3) stay in `ui::hooks`.

### Life of the app and the system

All events, no decision. Subscribe before `Application::init()` to see `app_initialized`.

| Hook | Argument | Fired |
|---|---|---|
| `app_initialized` | none | `Application::init()` succeeded, before the first frame |
| `app_exiting` | none | `Application::exit()` started; screens and views are still alive |
| `activity_pushed` | `Activity*` | added to the stack, its content view built (also for the first one and for `replaceActivity`) |
| `activity_popped` | `Activity*` | taken off the stack (after its hide animation), still alive: it is freed after the hook and the pop callback |
| `activity_shown` | `Activity*` | became the one on top: the pushed one, or the one revealed by a pop |
| `activity_hidden` | `Activity*` | stopped being the one on top: the covered one on a push, the leaving one on a pop |
| `frame_begin` | none | before a frame is drawn (not for a frame skipped by redraw on demand) |
| `frame_end` | none | after it is drawn |
| `system_state` | `SystemState` | `FOCUS_GAINED`, `FOCUS_LOST` (the platform's window focus), `SCREEN_REST_WARNING`, `SCREEN_REST_STARTED`, `SCREEN_REST_ENDED` (`Application::setScreenRest`), just before the matching `ScreenRestOptions` callback |

The activity hooks fire when the change is made, not when its animation ends, on the main thread. `replaceActivity` gives `activity_pushed`, `activity_hidden` (old), `activity_shown` (new), then `activity_popped` (old) once the new one has faded in. Screens still on the stack when the app exits are not reported as popped: `app_exiting` is the signal. The frame hooks run on the render thread and are timed (below). `system_state` runs on the thread that notices the change: the main thread for the screen rest, the platform's own for the focus.

### Input, navigation and focus

Subscribe with the types of `aurore/core/hook_types.hpp` (`InputEvent`, `Navigation`, `NavigationKind`).

| Hook | Shape | Asked or fired |
|---|---|---|
| `input_filter` | decision `bool(const InputEvent&)` | before the core acts on a pad button (`onControllerButtonPressed`: also keys bound to a button, and the repeats of a held one) and on a key bound to an action of its own (`onKeyboardPressed`). `true` consumes it: no action, no focus move, no error sound. Nothing answers, or `false`: the core goes on. |
| `can_leave` | decision `bool(const Navigation&)` | at the start of `popActivity` (`kind` is `POP`, `from` the screen leaving, `to` the one below). `false` keeps the screen: `popActivity` returns `false`, nothing animates and its callback is not called. `true` or no answer lets it go. |
| `transition` | decision `TransitionAnimation(const Navigation&)` | before `pushActivity` (`PUSH`), `popActivity` (`POP`) and `replaceActivity` (`REPLACE`, one question, not two) animate. An answer replaces the animation the caller asked for (`navigation.animation`). |
| `focus_changed` | event `(View* old, View* now)` | `Application::giveFocus` moved the focus (`old` may be null). Not fired when the view already had it. |
| `highlight_painter` | decision `bool(View*, FrameContext*)` | each frame the focus highlight is drawn (gamepad input, the focused view on the screen on top), timed like the frame hooks. Draw it and answer `true` to replace the core's; no answer keeps it. The idle fade is applied around the call, so a painter fades as the core's does. |

`InputEvent` says `kind` (`BUTTON` or `KEY`), `button` (for a button; for a key it is `_BUTTON_MAX`), `key` and `modifiers` (for a key) and `repeating`. A key mapped to a pad button (Enter is A, the arrows are the D-pad) reaches the filter as that button.

```cpp
#include <aurore/core/hook_types.hpp>

// A lock: nothing but B and START gets through while it is on
auto lock = aurore::hooks().input_filter.subscribe([&](const aurore::InputEvent& e) -> std::optional<bool>
{
    if (!locked) return std::nullopt;
    return !(e.kind == aurore::InputEvent::Kind::BUTTON && (e.button == aurore::BUTTON_B || e.button == aurore::BUTTON_START));
});

// "Unsaved changes": keep the editor on screen until it is saved
auto guard = aurore::hooks().can_leave.subscribe([&](const aurore::Navigation& n) -> std::optional<bool>
{
    if (n.from == editor && dirty) { showSavePrompt(); return false; }
    return std::nullopt;
});

// No animation while reduced motion is on
auto calm = aurore::hooks().transition.subscribe([&](const aurore::Navigation&) -> std::optional<aurore::TransitionAnimation>
{
    if (reducedMotion) return aurore::TransitionAnimation::NONE;
    return std::nullopt;
});
```

Three rules. The filter and the guard run in the middle of the core's own work: do not push or pop a screen from them, queue it with `aurore::sync()` (a guard that shows a prompt does it that way). `can_leave` is asked for every screen, so also for the dialogs, dropdowns and menus the core pops itself: look at `from` (a refused pop of a dropdown leaves it open). Touch and mouse are not filtered: they do not go through a button press (a later lot will look at them).

The log (module `hooks`, besides the lines above): Debug when the filter consumes a press (`Input consumed by the app's filter: button 5`), when `can_leave` keeps a screen (`Pop refused by the app: …`) and when `transition` changes an animation (`pop … -> …: the app replaces animation 0 by 3`); Verbose for each question asked and which subscriber answered (the registry's trace, which also covers `focus_changed` and `highlight_painter`).

### The journal, notices and sound

| Hook | Shape | Asked or fired |
|---|---|---|
| `Logger::addSink` | named sink (not in `CoreHooks`) | every log line at the sink's level, of its modules, whatever the log output's own level is |
| `notice_sink` | decision `bool(const Notice&)` | `Application::notify`, before the toast is made. `true` takes the notice over: no toast, no announcement; the `leading` view is freed by the core, and `action` (its label and what it does) is the button to offer, when there is one. No answer, or `false`: the toast is made as always. |
| `on_sound` | decision `SoundChoice(Sound, float pitch)` | before every sound reaches the player, the core's own (focus, clicks, sliders, touch) and an app's `Application::getAudioPlayer()->play()`. An answer plays that sound at that pitch instead; `SOUND_NONE` mutes it. |
| `on_haptic` | decision `bool(Haptic)` | before the device is asked for a [vibration](profiles.md#feedback-behavior), by the core's switches, sliders and long presses or the app's `Application::playHaptic()`. `false` mutes it. Not asked when the profile has no vibration. |

`Application::setAudioPlayer(player)` plays the sounds with the app's player in place of the platform's (`nullptr` brings the platform's back; the app keeps `player` alive). `Application::getAudioPlayer()` is now one object that asks `on_sound` first and then plays with whichever player is set.

**The journal.** `Logger::addSink(name, { level, modules }, callback)` is for an app's own journal (a screen, a file, a ring buffer). It returns a `HookToken`. `level` is the most verbose level the sink takes, as `Logger::setLogLevel` is for the output, but independent of it: the output can stay at Info while the journal records Verbose. `modules` limits it to lines of those modules, empty takes all. A line's module is its first word when it is lower case and followed by a colon and a space (`hooks: …`, `cache.disk: …`), after the `file:line ` that the `AURORE_LOG_*` macros add; `Logger::moduleOf` gives it. The callback receives the time, the level, the module (empty when the line has none) and the line as formatted. It runs on the thread that logs, outside the logger's lock: it may add or remove sinks, it must not log itself, and one that throws is skipped. `Logger::getSinkNames()` lists the sinks.

The level and the module are checked before a line is formatted, so `Logger::isEnabled(level, module)` says whether a line would go anywhere (to the output, or to a sink) and guards work that only the log needs. The existing `Logger::getLogEvent()` is unchanged: it still sees what reaches the output.

```cpp
// A journal that keeps Verbose lines of the sync module, while the log file stays at Info
auto journal = aurore::Logger::addSink("journal", { aurore::LogLevel::LOG_VERBOSE, { "sync" } },
    [&](aurore::Logger::TimePoint when, aurore::LogLevel level, const std::string& module, const std::string& line)
    { ring.push(when, level, line); });

if (aurore::Logger::isEnabled(aurore::LogLevel::LOG_VERBOSE, "sync"))
    aurore::Logger::verbose("sync: state {}", dumpState());

// A bell: keep every notice, and let the toast through
auto bell = aurore::hooks().notice_sink.subscribe([&](const aurore::Notice& n) -> std::optional<bool>
{
    history.push_back(n.text);
    return std::nullopt;
});

// No click sounds while the app is muted; a lower pitch for the rest
auto quiet = aurore::hooks().on_sound.subscribe([&](aurore::Sound s, float pitch) -> std::optional<aurore::SoundChoice>
{
    if (muted) return aurore::SoundChoice { aurore::SOUND_NONE, pitch };
    return aurore::SoundChoice { s, pitch * 0.9f };
});
```

The log (modules `logger`, `notice` and `sound`): Debug for each sink added or removed (`logger: sink "journal" added, up to verbose, modules sync`), a notice taken over (`notice: "…" taken over by the app, no toast`) and a sound muted or replaced; Verbose for each toast shown and each sound played (`sound: click pitch 1 played`); Info when the audio player is replaced.

### Style and drawing

| Hook | Shape | Fired |
|---|---|---|
| `view_draw_before` | event `(View*, FrameContext*)` | for each view drawn, once its scale and theme are set, before its background, shadow, border and content |
| `view_draw_after` | event `(View*, FrameContext*)` | after its content (its children included) is drawn and its clip is reset |

Both run on the render thread, in the frame, and are timed like the other frame hooks. A view that is hidden or fully transparent is not reported. Everything is drawn with the view's own nanovg state (its scale, its clip, the theme in `ctx->theme`), so a glow under a card or a badge over a cell is a few `nvg*` calls at `view->getFrame()`. They are called for every view on screen: look at `view->getId()` or its class first, and never change the view tree from there. With no subscriber they cost one atomic load per view.

```cpp
// A badge on the corner of every view that says it has news
auto badge = aurore::hooks().view_draw_after.subscribe([](aurore::View* view, aurore::FrameContext* ctx)
{
    if (view->getId() != "has_news") return;
    const aurore::Rect frame = view->getFrame();
    nvgBeginPath(ctx->vg);
    nvgCircle(ctx->vg, frame.getMaxX(), frame.getMinY(), 6);
    nvgFillColor(ctx->vg, nvgRGB(220, 40, 40));
    nvgFill(ctx->vg);
});
```

**Metrics for a subtree** is not a hook but a view's own setting: `View::setStyleOverride({ { "aurore/shadow/width", 6.0f } })`. The view and every view under it draw with those metrics over the app's (and over those of an enclosing override: they add up, the inner one winning); an empty map takes it off. A metric of kind LENGTH follows the density as it does everywhere. It changes what a view reads from the `style` it draws with, at once; what a view reads when it is made (paddings, sizes) needs the view built again. The override is rebuilt only when the app's metrics change (a theme's `[metrics]`, `addMetric`). The theme files already carry metrics (`[metrics]` in [Themes](themes.md)): the style override is the same keys for a part of the screen, with no new key and no `schema` change. Set and removed overrides are Debug lines (module `style`).

### Resources, cache and translations

| Hook | Shape | Asked or fired |
|---|---|---|
| `resolve_asset` | decision `AssetBlob(const AssetRef&)` | before an image (`Image::setImageFromFile`, `setImageFromFileAsync`, the resource images) or a font (`Application::loadFontFromFile`) is read from its path. `AssetRef` is the `kind` (`IMAGE`, `FONT`) and the `path` as the caller gave it (`@res/img/x.png` for the program's resources, a file path otherwise). An answer is the bytes (a `shared_ptr` to a vector) and replaces the read; an image is then cached under its path like a file would be, a font keeps the bytes as long as it lives. No answer lets the core read the path. Bytes that are empty, or not an image or a font, are a warning, and the core reads the path (an answer, even an empty one, ends the question: answer nothing to pass it on). |
| `asset_missing` | event `(const AssetRef&)` | an image or a font could not be loaded, after `resolve_asset` and the core's own attempt. For logging, a fallback or a count; it decides nothing. |
| `cache_evict` | decision `bool(const CacheEntryInfo&)` | before the texture cache frees an entry nothing shows, to keep to its capacity (`TextureCache::instance().setCapacity()`, 200 by default) or its memory budget (`setMemoryBudget()`). `false` keeps it (the logo of the home screen), `true` or no answer lets it go; the cache moves on to the next one, and a cache full of kept entries grows. `CacheEntryInfo` is the `key` (the image's path) and its `bytes` (0 unless the cache counts them). Not asked by `trimUnused()`, which is an explicit call to free memory. |
| `translate` | decision `std::string(const std::string& key)` | first, for every `getStr`, `_i18n` and `tr()` key (`cadran/months/1`). An answer is the text and replaces the catalogs' (an app's own wording, a language Aurore does not ship, one string said another way); `getStr` still formats its arguments into it. No answer lets the catalogs answer, the current language first, then en-US. Ask `Application::getLocale()` for the language. May run on any thread. |

```cpp
// Look on the SD card before the program's own pictures; keep the logo
auto sd = aurore::hooks().resolve_asset.subscribe([](const aurore::AssetRef& ref) -> std::optional<aurore::AssetBlob>
{
    if (ref.kind != aurore::AssetKind::IMAGE || !ref.path.starts_with("@res/img/"))
        return std::nullopt;
    auto bytes = readFile("/sd/mod/" + ref.path.substr(5));
    if (!bytes) return std::nullopt; // not on the card: the next subscriber, then the core
    return bytes;
});
auto keep = aurore::hooks().cache_evict.subscribe([](const aurore::CacheEntryInfo& e) -> std::optional<bool>
{
    if (e.key.ends_with("logo.png")) return false;
    return std::nullopt;
});
// One word of the app, said its way
auto words = aurore::hooks().translate.subscribe([](const std::string& key) -> std::optional<std::string>
{
    if (key == "cadran/months/12") return std::string("Décembre");
    return std::nullopt;
});
```

The log (modules `asset`, `cache`, `i18n`): Debug for an image or a font served by a subscriber and for the cache capacity and budget being set; Warning for bytes served that are not an image or a font; Error, as before, for an image or a font nobody could load (`asset_missing` follows); Verbose for each entry kept by `cache_evict` and each key translated by a subscriber.

### Views and factories

| Hook | Shape | Asked or fired |
|---|---|---|
| `view_factory` | decision `View*(const std::string& tag)` | for every view made by name: an XML tag (`aurore:Button`, `myapp:Card`) and `Application::createView(tag)`. An answer is a new view and replaces what the register (`registerXMLView`) would make for that tag; it is asked first, so it also serves a tag the register does not know. No answer, or a null pointer (a warning), lets the register make it. A view built from XML asks for its parts too (a Button asks for its Label). The core takes the view as it takes the register's. Main thread. |
| `ui::hooks::dialog_factory` (Cadran, GPLv3) | `aurore::Dialog*(aurore::Box* content)` | for every dialog Cadran makes (`ui::confirm`, `ui::dialog`, `ui::info`, the steppers…), through `cadran::make_dialog(content)`. Answer your own `aurore::Dialog` subclass built on `content`; Cadran dresses it (`style_dialog`) and fills in the buttons as usual. Unset, or a null answer (a warning): `aurore::Dialog`. Use `cadran::make_dialog` for a dialog of your own that should follow the factory. |

Replacing a name with `registerXMLView` still works and is global and permanent; `view_factory` is layered (the first subscriber that answers wins), tied to a token, and can look at the tag only for the views it wants. Views the core builds in C++ with `new` are not asked: the XML tags and Cadran's dialogs are the replaceable names. Toasts are not a factory: `notice_sink` takes a notice over entirely.

```cpp
// The app's own button for every XML <aurore:Button/>, and its own dialog card
class AppButton : public aurore::Button { /* … */ };
auto views = aurore::hooks().view_factory.subscribe([](const std::string& tag) -> std::optional<aurore::View*>
{
    if (tag == "aurore:Button") return new AppButton();
    return std::nullopt;
});
ui::hooks::get().dialog_factory = [](aurore::Box* content) -> aurore::Dialog* { return new AppDialog(content); };
```

The log (modules `view`, `cadran`): Verbose for each view made by a subscriber or by the register, Debug for a tag in neither, Warning for a null answer from `view_factory` or from `dialog_factory`.

### Tools: inspector panels and profiler counters

Two more named registrations, like `Logger::addSink` (not members of `CoreHooks`: they are for a build that opens the [inspector](inspector.md) or measures frames, and cost nothing otherwise). Each returns a `HookToken` and lasts as long as it.

| Registration | Shape | Called |
|---|---|---|
| `Inspector::addPanel(name, { lines }, draw)` | `void(const Inspector::PanelContext&)` | each frame the inspector is open (live or browse), on the render thread, after the selected view's details. `PanelContext` gives the nanovg context (clipped to the panel, default font at 12 points, left and top aligned), the panel's `x`, `y`, `width` and `height` (`lines` of 15 points), the view `selected`, the view with the `focus` and whether the inspector is `browsing`. The inspector draws the name above. |
| `Profiler::addCounter(name, read, unit)` | `double()` | once per frame the Profiler measures (it measures while `AURORE_PROFILE` is on, `Profiler::setEnabled(true)` or the inspector is open), at the end of the frame, on the thread of the main loop. Its `CounterSample` (`value`, `average` and `max` over the last 120 samples) is read with `Profiler::getCounters()`. |

Counters have a panel of their own in the inspector (`Counters`, drawn first, up to 6 lines), and with `AURORE_PROFILE` their averages are logged with the frame's every 120 frames. Panels share the half of the room under the tree: when they do not fit, the first one that does not and the ones after it are left out (the log says so once). Neither may change the view tree; a panel or a counter that throws is skipped for that frame.

```cpp
// A pool's state in the inspector, and its size in the profile
auto panel = aurore::Inspector::addPanel("Image pool", { 2 }, [&](const aurore::Inspector::PanelContext& c)
{
    nvgFillColor(c.vg, nvgRGB(226, 229, 236));
    nvgText(c.vg, c.x, c.y, std::format("{} loaded, {} waiting", pool.loaded(), pool.waiting()).c_str(), nullptr);
});
auto bytes = aurore::Profiler::addCounter("pool bytes", [&] { return pool.bytes() / 1048576.0; }, "MB");
```

The log (modules `inspector` and `profile`): Debug for a panel or a counter added or removed (with how many are left), the inspector enabled, disabled or changing mode, and a panel or a counter that threw again; Verbose for a panel drawn for the first time since the inspector opened and a counter's first reading; Warning for the first panel or counter that throws, and for the panels left out for lack of room (once per opening); Debug, with `AURORE_PROFILE`, a line per counter every 120 frames (last, average and maximum).

### Cadran (GPLv3)

Cadran's own hooks stay in `ui::hooks::get()` (`cadran/ui/hooks.hpp`), as the doc [Cadran](cadran.md) says, and are GPLv3 like the rest of Cadran; the core's hooks do not depend on them. A field left empty does nothing and costs one test of a `std::function` where it is read.

| Hook | Shape | Asked or fired |
|---|---|---|
| `header_painter` | decision `bool(NVGcontext*, HeaderPart, float width, float height)` | each time a part of the main screen's header is drawn: `MARK` (the mark before the title), `LANGUAGE`, `THEME`, `TEXT_SIZE` (the three shortcuts left of the bell). The origin is the part's top-left. Draw and answer `true` to replace Cadran's; `false` (or a throw) lets Cadran draw. Render thread, in the frame. `mark` still sets the logo itself; this one sets the drawing of the part. The header's pill, date and the rail are views (labels, icons, boxes), not drawings: `pill`, `rail_icons` and `screen_icons` cover them. |
| `screen_rows` | hook `void(const std::string& screen, std::vector<ScreenRow>&)` | after the rows of a list screen of Cadran's are made, before it is shown. Add, remove, change or move rows; what is left is shown. A `ScreenRow` is a `label`, an `icon`, what `open(after)` does and an `id` that names it (`QuickLine` is the same type). Aurore's screen is `"quick_settings"`, with the rows `language`, `theme`, `text_size`, `density`, then the app's `quick_lines`. `ui::apply_screen_rows(screen, rows)` and `ui::pick_rows(screen, title, rows, after)` give an app's own list the same hook. A row with no label is dropped, and so is a second row with an id already seen (warnings); a throw keeps the rows as Cadran made them (an error). Main thread. |
| `picker_factory` | decision `bool(const PickRequest&)` | first, for every `ui::pick`, `pick_grid` and `pick_marked`, so for the language, theme, palette, text size, sidebar, density and quick-settings lists too (`id`: `"language"`, `"theme"`, `"palette"`, `"text_size"`, `"rail"`, `"density"`, `"quick_settings"`; an app's own picks name theirs through `PickOptions::id`, or the `id` argument of the grid and the marked list). The request carries the kind, the title, the values, their details and icons, the marks of a marked list, the selected row and `on_pick`. Show your own list and answer `true`: call `request.on_pick(index)` when the user chooses, and the choice is saved and applied as the sheet's is. `false` (or a throw) lets Cadran show its sheet. Swatches, pictures and the search of `PickOptions` are not in the request: an app that needs them keeps Cadran's sheet for that picker. Main thread. |
| `palette_offered` | decision `bool(const aurore::ThemeInfo&)` | for each palette the picker would list (the app's own, the presets, the user's), and before switching to a palette's `counterpart`: `false` leaves it out, for an app whose looks do not all go with every palette. Default and the palette in use stay listed; the theme picker drops its Palette row when only Default is left. Main thread. |

**`Prefs::extra`** is not a hook but a field of `ui::Prefs`: a map of text to text for the app's own settings of the look (a seasonal decor, the style of a header mark…), which Cadran keeps and does not read. It is a versioned format like the others (`EXTRA_SCHEMA`, 1): the app writes `extra` and `extra_schema` with its other preferences and reads them back with `ui::load_extra(schema, values)`. A schema it knows sets `extra` with every key, those it does not know too, so a file written by a later version of the app and read by an earlier one loses nothing; no schema (a file from before) reads nothing; a newer schema reads nothing and locks `extra` (`Prefs::extra_locked`), so that `set_extra` changes nothing and the app does not write over what it could not read. `ui::extra_value(key, fallback)` and `ui::set_extra(key, value, save = true)` read and write one key (an empty value removes it; saving is `ui::hooks`' `save_prefs`). A key is 1 to 64 characters of `a-z`, `0-9`, `_`, `.`, `-` and `/`, a value at most 4096 bytes.

```cpp
// A snowflake for the theme shortcut, an extra row in the − menu after the density, the app's own language list
auto& hooks = ui::hooks::get();
hooks.header_painter = [](NVGcontext* vg, ui::hooks::HeaderPart part, float w, float h)
{
    if (part != ui::hooks::HeaderPart::THEME || ui::extra_value("decor") != "snow")
        return false;
    drawSnowflake(vg, w / 2, h / 2, h * 0.3f);
    return true;
};
hooks.screen_rows = [](const std::string& screen, std::vector<ui::hooks::ScreenRow>& rows)
{
    if (screen != "quick_settings")
        return;
    rows.push_back({ "Seasonal decor · " + ui::extra_value("decor", "off"), "sparkle", [](std::function<void()> after)
        { ui::set_extra("decor", ui::extra_value("decor") == "snow" ? "" : "snow"); after(); }, "decor" });
};
hooks.picker_factory = [](const ui::hooks::PickRequest& request)
{
    if (request.id != "language")
        return false;
    showMyLanguageList(request.values, request.selected, request.on_pick);
    return true;
};
```

The log (modules `cadran` and `prefs`): Verbose for each picker offered to the app and left to the sheet, each row of a screen after the app, each extra setting read or missing, and the first time per part that the app's painter declines; Debug for a picker shown by the app, a screen's row counts after the app (offered, added, removed), the first time per part that the app draws, and extra settings read or changed; Info when `extra` changes with no `save_prefs`; Warning for a newer schema, extra settings without a schema, a key not valid when read, a row with no label or a repeated id; Error for a hook that throws (the first time per part for the painter) and for a key or a value refused by `set_extra`.

### A frame hook that takes too long

A hook of the drawing path (`HookEvent(name, true)`; `frame_begin` and `frame_end` are) is timed when it has subscribers: the clock is read only then. When all its subscribers together take longer than the limit (2 ms by default; `aurore::setHookSlowLimit(microseconds)`, 0 turns it off) the log says `hooks: frame.begin took N us, over the L us limit`: a warning the first time per hook, debug lines after. An app that does heavy work in a frame hook sees it in the log instead of as a lost frame.

## Tests

`tests/host/hooks_tests.cpp` (the two shapes, the token, a subscriber that throws, threads, the slow frame hook; no window) and `tests/unit/hooks_tests.cpp` (the registry, what reaches the log, the activity, frame, system, input, navigation and focus hooks on the headless platform). `ctest -R hooks` runs both. The Logger's sinks (levels, modules, a sink that changes sinks or throws), `on_sound`, `setAudioPlayer` and `notice_sink` are in the second, as are `resolve_asset`, `asset_missing`, `cache_evict` and `translate`. The factories (`view_factory`, `dialog_factory`) are in the second too, and so are the Cadran ones (`Prefs::extra`, `header_painter`, `screen_rows`, `picker_factory`). The inspector's panels and the Profiler's counters are in `tests/unit/dev_tools_tests.cpp` (`ctest -R dev_tools`).
