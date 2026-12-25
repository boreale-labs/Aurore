<div align="center">

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/banner-light.webp">
  <img src=".github/readme/banner-dark.webp" alt="Aurore: a C++ interface library for consoles, phones and desktops" width="760">
</picture>

</div>

# Aurore

A C++23 UI library for controller-driven apps: XML layouts (Yoga), focus navigation, touch and mouse, themes, 15 languages. It started as a fork of [borealis](https://github.com/xfangfang/borealis) and is used by [PlayGuard](https://github.com/boreale-labs/PlayGuard) and [Pulka](https://github.com/boreale-labs/Pulka).

[![latest release](https://img.shields.io/github/v/release/boreale-labs/Aurore?label=release&color=blue)](https://github.com/boreale-labs/Aurore/releases/latest)
[![CI](https://github.com/boreale-labs/Aurore/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/boreale-labs/Aurore/actions/workflows/ci.yml?query=branch%3Amain)
[![license: GPLv3 · Apache 2.0](https://img.shields.io/badge/license-GPLv3%20%C2%B7%20Apache%202.0-blue.svg)](#license-and-credits)

[Getting started](docs/getting-started.md) · [Documentation](https://aurore.boreale.dev/?utm_source=github&utm_medium=readme) · [API reference](https://aurore.boreale.dev/api/?utm_source=github&utm_medium=readme) · [Demo in the browser](https://aurore.boreale.dev/demo/?utm_source=github&utm_medium=readme) · [Migrating from borealis](docs/migrating-from-borealis.md) · [GBAtemp thread](https://gbatemp.net/threads/release-aurore-a-c-ui-library-for-switch-homebrew-and-more-borealis-fork-try-it-in-your-browser.686094/)

## Example

Screens are written in XML and handled in C++. Focus, the button hints of the footer, touch and mouse are handled by the library.

<picture>
  <source media="(prefers-color-scheme: light)" srcset="site/assets/shots/hello/en-US-light.webp">
  <img src="site/assets/shots/hello/en-US-dark.webp" alt="The screen the code below draws: a line of welcome, a button that has the focus, and at the bottom what the controller's buttons do" width="100%">
</picture>

```xml
<aurore:Box title="Hello" axis="column" alignItems="center" justifyContent="center" gap="20">
    <aurore:Label text="Welcome to Aurore!" fontSize="24" />
    <aurore:Button id="hello_button" style="primary" width="300" text="Say hello" />
</aurore:Box>
```

```cpp
button->registerClickAction([](aurore::View*) {
    aurore::Application::notify("Hello!");
    return true;
});
```

With [hot reload](docs/hot_reload.md) on, a saved XML file is reloaded in the running desktop build. [The whole screen, step by step](docs/getting-started.md).

## Platforms

<img src=".github/readme/screens.webp" alt="The same demo on a phone, a PS4's television, a Switch, a PS Vita and a New 3DS" width="100%">

Nintendo Switch, PS4, PS Vita, New 3DS, Android, iOS, Windows, macOS, Linux and the browser, with OpenGL, OpenGL ES, deko3d, GXM or SDL_GPU. The desktop build simulates each console's screen (`--simulate`). The Switch 2 is in beta, never run on a real one yet. [Platforms](docs/platforms.md)

## Themes

<picture>
  <source media="(prefers-color-scheme: light)" srcset=".github/readme/looks-light.webp">
  <img src=".github/readme/looks-dark.webp" alt="The demo's game library in four themes: Cadran, Aurora, Winter and Prism" width="100%">
</picture>

Colours, radii and pictures come from a theme file, which can be changed at run time; the contrast is checked when it loads. [Themes](docs/themes.md)

## Features

- **Components**: tabs, recycling lists and grids, settings cells, dialogs, action sheets, toasts, sliders, Markdown.
- **Languages**: 15, switched at run time; colour emoji and right-to-left text as options.
- **Accessibility**: a role, a label and a value for every view, high-contrast themes, a text scale, reduced motion.
- **Headless tests**: a harness presses the buttons, reads what is shown and compares screenshots. [Testing](docs/testing.md)
- **Inspector** (F12): the tree of views, the box model, the theme's colours. [Inspector](docs/inspector.md)
- **Hooks**: an app can replace what the core does (focus, toasts, dialogs…) without a fork. [Hooks](docs/hooks.md)

On `main`, for the next release: [platform profiles](docs/profiles.md), which give one screen the controls of each system.

## Use it in your project

> [!IMPORTANT]
> **An app built with Aurore is GPLv3.** [Cadran](docs/cadran.md), the look every app gets, is GPLv3 and linked into it. The code that comes from borealis stays under Apache 2.0.

1. Build your project as **C++23** or later, with CMake 3.20 or later, without `-fno-rtti` or `-fno-exceptions`.
2. Add Aurore as a submodule:

   ```sh
   git submodule add -b main https://github.com/boreale-labs/aurore.git library/aurore
   git submodule update --init --recursive
   ```

3. Copy its `resources` folder to the root of your project.
4. In your `CMakeLists.txt`, include `library/aurore/library/cmake/commonOption.cmake` and `toolchain.cmake` before `project()`, `add_subdirectory(library/aurore/library)` after it, and link `Aurore::aurore`. It brings its include directories, definitions and dependencies with it.

   The build options are prefixed: `AURORE_PLATFORM` (`DESKTOP`, `SWITCH`, `PSV`, `PS4`, `3DS`, `ANDROID`, `IOS`, `TVOS`, `WEBOS`), `AURORE_WINDOW` (`SDL3`, `GLFW`, `SDL2`), `AURORE_GRAPHICS` (`GL3`, `GL2`, `GLES2`, `GLES3`, `DEKO3D`, `GXM`, `SDLGPU`), `AURORE_LIBROMFS`, `AURORE_FREETYPE`, `AURORE_FRIBIDI`… ([`commonOption.cmake`](library/cmake/commonOption.cmake) lists them). Only these are read; `PLATFORM_DESKTOP`, `USE_GLFW`, `USE_DEKO3D`… are then set as plain variables for the app's own tests.

   On the desktop, `-DAURORE_INSTALL=ON` (with `AURORE_LIBROMFS=OFF`) installs the library instead, for `find_package(Aurore)` and `Aurore::aurore`.

5. Pick a version: the submodule can follow a release tag (`vX.Y.Z`), and [`CHANGELOG.md`](CHANGELOG.md) says what each one changes. From 1.0, semantic versioning: a breaking change waits for 2.0. In code, `AURORE_VERSION` and `AURORE_VERSION_AT_LEAST(1, 1, 0)` come with `aurore.hpp`; an installed Aurore answers `find_package(Aurore 1.0)`.

> [!TIP]
> Starting from scratch? Copy [**`examples/template/`**](examples/template/README.md): a minimal app (one XML screen, its strings, an icon) whose CMake builds a desktop binary and a Switch `.nro` with Aurore as a submodule. Upstream's [template](https://github.com/xfangfang/borealis_template) has the build files for the other platforms.

## Build the demo

On Windows, macOS or Linux:

```sh
git clone --recursive https://github.com/boreale-labs/aurore.git
cd aurore
cmake -B build_pc -DAURORE_PLATFORM=DESKTOP
cmake --build build_pc
./build_pc/aurore_demo
```

Aurore builds with CMake only (3.20 or later): upstream's xmake files (`xmake.lua`, `uwp.lua`), untested and behind the CMake build, are gone.

With CMake 3.25 or later and Ninja, the presets in `CMakePresets.json` do the same for the usual targets, in `build/<preset>` (`cmake --list-presets`: also `desktop-debug`, `desktop-asan` and `tests`):

```sh
cmake --preset desktop-sdl3        # or desktop-glfw, desktop-sdl (SDL2)
cmake --build --preset desktop-sdl3
./build/desktop-sdl3/aurore_demo
cmake --workflow --preset tests    # configure, build and run the tests

export DEVKITPRO=/opt/devkitpro    # Switch: switch-deko3d or switch-gl (OpenGL)
cmake --preset switch-deko3d
cmake --build --preset switch-deko3d   # build/switch-deko3d/aurore_demo.nro
```

With the resources built in (`AURORE_LIBROMFS`), `AURORE_RESOURCES_DIR` makes the app read a file from that folder first, falling back to the built-in copy: `AURORE_RESOURCES_DIR=resources ./build/desktop-sdl3/aurore_demo` picks up changed XML, images or translations without a rebuild, only a restart.

New to it? [**Aurore in 15 minutes**](docs/getting-started.md) goes from the demo to a screen of your own on the Switch. `./build_pc/aurore_demo -t winter` (or `aurora`, `prism`, `builtin:halloween`…) starts it with a theme, and `--simulate 3ds` (or `switch`, `vita`, `ps4`, `phone`) on a console's screen, the console drawn around it ([platforms.md](docs/platforms.md#simulated-platforms)). The [API reference](https://aurore.boreale.dev/api/?utm_source=github&utm_medium=readme) has every class, sorted by theme, and two debugging aids are a switch away: the [inspector](docs/inspector.md) (F12) and [hot reload](docs/hot_reload.md) of the XML and the theme.

The other platforms (Windows, macOS, the Switch and the Switch 2 (beta), PS Vita, PS4, the New 3DS family, Android, iOS, LG webOS TV, a browser) have their toolchains and commands, the CI's, in [**docs/platforms.md**](docs/platforms.md).

<details>
<summary>What the demo shows, tab by tab</summary>
<br>

- **Welcome**: Aurore in a sentence over an aurora drawn with nanovg, a dashboard of live cards (a ring, bars, figures), a tile per tab.
- **Library**: 302 made-up games, their covers key art made up for the demo (28 pictures, eight genres, `tools/gen/make_covers.py`), in a grid that keeps only the cells on screen; sorted, filtered by genre, a menu on each, a page for each with a row of games like it; the same games by genre in a long recycled list.
- **Components**: borealis' button styles and Cadran's, cells in cards, bars, chips, pills, keys, every dialog, sheet and toast, images, icons, an empty list, Markdown, and a screen of settings cells.
- **Motion**: easings drawn and played, state styles and their transitions (XML only), the focus gliding and shaking, reduced motion, the transform lab.
- **Text and languages**: the 15 languages switched live, the text sizes, scripts and emoji, long texts (scrolling, shrinking, wrapping), the text lab.
- **Themes**: light or dark, every palette used at once (Cadran's, the demo's files with Boréale's night, Aurore's presets), a theme file in a few lines.
- **Input**: a controller drawn as the app reads it, with a test mode; touch and mouse traces; the keyboard's keys; the footer's hints.
- **For developers**: the frame measured live, the inspector, the debug layer, redraw on demand, the layout lab, data binding and what a screen reader would say, how a page is written.
- **About Aurore**: credits and licences.

</details>

## Coming from borealis

Aurore is [borealis](https://github.com/natinusala/borealis) under a new name: a fork of [xfangfang/borealis](https://github.com/xfangfang/borealis) (the `wiliwili` branch), maintained by [JigSawFr](https://github.com/JigSawFr) for [PlayGuard](https://github.com/boreale-labs/PlayGuard) and [Pulka](https://github.com/boreale-labs/Pulka). It follows upstream, and adds fixes and features picked from other forks and the changes those apps need, each one opt-in unless it is a fix.

Change the submodule and rename `brls` (`aurore::`, `<aurore.hpp>`, `AURORE_`): most apps then run unchanged. [The migration guide](docs/migrating-from-borealis.md) lists every line.

[Side by side with borealis](https://aurore.boreale.dev/borealis/?utm_source=github&utm_medium=readme) · [every change and its API](docs/changes.md) · [upstream's wiki](https://github.com/xfangfang/borealis/wiki)

## Under the hood

<details>
<summary>The versions Aurore is built with, and what checks every change</summary>
<br>

<!-- under-the-hood: begin (tools/ci/stack.py writes this) -->
| | Version |
| --- | --- |
| Language | C++23 |
| CMake | 3.20–3.31 |
| SDL3 | 3.4.22 |
| SDL | 2.32.10 |
| GLFW | 3.6.0 |
| glad | 2.0.8 |
| Yoga | 3.2.2 |
| TinyXML-2 | 11.0.0 |
| JSON for Modern C++ | 3.12.0 |
| stb_image | 2.34 |
| stb_truetype | 1.28 |
| Tweeny | 4.2.0 |
| Twemoji | 17.0.3 |
| Android Gradle Plugin | 9.5.3 |
| Gradle | 9.9.4 |
| Android NDK | r30 |
| Android API | 36 |
| Emscripten | 7.0.5 |

Every pull request is checked by the headless test harness, pixel-by-pixel comparison against reference screenshots, and the checks of Cadran's text code; CI jobs build every platform, consoles included; the demo runs under AddressSanitizer and UndefinedBehaviorSanitizer, and in headless Chromium for its build in a browser; Markdown and theme files are fuzzed; a build fails on a deprecated API; every file says its licence (REUSE); every GitHub Action used is pinned to a commit; every Monday, `tools/ci/check_upstream.py` compares the bundled components with their upstream's latest release and keeps an issue open with those behind. The versions are those of the build files and [`THIRD_PARTY_NOTICES.md`](resources/THIRD_PARTY_NOTICES.md), which `tools/ci/check_notices.py` checks against the sources; `tools/ci/stack.py` writes this section. The counts (tests, references, CI jobs, pinned actions) change with almost every pull request, so they are not kept here: `python3 tools/ci/stack.py --json` prints them, and the site shows them.
<!-- under-the-hood: end -->

</details>

## Documentation

Also on [aurore.boreale.dev](https://aurore.boreale.dev/?utm_source=github&utm_medium=readme), with a search and the [API reference](https://aurore.boreale.dev/api/?utm_source=github&utm_medium=readme). How the site is made: [site/README.md](site/README.md).

| Page | |
| --- | --- |
| [Aurore in 15 minutes](docs/getting-started.md) | From the demo to a screen of your own on the Switch |
| [Every change and its API](docs/changes.md) | What Aurore adds to borealis, with the call, attribute or option for each |
| [Migrating from borealis](docs/migrating-from-borealis.md) | The submodule, the CMake target, the resources, Cadran, what changes on screen |
| [Platforms](docs/platforms.md) | Building on Linux, macOS, Windows, the Switch, PS Vita, PS4, the New 3DS (New 3DS, New 3DS XL, New 2DS XL), Android, iOS, LG webOS TV and in a browser; the consoles simulated on the desktop |
| [Porting an app](docs/porting.md) | What an app's code and resources should mind on each platform |
| [Architecture](docs/architecture.md) | The layers, the main loop, layout, focus, ownership, themes, platforms, threads, resources |
| [Views](docs/views.md) | Every XML tag, its class and its header |
| [Themes](docs/themes.md) | Theme files and folders, presets, pictures, decorations, keys |
| [Cadran](docs/cadran.md) | The look and its kit |
| [Styles](docs/styles.md) | State styles, transitions, data binding, accessibility |
| [Components](docs/components.md) | The views Aurore adds |
| [Safe areas](docs/safe-areas.md) | Notches, rounded corners, system bars and a TV's overscan kept clear, edge to edge |
| [XML attributes](docs/xml-attributes.md) | Every attribute of every view, generated from the sources |
| [Keyboard and mouse](docs/input.md) | The keys for the controller's buttons, the mouse |
| [Testing](docs/testing.md) | The test harness |
| [Fonts](docs/fonts.md) | The fonts on each platform, the buttons' code points, Chinese, Japanese and Korean |
| [Inspector](docs/inspector.md) · [Hot reload](docs/hot_reload.md) | Debugging aids |
| [Hooks](docs/hooks.md) | What an app can plug into the core |
| [Environment variables](docs/environment.md) | Every variable Aurore reads, for debugging and tests |
| [Overlay](docs/overlay.md) | Design note on a Switch overlay mode (not built) |

## Made with borealis

| Project | |
| --- | --- |
| [Moonlight-Switch](https://github.com/XITRIX/Moonlight-Switch) | Moonlight game streaming for Nintendo Switch |
| [PlayGuard](https://github.com/boreale-labs/playguard) | Parental controls for Nintendo Switch, on the console |
| [Pulka](https://github.com/boreale-labs/pulka) | A game library, catalogue and downloads for Nintendo Switch |
| [SimpleModDownloader](https://github.com/PoloNX/SimpleModDownloader) | GameBanana mods, downloaded on the Switch |
| [switchfin](https://github.com/dragonflylee/switchfin) | Jellyfin client for PC, PS4 and Nintendo Switch |
| [UpcomingSwitchGames](https://github.com/PoloNX/UpcomingSwitchGames) | The upcoming Switch games |
| [wiliwili](https://github.com/xfangfang/wiliwili) | bilibili client for PC, PS4, PS Vita, Xbox and Nintendo Switch |

## Contributing

[`CONTRIBUTING.md`](CONTRIBUTING.md) has the build, the tests, the format and the rules for pull requests; [`SECURITY.md`](SECURITY.md) says how to report a vulnerability privately. Where the project is going is in [`ROADMAP.md`](ROADMAP.md), what shipped in [`CHANGELOG.md`](CHANGELOG.md), and how we treat each other in [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md). The default branch is `main`; upstream's is `wiliwili`. Picks from upstream and other forks keep their author and their `cherry picked from` line; commits follow [Conventional Commits](https://www.conventionalcommits.org/).

## How it's made

[![Human-led, AI-assisted](https://raw.githubusercontent.com/boreale-labs/boreale/main/branding/badge-ai.svg)](https://boreale.dev/how/?utm_source=github&utm_medium=readme)

Aurore's own changes to borealis are built by [JigSawFr](https://github.com/JigSawFr), a full-stack
engineer who has shipped production software for years, with AI coding
assistants as part of the toolbox.

- **I decide**: architecture, scope, what ships and what doesn't.
- **AI helps write**: first drafts of code and tests, docs, and the translations.
- **I review everything**: every change is read, tested (on a real console when it touches
  the console) and signed before it reaches `main`.

borealis itself is its authors' work. Nothing in the library calls an AI
service. More on [boreale.dev](https://boreale.dev/how/?utm_source=github&utm_medium=readme).

## License and credits

borealis' code is **Apache 2.0** ([`LICENSE`](LICENSE)); Cadran is **GPLv3** ([`LICENSE.GPL`](LICENSE.GPL)), and so is an app built with it. [`NOTICE`](NOTICE) says which is which, and [`resources/THIRD_PARTY_NOTICES.md`](resources/THIRD_PARTY_NOTICES.md) lists what is bundled (the libraries in `library/lib/extern`, Inter, PromptFont, Sora, Material Icons, Twemoji) with its licence. Maintained by [JigSawFr](https://github.com/JigSawFr).

<details>
<summary>Credits</summary>
<br>

- borealis was created by [natinusala](https://github.com/natinusala/borealis) and its [contributors](AUTHORS); carried on by [xfangfang](https://github.com/xfangfang/borealis) and [dragonflylee](https://github.com/dragonflylee).
- Changes picked from the forks of Nika0000, Kelvin Wong, kawaii-flesh, Alexander Kiselev, youngzyl, Elias da Rosa, XITRIX, CostelaBR, PalindromicBreadLoaf and xlanor, each commit keeping its author.
- Built on [nanovg](https://github.com/memononen/nanovg), [Yoga](https://github.com/facebook/yoga), [GLFW](https://www.glfw.org/), [SDL](https://www.libsdl.org/), [tinyxml2](https://github.com/leethomason/tinyxml2), [nlohmann/json](https://github.com/nlohmann/json), [tweeny](https://github.com/mobius3/tweeny) and the others in `library/lib/extern`, under their own licences.
- The text font is [Inter](https://rsms.me/inter/) and the controller buttons come from [PromptFont](https://shinmera.com/promptfont) by Shinmera (Yukari Hafner), both under the SIL Open Font License.
- The demo's logo by @MeganRoshelle; Aurore's icon and banner in [`.github/branding`](.github/branding).

</details>

<sub>Aurore is not affiliated with or endorsed by Nintendo. Nintendo Switch is a trademark of Nintendo.</sub>
