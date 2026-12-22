// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/**
 * What the system draws behind a window that leaves its background empty
 * (docs/profiles.md, "Window material"). The system's compositor makes it, from
 * the desktop's picture or from what is behind; the core only asks for it.
 */
enum class WindowMaterial
{
    NONE, ///< the theme's own background, opaque
    MICA, ///< Windows 11: the wallpaper, blurred and tinted (long-lived windows)
    MICA_ALT, ///< the same with a stronger tint (windows with tabs in the title bar)
    ACRYLIC, ///< what is behind the window, blurred (short-lived windows)
};

/// "none", "mica", "mica-alt", "acrylic"
std::string_view toString(WindowMaterial material);
std::optional<WindowMaterial> windowMaterialFromName(std::string_view name);

/// A profile's `[providers] window` list, up to and without `none`: what to try, in
/// order. The names nobody knows go to `unknown`.
std::vector<WindowMaterial> windowMaterialChoices(std::span<const std::string> names, std::vector<std::string>* unknown = nullptr);

/// The value of DWM_SYSTEMBACKDROP_TYPE (dwmapi.h, Windows 11 build 22621 and later)
int dwmBackdropType(WindowMaterial material);

} // namespace aurore
