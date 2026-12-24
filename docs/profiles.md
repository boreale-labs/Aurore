# Platform profiles

A profile describes how the interface looks and behaves **as a whole**, as data: which variant of each component it uses, a few behavior rules, and which resources it asks the system for. Themes change colors and metrics; a profile changes the *form* (a rail or a side list, a centered dialog or a sheet, a focus ring or a fill). What an app gets without choosing is `boreale`, [Cadran](cadran.md)'s look. Every system has its own, built in: `windows`, `macos`, `gnome`, `kde`, `android` and `ios`, the browser's, the consoles' `switch`, `vita`, `3ds` and `ps4`. An app chooses one, offers them to its user, or writes its own.

The sections of a profile file read so far: `[components]` (the first variants), `[colors]`, `[light]` and `[dark]` (see [Colours](#colours-colors-light-dark)), `[metrics]` (the built-in `switch` profile), `[type]` (the type scale, below), `[motion]` (the native profiles: see Motion below), `[scroll]` (the native profiles: see Scrolling below), `[providers] accent`, `[providers] font` and `[providers] rasterizer` (see [fonts](fonts.md)), `[providers] icons` (see [Icons](#icons)), `[providers] window` (see [Window material](#window-material-window)) and `[providers] sounds`, and `[behavior]` `glyphs`, `confirm`, `caret`, `pointer` and `haptics` ([Feedback](#feedback-behavior)), `type-ahead` and `type-ahead-dropdown` ([Typing in a list](#typing-in-a-list)). A key Aurore does not know yet changes nothing.

## Which profile applies

Strongest first:

1. `AURORE_PROFILE=<id>` or `Application::forceProfile(id)` (the demo's `--profile <id>`): for captures and tests on the desktop, like `AURORE_PRESET` and `--simulate`.
2. `Application::setProfile(id)`: the app's, for a look it imposes.
3. `Application::setUserProfile(id)`: the user's "Appearance" choice, kept by the app like the theme.
4. `boreale`, the default: [Cadran](cadran.md)'s look, the same on every platform.
5. `aurore`, the neutral profile, for a build whose `boreale` could not be read: the core's own look, no variant, no provider. It is built in and a file cannot replace it.

The platform's own profile is never applied by itself. `Platform::getNativeProfile()` (a console's: `switch`, `vita`, `3ds`, `ps4`; `aurore` elsewhere) and `Application::getSystemProfile()` (a desktop's or a phone's) name the one an app offers as "Native" in its "Appearance" setting, and passes to `setUserProfile()`.

An id that is not registered is skipped (logged as a warning) and the next one serves. All of them go before `Application::init()`; after it, `setUserProfile()` or `registerProfile()` then `refreshProfile()` choose again. `Application::getProfileId()` and `getProfile()` give the one in use, its inheritance filled in.

A user's theme file stacks **above** the profile: the profile sets the form, the theme the tint.

## Built-in profiles

`boreale` (`library/lib/cadran/profiles/boreale.theme`, GPLv3 as Cadran) is the look of every app that chooses nothing: the neutral profile plus one line, `[components] screens = cadran`, which has [Cadran dress the screens](#who-dresses-the-screens). The reference pictures of the demo are drawn with it. [`mosaique`](#the-mosaic-look-mosaique) and [`horizon`](#the-horizon-look-horizon) are the other ones of Cadran, which an app offers.

`switch` (`resources/profiles/switch.theme`) is the look the console has had since borealis: every metric of the core's table (`core/style.cpp`) is written in its `[metrics]`, and `[components]` names its forms (`sidebar = list`, `focus = ring`, `hints = footer`). Choosing it changes nothing on a screen at rest, only how it moves ([Motion](#motion-motion)) (`tests/unit/profile_switch_tests.cpp` checks every metric, and a layout drawn with and without it is the same picture). The file is compiled into the library by `library/cmake/AuroreProfiles.cmake`, so every app has the profile whatever resources it ships; a new `resources/profiles/<id>.theme` is built in the same way after CMake runs again. The Switch platform's `getNativeProfile()` returns `switch`.

`vita`, `3ds` and `ps4` (`resources/profiles/vita.theme`, `3ds.theme`, `ps4.theme`) are the consoles' profiles, inspired by their system interface and nothing more (no logo, no icon, no sound, no console font). Each platform returns its own from `getNativeProfile()`, for the app that offers it, and `--profile vita`, `3ds` or `ps4` draws it on the desktop, with `--simulate` for the screen:

| Profile | Forms (`[components]`) | Glyphs | What fits the hardware |
|---|---|---|---|
| `vita` | `sidebar = list`, `dialog = center`, `button = pill`, `focus = fill`, `toast = top-right` | `playstation` | The LiveArea's rounded bubbles on a dark ground; a narrower list (330) for the 960x544 screen |
| `3ds` | `sidebar = list`, `dialog = sheet`, `button = rect`, `focus = fill`, `toast = bottom-center` | `nintendo` | The one 320x240 touch screen at the small-screen preset: a 200 list, tight paddings, 48-unit touch rows, the dialog docked to the bottom. The header title already goes to the top screen ([platforms.md](platforms.md)) |
| `ps4` | `sidebar = tabbar`, `dialog = center`, `button = rect`, `focus = fill`, `toast = top-right` | `playstation` | A row of tabs on top, as the system's row of icons, on the 1920x1080 screen; a small corner radius |

None writes `confirm`: the validate button stays the platform's (the console's region). `tests/unit/profile_hardware_tests.cpp` checks the forms, the glyph set, that every metric is one the core has, and a picture of each at its console's size (`tests/references/profile_vita.png`, `profile_3ds.png`, `profile_ps4.png`).

## Windows, macOS, GNOME

Three profiles that look like the desktop they are named after, **inspired by** it: proportions, hierarchy and behavior, never a logo, an icon, a sound or a font of the system bundled (the fonts are read from the system, with Inter as the last resort). None is the default: the default stays `boreale`, and an app offers them as the user's "Appearance: Native" choice with `Application::setUserProfile(Application::getSystemProfile())` (then `refreshProfile()`), or the demo's `--profile windows`.

| Profile | Components | Look | Font and accent |
|---|---|---|---|
| `windows` | sidebar `navigation-view`, list `fluent`, dialog `fluent`, toast `fluent`, button `fluent`, focus `ring-double` | Fluent-like: its neutral grays, 40 px rows, 14 px text, radius 4 and 8, 32 px buttons, a double keyboard ring | `segoe-ui-variable`, `segoe-ui`, `inter`; accent from the registry |
| `macos` | sidebar `list`, dialog `sheet-top`, toast `top-right`, button `pill`, focus `ring-thin` | System Settings-like: a flat source list, a sheet hanging from the top of the window, 13 px text, rounded controls | `system-ui` (CoreText), `inter`; accent `AppleAccentColor` |
| `gnome` | sidebar `navigation-sidebar`, header `adwaita`, list `adwaita`, dialog `adwaita`, toast `bottom-pill`, button `adwaita`, focus `ring-inset` | libadwaita-like: its grays, 34 px buttons of radius 9 in bold, 15 px text, menus of radius 15, a dark pill at the bottom for a toast | `sans-serif` (fontconfig), `inter`; accent from the portal |

Each says `glyphs = auto` (the pad's pictures when one is plugged, the keyboard's otherwise) and `accent = system`. `windows`, `gnome` and `kde` bring their own [colours](#colours-colors-light-dark); `macos` writes none (the theme and the system's accent tint it). `Application::getSystemProfile()` (`Platform::getSystemProfile()`) names the one that matches the desktop: `windows` on Windows, `macos` on macOS, `kde` on Linux under KDE and `gnome` on any other desktop (`XDG_CURRENT_DESKTOP` read by `desktopProfileFor`), `ios` on iOS and tvOS, empty elsewhere (Android and the web say `android` and `web`: see below). It is never applied by itself, as `Platform::getNativeProfile()` (the console's own look). `tests/unit/profile_native_n7_tests.cpp` checks the files (known keys, variants and providers) and keeps a reference picture for each.

A profile's `[metrics]` sit in the style in this order, the last one winning: the core's table, the profile, Cadran's sizes when it [dresses the screens](#who-dresses-the-screens), what the code or the app sets with `addMetric` / `addLength`, then the theme file's `[metrics]`. A value that is not a number is skipped with a warning.

## KDE, Android, iOS and web

Four more built-in profiles (`resources/profiles/{kde,android,ios,web}.theme`), each named by its platform's `getSystemProfile()` (never applied by itself: an app's "Appearance: Native" choice passes it to `setUserProfile()`, and `AURORE_PROFILE` forces any of them). They are **inspired by** the system's own interface, with none of its fonts, icons, sounds or logos: the fonts are the ones the system gives at run time, the icons the platform's own set where there is a free one (see Icons).

| Profile | Named by `getSystemProfile()` when | Forms | Text font | Accent |
|---|---|---|---|---|
| `kde` | Linux whose `XDG_CURRENT_DESKTOP` lists `KDE` (`desktopProfileFor()`) | `sidebar = global-drawer`, `header = breeze`, `list = breeze`, `dialog = breeze`, `toast = breeze`, `button = breeze`, `focus = frame`, Breeze's own colours; denser metrics (5 px radius, 300 wide sidebar, 48 high rows, 34 px buttons, 29 px menu items) | fontconfig's `sans-serif` | the portal's |
| `android` | the Android platform | `sidebar = navigation-bar`, `list = material`, `dialog = material`, `toast = snackbar`, `button = material`, `menu = material`, `dropdown = material`, `focus = ring-material`; Material 3's own [colours](#colours-colors-light-dark) | `roboto` | the dynamic colour |
| `ios` | iOS and tvOS | `sidebar = tab-bar-bottom`, `header = large-title`, `dialog = sheet`, `button = pill`, `focus = ring-thin` | `system-ui` (SF through CoreText) | the system's blue |
| `web` | a browser (Emscripten) | `boreale`'s look (`screens = cadran`, `metrics` empty) | Inter (the canvas cannot reach `system-ui`) | the page's |

Android's and iOS's providers were written from the platforms' documentation and are covered by the host tests of their parsers, not run on a device. `tests/unit/profile_kde_android_ios_web_tests.cpp` covers the forms, the metrics and a drawn screen and dialog per profile (`tests/references/profile_<id>_*.png`); `ctest -R host_system_appearance` the accent parsers.

## The type scale

A profile's `[type]` gives a size, a line height (both in logical pixels) and a weight for each role of text: `size, line, weight`, such as `body = 14, 20, 400`. The weight and the line may be left out (400, and 1.4 times the size).

| Role | Is for |
|---|---|
| `caption` | small print under a control, a count |
| `label` | the text of controls: buttons, the header's small text |
| `body` | the text of a screen: labels, list rows, the sidebar |
| `body_strong` | the same, emphasised |
| `subtitle` | a second-level heading |
| `title` | a screen's title (the applet frame's header) |
| `title_large` | a large title, where the platform has one |

The roles set the text metrics the profile does not write itself in `[metrics]` (`label/default_font_size` and `default_line_height` from `body`, `button/text_size` and `header/font_size` from `label`, `sidebar/item_font_size` and `dropdown/listItemTextSize` from `body`, `applet_frame/header_title_font_size` from `title`), so a native profile states its scale once. `Label::setTypeRole("title")` (XML `typeRole="title"`) takes a role's size, line height and weight; `Application::getTypeRole(name)` reads it. A profile with no `[type]` (`switch`, `aurore`, the other consoles) has the console's scale. The weights are drawn with the font's own faces ([fonts](fonts.md#weights)).

A platform that adds a space after each letter says how much with `tracking`, a list of `size weight space`: `tracking = 16 400 0.5, 14 500 0.1` (`android`; the others leave it out). A `Label` takes the one of its size and weight, and `Label::setLetterSpacing` (XML `letterSpacing`) gives it another; `Application::getLetterSpacing(size, weight)` reads it for a view that draws its own text. The space keeps its fraction: letters stay on whole pixels, the line is as long as it should be.

The six native profiles write the scale of their platform's guide at 100 %, so KDE, Android and iOS are no longer drawn at the console's scale: Fluent's ramp (Body 14/20, Title 28/36...) for `windows`, the HIG's text styles for `macos` and `ios` (Body 13/16 and 17/22), libadwaita's classes for `gnome`, Plasma's 13 px for `kde`, Material 3's type scale for `android`. `tests/references/guides/<id>.json` lists each role with its status and source (`type`), and `tests/host/profile_reference_tests.cpp` checks it.

## The gap to the design guides (`tests/references/guides/<id>.json`)

Each native profile (`windows`, `macos`, `gnome`, `kde`, `android`, `ios`) has a reference table (`schema` 1) with the values of its platform's own design guide (Fluent 2 and WinUI 3, the HIG, Material 3, libadwaita, Breeze), each with a `status` and a `source`: `official` when read in a machine-readable file of the guide's authors, `kit` when measured in the vendor's design kit (Figma, Sketch), `documented` when the guide states it and nobody re-read it in a file yet (the maintainer's readings on the real systems confirm or correct those, as `measured`). The order of trust is official, then kit, then documented, then measured on the real system; where the system contradicts the guide the profile follows the system and the gap is noted. `guide_url` and `kit` name the written guide and the kits; the kits are read for their measures, their assets are never copied. `checks` are values the profile must match; `known_gaps` are deviations that are known and put off to a lot (`lot`): the profile must still say `current` and still differ from `guide`, so a gap that closes or drifts without the table being updated fails. `motion` holds the guide's durations, curves, springs and the system's "reduce motion" setting, and `roles` says which token each role of movement uses; `ctest -R host_profile_reference` checks that the profile's `[motion]` writes exactly those values. `ctest -R host_profile_reference` runs the test. A new native profile arrives with its table.

## Motion (`[motion]`)

A profile moves as its platform does: each **role** of movement has a duration and a curve, taken from the platform's own tokens (the `motion` table of its guide, `tests/references/guides/<id>.json`). The roles are `show`, `hide` (a view fades in and out), `highlight` (the focus), `press`, `collapse`, `scroll` (a list going to its target, and snapping back), `toast`, `dropdown`, and, for the [transitions](#page-and-dialog-transitions), `page_in` and `page_out` (a page arrives, a page leaves), `dialog` and `dialog_out` (a dialog appears, goes), `dialog_fade` (its opacity, and the backdrop behind a sheet, both ways), `sheet` and `sheet_out` (a sheet slides in, out), and, for the [controls](#controls), `toggle` (a switch's knob crosses), `check` (a check box fills), `radio` (a radio button's dot grows) and `segment` (the mark of a segmented control goes to another segment).

```ini
[motion]
show = 200 bezier(0, 0, 0, 1)      # a duration in ms, then a curve
hide = 150 bezier(1, 0, 1, 1)
press = spring(3800, 1)            # a spring alone lasts until it settles
scroll = 250 cubic-out             # or the name of an easing
```

| Curve | Reads | Used by |
|---|---|---|
| `bezier(x1, y1, x2, y2)` (CSS `cubic-bezier` too) | x1 and x2 in [0, 1], y anywhere | Fluent, libadwaita, Kirigami, the Material 3 tokens |
| `spring(stiffness, ratio)` | mass 1, ratio 1 settles without overshoot, below 1 rings | Material 3 (Compose's `StandardMotionTokens`) |
| `spring-bounce(duration_s, bounce)` | SwiftUI's `spring(duration:bounce:)`: stiffness (2 pi / duration)^2, ratio 1 - bounce | the HIG's smooth, snappy and bouncy presets |
| `emphasized` | Android's `fast_out_extra_slow_in`: two Bezier segments joined at (0.1667, 0.4) | the pages of Material 3 |
| an easing name | `linear`, `cubic-out`, `quadratic-in-out`... | any |

A spring is solved in closed form (underdamped, critical and overdamped), and the step lasts until it stays within 0.2 % of its target, so a spring role needs no duration. What a profile does not name keeps the duration of the style's `aurore/animations/*` metric and the easing it always had: the neutral profile moves exactly as before.

| Profile | Where its values come from | Status |
|---|---|---|
| `windows` | Fluent 2 tokens (`microsoft/fluentui`, durations and curves): show `normal` + `decelerate_mid`, hide `fast` + `accelerate_mid`... | official |
| `android` | Material 3 `MotionScheme.standard()` springs (`androidx.compose.material3`, `StandardMotionTokens`): effects 1600 and 3800 at ratio 1 for fades and presses, spatial 700 and 1400 at 0.9 for movement; the page and the dialog follow AOSP's own animations | official |
| `macos`, `ios` | the HIG's spring presets (smooth, snappy), as `spring-bounce(0.5, 0)` and `(0.5, 0.15)`, except the roles below | documented |
| `ios`: `page_in`, `page_out`, `sheet`, `sheet_out` | the Settings app: one spring, stiffness 333, critically damped | measured |
| `macos`: `dialog`, `sheet`, `dialog_out`, `sheet_out`, `dialog_fade` | the sheets of System Settings: 184 ms, without a rebound | measured |
| `switch`: `highlight`, `scroll`, `dropdown`, `page_in`, `page_out`, `dialog`, `dialog_out` | the console's own menu; the other roles were not seen, so they are not written and keep the style's duration | measured |
| `gnome` | libadwaita's timed animation, 200 to 250 ms, `ease-out-cubic`; its springs for pages, dialogs and sheets | documented, official for the transitions |
| `kde` | Kirigami's units (50, 100, 200 ms), `OutCubic` and `InOutQuad` | documented, official for the transitions |

A **measured** role comes from a recording read by `tools/refcompare/curvefit.py` ([how](reference-bench.md#curves-from-a-recording)). The `measures` list of the guide's table says for each what was seen, on which recording, how many times, with how many images and what error (at most 2 % RMS). A console's table is `partial`: it names only the roles that were measured, and the test checks that the profile writes no other.

The curves each profile draws are in `tests/host/motion_tests.cpp` (`AURORE_MOTION_DUMP=<file>` writes them as CSV).

### Page and dialog transitions

A profile that names a `page` [variant](#component-variants) moves its pages as its platform does when an activity is pushed, popped or replaced; the page below is drawn too, and moves with it. Each one is taken from the source of the platform's own toolkit, or measured on a recording:

| Profile | A page arrives (it leaves the same way back) | A dialog | Source |
|---|---|---|---|
| `windows` | the old page fades in 150 ms, then the new one rises 140 in 300 ms | from 1.05 to 1 in 250 ms, back in 167; opacity in 83 ms | WinUI: `EntranceNavigationTransitionInfo`, `ContentDialog_themeresources.xaml` |
| `macos` | at once, no transition | a sheet drops by 28 while it fades in 184 ms, the window dims in 218 | recordings of System Settings (its closing was not seen: the same way back) |
| `ios` | slides in from the right, the page below moves back by a third, spring 333 at 1 | a sheet comes up from the bottom on the same spring | a recording of Settings; the page below may dim, which was not measured and is not drawn |
| `android` | slides 96 in 450 ms, `emphasized`, and fades in 83 ms; the page below moves by as much | rises by 20 and fades in, in 220 ms; goes up by 10 more and fades out, in 150 ms | AOSP `activity_open_*.xml`, `activity_close_*.xml` and `popup_*_material.xml` |
| `gnome` | slides over the page below, which stays, shaded, with a shadow along the edge | grows from 0.8, spring 500 at 0.62 | libadwaita: `AdwNavigationView`, `AdwFloatingSheet`, `AdwBottomSheet` |
| `switch` | cross-fades, 94 ms (196 on the way back) | fades in 126 ms, out in 173 | a recording of the console's menu |
| `kde` | both pages slide by half the width and cross-fade in 200 ms | rises 36 and fades in 200 ms | `StackView.qml` of qqc2-desktop-style, Kirigami's `Dialog.qml` |

The other profiles (the neutral one, `web`, `vita`, `3ds`, `ps4`) name no `page` and keep the fade they had: nothing was published or measured for them. A transition asked for by the app still counts: `TransitionAnimation::NONE` and a reduced motion show the page at once, and an overlay (a translucent activity, a dialog) does not move the page under it. A navigation that starts during another one ends it first. The shade over the page below is the theme's `aurore/page/shade`. The dialog's size and offset at the start are the metrics `aurore/dialog/motion_scale` and `aurore/dialog/motion_offset` (for a sheet, how far it slides while it fades; 0 is its whole height, without a fade); `aurore/dialog/motion_offset_out` is where a card goes as it leaves (0: back the way it came), and it then fades along `dialog_out`. The curves are in `aurore/core/page_transition.hpp` (`pageTransitionAt`, without a window) and `tests/host/page_transition_tests.cpp` checks them; the guides keep the sources (`motion.transitions`).

**The system's setting.** The platform says how fast the system wants animations (`SystemAppearance::motionScale`: 1 usual, 0.5 twice as fast, 0 none), read when the profile is chosen and again by `Application::applySystemMotion()`: every duration is multiplied by it, and 0 is a reduced motion (`Application::getReduceMotion()` is true, so transitions, glides and slides are skipped). It applies whatever the profile, the `switch` one included.

| Platform | Setting read |
|---|---|
| Windows | `SPI_GETCLIENTAREAANIMATION` (Animation effects) |
| macOS | `reduceMotion` of `com.apple.universalaccess` |
| iOS, tvOS | `UIAccessibilityIsReduceMotionEnabled` |
| Android | `Settings.Global` `animator_duration_scale` |
| KDE (Linux) | `AnimationDurationFactor` in `[KDE]` of `~/.config/kdeglobals` |
| Web | `prefers-reduced-motion` |
| GNOME and other Linux | not read yet (`enable-animations` needs GSettings); `AURORE_REDUCE_MOTION=1` |

`AURORE_REDUCE_MOTION=1` asks for no movement by hand ([environment.md](environment.md)). In code, `Motion::duration(role, fallback)` and `Motion::curve(role, fallback)` (`aurore/core/motion.hpp`) give a role's values, and `Animatable::addStep(target, ms, MotionCurve)` takes a Bezier or a spring.

## Scrolling (`[scroll]`)

A list scrolls as on its platform: how far a notch of the wheel goes, how a fling slows down, what the edge does, and what the bar looks like. The six native profiles have a `[scroll]` section; **a profile without one** (`aurore`, `switch`, the consoles, `web`) keeps the scrolling and the indicator Aurore always had, unchanged. It applies to `ScrollingFrame`, `HScrollingFrame` and everything built on them (the recyclers, the sidebar, Cadran's scroll view).

```ini
[scroll]
fling = decay(2.002)            # a release slows down as exp(-2.002 t)
overscroll = rubber(0.55)       # past an edge, the content follows less and less
bounce = decay(12.5, 0.31)      # and comes back
wheel = lines(16)               # 16 px a line, the system's lines a notch
bar_width = 2
bar_width_hover = 6
```

| Key | Reads | Default |
|---|---|---|
| `fling` | `decay(k)`: the speed falls as exp(-k t); `spline(friction)`: Android's `OverScroller`; `deceleration(px_s2, factor)`: constant, the release speed multiplied first | `decay(4)` |
| `overscroll` | `none`; `rubber(c)`: the content follows by (1 - 1 / (x c / d + 1)) d; `glow(max, fling_max)`: it stays, a light grows from the edge (libadwaita); `stretch`: it is stretched from the edge (Android 12) | `none` |
| `bounce` | how the edge gives back: `decay(k, f)`: (x + f v t) exp(-k t); `spring(stiffness, ratio, f)`; `f` is the part of the impact's speed that is kept (1) | `spring(100, 1)` |
| `wheel` | `lines(px)`: times the system's lines; `px(n)`; `page(e)`: the view's length to the power e | `lines(16)` |
| `wheel_motion` | `none`, or a duration and a curve as in `[motion]`, shorter for less than a notch | `none` |
| `wheel_elastic` | how much of the wheel's way past an edge pulls it (`rubber` and `glow`); 0: the wheel stops there | 0 |
| `bar_width`, `bar_margin`, `bar_opacity` | px; px from the edge; 0 to 1, one value or light and dark ones. With `_hover`: under the pointer (the same when not written) | 4, 2, 0.3 |
| `bar_inset`, `bar_min_length`, `bar_radius` | px kept free at both ends; the thumb's shortest length; its corners (half the width when not written) | 0, 20, - |
| `bar_color` | `text`, or `ink` (black on light, white on dark) | `text` |
| `bar_color_hover` | `same` or `accent` | `same` |
| `bar_track_opacity` | the track behind the thumb, under the pointer | 0 |
| `bar_hide`, `bar_show` | `auto` or `never`; shown by a `scroll` only, or by the `pointer` moving over the view too | `auto`, `scroll` |
| `bar_delay`, `bar_fade`, `bar_fade_in` | ms at rest before it goes; a duration and a curve, or `none` | 600, `300 linear`, `none` |
| `bar_resize`, `bar_hover_delay`, `bar_leave_delay` | between the two widths; ms before it widens, and thins | `none`, 0, 0 |

A value that cannot be read is skipped with a warning, and the default stands. Every value of the native profiles, with its status and its source, is in the `scroll` table of `tests/references/guides/<id>.json`, and `ctest -R host_profile_reference` checks that the profile says the same. The status `chosen` is for what a platform does not publish.

| Profile | Fling | Edge | A notch | Bar |
|---|---|---|---|---|
| `windows` | InteractionTracker's decay rate 0.95 | stops | 48 px (3 lines) | WinUI 3: 2 px, 6 under the pointer after 400 ms, gone after 2 s |
| `macos` | 0.998 a millisecond | rubber, AppKit's elastic return, by the wheel and the trackpad too | 10 pt | overlay: 7 pt, 11 under the pointer, fades after 500 ms |
| `ios` | 0.998 a millisecond | rubber, half back in 0.07 s | 10 pt | 3 pt, shorter past an edge, fades after 1.2 s |
| `android` | `OverScroller`'s spline | Android 12's stretch | 64 dp | 4 dp against the edge, fades after 300 ms |
| `gnome` | GTK 4's friction 4 | libadwaita's light, 100 px at most | the page to the power 2/3 | 3 px, 8 with its track under the pointer, fades after 2 s |
| `kde` | Kirigami: 10000 px/s² | stops | 60 px (3 lines) in 200 ms | Breeze: 8 px, always there, in the accent under the pointer |

**The system's setting.** The lines a notch scrolls come from the system (`SystemAppearance::wheelLines`), read with the animation speed: `SPI_GETWHEELSCROLLLINES` on Windows (a page a notch included), `WheelScrollLines` of `[KDE]` in `~/.config/kdeglobals` on KDE, else 3. The drivers give the wheel as the system reports it (`MouseState::wheel`), beside the smoothed pixels of `scroll`.

With reduced motion a list goes straight where it would have ended, and the edges do nothing. With the mouse, the thumb can be dragged. The focus on a frame itself (a long text read with a pad) keeps the usual highlighted indicator on every profile.

What is known to differ: Breeze's bar has a column of its own beside the content, here it lies over the content's margin; Android bends a stretched content a little more near the edge, here the stretch is even (at most 0.5 % of the view apart); the duration of Windows' wheel animation is not published; macOS's knob at rest and iOS's rubber coefficient are documented by third parties, not by Apple. A driver does not say when the fingers leave a trackpad: a momentum is recognised by its shrinking steps.

`aurore/core/scroll_physics.hpp` holds the laws, without a window (`ctest -R host_scroll`); `tests/unit/scroll_tests.cpp` runs them in a list. The bench draws them: the scenes `scroll-bar`, `scroll-bar-hover` and `scroll-pull`, the films `scroll-fling`, `scroll-bounce` and `scroll-wheel` ([reference-bench.md](reference-bench.md)).

## The system's accent (`accent = system`)

A profile whose `[providers]` lists `accent = system` asks the platform for its accent colour (`Platform::getSystemAppearance()`, which also says whether the system prefers dark). `Application::refreshProfile()` turns it into a **derived theme** with that accent for the light and the dark variant (the palette key `accent` of [themes.md](themes.md): every key that follows from it is derived), applied as if the user had loaded it. The profile gives the default tint, the user's choice still wins:

- **A theme in use stays.** A theme file or text (`Theme::loadFile`, `Theme::load`) chosen before, or after, is never replaced; the derived one goes only if nothing touched the theme since, and when the profile no longer asks for `system`.
- **Readable whatever the accent.** Each variant's accent is moved toward white or black until it reaches 3:1 against that variant's background (`accentWithContrast`), then the theme derivation makes the inks readable at 4.5:1.
- **A provider that fails breaks nothing.** No provider on the platform, nothing readable (no portal, no registry key), or a value that makes no colour: the default accent (`aurore/accent`) stays, and the reason is logged at Debug level.
- The accent is read when the profile is chosen; call `Application::applySystemAccent()` again to follow a change made while the app runs.

| Platform | Where it is read | Dark or light |
|---|---|---|
| Windows | `HKCU\Software\Microsoft\Windows\DWM\AccentColor`, and the system's seven shades (`HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Accent\AccentPalette`) | `AppsUseLightTheme` (then the older undocumented switch) |
| macOS | `AppleAccentColor` (the eight system tints, approached) | `AppleInterfaceStyle` |
| Linux (GLFW) | the desktop portal's `org.freedesktop.appearance` `accent-color` (portal 1.18 and later) | `color-scheme` |
| Android | the dynamic colour `system_accent1_600`, then the tonal palette (`palette = tonal`) (`Resources.getIdentifier` then `getColor`, Android 12 and later; an older system has none) | SDL's |
| iOS | the system's tint, its blue (the user has no accent to choose) | SDL's |
| Web | the page's CSS custom property `--aurore-accent`, then `--accent`, on the root element (`#rgb`, `#rrggbb`, `rgb()`) | SDL3's `prefers-color-scheme` |
| Linux (SDL), consoles | not read yet: the default accent stays | SDL3 or the console's own setting |

`aurore/core/system_appearance.hpp` holds the parts that need no window (`accentFromPortal`, `accentFromWindows`, `accentFromMacIndex`, `accentWithContrast`, `accentThemeText`), covered by `ctest -R host_system_appearance`; `tests/unit/profile_accent_tests.cpp` covers the choice (applied, no provider, a theme in use, the profile that stops asking).

### The system's shades and tonal palettes (dynamic colour)

The accent alone is one colour; the platforms that give more are followed:

- **Windows** gives seven shades of the accent (light 3, 2, 1, the accent, dark 1, 2, 3: `AccentPalette`, eight RGBA colours). `accent = system` takes them as Fluent does: the fills use **dark 1** on a light background and **light 2** on a dark one (`AccentFillColorDefault`), still moved to 3:1 against the background when the user's colour needs it. Without the value (an older system, a policy), the base accent serves as before.
- **`palette = tonal`** (`[providers]`, with `accent = system`) derives the whole palette from the accent the way Material You does, tone by tone, in the HCT space (CAM16 hue and chroma, L\* tone), written from the published algorithm of Material's colour utilities (Apache 2.0; no code copied). `aurore/core/dynamic_color.hpp` gives `hctFromRgb`, `rgbFromHct`, `TonalPalette`, `CorePalette` (Android 12's: accent 1 at the seed's hue with at least 48 of chroma, accent 2 at 16, neutral 1 at 4, neutral 2 at 8), `baselineScheme` (Material's published colours, without a seed), `schemeThemeText` and `dynamicThemeText`. The derived theme writes every key the `android` profile does, so none of the profile's purple is left under the system's colour. The accent is primary at tone 40 (light) or 80 (dark), the background neutral 98 or 6, the surface neutral 94 or 12, the text neutral 10 or 90: the surfaces take the wallpaper's tint, the roles keep their tone gaps, so they read on each other whatever the seed. The `android` profile asks for it; a user's theme still wins, as for the accent. Not read on a device yet: Android's tone 40 of accent 1 is `system_accent1_600`, which is why that colour is a good seed.

`ctest -R host_dynamic_color` checks HCT against the values Material publishes (the primaries, the baseline purple's tones 40, 80 and 90), the gamut, the scheme and the Windows value; `tests/unit/profile_accent_tests.cpp` the two choices (the shades, the tonal surfaces).

## The mosaic look (`mosaique`)

`mosaique` (`library/lib/cadran/profiles/mosaique.theme`, GPLv3 as Cadran) is an appearance an app offers beside `boreale`, never one it gets by itself: Cadran's screens in the colours of a landscape, night in the dark variant and dawn in the light one, a main screen of glass panes around a stage that opens on that landscape, values chosen in a sheet at the right of the screen, and a white focus ring over a light of the accent. It inherits `boreale` and changes nothing for the other profiles.

```cpp
aurore::Application::setUserProfile("mosaique"); // the user's "Appearance", before init()
if (cadran::mosaic::wanted())                    // [components] home = mosaic
    show_tiles();                                // a Grid over a Landscape, else the app's TabFrame
```

What follows by itself, whatever the app:

- the colours, both variants held to the same contrasts as every theme;
- the focus (`ring-halo`);
- the light behind the screens Cadran dresses, the accent from the top left corner and a violet from the bottom right one (`mosaic::make_backdrop()`), drawn when the glow and the full effects are on;
- `ui::pick` in the side sheet (`picker = side`). Its other lists (tiles, several rows marked) and the action sheets stay in the middle of the screen.

The main screen is the app's to build, from the pieces of [`cadran/ui/mosaic.hpp`](cadran.md): the core cannot know which tiles it has, nor its place in the landscape. They work under any profile, in its colours.

- `Landscape`, first in the frame: the app's pictures over the whole screen, placed as on a screen of 1280 × 720. Without them, a plain sky in the theme's colours; a theme's own picture stays what is behind.
- `Stage`, in the middle: what the app is about, on the landscape itself. `set_arc()` draws a day over the ground, from its left foot to its right one, with its reflection; the ground is where the app's pictures have it.
- `Tile`, around: a pane the landscape shows through, an icon, a title and a state. `Tone` says whether the state is a fact, in order, to see to or wrong: a dot goes with the colour, which is never alone to say it.
- `Grid` holds them, in rows and in stacks (`add_stack()`), and takes the focus to the nearest one.

No text of these pieces is under 17 px at the normal text size. The app may bring one font, `mosaic::load_strong_face(path)`, a semi-bold of the text's for the names and the states. Without it they are in the text's semi-bold where it has one (Aurore's own font has a single weight).

### An app's own accent

The accent of `mosaique` is a mint, the one of an aurora. An app that has its own tint in this look gives it, and keeps the profile's everywhere else:

```cpp
// The accent, and what the light variant writes in it (a text, an icon)
aurore::Application::setProfileAccent("mosaique", "#4db8ff", "#0a5c99");
```

What a palette derives from its `accent` follows: the fills, their ink, the focus' light, the backdrop. Without the second colour the ink is derived too, as near to the accent as reads at 4.5:1. The other profiles are not touched, a user's theme file still goes over it, and `""` takes it back. It works with any profile that writes an `accent`; the keys the profile names itself do not move. `tests/unit/mosaic_tests.cpp` checks the contrasts of both accents and draws the pieces (`tests/references/mosaique_*.png`).

## The horizon look (`horizon`)

`horizon` (`library/lib/cadran/profiles/horizon.theme`, GPLv3 as Cadran) is another appearance an app offers beside `boreale`: the same night and dawn as `mosaique`, and a main screen of a few places where the landscape itself shows the app's data. The shore of a lake is the line of a day, or of a download; what stands on it are the games played, what hangs over it is the present time, and the lake reflects the sky or a game's picture. It inherits `boreale`, not `mosaique`, and changes nothing for the other profiles.

```cpp
aurore::Application::setUserProfile("horizon"); // the user's "Appearance", before init()
if (cadran::horizon::wanted())                  // [components] home = horizon
    show_places();                              // a Landscape, a top_bar(), else the app's TabFrame
```

The colours, the focus, the light behind the screens Cadran dresses and `ui::pick`'s side sheet follow by themselves, as for `mosaique`. So does the app's own accent (`Application::setProfileAccent("horizon", …)`).

The main screen is the app's to build, from [`cadran/ui/horizon.hpp`](cadran.md) and `mosaic::Landscape`; `aurore-demo --profile horizon` is one (`examples/demo/src/activity/horizon_activity.cpp`). The pieces work under any profile, in its colours.

- `Landscape::set_shore(y)` says where the shore is, on a screen 720 high; `Landscape::down(y)` is that height in the window, to lay out over it. Without any picture, hills are drawn over it: what is written on the line still stands on something, and an app short of memory can leave its pictures out.
- `Landscape::reflect(picture)` turns one of its pictures upside down under the shore. It is the same texture drawn twice: no second image in memory. A sky that has a lake painted in needs none.
- `Landscape::set_veil(strength)` keeps the texts readable over any picture. It is of the theme's background: in the light variant it turns a dark picture grey, so give such a picture a strong one (the demo's game page: 0.92).
- `horizon::top_bar(brand, places, end)` and `horizon::places(names)`: the names in the middle of the screen, L and R at their sides, the one shown on a pill. `bind()` gives them the keys.
- `horizon::ShoreLine`: the line. `set_range()` for its two ends, `set_parts()` for what is filled, `add_mark()` for what stands on it, `set_light()` for the present time and the way left to the end, `set_ends()` and `set_word()` for the words under it. It takes no focus: a screen says the same in words.

Nothing moves on the screen at rest, so that it costs no frame: only a change is animated (the parts of the line, 320 ms), and it is at once with the motion reduced. `tests/unit/horizon_tests.cpp` draws the demo's three places in both variants (`tests/references/horizon_*.png`), lays them out in the 15 languages at the normal and the large text size, and checks the contrasts.

## Colours (`[colors]`, `[light]`, `[dark]`)

A profile may write colours in the words of a [theme file](themes.md): a palette (`accent`, `background`, `surface`, `text`, `warning`, `danger`), from which the other keys are derived, then any key by its name. `[colors]` is for both variants, `[light]` and `[dark]` for one. A key or a colour that is not known is skipped, with a warning for the colour.

They sit in the middle of four layers, each over the one before:

1. the library's colours, Cadran's included;
2. the profile's;
3. the app's own (`Theme::addColor`);
4. the theme file, or the system's accent.

A theme that changes no surface, such as the system's accent, moves what is derived from the accent but not the keys the profile names itself: under `windows` the focus ring stays black or white whatever the accent, as in WinUI. The ink on the accent (`aurore/button/primary_enabled_text`) is kept only while it reads there (4.5:1, or the profile's [`accent_ink`](#feedback-behavior)). A theme with a `background`, a `surface` or a `text` of its own derives everything. Back on a profile without colours, the library's return. The [window material](#window-material-window) shows through the profile's background as through the library's; a background from the app or a theme covers it.

`windows` writes WinUI 3's neutral colours, so an app's cards, dialogs and rail are gray on Mica rather than navy. Each value and its source, or why it was chosen, is in the `colors` table of `tests/references/guides/windows.json`, checked by `tests/host/profile_reference_tests.cpp`.

`gnome` writes libadwaita's: the window's near white or gray, white or gray cards, a slightly darker pane, borders at 15 % of the text and buttons at 10 %. They were read in its stylesheet, then measured on a real GTK window (`guides/gnome.json`). One differs on purpose: libadwaita dims a secondary text to 55 %, under 4.5:1 on its light window; the profile writes the lightest gray that reads.

`android` writes Material 3's baseline scheme (androidx, `ColorLightTokens` and `ColorDarkTokens`), one role by key: secondary container for a button, surface container for a menu and the navigation bar, inverse surface for a snackbar. Android 12 and later give a [dynamic colour](#the-systems-shades-and-tonal-palettes-dynamic-colour), whose palettes rewrite each of these keys.

`kde` writes the Breeze Light and Breeze Dark colour schemes (Plasma 6), with their sources in `kde.json`: the ink on the accent is the one departure, darkened until it reads at 4.5:1 where Breeze puts white at 2.5:1. The accent stays the user's.

## Window material (`window`)

`[providers] window` lists what the system may draw behind the window, in order of preference; the first one it has is used, and `none` (or no list) is the theme's own opaque background. The core draws no blur itself: it asks for the material, leaves the window's background empty and lets the system's compositor fill it.

| Id | What the system draws | The system's own name |
|---|---|---|
| `mica` | the wallpaper, blurred and tinted | `DWMSBT_MAINWINDOW` |
| `mica-alt` | the same with a stronger tint | `DWMSBT_TABBEDWINDOW` |
| `acrylic` | what is behind the window, blurred | `DWMSBT_TRANSIENTWINDOW` |
| `blur` | what is behind the window, blurred; the core tints it | KWin's Blur effect (Linux) |
| `none` | nothing: the theme's background | |

The `windows` profile asks for `mica, none`, `kde` for `blur, none`. The other profiles name none yet (macOS' materials are to come).

**Where it works, on Windows.** Windows 11 22H2 (build 22621) and later, in a window drawn with OpenGL (GLFW, SDL2, SDL3), through documented calls only (`DwmSetWindowAttribute` with `DWMWA_SYSTEMBACKDROP_TYPE`, `DwmExtendFrameIntoClientArea`). Direct3D 12 (`AURORE_GRAPHICS=SDLGPU`) stays opaque: its swapchain has no alpha. An older Windows, a contrast theme and full screen keep the theme's background. When "Transparency effects" are off, or on battery saver, Windows draws a plain colour in the material's place by itself. The title bar takes the material too, and the app's light or dark variant.

**Where it works, on Linux.** In a session where KWin's Blur effect runs, in a window drawn with OpenGL (GLFW, SDL3; not SDL2, nor SDL_GPU). On X11 the core sets `_KDE_NET_WM_BLUR_BEHIND_REGION`, once KWin says on the root window that it reads it; on Wayland it uses `ext-background-effect-v1` (recent KWin, and any other compositor that has it), else KWin's older `org_kde_kwin_blur`. Nothing is linked: libX11 and libwayland-client (1.20 and later) are opened at run time. Another desktop, or the effect turned off, keeps the opaque background, and so does full screen. Two limits: the window needs an alpha it can only be given when it is made, so a profile that asks for `blur` chosen while the app runs shows it at the next start; and the effect turned off while the app runs leaves the window translucent, not blurred, until the profile or the variant is applied again.

KWin only blurs: the core lays the theme's `aurore/clear` over it, at the metric `aurore/window/tint_opacity` (0.85). Plasma's own apps are opaque with Breeze's default settings; `AURORE_WINDOW_MATERIAL=none`, or a profile without `window`, gives that.

**What is drawn over it.** The side list lies on the material itself, and a tab's content is a translucent layer, as WinUI's NavigationView does (`LayerFillColorDefault`, an edge in `CardStrokeColorDefault`, 8 px on its top left corner): the theme's `aurore/window/layer` and `aurore/window/layer_border`, and the metric `aurore/tab_frame/layer_radius`. Dialogs, lists that drop down and toasts stay opaque. On Cadran's screens the folded rail lies on the material and is opaque once it opens over the tab, and the background's glow and the fade at the bottom of a list are not drawn (they are the background's own colour).

**A background of one's own wins.** A theme with a `background` or an image, a tonal palette, or an app that colours `aurore/clear` after the window is made keeps an opaque window; a theme that only changes the accent keeps the material. `Application::getWindowMaterial()` says which one is behind the window now: a view that paints the whole window with `aurore/clear` or `aurore/background` should not when there is one. An app that draws with OpenGL itself (a video) must write an alpha of 1. `AURORE_WINDOW_MATERIAL` ([environment.md](environment.md)) chooses the material by hand.

`ctest -R host_window_material` covers the list and Windows' numbers; `tests/unit/window_material_tests.cpp` when it is asked for and given back, and the layers (`tests/references/window_material_*.png`, over the plain colour Windows falls back to, or one that stands for the blurred desktop: the material itself is the system's and is not in any reference).

## Sounds (`sounds = system, pack, none`)

`[providers] sounds` says where the interface sounds (focus, click, back, error...) come from, as a list: the first choice that is available wins.

| Choice | Plays | Available when |
|---|---|---|
| `system` | the app's player (`Application::setAudioPlayer`), or the platform's | the app set a player, or the platform says `hasSystemSounds()` (the Switch: its own interface sounds) |
| `pack` | the app's optional free sound pack (`Application::setSoundPack`, CC0 sounds the app ships) | the app set one |
| `none` | nothing | always |

A profile without a `sounds` key changes nothing (the app's player, or the platform's, as before). A list with no available choice is silent rather than a surprise sound, and an unknown word is skipped with a warning. The `on_sound` hook is asked after the choice: `none` mutes before it. The `switch` profile says `sounds = system`; the other platforms play nothing by default (a PC does not expect a sound), an app that wants a pack puts `sounds = pack, none` in its profile and calls `setSoundPack`. Aurore ships no recording of any console or system: the sounds are the system's at run time, or the app's own free ones.

`getSoundSource()` tells which one is in use. `tests/unit/profile_sounds_tests.cpp` covers the default, `none`, `system` without and with a player, `pack` and its fallback, and an unknown word.

**The system's own sounds, when the user asks.** Off the Switch the platforms are silent until `Application::setSystemSounds(true)`, which an app offers as a setting (`AURORE_SYSTEM_SOUNDS=1` by hand); it is off by default, as a desktop app makes no sound of its own. The sounds are then the system's, under its volume and its settings, whatever the profile, except where it says `sounds = none`; the app's own player is kept.

| Platform | Plays | When |
|---|---|---|
| Windows | `MessageBeep(MB_OK)`, the user's Default Beep | an input that cannot be used |
| macOS | `NSBeep`, the user's alert sound | the same |
| Linux | the `bell` of the user's sound theme (libcanberra, opened at run time when it is installed) | the same |
| Android | `AudioManager.playSoundEffect`, the system's touch sounds | a click, and the focus that moves |
| iOS, tvOS, web, WinRT | nothing: no such sound is offered to apps | |

An alert asked for again within 250 ms of the last one is not repeated (a direction held against the end of a list).

## Feedback (`[behavior]`)

How the interface answers a gesture as its platform does. Without these keys (`aurore`, `switch`, the other consoles) nothing changes: no vibration, the arrow everywhere, the caret the core always had (512 ms on, 512 off).

| Key | Values | Says |
|---|---|---|
| `caret` | `<cycle ms>`, `<cycle ms> fade`, either followed by a time in ms after which it stays still; `steady`; `system` | How the edit caret blinks: a cycle is on for its first half. `fade` goes in and out as GTK's does. `system` names no value (none is published) and keeps the core's until the system gives one |
| `accent_ink` | a contrast, from 1 to 21 (default 4.5) | What the profile's own text on the accent (`aurore/button/primary_enabled_text`, `cadran/navy`) keeps when the system or a theme changes the accent; under it, the ink that reads best takes its place. `gnome` says 2.9: libadwaita writes white on its nine accents |
| `pointer` | `system`, `hand` | The I-beam over a text being edited; `hand` also puts a hand over what a click activates |
| `haptics` | `system` | The device vibrates on the gestures below |

| Profile | `caret` | `pointer` | `haptics` | Source |
|---|---|---|---|---|
| `windows` | `1060` (530 ms on, 530 off) | `system` | | documented (`GetCaretBlinkTime`'s usual default) |
| `macos` | `system` | `system` | | unverified: Apple publishes no value |
| `gnome` | `1200 fade 10000` | `system` | | official: GTK's `gtk-cursor-blink-time`, `-timeout` and `gtktext.c` |
| `kde` | `1000` | `system` | | official: plasma-integration's `CursorBlinkRate` |
| `android` | `1000` | `hand` | `system` | official: AOSP's `Editor.java` and `Button.java` |
| `ios` | `system` | | `system` | unverified for the caret; the HIG's "Playing haptics" |
| `web` | | `system` | | the browsers' own |

`tests/references/guides/<id>.json` keeps the sources (`feedback`), and `ctest -R host_profile_reference` compares them with the profiles.

**The user's caret wins.** A profile that has a `caret` follows the system's setting where one can be read (`SystemAppearance::caret`), a caret that does not blink included: Windows' `GetCaretBlinkTime`, macOS' `NSTextInsertionPointBlinkPeriodOn` and `Off`, KDE's `CursorBlinkRate` in `kdeglobals`, GNOME's `cursor-blink`, `cursor-blink-time` and `cursor-blink-timeout` through the desktop portal (GLFW builds). It is read when the profile is chosen and again by `Application::applyCaretBlink()`. A caret that is still asks for no frame.

**The mouse pointer** takes one of the system's standard shapes, `ARROW`, `HAND` or `IBEAM`: `View::setPointerShape` (XML `pointer="arrow | hand | ibeam"`) for a view and its children, whatever the profile. A button keeps the arrow on every desktop, as the systems' own do: a hand is for a link. GLFW, SDL2 and SDL3 set it.

**Vibrations** follow a finger, never a pad: a switch cell that is toggled, a slider's notches and its ends, a long press. An app calls `Application::playHaptic()` for its own controls, and with `CONFIRM` and `REJECT` for a result; the `on_haptic` [hook](hooks.md) mutes any of them. Which gesture vibrates is the core's choice on Android, where Material's own switch and slider ask for nothing; iOS' switches and sliders do it by themselves.

| `Haptic` | Android (`View.performHapticFeedback`) | iOS (`UIFeedbackGenerator`) |
|---|---|---|
| `TOGGLE_ON`, `TOGGLE_OFF` | the same names (Android 14 and later) | a light impact |
| `SELECTION` | `SEGMENT_TICK` (Android 14 and later) | a selection change |
| `LIMIT` | nothing: the system's constant is not public | a light impact |
| `LONG_PRESS` | `LONG_PRESS` | a medium impact |
| `CONFIRM`, `REJECT` | the same names (Android 11 and later) | a success, an error notification |

An older Android stays still rather than play another pattern, and both systems follow the user's own setting. The strengths on iOS are a choice: Apple does not publish its controls'.

**Not done, and why.** The caret's width and colour and the colour of selected text are the text field's own ([Controls](#controls)). GTK's caret stays on for a while after a key; here the cycle starts again. The time after which Windows stops the blink is not read. The vibrations, the sounds and the macOS and Windows settings were written from the platforms' documentation and not tried on a device.

`ctest -R host_feedback` covers the caret's values and curve, the systems' settings and the sounds; `tests/unit/profile_feedback_tests.cpp` the gestures, the pointer and the caret on a screen.

## Typing in a list

With a keyboard, letters typed in a list go to the line that starts with them, as the profile's platform does it. `[behavior] type-ahead` is for a list (`RecyclerFrame`), `type-ahead-dropdown` for an open drop-down list; without the second, it does as the first.

| Value | Does |
|---|---|
| `<ms>` | The letters typed less than this apart are the start of the line looked for. Another search starts at the line after the current one, and goes round the end of the list |
| `<ms> cycle` | The same, but one letter typed again and again goes through the lines that start with it |
| `<ms> field` | The text shows in a small field at the bottom of the list, and is looked for from its first line. Up and Down go to the other lines found, Backspace takes a letter back, Escape (B) closes the field; it closes by itself after this time. A drop-down list takes it as `filter` |
| `letter` | Each letter alone: the next line that starts with it |
| `filter` | A search field comes over the lines of the drop-down list, which keeps those that start with the text. Escape (B) empties it, then closes the list. A list takes it as `5000 field` |
| `none` | Nothing |

| Profile | `type-ahead` | `type-ahead-dropdown` | Source |
|---|---|---|---|
| `windows` | `1000 cycle` | `1000` | documented for the list: Win32's list view (The Old New Thing, 8 April 2024), its time being the combo box's; official for the other: WinUI's `ComboBox_Partial.cpp` |
| `gnome` | `5000 field` | `filter` | official: `gtktreeview.c`'s interactive search and `gtkdropdown.c`'s `enable-search` |
| `kde` | `400` | `letter` | official: `QAbstractItemView::keyboardSearch` and its `KeyboardInputInterval`; Qt Quick's `ComboBox` (`keySearch`) |
| `macos` | `1000` | | unverified: `NSTableView`'s `allowsTypeSelect` is on by default, its time is not published |
| `web` | `1000 cycle` | | official: WebKit's `TypeAhead.cpp`, the ARIA practices for a listbox |
| `android`, `ios` | `none` | | no list of these platforms has it |
| `switch`, `vita`, `ps4`, `3ds` | `none` | | consoles |

`aurore`, and a profile that says nothing, do as `web`. `tests/references/guides/<id>.json` keeps the sources, under `feedback`.

**An app's list** gives the text of its rows, most often their title:

```cpp
std::string textForRow(aurore::RecyclerFrame*, aurore::IndexPath index) override { return this->games[index.row].title; }
```

Without `RecyclerDataSource::textForRow` typing does nothing in that list. Every row is searched, those not built included, and the list goes straight to a far one. Drop-down lists, Aurore's own panel included, need nothing.

- The case and the accents do not count, nor do the spaces a line starts with, full-width letters and the two kana.
- **Keys that are buttons too** ([Keyboard and mouse](input.md)): X, Y, L, R, P or M stays its button while something on the screen answers to it, else it is the first letter of a search. Once a search is under way, and in a drop-down list, every letter is a letter. A space is one only in the middle of a search. A key an app registered an action on stays the app's.
- Nothing changes while a text is edited, with Ctrl, Alt or the system key held, or without a keyboard.
- `Application::typeText()` is what a platform calls with the characters typed; GLFW, SDL2 and SDL3 do. `TypeAheadTarget` (`core/type_ahead.hpp`) is for another kind of list.

**Not as the platform, and why.** WinUI's list has no such search of its own: Win32's is taken. GTK's drop-down list has its field only when the app asks for it, and then from the start: here it comes with the first letter, so that the list looks as it does by default. WinUI's and Qt's combo boxes change the value as one types: here the focus moves, and A or Enter chooses. For the same reason typing on a closed one does nothing. A `RecyclingGrid` is not searched.

`ctest -R host_type_ahead` covers the values, the comparison of texts and each rule; `tests/unit/type_ahead_tests.cpp` the lists, the keys and the fields on a screen (`tests/references/type_ahead_*.png`).

## Controller glyphs and the validate button

The pictures of the controller's buttons in the hints come from a **glyph set**, chosen by the profile's `[behavior] glyphs`:

| `glyphs` | Draws |
|---|---|
| `nintendo` (the default) | A B X Y, L R, ZL ZR... as on the Switch: the code points of the console's shared font (U+E0E0...), which every other platform gets from PromptFont |
| `playstation` | ✕ ○ □ △, L1 R1, L2 R2, L3 R3, Options, Create |
| `xbox` | A B X Y, LB RB, LT RT, Menu, View |
| `keyboard` | Enter, Esc, X, Y, L, R, P (+), M (−), the arrows |
| `auto` | the controller the platform reports (`Application::setControllerGlyphs`, from the name of the gamepad: DualSense, DualShock and Sony pads are `playstation`, Nintendo pads `nintendo`, any other `xbox`), the keyboard's keys when none is plugged in |

A button the sets draw alike (D-pad, sticks on Xbox and keyboard, ZL and ZR on the keyboard) keeps the Nintendo picture. The sets other than the Nintendo one are PromptFont glyphs (SIL OFL) in `font/aurore_buttons.ttf`, at the Switch's code point plus an offset (`tools/gen/make_fonts.py`, [fonts.md](fonts.md)); the Switch's own shared font has no such code points, so the `switch` profile says `glyphs = nintendo`. `glyphFor(set, button)` (`aurore/core/glyphs.hpp`) gives the text of a button, `Hint::getKeyIcon` the one of the set in use (`Application::getGlyphSet()`). The hints are drawn again when the set changes (a controller plugged in, another profile). An unknown value is logged as a warning and `nintendo` is used.

`[behavior] confirm = a | b` says which button validates: `b` swaps A and B as on a Japanese console (`Application::setSwapInputKeys`, [input.md](input.md)): a PS5 profile asks for it where the region does. A profile without `confirm` leaves what the platform or the app chose, and the platform's choice comes back when the profile changes for one without it.

`tests/unit/profile_glyphs_tests.cpp` covers the choice (default, profile, `auto` with and without a controller, unknown values) and `ctest -R host_glyphs` the names and the code points.

## The format

A text like a theme file (INI), `schema` 1 (`PROFILE_SCHEMA`):

```ini
schema = 1
name = Windows
inherit = builtin:aurore     # or another profile's id
[profile]
id = windows                 # lower case letters, digits, - and _ (32 at most)
variants = light, dark
[components]                 # a variant of the core per slot
sidebar = tabbar
dialog  = center
[behavior]
confirm = a
caret   = 1060               # the edit caret's cycle, in ms
pointer = system             # an I-beam over an edited text
type-ahead = 1000 cycle      # letters typed in a list
[providers]                  # what to ask the system, in order of preference
font  = system-ui
icons = segoe-fluent, material
window = mica, none          # what the system draws behind the window
[type]                       # a role of text: size, line height, weight
body  = 14, 20, 400
title = 28, 36, 600
tracking = 14 400 0.25       # the space after each letter of a text of this size and weight
[elevation]                  # what is lifted: its shadows, tone, material
menu  = 0 0 2 0 0.12 0.24, 0 8 16 0 0.14 0.28
[colors]                     # a theme's palette and keys, for both variants; [light] and [dark] for one
[metrics]
aurore/button/corner_radius = 4
```

- A missing `schema` counts as 1. A **newer** `schema` is taken as absent, without an error (a warning is logged), and the file is never written over.
- A key or a section this version does not know is kept (`Profile::unknown`) and logged at Verbose level; it is not an error.
- A line without `key = value`, or a bad section, is skipped with a warning. A file without a valid `[profile] id` is ignored.
- `inherit`: the child's keys win over the parent's. An unknown parent stops at the neutral profile, a cycle is cut, each with a warning.

## Icons

`[providers] icons` lists the icon fonts a profile wants, in order of preference; the first one the system has is used, and `material` (the bundled Material Icons, Apache 2.0) is always the last resort:

| Id | Font | Where |
|---|---|---|
| `segoe-fluent` | Segoe Fluent Icons (`SegoeIcons.ttf`) | Windows 11, read from the system's `Fonts` folder |
| `segoe-mdl2` | Segoe MDL2 Assets (`segmdl2.ttf`) | Windows 10, same |
| `material-symbols` | Material Symbols Outlined (Apache 2.0), the icons of Android's Material 3 | bundled (`resources/iconfont`) |
| `phosphor` | Phosphor Regular (MIT), a free set close to Apple's SF Symbols (no Apple asset) | bundled (`resources/iconfont`) |
| `adwaita` | GNOME's Adwaita symbolic icons (SVG) | Linux, read from the icon folders at run time |
| `breeze` | KDE's Breeze icons (SVG) | Linux, same |
| `material` | Material Icons | bundled |

Nothing of the Segoe fonts is in the repository: only the code points of about fifty logical icons (`core/icon_provider.cpp`, numbers, not artwork). The `windows` profile asks for `segoe-fluent, segoe-mdl2, material`, `android` for `material-symbols, material`, `macos` and `ios` for `phosphor, material`; `gnome` for `adwaita, material`, `kde` for `breeze, material`; the other profiles keep Material for now. `adwaita` and `breeze` are icon *themes*, not fonts: see below. The two bundled fonts are cut down to the same logical icons (`tools/gen/make_icon_fonts.py`), so an icon outside the table is drawn in Material, as written. A Material code point (`"\uE5D4"`) or a logical name (`"more_vert"`, the Material names) given to `IconButton::setGlyph` or a context menu item is drawn with the active provider's glyph, so an app needs no change. A glyph the table does not know is drawn as written, in the Material font. `icon_provider::active()` says which provider is in use. The code points come from Microsoft's published list; `tests/host/icon_provider_tests.cpp` checks the table's logic only, and the drawing on Windows is still to be looked at on a machine.

### The desktop's icon themes

On Linux, `adwaita` and `breeze` read SVG files from the system, never bundled (`core/icon_theme.hpp`, `views/theme_icon.hpp`):

- **Which theme.** The one the user chose, then those it inherits from, then the stock one. For `adwaita` the choice is GNOME's `icon-theme` (the desktop portal, else GTK's `settings.ini`); for `breeze`, `[Icons] Theme` in `kdeglobals`. It is read once, at the first icon. A provider whose stock theme is not installed is skipped, and an icon no theme of the list has is drawn in Material.
- **Which file.** The folders are `$XDG_DATA_HOME/icons`, `~/.icons` and `$XDG_DATA_DIRS/icons`. In a theme, its `index.theme` says which folder is the nearest to the size asked, as the freedesktop specification has it: Breeze's 16, 22 and 32 pixel drawings are not the same one scaled. With `breeze`, as in KDE, a larger drawing comes before a smaller one when none has the size, and the folders of denser screens (`@2x`) come last. A file painted with gradients is passed over for the next.
- **Which size.** With `breeze`, a box of 24 holds an icon of 22, as Kirigami rounds it (16, 22, 32, 48). With `adwaita`, the size asked.
- **Which colours.** Adwaita's symbolic icons are drawn in the text's colour, but for the parts of class `success`, `warning` and `error`, in libadwaita's. Breeze's follow their style sheet: `ColorScheme-Text` is the text's colour, `ColorScheme-Highlight` the accent, `ColorScheme-NegativeText` Breeze's red (its "delete" and "close" are red)...; a colour written in the file is kept.
- **How.** The drawing is put on whole pixels and each pixel is covered by its exact area, so an icon is the one the desktop shows, within the rounding of its edges. An icon that is turned, larger than 128 pixels or drawn with strokes goes through nanovg's paths.

`aurore-scenes --profile kde icons` ([reference-bench.md](reference-bench.md)) draws them all at three sizes.

## Component variants

`[components]` picks, per slot, one of the variants the core draws. A slot left out, or a variant this version does not know, is the core's own look (nothing is logged for an unknown name: a newer profile still loads). Read by `Application::getVariant(slot)`.

| Slot | Variants | What changes |
|---|---|---|
| `screens` | none (default: the core's), `cadran` | [Who dresses the screens](#who-dresses-the-screens): the core's views as they are, or Cadran's rail, header and cards |
| `home` | none (default), `mosaic`, `horizon` | Nothing in the core: what the app's main screen is made of, asked with `cadran::mosaic::wanted()` ([The mosaic look](#the-mosaic-look-mosaique)) and `cadran::horizon::wanted()` ([The horizon look](#the-horizon-look-horizon)) |
| `picker` | none (default), `side` | `ui::pick`'s list of values: Cadran's sheet in the middle of the screen, or cards in a sheet at the right of it |
| `sidebar` | `list` (default), `rail`, `tabbar` | `TabFrame`'s sidebar: the column of labels (410 wide), a narrow rail of short centered labels (120 wide), or a row of tabs on top (64 high, the active one underlined; no separators); or a platform's own: `navigation-bar`, `tab-bar-bottom`, `navigation-view`, `navigation-sidebar`, `global-drawer` ([Navigation](#navigation)) |
| `header` | `large-title`, `adwaita`, `breeze`, or nothing | `AppletFrame`'s header: Aurore's, or iOS's bar with a large title under it, or the header bar of GNOME or of KDE ([Navigation](#navigation)) |
| `dialog` | `center` (default), `sheet`, `sheet-top`, `fluent`, `adwaita`, `breeze`, `material` | `Dialog`: the centered card, a sheet docked to the bottom edge (full width, rounded on top), or a sheet hanging from the top edge at its own width (rounded at the bottom, as a macOS sheet); the last four are the [dialog](#dialogs) of that toolkit |
| `toast` | `top-right` (default; `bottom-center` where the metric `aurore/notification/margin_bottom` is set, as Cadran does), `bottom-center`, `bottom-right`, `bottom-pill`, `snackbar`, `fluent`, `breeze` | `Application::notify`: where the stack sits; from the bottom edge the newest is the lowest, `aurore/notification/margin_bottom` over the edge (none: as far as from the side), and a centered toast is as wide as its text, up to `aurore/notification/width`, and only fades. `bottom-pill` is libadwaita's: as wide as its text on one line, 46 high, round ends, 24 from the bottom, whatever the `aurore/notification/*` metrics; it slides up from under the edge, then shrinks to 0.95 and fades. `snackbar` is Material 3's: 624 wide at most, 48 high at least, corners of 4, 12 from the bottom; it grows from 0.8 as it appears and goes the same way. One at a time: the next waits for it to leave. `fluent` and `breeze` are [Windows' and KDE's own](#the-toasts-of-windows-and-kde). Any of them can have a [button](#the-button-of-a-toast) |
| `button` | `rect` (default), `pill`, `fluent`, `adwaita`, `breeze`, `material` | `Button`: the style's corner radius, or ends rounded fully, or WinUI's (the default and primary styles: an outline of 1 px darker along one edge instead of a shadow, hover and pressed looks that fade in 83 ms; Cadran's dialogs take its corners, 4 and 8), or libadwaita's (the same two styles: a bold label on a flat fill, 10, 15 then 30 % of the text's colour at rest, hovered and pressed, in 200 ms; the accent lighter, then darker; Cadran's dialogs take its corners, 12 and 18, and its tinted red for a removal), or Breeze's (the same two styles: an outline inside the edge that takes the accent when hovered or pressed, a line of shadow under it, the default one tinted with a fifth of the accent; 82 wide at least; fades of 100 ms; corners of 5 in Cadran's dialogs), or Material 3's (40 high with round ends, 58 wide at least: the default style is its tonal button, primary the filled one, bordered the outlined one, borderless and `BUTTONSTYLE_TEXT` (in the accent) the text one; 8 % of the text's colour over it when hovered, and [Android's ripple](#menus-and-the-ripple) when pressed). A background or a style of the app's own stays as it is |
| `page` | none (default: a fade), `cut`, `fade`, `entrance`, `parallax`, `shift`, `slide-over`, `slide-fade` | The [transition](#page-and-dialog-transitions) between two activities |
| `focus` | `ring` (default), `ring-thin`, `ring-double`, `ring-inset`, `ring-halo`, `frame`, `ring-material`, `fill`, `hover` | The focus mark: the glowing ring, a thin solid ring, a solid ring (`aurore/highlight/stroke_width`) with a line of 1 px inside it (`aurore/highlight/inner`) that keeps it visible on any fill, libadwaita's ring (`aurore/highlight/color1` at 50 %, taken darker on a light page and lighter on a dark one, inside the view's edge or 1 px off a filled button; it comes in from around the view; a context menu marks its line with a gray tint instead), a solid ring in `aurore/highlight/color1` (`aurore/highlight/stroke_width`) off the view by a band of 4 px of the accent, with a still light of the accent around it (the shape says the focus, the colour only adds to it), an outline on the view's own edge (`aurore/highlight/stroke_width`, in the accent) with 30 % of the accent behind it unless the view hides its highlight's background (a button), Material's inset ring (2 px of `aurore/highlight/color1` on the edge, 2 px of `aurore/highlight/inner` inside it, which both grow from the edge; around the pill of a navigation bar), the accent tinted behind the view (no ring), or a lighter tint |
| `menu` | none (default), `material` | `ContextMenu`: the metrics' width, or [Material's](#menus-and-the-ripple) |
| `switch`, `checkbox`, `radio`, `slider`, `field`, `progress`, `segmented` | none (default: Aurore's own), `fluent`, `appkit`, `uikit`, `material`, `adwaita`, `breeze` | The [controls](#controls), each drawn as that toolkit does |
| `list` | none (default: Aurore's own), `fluent`, `adwaita`, `breeze`, `material` | The rows of a list and the titles of its groups ([Lists](#lists)) |
| `dropdown` | none (default: Aurore's panel at the bottom of the screen), `fluent`, `adwaita`, `breeze`, `material` | The control of a `SelectorCell` and the list it opens ([Drop-down lists](#drop-down-lists)); needs a `list` |

The sidebar, dialog, toast, button and controls are read when the view is built, so choose the profile before the screens (a profile changed later reaches the views made after it); the focus mark is read at every frame and the page at every navigation. `tests/unit/variants_tests.cpp` draws each variant (`tests/references/variants_*.png`).

### Who dresses the screens

`screens = cadran` gives the screens to [Cadran](cadran.md): the rail and the header of a main screen, the header and the cards of the others, the version badge, the language, theme and text size buttons, and its sizes (`aurore/applet_frame/header_height`, `aurore/tab_frame/*`, `aurore/sidebar/*`, `aurore/dropdown/listPadding*`, `aurore/notification/*`) over the profile's. On those screens Cadran's rail and header stand in for the `sidebar` and `header` slots; the other slots reach the views as anywhere.

| Profiles | `screens` |
|---|---|
| `boreale`, `windows`, `macos`, `gnome`, `kde`, `android`, `ios`, `web`, `mosaique`, `horizon` | `cadran` |
| `aurore`, `switch`, `vita`, `3ds`, `ps4` | none: the core's sidebar and header, at the profile's sizes |

A profile that inherits one of the first has it too; `screens = core` takes it away (any other name than `cadran` does). A profile registered without an `inherit` starts from `aurore`: `inherit = builtin:boreale` keeps Cadran's screens. Whatever the profile, the theme's colours, Cadran's among them, and the pieces an app asks for itself (`ui::confirm`, `ui::pick`, `cadran::List`, the kit) stay.

`cadran::dresses_screens()` tells which it is. The sizes follow at `refreshProfile()`, the screens when they are made: push them again after a change. `main_screen_follows_the_profile` (`tests/unit/demo_tests.cpp`) goes from one look to the other and back, to the pixel.

### Controls

The six native profiles draw the switch, the check box, the radio button, the slider, the text field, the progress bar and spinner and the segmented control of their platform: `windows` picks `fluent` for the seven slots, `macos` `appkit`, `ios` `uikit`, `android` `material`, `gnome` `adwaita`, `kde` `breeze`. The other profiles name none, and keep Aurore's look: the words "On" and "Off", a round check mark, a round knob.

| | Switch | Check box | Radio button | Slider (track, thumb) |
|---|---|---|---|---|
| `fluent` | 40x20, knob 12 (14 hovered, 17x14 pressed) | 20, corners 4 | 20, dot 12 (14, 10) | 4, 22 with a dot that grows |
| `appkit` | 38x22, knob 20 | 16, corners 5 | 16, dot 5 | 6, 24x20 |
| `uikit` | 64x28, knob 39x24, green | a check mark at the end of the line | the same | 6, 39x24 |
| `material` | 52x32, knob 16 off, 24 on, 28 pressed | 18, corners 2 | 20, dot 12 | 16 cut 6 px around a 4x44 handle |
| `adwaita` | 46x26, knob 20 | 20, corners 6 | 20, dot 8 | 6, 24x18 |
| `breeze` | 36x18 on a 12 px groove, knob 18 | 16 in 20, corners 4 | 16 in 20, dot 6 | 6, 18 |

| | Text field | Progress bar (track) | Spinner | Segmented control |
|---|---|---|---|---|
| `fluent` | 32, corners 4, a 2 px accent line under it when edited | 3 (1) | 32, an arc of 4 | 40, a 16x3 pill under the selected text |
| `appkit` | 21, square, a ring of 3 around it | 6 | 8 spokes in 16 | 22, corners 5, the selected segment filled |
| `uikit` | 34, corners 6 | 6 | 8 spokes in 16 | 32, a capsule that slides, 3 inside the track |
| `material` | 56, upper corners 4, a line of 1 then 2 | 4, cut 4 px before the track, a dot at the end | 40, an arc of 4 | 40, a capsule outlined, a check before the selected text |
| `adwaita` | 34, corners 9, a ring of 2 inside | 8 | up to 64, an arc of an eighth of it | 34, corners 9, the selected toggle lifted, 3 inside |
| `breeze` | 32, corners 5, its outline in the accent | 6, outlined, stripes of 14 when nobody knows the length | 36, the cog of its theme | 36, corners 5, an outlined mark that slides |

- A `BooleanCell` shows the switch at the end of its line, or a check box before its title with `setControl(BooleanControl::CHECKBOX)` (XML: `control="checkbox"`; `text` keeps the words). A `RadioCell` shows its radio button in both states, before its title. A `Slider`, and so a `SliderCell`, is drawn as the platform's; `setPointerSize` then does nothing.
- The marks (`ControlMark`, `views/control_mark.hpp`) show the hover and the press of their cell, and move with the roles `toggle`, `check` and `radio`, at once when the motion is reduced.
- An `InputCell` and an `InputNumericCell` show their value in the platform's field on `fluent`, `adwaita` and `breeze`; on the others a settings row writes the value as text, as macOS, iOS and Android do. `setFieldShown(false)` does the same anywhere. The dialog where a text is typed (`EditTextDialog`) shows it in the field of all six, with the platform's caret. Ctrl+A (Cmd+A on a Mac) selects the whole text, on every profile: what is typed or pasted replaces it.
- A `ProgressBar` says how far a task is (`value`), or that it goes on (`indeterminate`), and a `ProgressSpinner` turns, both to the platform's own loop. `setControlKit(ControlKit::NONE)` keeps Aurore's bars in a spinner.
- A `SegmentedControl` shows one of several choices side by side. Its mark moves with the role `segment`. Without a kit it is a capsule in the accent.
- A menu's corners, its items' and what is around them are metrics: `aurore/menu/corner_radius` (16 by default; 8 on `windows`, 12 on `macos` and `ios`, 4 on `android`, 15 on `gnome`, 5 on `kde`), `aurore/menu/item_radius` and `aurore/menu/padding`. So are its size and its items': `aurore/menu/width` (340), `item_height` (52), `item_padding` (14, on the sides), `item_gap` (0), `item_text_size` (18), `title_text_size` (15), `icon_size` (24), `icon_gap` (14, before the label), `separator_margin` (6, above and below) and `separator_inset` (10, on the sides). `windows` writes WinUI's: items of 37 with 14 px text, 4 apart; `kde` Breeze's: items of 29 with 13 px text.
- What is on takes the accent (`aurore/button/primary_enabled_background`), except the green of iOS. What is off is the toolkit's own black or white tint, and Material's roles come from the accent's tones.
- The panel of a `Dropdown`, the rows, the text dialog and the waiting dialog Cadran dresses keep their own look.

The measures are in `core/controls.cpp`; the `controls` of each guide's table say where each was read (`official` for Windows, Android, GNOME and KDE, `measured` on the HIG's figures for Apple's) and `ctest -R host_profile_reference` compares them. Not measured yet: the knob of the macOS 26 switch, the slider and the check mark's size on iOS, how long Apple's controls take to move, the segmented control of macOS 26 (a capsule; the one drawn is the earlier 22 px one), and the corners, focus ring, caret and selection of Apple's text fields. How far WinUI's indeterminate bar travels comes from its code, which was not read again. Breeze turns an icon of its theme, a cog (`process-working-symbolic`), read from the system with the `breeze` icons; an arc of 3 stands for it elsewhere.

### Menus and the ripple

`menu = material` (`android`) is Material 3's `DropdownMenu`: against its anchor, as wide as its longest line between 112 and 280, its lines from edge to edge and 48 high, on the surface's colour. It opens from 80 % of its size at the point of its anchor, and closes the same way. A line too long goes on under itself, and is as high as its text needs.

What `button = material`, `menu = material`, `list = material`, `segmented = material` and the navigation bar show when pressed is Android's ripple (`StateLayer`, `views/state_layer.hpp`, for a view of the app too): it starts under the finger, or in the middle with a pad, goes to the middle as it grows over the whole control in 450 ms, and fades in 375 ms once let go; several can overlap. With reduced motion it is a flat tint. Its numbers are those of `RippleDrawable` and its shader; the sparkles of Android 12 are left out.

### The toasts of Windows and KDE

`toast = fluent` (`windows`) is WinUI's `InfoBar`, shown as the Community Toolkit's `StackedNotificationsBehavior` does: at the bottom right, 24 from the edges, as wide as its text up to 480, one at a time. It has the mark of a piece of news (an icon of yours takes its place, at 16), a [button](#the-button-of-a-toast) beside the text, or under it when both do not fit, and a cross that closes it. It is there at once and gone at once: `InfoBar` has no animation of its own.

`toast = breeze` (`kde`) is Kirigami's passive notification: in the middle of the bottom edge, 8 from it, up to 450 wide or two thirds of the window, at 90 % of its colour. Three show at most, the oldest at the bottom: a fourth sends it away. Each comes down from 54 over its place, falls under the edge as it shrinks, and lets those over it come down, in 200 ms. It stays 7 s with a button or without, and a press on it closes it.

Both ignore the `aurore/notification/*` metrics, take the press of a finger or a mouse that is on them, and stay as long as the mouse is over them: their time then starts again. Their measures are `toastSpec` and `fitToast` in `aurore/core/controls.hpp`.

### The button of a toast

`Application::notify("Moved to the trash", { "Undo", [] { … } })` puts a button at the end of a toast, as Material 3's snackbar has: a text button of 40, 8 from the edge, in `aurore/notification/action`. It is over the screen, for a finger or a mouse; it takes no focus, so a pad does not reach it: what it does must be possible elsewhere on the screen. The toast stays two and a half times as long (10 s for the snackbar), except under `toast = breeze`, and leaves when the button is pressed. An app that takes the notices over (`notice_sink`) gets it as `Notice::action`.

### Lists

`windows`, `gnome`, `kde` and `android` draw the rows of a screen of settings (`DetailCell`, `BooleanCell`, `SelectorCell`, `SliderCell`, `InputCell`, `RadioCell`, any `RecyclerCell`) and the title of each group (`Header`) as their platform does. The other profiles name no `list`, and keep Aurore's lines.

| `list` | Rows | Around them | Title of a group |
|---|---|---|---|
| `fluent` | WinUI's `SettingsCard`: 68 high, 17 at the sides, one card each, 4 apart | an outline of 1, corners 4; darker at the bottom when hovered | 14 semi-bold, 30 above, 10 under |
| `fluent`, in a `RecyclerFrame` | WinUI's `ListViewItem`: 40 high, 12 at the sides | none: a tint, 4 from the sides and 2 from the next, when hovered or pressed | the same |
| `adwaita` | libadwaita's boxed list: 54 high, 14 at the sides, a line of 1 between two | one card for the group, corners 12, its shadow | 15 bold, 30 above, 14 under |
| `breeze` | Kirigami Addons' `FormCard`: 42 high (47 with a radio button), 12 at the sides, a line of 1 kept 8 from the sides | one card for the group, corners 5, an outline of 1, its shadow | 13 semi-bold, 13 above, 5 under |
| `material` | Material 3's `ListItem`: 56 high, 72 with a value, which is under the title; 16 at the sides | none: on the page itself | 12 medium in the accent, 20 above, 8 under |

- Rows that follow each other in the same box share a card on `adwaita` and `breeze`: anything else between two of them, a `Header` first, starts another card. A row that is hidden or removed leaves its card whole. A row keeps the space an app puts under it (`setMarginBottom`), and then has a card of its own.
- A row shows the hover and the press on its whole width, up to the card's corners. The focus is the profile's: the ring follows the card's corners on the first and last rows; on `kde` a tenth of the text's colour fills the row, as Breeze does.
- On `material` the hover is a tint and the press [Android's ripple](#menus-and-the-ripple), over the whole row, whose corners go from 4 to 12 under the pointer and 16 pressed or focused. The value of a `DetailCell`, a `SelectorCell` or an `InputCell` is written under its title, in 14 over 16; the row is 56 high again when the value is empty. A `SliderCell` keeps its value beside.
- `DetailCell::setOpens(true)` shows the platform's arrow at the end of the row.
- A kit that dresses its rows asks for the plain ones: `cell->setPlainRow()`, `header->setPlain()`. Cadran does it for its own lists, which look the same on every profile. A cell of an app's own reads the measures with `getRowSpec()` (`nullptr` on a plain row) and follows them in `onRowForm()`.
- Its colours are `aurore/list/background`, `aurore/list/border` and `aurore/list/separator` ([themes](themes.md)).

The measures are in `core/controls.cpp` (`listSpec`), and under `controls.list` in each guide's table with where each was read: the sources of WinUI and the Windows Community Toolkit, of libadwaita, and of Kirigami Addons and Breeze. GNOME's and KDE's were then compared with a real window of each toolkit; Windows' were not, for lack of one. Android's were compared with Compose's own render; the title of a group is that of the system's settings (SettingsLib). `ctest -R host_profile_reference` compares the tables, `tests/unit/native_list_tests.cpp` checks the groups and draws each form (`tests/references/native_list_*.png`).

Chosen, for lack of an equivalent: the arrow of a row that opens a screen on `android`, whose settings show none; the titles and values an app writes on two lines or in another size keep them; on `gnome` and `kde` a long list is one card per section, though these desktops draw some of theirs flat; the page is not narrowed to 600 or 540 as their preferences windows are; a row with a radio button is 47 high on `kde`, as the button's own row makes it. The list of a `Dropdown` keeps its own look.

### Cadran's buttons, chips and badges

[Cadran](cadran.md)'s own pieces follow `button` when it is `fluent`, `adwaita` or `breeze`. Every other profile keeps Cadran's look for them, `boreale`, `aurore` and `switch` included.

| | `windows` | `gnome` | `kde` |
|---|---|---|---|
| Button (`cadran::style_button`) | WinUI's `Button`, 32 high; an icon alone is square | libadwaita's, 34 high, 9 at the sides with an icon | Breeze's, 34 high, 32 with an icon alone |
| Button that removes | the accent button in WinUI's critical red | `.destructive-action` | Breeze's default button in its negative colour |
| Chip (`kit::chip`, `ToolChip`) | a `Button`, or a checked `ToggleButton`: 32 high, corners 4 | a button, or a checked toggle: 34 high, corners 9 | Kirigami's `Chip`: 28 high, corners 5 |
| Badge (`kit::pill`, `VersionBadge`, the header's pill) | Fluent 2's `Badge`, medium and tinted: 20 high | 24 high, a tint of the standalone colour | Kirigami's `Badge`: 23 high |
| Count (`TabBadge`) | WinUI's `InfoBadge`: 16 high | the indicator of a `ViewSwitcherSidebar`: 20 high; over an icon, the view switcher's: 13 | the same `Badge`, round; 18 high over an icon |
| Card (`kit::card`, `Card`) | corners 8, an outline of 1, flat | `.card`: corners 12 and its three shadows | Kirigami's card: corners 5, an outline of 1, its shadow |

- The hover, the press and the checked state fade in the toolkit's time and with its curve ([motion](#motion-motion)).
- `kit::corner(kit::RADIUS_CARD)` gives the platform's corner for one of Cadran's: an app that draws its own pieces asks for it rather than for the constant.
- `chipSpec()`, `badgeSpec()` and `cardRadius()` (`core/controls.hpp`) hold the measures. They are the `chip`, `badge` and `card` of the guides' `controls`, with where each was read; `ctest -R host_profile_reference` compares them. `tests/unit/cadran_native_tests.cpp` checks the sizes, the colours of each state and draws the pieces (`tests/references/cadran_*.png`).
- KDE's were measured on Kirigami's own render, GNOME's and Windows' read in their sources: neither was compared with a real window.
- Chosen, for want of a source: WinUI has no badge with words, so `windows` takes Fluent 2's shape with WinUI's colours; libadwaita has none either, so `gnome` tints its standalone colours; Kirigami puts no count over an icon; the mark in a badge is 12, not 16. What an app draws itself keeps its look.

### Drop-down lists

On `windows`, `gnome`, `kde` and `android` a `SelectorCell` shows its choice in the platform's control and opens the platform's list beside it, instead of Aurore's panel at the bottom of the screen.

| `dropdown` | The control | Its list | How it moves |
|---|---|---|---|
| `fluent` | WinUI's `ComboBox`: a box of 32, corners 4, 120 wide at least, at the end of the row | over the control, the chosen line on it: lines of 32 (44 under a finger) 4 apart, a mark of 3x16 in the accent at the left of the chosen one; corners 8, the menu's material and shadow; 504 high at most | opens in 250 ms from the middle of the control, closes on it in 167 ms and fades at the end |
| `adwaita` | `AdwComboRow`: the value and an arrow on the row, which stays lit while the list is open | a popover under the arrow, its point on it: lines of 37, a check after the chosen one; corners 15, 120 wide at least and 400 high at most; it goes over the row for lack of room | none, as GTK |
| `breeze` | Kirigami Addons' `FormComboBoxDelegate`: the title over a box of 30 as wide as the row, corners 5 | under the control, or over it for lack of room: lines of 30, the current one outlined and tinted with the accent, filled with it when pressed; corners 5, 313 wide at least | fades in 100 ms |
| `material` | Material 3's exposed drop-down menu: a filled field of 56 as wide as the row, corners 4 at the top, its label of 12 over the value, a line of 1 at its bottom, 2 in the accent while it is open | as wide as the field, under it or over it for lack of room, 48 from the top and the bottom of the window: lines of 48, the chosen one filled; corners 4 | grows from 80 % of its size and fades in, in 156 ms, and goes the same way |

- The whole row opens the list, as every row of Aurore does. The list opens on the choice; a pad's or the keyboard's up and down go along it, A picks, B or a click outside leaves the choice as it was. A long list scrolls. The motion is left out when it is [reduced](#motion-motion).
- With `fluent`, `breeze` and `material` the row itself stays still under the pointer: its control shows the hover and the press (Material's field shows no hover).
- `setPlainRow()` on the cell gives the plain value and Aurore's panel back, and an app that pushes a `Dropdown` itself still gets that panel on every profile. Cadran's own pickers do not change.
- `ControlDropdown` (`views/control_dropdown.hpp`) is that control for a view of an app's own: `setLabel`, `setOwner`, then `open(title, values, selected, chosen)`. `SelectorCell::getDropdown()` gives the cell's, `nullptr` without one.
- The outline of Breeze's list is `aurore/dropdown/border` ([themes](themes.md)); the rest takes the colours of the buttons, the menus and the accent.

The measures are in `core/controls.cpp` (`dropdownSpec`), and where a list goes in `placeDropdown`; they are under `controls.dropdown` in each guide's table with where each was read. GNOME's and KDE's were compared with a real window of each toolkit; Windows' come from WinUI's sources only, Android's were compared with Compose's own render. `tests/unit/native_dropdown_tests.cpp` drives them with a pad, a mouse and a finger and draws each (`tests/references/native_dropdown_*.png`).

Chosen, for lack of an equivalent: without the platform's icon set the arrow and the check are drawn by Aurore, to the same size; a list with a pad has the lines of the mouse. Letters typed on a keyboard search the open list: [Typing in a list](#typing-in-a-list).

### Navigation

Android, iOS, Windows, GNOME and KDE each have a navigation of their own, drawn as their toolkit does, to its measures (`core/navigation.hpp`):

| `[components]` | On | What it is |
|---|---|---|
| `sidebar = navigation-bar` | `android` | Material 3's navigation bar, under the content: 80 high, equal items 8 apart, a 24 icon over its label, a 56x32 pill behind the active icon that opens from its centre, and shows the hover, the press and the focus (`focus = ring-material` or `fill`). It grows over the bottom safe area. In a window of 600 by 480 or more it is Material's navigation rail instead, 80 wide at the left of the content, its items 4 apart from the top; it changes with the window |
| `sidebar = tab-bar-bottom` | `ios` | iOS 26's tab bar: a capsule 62 high that floats 21 from the window's sides and bottom, a mark that slides from one tab to the next. On a window of 720 or more, 46 high, centred, the labels beside the icons |
| `sidebar = navigation-view` | `windows` | WinUI's `NavigationView`, open: rows of 36 with a 16 icon, 40 apart, on the window's background, the content on its layer with a rounded corner; the 3x16 mark at the left stretches from one row to the other, then lets go of the first. In a window under 1008 wide it folds to 48, its icons alone under a menu button that opens the whole pane (320) over the content; a click beside it, B or a tab chosen closes it. It stays whole when a tab has no icon. Not done: the Minimal mode of windows under 641, which fold like the others |
| `sidebar = navigation-sidebar` | `gnome` | libadwaita's sidebar in a split view: rows of 42 with corners of 9, 44 apart, 6 from the sides, on a pane of its own gray with a line of 1 at its side; a quarter of the window, 180 at least and 280 at most. The chosen row is a tint of the text's colour, a lighter one the pointer's; nothing slides |
| `sidebar = global-drawer` | `kde` | Kirigami's `GlobalDrawer`: rows of 28 with corners of 5 and a 22 icon, 36 apart, 4 from the sides, on the colour of a list with a line of 1 at its side. The chosen row is filled with the accent, the pointer's outlined and tinted with it; nothing slides |
| `header = large-title` | `ios` | The bar (54, its title small and centred) and the title in large under it (34 bold, 52 more). Over a list that starts at the top of the content, the large title leaves with it and the bar's own then shows; over anything else it stays |
| `header = adwaita` | `gnome` | libadwaita's header bar in its flat form: 46 high, the title bold and centred, no line. A list that has scrolled under it is shaded along the bar (a line and 4 px) |
| `header = breeze` | `kde` | The tool bar over Kirigami's pages: 46 high in Plasma's header colour (`aurore/applet_frame/header_background`), a line at its bottom, the title in 18 at 18 from the left |

GNOME's and KDE's bar is in two parts over a `TabFrame` with a pane: the frame's title over the pane, and over the page the tab's label, or the title of the tab's content when it has one (`getAppletFrameItem()->title`, `title=` in XML). GNOME's pane goes up to the top of the window, with its colour and its edge; KDE's bar has a short line between the two. With a page under this one (`pushContentView()`) or a screen, the bar has the desktop's back button, for the mouse and the finger: it does what B does on that page, and the pad does not stop on it. What the app adds to the header, and a page's hint view, goes to the right.

The bars and the pane show an icon with each label: `tabs->addTab("Library", "star", creator)`, or in XML

```xml
<aurore:TabFrame>
    <aurore:Tab label="@i18n/app/tabs/home" icon="home">...</aurore:Tab>
</aurore:TabFrame>
```

The icon is a name of the profile's icon set ([Icons](#icons)) or a Material code point; the other forms (`list`, `rail`, `tabbar`) do not draw it. Without one the label is alone. With a pad or a keyboard, left and right go along a bar, up or A into the content.

The measures are in `tests/references/guides/<id>.json`, under `navigation`, with where each was read: Compose's tokens for Material, WinUI's default styles and `NavigationView.cpp`, libadwaita's and Kirigami's sources, then a real window of both (the panes and the header bars), and for iOS, whose measures Apple does not publish, the figures of the Human Interface Guidelines. `ctest -R host_profile_reference` compares both, `tests/unit/navigation_tests.cpp` checks the places, the focus, the safe area and the scroll, with a picture of each (`tests/references/navigation_*.png`), and `tests/unit/native_header_tests.cpp` the header bars (`native_header_*.png`).

Behind another window (`Application::isWindowFocused()`), KDE's bar takes the window's background, and its lines the window's, as in Plasma.

Known differences: GNOME's header bar does not fade when the window loses the focus, nor does the accent of KDE's controls; neither bar has window buttons (the system draws the title bar) and KDE's has no forward button; an icon given to the frame is 24 high in them (chosen: neither desktop shows one there); the width of KDE's pane is the profile's (`aurore/tab_frame/sidebar_width`, 300), where a drawer takes its content's; the page stops above iOS's bar instead of passing under it, and the bar is a flat colour, not Liquid Glass; an iPad's bar at the top, Windows' compact pane and its menu button on a narrow window, and Material's letter spacing are not there; the title does not grow when the page is pulled down. The curves of iOS's mark and title are not published: the profile's springs stand in for them.

A kit that dresses the sidebar or the header itself goes back to Aurore's plain ones with `TabFrame::useList()` and `AppletFrame::useRegularHeader()`: Cadran does on the screens it dresses, so they look the same on every profile with `screens = cadran`.

### Dialogs

`windows`, `gnome`, `kde` and `android` lay a `Dialog` out as their toolkit does (`dialog = fluent`, `adwaita`, `breeze`, `material`), with its text and its buttons at the platform's sizes:

| | `fluent` (ContentDialog) | `adwaita` (AdwAlertDialog) | `breeze` (Kirigami's Dialog) | `material` (AlertDialog) |
|---|---|---|---|---|
| Card | 320 to 548 wide, 184 high at least, radius 8 | 300 to 372 wide, radius 18 | as wide as its text, up to 540, radius 5 | 280 to 560 wide, radius 28 |
| Title and text | from the left, 20 semibold over 14, on a layer of their own with a line under it | centered, 20 extra bold over 14.7 | from the left, 18 over 13 | from the left, 24 over 14 in the secondary ink |
| Buttons | 32 high, equal shares of the width, 8 apart; one alone takes the second half | 44 high, equal shares, 12 apart; one above another when they do not fit side by side | 34 high, as wide as their text (84 at least), 6 apart, at the end | text alone in the accent, 40 high, 8 apart, at the end; one above another past 560 |
| Cancel | last | first (at the bottom of a stack) | last | first (at the bottom of a stack) |

- `Dialog(title, text)` gives the title its own line; `Dialog(text)` is a card with a text alone. Both fit what they hold. A `Dialog(Box*)` keeps the 720 wide card, since only its author knows how it reads narrower: `setFitsText(true)` fits it too.
- The buttons go in the platform's order whatever the order of `addButton`: the one labelled `hints/cancel` moves to its end of the row. `aurore/dialog/button1` stays the first one added, and has the focus.
- Cadran's dialogs (`ui::confirm`, `ui::notice`, a `dialog_body`) follow: no badge, the platform's title and margins. A body with a table keeps the wide card. A text taller than the screen scrolls.
- The colours are `aurore/dialog/background`, `border`, `layer` and `separator` ([themes](themes.md)).
- Chosen, for want of a source: the 540 of `breeze` (a Kirigami prompt goes as wide as the window), the coral of a dangerous button on `fluent`, `breeze` and `material` (none of these toolkits has one), an empty line between two paragraphs.

The measures are the `dialog` of each guide's `controls`; `Dialog::nativeSpec()` gives them to an app that lays out its own.

## Elevation (`[elevation]`)

How a surface stands over the screen: its shadows, the tone it takes, what it lets through and what dims behind it. The surfaces that are lifted: `menu` (`ContextMenu`), `dialog` (a `Dialog` card), `sheet` (a `Dialog` on an edge, a `Dropdown`'s panel), `toast` (`Application::notify`) and `card` ([Cadran's cards](#cadrans-buttons-chips-and-badges) under `gnome` and `kde`; flat under `windows`). A profile that says nothing of one (Aurore's own, the consoles', the web's) keeps the core's look. An app lifts a view of its own with `View::setElevation(ElevationRole::MENU)`.

| Key | Value | What it is |
|---|---|---|
| `menu` | `x y blur spread light dark, ...` or `none` | The shadows, as CSS writes them, each with its opacity in the light and the dark variant. `blur` is twice the Gaussian's deviation; 0 is a sharp line, and with a spread of 1 an outline. The colour is the theme's `aurore/shadow` |
| `menu_tone` | `light, dark` | Added to the lightness of the theme's background (L\*, 0 to 100): a Material container, a dark surface that gets lighter as it rises. It follows any theme |
| `menu_material` | `blur, saturation, luminosity light, dark, tint light, dark` | A translucent surface: the screen behind it blurred (the deviation, in logical pixels), made livelier, brought to the surface's own lightness by that much, then covered by its colour at the opacity of the tint |
| `menu_scrim` | `light, dark` | The opacity of the theme's `aurore/backdrop` behind it |
| `menu_border` | `line` (default), `none` | The menu's own outline, or none |

The same keys go with `dialog`, `sheet`, `toast` and `card`. An entry that is not understood is skipped with a warning.

| | Menu | Dialog or sheet | Toast | Material |
|---|---|---|---|---|
| `windows` | shadow 16 and the flyout's outline | shadow 64, 30 % smoke | flat, an outline of 1 | acrylic, for the menu |
| `gnome` | the popover's three layers | the floating dialog's, its dimming | `toast`'s two layers | opaque |
| `kde` | Breeze's default shadow (Large) | the same, 30 % black behind | Kirigami's passive notification: 2 lower, 9 around, 36 % | opaque, 30 % of the View colour in a menu |
| `android` | level 2, surface container | dialog: level 3, surface container high; sheet: level 1; 32 % scrim | level 3 | opaque |
| `macos`, `ios` | chosen, Apple publishes none | chosen | the core's | chosen, for the menu |

- **The blur** needs OpenGL 3, OpenGL ES 2 or 3 (desktop, Android, iOS, web). Elsewhere, always on a console, and over a window that shows [the system's own material](#window-material-window), the surface is opaque, with its tone. It copies what is drawn so far, so it is kept for one surface of a screen: the menu.
- A blurred shadow is drawn as three linear ramps, within 2.5 % of its opacity of a Gaussian on a side and 5.5 % in a corner (`ctest -R host_elevation`).
- The values and where each was read are in the `elevation` of each guide's table; `ctest -R host_profile_reference` compares them. Not drawn: the acrylic's 2 % of noise, the 1 px outline of a WinUI dialog.

`aurore/core/elevation.hpp` reads the section and holds the arithmetic, without a window; `views/elevated_surface.hpp` draws.

## Code

`aurore/core/profile.hpp`: `parseProfile`, `Profile`, `ProfileRegistry` (`add`, `addText`, `find`, `resolve`), `chooseProfile`. They need no window, so `tests/host/profile_tests.cpp` covers the format, the registry, the inheritance and the order above (`ctest -R host_profile`).

Logging: Info says which profile is in use and why, Warning an id skipped or a file refused, Debug the registrations and counts, Verbose every candidate and the unknown keys.
