// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/control_mark.hpp>

#include <algorithm>
#include <cmath>
#include <optional>

#include <aurore/core/application.hpp>
#include <aurore/core/dynamic_color.hpp>

namespace aurore
{

namespace
{
    float markClamp(float v) { return std::clamp(v, 0.0f, 1.0f); }
    float markMix(float from, float to, float t) { return from + (to - from) * t; }

    NVGcolor markColor(uint32_t rgb, float alpha = 1.0f)
    {
        return nvgRGBAf(((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f, (rgb & 0xff) / 255.0f, alpha);
    }

    NVGcolor markFade(NVGcolor color, float alpha)
    {
        color.a *= alpha;
        return color;
    }

    NVGcolor markMixColor(NVGcolor from, NVGcolor to, float t) { return nvgLerpRGBA(from, to, markClamp(t)); }

    uint32_t markRgb(NVGcolor color)
    {
        auto byte = [](float v)
        { return (uint32_t)std::lround(markClamp(v) * 255.0f); };
        return (byte(color.r) << 16) | (byte(color.g) << 8) | byte(color.b);
    }

    float markLuminance(NVGcolor c) { return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b; }

    void markFillRect(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor color)
    {
        if (color.a <= 0.0f || w <= 0.0f || h <= 0.0f)
            return;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, std::min(r, std::min(w, h) / 2));
        nvgFillColor(vg, color);
        nvgFill(vg);
    }

    // An outline of `width` inside the box
    void markStrokeRect(NVGcontext* vg, float x, float y, float w, float h, float r, float width, NVGcolor color)
    {
        if (color.a <= 0.0f || width <= 0.0f)
            return;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x + width / 2, y + width / 2, w - width, h - width, std::max(0.0f, std::min(r, std::min(w, h) / 2) - width / 2));
        nvgStrokeColor(vg, color);
        nvgStrokeWidth(vg, width);
        nvgStroke(vg);
    }

    // A soft shadow under a shape that covers it
    void markShadow(NVGcontext* vg, float x, float y, float w, float h, float r, float offset, float blur, float alpha)
    {
        r              = std::min(r, std::min(w, h) / 2);
        NVGpaint paint = nvgBoxGradient(vg, x, y + offset, w, h, r, blur, nvgRGBAf(0, 0, 0, alpha), nvgRGBAf(0, 0, 0, 0));
        nvgBeginPath(vg);
        nvgRect(vg, x - blur, y - blur + std::min(0.0f, offset), w + blur * 2, h + blur * 2 + std::fabs(offset));
        nvgFillPaint(vg, paint);
        nvgFill(vg);
    }

    struct MarkPoint
    {
        float x, y;
    };

    // The check, drawn from its start up to `part` of its length
    void markCheck(NVGcontext* vg, float x, float y, const MarkPoint (&p)[3], float part, float width, NVGlineCap cap, NVGcolor color)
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
    NVGcolor markTint(const ControlColors& c, float onLight, float onDark)
    {
        return c.dark ? nvgRGBAf(1, 1, 1, onDark) : nvgRGBAf(0, 0, 0, onLight);
    }

    // Breeze's button, and the outline of a control on it (its frame contrast, 20 %)
    NVGcolor breezeButton(const ControlColors& c) { return markColor(c.dark ? 0x292c30 : 0xfcfcfc); }
    NVGcolor breezeOutline(const ControlColors& c) { return markMixColor(breezeButton(c), c.text, 0.2f); }

    // The move to and from the hovered and pressed looks, which the toolkits
    // write beside each control rather than in their motion tokens
    MotionSpec markStateMotion(ControlKit kit)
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

    // Material's roles that no theme key holds, from the accent. Kept: the
    // tones take a search each, and the accent rarely changes.
    struct MaterialInks
    {
        uint32_t seed = 0;
        bool dark     = false;
        bool made     = false;
        uint32_t onFill, outline, mutedInk, container, onContainer, highest, surface, secondary;
    };

    const MaterialInks& materialInks(uint32_t seed, bool dark)
    {
        static MaterialInks kept[2];
        MaterialInks& inks = kept[dark];
        if (inks.made && inks.seed == seed)
            return inks;
        CorePalette palette(seed);
        TonalPalette secondary(palette.accent1.hue, 16);
        inks = { seed, dark, true,
            palette.accent1.tone(dark ? 20 : 100),
            palette.neutral2.tone(dark ? 60 : 50),
            palette.neutral2.tone(dark ? 80 : 30),
            secondary.tone(dark ? 30 : 90),
            secondary.tone(dark ? 90 : 30),
            palette.neutral1.tone(dark ? 22 : 90),
            palette.neutral1.tone(dark ? 12 : 94),
            secondary.tone(dark ? 80 : 40) };
        return inks;
    }
}

ControlColors ControlColors::of(ControlKit kit, FrameContext* ctx)
{
    ControlColors c;
    c.text       = ctx->theme["aurore/text"];
    c.background = ctx->theme["aurore/background"];
    c.dark       = markLuminance(c.text) > markLuminance(c.background);
    c.fill       = ctx->theme["aurore/button/primary_enabled_background"];
    c.onFill     = ctx->theme["aurore/button/primary_enabled_text"];
    c.outline = c.mutedInk = c.onContainer = c.text;
    c.container = c.highest = c.surface = c.background;
    c.secondary                         = c.text;
    if (kit == ControlKit::MATERIAL)
    {
        const MaterialInks& inks = materialInks(markRgb(c.fill), c.dark);
        c.onFill                 = markColor(inks.onFill);
        c.outline                = markColor(inks.outline);
        c.mutedInk               = markColor(inks.mutedInk);
        c.container              = markColor(inks.container);
        c.onContainer            = markColor(inks.onContainer);
        c.highest                = markColor(inks.highest);
        c.surface                = markColor(inks.surface);
        c.secondary              = markColor(inks.secondary);
    }
    else if (kit == ControlKit::APPKIT || kit == ControlKit::UIKIT || kit == ControlKit::ADWAITA)
        c.onFill = nvgRGB(255, 255, 255); // on any accent
    else if (kit == ControlKit::FLUENT)
        c.onFill = markLuminance(c.onFill) > 0.5f ? nvgRGB(255, 255, 255) : nvgRGB(0, 0, 0); // never tinted
    return c;
}

// ---------------------------------------------------------------------------

void ControlTransition::set(float target)
{
    this->target = target;
    this->value.stop();
    this->value.reset(target);
}

void ControlTransition::to(float target, float duration, const MotionCurve& curve)
{
    if (target == this->target)
        return;
    if (duration <= 0.0f || Application::getReduceMotion())
    {
        this->set(target);
        return;
    }
    this->target = target;
    this->value.stop();
    this->value.reset(this->value.getValue());
    this->value.addStep(target, (int32_t)std::lround(duration), curve);
    this->value.start();
}

// ---------------------------------------------------------------------------

ControlKit ControlMark::kitOf(Kind kind)
{
    const char* slot = kind == Kind::TOGGLE ? "switch" : kind == Kind::CHECKBOX ? "checkbox"
                                                                                : "radio";
    return parseControlKit(Application::getVariant(slot));
}

ControlMark::ControlMark(Kind kind)
    : kind(kind)
    , kit(ControlMark::kitOf(kind))
{
    this->setFocusable(false);
    this->setShrink(0);
    if (this->kit == ControlKit::NONE)
        return;
    if (kind == Kind::TOGGLE)
    {
        const SwitchSpec& spec = switchSpec(this->kit);
        this->setWidth(spec.width);
        this->setHeight(spec.height);
        return;
    }
    const MarkSpec& spec = kind == Kind::CHECKBOX ? checkBoxSpec(this->kit) : radioSpec(this->kit);
    this->setWidth(spec.size);
    this->setHeight(spec.size);
}

void ControlMark::setOwner(View* owner)
{
    this->owner = owner;
    if (owner && this->kit != ControlKit::NONE)
        owner->setTracksPointer(true);
}

void ControlMark::setOn(bool on, bool animated)
{
    this->on           = on;
    const float target = on ? 1.0f : 0.0f;
    if (!animated)
    {
        this->position.set(target);
        this->colour.set(target);
        this->invalidate();
        return;
    }
    const MotionRole role = this->kind == Kind::TOGGLE ? MotionRole::TOGGLE : this->kind == Kind::CHECKBOX ? MotionRole::CHECK
                                                                                                           : MotionRole::RADIO;
    this->position.to(target, Motion::duration(role, Application::getStyle()["aurore/animations/highlight"]),
        Motion::curve(role, EasingFunction::cubicOut));
    // Fluent fades the marks' colours as it does the switch's
    const float fade = this->kit == ControlKit::NONE ? -1
        : this->kind == Kind::TOGGLE                 ? switchSpec(this->kit).fade
        : this->kit == ControlKit::FLUENT            ? switchSpec(this->kit).fade
                                                     : -1;
    if (fade >= 0)
        this->colour.to(target, Motion::scaled(fade), EasingFunction::linear);
    this->invalidate();
}

void ControlMark::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->kit == ControlKit::NONE)
        return;
    const MotionSpec motion = markStateMotion(this->kit);
    const float ms          = Motion::scaled(motion.duration);
    this->hover.to(this->owner && this->owner->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, ms, motion.curve);
    this->press.to(this->owner && this->owner->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f, ms, motion.curve);

    const ControlColors colors = ControlColors::of(this->kit, ctx);
    switch (this->kind)
    {
        case Kind::TOGGLE:
            this->drawSwitch(vg, x, y, colors);
            break;
        case Kind::CHECKBOX:
            this->drawCheckBox(vg, x, y, colors);
            break;
        case Kind::RADIO:
            // One of several, on iOS: the same check mark as a check box's
            if (this->kit == ControlKit::UIKIT)
                this->drawCheckBox(vg, x, y, colors);
            else
                this->drawRadio(vg, x, y, colors);
            break;
    }
}

void ControlMark::drawSwitch(NVGcontext* vg, float x, float y, const ControlColors& c)
{
    const SwitchSpec& spec = switchSpec(this->kit);
    const float on = this->position.get(), hover = this->hover.get(), press = this->press.get();
    const float lit    = markClamp(spec.fade < 0 ? on : this->colour.get());
    const float trackY = y + (spec.height - spec.trackHeight) / 2;
    const float corner = spec.trackHeight / 2;

    // The knob's size: off, on, then what the mouse and the press make of it
    float knobHeight = markMix(spec.knobOff, spec.knobOn, on);
    if (spec.knobHover > 0)
        knobHeight = markMix(knobHeight, spec.knobHover, hover);
    float knobWidth = knobHeight * spec.knobAspect;
    if (spec.knobPressed > 0)
    {
        knobWidth  = markMix(knobWidth, spec.knobPressedWidth, press);
        knobHeight = markMix(knobHeight, spec.knobPressed, press);
    }
    const float centre = x + switchKnobCentre(spec, on, knobWidth);
    const float knobX = centre - knobWidth / 2, knobY = y + (spec.height - knobHeight) / 2;

    NVGcolor off, border = nvgRGBAf(0, 0, 0, 0), fill = c.fill, knob = nvgRGB(255, 255, 255);
    switch (this->kit)
    {
        case ControlKit::FLUENT:
            off    = c.dark ? markMixColor(markMixColor(nvgRGBAf(0, 0, 0, 0.098f), nvgRGBAf(1, 1, 1, 0.043f), hover), nvgRGBAf(1, 1, 1, 0.071f), press)
                            : nvgRGBAf(0, 0, 0, markMix(markMix(0.024f, 0.059f, hover), 0.094f, press));
            border = markTint(c, 0.447f, 0.545f);
            fill   = markFade(fill, markMix(markMix(1.0f, 0.9f, hover), 0.8f, press));
            knob   = markMixColor(markTint(c, 0.62f, 0.773f), c.onFill, lit);
            break;
        case ControlKit::MATERIAL:
            off    = c.highest;
            border = c.outline;
            knob   = markMixColor(c.outline, c.onFill, lit);
            break;
        case ControlKit::ADWAITA:
            off  = c.dark ? nvgRGBAf(1, 1, 1, markMix(markMix(0.15f, 0.2f, hover), 0.25f, press))
                          : nvgRGBAf(0, 0, 6 / 255.0f, 0.8f * markMix(markMix(0.15f, 0.2f, hover), 0.25f, press));
            knob = markMixColor(markColor(c.dark ? 0xd2d2d2 : 0xffffff), nvgRGB(255, 255, 255), std::max(lit, hover));
            break;
        case ControlKit::BREEZE:
            off    = markFade(c.text, 0.1f);
            border = breezeOutline(c);
            knob   = breezeButton(c);
            break;
        case ControlKit::UIKIT:
            off  = markTint(c, 0.106f, 0.08f);
            fill = nvgRGB(52, 199, 89); // the system's green, whatever the accent
            break;
        default:
            off = markTint(c, 0.13f, 0.19f);
            break;
    }

    if (this->kit == ControlKit::BREEZE)
    {
        // The groove, filled up to the far side of the knob
        markFillRect(vg, x, trackY, spec.width, spec.trackHeight, corner, this->a(off));
        markStrokeRect(vg, x, trackY, spec.width, spec.trackHeight, corner, spec.border, this->a(border));
        const float filled = knobX + knobWidth - x;
        markFillRect(vg, x, trackY, filled, spec.trackHeight, corner, this->a(markFade(fill, 0.5f * lit)));
        markStrokeRect(vg, x, trackY, filled, spec.trackHeight, corner, spec.border, this->a(markFade(fill, lit)));
        markFillRect(vg, knobX, knobY, knobWidth, knobHeight, knobHeight / 2, this->a(knob));
        markStrokeRect(vg, knobX, knobY, knobWidth, knobHeight, knobHeight / 2, 1,
            this->a(markMixColor(border, fill, std::max(lit, hover))));
        return;
    }

    // Off and on are two layers, one fading in over the other
    markFillRect(vg, x, trackY, spec.width, spec.trackHeight, corner, this->a(markFade(off, 1 - lit)));
    markStrokeRect(vg, x, trackY, spec.width, spec.trackHeight, corner, spec.border, this->a(markFade(border, 1 - lit)));
    markFillRect(vg, x, trackY, spec.width, spec.trackHeight, corner, this->a(markFade(fill, lit)));
    if (this->kit == ControlKit::ADWAITA)
        markShadow(vg, knobX, knobY, knobWidth, knobHeight, knobHeight / 2, 2, 4, 0.2f * this->a(knob).a);
    else if (this->kit == ControlKit::APPKIT)
        markShadow(vg, knobX, knobY, knobWidth, knobHeight, knobHeight / 2, 0.5f, 2, 0.2f * this->a(knob).a);
    markFillRect(vg, knobX, knobY, knobWidth, knobHeight, knobHeight / 2, this->a(knob));
}

void ControlMark::drawCheckBox(NVGcontext* vg, float x, float y, const ControlColors& c)
{
    const MarkSpec& spec = this->kind == Kind::CHECKBOX ? checkBoxSpec(this->kit) : radioSpec(this->kit);
    const float on       = markClamp(this->position.get());
    const float lit      = this->kit == ControlKit::FLUENT ? markClamp(this->colour.get()) : on;
    const float hover = this->hover.get(), press = this->press.get();
    const float left = x + spec.inset, top = y + spec.inset, side = spec.size - spec.inset * 2;

    switch (this->kit)
    {
        case ControlKit::FLUENT:
        {
            NVGcolor off    = c.dark ? markMixColor(markMixColor(nvgRGBAf(0, 0, 0, 0.098f), nvgRGBAf(1, 1, 1, 0.043f), hover), nvgRGBAf(1, 1, 1, 0.071f), press)
                                     : nvgRGBAf(0, 0, 0, markMix(markMix(0.024f, 0.059f, hover), 0.094f, press));
            NVGcolor border = markMixColor(markTint(c, 0.447f, 0.545f), markTint(c, 0.216f, 0.157f), press);
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(off, 1 - lit)));
            markStrokeRect(vg, left, top, side, side, spec.radius, spec.border, this->a(markFade(border, 1 - lit)));
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(c.fill, lit * markMix(markMix(1.0f, 0.9f, hover), 0.8f, press))));
            markCheck(vg, x, y, { { 5.3f, 10.5f }, { 8.45f, 13.7f }, { 14.65f, 7.4f } }, on, spec.stroke, NVG_ROUND, this->a(c.onFill));
            break;
        }
        case ControlKit::APPKIT:
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(markTint(c, 0.053f, 0.1f), 1 - lit)));
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(c.fill, lit)));
            markCheck(vg, x, y, { { 4.2f, 8.3f }, { 7.05f, 11.7f }, { 11.8f, 4.4f } }, 1, spec.stroke, NVG_ROUND, this->a(markFade(c.onFill, on)));
            break;
        case ControlKit::UIKIT:
            markCheck(vg, x, y, { { 4.5f, 11.8f }, { 9, 16.6f }, { 17.6f, 5.4f } }, 1, spec.stroke, NVG_ROUND, this->a(markFade(c.fill, on)));
            break;
        case ControlKit::MATERIAL:
            markStrokeRect(vg, left, top, side, side, spec.radius, spec.border, this->a(markFade(c.mutedInk, 1 - lit)));
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(c.fill, lit)));
            markCheck(vg, x, y, { { side * 0.25f, side * 0.5f }, { side * 0.4f, side * 0.65f }, { side * 0.75f, side * 0.3f } }, on, spec.stroke, NVG_SQUARE, this->a(c.onFill));
            break;
        case ControlKit::ADWAITA:
        {
            const float strength = markMix(markMix(0.15f, 0.2f, hover), 0.25f, press);
            NVGcolor border      = c.dark ? nvgRGBAf(1, 1, 1, strength) : nvgRGBAf(0, 0, 6 / 255.0f, 0.8f * strength);
            markStrokeRect(vg, left, top, side, side, spec.radius, spec.border, this->a(markFade(border, 1 - lit)));
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(c.fill, lit)));
            markCheck(vg, x, y, { { 5, 10.3f }, { 8.75f, 14.2f }, { 15.25f, 6.85f } }, 1, spec.stroke, NVG_ROUND, this->a(markFade(c.onFill, on)));
            break;
        }
        default:
            markFillRect(vg, left, top, side, side, spec.radius, this->a(breezeButton(c)));
            markFillRect(vg, left, top, side, side, spec.radius, this->a(markFade(c.fill, 0.3f * lit)));
            markStrokeRect(vg, left, top, side, side, spec.radius, spec.border, this->a(markMixColor(breezeOutline(c), c.fill, std::max(lit, hover))));
            markCheck(vg, x, y, { { 6, 10 }, { 9, 13 }, { 14.5f, 7.5f } }, on, spec.stroke, NVG_BUTT, this->a(c.text));
            break;
    }
}

void ControlMark::drawRadio(NVGcontext* vg, float x, float y, const ControlColors& c)
{
    const MarkSpec& spec = radioSpec(this->kit);
    const float on       = this->position.get();
    const float lit      = markClamp(this->kit == ControlKit::FLUENT ? this->colour.get() : on);
    const float hover = this->hover.get(), press = this->press.get();
    const float left = x + spec.inset, top = y + spec.inset, side = spec.size - spec.inset * 2, round = side / 2;
    float dot       = markMix(markMix(spec.dot, spec.dotHover, hover), spec.dotPressed, press) * std::max(0.0f, on);
    NVGcolor dotInk = c.onFill;

    switch (this->kit)
    {
        case ControlKit::FLUENT:
        {
            NVGcolor off    = c.dark ? markMixColor(markMixColor(nvgRGBAf(0, 0, 0, 0.098f), nvgRGBAf(1, 1, 1, 0.043f), hover), nvgRGBAf(1, 1, 1, 0.071f), press)
                                     : nvgRGBAf(0, 0, 0, markMix(markMix(0.024f, 0.059f, hover), 0.094f, press));
            NVGcolor border = markMixColor(markTint(c, 0.447f, 0.545f), markTint(c, 0.216f, 0.157f), press);
            markFillRect(vg, left, top, side, side, round, this->a(markFade(off, 1 - lit)));
            markStrokeRect(vg, left, top, side, side, round, spec.border, this->a(markFade(border, 1 - lit)));
            markFillRect(vg, left, top, side, side, round, this->a(markFade(c.fill, lit * markMix(markMix(1.0f, 0.9f, hover), 0.8f, press))));
            break;
        }
        case ControlKit::APPKIT:
            markFillRect(vg, left, top, side, side, round, this->a(markFade(markTint(c, 0.053f, 0.1f), 1 - lit)));
            markFillRect(vg, left, top, side, side, round, this->a(markFade(c.fill, lit)));
            break;
        case ControlKit::MATERIAL:
            markStrokeRect(vg, left, top, side, side, round, spec.border, this->a(markMixColor(c.mutedInk, c.fill, lit)));
            dotInk = c.fill;
            break;
        case ControlKit::ADWAITA:
        {
            const float strength = markMix(markMix(0.15f, 0.2f, hover), 0.25f, press);
            NVGcolor border      = c.dark ? nvgRGBAf(1, 1, 1, strength) : nvgRGBAf(0, 0, 6 / 255.0f, 0.8f * strength);
            markStrokeRect(vg, left, top, side, side, round, spec.border, this->a(markFade(border, 1 - lit)));
            markFillRect(vg, left, top, side, side, round, this->a(markFade(c.fill, lit)));
            dot    = spec.dot; // fades, at its size
            dotInk = markFade(dotInk, lit);
            break;
        }
        default:
            markFillRect(vg, left, top, side, side, round, this->a(breezeButton(c)));
            markFillRect(vg, left, top, side, side, round, this->a(markFade(c.fill, 0.3f * lit)));
            markStrokeRect(vg, left, top, side, side, round, spec.border, this->a(markMixColor(breezeOutline(c), c.fill, std::max(lit, hover))));
            dotInk = c.text;
            break;
    }
    if (dot <= 0.0f)
        return;
    nvgBeginPath(vg);
    nvgCircle(vg, x + spec.size / 2, y + spec.size / 2, dot / 2);
    nvgFillColor(vg, this->a(dotInk));
    nvgFill(vg);
}

// ---------------------------------------------------------------------------

void drawSliderTrack(NVGcontext* vg, ControlKit kit, const ControlColors& c, float x, float y, float width, float centre, float alpha)
{
    const SliderSpec& spec = sliderSpec(kit);
    const float top        = y + (spec.height - spec.track) / 2;

    if (spec.gap > 0)
    {
        // Two pieces that stop short of the thumb, square on its side
        const float half = spec.thumbWidth / 2 + spec.gap;
        auto piece       = [&](float from, float to, bool first, NVGcolor color)
        {
            if (to - from < 1.0f)
                return;
            const float outer = std::min(spec.trackRadius, (to - from) / 2), inner = std::min(spec.innerCorner, (to - from) / 2);
            nvgBeginPath(vg);
            if (first)
                nvgRoundedRectVarying(vg, from, top, to - from, spec.track, outer, inner, inner, outer);
            else
                nvgRoundedRectVarying(vg, from, top, to - from, spec.track, inner, outer, outer, inner);
            nvgFillColor(vg, markFade(color, alpha));
            nvgFill(vg);
        };
        piece(x, centre - half, true, c.fill);
        piece(centre + half, x + width, false, c.container);
        const float stop = x + width - spec.trackRadius;
        if (spec.stop > 0 && centre + half < stop - spec.stop / 2)
        {
            nvgBeginPath(vg);
            nvgCircle(vg, stop, y + spec.height / 2, spec.stop / 2);
            nvgFillColor(vg, markFade(c.onContainer, alpha));
            nvgFill(vg);
        }
        return;
    }

    NVGcolor rest = markTint(c, 0.447f, 0.545f), fill = c.fill; // Fluent's
    if (kit == ControlKit::APPKIT)
        rest = markTint(c, 0.06f, 0.19f);
    else if (kit == ControlKit::UIKIT)
        rest = markTint(c, 0.106f, 0.19f);
    else if (kit == ControlKit::ADWAITA)
        rest = c.dark ? nvgRGBAf(1, 1, 1, 0.15f) : nvgRGBAf(0, 0, 6 / 255.0f, 0.12f);
    else if (kit == ControlKit::BREEZE)
    {
        rest = markFade(c.text, 0.2f);
        fill = markMixColor(c.background, fill, 0.7f);
    }

    // Each side clipped at the thumb's centre, under it: the ends stay round
    const float cut = std::clamp(centre, x, x + width);
    nvgSave(vg);
    nvgIntersectScissor(vg, cut, top - 1, x + width - cut + 1, spec.track + 2);
    markFillRect(vg, x, top, width, spec.track, spec.trackRadius, markFade(rest, alpha));
    nvgRestore(vg);
    nvgSave(vg);
    nvgIntersectScissor(vg, x - 1, top - 1, cut - x + 1, spec.track + 2);
    markFillRect(vg, x, top, width, spec.track, spec.trackRadius, markFade(fill, alpha));
    nvgRestore(vg);
}

void drawSliderThumb(NVGcontext* vg, ControlKit kit, const ControlColors& c, float cx, float cy, float hover, float press, float alpha)
{
    const SliderSpec& spec = sliderSpec(kit);
    const float w = markMix(spec.thumbWidth, spec.thumbPressedWidth, press), h = spec.thumbHeight;
    const float x = cx - w / 2, y = cy - h / 2, r = std::min(w, h) / 2;
    NVGcolor fill = nvgRGB(255, 255, 255), border = nvgRGBAf(0, 0, 0, 0);
    switch (kit)
    {
        case ControlKit::FLUENT:
            fill   = markColor(c.dark ? 0x454545 : 0xffffff);
            border = markTint(c, 0.086f, 0.07f);
            break;
        case ControlKit::MATERIAL:
            fill = c.fill;
            break;
        case ControlKit::ADWAITA:
            fill   = markMixColor(markColor(c.dark ? 0xd2d2d2 : 0xffffff), fill, std::max(hover, press));
            border = nvgRGBAf(0, 0, 6 / 255.0f, 0.1f);
            markShadow(vg, x, y, w, h, r, 2, 4, 0.2f * alpha);
            break;
        case ControlKit::BREEZE:
            fill   = breezeButton(c);
            border = markMixColor(breezeOutline(c), c.fill, std::max(hover, press));
            break;
        default:
            markShadow(vg, x, y, w, h, r, 1, 6, 0.16f * alpha);
            break;
    }
    markFillRect(vg, x, y, w, h, r, markFade(fill, alpha));
    markStrokeRect(vg, x, y, w, h, r, 1, markFade(border, alpha));
    if (spec.dot <= 0)
        return;
    nvgBeginPath(vg);
    nvgCircle(vg, cx, cy, markMix(markMix(spec.dot, spec.dotHover, hover), spec.dotPressed, press) / 2);
    nvgFillColor(vg, markFade(c.fill, alpha));
    nvgFill(vg);
}

} // namespace aurore
