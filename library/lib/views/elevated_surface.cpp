// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <aurore/core/application.hpp>
#include <aurore/views/elevated_surface.hpp>

namespace aurore
{

namespace
{
    void surfacePath(NVGcontext* vg, const SurfaceShape& shape, float grow, float dx = 0.0f, float dy = 0.0f)
    {
        std::array<float, 4> r = shape.radii;
        for (float& radius : r)
            radius = radius > 0.0f ? std::max(radius + grow, 0.0f) : 0.0f;
        nvgRoundedRectVarying(vg, shape.box.getMinX() - grow + dx, shape.box.getMinY() - grow + dy, shape.box.getWidth() + 2 * grow,
            shape.box.getHeight() + 2 * grow, r[0], r[1], r[2], r[3]);
    }

    NVGcolor withOpacity(NVGcolor color, float opacity)
    {
        color.a *= opacity;
        return color;
    }

    NVGcolor shifted(NVGcolor color, float delta)
    {
        if (delta == 0.0f)
            return color;
        const auto channel = [](float v)
        { return (uint32_t)std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f); };
        const uint32_t rgb = channel(color.r) << 16 | channel(color.g) << 8 | channel(color.b);

        // Asked at every frame for the same few colours
        struct Known
        {
            uint32_t rgb = 0, out = 0;
            float delta = 0.0f;
        };
        static std::array<Known, 8> known;
        static size_t next = 0;
        const auto it      = std::find_if(known.begin(), known.end(), [&](const Known& k)
                 { return k.rgb == rgb && k.delta == delta; });
        uint32_t out       = 0;
        if (it != known.end())
            out = it->out;
        else
        {
            out         = shiftTone(rgb, delta);
            known[next] = { rgb, out, delta };
            next        = (next + 1) % known.size();
        }
        NVGcolor result = nvgRGB((out >> 16) & 0xFF, (out >> 8) & 0xFF, out & 0xFF);
        result.a        = color.a;
        return result;
    }
} // namespace

void drawElevationShadows(NVGcontext* vg, const ElevationSpec& spec, bool dark, const SurfaceShape& shape, NVGcolor color, float alpha)
{
    const Rect& box    = shape.box;
    const float corner = *std::max_element(shape.radii.begin(), shape.radii.end());
    for (const ShadowLayer& layer : spec.shadows)
    {
        const float opacity = layer.opacity[dark] * alpha;
        if (opacity <= 0.0f)
            continue;

        if (layer.blur <= 0.0f)
        {
            nvgBeginPath(vg);
            surfacePath(vg, shape, layer.spread, layer.x, layer.y);
            surfacePath(vg, shape, 0.0f);
            nvgPathWinding(vg, NVG_HOLE);
            nvgFillColor(vg, withOpacity(color, opacity));
            nvgFill(vg);
            continue;
        }

        const float sigma                    = layer.blur / 2.0f;
        const float grow                     = layer.spread - shadowInset(opacity, sigma);
        const float x                        = box.getMinX() - grow + layer.x;
        const float y                        = box.getMinY() - grow + layer.y;
        const float width                    = box.getWidth() + 2 * grow;
        const float height                   = box.getHeight() + 2 * grow;
        const float radius                   = std::min(shadowCornerRadius(std::max(corner + layer.spread, 0.0f), sigma), std::min(width, height) / 2.0f);
        const std::array<float, 3> opacities = shadowRampOpacities(opacity);
        for (size_t i = 0; i < SHADOW_RAMPS.size(); i++)
        {
            const float feather = SHADOW_RAMPS[i].width * sigma;
            const float reach   = feather / 2.0f + 1.0f;
            // The shadow's box and the surface's: the hole must stay inside the path
            const float left   = std::min(x - reach, box.getMinX() - 1.0f);
            const float top    = std::min(y - reach, box.getMinY() - 1.0f);
            const float right  = std::max(x + width + reach, box.getMaxX() + 1.0f);
            const float bottom = std::max(y + height + reach, box.getMaxY() + 1.0f);
            nvgBeginPath(vg);
            nvgRect(vg, left, top, right - left, bottom - top);
            surfacePath(vg, shape, 0.0f);
            nvgPathWinding(vg, NVG_HOLE);
            nvgFillPaint(vg, nvgBoxGradient(vg, x, y, width, height, radius, feather, withOpacity(color, opacities[i]), withOpacity(color, 0.0f)));
            nvgFill(vg);
        }
    }
}

void drawElevatedBackground(NVGcontext* vg, const ElevationSpec& spec, bool dark, const SurfaceShape& shape, NVGcolor color, float alpha, bool blur)
{
    const NVGcolor surface = shifted(color, spec.tone[dark]);
    float opacity          = alpha;
    if (blur && spec.material && color.a >= 1.0f && alpha > 0.0f)
    {
        const SurfaceMaterial& material = *spec.material;
        NVGbackdropFilter filter;
        filter.saturation   = material.saturation;
        filter.luminosity   = surface;
        filter.luminosity.a = material.luminosity[dark];
        NVGpaint paint;
        if (nvgBackdropBlur(vg, shape.box.getMinX(), shape.box.getMinY(), shape.box.getWidth(), shape.box.getHeight(), material.blur, &filter, &paint))
        {
            paint.innerColor.a *= alpha;
            paint.outerColor.a *= alpha;
            nvgBeginPath(vg);
            surfacePath(vg, shape, 0.0f);
            nvgFillPaint(vg, paint);
            nvgFill(vg);
            opacity *= material.tint[dark];
        }
    }
    if (opacity <= 0.0f)
        return;
    nvgBeginPath(vg);
    surfacePath(vg, shape, 0.0f);
    nvgFillColor(vg, withOpacity(surface, opacity));
    nvgFill(vg);
}

NVGcolor elevatedColor(const ElevationSpec& spec, bool dark, NVGcolor color)
{
    return shifted(color, spec.tone[dark]);
}

NVGcolor elevationScrim(ElevationRole role, NVGcolor backdrop)
{
    const ElevationSpec* spec = Elevation::spec(role);
    if (spec && spec->scrim)
        backdrop.a = (*spec->scrim)[Application::getThemeVariant() == ThemeVariant::DARK];
    return backdrop;
}

} // namespace aurore
