// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/views/progress_spinner.hpp>
#include <aurore/views/theme_icon.hpp>

#include "control_paint.hpp"

namespace aurore
{

ProgressSpinner::ProgressSpinner(ProgressSpinnerSize size)
    : size(size)
    , kit(parseControlKit(Application::getVariant("progress")))
{
    AURORE_REGISTER_ENUM_XML_ATTRIBUTE("size", ProgressSpinnerSize, this->setSize,
        {
            { "normal", ProgressSpinnerSize::NORMAL },
            { "large", ProgressSpinnerSize::LARGE },
        });

    this->registerColorXMLAttribute("barColor", [this](NVGcolor color)
        { this->setColor(color); });
}

void ProgressSpinner::restartAnimation()
{
    Style style = Application::getStyle();

    this->animationValue.reset(0);
    this->animationValue.stop();
    this->animationValue.setEndCallback([this](bool done)
        {
        if (done)
            this->restartAnimation(); });
    if (this->kit != ControlKit::NONE) // from 0 to 1 of the platform's own loop
        this->animationValue.addStep(1.0f, (int32_t)spinnerSpec(this->kit).cycle, EasingFunction::linear);
    else
    {
        float animationLength = size == NORMAL ? 8.0f : 12.0f;
        this->animationValue.addStep(animationLength, style["aurore/spinner/animation_duration"], EasingFunction::linear);
    }
    this->animationValue.start();
}

void ProgressSpinner::animate(bool animate)
{
    if (animate)
    {
        this->animationValue.start();
    }
    else
    {
        this->animationValue.stop();
    }
}

void ProgressSpinner::setControlKit(ControlKit kit)
{
    if (kit == this->kit)
        return;
    this->kit = kit;
    if (this->animationValue.isRunning())
        this->restartAnimation();
    this->invalidate();
}

// qqc2-desktop-style's BusyIndicator: the theme's `process-working-symbolic`, a turn
// in 2 s. False without that theme (another system, a Linux without Breeze)
bool ProgressSpinner::drawIcon(NVGcontext* vg, float cx, float cy, float side, NVGcolor ink, Style style, FrameContext* ctx)
{
    if (side != this->iconSize)
    {
        this->iconSize = side;
        this->icon.reset(makeThemeIconLabel("progress", side));
    }
    if (!this->icon)
        return false;
    this->icon->setTextColor(ink);
    this->icon->setAlpha(this->getAlpha());
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgRotate(vg, 2 * NVG_PI * this->animationValue);
    this->icon->draw(vg, -side / 2, -side / 2, side, side, style, ctx);
    nvgRestore(vg);
    return true;
}

// The platform's own, at the size it is given: the stroke follows
void ProgressSpinner::drawKit(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const SpinnerSpec& spec = spinnerSpec(this->kit);
    const ControlColors c   = ControlColors::of(this->kit, ctx);
    float side              = std::min(width, height);
    if (this->kit == ControlKit::ADWAITA) // never larger than its own size
        side = std::min(side, spec.size);
    const float stroke = spec.stroke * side / spec.size, r = (side - stroke) / 2;
    const float cx = x + width / 2, cy = y + height / 2;
    const float phase = this->animationValue;

    if (spec.spokes > 0)
    {
        // The brightest is the one just lit, the others fade behind it
        NVGcolor ink   = this->customBarColor ? this->barColor : c.dark ? nvgRGB(255, 255, 255)
                                                                        : nvgRGB(0, 0, 0);
        ink.a          = 1;
        const int head = (int)(phase * spec.spokes) % spec.spokes;
        nvgSave(vg);
        nvgLineCap(vg, NVG_ROUND);
        nvgStrokeWidth(vg, stroke);
        for (int i = 0; i < spec.spokes; i++)
        {
            const int behind  = (head - i + spec.spokes) % spec.spokes;
            const float turn  = 2 * NVG_PI * i / spec.spokes;
            const float inner = side * 0.21f + stroke / 2, outer = side / 2 - stroke / 2;
            nvgBeginPath(vg);
            nvgMoveTo(vg, cx + std::sin(turn) * inner, cy - std::cos(turn) * inner);
            nvgLineTo(vg, cx + std::sin(turn) * outer, cy - std::cos(turn) * outer);
            nvgStrokeColor(vg, this->a(markFade(ink, 0.8f - 0.1f * behind)));
            nvgStroke(vg);
        }
        nvgRestore(vg);
        return;
    }

    const bool plain   = this->kit == ControlKit::ADWAITA || this->kit == ControlKit::BREEZE; // the text's colour
    const NVGcolor ink = this->customBarColor ? this->barColor : plain ? c.text
                                                                       : c.fill;
    if (this->kit == ControlKit::BREEZE && this->drawIcon(vg, cx, cy, side, ink, style, ctx))
        return;
    const SpinnerArc arc = spinnerArc(this->kit, phase);
    if (this->kit == ControlKit::ADWAITA)
        markArc(vg, cx, cy, r, 0, 2 * NVG_PI, stroke, this->a(markFade(ink, 0.15f)));
    else if (this->kit == ControlKit::MATERIAL)
    {
        // What the arc leaves of the ring, 4 px short of its round ends
        const float gap = (4 * side / spec.size + stroke) / r;
        markArc(vg, cx, cy, r, arc.start + arc.sweep + gap, 2 * NVG_PI - arc.sweep - gap * 2, stroke, this->a(c.container));
    }
    markArc(vg, cx, cy, r, arc.start, arc.sweep, stroke, this->a(ink));
}

void ProgressSpinner::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->kit != ControlKit::NONE)
    {
        this->drawKit(vg, x, y, width, height, style, ctx);
        return;
    }
    NVGcolor baseColor = this->customBarColor ? this->barColor : Application::getTheme()["aurore/spinner/bar_color"];
    NVGcolor barColor  = baseColor;

    // Each bar of the spinner
    switch (size)
    {
        case NORMAL:
            for (int i = 0 + animationValue; i < 8 + animationValue; i++)
            {
                barColor.a = fmax((i - animationValue) / 8.0f, baseColor.a) * this->getAlpha();
                nvgSave(vg);
                nvgTranslate(vg, x + width / 2, y + height / 2);
                nvgRotate(vg, nvgDegToRad(i * 45)); // Internal angle of octagon
                nvgBeginPath(vg);
                nvgMoveTo(vg, height * style["aurore/spinner/center_gap_multiplier"], 0);
                nvgLineTo(vg, height / 2 - height * style["aurore/spinner/center_gap_multiplier"], 0);
                nvgStrokeColor(vg, barColor);
                nvgStrokeWidth(vg, height * style["aurore/spinner/bar_width_multiplier"]);
                nvgLineCap(vg, NVG_SQUARE);
                nvgStroke(vg);
                nvgRestore(vg);
            }
            break;
        case LARGE:
            for (int i = 0 + animationValue; i < 12 + animationValue; i++)
            {
                barColor.a = fmax((i - animationValue) / 12.0f, baseColor.a) * this->getAlpha();
                nvgSave(vg);
                nvgTranslate(vg, x + width / 2, y + height / 2);
                nvgRotate(vg, nvgDegToRad(i * 30)); // Internal angle of octagon
                nvgBeginPath(vg);
                nvgMoveTo(vg, height * style["aurore/spinner/center_gap_multiplier_large"], 0);
                nvgLineTo(vg, height / 2 - height * style["aurore/spinner/center_gap_multiplier_large"], 0);
                nvgStrokeColor(vg, barColor);
                nvgStrokeWidth(vg, height * style["aurore/spinner/bar_width_multiplier_large"]);
                nvgLineCap(vg, NVG_SQUARE);
                nvgStroke(vg);
                nvgRestore(vg);
            }
            break;
    }
}

void ProgressSpinner::willAppear(bool resetState)
{
    this->restartAnimation();
}

void ProgressSpinner::willDisappear(bool resetState)
{
    this->animationValue.stop();
}

void ProgressSpinner::setColor(NVGcolor color)
{
    this->barColor       = color;
    this->customBarColor = true;
}

bool ProgressSpinner::getStyleProperty(const std::string& name, StyleValue* value)
{
    if (name != "barColor")
        return View::getStyleProperty(name, value);
    *value = StyleValue::of(this->customBarColor ? this->barColor : Application::getTheme()["aurore/spinner/bar_color"]);
    return true;
}

bool ProgressSpinner::setStyleProperty(const std::string& name, const StyleValue& value)
{
    if (name != "barColor")
        return View::setStyleProperty(name, value);
    if (value.type != StyleValue::Type::COLOR)
        return false;
    this->setColor(value.color);
    return true;
}

aurore::View* ProgressSpinner::create()
{
    return new ProgressSpinner();
}

} // namespace aurore
