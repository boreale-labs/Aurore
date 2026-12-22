// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include "aurore/views/cells/cell_radio.hpp"

#include <cmath>

namespace aurore
{

constexpr std::string_view radioCellXML = R"xml(
    <aurore:Box
        width="auto"
        height="@style/aurore/sidebar/item_height"
        focusable="true"
        paddingTop="12.5"
        paddingBottom="12.5"
        alignItems="center">

        <aurore:Label
            id="aurore/rediocell/title"
            width="auto"
            height="auto"
            grow="1"
            fontSize="@style/aurore/sidebar/item_font_size"
            marginLeft="@style/aurore/listitem/descriptionIndent"
            marginRight="@style/aurore/listitem/descriptionIndent" />

        <aurore:CheckBox
            id="aurore/rediocell/checkbox"
            visibility="gone"
            marginRight="@style/aurore/listitem/descriptionIndent"/>

    </aurore:Box>
)xml";

CheckBox::CheckBox()
    : ControlMark(ControlMark::Kind::RADIO)
{
    this->setOn(true, false);
    if (this->getKit() == ControlKit::NONE)
        this->usePlainMark();
}

void CheckBox::usePlainMark()
{
    this->plain = true;
    float size  = Application::getStyle()["aurore/listitem/selectRadius"] * 2;
    setWidth(size);
    setHeight(size);
}

void CheckBox::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (!this->plain)
    {
        ControlMark::draw(vg, x, y, width, height, style, ctx);
        return;
    }

    float radius  = style["aurore/listitem/selectRadius"];
    float centerX = x + width / 2;
    float centerY = y + height / 2;

    int thickness = roundf(radius * 0.10f);

    // Background
    nvgFillColor(vg, a(ctx->theme["aurore/list/listItem_value_color"]));
    nvgBeginPath(vg);
    nvgCircle(vg, centerX, centerY, radius);
    nvgFill(vg);

    // Check mark
    nvgFillColor(vg, a(ctx->theme["aurore/background"]));

    // Long stroke
    nvgSave(vg);
    nvgTranslate(vg, centerX, centerY);
    nvgRotate(vg, -NVG_PI / 4.0f);

    nvgBeginPath(vg);
    nvgRect(vg, -(radius * 0.55f), 0, radius * 1.3f, thickness);
    nvgFill(vg);
    nvgRestore(vg);

    // Short stroke
    nvgSave(vg);
    nvgTranslate(vg, centerX - (radius * 0.65f), centerY);
    nvgRotate(vg, NVG_PI / 4.0f);

    nvgBeginPath(vg);
    nvgRect(vg, 0, -(thickness / 2), radius * 0.53f, thickness);
    nvgFill(vg);

    nvgRestore(vg);
}

View* CheckBox::create()
{
    return new CheckBox();
}

RadioCell::RadioCell()
{
    this->inflateFromXMLString(radioCellXML);
    this->growWithText();

    this->registerStringXMLAttribute("title", [this](std::string value)
        { this->title->setText(value); });

    // A radio button of the platform's shows both states, before its text
    this->kit = this->checkbox->getKit();
    if (this->kit == ControlKit::NONE)
    {
        this->dressAsRow(true);
        return;
    }
    this->checkbox->setOwner(this);
    this->checkbox->setOn(false, false);
    const MarkSpec& spec = radioSpec(this->kit);
    this->checkbox->setVisibility(spec.onlyWhenOn ? Visibility::INVISIBLE : Visibility::VISIBLE);
    if (spec.leading)
    {
        CheckBox* mark = this->checkbox;
        this->removeView(mark, false);
        this->addView(mark, 0);
    }
    this->placeMark();
    this->dressAsRow(true);
}

void RadioCell::onRowForm() { this->placeMark(); }

void RadioCell::placeMark()
{
    // A platform's own row has its paddings, Aurore's leaves them to what is on it
    const float indent = Application::getStyle()["aurore/listitem/descriptionIndent"], side = this->getRowSpec() ? 0.0f : indent;
    const bool leading = this->kit != ControlKit::NONE && radioSpec(this->kit).leading;
    const float inset  = this->getRowSpec() ? this->getRowSpec()->radioInset : 0.0f;
    this->checkbox->setMarginLeft(leading ? side + inset : 0);
    this->checkbox->setMarginRight(leading ? 0 : side);
    const float own = this->getRowSpec() ? this->getRowSpec()->markGap : 0.0f;
    this->title->setMarginLeft(leading ? (own > 0.0f ? own + inset : radioSpec(this->kit).gap) : side);
    this->title->setMarginRight(leading ? side : indent);
}

void RadioCell::setPlainMark()
{
    if (this->kit == ControlKit::NONE)
        return;
    this->kit      = ControlKit::NONE;
    CheckBox* mark = this->checkbox;
    this->removeView(mark, false);
    this->addView(mark);
    mark->usePlainMark();
    this->placeMark();
    this->setSelected(this->selected);
}

void RadioCell::setSelected(bool selected)
{
    bool changed   = this->selected != selected;
    this->selected = selected;
    if (changed && selected)
        this->announceAccessibilityValue();
    if (this->kit != ControlKit::NONE)
    {
        // The mark says it: the text keeps its colour
        if (radioSpec(this->kit).onlyWhenOn)
            this->checkbox->setVisibility(Visibility::VISIBLE);
        this->checkbox->setOn(selected, changed && this->hasParent()); // not a row being reused
        return;
    }
    this->checkbox->setVisibility(selected ? Visibility::VISIBLE : Visibility::GONE);
    this->title->setThemeColor("textColor", selected ? "aurore/list/listItem_value_color" : "aurore/text");
}

bool RadioCell::getSelected()
{
    return this->selected;
}

View* RadioCell::create()
{
    return new RadioCell();
}

} // namespace aurore
