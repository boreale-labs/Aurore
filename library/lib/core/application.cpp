// SPDX-FileCopyrightText: 2019-2020 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-FileCopyrightText: 2020 WerWolv
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <yoga/Yoga.h>
#include <yoga/event/event.h>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <aurore/core/application.hpp>
#include <aurore/core/elevation.hpp>
#include <aurore/core/font.hpp>
#include <aurore/core/font_provider.hpp>
#include <aurore/core/hook_types.hpp>
#include <aurore/core/hooks.hpp>
#include <aurore/core/hot_reload.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/inspector.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/page_transition.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/core/profiler.hpp>
#include <aurore/core/scroll_physics.hpp>
#include <aurore/core/service_failures.hpp>
#include <aurore/core/theme_decor.hpp>
#include <aurore/core/theme_image.hpp>
#include <aurore/core/thread.hpp>
#include <aurore/core/time.hpp>
#include <aurore/core/timer.hpp>
#include <aurore/core/top_screen.hpp>
#include <aurore/core/util.hpp>
#include <aurore/views/bottom_bar.hpp>
#include <aurore/views/button.hpp>
#include <aurore/views/cells/cell_bool.hpp>
#include <aurore/views/cells/cell_input.hpp>
#include <aurore/views/cells/cell_radio.hpp>
#include <aurore/views/cells/cell_selector.hpp>
#include <aurore/views/cells/cell_slider.hpp>
#include <aurore/views/debug_layer.hpp>
#include <aurore/views/dialog.hpp>
#include <aurore/views/edit_text_dialog.hpp>
#include <aurore/views/h_scrolling_frame.hpp>
#include <aurore/views/header.hpp>
#include <aurore/views/hint.hpp>
#include <aurore/views/icon_button.hpp>
#include <aurore/views/image.hpp>
#include <aurore/views/progress_spinner.hpp>
#include <aurore/views/rectangle.hpp>
#include <aurore/views/recycler.hpp>
#include <aurore/views/recycling_grid.hpp>
#include <aurore/views/sidebar.hpp>
#include <aurore/views/slider.hpp>
#include <aurore/views/tab_frame.hpp>
#include <aurore/views/widgets/account.hpp>
#include <aurore/views/widgets/battery.hpp>
#include <aurore/views/widgets/wireless.hpp>

#include <chrono>
#include <set>
#include <thread>
#include <aurore/cadran.hpp>

#define BUTTOM_REPEAT_TRIGGER 250000 // 250ms
#define BUTTON_REPEAT_DELAY 100000 // 100 ms

namespace aurore
{

// Views freed and views made by the register, counted by kind and told once a
// frame: a screen change frees and makes dozens of them (a Hints bar alone is
// 5 Hints and 10 Labels), and a line for each drowned the journal's last
// lines in a few milliseconds.
namespace
{
    struct ViewTally
    {
        std::mutex lock;
        std::map<std::string, size_t> freed;
        std::map<std::string, size_t> made;
        std::atomic<bool> dirty { false };
    };

    ViewTally& viewTally()
    {
        static ViewTally tally;
        return tally;
    }

    std::string tallyText(const std::map<std::string, size_t>& kinds)
    {
        std::string text;
        size_t total = 0;
        for (const auto& [kind, count] : kinds)
        {
            if (!text.empty())
                text += ", ";
            text += kind + " x" + std::to_string(count);
            total += count;
        }
        return std::to_string(total) + " (" + text + ")";
    }

    void flushViewTally()
    {
        ViewTally& tally = viewTally();
        if (!tally.dirty.exchange(false))
            return;
        std::map<std::string, size_t> freed, made;
        {
            std::lock_guard guard(tally.lock);
            freed.swap(tally.freed);
            made.swap(tally.made);
        }
        // The text is built only when a line would go somewhere (Logger::isEnabled)
        if (!made.empty() && Logger::isEnabled(LogLevel::LOG_VERBOSE, "view"))
            Logger::verbose("view: made by the register: {}", tallyText(made));
        if (!freed.empty() && Logger::isEnabled(LogLevel::LOG_VERBOSE))
            Logger::verbose("Application: freed this frame: {}", tallyText(freed));
    }
} // namespace

#ifdef AURORE_DEV_TOOLS
// AURORE_SETTLE_FILE: the loop's number and whether the screen is settled,
// rewritten in place on every loop ("<loop> <0|1>", fixed width, so a reader
// never meets half a line). A test driving the app from outside (a desktop
// smoke test pressing keys through X) waits for a loop after its press
// that is settled, rather than for a fixed time.
static FILE* settleFile              = nullptr;
static unsigned long long settleLoop = 0;

static void writeSettleFile()
{
    if (!settleFile)
        return;
    std::fseek(settleFile, 0, SEEK_SET);
    std::fprintf(settleFile, "%020llu %d\n", ++settleLoop, Application::isSettled() ? 1 : 0);
    std::fflush(settleFile);
}
#endif

// The app's own work Aurore cannot see (setBusyCheck)
static std::function<bool()> busyCheck;

// The screen rest (setScreenRest)
static ScreenRestOptions screenRestOptions;
static ScreenRestTimer screenRestTimer;
static bool screenRestWaitingRelease = false; // the press that woke the panel is still held
static std::atomic<int64_t> screenRestBeat { 0 }; // the last frame, in ms: the watchdog reads it
static std::atomic<bool> screenRestDark { false }; // the panel is off
static std::thread screenRestWatchdog;
static std::atomic<bool> screenRestWatchdogStop { false };
static constexpr int64_t SCREEN_REST_FREEZE_MS = 15000;

// The CPU boost (acquireCpuBoost): the platform only sees the first holder and the last release.
// Closed by exit() before the platform goes, open again at the next init().
static CpuBoostCounter cpuBoostCounter([](bool on)
    {
    Platform* p = Application::getPlatform();
    if (!p)
        return;
    // Before the call: the platform says a failure on the next line
    Logger::debug("cpu: boost {}", on ? "on" : "off");
    p->setCpuBoost(on); });
static std::atomic<bool> cpuBoostRefusalLogged { false };

static int64_t restNowMs()
{
    return (int64_t)(getCPUTimeUsec() / 1000);
}

static void stopScreenRestWatchdog()
{
    screenRestWatchdogStop = true;
    if (screenRestWatchdog.joinable())
        screenRestWatchdog.join();
}

// While the panel is off: if the frames stop (the main loop is stuck), the panel is turned back on
static void startScreenRestWatchdog(Platform* platform)
{
    stopScreenRestWatchdog();
    screenRestWatchdogStop = false;
    screenRestWatchdog     = std::thread([platform]()
        {
            while (!screenRestWatchdogStop)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                if (screenRestDark && restNowMs() - screenRestBeat > SCREEN_REST_FREEZE_MS)
                {
                    Logger::error("screen rest: the main loop has not answered for 15 s, the panel is turned back on");
                    platform->setPanelPower(true);
                    screenRestDark = false;
                }
            } });
}

// An input right now, read from the devices themselves (the frame's own input is skipped while resting)
static bool restInputHeld(Platform* platform)
{
    InputManager* im = platform->getInputManager();
    im->runloopStart();
    std::vector<RawTouchState> touches;
    RawMouseState mouse;
    ControllerState pad = {};
    im->updateTouchStates(&touches);
    im->updateMouseStates(&mouse);
    im->updateUnifiedControllerState(&pad);
    for (int i = 0; i < ControllerButton::_BUTTON_MAX; i++)
        if (pad.buttons[i])
            return true;
    for (const RawTouchState& t : touches)
        if (t.pressed)
            return true;
    return mouse.leftButton || mouse.middleButton || mouse.rightButton || mouse.scroll.x != 0 || mouse.scroll.y != 0;
}

static std::thread::id mainThreadId;

bool Application::init()
{
    mainThreadId                = std::this_thread::get_id();
    Application::inited         = false;
    Application::quitRequested  = false;
    Application::quitDeferred   = false;
    Application::platformClosed = false;

    // Init platform
    Application::platform            = Platform::createPlatform();
    Application::notificationManager = new NotificationManager();

    if (!Application::platform)
    {
        fatal("Did not find a valid platform");
        return false;
    }

    Logger::info("Using platform {}", platform->getName());

    cpuBoostRefusalLogged = false;
    cpuBoostCounter.open(); // closed by the last exit()

    // The platform's layout preset, unless the app chose one
    // (Application::usePreset); AURORE_PRESET over both
    if (!Application::presetChosen)
        if (const LayoutPreset* preset = Application::platform->getLayoutPreset())
        {
            Application::usePreset(*preset);
            Application::presetChosen = false; // the platform's: another init() asks it again
        }
    if (const char* presetEnv = environmentVariable("PRESET"))
    {
        if (std::strcmp(presetEnv, "small") == 0)
            Application::usePreset(PRESET_SMALL_SCREEN);
        else if (std::strcmp(presetEnv, "standard") == 0)
            Application::usePreset(PRESET_STANDARD);
        else
            Logger::warning("AURORE_PRESET: \"{}\" is not a preset (small or standard)", presetEnv);
    }

    // The profile: AURORE_PROFILE or --profile, the app's, the user's, the
    // default one
    for (std::string_view text : builtinProfileTexts())
        Application::registerProfile(std::string(text));
    if (const char* soundsEnv = environmentVariable("SYSTEM_SOUNDS"); soundsEnv && *soundsEnv && *soundsEnv != '0')
        Application::setSystemSounds(true);
    if (const char* profileEnv = environmentVariable("PROFILE"))
    {
        // AURORE_PROFILE=1 is the Profiler's switch (docs/environment.md), not an id: an id
        // starts with a letter
        if (std::isalpha((unsigned char)*profileEnv))
            Application::forcedProfile = profileEnv;
        else if (*profileEnv)
            Logger::debug("AURORE_PROFILE=\"{}\" is not a profile id (the Profiler's switch): not forced", profileEnv);
    }
    Application::systemAccentGeneration = 0; // a new init(): the theme starts over
    Application::refreshProfile();

    // The design size, to try a small screen's on the desktop (480x360)
    if (const char* design = environmentVariable("DESIGN_SIZE"))
    {
        unsigned width = 0, height = 0;
        char end = 0;
        if (std::sscanf(design, "%ux%u%c", &width, &height, &end) == 2 && width >= 160 && width <= 7680 && height >= 120
            && height <= 4320)
        {
            Application::ORIGINAL_WINDOW_WIDTH  = width;
            Application::ORIGINAL_WINDOW_HEIGHT = height;
        }
        else
            Logger::warning("AURORE_DESIGN_SIZE: \"{}\" is not a size such as 480x360", design);
    }
    if (Application::ORIGINAL_WINDOW_WIDTH == 0)
        Application::ORIGINAL_WINDOW_WIDTH = 1280;
    if (Application::ORIGINAL_WINDOW_HEIGHT == 0)
        Application::ORIGINAL_WINDOW_HEIGHT = 720;

    // The density, before any screen is made (comfortable, compact, dense or
    // a number)
    if (const char* densityEnv = environmentVariable("DENSITY"))
    {
        float density;
        if (parseDensity(densityEnv, &density))
            Application::setDensity(density);
        else
            Logger::warning("AURORE_DENSITY: \"{}\" is not a density", densityEnv);
    }

    // Init i18n
    loadTranslations();
    // Cadran: the preferences' language in place of the console's
    cadran::start();

    Threading::start();

    // Debugging aids, off unless asked for
#ifdef AURORE_INSPECTOR
    Inspector::setEnabled(true);
#endif
    // From the environment only in a build with AURORE_DEV_TOOLS (not a
    // release one, by default)
#ifdef AURORE_DEV_TOOLS
    if (const char* inspector = environmentVariable("INSPECTOR"))
        Inspector::setEnabled(std::strcmp(inspector, "0") != 0);
    if (const char* hotReload = environmentVariable("HOT_RELOAD"))
    {
        if (std::strcmp(hotReload, "0") != 0)
            HotReload::setEnabled(true, std::strcmp(hotReload, "1") != 0 ? hotReload : "");
    }
    if (const char* settle = environmentVariable("SETTLE_FILE"))
    {
        if (settleFile)
            std::fclose(settleFile);
        settleFile = nullptr;
        if (*settle && !(settleFile = std::fopen(settle, "w")))
            Logger::warning("Application: cannot write AURORE_SETTLE_FILE {}", settle);
    }
    // A notch or a TV's overscan seen on a desktop
    if (const char* safeAreaEnv = environmentVariable("SAFE_AREA"))
    {
        Insets insets;
        if (Insets::parse(safeAreaEnv, &insets))
            Application::setSafeAreaOverride(&insets);
        else
            Logger::warning("AURORE_SAFE_AREA: \"{}\" is not \"top,right,bottom,left\"", safeAreaEnv);
    }
#endif

#if defined(AURORE_DEV_TOOLS) && !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    const char* redrawDebugEnv = environmentVariable("REDRAW_DEBUG");
    if (redrawDebugEnv && *redrawDebugEnv && *redrawDebugEnv != '0')
        Application::setRedrawDebug(true);
#endif

    Application::inited = true;

    // The system hook follows the platform's focus events (once: init may run again in tests)
    static bool focusHooked = false;
    if (!focusHooked)
    {
        focusHooked = true;
        Application::windowFocusChangedEvent.subscribe([](bool focused)
            {
            Application::windowFocused = focused;
            Application::requestRedraw(); // a bar may fade
            Application::hooks().system_state.fire(focused ? SystemState::FOCUS_GAINED : SystemState::FOCUS_LOST); });
    }

    Logger::debug("Application initialised, telling the hooks");
    Application::hooks().app_initialized.fire();

    return true;
}

void Application::createWindow(std::string windowTitle)
{
    if (!Application::inited)
    {
        fatal("Please call aurore::Application::init() before calling aurore::Application::createWindow().");
        return;
    }

    if (VideoContext::sizeW == 0 || VideoContext::sizeH == 0)
    {
        // Create a window with a default size and position
        Application::getPlatform()->createWindow(windowTitle, ORIGINAL_WINDOW_WIDTH, ORIGINAL_WINDOW_HEIGHT);
    }
    else
    {
        // Creates a window based on the window position and size data from the last non-full-screen mode
        Application::getPlatform()->createWindow(windowTitle, VideoContext::sizeW, VideoContext::sizeH,
            VideoContext::posX, VideoContext::posY);
    }

    // The text typed comes with the key it was made of
    Application::typedText.clear();
    Application::mappedKeysDown.clear();
    Application::platform->getInputManager()->getKeyboardKeyStateChanged()->subscribe([](KeyState state)
        { Application::keyPressed(state); });

    // The safe area again, now that the window is there to convert it
    Application::updateSafeArea();

    // Load most commonly used sounds
    AudioPlayer* audioPlayer = Application::getAudioPlayer();
    for (enum Sound sound : {
             SOUND_FOCUS_CHANGE,
             SOUND_FOCUS_ERROR,
             SOUND_CLICK,
         })
        audioPlayer->load(sound);

    // Init rng
    std::srand(std::time(nullptr));

    // Init static variables
    Application::currentFocus = nullptr;
    Application::title        = windowTitle;

    // Init yoga
    Application::getYogaConfig();

    facebook::yoga::Event::subscribe([](YGNodeConstRef node, facebook::yoga::Event::Type eventType, facebook::yoga::Event::Data eventData)
        {
        View* view = (View*)YGNodeGetContext(node);

        if (!view)
            return;

        if (eventType == facebook::yoga::Event::NodeLayout)
        {
            Profiler::addViewLaidOut();
            view->onLayout();
        } });

    // Load fonts and setup fallbacks
    Application::platform->getFontLoader()->loadFonts();

    // Register built-in XML views
    Application::registerBuiltInXMLViews();

    // Cadran's look, from the first screen on
    Application::keepSystemAccent([]
        { cadran::start_window(); });

    Application::windowMaterial = WindowMaterial::NONE; // a new window has none
    Application::applyWindowMaterial();

    Application::getWindowCreationDoneEvent()->fire();
}

YGConfig* Application::getYogaConfig()
{
    // Created on first use: views can be built before the window
    static YGConfigRef config = []
    {
        YGConfigRef config = YGConfigNew();
        YGConfigSetUseWebDefaults(config, true);
        // Yoga's messages in the app's log, one line each
        YGConfigSetLogger(config, [](YGConfigConstRef, YGNodeConstRef, YGLogLevel level, const char* format, va_list args)
            {
            char message[512];
            int length = std::vsnprintf(message, sizeof(message), format, args);
            if (level == YGLogLevelError || level == YGLogLevelFatal)
                Logger::error("yoga: {}", message);
            else if (level == YGLogLevelWarn)
                Logger::warning("yoga: {}", message);
            else
                Logger::debug("yoga: {}", message);
            return length; });
        return config;
    }();
    return config;
}

bool Application::mainLoop()
{
    return Application::platform->runLoop(internalMainLoop);
}

bool Application::internalMainLoop()
{
    Application::updateFPS();
    Time currentTime            = getCPUTimeUsec();
    Application::frameDeltaTime = Application::frameStartTime == 0 || currentTime < Application::frameStartTime
        ? 0
        : currentTime - Application::frameStartTime;
    Application::frameStartTime = currentTime;
    Application::setActiveEvent(false);
    Profiler::beginFrame();

    // Main loop callback
    // The platform's close is remembered, so an exit held back (setQuitDeferred) still comes at its end
    if (!Application::platform->mainLoopIteration())
        Application::platformClosed = true;
    if (!Application::quitDeferred && (Application::platformClosed || Application::quitRequested))
    {
        Application::getWindowShouldCloseEvent()->fire();
        Application::exit();
        return false;
    }
    Profiler::endPhase(Profiler::Phase::EVENTS);

    // Services that did not start at the platform's start-up: said once, on the first frame
    static bool serviceFailuresChecked = false;
    if (!serviceFailuresChecked)
    {
        serviceFailuresChecked = true;
        Application::showServiceFailures();
    }

    // The screen rest: while the panel is dark (or its waking press is held) the frame's input is skipped
    const bool restSkipsInput = Application::screenRestFrame();

    // Mouse and touch
    if (restSkipsInput)
    {
        // nothing: read by the rest itself
        Application::typedText.clear();
    }
    else if (Application::blockInputsTokens == 0)
    {
        Application::processInput();
    }
    else
    {
        Logger::verbose("input blocked (tokens={})", Application::blockInputsTokens);
        Application::typedText.clear();
        if (!muteSounds)
            Application::getAudioPlayer()->play(Sound::SOUND_CLICK_ERROR);
    }

    Profiler::endPhase(Profiler::Phase::INPUT);

    // Animations
#ifndef SIMPLE_HIGHLIGHT
    updateHighlightAnimation();
#endif
    Ticking::updateTickings();
    // What input, animations and timers invalidated: laid out once, before the frame
    View::flushLayout();

    // Before deciding whether to draw: a theme change asks for a redraw,
    // however it was made (the seasonal preset's at a new season included)
    Theme::followCalendar();
    Application::checkThemeChanged();
    // The theme's particles moved since the last frame drawn
    bool particlesMoved = ThemeDecorations::step(Application::frameStartTime);
    Profiler::endPhase(Profiler::Phase::UPDATE);

    // Render: every frame, or with redraw on demand only when something
    // asked for it (and at least once a second, for what changes without
    // telling: a clock, a battery...)
    bool draw = true;
    if (Application::redrawOnDemand)
    {
        for (const Ticking* ticking : Ticking::runningTickings)
        {
            if (ticking->drivesRedraw())
            {
                Application::requestRedraw();
                break;
            }
        }
        draw = Application::redrawFrames > 0 || particlesMoved || Application::frameStartTime - Application::lastDrawTime >= 1000000;
    }

    if (draw)
    {
        Application::hooks().frame_begin.fire();
        Application::frame();
        Application::hooks().frame_end.fire();
        Application::lastDrawTime = Application::frameStartTime;
        Application::drawnFrames++;
        if (Application::redrawFrames > 0)
            Application::redrawFrames--;
    }
    else if (Application::redrawDebug)
    {
        Application::checkSkippedFrame();
    }

    // Run sync functions
    Threading::performSyncTasks();

    HotReload::poll();

    // Trigger RunLoop subscribers
    runLoopEvent.fire();

    // Free views deletion pool.
    // A view deletion might inserts other views to deletionPool
    // (A std::deque allocates when made: nothing is made on the frames,
    // most of them, with nothing to delete.)
    flushViewTally();
    if (!Application::deletionPool.empty())
    {
        std::deque<View*> pendingViews;
        pendingViews.swap(Application::deletionPool);

        std::deque<View*> undeletedViews;
        for (auto view : pendingViews)
        {
            if (!view->isPtrLocked())
            {
                delete view;
            }
            else
            {
                undeletedViews.push_back(view);
                if (Logger::isEnabled(LogLevel::LOG_VERBOSE))
                    aurore::Logger::verbose("Application: will delete view: {}", view->describe());
            }
        }

        for (auto view : undeletedViews)
            Application::deletionPool.push_back(view);
    }

    if (!Application::currentFocus && !Application::activitiesStack.empty())
        Application::giveFocus(Application::activitiesStack.back()->getContentView());

    Profiler::endPhase(Profiler::Phase::UPDATE);
    Profiler::endFrame(draw);

#ifdef AURORE_DEV_TOOLS
    writeSettleFile();
#endif

    // The simulated clock (the test harness) moves on its own: nothing to
    // wait for
    if (isTimeSimulated())
        return true;

    // A frame not drawn is not presented either, so nothing waits for the
    // display: the loop waits a frame's time instead (the limiter below does
    // when it is set)
    if (!draw && Application::limitedFrameTime <= 0)
        std::this_thread::sleep_for(std::chrono::microseconds(16667));

    if (Application::limitedFrameTime > 0)
    {
        // Frames start on a schedule of their own, one every limitedFrameTime:
        // sleeping what was left of each frame let the oversleeps add up (and
        // a limit of 60 gave 57 or 58). A schedule more than 4 frames late
        // (a long load) starts again from now rather than racing to catch up.
        static Time deadline = 0;
        Time now             = getCPUTimeUsec();
        if (deadline == 0 || now - deadline > 4 * Application::limitedFrameTime)
            deadline = now;
        deadline += Application::limitedFrameTime;
        if (deadline > now)
            std::this_thread::sleep_for(std::chrono::microseconds(deadline - now));
    }

    return true;
}

void Application::updateFPS()
{
    static Time start   = getCPUTimeUsec();
    static size_t index = 0;

    index++;
    // update FPS every second, from the time that really went by (the
    // frames of slightly more than a second are not a second's worth)
    Time elapsed = Application::frameStartTime - start;
    if (elapsed > 1000000)
    {
        Application::globalFPS = (size_t)((double)index * 1000000.0 / (double)elapsed + 0.5);
        start                  = Application::frameStartTime;
        index                  = 0;
    }
}

const ControllerState& Application::getControllerState()
{
    return controllerState;
}

// A stick pushed on a diagonal turns both of its axes into navigation
// buttons, and the focus then moved twice in one frame (up, then right).
// Only the direction the stick leans to most is kept, unless the other one
// also comes from the D-pad.
static void keepDominantStickDirection(ControllerState* state)
{
    const float threshold = 0.5f;
    float x               = std::max(std::fabs(state->axes[LEFT_X]), std::fabs(state->axes[RIGHT_X]));
    float y               = std::max(std::fabs(state->axes[LEFT_Y]), std::fabs(state->axes[RIGHT_Y]));
    if (x <= threshold || y <= threshold)
        return;

    if (x > y)
    {
        if (!state->buttons[BUTTON_UP])
            state->buttons[BUTTON_NAV_UP] = false;
        if (!state->buttons[BUTTON_DOWN])
            state->buttons[BUTTON_NAV_DOWN] = false;
    }
    else
    {
        if (!state->buttons[BUTTON_LEFT])
            state->buttons[BUTTON_NAV_LEFT] = false;
        if (!state->buttons[BUTTON_RIGHT])
            state->buttons[BUTTON_NAV_RIGHT] = false;
    }
}

void Application::processInput()
{
    static ControllerState oldControllerState = {};

    // Input
    std::vector<RawTouchState> rawTouch;
    RawMouseState rawMouse;

    InputManager* inputManager = Application::platform->getInputManager();
    inputManager->runloopStart();
    inputManager->updateTouchStates(&rawTouch);
    inputManager->updateMouseStates(&rawMouse);
    // Read in the window: moved to the screen's corner, the touches past
    // the screen dropped (a frame's bezel is not the screen)
    if (Application::screenFrame && Application::windowScale > 0)
    {
        float dx = Application::screenRect.getMinX() / Application::windowScale;
        float dy = Application::screenRect.getMinY() / Application::windowScale;
        rawMouse.position.x -= dx;
        rawMouse.position.y -= dy;
        for (auto it = rawTouch.begin(); it != rawTouch.end();)
        {
            it->position.x -= dx;
            it->position.y -= dy;
            bool inside = it->position.x >= 0 && it->position.y >= 0 && it->position.x < Application::contentWidth
                && it->position.y < Application::contentHeight;
            it = inside || !it->pressed ? it + 1 : rawTouch.erase(it);
        }
    }
    inputManager->updateUnifiedControllerState(&controllerState);
    keepDominantStickDirection(&controllerState);

    if (isSwapInputKeys())
    {
        bool swapKeys[ControllerButton::_BUTTON_MAX];
        for (int i = 0; i < ControllerButton::_BUTTON_MAX; i++)
            swapKeys[i] = controllerState.buttons[InputManager::mapControllerState((ControllerButton)i)];

        for (int i = 0; i < ControllerButton::_BUTTON_MAX; i++)
            controllerState.buttons[i] = swapKeys[i];
    }

    // After the swap: the keys stay as they are named
    applyKeyMap(inputManager, &controllerState);

    // Its toggle, and the whole controller while it is browsing
    if (Inspector::isEnabled())
        Inspector::processInput(inputManager, &controllerState);

    std::vector<TouchState> touchState;
    for (auto& i : rawTouch)
    {
        auto old = std::find_if(std::begin(currentTouchState), std::end(currentTouchState), [&i](const TouchState& touch)
            { return touch.fingerId == i.fingerId; });

        if (old != std::end(currentTouchState))
        {
            touchState.push_back(InputManager::computeTouchState(i, *old));
        }
        else
        {
            TouchState state;
            state.fingerId = i.fingerId;
            touchState.push_back(InputManager::computeTouchState(i, state));
        }
    }

    for (auto& i : currentTouchState)
    {
        if (i.phase == TouchPhase::NONE)
            continue;

        auto old = std::find_if(std::begin(rawTouch), std::end(rawTouch), [&i](RawTouchState touch)
            { return touch.fingerId == i.fingerId; });

        if (old == std::end(rawTouch))
        {
            touchState.push_back(InputManager::computeTouchState(RawTouchState(), i));
        }
    }

    for (auto& i : touchState)
    {
        if (i.phase == TouchPhase::NONE)
        {
            i.view = nullptr;
            break;
        }
        else if (!i.view || i.phase == TouchPhase::START)
        {
            Point position = i.position;
            Application::setInputType(InputType::TOUCH);
            Application::setDrawCoursor(false);

            // Search for first responder, which will be the root of recognition tree
            i.view = Application::viewUnder(position);
        }

        if (i.view && i.phase != TouchPhase::NONE)
        {
            Sound sound = i.view->gestureRecognizerRequest(i, MouseState(), i.view);
            float pitch = 1;
            if (sound == SOUND_TOUCH)
            {
                // Play touch sound with random pitch
                pitch = (rand() % 10) / 10.0f + 1.0f;
            }
            Application::getAudioPlayer()->play(sound, pitch);
        }
    }
    currentTouchState = touchState;
    for (auto& i : touchState)
        if (i.phase != TouchPhase::NONE)
        {
            Application::requestRedraw();
            Application::lastInputTime = getCPUTimeUsec();
        }

    MouseState mouseState = InputManager::computeMouseState(rawMouse, currentMouseState);

    if (mouseState.offset.x != 0 || mouseState.offset.y != 0 || mouseState.scroll.x != 0 || mouseState.scroll.y != 0 || mouseState.wheel.x != 0 || mouseState.wheel.y != 0 || mouseState.leftButton != TouchPhase::NONE || mouseState.middleButton != TouchPhase::NONE || mouseState.rightButton != TouchPhase::NONE)
    {
        Application::setInputType(InputType::TOUCH);
        Application::setDrawCoursor(true);
        Application::requestRedraw();
        Application::lastInputTime = getCPUTimeUsec();
    }

    // hover: styles follow the pointer when it moves (its offset is only
    // known while it is locked: the position is compared instead).
    static Point lastPointer = mouseState.position;
    if (mouseState.position.x != lastPointer.x || mouseState.position.y != lastPointer.y)
    {
        lastPointer = mouseState.position;
        Application::updateHover(mouseState.position, true);
        if (ScrollSettings::spec())
            Application::requestRedraw(); // a native scroll bar follows the pointer
    }

    if (mouseState.scroll.x == 0 && mouseState.scroll.y == 0 && mouseState.wheel.x == 0 && mouseState.wheel.y == 0 && mouseState.leftButton == TouchPhase::NONE && mouseState.middleButton == TouchPhase::NONE && mouseState.rightButton == TouchPhase::NONE)
        mouseState.view = nullptr;
    else if (mouseState.view == nullptr)
    {
        Point position = mouseState.position;

        // Search for first responder, which will be the root of recognition tree
        mouseState.view = Application::viewUnder(position);
    }
    currentMouseState = mouseState;

    if (mouseState.view)
    {
        Sound sound = mouseState.view->gestureRecognizerRequest(TouchState(), mouseState, mouseState.view);
        float pitch = 1;
        if (sound == SOUND_TOUCH)
        {
            // Play touch sound with random pitch
            pitch = (rand() % 10) / 10.0f + 1.0f;
        }
        Application::getAudioPlayer()->play(sound, pitch);
    }

    // Trigger controller events
    bool repeating = false;
    Time cpuTime   = getCPUTimeUsec();

    for (int i = 0; i < _BUTTON_MAX; i++)
    {
        if (controllerState.buttons[i])
        {
            Application::lastInputTime = cpuTime;
            repeating                  = controllerState.repeatingButtonStop[i] > 0 && cpuTime > controllerState.repeatingButtonStop[i];

            if (repeating)
                controllerState.repeatingButtonStop[i] = cpuTime + BUTTON_REPEAT_DELAY;

            if (!oldControllerState.buttons[i])
                controllerState.repeatingButtonStop[i] = cpuTime + BUTTOM_REPEAT_TRIGGER;

            if (!oldControllerState.buttons[i] || repeating)
                Application::onControllerButtonPressed((enum ControllerButton)i, repeating);
        }
        else
        {
            controllerState.repeatingButtonStop[i] = 0;
        }
    }

    // A button held (a slider moving) or just let go changes the screen
    for (int i = 0; i < _BUTTON_MAX; i++)
    {
        if (controllerState.buttons[i] || oldControllerState.buttons[i])
        {
            Application::requestRedraw();
            break;
        }
    }

    oldControllerState = controllerState;

    // Trigger keyboard events
    const bool ctrlPressed  = inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_CONTROL) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_CONTROL);
    const bool altPressed   = inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_ALT) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_ALT);
    const bool shiftPressed = inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_SHIFT) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_SHIFT);
    const bool metaPressed  = inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_SUPER) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_SUPER);
    for (size_t i = 0; i < watchedKeys.size(); i++)
    {
        auto& watchedKey    = watchedKeys[i];
        auto& oldWatchedKey = oldWatchedKeys[i];

        const AuroreKeyboardScancode scancode = watchedKey.getScancode();
        if (scancode == AURORE_KBD_KEY_UNKNOWN)
        {
            continue;
        }

        watchedKey.pressed = inputManager->getKeyboardKeyState(scancode);
        if (static_cast<bool>(watchedKey.getModifiers() & AURORE_KBD_MODIFIER_SHIFT) != shiftPressed || static_cast<bool>(watchedKey.getModifiers() & AURORE_KBD_MODIFIER_CTRL) != ctrlPressed || static_cast<bool>(watchedKey.getModifiers() & AURORE_KBD_MODIFIER_ALT) != altPressed || static_cast<bool>(watchedKey.getModifiers() & AURORE_KBD_MODIFIER_META) != metaPressed)
        {
            // If the key is pressed but the modifiers are not, unpressed it
            watchedKey.pressed = false;
        }

        if (watchedKey.pressed)
        {
            Application::requestRedraw();
            repeating = watchedKey.repeatingStop > 0 && cpuTime > watchedKey.repeatingStop;

            if (repeating)
                watchedKey.repeatingStop = cpuTime + BUTTON_REPEAT_DELAY;

            if (!oldWatchedKey.pressed)
                watchedKey.repeatingStop = cpuTime + BUTTOM_REPEAT_TRIGGER;

            if (!oldWatchedKey.pressed || repeating)
                onKeyboardPressed(watchedKey.key, repeating);
        }
        else
        {
            watchedKey.repeatingStop = 0;
        }

        oldWatchedKeys[i] = watchedKeys[i];
    }

    Application::processTypedText();
}

void Application::keyPressed(const KeyState& state)
{
    if (!state.pressed)
        return;
    // The locks are in the platforms' modifiers too
    Application::lastKey = AuroreKeyCombination(state.key, state.mods & (AURORE_KBD_MODIFIER_SHIFT | AURORE_KBD_MODIFIER_CTRL | AURORE_KBD_MODIFIER_ALT | AURORE_KBD_MODIFIER_META));
    // No platform makes a character of it
    if (state.key == AURORE_KBD_KEY_BACKSPACE && !Application::lastKey.mod)
        Application::typeText("\b");
}

void Application::typeText(const std::string& text)
{
    if (!text.empty())
        Application::typedText.push_back({ text, Application::lastKey });
}

TypeAheadTarget* Application::typeAheadTarget()
{
    if (!Application::currentFocus || Application::activitiesStack.empty() || Application::isInputBlocks())
        return nullptr;
    if (dynamic_cast<EditTextDialog*>(Application::activitiesStack.back()->getContentView()))
        return nullptr;
    for (View* view = Application::currentFocus; view; view = view->hasParent() ? view->getParent() : nullptr)
        if (auto* target = dynamic_cast<TypeAheadTarget*>(view))
            return target->takesTyping() ? target : nullptr;
    return nullptr;
}

bool Application::isKeyTyped(AuroreKeyCombination key, ControllerButton button)
{
    TypeAheadTarget* target = Application::typeAheadTarget();
    if (!target)
        return false;
    if (key.code == AURORE_KBD_KEY_BACKSPACE)
        return target->erasesTyping();
    if (target->isTyping() || target->ownsLetters())
        return true;
    // The first letter of a search: the button, if it does something here
    for (View* view = Application::currentFocus; view; view = view->hasParent() ? view->getParent() : nullptr)
        for (const auto& action : view->getActions())
            if (action && action->getType() == ACTION_GAMEPAD && action->getButton() == button && action->isAvailable())
                return false;
    return true;
}

// What was typed since the last frame, for the list around the focus
void Application::processTypedText()
{
    if (Application::typedText.empty())
        return;
    const std::vector<TypedText> pending = std::move(Application::typedText);
    Application::typedText.clear();

    for (const TypedText& typed : pending)
    {
        TypeAheadTarget* target = Application::typeAheadTarget();
        if (!target)
            return;
        const bool erase = typed.text == "\b";
        if (erase ? !target->erasesTyping() : (unsigned char)typed.text[0] < 0x20 || typed.text[0] == 0x7F)
            continue;
        if (typed.text == " " && !target->isTyping())
            continue; // no line starts with one, and it may be the app's key
        auto watched = Application::watchedKeysMap.find((int)typed.key);
        if (watched != Application::watchedKeysMap.end() && watched->second > 0)
            continue;
        // A key that stands for a button is one or the other until it is released
        auto held   = Application::mappedKeysDown.find((int)typed.key);
        auto mapped = std::find_if(Application::keyMap.begin(), Application::keyMap.end(), [&typed](const auto& entry)
            { return (int)entry.first == (int)typed.key; });
        if (held != Application::mappedKeysDown.end() ? !held->second : mapped != Application::keyMap.end() && !Application::isKeyTyped(mapped->first, mapped->second))
            continue;

        // The focus shows where it goes, as with the arrows
        Application::setInputType(InputType::GAMEPAD);
        Application::lastInputTime = getCPUTimeUsec();
        Application::requestRedraw();
        if (target->typed(typed.text))
            Application::getAudioPlayer()->play(SOUND_FOCUS_CHANGE);
    }
}

void Application::addToWatchedKeys(const AuroreKeyCombination key)
{
    if (key.code == AURORE_KBD_KEY_UNKNOWN)
        return;
    if (!watchedKeysMap.contains(key) || watchedKeysMap[key] <= 0)
    {
        watchedKeysMap[key] = 0;
        watchedKeys.emplace_back(key);
        oldWatchedKeys.emplace_back(key);
    }
    watchedKeysMap[key] = watchedKeysMap[key] + 1;
}

void Application::removeWatchedKeys(const AuroreKeyCombination key)
{
    if (key.code == AURORE_KBD_KEY_UNKNOWN)
        return;
    if (!watchedKeysMap.contains(key) || watchedKeysMap[key] <= 0)
    {
        // Key is not watched, nothing to do
        return;
    }
    watchedKeysMap[key] = watchedKeysMap[key] - 1;
    if (watchedKeysMap[key] > 0)
    {
        // Key is still watched, nothing to do
        return;
    }

    // Key is not watched anymore, remove it from the lists
    for (auto it = watchedKeys.begin(); it != watchedKeys.end(); ++it)
    {
        if (it->key == key)
        {
            watchedKeys.erase(it);
            break;
        }
    }
    for (auto it = oldWatchedKeys.begin(); it != oldWatchedKeys.end(); ++it)
    {
        if (it->key == key)
        {
            oldWatchedKeys.erase(it);
            break;
        }
    }
}

Platform* Application::getPlatform()
{
    return Application::platform;
}

// What Application::getAudioPlayer() gives: asks the on_sound hook, then
// plays with the app's player or the platform's
class HookedAudioPlayer : public AudioPlayer
{
  public:
    bool load(enum Sound sound) override
    {
        AudioPlayer* target = this->target();
        return target && target->load(sound);
    }

    bool play(enum Sound sound, float pitch = 1) override
    {
        if (Application::getSoundSource() == Application::SoundSource::NONE)
        {
            Logger::verbose("sound: {} not played, the profile \"{}\" asks for none", toString(sound), Application::getProfileId());
            return false;
        }

        auto& hook = Application::hooks().on_sound;
        if (hook.active())
        {
            if (std::optional<SoundChoice> choice = hook.decide(sound, pitch))
            {
                if (choice->sound == SOUND_NONE)
                {
                    Logger::debug("sound: {} muted by the app", toString(sound));
                    return false;
                }
                if (choice->sound != sound || choice->pitch != pitch)
                    Logger::debug("sound: {} (pitch {}) replaced by the app with {} (pitch {})", toString(sound), pitch, toString(choice->sound), choice->pitch);
                sound = choice->sound;
                pitch = choice->pitch;
            }
        }

        AudioPlayer* target = this->target();
        if (!target)
        {
            Logger::verbose("sound: {} not played, no player yet", toString(sound));
            return false;
        }
        const bool played = target->play(sound, pitch);
        if (played)
            Logger::verbose("sound: {} pitch {} played", toString(sound), pitch);
        else
        {
            // Each press asks the same sounds: the first refusal of each is
            // told, then every 100th with its count (a lasting refusal is
            // one line, not a line per focus move).
            const size_t refused = ++notPlayed[static_cast<int>(sound)];
            if (refused == 1 || refused % 100 == 0)
                Logger::verbose("sound: {} pitch {} not played by the player ({} time(s) so far)", toString(sound), pitch, refused);
        }
        return played;
    }

  private:
    std::map<int, size_t> notPlayed;

    AudioPlayer* target()
    {
        if (Application::getSoundSource() == Application::SoundSource::PACK)
            return Application::soundPack;
        if (Application::audioPlayerOverride)
            return Application::audioPlayerOverride;
        if (AudioPlayer* system = Application::systemSoundPlayer())
            return system;
        return Application::platform ? Application::platform->getAudioPlayer() : nullptr;
    }
};

AudioPlayer* Application::getAudioPlayer()
{
    static HookedAudioPlayer player;
    return &player;
}

void Application::setAudioPlayer(AudioPlayer* player)
{
    Application::audioPlayerOverride = player;
    if (!player)
    {
        Logger::info("sound: the platform's audio player is back");
        return;
    }
    Logger::info("sound: the app's audio player replaces the platform's");

    // Once the app is up the common sounds are loaded already, on the old player
    if (Application::platform)
        for (enum Sound sound : { SOUND_FOCUS_CHANGE, SOUND_FOCUS_ERROR, SOUND_CLICK })
            player->load(sound);
}

void Application::quit()
{
    if (Application::quitDeferred)
        Logger::info("quit: asked while held back, it follows the hold");
    Application::quitRequested = true;
}

void Application::setQuitDeferred(bool deferred)
{
    if (Application::quitDeferred == deferred)
        return;
    Application::quitDeferred = deferred;
    Logger::info("quit: {}{}", deferred ? "held back" : "released", !deferred && (Application::quitRequested || Application::platformClosed) ? ", the exit follows" : "");
}

bool Application::isQuitDeferred()
{
    return Application::quitDeferred;
}

void Application::navigate(FocusDirection direction, bool repeating)
{
    // Dismiss if repeating the same
    if (repeating && Application::repetitionOldFocus == Application::currentFocus)
        return;

    Application::repetitionOldFocus = Application::currentFocus;

    // Dismiss navigation if input type was changed
    if (Application::setInputType(InputType::GAMEPAD))
        return;

    View* currentFocus = Application::currentFocus;

    // Do nothing if there is no current focus
    if (!currentFocus)
        return;

    View* nextFocus = nullptr;

    // Handle custom navigation routes
    // By View ptr
    if (currentFocus->hasCustomNavigationRouteByPtr(direction))
    {
        nextFocus = currentFocus->getCustomNavigationRoutePtr(direction);

        if (!nextFocus)
            Logger::warning("Tried to follow a navigation route that leads to a nullptr view! (from=\"{}\", direction={})", currentFocus->describe(), std::to_underlying(direction));
    }
    // By ID
    else if (currentFocus->hasCustomNavigationRouteById(direction))
    {
        std::string id = currentFocus->getCustomNavigationRouteId(direction);
        nextFocus      = currentFocus->getNearestView(id);

        if (!nextFocus)
            Logger::warning("Tried to follow a navigation route that leads to an unknown view ID! (from=\"{}\", direction={}, targetId=\"{}\")", currentFocus->describe(), std::to_underlying(direction), id);
    }
    // Do nothing if current focus doesn't have a parent
    // (in which case there is nothing to traverse)
    else if (currentFocus->hasParent())
    {
        // Get next view to focus by traversing the views tree upwards
        nextFocus = currentFocus->getNextFocus(direction, currentFocus);
    }

    // No view to focus at the end of the traversal: wiggle and return
    if (!nextFocus)
    {
        Application::getAudioPlayer()->play(SOUND_FOCUS_ERROR);
        Application::currentFocus->shakeHighlight(direction);
        return;
    }

    // If new focus not the same as now, play sound and give it focus
    if (nextFocus->getDefaultFocus() && Application::getCurrentFocus() != nextFocus->getDefaultFocus() && nextFocus->getVisibility() == Visibility::VISIBLE)
    {
        enum Sound focusSound = nextFocus->getFocusSound();
        Application::getAudioPlayer()->play(focusSound);
        Application::giveFocus(nextFocus);
    }
    else
    {
        Application::currentFocus->shakeHighlight(direction);
    }
}

void Application::onControllerButtonPressed(enum ControllerButton button, bool repeating)
{
    // The app's filter first
    if (Application::hooks().input_filter.active())
    {
        InputEvent event;
        event.kind      = InputEvent::Kind::BUTTON;
        event.button    = button;
        event.repeating = repeating;
        if (Application::hooks().input_filter.yes(event))
        {
            Logger::debug("Input consumed by the app's filter: {}", toString(event));
            return;
        }
    }

    // Actions
    if (Application::handleAction(ACTION_GAMEPAD, button, repeating))
        return;

    // Navigation
    // Only navigate if the button hasn't been consumed by an action
    // (allows overriding DPAD buttons using actions)
    switch (button)
    {
        case BUTTON_NAV_DOWN:
            Application::navigate(FocusDirection::DOWN, repeating);
            return;
        case BUTTON_NAV_UP:
            Application::navigate(FocusDirection::UP, repeating);
            return;
        case BUTTON_NAV_LEFT:
            Application::navigate(FocusDirection::LEFT, repeating);
            return;
        case BUTTON_NAV_RIGHT:
            Application::navigate(FocusDirection::RIGHT, repeating);
            return;
        default:
            break;
    }

    // Only play the error sound if no action applied
    Logger::debug("input: button {} pressed, no action applied: error sound", static_cast<int>(button));
    Application::getAudioPlayer()->play(SOUND_CLICK_ERROR);
}

void Application::onKeyboardPressed(AuroreKeyCombination key, bool repeating)
{
    if (Application::hooks().input_filter.active())
    {
        InputEvent event;
        event.kind      = InputEvent::Kind::KEY;
        event.key       = key.code;
        event.modifiers = key.mod;
        event.repeating = repeating;
        if (Application::hooks().input_filter.yes(event))
        {
            Logger::debug("Input consumed by the app's filter: {}", toString(event));
            return;
        }
    }
    Application::handleAction(ACTION_KEYBOARD, key, repeating);
}

bool Application::setInputType(InputType type)
{
    if (type == Application::inputType)
        return false;

    Application::inputType = type;
    globalInputTypeChangeEvent.fire(type);

    if (type == InputType::GAMEPAD)
    {
        Application::setDrawCoursor(false);
        if (Application::currentFocus)
            Application::currentFocus->onFocusGained();
    }

    return true;
}

View* Application::getCurrentFocus()
{
    return Application::currentFocus;
}

void Application::setAutomaticDeactivation(bool value)
{
    Application::deactivatedBehavior = value;
}

bool Application::getAutomaticDeactivation()
{
    return Application::deactivatedBehavior;
}

bool Application::hasActiveEvent()
{
#ifdef __SWITCH__
    // Switch does not support waiting for events
    return true;
#else
    if (!Application::deactivatedBehavior || activeEvent || Application::frameStartTime - lastActiveTime < Application::deactivatedTime)
        return true;
    // The theme's particles, until they stop on their own after a while
    if (ThemeDecorations::particlesRunning())
        return true;
    // An animation under way (not a timer that never ends, a clock) keeps
    // the frames coming: idle, it was drawn at the idle rate, in jerks.
    for (Ticking* ticking : Ticking::runningTickings)
        if (dynamic_cast<FiniteTicking*>(ticking))
            return true;
    return false;
#endif
}

void Application::setRedrawOnDemand(bool enabled)
{
    Application::redrawOnDemand = enabled;
    Application::requestRedraw();
}

bool Application::isRedrawOnDemand()
{
    return Application::redrawOnDemand;
}

void Application::requestRedraw()
{
    // This frame if it is not drawn yet, and the next one, for a change made
    // after this frame's drawing
    Application::redrawFrames = 2;
}

uint64_t Application::getDrawnFrameCount()
{
    return Application::drawnFrames;
}

void Application::setActiveEvent(bool value)
{
    if (value)
        Application::requestRedraw();

#ifndef __SWITCH__
    Application::activeEvent = value;
    if (value)
    {
        lastActiveTime = getCPUTimeUsec();
    }
#endif
}

void Application::setDeactivatedTime(int millisecond)
{
    Application::deactivatedTime = millisecond * 1000;
}

void Application::setDeactivatedFPS(int value)
{
    Application::deactivatedFPS = value;
}

int Application::getDeactivatedFPS()
{
    return Application::deactivatedFPS;
}

double Application::getDeactivatedFrameTime()
{
    return 1.0 / Application::deactivatedFPS;
}

bool Application::handleAction(const ActionType type, const int button, const bool repeating)
{
    // Dismiss if input type was changed
    if (type == ACTION_GAMEPAD && button == BUTTON_A && setInputType(InputType::GAMEPAD))
        return false;

    if (Application::activitiesStack.empty())
        return false;

    View* hintParent = Application::currentFocus;
    std::set<int> consumedButtons;

    if (!hintParent)
        hintParent = Application::activitiesStack[Application::activitiesStack.size() - 1]->getContentView();

    while (hintParent)
    {
        // A copy: a listener may register or remove actions of this very view,
        // which would move or free the list being walked
        const std::vector<std::shared_ptr<Action>> actions = hintParent->getActions();
        for (const auto& action : actions)
        {
            if (!action || action->getType() != type)
                continue;

            if (action->getButton() != button)
                continue;

            if (consumedButtons.find(action->getButton()) != consumedButtons.end())
                continue;

            if (action->isAvailable() && (!repeating || action->isAllowRepeating()))
            {
                // Kept before the call: the listener may remove the action
                const auto listener = action->getActionListener();
                const auto sound    = action->getSound();
                if (listener(hintParent))
                {
                    setInputType(InputType::GAMEPAD);
                    if (type == ACTION_GAMEPAD && button == BUTTON_A)
                        hintParent->playClickAnimation();

                    getAudioPlayer()->play(sound);

                    consumedButtons.insert(action->getButton());
                }
            }
        }

        hintParent = hintParent->getParent();
    }

    return !consumedButtons.empty();
}

void Application::frame(bool present)
{
    VideoContext* videoContext = Application::platform->getVideoContext();

    const bool inspect = Inspector::isOpen();
    if (inspect)
        Inspector::beginFrame();

    // Frame context
    FrameContext frameContext = FrameContext();

    frameContext.pixelRatio = (float)Application::windowWidth / (float)Application::windowHeight;
    frameContext.vg         = Application::getNVGContext();
    frameContext.fontStash  = &Application::fontStash;
    frameContext.theme      = Application::getTheme();

    // Begin frame and clear
    videoContext->beginFrame();
    // Empty where the system draws its material, tinted (premultiplied) over a bare blur
    NVGcolor ground = Application::getTheme().getColor("aurore/clear");
    if (WindowMaterial material = Application::getWindowMaterial(); material != WindowMaterial::NONE)
    {
        const float tint = windowMaterialTint(material, Application::getStyle()["aurore/window/tint_opacity"]);
        ground           = nvgRGBAf(ground.r * tint, ground.g * tint, ground.b * tint, tint);
    }
    videoContext->clear(ground);
    float scaleFactor = videoContext->getScaleFactor();

    nvgBeginFrame(frameContext.vg, Application::framebufferWidth, Application::framebufferHeight, scaleFactor);
    if (Application::screenFrame)
        nvgTranslate(frameContext.vg, Application::screenRect.getMinX(), Application::screenRect.getMinY());
    nvgScale(frameContext.vg, Application::windowScale, Application::windowScale);
    Application::drawThemeBackgroundImage(frameContext.vg, 0, 0, Application::contentWidth, Application::contentHeight);
    ThemeDecorations::drawStrips(frameContext.vg, 0, 0, Application::contentWidth, Application::contentHeight);
    ThemeDecorations::drawParticles(frameContext.vg, ParticleLayer::BACK, Application::contentWidth, Application::contentHeight);

    // An app's own drawing under the screens, then the hints' frames of
    // this frame gathered anew as they are drawn
    nvgSave(frameContext.vg);
    Application::underlayDrawEvent.fire(frameContext.vg);
    nvgRestore(frameContext.vg);
    clearDrawnHintFrames();

    // Kept from frame to frame: no allocation once it is large enough
    static std::vector<View*> viewsToDraw;
    viewsToDraw.clear();

    // Draw all activities in the stack
    // until we find one that's not translucent
    for (size_t i = 0; i < Application::activitiesStack.size(); i++)
    {
        Activity* activity = Application::activitiesStack[Application::activitiesStack.size() - 1 - i];

        View* view = activity->getContentView();
        if (view)
            viewsToDraw.push_back(view);

        if (!activity->isTranslucent())
            break;
    }

    for (size_t i = 0; i < viewsToDraw.size(); i++)
    {
        View* view = viewsToDraw[viewsToDraw.size() - 1 - i];
        PageTransition::drawUnder(&frameContext, view);
        view->frame(&frameContext);
    }

    // Only a focus on the activity on top is highlighted: one pushed with
    // nothing focusable yet (its content still coming) would otherwise show
    // the screen below's highlight floating over it
    if (currentFocus && Application::getInputType() != InputType::TOUCH
        && (activitiesStack.empty() || currentFocus->getParentActivity() == activitiesStack.back()))
    {
        // The app may draw it in place of the core
        auto drawFocus = [&]
        {
            if (!Application::hooks().highlight_painter.yes(currentFocus, &frameContext))
                currentFocus->frameHighlight(&frameContext);
        };
        if (!Application::highlightIdleFade)
        {
            drawFocus();
        }
        else
        {
            float idle           = (float)(getCPUTimeUsec() - Application::lastInputTime) / 1000.0f;
            float highlightAlpha = idle < 800.0f ? 1.0f : std::max(0.0f, 1.0f - (idle - 800.0f) / 400.0f);
            if (idle < 1200.0f)
                Application::requestRedraw(); // until faded out
            if (highlightAlpha > 0.0f)
            {
                nvgSave(frameContext.vg);
                nvgGlobalAlpha(frameContext.vg, highlightAlpha);
                drawFocus();
                nvgRestore(frameContext.vg);
            }
        }
    }

    // The theme's particles in front of the screens, under the toasts
    ThemeDecorations::drawParticles(frameContext.vg, ParticleLayer::FRONT, Application::contentWidth, Application::contentHeight);

    // An app's own drawing over the screens, under the toasts
    nvgSave(frameContext.vg);
    Application::overlayDrawEvent.fire(frameContext.vg);
    nvgRestore(frameContext.vg);

    // Notifications
    Application::notificationManager->frame(&frameContext);

    if (isDrawCursor())
    {
        getPlatform()->getInputManager()->drawCursor(frameContext.vg);
    }

    if (debuggingViewEnabled)
    {
        if (!debugLayer)
            debugLayer = new DebugLayer();

        debugLayer->frame(&frameContext);
    }

    // A frame drawn only to be compared (checkSkippedFrame) is not profiled
    if (present && Profiler::isMeasuring())
    {
        int draws = 0, fill = 0, stroke = 0, text = 0;
        nvgDebugGetStats(frameContext.vg, &draws, &fill, &stroke, &text);
        Profiler::setDrawStats(draws, fill + stroke + text);
        Profiler::endPhase(Profiler::Phase::DRAW);
    }

    if (inspect)
    {
        Inspector::draw(&frameContext);
        if (present)
            Profiler::endPhase(Profiler::Phase::INSPECTOR);
    }

    // End frame
    nvgResetTransform(Application::getNVGContext()); // scale
    // The frame around the screen, over what the app drew past it
    if (Application::screenFrame)
    {
        nvgResetScissor(frameContext.vg);
        nvgGlobalAlpha(frameContext.vg, 1.0f);
        Application::screenFrame->draw(frameContext.vg, (float)Application::framebufferWidth,
            (float)Application::framebufferHeight, Application::screenRect);
    }
    nvgEndFrame(Application::getNVGContext());

    // The top screen, its own target: its own nanovg frame
    if (TopScreen::isAvailable() && videoContext->beginTopScreen(frameContext.theme["aurore/clear"]))
    {
        nvgBeginFrame(frameContext.vg, (float)TopScreen::getWidth(), (float)TopScreen::getHeight(), 1.0f);
        TopScreen::draw(frameContext.vg, Rect(0, 0, (float)TopScreen::getWidth(), (float)TopScreen::getHeight()));
        nvgEndFrame(frameContext.vg);
    }

    if (!present)
        return;
    Profiler::endPhase(Profiler::Phase::FLUSH);

    if (Application::redrawDebug)
        videoContext->readPixels(&Application::presentedPixels, &Application::presentedWidth, &Application::presentedHeight);

    videoContext->endFrame();
    Profiler::endPhase(Profiler::Phase::SWAP);
    (void)postFrameEvent.fire(); // nothing to do when nobody listens
}

// The views drawn over `area` with nothing of theirs drawn over it: the
// deepest ones (a label rather than the list it is in)
static void collectViewsIn(View* view, const Rect& area, std::vector<View*>* found)
{
    if (!view || view->getVisibility() != Visibility::VISIBLE)
        return;
    Rect frame = view->getFrame();
    if (frame.getMaxX() <= area.getMinX() || frame.getMinX() >= area.getMaxX() || frame.getMaxY() <= area.getMinY() || frame.getMinY() >= area.getMaxY())
        return;
    size_t before = found->size();
    if (auto* box = dynamic_cast<Box*>(view))
        for (View* child : box->getChildren())
            collectViewsIn(child, area, found);
    if (found->size() == before)
        found->push_back(view);
}

void Application::checkSkippedFrame()
{
    if (Application::presentedPixels.empty())
        return;

    // Drawn as it would be: what draw() asks for while at it is not this
    // frame's business
    int redrawFramesBefore = Application::redrawFrames;
    Application::frame(false);
    Application::redrawFrames = redrawFramesBefore;

    std::vector<unsigned char> pixels;
    int width = 0, height = 0;
    bool read = Application::platform->getVideoContext()->readPixels(&pixels, &width, &height);
    if (!read || width != Application::presentedWidth || height != Application::presentedHeight)
        return;

    int minX = width, minY = height, maxX = -1, maxY = -1;
    size_t differing = 0;
    for (int y = 0; y < height; y++)
    {
        const unsigned char* a = pixels.data() + (size_t)y * width * 4;
        const unsigned char* b = Application::presentedPixels.data() + (size_t)y * width * 4;
        for (int x = 0; x < width; x++, a += 4, b += 4)
        {
            if (std::abs(a[0] - b[0]) > 2 || std::abs(a[1] - b[1]) > 2 || std::abs(a[2] - b[2]) > 2)
            {
                differing++;
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (differing == 0)
        return;

    float scale = Application::windowScale > 0 ? Application::windowScale : 1.0f;
    // In the screen's units (a frame puts the screen past the window's corner)
    float offsetX = Application::screenRect.getMinX();
    float offsetY = Application::screenRect.getMinY();
    Rect area((minX - offsetX) / scale, (minY - offsetY) / scale, (maxX + 1 - minX) / scale, (maxY + 1 - minY) / scale);
    Application::missedRedraws++;
    bool sameArea = Application::missedRedrawArea.getMinX() == area.getMinX() && Application::missedRedrawArea.getMinY() == area.getMinY()
        && Application::missedRedrawArea.getWidth() == area.getWidth() && Application::missedRedrawArea.getHeight() == area.getHeight();
    Application::missedRedrawArea = area;
    if (sameArea)
        return;

    std::vector<View*> views;
    for (size_t i = Application::activitiesStack.size(); i > 0; i--)
    {
        Activity* activity = Application::activitiesStack[i - 1];
        collectViewsIn(activity->getContentView(), area, &views);
        if (!activity->isTranslucent())
            break;
    }
    // The smallest first: the most likely to have changed on its own
    std::stable_sort(views.begin(), views.end(), [](View* a, View* b)
        { return a->getWidth() * a->getHeight() < b->getWidth() * b->getHeight(); });
    std::string described;
    if (Application::currentFocus)
    {
        Rect focus = Application::currentFocus->getFrame();
        if (focus.getMaxX() > area.getMinX() && focus.getMinX() < area.getMaxX() && focus.getMaxY() > area.getMinY() && focus.getMinY() < area.getMaxY())
            described = "the focused " + Application::currentFocus->describe() + " (its highlight?), ";
    }
    for (size_t i = 0; i < views.size() && i < 4; i++)
        described += (i ? ", " : "") + views[i]->describe();
    if (views.size() > 4)
        described += std::format(" and {} more", views.size() - 4);
    Logger::warning("redraw debug: a skipped frame differs from the last one presented ({} pixels in {:.0f},{:.0f} {:.0f}x{:.0f}): no redraw asked for {}",
        differing, area.getMinX(), area.getMinY(), area.getWidth(), area.getHeight(), described.empty() ? "?" : described);
}

void Application::setRedrawDebug(bool enabled)
{
    Application::redrawDebug = enabled;
    Application::presentedPixels.clear();
    Application::requestRedraw();
}

bool Application::isRedrawDebug()
{
    return Application::redrawDebug;
}

uint64_t Application::getMissedRedrawCount()
{
    return Application::missedRedraws;
}

Rect Application::missedRedrawArea;

Rect Application::getLastMissedRedrawArea()
{
    return Application::missedRedrawArea;
}

void Application::exit()
{

    exitEvent.fire();
    Logger::info("Exiting...");
    Application::hooks().app_exiting.fire();

    // The panel never stays dark after the app
    stopScreenRestWatchdog();
    if (screenRestTimer.phase() == ScreenRestPhase::REST && platform)
        platform->setPanelPower(true);

    // The CPU back to normal, whoever still holds the boost, and nobody raises it again: a task
    // still running would let go after the platform is gone, and leave the CPU raised
    cpuBoostCounter.close();

    // The async thread first: a task still running must not reach views
    // or textures freed below
    Logger::verbose("Exiting: stopping the task threads");
    Threading::stop();

    // What the stopped threads queued for the next frame (or a delay still
    // waiting) must not run on the views freed below, nor outlive the
    // graphics context: dropped now
    size_t dropped = Threading::discardPending();
    if (dropped > 0)
        Logger::info("Exiting: dropped {} task(s) queued for a frame that will not come", dropped);

    Application::clear();

    // Free views deletion pool
    while (!Application::deletionPool.empty())
    {
        std::deque<View*> pendingViews;
        pendingViews.swap(Application::deletionPool);

        for (auto view : pendingViews)
            delete view;
    }

    // Views deleted above may have queued tasks of their own
    Threading::discardPending();

    exitDoneEvent.fire();

    // The theme's pictures, while their context is there
    Application::themeBackground.reset();
    Application::themeBackgroundLoading.reset();
    Application::themeBackgroundSpec = ThemeBackground();
    ThemeDecorations::reset();
    ThemeImages::releaseAll();

    delete Application::notificationManager;
    delete Application::platform;
    Application::platform = nullptr;
}

void Application::setInspectorEnabled(bool enabled)
{
    Inspector::setEnabled(enabled);
}

bool Application::isInspectorEnabled()
{
    return Inspector::isEnabled();
}

void Application::setHotReload(bool enabled, const std::string& resourcesDir)
{
    HotReload::setEnabled(enabled, resourcesDir);
}

bool Application::isHotReload()
{
    return HotReload::isEnabled();
}

// The positions of a view and its parents in their parents' children, from
// the root down: where to find its like in the same tree made again
static std::vector<size_t> pathInTree(View* root, View* view)
{
    std::vector<size_t> path;
    while (view && view != root)
    {
        Box* parent = view->hasParent() ? view->getParent() : nullptr;
        if (!parent)
            return {};
        auto& children = parent->getChildren();
        auto it        = std::find(children.begin(), children.end(), view);
        if (it == children.end())
            return {};
        path.insert(path.begin(), (size_t)(it - children.begin()));
        view = parent;
    }
    if (view != root)
        return {};
    return path;
}

static View* viewAtPath(View* root, const std::vector<size_t>& path)
{
    View* view = root;
    for (size_t index : path)
    {
        Box* box = dynamic_cast<Box*>(view);
        if (!box || index >= box->getChildren().size())
            return nullptr;
        view = box->getChildren()[index];
    }
    return view;
}

static void findActiveSidebarItems(View* view, std::vector<View*>* items)
{
    if (auto* item = dynamic_cast<SidebarItem*>(view))
    {
        if (item->isActive())
            items->push_back(item);
    }
    if (Box* box = dynamic_cast<Box*>(view))
        for (View* child : box->getChildren())
            findActiveSidebarItems(child, items);
}

bool Application::rebuildActivity()
{
    if (Application::activitiesStack.empty())
        return false;

    Activity* activity = Application::activitiesStack.back();
    View* old          = activity->getContentView();

    // The tabs shown, then the focus, to be found again in the new content
    std::vector<std::vector<size_t>> restore;
    if (old)
    {
        std::vector<View*> items;
        findActiveSidebarItems(old, &items);
        for (View* item : items)
            restore.push_back(pathInTree(old, item));
        if (Application::currentFocus && Application::currentFocus->getParentActivity() == activity)
            restore.push_back(pathInTree(old, Application::currentFocus));
    }

    View* fresh         = nullptr;
    HotReload::building = activity;
    try
    {
        fresh = activity->createContentView();
    }
    catch (const std::exception& e)
    {
        HotReload::building = nullptr;
        Logger::error("rebuild: {} kept as it was: {}", old ? old->describe() : "the activity", e.what());
        Application::notify(std::string("XML: ") + e.what());
        return false;
    }

    if (!fresh || fresh == old)
    {
        HotReload::building = nullptr;
        Logger::warning("rebuild: the activity on top was given its view, it cannot make it again");
        return false;
    }

    // The old content is kept until the new one has made the tabs shown (a
    // tab is made when it takes the focus, its own XML may throw then): a
    // mistake anywhere leaves the screen as it was
    View* oldFocus = Application::currentFocus && Application::currentFocus->getParentActivity() == activity ? Application::currentFocus : nullptr;
    activity->swapContentView(fresh);
    std::string error;
    try
    {
        activity->onContentAvailable();
    }
    catch (const std::exception& e)
    {
        error = std::string("onContentAvailable: ") + e.what();
    }
    HotReload::building = nullptr;
    activity->resizeToFitWindow();

    if (error.empty())
    {
        if (Application::globalQuitEnabled)
            Application::gloablQuitIdentifier = activity->registerExitAction();

        activity->willAppear(true);
        try
        {
            Application::giveFocus(activity->getDefaultFocus());
            for (const auto& path : restore)
            {
                if (path.empty())
                    continue;
                if (View* view = viewAtPath(fresh, path))
                    Application::giveFocus(view);
            }
        }
        catch (const std::exception& e)
        {
            error = e.what();
        }
    }

    if (!error.empty())
    {
        Logger::error("rebuild: {} kept as it was: {}", old ? old->describe() : "the activity", error);
        activity->swapContentView(old);
        if (oldFocus)
            Application::giveFocus(oldFocus);
        else if (old)
            Application::giveFocus(activity->getDefaultFocus());
        fresh->willDisappear();
        delete fresh;
        Application::notify("XML: " + error);
        Application::requestRedraw();
        return false;
    }

    if (old)
    {
        old->willDisappear();
        delete old;
    }

    Application::requestRedraw();
    Logger::info("rebuild: {} made again", fresh->describe());
    return true;
}

void Application::setGlobalQuit(bool enabled)
{
    Application::globalQuitEnabled = enabled;
    for (auto it = Application::activitiesStack.begin(); it != Application::activitiesStack.end(); ++it)
    {
        if (enabled)
            Application::gloablQuitIdentifier = (*it)->registerExitAction();
        else
            (*it)->unregisterAction(Application::gloablQuitIdentifier);
    }
}

void Application::setFPSStatus(bool enabled)
{
    Application::globalFPSToggleEnabled = enabled;
    if (!enabled)
        Application::globalFPS = 60;
}

bool Application::getFPSStatus()
{
    return Application::globalFPSToggleEnabled;
}

size_t Application::getFPS()
{
    return Application::globalFPS;
}

float Application::getFrameTime()
{
    // A hitch (a load, a breakpoint) must not make a held button jump a whole
    // screen: cap what one iteration may count for.
    constexpr Time maxFrameTime = 100000;
    return std::min(Application::frameDeltaTime, maxFrameTime) / 1000000.0f;
}

void Application::setLimitedFPS(size_t fps)
{
    Application::limitedFrameTime = fps == 0 ? 0 : 1000000.0f / fps;
}

void Application::setSwapInterval(int interval)
{
    Application::platform->getVideoContext()->setSwapInterval(interval);
}

void Application::notify(const std::string& text, View* leading)
{
    Application::showNotice(text, leading, std::nullopt);
}

void Application::notify(const std::string& text, const ToastAction& action, View* leading)
{
    Application::showNotice(text, leading, action);
}

void Application::showNotice(const std::string& text, View* leading, const std::optional<ToastAction>& action)
{
    auto& sink = Application::hooks().notice_sink;
    if (sink.active())
    {
        const Notice notice { text, leading, action };
        if (sink.yes(notice))
        {
            Logger::debug("notice: \"{}\" taken over by the app, no toast", text);
            if (leading)
                leading->freeView();
            return;
        }
    }

    Logger::verbose("notice: \"{}\" shown as a toast{}{}", text, leading ? " with a leading view" : "", action ? " with a button" : "");
    Application::notificationManager->notify(text, leading, action);
    Application::announce(text);
}

void Application::giveFocus(View* view)
{
    View* oldFocus = Application::currentFocus;
    View* newFocus = view ? view->getDefaultFocus() : nullptr;

    if (oldFocus != newFocus && newFocus != nullptr)
    {
        if (oldFocus)
            oldFocus->onFocusLost();

        Application::currentFocus = newFocus;
        Application::globalFocusChangeEvent.fire(newFocus);
        Application::hooks().focus_changed.fire(oldFocus, newFocus);

        if (newFocus)
        {
            newFocus->onFocusGained();
            if (Logger::isEnabled(LogLevel::LOG_DEBUG))
                Logger::debug("Giving focus to {}", newFocus->describe());

            Application::announceFocus(oldFocus, newFocus);
        }

        Application::globalHintsUpdateEvent.fire();
    }
}

void Application::setHighlightIdleFade(bool fade)
{
    Application::highlightIdleFade = fade;
    Application::lastInputTime     = getCPUTimeUsec();
}

// Whether `view` is `ancestor` or under it.
static bool isUnder(View* view, View* ancestor)
{
    for (View* v = view; v; v = v->hasParent() ? v->getParent() : nullptr)
        if (v == ancestor)
            return true;
    return false;
}

void Application::announceFocus(View* oldFocus, View* newFocus)
{
    std::string description = newFocus->getAccessibilityDescription();

    // Entering a dialog or a list from outside: what it is first ("Delete
    // the profile?, dialog, Cancel, button, 1 of 2").
    std::string context;
    for (View* v = newFocus->hasParent() ? newFocus->getParent() : nullptr; v; v = v->hasParent() ? v->getParent() : nullptr)
    {
        AccessibilityRole role = v->getAccessibilityRole();
        if (role != AccessibilityRole::DIALOG && role != AccessibilityRole::LIST)
            continue;
        if (oldFocus && isUnder(oldFocus, v))
            continue;
        std::string entered = v->getAccessibilityDescription();
        if (!entered.empty())
            context = entered + (context.empty() ? "" : ", " + context);
    }

    if (newFocus->getAccessibilityLabel().empty() && newFocus->getAccessibilityValue().empty())
    {
        // Once per kind of view: a focusable view that says nothing but its
        // role ("button") is one a screen reader user cannot tell apart.
#ifdef NDEBUG
        bool warn = (bool)Application::focusAnnouncer;
#else
        bool warn = true;
#endif
        static std::set<std::string> warned;
        std::string name = newFocus->describe();
        if (warn && warned.insert(name).second)
            Logger::warning("accessibility: {} took the focus with no label: give it an "
                            "accessibilityLabel (or a text)",
                name);
    }

    if (!context.empty())
        description = context + (description.empty() ? "" : ", " + description);
    Application::announce(description);
}

void Application::announce(const std::string& text)
{
    if (text.empty())
        return;
    Application::lastAnnouncement = text;
    if (Application::focusAnnouncer)
        Application::focusAnnouncer(text);
}

void Application::setFocusAnnouncer(std::function<void(const std::string&)> announcer)
{
    Application::focusAnnouncer = std::move(announcer);
}

void Application::setReduceMotion(bool reduce)
{
    Application::reduceMotion = reduce;
}

bool Application::getReduceMotion()
{
    return Application::reduceMotion || Motion::systemReduced() || !effects::motion();
}

// Each label measured again (and what else measures text), and the roots to
// lay out again: the screen's, and each detached one (a scrolling frame's
// content, laid out on its own).
static void markTextScaleChanged(View* view, std::vector<View*>& roots)
{
    view->onTextScaleChanged();
    if (view->isDetached())
        roots.push_back(view);
    if (auto* box = dynamic_cast<Box*>(view))
        for (View* child : box->getChildren())
            markTextScaleChanged(child, roots);
}

void Application::setTextScale(float scale)
{
    if (scale == Label::getFontScale())
        return;
    Label::setFontScale(scale);
    for (Activity* activity : Application::activitiesStack)
    {
        View* root = activity->getContentView();
        if (!root)
            continue;
        std::vector<View*> roots;
        markTextScaleChanged(root, roots);
        root->invalidate();
        for (View* detached : roots)
            detached->invalidate();
    }
}

float Application::getTextScale()
{
    return Label::getFontScale();
}

WidthClass widthClassOf(float width)
{
    if (width < WIDTH_MEDIUM)
        return WidthClass::COMPACT;
    if (width < WIDTH_EXPANDED)
        return WidthClass::MEDIUM;
    return WidthClass::EXPANDED;
}

bool Application::registerProfile(const std::string& text)
{
    ProfileParse parsed = Application::profileRegistry.addText(text);
    for (const std::string& warning : parsed.warnings)
        Logger::warning("Profile: {}", warning);
    if (parsed.ok)
        Logger::debug("Profile \"{}\" registered ({} components, {} behaviors, {} providers, {} colors, {} metrics)", parsed.profile.id,
            parsed.profile.components.size(), parsed.profile.behavior.size(), parsed.profile.providers.size(), parsed.profile.colors.size(),
            parsed.profile.metrics.size());
    for (const auto& [key, value] : parsed.profile.unknown)
        Logger::verbose("Profile \"{}\": unknown key {} = {} (kept, not read)", parsed.profile.id, key, value);
    return parsed.ok;
}

const std::string& Application::getVariant(const std::string& slot)
{
    static const std::string none;
    auto it = Application::currentProfile.components.find(slot);
    return it == Application::currentProfile.components.end() ? none : it->second;
}

// The profile's [metrics] go under the theme file's and over the core's table
void Application::applyProfileMetrics()
{
    std::unordered_map<std::string, float> layer;
    for (const auto& [name, text] : Application::currentProfile.metrics)
    {
        float value = 0;
        size_t used = 0;
        try
        {
            value = std::stof(text, &used);
        }
        catch (const std::exception&)
        {
            used = 0;
        }
        if (used == 0 || used != text.size() || std::isnan(value))
        {
            Logger::warning("Profile \"{}\": metric {} = \"{}\" is not a number, skipped", Application::profileId, name, text);
            continue;
        }
        layer[name] = value;
    }

    // The type scale: its roles set the text metrics the profile does not write itself
    std::vector<std::string> rejected;
    Application::currentRoles = type_scale::read(Application::currentProfile.type, &rejected);
    for (const std::string& entry : rejected)
        Logger::warning("Profile \"{}\": [type] {} is not a role with \"size, line, weight\", nor a tracking, skipped", Application::profileId, entry);
    Application::currentTracking.clear();
    if (const auto it = Application::currentProfile.type.find(std::string(type_scale::TRACKING)); it != Application::currentProfile.type.end())
        Application::currentTracking = type_scale::parseTracking(it->second).value_or(std::vector<type_scale::Tracking>());
    size_t derived = 0;
    for (const auto& [name, value] : type_scale::derivedMetrics(Application::currentRoles))
        if (!Application::currentProfile.metrics.contains(name))
        {
            layer[name] = value;
            derived++;
        }
    for (const auto& [name, role] : Application::currentRoles)
        Logger::debug("Profile \"{}\": type role {} is {}/{} at weight {}", Application::profileId, name, role.size, role.line, role.weight);
    // Faces made for another profile's weights stay valid: they depend on the font, not on the profile
    Logger::verbose("Profile \"{}\": {} metric(s) over the core's table, {} of them from {} type role(s)", Application::profileId,
        layer.size(), derived, Application::currentRoles.size());
    getStyle().getValues()->setProfileLayer(layer);
}

void Application::keepSystemAccent(const std::function<void()>& change)
{
    const bool ours = Application::systemAccentGeneration != 0 && Theme::getGeneration() == Application::systemAccentGeneration;
    change();
    if (ours)
        Application::systemAccentGeneration = Theme::getGeneration();
}

bool Application::setProfileAccent(const std::string& id, const std::string& color, const std::string& lightInk)
{
    if (color.empty())
    {
        Application::profileAccents.erase(id);
        return true;
    }
    for (const std::string& text : { color, lightInk })
        if (NVGcolor parsed; !text.empty() && !Theme::parseColor(text, &parsed))
        {
            Logger::warning("Profile \"{}\": the accent \"{}\" is not a colour, ignored", id, text);
            return false;
        }
    Application::profileAccents[id] = { color, lightInk };
    return true;
}

void Application::applyProfileColors()
{
    const Profile& profile = Application::currentProfile;
    std::vector<std::string> warnings;
    // accent_ink = <contrast>: what the profile's text on the accent keeps, on a system whose
    // own accents read under 4.5:1 (libadwaita writes white on all of them)
    float accentInk = 4.5f;
    if (auto it = profile.behavior.find("accent_ink"); it != profile.behavior.end())
    {
        char* end           = nullptr;
        const float asked   = std::strtof(it->second.c_str(), &end);
        const bool readable = end && end != it->second.c_str() && !*end && asked >= 1.0f && asked <= 21.0f;
        if (readable)
            accentInk = asked;
        else
            warnings.push_back("accent_ink: \"" + it->second + "\" is not a contrast from 1 to 21, ignored");
    }
    // The app's own accent in the place of the profile's
    auto colors = profile.colors, light = profile.light, dark = profile.dark;
    if (auto accent = Application::profileAccents.find(Application::profileId); accent != Application::profileAccents.end())
    {
        light.erase("accent");
        dark.erase("accent");
        const auto& [color, lightInk] = accent->second;
        colors["accent"]              = color;
        // What derivePalette() writes with the accent's ink
        if (!lightInk.empty())
            for (const char* key : { "aurore/accent", "aurore/sidebar/active_item", "aurore/button/highlight_enabled_text",
                     "aurore/button/highlight_disabled_text", "cadran/teal", "cadran/pill_ok_ink" })
                light.emplace(key, lightInk);
        Logger::debug("Profile \"{}\": the app's accent, {}{}", Application::profileId, color,
            lightInk.empty() ? "" : ", " + lightInk + " as the light variant's ink");
    }
    Application::keepSystemAccent([&]
        { Theme::setProfileColors(colors, light, dark, &warnings, accentInk); });
    for (const std::string& warning : warnings)
        Logger::warning("Profile \"{}\": {}", Application::profileId, warning);
    Logger::verbose("Profile \"{}\": {} colour(s) for both variants, {} light, {} dark", Application::profileId,
        profile.colors.size(), profile.light.size(), profile.dark.size());
}

void Application::applyProfileMotion()
{
    std::vector<std::string> warnings;
    Motion::load(Application::currentProfile.motion, &warnings);
    ScrollSettings::load(Application::currentProfile.scroll, &warnings);
    Elevation::load(Application::currentProfile.elevation, &warnings);
    for (const std::string& warning : warnings)
        Logger::warning("Profile \"{}\": {}", Application::profileId, warning);
    Application::applySystemMotion();
}

void Application::applySystemMotion()
{
    SystemAppearance appearance;
    if (Application::platform)
        appearance = Application::platform->getSystemAppearance();
    ScrollSettings::setWheelLines(appearance.wheelLines);

    // By hand first: a capture, a test, a user who wants it
    if (const char* forced = environmentVariable("REDUCE_MOTION"); forced && *forced && *forced != '0')
    {
        Logger::debug("Motion: AURORE_REDUCE_MOTION asks for no movement");
        Motion::setSystemScale(0.0f);
        return;
    }
    if (!Application::platform)
        return;
    if (!appearance.motionScale)
    {
        Logger::debug("Motion: the platform gives no animation setting ({}), the usual speed", Application::platform->getName());
        Motion::setSystemScale(1.0f);
        return;
    }
    Logger::debug("Motion: the system's animation speed is {}x", *appearance.motionScale);
    Motion::setSystemScale(*appearance.motionScale);
}

void Application::refreshProfile()
{
    Logger::verbose("Profile: forced \"{}\", app \"{}\", user \"{}\"; the platform's own is \"{}\"", Application::forcedProfile,
        Application::appProfile, Application::userProfile, Application::platform ? Application::platform->getNativeProfile() : std::string());

    std::string why;
    std::string id = chooseProfile(Application::profileRegistry, Application::forcedProfile, Application::appProfile,
        Application::userProfile, &why);

    std::vector<std::string> warnings;
    Application::currentProfile = Application::profileRegistry.resolve(id, &warnings);
    Application::profileId      = id;
    for (const std::string& warning : warnings)
        Logger::warning("Profile \"{}\": {}", id, warning);

    if (why.find("skipped") != std::string::npos)
        Logger::warning("Profile \"{}\" in use, from {}", id, why);
    else
        Logger::info("Profile \"{}\" in use, from {}", id, why);
    Application::applyProfileMetrics();
    cadran::follow_profile(); // its sizes, where the profile wants its screens
    Application::applyProfileColors();
    Application::applyProfileMotion();
    Logger::debug("Profile \"{}\": {} registered ({} components, {} providers)", id, Application::profileRegistry.ids().size(),
        Application::currentProfile.components.size(), Application::currentProfile.providers.size());
    Application::applySystemAccent();
    Application::applyProfileBehavior();
    Application::applyWindowMaterial();
}

void Application::applyProfileBehavior()
{
    const auto& behavior = Application::currentProfile.behavior;

    // confirm = a | b: which button validates (b: as a Japanese console)
    auto confirm = behavior.find("confirm");
    if (confirm != behavior.end() && (confirm->second == "a" || confirm->second == "b"))
    {
        const bool swap = confirm->second == "b";
        if (!Application::swapBeforeProfile)
            Application::swapBeforeProfile = Application::swapInputKeys;
        if (Application::swapInputKeys != swap)
        {
            Logger::info("Profile \"{}\": confirm is {}", Application::profileId, swap ? "B (A and B swapped)" : "A");
            Application::setSwapInputKeys(swap);
        }
    }
    else if (confirm != behavior.end())
    {
        Logger::warning("Profile \"{}\": confirm = \"{}\" is not a or b, ignored", Application::profileId, confirm->second);
    }
    else if (Application::swapBeforeProfile)
    {
        // The profile no longer asks: what the platform or the app had chosen comes back
        Logger::debug("Profile \"{}\": confirm back to the platform's ({})", Application::profileId,
            *Application::swapBeforeProfile ? "B" : "A");
        Application::setSwapInputKeys(*Application::swapBeforeProfile);
        Application::swapBeforeProfile.reset();
    }

    // pointer = system | hand: what the core's views do to the mouse pointer
    auto pointer              = behavior.find("pointer");
    Application::pointerStyle = PointerStyle::NONE;
    if (pointer != behavior.end())
    {
        if (std::optional<PointerStyle> style = parsePointerStyle(pointer->second))
            Application::pointerStyle = *style;
        else
            Logger::warning("Profile \"{}\": pointer = \"{}\" is not system or hand, ignored", Application::profileId, pointer->second);
    }

    Application::applyCaretBlink();
    Application::applyTypeAhead();
    Application::chooseGlyphSet();
    Application::applyProfileSounds();
}

void Application::setSoundPack(AudioPlayer* pack)
{
    Application::soundPack = pack;
    Logger::info("sound: {}", pack ? "a sound pack is set" : "the sound pack is gone");
    if (pack)
        for (enum Sound sound : { SOUND_FOCUS_CHANGE, SOUND_FOCUS_ERROR, SOUND_CLICK })
            pack->load(sound);
}

void Application::setSystemSounds(bool on)
{
    if (Application::systemSounds == on)
        return;
    Application::systemSounds = on;
    Logger::info("sound: the system's own sounds are {}", on ? "on" : "off");
    Application::applyProfileSounds();
}

AudioPlayer* Application::systemSoundPlayer()
{
    return Application::systemSounds && Application::platform ? Application::platform->getSystemSoundPlayer() : nullptr;
}

bool Application::playHaptic(Haptic haptic)
{
    const auto& behavior = Application::currentProfile.behavior;
    auto it              = behavior.find("haptics");
    if (it == behavior.end() || it->second != "system" || !Application::platform)
    {
        Logger::verbose("haptic: {} not played, the profile \"{}\" asks for none", toString(haptic), Application::profileId);
        return false;
    }
    if (Application::hooks().on_haptic.active() && !Application::hooks().on_haptic.decide(haptic).value_or(true))
    {
        Logger::debug("haptic: {} muted by the app", toString(haptic));
        return false;
    }
    const bool played = Application::platform->playHaptic(haptic);
    Logger::verbose("haptic: {} {}", toString(haptic), played ? "played" : "not taken by the platform");
    return played;
}

void Application::applyCaretBlink()
{
    const auto& behavior = Application::currentProfile.behavior;
    auto it              = behavior.find("caret");
    CaretBlink blink;
    if (it != behavior.end())
    {
        // `system` alone: no value of the platform's is known, the core's blink stands in for it
        std::optional<CaretBlink> read = it->second == "system" ? blink : parseCaretBlink(it->second);
        if (!read)
        {
            Logger::warning("Profile \"{}\": caret = \"{}\" is not system, steady or a time in ms, the usual blink is used", Application::profileId, it->second);
        }
        else
        {
            blink = *read;
            if (Application::platform)
                if (std::optional<SystemCaret> system = Application::platform->getSystemAppearance().caret)
                    blink = caretWithSystem(blink, *system);
        }
    }
    if (blink == Application::caretBlink)
        return;
    Application::caretBlink = blink;
    Logger::debug("Caret: {} ms on, {} ms off{}, stops after {} ms (profile \"{}\")", blink.on, blink.off, blink.fade ? ", fading" : "",
        blink.timeout, Application::profileId);
    Application::requestRedraw();
}

// Without a key, the rule of the web's lists (WebKit's TypeAhead, the ARIA practices)
void Application::applyTypeAhead()
{
    static const TypeAheadSpec USUAL { .mode = TypeAheadSpec::Mode::PREFIX, .timeout = 1000, .cycle = true };
    const auto read = [](const char* key, const TypeAheadSpec& otherwise)
    {
        const auto& behavior = Application::currentProfile.behavior;
        auto it              = behavior.find(key);
        if (it == behavior.end())
            return otherwise;
        if (std::optional<TypeAheadSpec> spec = parseTypeAhead(it->second))
            return *spec;
        Logger::warning("Profile \"{}\": {} = \"{}\" is not none, letter, filter or a time in ms, the usual search is used", Application::profileId, key, it->second);
        return otherwise;
    };
    const TypeAheadSpec list = read("type-ahead", USUAL), dropdown = read("type-ahead-dropdown", list);
    if (list == Application::typeAhead && dropdown == Application::typeAheadDropdown)
        return;
    Application::typeAhead         = list;
    Application::typeAheadDropdown = dropdown;
    Logger::debug("Typing in a list: mode {}, {} ms; in a drop-down list: mode {}, {} ms (profile \"{}\")", std::to_underlying(list.mode), list.timeout,
        std::to_underlying(dropdown.mode), dropdown.timeout, Application::profileId);
}

// `[providers] sounds = system, pack, none`: the first choice that is
// available wins. No such key: nothing changes.
void Application::applyProfileSounds()
{
    const auto& providers = Application::currentProfile.providers;
    auto it               = providers.find("sounds");
    // The user asked for the system's sounds: as `sounds = system` when the profile has no key
    const bool system  = Application::audioPlayerOverride || (Application::platform && Application::platform->hasSystemSounds()) || Application::systemSoundPlayer();
    SoundSource chosen = Application::systemSoundPlayer() ? SoundSource::SYSTEM : SoundSource::DEFAULT;
    if (it != providers.end() && !it->second.empty())
    {
        chosen = SoundSource::NONE; // nothing on the list is available: silence, not a surprise sound
        for (const std::string& choice : it->second)
        {
            if (choice == "system")
            {
                if (system)
                {
                    chosen = SoundSource::SYSTEM;
                    break;
                }
                Logger::debug("Profile \"{}\": sounds = system, this platform has none, next choice", Application::profileId);
            }
            else if (choice == "pack")
            {
                if (Application::soundPack)
                {
                    chosen = SoundSource::PACK;
                    break;
                }
                Logger::debug("Profile \"{}\": sounds = pack, no sound pack is set, next choice", Application::profileId);
            }
            else if (choice == "none")
            {
                chosen = SoundSource::NONE;
                break;
            }
            else
            {
                Logger::warning("Profile \"{}\": sounds = \"{}\" is not system, pack or none, skipped", Application::profileId, choice);
            }
        }
    }

    if (chosen == Application::soundSource)
        return;
    static const char* const NAMES[] = { "default", "system", "pack", "none" };
    Logger::info("Sounds: {} (profile \"{}\")", NAMES[static_cast<int>(chosen)], Application::profileId);
    Application::soundSource = chosen;
}

void Application::setControllerGlyphs(std::optional<GlyphSet> set)
{
    if (Application::controllerGlyphs == set)
        return;
    Application::controllerGlyphs = set;
    Logger::debug("Glyphs: controller in use is {}", set ? glyphSetName(*set) : "none");
    Application::chooseGlyphSet();
}

void Application::chooseGlyphSet()
{
    const auto& behavior = Application::currentProfile.behavior;
    auto it              = behavior.find("glyphs");
    GlyphSet chosen      = GlyphSet::NINTENDO;
    if (it != behavior.end())
    {
        if (it->second == "auto")
            chosen = Application::controllerGlyphs.value_or(GlyphSet::KEYBOARD);
        else if (auto named = glyphSetFromName(it->second))
            chosen = *named;
        else
            Logger::warning("Profile \"{}\": glyphs = \"{}\" is not nintendo, playstation, xbox, keyboard or auto, nintendo used",
                Application::profileId, it->second);
    }

    if (chosen == Application::glyphSet)
        return;
    Logger::info("Glyphs: {} (profile \"{}\", controller {})", glyphSetName(chosen), Application::profileId,
        Application::controllerGlyphs ? glyphSetName(*Application::controllerGlyphs) : "none");
    Application::glyphSet = chosen;
    getGlobalHintsUpdateEvent()->fire();
}

static uint32_t rgbOf(NVGcolor color)
{
    auto byte = [](float v)
    { return (uint32_t)std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f); };
    return (byte(color.r) << 16) | (byte(color.g) << 8) | byte(color.b);
}

void Application::applySystemAccent()
{
    if (!Application::platform)
        return;
    const auto& providers = Application::currentProfile.providers;
    auto it               = providers.find("accent");
    const bool wanted     = it != providers.end() && std::find(it->second.begin(), it->second.end(), "system") != it->second.end();
    const bool applied    = Application::systemAccentGeneration != 0;
    // A theme chosen since (a file, a text, a colour) is not ours to touch
    const bool untouched = !applied || Theme::getGeneration() == Application::systemAccentGeneration;

    if (!wanted)
    {
        if (applied && untouched)
        {
            Logger::debug("Accent: the profile \"{}\" no longer asks for the system's, back to the default", Application::profileId);
            Theme::reset();
        }
        Application::systemAccentGeneration = 0;
        return;
    }
    if (!untouched || (!applied && Theme::isActive()))
    {
        Logger::debug("Accent: a theme is in use, the system's accent is not applied");
        return;
    }

    SystemAppearance appearance = Application::platform->getSystemAppearance();
    if (!appearance.accent)
    {
        Logger::debug("Accent: the platform gives none, the default stays ({})", Application::platform->getName());
        return;
    }
    // Visible against each variant's background, whatever the user picked
    auto background = [](ThemeVariant variant)
    { return rgbOf(Theme::get(variant).getValues()->getBaseColors().at("aurore/background")); };
    const auto palette = providers.find("palette");
    const bool tonal   = palette != providers.end() && std::find(palette->second.begin(), palette->second.end(), "tonal") != palette->second.end();
    std::string derived;
    if (tonal)
    {
        // The whole palette from the accent, tone by tone (Material You): the
        // roles are at tones that read on each other, no contrast move needed
        derived = dynamicThemeText(*appearance.accent);
        Logger::debug("Accent: tonal palette from {}", colorText(*appearance.accent));
    }
    else
    {
        uint32_t light = accentWithContrast(
            appearance.accentShades ? appearance.accentShades->fill(false) : *appearance.accent, background(ThemeVariant::LIGHT));
        uint32_t dark = accentWithContrast(
            appearance.accentShades ? appearance.accentShades->fill(true) : *appearance.accent, background(ThemeVariant::DARK));
        if (appearance.accentShades)
            Logger::debug("Accent: the system's shades, {} on light and {} on dark", colorText(light), colorText(dark));
        else if (light != *appearance.accent || dark != *appearance.accent)
            Logger::verbose("Accent: {} adjusted for contrast ({} light, {} dark)", colorText(*appearance.accent), colorText(light), colorText(dark));
        derived = accentThemeText(light, dark);
    }
    if (!Theme::load(derived))
    {
        Logger::warning("Accent: the derived theme for {} was refused", colorText(*appearance.accent));
        return;
    }
    Application::systemAccentGeneration = Theme::getGeneration();
    Logger::info("Accent: the system's {} applied ({})", colorText(*appearance.accent), Application::profileId);
}

static bool sameWindowColor(NVGcolor a, NVGcolor b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

std::vector<WindowMaterial> Application::windowMaterialList()
{
    std::vector<std::string> names;
    const char* forced = environmentVariable("WINDOW_MATERIAL");
    if (forced && *forced)
        names.push_back(forced);
    else if (auto it = Application::currentProfile.providers.find("window"); it != Application::currentProfile.providers.end())
        names = it->second;
    std::vector<std::string> unknown;
    std::vector<WindowMaterial> choices = windowMaterialChoices(names, &unknown);
    for (const std::string& name : unknown)
        Logger::warning("Window material: \"{}\" is not none, mica, mica-alt, acrylic or blur, skipped (profile \"{}\")", name, Application::profileId);
    return choices;
}

bool Application::wantsWindowMaterial(WindowMaterial material)
{
    const std::vector<WindowMaterial> choices = Application::windowMaterialList();
    return std::ranges::find(choices, material) != choices.end();
}

void Application::applyWindowMaterial()
{
    // Before the window there is nothing to ask for: createWindow() calls again
    VideoContext* video = Application::platform ? Application::platform->getVideoContext() : nullptr;
    if (!video)
        return;

    std::vector<WindowMaterial> choices = Application::windowMaterialList();
    const ThemeVariant variant          = Application::getThemeVariant();
    const bool dark                     = variant == ThemeVariant::DARK;
    ThemeValues* colors                 = Application::getTheme().getValues();
    const bool ownBackground            = colors->hasOwnColor("aurore/clear")
        || !sameWindowColor(colors->getColor("aurore/clear"), colors->getBaseColors().at("aurore/clear"));
    if (!choices.empty() && (ownBackground || Application::hasThemeBackground()))
    {
        Logger::debug("Window material: the theme or the app has a background of its own, it stays");
        choices.clear();
    }

    WindowMaterial chosen = WindowMaterial::NONE;
    for (WindowMaterial material : choices)
    {
        if ((material == Application::windowMaterial && dark == Application::windowMaterialDark) || video->setWindowMaterial(material, dark))
        {
            chosen = material;
            break;
        }
        Logger::debug("Window material: the system has no {} for this window", toString(material));
    }
    if (chosen == WindowMaterial::NONE && Application::windowMaterial != WindowMaterial::NONE)
        video->setWindowMaterial(WindowMaterial::NONE, dark);

    if (chosen != Application::windowMaterial)
        Logger::info("Window material: {} (profile \"{}\")", toString(chosen), Application::profileId);
    else if (chosen != WindowMaterial::NONE)
        Logger::verbose("Window material: {} stays, {}", toString(chosen), dark ? "dark" : "light");
    Application::windowMaterial     = chosen;
    Application::windowMaterialDark = dark;
    Application::requestRedraw();
}

void Application::usePreset(const LayoutPreset& preset)
{
    Application::presetChosen           = true;
    Application::ORIGINAL_WINDOW_WIDTH  = preset.designWidth;
    Application::ORIGINAL_WINDOW_HEIGHT = preset.designHeight;
    aurore::setDensity(preset.density);
    Application::presetTextScale = preset.textScale;
    Label::setFontScale(preset.textScale);
}

WidthClass Application::getWidthClass()
{
    // Before the window: the design width it will have
    return widthClassOf(Application::contentWidth > 0 ? Application::contentWidth : (float)ORIGINAL_WINDOW_WIDTH);
}

void Application::registerModel(const std::string& name, DataModel* model)
{
    Application::models[name] = model;
    for (Activity* activity : Application::activitiesStack)
        if (activity->getContentView())
            activity->getContentView()->resolveBindings(activity);
}

void Application::unregisterModel(const std::string& name)
{
    Application::models.erase(name);
}

DataModel* Application::getModel(const std::string& name)
{
    auto it = Application::models.find(name);
    return it == Application::models.end() ? nullptr : it->second;
}

// The deepest view shown at that point. A hit test only answers with what a press acts on: the
// text of an editor or a link in a label is inside it
static View* deepestViewAt(View* view, Point position)
{
    Box* box = dynamic_cast<Box*>(view);
    if (!box)
        return view;
    std::vector<View*>& children = box->getChildren();
    for (auto child = children.rbegin(); child != children.rend(); ++child)
        if ((*child)->getVisibility() == Visibility::VISIBLE && (*child)->getAlpha() > 0.0f && (*child)->getFrame().pointInside(position))
            return deepestViewAt(*child, position);
    return view;
}

View* Application::viewUnder(Point position)
{
    if (View* notice = Application::notificationManager ? Application::notificationManager->viewAt(position) : nullptr)
        return notice;
    View* content = Application::activitiesStack.empty() ? nullptr : Application::activitiesStack.back()->getContentView();
    return content ? content->hitTest(position) : nullptr;
}

void Application::updateHover(Point position, bool inside)
{
    View* hovered = nullptr;
    if (inside && !Application::activitiesStack.empty())
    {
        hovered = Application::viewUnder(position);
        Application::updatePointerShape(hovered ? deepestViewAt(hovered, position) : nullptr);
        // The nearest view that has a hover: style, the hit one or a parent.
        while (hovered && !hovered->hasStateStyle(StyleState::HOVER))
            hovered = hovered->getParent();
    }
    if (hovered == Application::hoveredView)
        return;
    if (Application::hoveredView)
        Application::hoveredView->setStyleState(StyleState::HOVER, false);
    Application::hoveredView = hovered;
    if (hovered)
        hovered->setStyleState(StyleState::HOVER, true);
}

// The shape of the nearest view that has one, the one under the pointer or a parent; else a hand
// over what a click activates when the profile asks for it, and the arrow everywhere else
void Application::updatePointerShape(View* under)
{
    for (View* view = under; view; view = view->getParent())
    {
        if (view->getPointerShape())
            return Application::choosePointerShape(view, *view->getPointerShape());
        if (Application::pointerStyle == PointerStyle::HAND && view->isFocusable() && !view->hasStyleState(StyleState::DISABLED))
            for (const auto& action : view->getActions())
                if (action->getType() == ACTION_GAMEPAD && action->getButton() == BUTTON_A && action->isAvailable())
                    return Application::choosePointerShape(view, PointerShape::HAND);
    }
    Application::choosePointerShape(nullptr, PointerShape::ARROW);
}

void Application::choosePointerShape(View* from, PointerShape shape)
{
    Application::pointerView = from;
    if (shape == Application::pointerShape)
        return;
    Application::pointerShape = shape;
    Logger::verbose("Pointer: {}", toString(shape));
    if (InputManager* input = Application::platform ? Application::platform->getInputManager() : nullptr)
        input->setPointerShape(shape);
}

void Application::forgetView(View* view)
{
    Inspector::forgetView(view);
    if (Application::pointerView == view)
        Application::choosePointerShape(nullptr, PointerShape::ARROW);
    if (Application::hoveredView == view)
        Application::hoveredView = nullptr;
    if (Application::currentFocus == view)
        Application::currentFocus = nullptr;
    if (Application::repetitionOldFocus == view)
        Application::repetitionOldFocus = nullptr;
    std::replace(Application::focusStack.begin(), Application::focusStack.end(), view,
        static_cast<View*>(nullptr));
}

// How an activity is named in the log
static std::string describeActivity(Activity* activity)
{
    if (!activity)
        return "(none)";
    View* content = activity->getContentView();
    return content ? content->describe() : "(activity without content)";
}

// The animation to use for a change of screens: the one asked for, unless the
// app's transition hook answers another
static TransitionAnimation resolveTransition(const Navigation& navigation)
{
    auto answer = Application::hooks().transition.decide(navigation);
    if (!answer || *answer == navigation.animation)
        return navigation.animation;
    if (Logger::isEnabled(LogLevel::LOG_DEBUG))
        Logger::debug("{} {} -> {}: the app replaces animation {} by {}", toString(navigation.kind), describeActivity(navigation.from), describeActivity(navigation.to),
            std::to_underlying(navigation.animation), std::to_underlying(*answer));
    return *answer;
}

bool Application::popActivity(TransitionAnimation animation, std::function<void(void)> cb, bool free)
{
    PageTransition::finish();

    if (Application::activitiesStack.size() <= 1) // never pop the first activity
        return false;

    Activity* last = Application::activitiesStack[Application::activitiesStack.size() - 1];

    // The app may keep the screen, or change how it leaves
    {
        Navigation navigation { NavigationKind::POP, last, Application::activitiesStack[Application::activitiesStack.size() - 2], animation };
        if (auto answer = Application::hooks().can_leave.decide(navigation); answer && !*answer)
        {
            if (Logger::isEnabled(LogLevel::LOG_DEBUG))
                Logger::debug("Pop refused by the app: {} stays on the stack", describeActivity(last));
            return false;
        }
        animation = PageTransition::resolve(last, resolveTransition(navigation));
    }

    Application::blockInputs();

    last->willDisappear(true);

    // Asked before the fade makes it translucent, as an overlay is
    const bool moves = PageTransition::handles(last, animation);
    last->setInFadeAnimation(true);

    bool fade = animation == TransitionAnimation::FADE;

    Activity* toShow = nullptr;
    // Animate the old activity immediately
    if (Application::activitiesStack.size() > 1)
    {
        toShow = Application::activitiesStack[Application::activitiesStack.size() - 2];
        toShow->hide([]() {}, false, 0);
        toShow->onResume();
        toShow->show([]() {}, false, 0);
    }

    Logger::debug("Popping an activity ({} on the stack, {})", Application::activitiesStack.size(), toShow ? "showing the one below" : "none below");
    Application::hooks().activity_hidden.fire(last);
    if (toShow)
        Application::hooks().activity_shown.fire(toShow);

    // Focus
    if (!Application::focusStack.empty())
    {
        View* newFocus = Application::focusStack[Application::focusStack.size() - 1];

        if (newFocus && (!toShow || newFocus->getParentActivity() == toShow))
        {
            if (Logger::isEnabled(LogLevel::LOG_DEBUG))
                Logger::debug("Giving focus to {}, and removing it from the focus stack", newFocus->describe());
            Application::giveFocus(newFocus);
        }
        else if (toShow)
        {
            Application::giveFocus(toShow->getContentView());
        }

        Application::focusStack.pop_back();
    }
    else if (toShow)
    {
        Application::giveFocus(toShow->getContentView());
    }

    // Hide animation (and show previous activity, if any)
    auto hidden = [last, cb, free]()
    {
        // last is not always the top of the stack, for example, during the animation, another activity is pushed
        for (auto i = activitiesStack.begin(); i != activitiesStack.end(); ++i) {
            if ( *i == last ) {
                Application::activitiesStack.erase(i);
                break;
            }
        }
        Logger::verbose("Activity taken off the stack ({} left)", Application::activitiesStack.size());
        Application::hooks().activity_popped.fire(last);
        if (cb)
            cb();
        // Deleted after this frame's animations: this callback runs while
        // they update, and the activity owns some of them.
        if (free)
            aurore::sync([last]() { delete last; });

        Application::unblockInputs(); };
    if (moves)
        PageTransition::start(true, last, toShow->isTranslucent() ? nullptr : toShow, [last, hidden]()
            { last->hide(hidden, false, 0); });
    else
        last->hide(hidden, fade, last->getShowAnimationDuration(animation));

    return true;
}

std::vector<Activity*> Application::getActivitiesStack()
{
    return activitiesStack;
}

void Application::pushActivity(Activity* activity, TransitionAnimation animation)
{
    PageTransition::finish();
    Activity* top = Application::activitiesStack.empty() ? nullptr : Application::activitiesStack.back();
    animation     = resolveTransition(Navigation { NavigationKind::PUSH, top, activity, animation });
    Application::pushResolved(activity, animation);
}

void Application::pushResolved(Activity* activity, TransitionAnimation animation)
{
    Application::blockInputs();

    // Focus
    if (!Application::activitiesStack.empty() && Application::currentFocus != nullptr)
    {
        if (Logger::isEnabled(LogLevel::LOG_DEBUG))
            Logger::debug("Pushing {} to the focus stack", Application::currentFocus->describe());
        Application::focusStack.push_back(Application::currentFocus);
    }

    // Create the activity content view
    HotReload::building = activity;
    activity->setContentView(activity->createContentView());
    activity->onContentAvailable();
    HotReload::building = nullptr;
    activity->resizeToFitWindow();

    Activity* covered = nullptr;
    if (!Application::activitiesStack.empty())
    {
        covered = Application::activitiesStack[Application::activitiesStack.size() - 1];
        covered->onPause();
    }

    // Its content is there now: whether it is a page or an overlay is known
    animation = PageTransition::resolve(activity, animation);

    bool fadeIn = animation == TransitionAnimation::FADE || animation == TransitionAnimation::SLIDE_LEFT || animation == TransitionAnimation::SLIDE_RIGHT; // wait for the old activity animation to be done before showing the new one?

    if (Application::globalQuitEnabled)
        Application::gloablQuitIdentifier = activity->registerExitAction();

    // Layout and prepare activity
    activity->willAppear(true);
    Application::giveFocus(activity->getDefaultFocus());

    if (!fadeIn) // No animations
    {
        aurore::Logger::debug("push activity to the stack");
        Application::activitiesStack.push_back(activity);
        Application::unblockInputs();
    }
    else
    {
        const bool moves = covered && PageTransition::handles(activity, animation);
        activity->hide([]() {}, false, 0);

        aurore::Logger::debug("push activity to the stack");
        Application::activitiesStack.push_back(activity);
        auto shown = []()
        { Application::unblockInputs(); };
        if (moves)
            PageTransition::start(false, activity, covered->isTranslucent() ? nullptr : covered, [activity, shown]()
                { activity->show(shown, false, 0); });
        float duration = activity->getShowAnimationDuration(animation);
        if (!moves)
            activity->show(shown, duration > 0, duration);
    }

    Logger::debug("Activity pushed ({} on the stack, {})", Application::activitiesStack.size(), covered ? "covering the previous one" : "the first");
    Application::hooks().activity_pushed.fire(activity);
    if (covered)
        Application::hooks().activity_hidden.fire(covered);
    Application::hooks().activity_shown.fire(activity);
}

void Application::replaceActivity(Activity* activity, TransitionAnimation animation)
{
    if (Application::activitiesStack.empty())
    {
        Application::pushActivity(activity, animation);
        return;
    }

    PageTransition::finish();
    Activity* replaced = Application::activitiesStack.back();
    size_t focusDepth  = Application::focusStack.size();

    animation = resolveTransition(Navigation { NavigationKind::REPLACE, replaced, activity, animation });
    Application::pushResolved(activity, animation);
    animation = PageTransition::resolve(activity, animation);

    // Nothing will give the focus back to the replaced activity
    if (Application::focusStack.size() > focusDepth)
        Application::focusStack.pop_back();
    replaced->willDisappear(true);

    // Drawn beneath the new one while it fades in, then removed
    auto remove = [replaced]()
    {
        auto it = std::find(Application::activitiesStack.begin(), Application::activitiesStack.end(), replaced);
        if (it == Application::activitiesStack.end())
            return;
        Application::activitiesStack.erase(it);
        Logger::verbose("Replaced activity taken off the stack ({} left)", Application::activitiesStack.size());
        Application::hooks().activity_popped.fire(replaced);
        delete replaced;
    };

    bool animated  = animation == TransitionAnimation::FADE || animation == TransitionAnimation::SLIDE_LEFT || animation == TransitionAnimation::SLIDE_RIGHT;
    float duration = animated ? activity->getShowAnimationDuration(animation) : 0;
    if (PageTransition::isRunning())
        duration = PageTransition::duration();
    if (duration > 0)
        aurore::delay((long)duration + 1, remove);
    else
        aurore::sync(remove);
}

void Application::clear()
{
    for (Activity* activity : Application::activitiesStack)
    {
        activity->willDisappear(true);
        delete activity;
    }

    Application::focusStack.clear();
    Application::activitiesStack.clear();
    Application::focusStack.clear();
    Application::currentFocus       = nullptr;
    Application::repetitionOldFocus = nullptr;
}

Theme Application::getTheme()
{
    if (Application::getThemeVariant() == ThemeVariant::LIGHT)
        return Theme::getLightTheme();
    else
        return Theme::getDarkTheme();
}

ThemeVariant Application::getThemeVariant()
{
    return Application::platform->getThemeVariant();
}

ImeManager* Application::getImeManager()
{
    return Application::platform->getImeManager();
}

std::string Application::getLocale()
{
    return Application::getPlatform()->getLocale();
}

void Application::addToFreeQueue(View* view)
{
    if (std::ranges::contains(deletionPool, view))
        return;

    {
        ViewTally& tally = viewTally();
        std::lock_guard guard(tally.lock);
        tally.freed[view->describe()]++;
        tally.dirty = true;
    }

    Application::deletionPool.push_back(view);
}

void Application::tryDeinitFirstResponder(View* view)
{
    if (!view)
        return;

    // Interrupt current gestures if presented
    for (size_t i = 0; i < currentTouchState.size(); i++)
    {
        if (currentTouchState[i].view == view)
        {
            currentTouchState[i].view->interruptGestures(false);
            currentTouchState[i].view = nullptr;
        }
    }

    if (currentMouseState.view == view)
    {
        currentMouseState.view->interruptGestures(false);
        currentMouseState.view = nullptr;
    }
}

bool Application::loadFontFromFile(std::string fontName, std::string filePath)
{
    // A resolve_asset subscriber may serve the font's bytes; they stay alive
    // with the font (the library reads them in place)
    if (auto& hook = hooks().resolve_asset; hook.active())
    {
        if (std::optional<AssetBlob> served = hook.decide(AssetRef { AssetKind::FONT, filePath }))
        {
            static std::vector<AssetBlob> keep;
            const AssetBlob& blob = *served;
            if (blob && !blob->empty() && Application::loadFontFromMemory(fontName, (void*)blob->data(), blob->size(), false))
            {
                keep.push_back(blob);
                Logger::debug("asset: font \"{}\" ({}) served by a resolve_asset subscriber ({} bytes)", fontName, filePath, blob->size());
                return true;
            }
            Logger::warning("asset: the bytes served for the font \"{}\" ({}) are not a font, reading it as usual", fontName, filePath);
        }
    }
#ifdef USE_LIBROMFS
    // AURORE_ASSET() paths are in the resources built into the program
    if (filePath.starts_with("@res/"))
    {
        try
        {
            auto& font = romfs::get(filePath.substr(5));
            if (font.valid())
                return Application::loadFontFromMemory(fontName, (void*)font.data(), font.size(), false);
        }
        catch (...)
        {
        }
        Logger::warning("Could not load the font \"{}\" ({} is not in the resources)", fontName, filePath);
        hooks().asset_missing.fire(AssetRef { AssetKind::FONT, filePath });
        return false;
    }
#endif
    int handle = nvgCreateFont(Application::getNVGContext(), fontName.c_str(), filePath.c_str());

    if (handle == FONT_INVALID)
    {
        Logger::warning("Could not load the font \"{}\" ({})", fontName, filePath);
        hooks().asset_missing.fire(AssetRef { AssetKind::FONT, filePath });
        return false;
    }

    Application::fontStash[fontName] = handle;
    return true;
}

bool Application::loadFontFromMemory(std::string fontName, void* address, size_t size, bool freeData)
{
    return Application::loadFontFromMemory(fontName, address, size, freeData, 0);
}

bool Application::loadFontFromMemory(std::string fontName, void* address, size_t size, bool freeData, int faceIndex)
{
    int handle = nvgCreateFontMemAtIndex(Application::getNVGContext(), fontName.c_str(), (unsigned char*)address, size, freeData, faceIndex);

    if (handle == FONT_INVALID)
    {
        Logger::warning("Could not load the font \"{}\"", fontName);
        return false;
    }

    Application::fontStash[fontName] = handle;
    return true;
}

void Application::crash(std::string text)
{
    // A dialog that cannot be dismissed, its one button quitting. Shown from
    // the main thread, and whatever blocks the input released: a crash in
    // the middle of a transition must not leave the screen unusable.
    auto show = [text]()
    {
        Logger::error("crash: {}", text);
        Application::blockInputsTokens = 0;
        Application::muteSounds        = false;

        Dialog* dialog = new Dialog(text);
        dialog->setCancelable(false);
        dialog->addButton("hints/exit"_i18n, []()
            { Application::quit(); });
        dialog->open();
    };

    if (std::this_thread::get_id() == mainThreadId)
        show();
    else
        aurore::sync(show);
}

void Application::showServiceFailures()
{
    const std::vector<ServiceFailure> failures = ServiceFailures::list();
    if (failures.empty())
        return; // nothing to say: no line either, the first frame's log stays as it was

    const bool critical = ServiceFailures::anyCritical();
    for (const ServiceFailure& failure : failures)
        Logger::error("services: {} did not start: {} (result {:#x}){}", failure.service, ServiceFailures::codeText(failure.result), failure.result,
            failure.critical ? ", the app needs it" : "");
    Logger::warning("services: {} of them did not start, {}", failures.size(), critical ? "one is needed: the app can only exit" : "the app can go on without them");

    // The text of the dialog: what happened, each service with its code and hint, what comes next
    std::string text = "hints/service_failed"_i18n + "\n\n" + ServiceFailures::describe(failures) + "\n\n"
        + (critical ? "hints/service_failed_critical"_i18n : "hints/service_failed_optional"_i18n);
    Logger::verbose("services: the dialog says: {}", text);

    Dialog* dialog = new Dialog(text);
    dialog->setCancelable(!critical);
    if (!critical)
    {
        dialog->addButton("hints/continue"_i18n, []()
            { Logger::info("services: the user goes on without the failed services"); });
    }
    dialog->addButton("hints/exit"_i18n, []()
        {
            Logger::info("services: the user exits");
            Application::quit(); });
    dialog->open();
}

void Application::blockInputs(bool muteSounds)
{
    Application::muteSounds |= muteSounds;
    Application::blockInputsTokens += 1;
    getGlobalHintsUpdateEvent()->fire();
    Logger::debug("Adding an inputs block token (tokens={})", Application::blockInputsTokens);
}

void Application::unblockInputs()
{
    if (Application::blockInputsTokens > 0)
        Application::blockInputsTokens -= 1;

    if (Application::blockInputsTokens == 0)
        muteSounds = false;

    getGlobalHintsUpdateEvent()->fire();
    Logger::debug("Removing an inputs block token (tokens={})", Application::blockInputsTokens);
}

void Application::setScreenRest(ScreenRestOptions options)
{
    wakeScreen();
    screenRestOptions = std::move(options);
}

ScreenRestPhase Application::getScreenRestPhase()
{
    return screenRestTimer.phase();
}

// The guard lives here, with the counter it holds
CpuBoostGuard::CpuBoostGuard(bool enabled)
    : held(enabled)
{
    if (this->held)
        Application::acquireCpuBoost();
}

CpuBoostGuard::~CpuBoostGuard()
{
    if (this->held)
        Application::releaseCpuBoost();
}

void Application::acquireCpuBoost()
{
    if (!cpuBoostCounter.acquire())
    {
        if (!cpuBoostRefusalLogged.exchange(true))
            Logger::debug("cpu: boost refused, the app is closing");
        return;
    }
    if (Logger::isEnabled(LogLevel::LOG_VERBOSE, "cpu"))
        Logger::verbose("cpu: boost held by {}", cpuBoostCounter.holders());
}

void Application::releaseCpuBoost()
{
    cpuBoostCounter.release();
}

int Application::getCpuBoostHolders()
{
    return cpuBoostCounter.holders();
}

void Application::wakeScreen()
{
    const bool wasDark = screenRestDark.exchange(false);
    if (wasDark || screenRestTimer.phase() == ScreenRestPhase::REST)
    {
        stopScreenRestWatchdog();
        if (platform)
            platform->setPanelPower(true);
        Application::requestRedraw();
        Logger::debug("Screen rest: ended");
        Application::hooks().system_state.fire(SystemState::SCREEN_REST_ENDED);
        if (screenRestOptions.onWake)
            screenRestOptions.onWake();
    }
    screenRestWaitingRelease = false;
    screenRestTimer.reset(restNowMs());
}

bool Application::screenRestFrame()
{
    const bool resting = screenRestTimer.phase() == ScreenRestPhase::REST || screenRestWaitingRelease;
    if (screenRestOptions.idleSeconds <= 0 && !resting && screenRestTimer.phase() == ScreenRestPhase::AWAKE)
        return false;

    const int64_t now = restNowMs();
    screenRestBeat    = now;
    const bool held   = resting ? restInputHeld(Application::platform) : false;
    if (screenRestWaitingRelease && !held)
        screenRestWaitingRelease = false;

    const bool allowed = !screenRestOptions.allowed || screenRestOptions.allowed();
    switch (screenRestTimer.tick(now, (int64_t)(Application::lastInputTime / 1000), held, screenRestOptions.idleSeconds, screenRestOptions.warnSeconds, allowed))
    {
        case ScreenRestTimer::Action::WARN:
            Logger::debug("Screen rest: warning");
            Application::hooks().system_state.fire(SystemState::SCREEN_REST_WARNING);
            if (screenRestOptions.onWarning)
                screenRestOptions.onWarning();
            break;
        case ScreenRestTimer::Action::PANEL_OFF:
            screenRestDark = true;
            if (Application::platform->canSetPanelPower())
            {
                Application::platform->setPanelPower(false);
                startScreenRestWatchdog(Application::platform);
            }
            Logger::debug("Screen rest: started");
            Application::hooks().system_state.fire(SystemState::SCREEN_REST_STARTED);
            if (screenRestOptions.onRest)
                screenRestOptions.onRest();
            break;
        case ScreenRestTimer::Action::PANEL_ON:
            screenRestDark = false;
            stopScreenRestWatchdog();
            Application::platform->setPanelPower(true);
            screenRestWaitingRelease   = held; // the press that woke it is not the screen's
            Application::lastInputTime = getCPUTimeUsec();
            Application::requestRedraw();
            Logger::debug("Screen rest: ended");
            Application::hooks().system_state.fire(SystemState::SCREEN_REST_ENDED);
            if (screenRestOptions.onWake)
                screenRestOptions.onWake();
            break;
        default:
            break;
    }
    return screenRestTimer.phase() == ScreenRestPhase::REST || screenRestWaitingRelease;
}

void Application::setBusyCheck(std::function<bool()> busy)
{
    busyCheck = std::move(busy);
}

bool Application::isSettled()
{
    // A redraw asked for, with redraw on demand or not: a view drawing
    // itself on the clock asks for one until it is done (a scroll bar
    // fading out)
    if (Application::blockInputsTokens != 0 || !Threading::isIdle() || Application::redrawFrames > 0)
        return false;
    if (busyCheck && busyCheck())
        return false;
    // Every ticking but a repeating timer (a clock's refresh, a poll), which
    // runs as long as its screen is open. A waiting one counts: what it
    // starts (a scroll bar fading out) is still to come
    for (Ticking* ticking : Ticking::runningTickings)
        if (!dynamic_cast<RepeatingTimer*>(ticking))
            return false;
    return true;
}

bool Application::isInputBlocks()
{
    return Application::blockInputsTokens > 0;
}

void Application::setSwapInputKeys(bool swap)
{
    swapInputKeys = swap;
    getGlobalHintsUpdateEvent()->fire();
}

// As the web simulator's keys: X, Y, L, R and +/- as written on the
// controller, Shift for the triggers
std::vector<std::pair<AuroreKeyCombination, ControllerButton>> Application::keyMap = {
    { AuroreKeyCombination(AURORE_KBD_KEY_X), BUTTON_X },
    { AuroreKeyCombination(AURORE_KBD_KEY_Y), BUTTON_Y },
    { AuroreKeyCombination(AURORE_KBD_KEY_L), BUTTON_LB },
    { AuroreKeyCombination(AURORE_KBD_KEY_R), BUTTON_RB },
    { AuroreKeyCombination(AURORE_KBD_KEY_L, AURORE_KBD_MODIFIER_SHIFT), BUTTON_LT },
    { AuroreKeyCombination(AURORE_KBD_KEY_R, AURORE_KBD_MODIFIER_SHIFT), BUTTON_RT },
    { AuroreKeyCombination(AURORE_KBD_KEY_P), BUTTON_START },
    { AuroreKeyCombination(AURORE_KBD_KEY_EQUAL, AURORE_KBD_MODIFIER_SHIFT), BUTTON_START },
    { AuroreKeyCombination(AURORE_KBD_KEY_KP_ADD), BUTTON_START },
    { AuroreKeyCombination(AURORE_KBD_KEY_M), BUTTON_BACK },
    { AuroreKeyCombination(AURORE_KBD_KEY_MINUS), BUTTON_BACK },
    { AuroreKeyCombination(AURORE_KBD_KEY_KP_SUBTRACT), BUTTON_BACK },
    { AuroreKeyCombination(AURORE_KBD_KEY_BACKSPACE), BUTTON_B },
};

void Application::mapKey(AuroreKeyCombination key, ControllerButton button)
{
    unmapKey(key);
    keyMap.emplace_back(key, button);
}

void Application::unmapKey(AuroreKeyCombination key)
{
    keyMap.erase(std::remove_if(keyMap.begin(), keyMap.end(), [key](const auto& entry)
                     { return (int)entry.first == (int)key; }),
        keyMap.end());
}

void Application::clearKeyMap()
{
    keyMap.clear();
}

const std::vector<std::pair<AuroreKeyCombination, ControllerButton>>& Application::getKeyMap()
{
    return keyMap;
}

void Application::applyKeyMap(InputManager* inputManager, ControllerState* state)
{
    if (keyMap.empty())
        return;

    // Letters typed in a text field are text
    if (!activitiesStack.empty() && dynamic_cast<EditTextDialog*>(activitiesStack.back()->getContentView()))
        return;

    int mods = 0;
    if (inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_SHIFT) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_SHIFT))
        mods |= AURORE_KBD_MODIFIER_SHIFT;
    if (inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_CONTROL) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_CONTROL))
        mods |= AURORE_KBD_MODIFIER_CTRL;
    if (inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_ALT) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_ALT))
        mods |= AURORE_KBD_MODIFIER_ALT;
    if (inputManager->getKeyboardKeyState(AURORE_KBD_KEY_LEFT_SUPER) || inputManager->getKeyboardKeyState(AURORE_KBD_KEY_RIGHT_SUPER))
        mods |= AURORE_KBD_MODIFIER_META;

    std::erase_if(mappedKeysDown, [inputManager](const auto& held)
        { return !inputManager->getKeyboardKeyState(AuroreKeyCombination(held.first).code); });

    for (const auto& [key, button] : keyMap)
    {
        if (key.mod != mods)
            continue;
        // An app that handles the key itself keeps it
        auto watched = watchedKeysMap.find((int)key);
        if (watched != watchedKeysMap.end() && watched->second > 0)
            continue;
        if (!inputManager->getKeyboardKeyState(key.code))
            continue;
        // In a list that letters search, it may be one
        auto held = mappedKeysDown.find((int)key);
        if (held == mappedKeysDown.end())
            held = mappedKeysDown.emplace((int)key, isKeyTyped(key, button)).first;
        if (!held->second)
            state->buttons[button] = true;
    }

    state->buttons[BUTTON_NAV_UP] |= state->buttons[BUTTON_UP];
    state->buttons[BUTTON_NAV_RIGHT] |= state->buttons[BUTTON_RIGHT];
    state->buttons[BUTTON_NAV_DOWN] |= state->buttons[BUTTON_DOWN];
    state->buttons[BUTTON_NAV_LEFT] |= state->buttons[BUTTON_LEFT];
}

NVGcontext* Application::getNVGContext()
{
    return Application::platform->getVideoContext()->getNVGContext();
}

void Application::setCommonFooter(std::string footer)
{
    Application::commonFooter = footer;
}

std::string* Application::getCommonFooter()
{
    return &Application::commonFooter;
}

void Application::setMaximumUIScale(float scale)
{
    Application::maximumUIScale = scale > 0.0f ? scale : 0.0f;
}

float Application::getMaximumUIScale()
{
    return Application::maximumUIScale;
}

void Application::setWindowSize(int width, int height)
{
    Application::framebufferWidth  = width;
    Application::framebufferHeight = height;
    // With a frame, the app's screen is where the frame puts it
    Application::screenRect   = Application::screenFrame ? Application::screenFrame->layout((float)width, (float)height)
                                                         : Rect(0, 0, (float)width, (float)height);
    width                     = std::max(1, (int)std::lround(Application::screenRect.getWidth()));
    height                    = std::max(1, (int)std::lround(Application::screenRect.getHeight()));
    Application::windowWidth  = width;
    Application::windowHeight = height;

    // Rescale UI
    float uncappedWindowScale = (float)width / (float)ORIGINAL_WINDOW_WIDTH;
    bool uiScaleIsCapped      = Application::maximumUIScale > 0.0f
        && uncappedWindowScale > Application::maximumUIScale;

    Application::windowScale = uiScaleIsCapped ? Application::maximumUIScale : uncappedWindowScale;
    // Uncapped, the content keeps its design width exactly
    Application::contentWidth  = uiScaleIsCapped ? std::ceil((float)width / Application::windowScale) : (float)ORIGINAL_WINDOW_WIDTH;
    Application::contentHeight = std::ceil((float)height / Application::windowScale);

    // In layout units: the scale changed
    bool safeAreaChanged = Application::computeSafeArea();

    for (Activity* activity : Application::activitiesStack)
        activity->onWindowSizeChanged();

    if (safeAreaChanged)
        Application::safeAreaChangedEvent.fire(Application::safeArea);

    aurore::Application::setActiveEvent(true);
}

bool Application::computeSafeArea()
{
    Insets points;
    if (Application::hasSafeAreaOverride)
        points = Application::safeAreaOverride;
    else if (Application::platform)
        points = Application::platform->getSafeAreaInsets();

    // Window points to layout units, as a touch's position
    double factor = 1.0;
    if (Application::platform && Application::platform->getVideoContext())
        factor = Application::platform->getVideoContext()->getScaleFactor();
    if (Application::windowScale > 0)
        factor /= Application::windowScale;

    const float width = Application::contentWidth, height = Application::contentHeight;
    // At most a third of the window from each edge: a platform's nonsense
    // never leaves the content without room
    auto edge = [factor](float value, float margin, float size)
    {
        float units = std::isfinite(value) && value > 0 ? (float)(value * factor) : 0.0f;
        units       = std::max(units, margin);
        // Whole units, without a rounding error's extra one
        units = std::ceil(units - 0.01f);
        return std::clamp(units, 0.0f, std::max(0.0f, (float)std::floor(size / 3)));
    };
    const float overscanX = Application::overscan * width, overscanY = Application::overscan * height;
    Insets units {
        edge(points.top, overscanY, height),
        edge(points.right, overscanX, width),
        edge(points.bottom, overscanY, height),
        edge(points.left, overscanX, width),
    };

    if (units == Application::safeArea)
        return false;
    Logger::info("Safe area: top {}, right {}, bottom {}, left {}", units.top, units.right, units.bottom,
        units.left);
    Application::safeArea = units;
    if (!units.empty())
        Application::safeAreaInUse = true;
    return true;
}

Insets Application::getSafeArea()
{
    return Application::safeArea;
}

void Application::updateSafeArea()
{
    if (!Application::computeSafeArea())
        return;
    for (Activity* activity : Application::activitiesStack)
        activity->applySafeArea();
    Application::requestRedraw();
    Application::setActiveEvent(true);
    Application::safeAreaChangedEvent.fire(Application::safeArea);
}

Event<Insets>* Application::getSafeAreaChangedEvent()
{
    return &Application::safeAreaChangedEvent;
}

void Application::setSafeAreaOverride(const Insets* insets)
{
    Application::hasSafeAreaOverride = insets != nullptr;
    if (insets)
        Application::safeAreaOverride = *insets;
    Application::updateSafeArea();
}

void Application::setOverscan(float fraction)
{
    if (!std::isfinite(fraction))
        fraction = 0.0f;
    Application::overscan = std::clamp(fraction, 0.0f, 0.25f);
    Application::updateSafeArea();
}

float Application::getOverscan()
{
    return Application::overscan;
}

void Application::setScreenFrame(ScreenFrame* frame)
{
    Application::screenFrame.reset(frame);
    if (Application::framebufferWidth > 0 && Application::framebufferHeight > 0)
    {
        Application::setWindowSize((int)Application::framebufferWidth, (int)Application::framebufferHeight);
        Application::getWindowSizeChangedEvent()->fire();
    }
    Application::requestRedraw();
}

ScreenFrame* Application::getScreenFrame()
{
    return Application::screenFrame.get();
}

Rect Application::getScreenRect()
{
    return Application::screenRect;
}

void Application::onWindowResized(int width, int height)
{
    Application::requestRedraw();
    // Trigger event when Window size is stable
    static size_t iter = 0;
    aurore::cancelDelay(iter);
    iter = aurore::delay(100, [width, height]()
        {
            Application::setWindowSize(width, height);
            Application::getWindowSizeChangedEvent()->fire();

            Logger::info("Window size changed to {}x{}, content size: {}x{} windowScale: {}",
                width, height, contentWidth, contentHeight, Application::windowScale);
            aurore::Logger::info("scale factor: {}",
                Application::getPlatform()->getVideoContext()->getScaleFactor()); });
}

void Application::setWindowPosition(int x, int y)
{
    Application::windowXPos = x;
    Application::windowYPos = y;
}

void Application::onWindowReposition(int x, int y)
{
    static size_t iter = 0;
    aurore::cancelDelay(iter);
    iter = aurore::delay(500, [x, y]()
        {
            Logger::info("Window position changed to {}x{}", x, y);
            Application::setWindowPosition(x, y); });
}

std::string Application::getTitle()
{
    return Application::title;
}

GenericEvent* Application::getGlobalFocusChangeEvent()
{
    return &Application::globalFocusChangeEvent;
}

VoidEvent* Application::getGlobalHintsUpdateEvent()
{
    return &Application::globalHintsUpdateEvent;
}

Event<InputType>* Application::getGlobalInputTypeChangeEvent()
{
    return &Application::globalInputTypeChangeEvent;
}

VoidEvent* Application::getRunLoopEvent()
{
    return &Application::runLoopEvent;
}

VoidEvent* Application::getPostFrameEvent()
{
    return &Application::postFrameEvent;
}

VoidEvent* Application::getExitEvent()
{
    return &Application::exitEvent;
}

VoidEvent* Application::getExitDoneEvent()
{
    return &Application::exitDoneEvent;
}

VoidEvent* Application::getWindowSizeChangedEvent()
{
    return &Application::windowSizeChangedEvent;
}

VoidEvent* Application::getWindowCreationDoneEvent()
{
    return &Application::windowCreationDoneEvent;
}

VoidEvent* Application::getWindowShouldCloseEvent()
{
    return &Application::windowShouldCloseEvent;
}

Event<bool>* Application::getWindowFocusChangedEvent()
{
    return &Application::windowFocusChangedEvent;
}

Event<NVGcontext*>* Application::getOverlayDrawEvent()
{
    return &Application::overlayDrawEvent;
}

Event<NVGcontext*>* Application::getUnderlayDrawEvent()
{
    return &Application::underlayDrawEvent;
}

Event<ThemeVariant>* Application::getThemeChangedEvent()
{
    return &Application::themeChangedEvent;
}

void Application::loadThemeBackground()
{
    static bool listening = false;
    if (!listening)
    {
        ThemeImages::getLoadedEvent()->subscribe(&Application::onThemeImageLoaded);
        listening = true;
    }

    ThemeBackground background       = Theme::getBackground(Application::getThemeVariant());
    Application::themeBackgroundSpec = background;
    if (!background.hasImage())
    {
        Application::themeBackground.reset();
        Application::themeBackgroundLoading.reset();
        return;
    }
    int flags                          = background.fit == BackgroundFit::TILE ? NVG_IMAGE_REPEATX | NVG_IMAGE_REPEATY : 0;
    std::shared_ptr<ThemeImage>& shown = Application::themeBackground;
    if (shown && shown->path == background.image && shown->flags == flags)
    {
        Application::themeBackgroundLoading.reset();
        return;
    }
    std::shared_ptr<ThemeImage> image = ThemeImages::load(background.image, flags);
    if (image->state == ThemeImage::State::LOADING)
        Application::themeBackgroundLoading = image;
    else
    {
        Application::themeBackground = image;
        Application::themeBackgroundLoading.reset();
    }
}

void Application::onThemeImageLoaded(const ThemeImage* image)
{
    if (image != Application::themeBackgroundLoading.get())
        return;
    Application::themeBackground = std::move(Application::themeBackgroundLoading);
    Application::themeBackgroundLoading.reset();
    if (!image->ready())
        return;
    // Its colour is known now: the text on it is checked
    ThemeVariant variant = Application::getThemeVariant();
    for (const std::string& warning : Theme::checkBackgroundContrast(variant))
        Logger::warning("theme {}: {}: {}", Theme::getCurrentPath(), variant == ThemeVariant::LIGHT ? "light" : "dark", warning);
    // An image covers the window's material
    Application::applyWindowMaterial();
}

bool Application::hasThemeBackground()
{
    const ThemeImage* image = Application::themeBackground.get();
    return image && image->ready() && image->width > 0 && image->height > 0;
}

void Application::drawThemeBackground(NVGcontext* vg, float x, float y, float width, float height)
{
    if (!Application::hasThemeBackground())
        return;
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width, height);
    nvgFillColor(vg, Application::getTheme().getColor("aurore/clear"));
    // The whole area, square: no fringe to draw, so that two areas side by
    // side have no seam
    nvgShapeAntiAlias(vg, 0);
    nvgFill(vg);
    Application::drawThemeBackgroundImage(vg, x, y, width, height);
    nvgShapeAntiAlias(vg, 1);
    ThemeDecorations::drawStrips(vg, x, y, width, height);
}

void Application::drawThemeBackground(NVGcontext* vg, float x, float y, float width, float height, float radius)
{
    if (!Application::hasThemeBackground())
        return;
    if (radius <= 0.0f)
        return Application::drawThemeBackground(vg, x, y, width, height);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, width, height, radius);
    nvgFillColor(vg, Application::getTheme().getColor("aurore/clear"));
    // The whole area, square: no fringe to draw
    nvgShapeAntiAlias(vg, 0);
    nvgFill(vg);
    nvgShapeAntiAlias(vg, 1);
    Application::drawThemeBackgroundImage(vg, x, y, width, height, radius);
    // The strips have straight edges: in the corners' square, over the image
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y + radius, width, height - 2 * radius);
    ThemeDecorations::drawStrips(vg, x, y, width, height);
    nvgRestore(vg);
}

void Application::blendThemeBackground(NVGcontext* vg, float x, float y, float width, float height, float alpha)
{
    if (!Application::hasThemeBackground() || alpha <= 0.0f)
        return;
    if (alpha >= 1.0f)
        return Application::drawThemeBackground(vg, x, y, width, height);
    const ThemeBackground& background = Application::themeBackgroundSpec;
    nvgShapeAntiAlias(vg, 0);
    // Each layer blended at alpha would show the ones under it: the clear
    // colour is left out where the image hides it, and the image's share is
    // what the veil over it leaves to it
    float imageAlpha = alpha;
    if (background.fit == BackgroundFit::COVER || background.fit == BackgroundFit::TILE)
    {
        const float veil = Application::getTheme().getColor("aurore/background").a * background.dim * alpha;
        imageAlpha       = 1.0f - (1.0f - alpha) / (1.0f - veil);
    }
    else
    {
        NVGcolor clear = Application::getTheme().getColor("aurore/clear");
        clear.a *= alpha;
        nvgBeginPath(vg);
        nvgRect(vg, x, y, width, height);
        nvgFillColor(vg, clear);
        nvgFill(vg);
    }
    Application::drawThemeBackgroundImage(vg, x, y, width, height, 0.0f, imageAlpha, alpha);
    nvgShapeAntiAlias(vg, 1);
    nvgSave(vg);
    nvgGlobalAlpha(vg, alpha);
    ThemeDecorations::drawStrips(vg, x, y, width, height);
    nvgRestore(vg);
}

// The background image as background_fit says, then its veil, over the
// clear colour and under the screens: the part over x, y, width, height
void Application::drawThemeBackgroundImage(NVGcontext* vg, float areaX, float areaY, float areaWidth, float areaHeight, float radius,
    float imageAlpha, float veilAlpha)
{
    if (!Application::hasThemeBackground())
        return;
    const ThemeImage* image           = Application::themeBackground.get();
    const ThemeBackground& background = Application::themeBackgroundSpec;
    float width = Application::contentWidth, height = Application::contentHeight;
    float w = (float)image->width, h = (float)image->height;
    float x = 0, y = 0;
    switch (background.fit)
    {
        case BackgroundFit::COVER:
        case BackgroundFit::CONTAIN:
        {
            float scale = background.fit == BackgroundFit::COVER ? std::max(width / w, height / h) : std::min(width / w, height / h);
            w *= scale;
            h *= scale;
            x = (width - w) / 2;
            y = (height - h) / 2;
            break;
        }
        case BackgroundFit::CENTER:
            x = std::round((width - w) / 2);
            y = std::round((height - h) / 2);
            break;
        case BackgroundFit::TILE:
            break;
    }

    // The image where it is (all over the window when tiled), in the area
    float left = areaX, top = areaY, right = areaX + areaWidth, bottom = areaY + areaHeight;
    if (background.fit != BackgroundFit::TILE)
    {
        left   = std::max(left, x);
        top    = std::max(top, y);
        right  = std::min(right, x + w);
        bottom = std::min(bottom, y + h);
    }
    if (right > left && bottom > top)
    {
        nvgBeginPath(vg);
        if (radius > 0.0f)
            nvgRoundedRect(vg, left, top, right - left, bottom - top, radius);
        else
            nvgRect(vg, left, top, right - left, bottom - top);
        nvgFillPaint(vg, nvgImagePattern(vg, x, y, w, h, 0, image->texture, imageAlpha));
        nvgFill(vg);
    }

    if (background.dim > 0.0f)
    {
        NVGcolor veil = Application::getTheme().getColor("aurore/background");
        veil.a *= background.dim * veilAlpha;
        nvgBeginPath(vg);
        if (radius > 0.0f)
            nvgRoundedRect(vg, areaX, areaY, areaWidth, areaHeight, radius);
        else
            nvgRect(vg, areaX, areaY, areaWidth, areaHeight);
        nvgFillColor(vg, veil);
        nvgFill(vg);
    }
}

void Application::checkThemeChanged()
{
    ThemeVariant variant = Application::getThemeVariant();
    uint64_t generation  = Theme::getGeneration();
    if (generation == Application::themeGeneration && variant == Application::themeVariant)
        return;
    Application::themeGeneration = generation;
    Application::themeVariant    = variant;

    Application::loadThemeBackground();
    ThemeDecorations::update(variant);
    Application::applyWindowMaterial();
    for (Activity* activity : Application::activitiesStack)
        if (View* view = activity->getContentView())
            view->onThemeChanged();
    Application::notificationManager->onThemeChanged();

#ifdef __SWITCH__
    // The console records its clear colour once (deko3d): again. Not
    // elsewhere: setThemeVariant is the app's choice, which stops a desktop
    // following the system's.
    Application::platform->setThemeVariant(variant);
#endif

    Application::themeChangedEvent.fire(variant);
    Application::requestRedraw();
}

type_scale::Role Application::getTypeRole(std::string_view name)
{
    auto it = Application::currentRoles.find(std::string(name));
    if (it != Application::currentRoles.end())
        return it->second;
    if (!type_scale::isRole(name))
        Logger::warning("Type role \"{}\" is not one of the scale's, using the body", name);
    return type_scale::neutral(name);
}

bool Application::loadFontWeight(const std::string& base, int weight, void* data, size_t size, int faceIndex)
{
    int font = Application::getFont(base);
    if (font == FONT_INVALID || !data || size == 0)
    {
        Logger::warning("Font weight {}: the font \"{}\" is not loaded, or there is no face", weight, base);
        return false;
    }
    weight                                     = type_scale::clampWeight(weight);
    Application::staticFaces[{ font, weight }] = { data, size, faceIndex };
    // What another weight of it drew with may be this one now
    std::erase_if(Application::weightFonts, [font](const auto& face)
        { return face.first.first == font; });
    Logger::debug("Font \"{}\" has a static face at weight {} ({} bytes)", base, weight, size);
    return true;
}

// The static face nearest to a weight, as CSS picks one: for bold text the heavier ones first, then
// the lighter ones down to 500; for light text the lighter ones first. 400, the font itself: none.
int Application::nearestStaticWeight(int font, int weight)
{
    const auto has = [font](int candidate)
    { return Application::staticFaces.contains({ font, candidate }); };
    if (has(weight))
        return weight;
    if (weight > 500)
    {
        for (int heavier = weight + 100; heavier <= 900; heavier += 100)
            if (has(heavier))
                return heavier;
        for (int lighter = weight - 100; lighter >= 500; lighter -= 100)
            if (has(lighter))
                return lighter;
    }
    else if (weight < 400)
    {
        for (int lighter = weight - 100; lighter >= 100; lighter -= 100)
            if (has(lighter))
                return lighter;
        for (int heavier = weight + 100; heavier < 400; heavier += 100)
            if (has(heavier))
                return heavier;
    }
    return 400;
}

void Application::addWeightFallbacks(int font, int face, int weight)
{
    NVGcontext* vg = Application::getNVGContext();
    std::vector<int> regular;
    for (int i = 0, other; (other = nvgGetFallbackFont(vg, font, i)) != FONT_INVALID; i++)
        regular.push_back(other);

    // The bold of a font may have fewer characters than its regular: those come from the regular,
    // then what neither has from the fallbacks at the same weight, and at their own after them
    std::vector<int> order = { font };
    for (int other : regular)
        order.push_back(Application::getFontForWeight(other, weight));
    order.insert(order.end(), regular.begin(), regular.end());
    std::set<int> added = { face };
    for (int other : order)
        if (added.insert(other).second)
            nvgAddFallbackFontId(vg, face, other);
}

int Application::getFontForWeight(int font, int weight)
{
    weight = type_scale::clampWeight(weight);
    if (font == FONT_INVALID || weight == 400)
        return font;
    auto found = Application::weightFonts.find({ font, weight });
    if (found != Application::weightFonts.end())
        return found->second;

    NVGcontext* vg = Application::getNVGContext();
    if (!Application::staticFaces.contains({ font, weight }))
        Application::platform->getFontLoader()->loadWeight(font, weight);
    // Two fonts may be the fallback of each other: the one asked again meanwhile is drawn as it is
    Application::weightFonts[{ font, weight }] = font;

    int result = font;
    if (auto fixed = Application::staticFaces.find({ font, weight }); fixed != Application::staticFaces.end())
    {
        const std::string id = "static@" + std::to_string(font) + "@" + std::to_string(weight);
        int face             = nvgCreateFontMemAtIndex(vg, id.c_str(), (unsigned char*)fixed->second.data, (int)fixed->second.size, false, fixed->second.faceIndex);
        if (face != FONT_INVALID)
        {
            Application::addWeightFallbacks(font, face, weight);
            Application::platform->getFontLoader()->rasterizeWeight(font, face, weight);
            Application::weightFonts[{ font, weight }] = face;
            Logger::debug("Font {}: static face at weight {} ({})", font, weight, face);
            return face;
        }
        Logger::warning("Font {}: the static face for weight {} could not be read", font, weight);
    }
    int size = 0, index = 0;
    const unsigned char* data = nvgGetFontData(vg, font, &size, &index);
    float low = 0, def = 0, high = 0;
    const bool axis = nvgFontAxis(vg, font, "wght", &low, &def, &high) != 0; // FreeType builds only
    if (data && font_provider::isVariable(data, (size_t)size))
    {
        // The nearest weight the axis has (a variable font from 300 to 700 asked for 900 gives 700)
        const float wanted   = axis ? std::clamp((float)weight, low, high) : (float)weight;
        const std::string id = "variable@" + std::to_string(font) + "@" + std::to_string(weight);
        int face             = nvgCreateFontMemAtIndex(vg, id.c_str(), const_cast<unsigned char*>(data), size, false, index);
        const bool varied    = face != FONT_INVALID && axis && nvgSetFontVariation(vg, face, "wght", wanted);
        // The system's rasterizer sets the axis too, with or without FreeType
        const bool drawn = face != FONT_INVALID && Application::platform->getFontLoader()->rasterizeWeight(font, face, weight);
        if (varied || drawn)
        {
            Application::addWeightFallbacks(font, face, weight);
            result = face;
            Logger::debug("Font {}: variable face at weight {} (axis {}..{}, asked {}{})", font, wanted, low, high, weight, drawn ? ", drawn by the system" : "");
        }
        else if (axis)
            Logger::warning("Font {}: could not set the weight axis to {}, drawn at its default", font, wanted);
        else
            Logger::debug("Font {}: a variable font whose axes this build cannot set, drawn at its default", font);
    }
    else if (const int nearest = Application::nearestStaticWeight(font, weight); nearest != 400 && nearest != weight)
    {
        result = Application::getFontForWeight(font, nearest);
        Logger::debug("Font {}: no face at weight {}, drawn at {}", font, weight, nearest);
    }
    else
        Logger::verbose("Font {}: one weight only, weight {} is drawn as the font is", font, weight);
    Application::weightFonts[{ font, weight }] = result;
    return result;
}

int Application::getFont(std::string fontName)
{
    if (!Application::fontStash.contains(fontName))
        return FONT_INVALID;

    return Application::fontStash[fontName];
}

bool Application::addFontFallback(const std::string& font, const std::string& fallback)
{
    int base  = Application::getFont(font);
    int other = Application::getFont(fallback);
    if (base == FONT_INVALID || other == FONT_INVALID || base == other)
        return false;
    return nvgAddFallbackFontId(Application::getNVGContext(), base, other) != 0;
}

int Application::getDefaultFont()
{
    // Looked up for each label, not once: an app may register another font
    // under that name while it runs (a language with its own font), and the
    // labels made after it use it.
#ifdef __SWITCH__
    return Application::getFont(FONT_CHINESE_SIMPLIFIED);
#else
    return Application::getFont(FONT_REGULAR);
#endif
}

bool Application::XMLViewsRegisterContains(std::string name)
{
    return Application::xmlViewsRegister.contains(name);
}

std::vector<std::string> Application::getXMLViewNames()
{
    std::vector<std::string> names;
    for (const auto& entry : Application::xmlViewsRegister)
        names.push_back(entry.first);
    return names;
}

View* Application::createView(const std::string& name)
{
    if (auto& hook = hooks().view_factory; hook.active())
    {
        if (auto answer = hook.decide(name))
        {
            if (*answer)
            {
                Logger::verbose("view: \"{}\" made by a subscriber of the view_factory hook", name);
                return *answer;
            }
            Logger::warning("view: a view_factory subscriber answered a null view for \"{}\", the register makes it", name);
        }
        else
            Logger::verbose("view: no view_factory subscriber answered for \"{}\"", name);
    }

    auto found = Application::xmlViewsRegister.find(name);
    if (found == Application::xmlViewsRegister.end())
    {
        Logger::debug("view: \"{}\" is not in the register", name);
        return nullptr;
    }
    {
        ViewTally& tally = viewTally();
        std::lock_guard guard(tally.lock);
        tally.made[name]++;
        tally.dirty = true;
    }
    return found->second();
}

XMLViewCreator Application::getXMLViewCreator(std::string name)
{
    return Application::xmlViewsRegister[name];
}

void Application::registerBuiltInXMLViews()
{
    Application::registerXMLView("aurore:Box", Box::create);
    Application::registerXMLView("aurore:Rectangle", Rectangle::create);
    Application::registerXMLView("aurore:AppletFrame", AppletFrame::create);
    Application::registerXMLView("aurore:Label", Label::create);
    Application::registerXMLView("aurore:TabFrame", TabFrame::create);
    Application::registerXMLView("aurore:Sidebar", Sidebar::create);
    Application::registerXMLView("aurore:Header", Header::create);
    Application::registerXMLView("aurore:ScrollingFrame", ScrollingFrame::create);
    Application::registerXMLView("aurore:HScrollingFrame", HScrollingFrame::create);
    Application::registerXMLView("aurore:RecyclerFrame", RecyclerFrame::create);
    Application::registerXMLView("aurore:RecyclingGrid", RecyclingGrid::create);
    Application::registerXMLView("aurore:HRecyclerFrame", HRecyclerFrame::create);
    Application::registerXMLView("aurore:Image", Image::create);
    Application::registerXMLView("aurore:Padding", Padding::create);
    Application::registerXMLView("aurore:Button", Button::create);
    Application::registerXMLView("aurore:IconButton", IconButton::create);
    Application::registerXMLView("aurore:CheckBox", CheckBox::create);
    Application::registerXMLView("aurore:Slider", Slider::create);
    Application::registerXMLView("aurore:BottomBar", BottomBar::create);
    Application::registerXMLView("aurore:ProgressSpinner", ProgressSpinner::create);
    Application::registerXMLView("aurore:ProgressBar", ProgressBar::create);
    Application::registerXMLView("aurore:SegmentedControl", SegmentedControl::create);

    // Cells
    Application::registerXMLView("aurore:DetailCell", DetailCell::create);
    Application::registerXMLView("aurore:RadioCell", RadioCell::create);
    Application::registerXMLView("aurore:BooleanCell", BooleanCell::create);
    Application::registerXMLView("aurore:SelectorCell", SelectorCell::create);
    Application::registerXMLView("aurore:InputCell", InputCell::create);
    Application::registerXMLView("aurore:InputNumericCell", InputNumericCell::create);
    Application::registerXMLView("aurore:SliderCell", SliderCell::create);

    // Widgets
    Application::registerXMLView("aurore:Account", AccountWidget::create);
    Application::registerXMLView("aurore:Battery", BatteryWidget::create);
    Application::registerXMLView("aurore:Wireless", WirelessWidget::create);
}

void Application::registerXMLView(std::string name, XMLViewCreator creator)
{
    Application::xmlViewsRegister[name] = creator;
}

} // namespace aurore
