# Platform profiles

A profile describes how the interface looks and behaves **as a whole**, as data: which variant of each component it uses, a few behavior rules, and which resources it asks the system for. Themes change colors and metrics; a profile changes the *form* (a rail or a side list, a centered dialog or a sheet, a focus ring or a fill). The registry lets profiles be written, registered, chosen and inspected. Today only `[metrics]` is read (the first built-in profile, `switch`, uses it); `[components]`, `[behavior]`, `[providers]` and `[colors]` are kept and not read yet. The other profiles (`windows`, `macos`...) and the variants they pick come in later parts.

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
