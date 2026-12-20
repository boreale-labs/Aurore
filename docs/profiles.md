# Platform profiles

A profile describes how the interface looks and behaves **as a whole**, as data: which variant of each component it uses, a few behavior rules, and which resources it asks the system for. Themes change colors and metrics; a profile changes the *form* (a rail or a side list, a centered dialog or a sheet, a focus ring or a fill). The registry lets profiles be written, registered, chosen and inspected; the `[components]` keys below are read (the first variants), the `[behavior]`, `[providers]`, `[colors]` and `[metrics]` keys not yet. The profiles themselves (`switch`, `windows`, `macos`...) come in later parts.

## Which profile applies

Strongest first:

1. `AURORE_PROFILE=<id>` or `Application::forceProfile(id)` (the demo's `--profile <id>`): for captures and tests on the desktop, like `AURORE_PRESET` and `--simulate`.
2. `Application::setProfile(id)`: the app's, for a look it imposes (Cadran will be one).
3. `Application::setUserProfile(id)`: the user's "Appearance" choice, kept by the app like the theme.
4. `Platform::getNativeProfile()`: the profile that looks like the platform's own interface. The default is `aurore`.
5. `aurore`, the neutral profile: today's rendering, no variant, no provider. It is built in and a file cannot replace it.

An id that is not registered is skipped (logged as a warning) and the next one serves. All of them go before `Application::init()`; after it, `setUserProfile()` or `registerProfile()` then `refreshProfile()` choose again. `Application::getProfileId()` and `getProfile()` give the one in use, its inheritance filled in.

A user's theme file stacks **above** the profile: the profile sets the form, the theme the tint.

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

## Component variants

`[components]` picks, per slot, one of the variants the core draws. A slot left out, or a variant this version does not know, is the core's own look (nothing is logged for an unknown name: a newer profile still loads). Read by `Application::getVariant(slot)`.

| Slot | Variants | What changes |
|---|---|---|
| `sidebar` | `list` (default), `rail`, `tabbar` | `TabFrame`'s sidebar: the column of labels (410 wide), a narrow rail of short centered labels (120 wide), or a row of tabs on top (64 high, the active one underlined; no separators) |
| `dialog` | `center` (default), `sheet` | `Dialog`: the centered card, or a sheet docked to the bottom edge, full width, rounded on top |
| `toast` | `top-right` (default), `bottom-center`, `bottom-right` | `Application::notify`: where the stack sits; from the bottom edge the newest is the lowest, and a centered toast only fades |
| `button` | `rect` (default), `pill` | `Button`: the style's corner radius, or ends rounded fully |
| `focus` | `ring` (default), `ring-thin`, `fill`, `hover` | The focus mark: the glowing ring, a thin solid ring, the accent tinted behind the view (no ring), or a lighter tint |

The sidebar, dialog, toast and button are read when the view is built, so choose the profile before the screens (a profile changed later reaches the views made after it); the focus mark is read at every frame. Screens that **Cadran dresses** (an `AppletFrame` with a header, its rail, its dialogs and toasts) keep Cadran's own look for now: the variants reach the core's views, and Cadran joins when it becomes the `boreale` profile. `tests/variants_tests.cpp` draws each variant (`tests/references/variants_*.png`).

## Code

`aurore/core/profile.hpp`: `parseProfile`, `Profile`, `ProfileRegistry` (`add`, `addText`, `find`, `resolve`), `chooseProfile`. They need no window, so `tests/host/profile_tests.cpp` covers the format, the registry, the inheritance and the order above (`ctest -R host_profile`).

Logging: Info says which profile is in use and why, Warning an id skipped or a file refused, Debug the registrations and counts, Verbose every candidate and the unknown keys.
