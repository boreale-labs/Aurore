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
    BLUR, ///< Linux: what is behind the window, blurred by KWin; the core draws the tint
};

/// "none", "mica", "mica-alt", "acrylic", "blur"
std::string_view toString(WindowMaterial material);
std::optional<WindowMaterial> windowMaterialFromName(std::string_view name);

/// A profile's `[providers] window` list, up to and without `none`: what to try, in
/// order. The names nobody knows go to `unknown`.
std::vector<WindowMaterial> windowMaterialChoices(std::span<const std::string> names, std::vector<std::string>* unknown = nullptr);

/// How opaque the window's own background stays over the material: 0 for the
/// ones the system tints itself, `tintOpacity` (kept in [0, 1]) for a bare blur.
float windowMaterialTint(WindowMaterial material, float tintOpacity);

/// The value of DWM_SYSTEMBACKDROP_TYPE (dwmapi.h, Windows 11 build 22621 and later)
int dwmBackdropType(WindowMaterial material);

} // namespace aurore
