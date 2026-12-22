// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// What the views that draw a platform's controls share: shapes and tints.
// Internal: not installed, not part of the API.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <aurore/core/application.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>

namespace aurore
{

inline float markClamp(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline float markMix(float from, float to, float t) { return from + (to - from) * t; }

inline NVGcolor markColor(uint32_t rgb, float alpha = 1.0f)
{
    return nvgRGBAf(((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f, alpha);
}

inline NVGcolor markFade(NVGcolor color, float alpha)
{
    color.a *= alpha;
    return color;
}

inline NVGcolor markMixColor(NVGcolor from, NVGcolor to, float t) { return nvgLerpRGBA(from, to, markClamp(t)); }

inline uint32_t markRgb(NVGcolor color)
{
    auto byte = [](float v)
    { return (uint32_t)std::lround(markClamp(v) * 255.0f); };
    return (byte(color.r) << 16) | (byte(color.g) << 8) | byte(color.b);
}

inline float markLuminance(NVGcolor c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

inline void markFillRect(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor color)
{
    if (color.a <= 0.0f || w <= 0.0f || h <= 0.0f)
        return;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, y, w, h, std::min(r, std::min(w, h) / 2));
    nvgFillColor(vg, color);
    nvgFill(vg);
}

// An outline of `width` inside the box
inline void markStrokeRect(NVGcontext* vg, float x, float y, float w, float h, float r, float width, NVGcolor color)
{
    if (color.a <= 0.0f || width <= 0.0f)
        return;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + width / 2, y + width / 2, w - width, h - width, std::max(0.0f, std::min(r, std::min(w, h) / 2) - width / 2));
    nvgStrokeColor(vg, color);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
}

// material3-ripple's inset focus ring: a line of 2 on the edge over one of 3 further in, that
// both widen and move in from the edge as it comes
inline void markFocusRing(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor outer, NVGcolor inner, float progress)
{
    const float in = 1.0f * progress;
    markStrokeRect(vg, x + in, y + in, w - in * 2, h - in * 2, std::max(0.0f, std::min(r, std::min(w, h) / 2) - in), 3.0f * progress, inner);
    markStrokeRect(vg, x, y, w, h, r, 2.0f * progress, outer);
}

// A soft shadow under a shape that covers it
inline void markShadow(NVGcontext* vg, float x, float y, float w, float h, float r, float offset, float blur, float alpha)
{
    r              = std::min(r, std::min(w, h) / 2);
    NVGpaint paint = nvgBoxGradient(vg, x, y + offset, w, h, r, blur, nvgRGBAf(0, 0, 0, alpha), nvgRGBAf(0, 0, 0, 0));
    nvgBeginPath(vg);
    nvgRect(vg, x - blur, y - blur + std::min(0.0f, offset), w + blur * 2, h + blur * 2 + std::fabs(offset));
    nvgFillPaint(vg, paint);
    nvgFill(vg);
}

// The width of a label's text on one line, before any layout
inline float markTextWidth(Label* label)
{
    NVGcontext* vg = Application::getNVGContext();
    float bounds[4];
    nvgFontSize(vg, label->getFullFontSize());
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFontFaceId(vg, label->getFont());
    nvgTextLetterSpacing(vg, label->getLetterSpacing(label->getFullFontSize()));
    nvgTextBoxBounds(vg, 0, 0, 1e6f, label->getFullText().c_str(), nullptr, bounds);
    nvgTextLetterSpacing(vg, 0);
    return std::ceil(bounds[2] - bounds[0]);
}

// libadwaita's entry with the focus, for what is typed in a list: the text, its
// end in sight, and the caret; `icon`: GtkSearchEntry's glass before it
inline void markSearchEntry(NVGcontext* vg, float x, float y, float w, const std::string& text, bool icon, const ControlColors& c, float alpha)
{
    static constexpr float SIZE = 15, GLASS = 16, GAP = 6;
    const FieldSpec& spec = fieldSpec(ControlKit::ADWAITA);
    const float h = spec.height, middle = y + h / 2;
    markFillRect(vg, x, y, w, h, spec.radius, markFade(c.text, 0.1f * alpha));
    markStrokeRect(vg, x, y, w, h, spec.radius, spec.focusBorder, markFade(c.fill, 0.5f * alpha));

    float from = x + spec.padding;
    nvgSave(vg);
    if (icon)
    {
        nvgBeginPath(vg);
        nvgCircle(vg, from + 6.5f, middle - 1.5f, 4.5f);
        nvgMoveTo(vg, from + 9.8f, middle + 1.8f);
        nvgLineTo(vg, from + 14, middle + 6);
        nvgStrokeWidth(vg, 2);
        nvgStrokeColor(vg, markFade(c.text, 0.7f * alpha));
        nvgStroke(vg);
        from += GLASS + GAP;
    }
    const float room = x + w - spec.padding - from;
    nvgFontFaceId(vg, Application::getDefaultFont());
    nvgFontSize(vg, SIZE);
    nvgTextLetterSpacing(vg, 0);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
    const float wide = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, nullptr), shift = std::min(0.0f, room - wide - spec.caretWidth);
    nvgIntersectScissor(vg, from, y, room, h);
    nvgFillColor(vg, markFade(c.text, alpha));
    nvgText(vg, from + shift, middle, text.c_str(), nullptr);
    markFillRect(vg, std::round(from + shift + wide), middle - SIZE * 0.6f, spec.caretWidth, SIZE * 1.2f, 0, markFade(c.text, alpha));
    nvgRestore(vg);
}

struct MarkPoint
{
    float x, y;
};

// The check, drawn from its start up to `part` of its length
inline void markCheck(NVGcontext* vg, float x, float y, const MarkPoint (&p)[3], float part, float width, NVGlineCap cap, NVGcolor color)
{
    if (part <= 0.0f || color.a <= 0.0f)
        return;
    const float first  = std::hypot(p[1].x - p[0].x, p[1].y - p[0].y);
    const float second = std::hypot(p[2].x - p[1].x, p[2].y - p[1].y);
    const float length = (first + second) * markClamp(part);
    const float a = std::min(1.0f, length / first), b = std::max(0.0f, length - first) / second;
    nvgSave(vg);
    nvgLineCap(vg, cap);
    nvgLineJoin(vg, cap == NVG_ROUND ? NVG_ROUND : NVG_MITER);
    nvgBeginPath(vg);
    nvgMoveTo(vg, x + p[0].x, y + p[0].y);
    nvgLineTo(vg, x + markMix(p[0].x, p[1].x, a), y + markMix(p[0].y, p[1].y, a));
    if (b > 0.0f)
        nvgLineTo(vg, x + markMix(p[1].x, p[2].x, b), y + markMix(p[1].y, p[2].y, b));
    nvgStrokeColor(vg, color);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
    nvgRestore(vg);
}

// Black on a light page, white on a dark one: how the toolkits tint what is off
inline NVGcolor markTint(const ControlColors& c, float onLight, float onDark)
{
    return c.dark ? nvgRGBAf(1, 1, 1, onDark) : nvgRGBAf(0, 0, 0, onLight);
}

// Breeze's button, and the outline of a control on it (its frame contrast, 20 %)
inline NVGcolor breezeButton(const ControlColors& c) { return markColor(c.dark ? 0x292c30 : 0xfcfcfc); }
inline NVGcolor breezeOutline(const ControlColors& c) { return markMixColor(breezeButton(c), c.text, 0.2f); }

// The move to and from the hovered and pressed looks, which the toolkits
// write beside each control rather than in their motion tokens
inline MotionSpec markStateMotion(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return { 83, MotionCurve::fromBezier(0, 0, 0, 1) };
        case ControlKit::MATERIAL:
            return parseMotionSpec("spring(1400, 0.9)").value();
        case ControlKit::ADWAITA:
            return { 200, MotionCurve::fromBezier(0.25f, 0.46f, 0.45f, 0.94f) };
        default:
            return { 100, MotionCurve::fromBezier(0.215f, 0.61f, 0.355f, 1) };
    }
}

// An arc of a ring of radius `r`, `start` clockwise from the top
inline void markArc(NVGcontext* vg, float cx, float cy, float r, float start, float sweep, float width, NVGcolor color)
{
    if (color.a <= 0.0f || sweep <= 0.0f)
        return;
    const float from = start - NVG_PI / 2;
    nvgSave(vg);
    nvgLineCap(vg, NVG_ROUND);
    nvgBeginPath(vg);
    nvgArc(vg, cx, cy, r, from, from + sweep, NVG_CW);
    nvgStrokeColor(vg, color);
    nvgStrokeWidth(vg, width);
    nvgStroke(vg);
    nvgRestore(vg);
}

// WinUI's ControlFillColorDefault, Secondary under the pointer and Tertiary pressed,
// inside a translucent outline of 1 (ControlElevationBorder) darker (dark theme:
// lighter) along the edge the light catches, over 3 px. `lit`: that edge shows.
inline void markFluentButton(NVGcontext* vg, float x, float y, float w, float h, float r, bool dark, NVGcolor fill, float hover, float press, bool lit, float alpha)
{
    if (fill.a >= 1.0f) // a theme's own surface
        fill = markFade(fill, markMix(markMix(1.0f, 0.9f, hover), 0.8f, press));
    else
        fill = markMixColor(markMixColor(fill, dark ? nvgRGBA(255, 255, 255, 0x15) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x80), hover),
            dark ? nvgRGBA(255, 255, 255, 0x08) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x4d), press);
    markFillRect(vg, x + 1, y + 1, w - 2, h - 2, std::max(0.0f, r - 1), markFade(fill, alpha));

    const NVGcolor sides = dark ? nvgRGBA(255, 255, 255, 0x12) : nvgRGBA(0, 0, 0, 0x0f);
    const NVGcolor edge  = markMixColor(dark ? nvgRGBA(255, 255, 255, 0x18) : nvgRGBA(0, 0, 0, 0x29), sides, lit ? press : 1.0f);
    const float from = dark ? y + 1 : y + h - 1, to = dark ? y + 3 : y + h - 3;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.5f, y + 0.5f, w - 1, h - 1, std::max(0.0f, std::min(r, std::min(w, h) / 2) - 0.5f));
    nvgStrokePaint(vg, nvgLinearGradient(vg, 0, from, 0, to, markFade(edge, alpha), markFade(sides, alpha)));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);
}

// WinUI's AccentButtonStyle and its checked ToggleButton: the fill goes under a
// translucent outline, darker along the bottom
inline void markFluentAccent(NVGcontext* vg, float x, float y, float w, float h, float r, bool dark, NVGcolor fill, float hover, float press, bool enabled, float alpha)
{
    markFillRect(vg, x, y, w, h, r, markFade(fill, markMix(markMix(1.0f, 0.9f, hover), 0.8f, press) * alpha));
    const float lit      = enabled ? (1.0f - press) * alpha : 0.0f;
    const NVGcolor edge  = markFade(nvgRGBA(0, 0, 0, dark ? 0x23 : 0x66), lit);
    const NVGcolor sides = markFade(nvgRGBA(255, 255, 255, 0x14), lit);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.5f, y + 0.5f, w - 1, h - 1, std::max(0.0f, std::min(r, std::min(w, h) / 2) - 0.5f));
    nvgStrokePaint(vg, nvgLinearGradient(vg, 0, y + h - 1, 0, y + h - 3, edge, sides));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);
}

// Breeze's (breezehelper.cpp, renderButtonFrame): `fill` and `outline` at rest, the
// outline takes the accent under the pointer, the button a third of it pressed,
// without its line of shadow
inline void markBreezeButton(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor button, NVGcolor fill, NVGcolor outline, NVGcolor accent, float hover, float press, bool shadow, float alpha)
{
    if (shadow)
        markStrokeRect(vg, x, y + 1, w, h, r, 1, nvgRGBAf(0, 0, 0, 0.125f * (1.0f - press) * alpha));
    markFillRect(vg, x, y, w, h, r, markFade(markMixColor(fill, markMixColor(button, accent, 0.3f), press), alpha));
    markStrokeRect(vg, x, y, w, h, r, 1, markFade(markMixColor(outline, accent, hover), alpha));
}

} // namespace aurore
