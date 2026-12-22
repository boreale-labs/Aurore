# Environment variables

Every environment variable Aurore reads, in one place. None is needed: each one turns on a debugging aid, overrides what the system says, or steers the tests. They are read on the desktop (Windows, macOS, Linux) unless the table says otherwise; the consoles have no environment to set.

A flag is on when it is set to anything but `0` (Cadran's: `1`, `true` or `yes`).

## The library

| Variable | Read by | Effect |
| --- | --- | --- |
| `AURORE_INSPECTOR` | `Application::init()` | `1` turns the [inspector](inspector.md) on (F12, or L3 + R3), `0` off, even in a build made with `-DAURORE_INSPECTOR=ON` |
| `AURORE_HOT_RELOAD` | `Application::init()` | `1` turns [hot reload](hot_reload.md) on; a folder (`$PWD/resources`) also reads the XML from there instead of the copy next to the program. Not on the consoles |
| `AURORE_PROFILE` | `Profiler` | `1` measures every frame and logs averages every 120 frames ([testing.md](testing.md#the-bench)). Not on the Switch nor in a browser |
| `AURORE_SAFE_AREA` | `Application::init()` | A [safe area](safe-areas.md) in place of the platform's, in the window's unit: `top,right,bottom,left` as a CSS padding (`47,0,34,0`, `0,48`, `30`), a phone's notch or a TV seen on the desktop |
| `AURORE_REDRAW_DEBUG` | `Application::init()` | `1` checks redraw on demand: each frame it skips is drawn anyway and compared, a difference logged as a warning (`Application::setRedrawDebug`, OpenGL only). Not on the Switch nor in a browser |
| `AURORE_SETTLE_FILE` | `Application::init()` | A file the main loop rewrites on every loop with its number and whether the screen has settled (`<loop> <0|1>`, `Application::isSettled()`): a test driving the app from outside waits on it instead of a fixed pause ([testing.md](testing.md#from-outside-the-app)) |
| `AURORE_RESOURCES_DIR` | libromfs | With the resources built in (`-DAURORE_LIBROMFS=ON`): a folder laid out like `resources/` whose files are read before the built-in ones, so changed XML, pictures or translations need only a restart |
| `AURORE_THEME` | the desktop platform | `DARK` starts in the dark variant, anything else in the light one, instead of the system's mode (which SDL3 otherwise follows while the app runs). The preferences' theme (`ui::Prefs::theme`, dark by default) is applied over it: the demo maps `AURORE_THEME=LIGHT` onto them. `AURORE_THEME` wins when both are set |
| `AURORE_DENSITY` | `Application::init()` | The [density](styles.md#density-of-the-lengths) at start: `comfortable`, `compact`, `dense` or a number from 0.5 to 1.5 (`Application::setDensity`); anything else is logged and ignored |
| `AURORE_SIMULATE` | the demo's `main()` | The console the demo simulates on the desktop (`switch`, `vita`, `ps4`, `3ds`, `phone`; `desktop` or unset for none), as `--simulate` does ([platforms.md](platforms.md#simulated-platforms)); anything else is logged and ignored |
| `AURORE_PRESET` | `Application::init()` | `small` lays the screens out as on a small screen (`PRESET_SMALL_SCREEN`: 480x360 units, dense, the text 1.25 times larger), `standard` as usual, over the app's and the platform's preset ([styles.md](styles.md#screen-width)); anything else is logged and ignored |
| `AURORE_PROFILE` | `Application::init()` | Forces a [platform profile](profiles.md) by id (`boreale`, `aurore`, `switch`… or a registered one), over the app's and the user's; the demo's `--profile <id>` does the same. An id nobody registered is logged and skipped. A value that does not start with a letter (`1`) is the Profiler's switch above, not an id, and forces nothing |
| `AURORE_SYSTEM_SOUNDS` | `Application::init()` | `1` plays the system's own sounds (its alert, Android's touch sounds), as `Application::setSystemSounds(true)` does ([profiles.md](profiles.md#sounds-sounds--system-pack-none)) |
| `AURORE_DESIGN_SIZE` | `Application::init()` | The design size in layout units, `480x360` for instance, instead of 1280x720 (`Application::ORIGINAL_WINDOW_WIDTH` and `HEIGHT`): a small screen's layout and [width class](styles.md#screen-width) tried in a window. From 160x120 to 7680x4320; anything else is logged and ignored |
| `AURORE_LANG` | the desktop platform | The language, when the app did not set `Platform::APP_LOCALE_DEFAULT`: a name as Aurore spells it (`fr`, `zh-Hant`, `es-419`) or as a system does (`fr_FR.UTF-8`). It wins over the system's language under GLFW and SDL alike |
| `LANGUAGE`, `LC_ALL`, `LC_MESSAGES`, `LANG` | the GLFW platform, on Linux | The system's language, the first one set (and not `C` or `POSIX`); in `LANGUAGE`, the first of a list (`fr:en`). Not read when `AURORE_LANG` is set. (Windows: the display language and its region; macOS: the first preferred language) |
| `SteamDeck` | the desktop platform, on Linux | Set by Steam on a Steam Deck: the screen's brightness through the Deck's backlight, links opened and the keyboard shown through Steam (GLFW) |
| `systemroot` | the desktop fonts, on Windows | Where Windows' fonts are (`C:\Windows\Fonts`), for Chinese, Japanese and Korean |

The debugging aids above (`AURORE_INSPECTOR`, `AURORE_HOT_RELOAD`, `AURORE_PROFILE`, `AURORE_SAFE_AREA`, `AURORE_REDRAW_DEBUG`, `AURORE_SETTLE_FILE`) are read only in a build made with `AURORE_DEV_TOOLS`. It is `AUTO` by default: on, except in `Release` and `MinSizeRel` builds, where these variables do nothing. `-DAURORE_DEV_TOOLS=ON` reads them in a release build too (a simulator built in `Release`), `OFF` in none ([hot reload](hot_reload.md#turning-it-on)). Their functions (`Application::setInspectorEnabled`, `setHotReload`, `Profiler::setEnabled`, `setSafeAreaOverride`, `setRedrawDebug`, `isSettled`) work in every build.

## Cadran

[Cadran](cadran.md)'s flags help tests and screenshots of an app. They are read through `ui::env_flag("NAME")`, which reads `AURORE_NAME` in a build with `AURORE_DEV_TOOLS` (above: not a `Release` one, by default); an app that sets `ui::hooks::get().env_flag` answers them itself in every build (its own variables, a test's settings). On the Switch they are all off.

| Variable | Effect |
| --- | --- |
| `AURORE_REDUCE_MOTION` | `1`: no movement, as if the system asked for it (every duration 0, `Application::getReduceMotion()` true); for captures and tests ([profiles.md](profiles.md), Motion) |
| `AURORE_WINDOW_MATERIAL` | `none`, `mica`, `mica-alt`, `acrylic` or `blur`: what the system draws behind the window, in place of the profile's choice ([profiles.md](profiles.md#window-material-window), the first three on Windows 11, `blur` on Linux under KWin) |
| `AURORE_STILL_FOCUS` | The focus glow and every movement held still (`Application::getReduceMotion()` is then true), and a list's scroll indicator that hides itself never drawn |
| `AURORE_CADRAN_NOGLOW` | No background glow on the screens |
| `AURORE_FOCUS_LOG` | Each focused line logged by its title |
| `AURORE_CUT_TEXT` | Every label cut short ("…") written to `cut_text.txt` |
| `AURORE_DOCKED` | The console on its dock: larger text when the text size is "auto" |
| `AURORE_BATTERY` | The console in hand, on battery: the lighter effects when they are "auto" |

## The test harness

Read by the [test harness](testing.md) (`-DAURORE_BUILD_TESTS=ON`) and the demo's tests.

| Variable | Effect |
| --- | --- |
| `AURORE_TEST_REFERENCES` | The folder of the reference screenshots, when the test's options name none (default `references`) |
| `AURORE_TEST_OUTPUT` | The folder the screenshots and their differences are written to (default `test-output`) |
| `AURORE_TEST_UPDATE` | `1` writes every reference again from the screenshots taken, to commit after looking at them |
| `CI` | Set (as on GitHub Actions): a missing reference fails instead of being written |
| `AURORE_HEADLESS_WINDOW` (older name `AURORE_HEADLESS_GLFW`) | `1` draws in a hidden SDL3 or GLFW window instead of EGL's surfaceless context (needs a display) |
| `AURORE_DECOR_SHOTS` | `tests/unit/demo_tests.cpp` only: a folder where the case of the theme decorations saves a picture of each kind of particles |

## Names

Every variable starts with `AURORE_`. `AURORE_RESOURCES_DIR` belongs to the bundled libromfs; the CMake variable `AURORE_RESOURCES_ROOT`, the folder that holds `resources/` on a desktop, is another thing. The build options are `AURORE_` too, see [platforms.md](platforms.md#options-for-every-platform): those are set when building, not in the environment.

