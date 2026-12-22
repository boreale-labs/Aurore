// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// How each platform lifts a surface over the others: what a profile's
// `[elevation]` asks for (docs/profiles.md, "Elevation"), and the arithmetic of
// its shadows. No window needed: views/elevated_surface.hpp draws them.

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/// What is lifted. A view says so with View::setElevation().
enum class ElevationRole
{
    NONE,
    MENU, ///< `menu`: what drops from a button or an item (ContextMenu)
    DIALOG, ///< `dialog`: a card in the middle (Dialog)
    SHEET, ///< `sheet`: a panel on an edge (Dialog's sheets, Dropdown)
    TOAST, ///< `toast`: Application::notify()
    CARD, ///< `card`: a card on the page (Cadran's)
};
inline constexpr int ELEVATION_ROLE_COUNT = 6;

/// The role's name in `[elevation]`
const char* elevationRoleName(ElevationRole role);

/// One shadow, as CSS writes it: `x y blur spread`, then its opacity in the
/// light and the dark variant. Its colour is the theme's `aurore/shadow`.
struct ShadowLayer
{
    float x = 0, y = 0;
    float blur   = 0; ///< twice the Gaussian's standard deviation, as in CSS; 0: a sharp edge
    float spread = 0;
    std::array<float, 2> opacity {}; ///< light, dark
};

/// A translucent surface: what is behind it, blurred, then its own colour over it
struct SurfaceMaterial
{
    float blur       = 0; ///< the Gaussian's standard deviation, in logical pixels
    float saturation = 1;
    std::array<float, 2> luminosity {}; ///< how much of the surface's lightness the backdrop takes: light, dark
    std::array<float, 2> tint {}; ///< the opacity of the surface's colour over it: light, dark
};

struct ElevationSpec
{
    std::vector<ShadowLayer> shadows;
    std::array<float, 2> tone {}; ///< what is added to the background's L* (0 to 100): light, dark
    std::optional<SurfaceMaterial> material;
    std::optional<std::array<float, 2>> scrim; ///< the opacity of what dims the screen behind it: light, dark
    bool border = true; ///< the core's own outline is kept
};

using ElevationTable = std::map<ElevationRole, ElevationSpec>;

/// Reads `[elevation]`. An entry that is not understood is skipped, with a warning.
ElevationTable parseElevation(const std::map<std::string, std::string>& section, std::vector<std::string>* warnings = nullptr);

/// The profile in use's.
class Elevation
{
  public:
    static void load(const std::map<std::string, std::string>& section, std::vector<std::string>* warnings = nullptr);
    /// nullptr when the profile says nothing of this role: the core's own look
    static const ElevationSpec* spec(ElevationRole role);
};

/// `rgb` (0xRRGGBB) with `delta` added to its L*, its hue and chroma kept
uint32_t shiftTone(uint32_t rgb, float delta);

/// A blurred edge is drawn as three linear ramps centred on it, each `width`
/// standard deviations wide.
struct ShadowRamp
{
    float weight, width;
};
inline constexpr std::array<ShadowRamp, 3> SHADOW_RAMPS { { { 0.279f, 1.634f }, { 0.445f, 3.126f }, { 0.276f, 4.958f } } };

/// The opacity each ramp is drawn with, one over the other, for a layer whose
/// full opacity is `opacity`: together they give exactly that.
std::array<float, 3> shadowRampOpacities(float opacity);

/// How far the ramps' box is drawn inside the shadow's: one over the other they
/// darken a little more than their sum, and this makes up for it. A side is then
/// at most 2 % of the opacity away from the Gaussian's, for the light shadows of a profile.
float shadowInset(float opacity, float sigma);

/// The corner radius a blurred rounded box is drawn with: the blur rounds it further
float shadowCornerRadius(float radius, float sigma);

} // namespace aurore
