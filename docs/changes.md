# Every change and its API

What Aurore adds to [borealis](https://github.com/xfangfang/borealis) (its `wiliwili` branch), and the call, attribute or option for each. Side by side with borealis: [aurore.boreale.dev/borealis/](https://aurore.boreale.dev/borealis/?utm_source=github&utm_medium=docs). Back to the [README](../README.md).

This page follows `main`: the [changelog](../CHANGELOG.md) says what each release has.

## Themes

[docs/themes.md](themes.md)

| Change | API |
| --- | --- |
| Every colour by theme key, switched live without rebuilding the screens | `View::setThemeColor`, XML `@theme/…`, `View::onThemeChanged`, `Application::getThemeChangedEvent` |
| Theme files: metadata, `inherit`, `[light]`/`[dark]`, a palette from one accent, `@include` | `Theme::loadFile`, `Theme::inspect`, `Theme::listThemes` |
| Presets: high contrast, Ocean, Amethyst, Sand, nine seasons and feasts, *Seasonal* | `builtin:<id>` · `Theme::seasonalTheme`, `Theme::followCalendar` |
| Contrast checked for every theme (WCAG 4.5:1 and 3:1) | `Theme::addContrastCheck` · `aurore_demo --check-themes` |
| Theme folders with their pictures, kept inside the folder | `<id>/theme.theme` · `Theme::resolveAsset` |
| Background pictures, their fit, a veil, translucent surfaces | `background_image`, `background_fit`, `background_dim`, `surface_opacity` · `Theme::addSurfaceKey` |
| Logo, icons, app image slots, a thumbnail | `logo`, `icon.<name>`, `image.<slot>`, `preview` · `Theme::addImageSlot`, `Image::setThemeImage` |
| Backdrops, decor strips, particles (still with reduced motion) | `backdrop.*`, `decor.*`, `particles*` · `View::setThemeArea` |
| Cadran's palette picker, each palette with a swatch and a motif | `ui::pick_palette` · `icon =` |

## Styles, views and tools

| Change | API |
| --- | --- |
| Styles per state, transitions, data binding, accessibility | [docs/styles.md](styles.md) |
| Recycling grid and row, context menu, icon button | [docs/components.md](components.md) |
| A test harness: no window, simulated time, inputs by call, screenshots compared | `-DAURORE_BUILD_TESTS=ON` · [docs/testing.md](testing.md) |
| An inspector drawn over the app, on every platform | F12 or L3+R3 · [docs/inspector.md](inspector.md) |
| Hot reload of the XML and the theme on the desktop | [docs/hot_reload.md](hot_reload.md) |
| Hooks: events and decisions an app plugs into, a token per subscription, nothing paid when unused | [docs/hooks.md](hooks.md) |
| Frame profiler | `Profiler::setEnabled(true)`, or `AURORE_PROFILE=1` outside release builds |

## Layout and drawing

| Change | API |
| --- | --- |
| Gaps between a box's children | `gap`, `rowGap`, `columnGap` (XML) · `Box::setGap`, `setRowGap`, `setColumnGap` |
| Wrapping boxes, focus moving across their lines | `flexWrap="wrap"` · `Box::setWrap` |
| Yoga 3.2, standard CSS flexbox | `Application::getYogaConfig()` |
| Width and height measured with or without padding and border | `boxSizing="borderBox"` (default) or `"contentBox"` · `View::setBoxSizing` |
| A view whose position offsets are ignored and that absolute children skip to find their reference | `positionType="static"` · `PositionType::STATIC` |
| A radius for each corner | `cornerTopLeftRadius`… (XML) · `View::setCornerRadius(tl, tr, br, bl)` |
| A density for the lengths (comfortable, compact, dense), the text untouched; lengths in `dp` | `16dp` (XML) · `Application::setDensity`, `aurore::dp()` · `AURORE_DENSITY` · [docs/styles.md](styles.md#density-of-the-lengths) |
| Classes of screen width (compact, medium, expanded), and attributes for one of them | `compact:`, `medium:`, `expanded:` (XML) · `Application::getWidthClass` |
| A small screen's design size, density and text scale in one go | `Application::usePreset(PRESET_SMALL_SCREEN)` · `Platform::getLayoutPreset` · `AURORE_PRESET` |
| A look per platform as data: components' variants, behavior, system providers | `Application::setProfile` · `Platform::getNativeProfile` · `Application::getSystemProfile` (windows, macos, gnome) · `AURORE_PROFILE` ([docs/profiles.md](profiles.md)) |
| Another look for an app to offer: a main screen over a landscape, values chosen in a sheet at the side, the app's own accent | the `mosaique` profile · `cadran::mosaic` (`Landscape`, `Stage`, `Tile`, `Grid`, `Tabs`, `Column`, `open_side_sheet`) · `Application::setProfileAccent` ([docs/profiles.md](profiles.md#the-mosaic-look-mosaique)) |
| A main screen where the landscape shows the data: places named at the top, a day or a download on the shore, a lake that reflects | the `horizon` profile · `cadran::horizon` (`places`, `top_bar`, `ShoreLine`) · `mosaic::Landscape` (`set_shore`, `reflect`, `set_veil`) ([docs/profiles.md](profiles.md#the-horizon-look-horizon)) |
| The platform's own switch, check box, radio button, slider, text field, progress bar, spinner and segmented control, to its toolkit's measures (WinUI 3, macOS, iOS, Material 3, libadwaita, Breeze) | the `switch`, `checkbox`, `radio`, `slider`, `field`, `progress` and `segmented` slots of a profile · `ProgressBar`, `SegmentedControl` · `BooleanCell::setControl` · `control="checkbox"` in XML ([docs/profiles.md](profiles.md#controls)) |
| The platform's own rows and groups of a list (WinUI's cards, libadwaita's boxed lists, KDE's form cards) and its side pane | the `list` and `sidebar` slots of a profile · `RecyclerCell::setPlainRow` for a kit that draws its own ([docs/profiles.md](profiles.md#lists)) |
| The platform's own drop-down list on Windows, GNOME, KDE and Android: its control, its list beside it, how it opens (WinUI's ComboBox, AdwComboRow, Kirigami's combo box, Material 3's exposed menu) | the `dropdown` slot of a profile · `SelectorCell`, `ControlDropdown` ([docs/profiles.md](profiles.md#drop-down-lists)) |
| The platform's own dialog on Windows, GNOME and KDE: its card, its title, its buttons in its order (WinUI's ContentDialog, AdwAlertDialog, Kirigami's Dialog) | the `dialog` slot of a profile · `Dialog(title, text)` ([docs/profiles.md](profiles.md#dialogs)) |
| The platform's own navigation: Android's bar and iOS's at the bottom, Android's rail in a large window, Windows' pane, folded to its icons in a narrow window, iOS's large title that leaves with the page, the header bar of GNOME and KDE with its back button | the `sidebar` and `header` slots of a profile · `TabFrame::addTab(label, icon, …)` · `icon="home"` in XML ([docs/profiles.md](profiles.md#navigation)) |
| The platform's own motion: a duration and a Bezier or spring curve per role, from each guide's tokens; its page and dialog transitions; the system's "reduce motion" | `[motion]` and `page` in a profile · `Motion::duration` / `Motion::curve` · `Animatable::addStep(…, MotionCurve)` · `AURORE_REDUCE_MOTION` ([docs/profiles.md](profiles.md)) |
| The platform's own feedback: vibrations, the blink of the edit caret, the mouse pointer's shape, the system's sounds when the user asks | `caret`, `pointer`, `haptics` in a profile · `Application::playHaptic`, `setSystemSounds` · `View::setPointerShape`, `pointer="hand"` (XML) · `on_haptic` ([docs/profiles.md](profiles.md#feedback-behavior)) |
| Letters typed on a keyboard go to the line of a list that starts with them, as each platform does it | `type-ahead`, `type-ahead-dropdown` in a profile · `RecyclerDataSource::textForRow` ([docs/profiles.md](profiles.md#typing-in-a-list)) |
| The platform's own scrolling: fling, elastic, stretched or lit edges, wheel step with the system's lines, scroll bar | `[scroll]` in a profile ([docs/profiles.md](profiles.md#scrolling-scroll)) |
| The system's own material behind the window: Mica or acrylic on Windows 11, KWin's blur on KDE Plasma, the content as a translucent layer over it | `window` in a profile · `Application::getWindowMaterial` · `AURORE_WINDOW_MATERIAL` ([docs/profiles.md](profiles.md#window-material-window)) |
| Menus, dialogs and toasts lifted as each platform does: its shadows, tones and dim, a menu that blurs what is behind it where the driver can | `[elevation]` in a profile · `View::setElevation` ([docs/profiles.md](profiles.md#elevation-elevation)) |
| Safe areas: notches, rounded corners and system bars (Android, iOS), a TV's overscan kept clear, backgrounds still edge to edge | `safeArea="…"` (XML) · `Box::setSafeArea`, `Application::getSafeArea`, `Application::setOverscan` · `AURORE_SAFE_AREA` · [docs/safe-areas.md](safe-areas.md) |
| Horizontal gradient background, gradients from code | `background="horizontal_linear"` · `View::setBackgroundLinearGradient` |
| `imageAlign` honoured for `FIT` and `FILL` | — |
| Pictures larger than 4096×4096 pixels (or 16384 on a side) refused from their header, before decoding; PNG and JPEG only | `NVG_MAX_IMAGE_PIXELS`, `nvgDecodeImage`, `nvgDecodeImageMem` |
| A text selected whole in the dialog it is typed in (Ctrl+A, Cmd+A) | `EditTextDialog::selectAll` · `Label::setSelected` |
| A spinner's own colour | `ProgressSpinner::setColor` |
| Toasts styled by the theme, with an optional icon | `aurore/notification/background`, `…/text`, `…/corner_radius`, `…/spacing`, `…/margin_top`, `…/margin_right`, `…/margin_bottom` · `Application::notify(text, leading)` |
| The footer's clock in hours and minutes | — |

## Text

| Change | API |
| --- | --- |
| A font scale for every label, a cap per label, shrink-to-fit on one line | `Label::setFontScale`, `setFontScaled`, `setFontScaleMax`, `setShrinkToFit` · `setHintsFontScaleMax` |
| A label tells when it is cut with "…" | `Label::isTruncated` |
| A wrapped line no longer starts with a space; a no-break space keeps words together | — |
| The default font looked up for each new label | — |
| Free fonts off the Switch (Inter, PromptFont's buttons at the Switch's code points); Chinese, Japanese and Korean from the system (fontconfig, CoreText…) or the app's `font/cjk` | [docs/fonts.md](fonts.md) |
| FreeType instead of stb_truetype, hinted (an option) | `-DAURORE_FREETYPE=ON`: the system's FreeType on desktop, `switch-freetype` on Switch |
| stb_truetype: a glyph read within its own data, a font's tables within the font (CVE-2026-18497); fonts still from trusted sources | — |
| Colour emoji (CBDT, sbix and COLR fonts) in any label, with FreeType | `FontLoader::USER_EMOJI_PATH`; on desktop, the system's emoji font when it is empty |
| Hebrew and Arabic in reading order, Arabic letters joined (an option) | `-DAURORE_FRIBIDI=ON` · `aurore::bidiVisual()` |

## Languages

| Change | API |
| --- | --- |
| Load another language while the app runs | `aurore::loadTranslations(locale)` |
| Lookups safe from other threads while the language changes | — |
| Lookups without exceptions (about 6× faster in English) | — |

## Focus, hints and input

| Change | API |
| --- | --- |
| A hidden box gives no focus; navigation skips hidden scrolling frames and sliders | — |
| A destroyed view is forgotten as the focus; an empty focus is checked everywhere | — |
| A lost child focus reaches the parent scrolling frames | — |
| Optional footer hints, left out when they do not all fit | `setHintsOptionalOwner(view)` |
| Hints drawn steady while a screen fades | `setHintsSteady(true)` |
| The highlight's glow held still, for stable screenshots | `setHighlightAnimationStill(true)` |
| An extra unblock no longer wraps the input's counter | — |
| A view's id and a button's state read back | `View::getId` · `Button::getState` |
| A callback when a dialog closes | `Dialog::setCloseCallback` |

## Platforms

| Change | API |
| --- | --- |
| SDL3 by default on the desktop (in place of GLFW), in a browser, on Android, iOS and tvOS; SDL2 for the consoles, GLFW and SDL2 kept as options; the face buttons read by their label, as under SDL2 | `AURORE_WINDOW`, `__SDL__` |
| SDL: the right controller closed when one is unplugged, every controller read after a reconnection | — |
| SDL in a browser (Emscripten), with an on-screen pad | `aurore_web_button()` |
| GLFW: Wayland `app_id` and X11 `WM_CLASS`, for the taskbar's icon | `Application::setAppId`, before `createWindow()` |
| deko3d: the command memory grows instead of aborting; image descriptors reused | — |
| Switch: the applet hook removed first at shutdown | — |
| `openBrowser`: http and https links only, handed to `xdg-open`/`open` as one argument (no shell), one line on the Steam Deck pipe | `Platform::isBrowserUrl`, `Platform::BROWSER_URL_SCHEMES` |
| Logger: flushed after every line | — |

## Speed

| Change | Gain |
| --- | --- |
| The same text or size set again is not laid out again | a refresh: 2.1 → 0.13 ms |
| XML attribute handlers registered the first time one is used | 200 labels built in code: 3–6 → under 1 ms |
| One table of XML attributes for the process, for every view and for `Box` and `Label` | a cell built: 249 → 105 allocations |
| A background, border or line whose colour is clear is not drawn | a screen with a menu: 3 to 16% fewer triangles |
| Cached textures freed once nothing uses them | — |
| Views queued while the deletion pool drains kept; each recycling list checks its own width | — |
| Text measures kept per text and style (`nvgTextBounds`, `nvgTextBoxBounds`) | a measure: 2.1 → 0.18 µs; 95% of the demo's answered from the cache |

Each commit says what it changes, why, and where it comes from: `git log 5f08b28..`.
