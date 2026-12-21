# Platform profiles

A profile describes how the interface looks and behaves **as a whole**, as data: which variant of each component it uses, a few behavior rules, and which resources it asks the system for. Themes change colors and metrics; a profile changes the *form* (a rail or a side list, a centered dialog or a sheet, a focus ring or a fill). The registry comes first: profiles can be written, registered, chosen and inspected. Of their keys, `[metrics]` (the built-in `switch` profile), `[providers] accent` and `sounds`, and `[behavior]` `glyphs` and `confirm` are read so far (below); the others change no rendering yet. The other profiles (`windows`, `macos`...) and the variants they pick come in later parts.

## Which profile applies

Strongest first:

1. `AURORE_PROFILE=<id>` or `Application::forceProfile(id)` (the demo's `--profile <id>`): for captures and tests on the desktop, like `AURORE_PRESET` and `--simulate`.
2. `Application::setProfile(id)`: the app's, for a look it imposes (Cadran will be one).
3. `Application::setUserProfile(id)`: the user's "Appearance" choice, kept by the app like the theme.
4. `Platform::getNativeProfile()`: the profile that looks like the platform's own interface. The default is `aurore`.
5. `aurore`, the neutral profile: today's rendering, no variant, no provider. It is built in and a file cannot replace it.

An id that is not registered is skipped (logged as a warning) and the next one serves. All of them go before `Application::init()`; after it, `setUserProfile()` or `registerProfile()` then `refreshProfile()` choose again. `Application::getProfileId()` and `getProfile()` give the one in use, its inheritance filled in.

A user's theme file stacks **above** the profile: the profile sets the form, the theme the tint.

## Built-in profiles

`switch` (`resources/profiles/switch.theme`) is the look the console has had since borealis: every metric of the core's table (`core/style.cpp`) is written in its `[metrics]`, and `[components]` names its forms (`sidebar = list`, `focus = ring`, `hints = footer`). Choosing it changes nothing on screen (`tests/profile_switch_tests.cpp` checks every metric, and a layout drawn with and without it is the same picture). The file is compiled into the library by `library/cmake/AuroreProfiles.cmake`, so every app has the profile whatever resources it ships; a new `resources/profiles/<id>.theme` is built in the same way after CMake runs again. The Switch platform's `getNativeProfile()` returns `switch`.

A profile's `[metrics]` sit in the style in this order, the last one winning: the core's table, the profile, what the code or the app sets with `addMetric` / `addLength` (Cadran's sizes), then the theme file's `[metrics]`. A value that is not a number is skipped with a warning.

## The system's accent (`accent = system`)

A profile whose `[providers]` lists `accent = system` asks the platform for its accent colour (`Platform::getSystemAppearance()`, which also says whether the system prefers dark). `Application::refreshProfile()` turns it into a **derived theme** with that accent for the light and the dark variant (the palette key `accent` of [themes.md](themes.md): every key that follows from it is derived), applied as if the user had loaded it. The profile gives the default tint, the user's choice still wins:

- **A theme in use stays.** A theme file or text (`Theme::loadFile`, `Theme::load`) chosen before, or after, is never replaced; the derived one goes only if nothing touched the theme since, and when the profile no longer asks for `system`.
- **Readable whatever the accent.** Each variant's accent is moved toward white or black until it reaches 3:1 against that variant's background (`accentWithContrast`), then the theme derivation makes the inks readable at 4.5:1.
- **A provider that fails breaks nothing.** No provider on the platform, nothing readable (no portal, no registry key), or a value that makes no colour: the default accent (`aurore/accent`) stays, and the reason is logged at Debug level.
- The accent is read when the profile is chosen; call `Application::applySystemAccent()` again to follow a change made while the app runs.

| Platform | Where it is read | Dark or light |
|---|---|---|
| Windows | `HKCU\Software\Microsoft\Windows\DWM\AccentColor` | `AppsUseLightTheme` (then the older undocumented switch) |
| macOS | `AppleAccentColor` (the eight system tints, approached) | `AppleInterfaceStyle` |
| Linux (GLFW) | the desktop portal's `org.freedesktop.appearance` `accent-color` (portal 1.18 and later) | `color-scheme` |
| Linux (SDL), Android, iOS, web, consoles | not read yet: the default accent stays | SDL3 or the console's own setting |

`aurore/core/system_appearance.hpp` holds the parts that need no window (`accentFromPortal`, `accentFromWindows`, `accentFromMacIndex`, `accentWithContrast`, `accentThemeText`), covered by `ctest -R host_system_appearance`; `tests/profile_accent_tests.cpp` covers the choice (applied, no provider, a theme in use, the profile that stops asking).

## Sounds (`sounds = system, pack, none`)

`[providers] sounds` says where the interface sounds (focus, click, back, error...) come from, as a list: the first choice that is available wins.

| Choice | Plays | Available when |
|---|---|---|
| `system` | the app's player (`Application::setAudioPlayer`), or the platform's | the app set a player, or the platform says `hasSystemSounds()` (the Switch: its own interface sounds) |
| `pack` | the app's optional free sound pack (`Application::setSoundPack`, CC0 sounds the app ships) | the app set one |
| `none` | nothing | always |

A profile without a `sounds` key changes nothing (the app's player, or the platform's, as before). A list with no available choice is silent rather than a surprise sound, and an unknown word is skipped with a warning. The `on_sound` hook is asked after the choice: `none` mutes before it. The `switch` profile says `sounds = system`; the other platforms play nothing by default (a PC does not expect a sound), an app that wants a pack puts `sounds = pack, none` in its profile and calls `setSoundPack`. Aurore ships no recording of any console or system: the sounds are the system's at run time, or the app's own free ones.

`getSoundSource()` tells which one is in use. `tests/profile_sounds_tests.cpp` covers the default, `none`, `system` without and with a player, `pack` and its fallback, and an unknown word.

## Controller glyphs and the validate button

The pictures of the controller's buttons in the hints come from a **glyph set**, chosen by the profile's `[behavior] glyphs`:

| `glyphs` | Draws |
|---|---|
| `nintendo` (the default) | A B X Y, L R, ZL ZR... as on the Switch: the code points of the console's shared font (U+E0E0...), which every other platform gets from PromptFont |
| `playstation` | ✕ ○ □ △, L1 R1, L2 R2, L3 R3, Options, Create |
| `xbox` | A B X Y, LB RB, LT RT, Menu, View |
| `keyboard` | Enter, Esc, X, Y, L, R, P (+), M (−), the arrows |
| `auto` | the controller the platform reports (`Application::setControllerGlyphs`, from the name of the gamepad: DualSense, DualShock and Sony pads are `playstation`, Nintendo pads `nintendo`, any other `xbox`), the keyboard's keys when none is plugged in |

A button the sets draw alike (D-pad, sticks on Xbox and keyboard, ZL and ZR on the keyboard) keeps the Nintendo picture. The sets other than the Nintendo one are PromptFont glyphs (SIL OFL) in `font/aurore_buttons.ttf`, at the Switch's code point plus an offset (`tools/make_fonts.py`, [fonts.md](fonts.md)); the Switch's own shared font has no such code points, so the `switch` profile says `glyphs = nintendo`. `glyphFor(set, button)` (`aurore/core/glyphs.hpp`) gives the text of a button, `Hint::getKeyIcon` the one of the set in use (`Application::getGlyphSet()`). The hints are drawn again when the set changes (a controller plugged in, another profile). An unknown value is logged as a warning and `nintendo` is used.

`[behavior] confirm = a | b` says which button validates: `b` swaps A and B as on a Japanese console (`Application::setSwapInputKeys`, [input.md](input.md)): a PS5 profile asks for it where the region does. A profile without `confirm` leaves what the platform or the app chose, and the platform's choice comes back when the profile changes for one without it.

`tests/profile_glyphs_tests.cpp` covers the choice (default, profile, `auto` with and without a controller, unknown values) and `ctest -R host_glyphs` the names and the code points.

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
[providers]                  # what to ask the system, in order of preference
font  = system-ui
icons = segoe-fluent, material
[colors]                     # a theme's keys, like [metrics]
[metrics]
aurore/button/corner_radius = 4
```

- A missing `schema` counts as 1. A **newer** `schema` is taken as absent, without an error (a warning is logged), and the file is never written over.
- A key or a section this version does not know is kept (`Profile::unknown`) and logged at Verbose level; it is not an error.
- A line without `key = value`, or a bad section, is skipped with a warning. A file without a valid `[profile] id` is ignored.
- `inherit`: the child's keys win over the parent's. An unknown parent stops at the neutral profile, a cycle is cut, each with a warning.

## Code

`aurore/core/profile.hpp`: `parseProfile`, `Profile`, `ProfileRegistry` (`add`, `addText`, `find`, `resolve`), `chooseProfile`. They need no window, so `tests/host/profile_tests.cpp` covers the format, the registry, the inheritance and the order above (`ctest -R host_profile`).

Logging: Info says which profile is in use and why, Warning an id skipped or a file refused, Debug the registrations and counts, Verbose every candidate and the unknown keys.
