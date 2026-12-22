// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <nanovg.h>
#include <array>
#include <aurore/core/elevation.hpp>
#include <aurore/core/geometry.hpp>

namespace aurore
{

/// The shape of a lifted surface: its box and its corners (top left, top
/// right, bottom right, bottom left)
struct SurfaceShape
{
    Rect box;
    std::array<float, 4> radii;
};

/// Its shadows, around it and never under it. `color` is the theme's, `alpha` the view's.
void drawElevationShadows(NVGcontext* vg, const ElevationSpec& spec, bool dark, const SurfaceShape& shape, NVGcolor color, float alpha);

/// Its background: `color` with the role's tone, over the blurred screen when
/// the role has a material, `blur` allows it and the driver can. Opaque otherwise.
void drawElevatedBackground(NVGcontext* vg, const ElevationSpec& spec, bool dark, const SurfaceShape& shape, NVGcolor color, float alpha, bool blur);

/// `color` with the role's tone: what is drawn against such a background
NVGcolor elevatedColor(const ElevationSpec& spec, bool dark, NVGcolor color);

/// `backdrop` (what dims the screen) as the role asks for it, unchanged without a `_scrim`
NVGcolor elevationScrim(ElevationRole role, NVGcolor backdrop);

} // namespace aurore
