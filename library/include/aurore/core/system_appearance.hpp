// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/dynamic_color.hpp>
#include <aurore/core/feedback.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace aurore
{

/**
 * What the system says about its own look, when it says anything
 * (Platform::getSystemAppearance). Every field is optional: a provider that
 * cannot read one leaves it empty and the profile's fallback serves.
 */
struct SystemAppearance
{
    std::optional<bool> dark; ///< the system prefers a dark appearance
    std::optional<uint32_t> accent; ///< its accent colour, 0xRRGGBB
    /// The speed of its animations: 1 as usual, 0.5 twice as fast, 0 when it asks for none
    /// ("Show animations" off on Windows, "Reduce motion" on macOS and iOS, Android's
    /// animator duration scale, KDE's AnimationDurationFactor, the web's prefers-reduced-motion)
    std::optional<float> motionScale;
    /// The lines a notch of the mouse wheel scrolls (Windows, KDE); 0: a page a notch
    std::optional<float> wheelLines;
    std::optional<AccentShades> accentShades; ///< the shades the system gives that accent (Windows)
    std::optional<SystemCaret> caret; ///< how its edit caret blinks (Windows, macOS, GNOME, KDE)
};

/// Windows' `SPI_GETCLIENTAREAANIMATION`: animations on or off (1 or 0)
float motionScaleFromWindows(bool animationsOn);

/// macOS and iOS: the "Reduce motion" accessibility setting
float motionScaleFromReduceMotion(bool reduce);

/// Android's `Settings.Global.ANIMATOR_DURATION_SCALE` (1 by default, 0 when
/// animations are off, 0.5 and 2 ...): the duration factor itself
std::optional<float> motionScaleFromAndroid(float animatorDurationScale);

/// KDE's `AnimationDurationFactor` in the `[KDE]` group of `kdeglobals` (the
/// text of the file): the factor, 0 turning animations off. Nothing when the
/// key is absent or not a number from 0 to 10. The system's own slider goes
/// from 0 (instant) to 1 (default) and below it, "slower" settings.
std::optional<float> motionScaleFromKdeglobals(std::string_view text);

/// Windows' `SPI_GETWHEELSCROLLLINES`: the lines, `WHEEL_PAGESCROLL` (all the
/// bits) for a page a notch (0 here). 0, which turns the wheel off there,
/// says nothing: a list that cannot be scrolled is no use.
std::optional<float> wheelLinesFromWindows(uint32_t lines);

/// KDE's `WheelScrollLines` in the `[KDE]` group of `kdeglobals`, 1 to 100
std::optional<float> wheelLinesFromKdeglobals(std::string_view text);

/// The portal's `accent-color` (org.freedesktop.appearance): three doubles in
/// [0, 1]. Anything else (out of range, NaN: the portal's way to say "none")
/// gives nothing.
std::optional<uint32_t> accentFromPortal(double red, double green, double blue);

/// Windows' `HKCU\Software\Microsoft\Windows\DWM\AccentColor`: a DWORD, 0xAABBGGRR.
std::optional<uint32_t> accentFromWindows(uint32_t abgr);

/// macOS's `AppleAccentColor` (-1 graphite, 0 red, 1 orange, 2 yellow, 3 green,
/// 4 blue, 5 purple, 6 pink); nothing for another number. The tints are the
/// system's own, approached, not read from it.
std::optional<uint32_t> accentFromMacIndex(int index);

/// Android's accent: a colour as `Resources.getColor` gives it (0xAARRGGBB,
/// the dynamic `system_accent1_600`). Nothing when it is fully transparent.
std::optional<uint32_t> accentFromAndroid(uint32_t argb);

/// A CSS colour of the web page (`--aurore-accent`): `#rgb`, `#rrggbb`,
/// `rgb(r, g, b)` or `rgb(r g b)` (0 to 255), spaces and case ignored. Anything
/// else (a name, `hsl()`, a variable that is not set) gives nothing.
std::optional<uint32_t> accentFromCss(std::string_view text);

/// `accent` moved toward black or white until it reaches `minimum`:1 against
/// `background` (WCAG contrast), so the focus ring and the accent's fills
/// stay visible whatever the user's accent. Unchanged when it already does.
uint32_t accentWithContrast(uint32_t accent, uint32_t background, float minimum = 3.0f);

/// The built-in profile that looks like the desktop the app runs on, from the
/// operating system ("windows", "macos", "linux") and, on Linux,
/// `XDG_CURRENT_DESKTOP` (a colon-separated list, any case). "gnome" for GNOME
/// and the desktops built on it (Unity, Budgie, Pantheon, Cinnamon, COSMIC...
/// and any other one: libadwaita is what most Linux apps look like), empty for
/// KDE (its own profile comes later) and for an unknown system.
std::string desktopProfileFor(std::string_view os, std::string_view xdgCurrentDesktop);

/// "#rrggbb"
std::string colorText(uint32_t rgb);

/// A theme file's text (docs/themes.md) that gives the accent only, a
/// version for each variant: the derived theme a profile's `accent = system`
/// applies when no theme was chosen.
std::string accentThemeText(uint32_t lightAccent, uint32_t darkAccent);

} // namespace aurore
