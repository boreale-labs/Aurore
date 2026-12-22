// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/control_field.hpp>

#include <algorithm>

#include <aurore/core/application.hpp>
#include <aurore/core/dynamic_color.hpp>

#include "control_paint.hpp"

namespace aurore
{

ControlKit ControlField::kitOf()
{
    return parseControlKit(Application::getVariant("field"));
}

ControlField::ControlField(ControlKit kit)
    : Box(Axis::ROW)
    , kit(kit)
{
    this->setFocusable(false);
    this->setAlignItems(AlignItems::CENTER);
    if (kit == ControlKit::NONE)
        return;
    const FieldSpec& spec = fieldSpec(kit);
    this->setMinHeight(spec.height);
    this->setPaddingLeft(spec.padding);
    this->setPaddingRight(spec.padding);
}

void ControlField::setLabel(Label* label)
{
    this->label = label;
    label->setMargins(0, 0, 0, 0);
    label->setMinHeight(0);
    label->setHorizontalAlign(HorizontalAlign::LEFT);
    // The width of the box, not its text's
    label->setWidth(0);
    label->setGrow(1);
    this->addView(label);
}

void ControlField::setOwner(View* owner)
{
    this->owner = owner;
    if (owner)
        owner->setTracksPointer(true);
}

void ControlField::setEdited(bool edited)
{
    this->edited = edited;
    this->invalidate();
}

void ControlField::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->kit == ControlKit::NONE)
    {
        Box::draw(vg, x, y, width, height, style, ctx);
        return;
    }

    const FieldSpec& spec   = fieldSpec(this->kit);
    const ControlColors c   = ControlColors::of(this->kit, ctx);
    const MotionSpec motion = markStateMotion(this->kit);
    this->hover.to(this->owner && this->owner->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, Motion::scaled(motion.duration), motion.curve);
    const float hover = this->hover.get();

    // The line under the field, that follows its corners
    auto underline = [&](float thick, NVGcolor color)
    {
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y + height - thick, width, thick);
        markFillRect(vg, x, y, width, height, spec.radius, this->a(color));
        nvgRestore(vg);
    };

    switch (this->kit)
    {
        case ControlKit::FLUENT:
        {
            NVGcolor fill = markMixColor(c.dark ? nvgRGBAf(1, 1, 1, 0.059f) : nvgRGBAf(1, 1, 1, 0.7f),
                c.dark ? nvgRGBAf(1, 1, 1, 0.082f) : nvgRGBAf(0.976f, 0.976f, 0.976f, 0.5f), hover);
            if (this->edited)
                fill = c.dark ? markColor(0x1e1e1e, 0.7f) : nvgRGB(255, 255, 255);
            markFillRect(vg, x, y, width, height, spec.radius, this->a(fill));
            markStrokeRect(vg, x, y, width, height, spec.radius, spec.border, this->a(markTint(c, 0.059f, 0.071f)));
            if (this->edited)
                underline(spec.focusBorder, c.fill);
            else
                underline(spec.border, markTint(c, 0.447f, 0.545f));
            break;
        }
        case ControlKit::APPKIT:
            if (this->edited)
                markStrokeRect(vg, x - spec.focusBorder, y - spec.focusBorder, width + spec.focusBorder * 2, height + spec.focusBorder * 2,
                    spec.focusBorder, spec.focusBorder, this->a(markFade(c.fill, 0.5f)));
            markFillRect(vg, x, y, width, height, spec.radius, this->a(c.dark ? nvgRGBAf(1, 1, 1, 0.05f) : nvgRGB(255, 255, 255)));
            markStrokeRect(vg, x, y, width, height, spec.radius, spec.border, this->a(markTint(c, 0.3f, 0.14f)));
            break;
        case ControlKit::UIKIT:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(c.dark ? nvgRGBAf(0, 0, 0, 1) : nvgRGB(255, 255, 255)));
            markStrokeRect(vg, x, y, width, height, spec.radius, spec.border, this->a(markTint(c, 0.2f, 0.25f)));
            break;
        case ControlKit::MATERIAL:
        {
            const float line = this->edited ? spec.focusBorder : spec.border;
            nvgBeginPath(vg);
            nvgRoundedRectVarying(vg, x, y, width, height, spec.radius, spec.radius, spec.radiusBottom, spec.radiusBottom);
            nvgFillColor(vg, this->a(c.highest));
            nvgFill(vg);
            markFillRect(vg, x, y + height - line, width, line, 0, this->a(this->edited ? c.fill : markMixColor(c.mutedInk, c.text, hover)));
            break;
        }
        case ControlKit::ADWAITA:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(markFade(c.text, 0.1f)));
            if (this->edited)
                markStrokeRect(vg, x, y, width, height, spec.radius, spec.focusBorder, this->a(markColor(standaloneAccent(markRgb(c.fill), c.dark), 0.5f)));
            break;
        default:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(markColor(c.dark ? 0x141618 : 0xffffff)));
            markStrokeRect(vg, x, y, width, height, spec.radius, this->edited ? spec.focusBorder : spec.border,
                this->a(markMixColor(breezeOutline(c), c.fill, this->edited ? 1.0f : hover)));
            break;
    }

    if (this->label)
    {
        const bool accent = this->kit == ControlKit::APPKIT || this->kit == ControlKit::UIKIT || this->kit == ControlKit::MATERIAL;
        this->label->setCursorLook(spec.caretWidth, accent ? c.fill : c.text);
        // A solid accent takes the ink of what is drawn on it
        this->label->setSelectionLook(markFade(c.fill, spec.selection), spec.selection >= 1 ? std::optional(c.onFill) : std::nullopt);
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

} // namespace aurore
