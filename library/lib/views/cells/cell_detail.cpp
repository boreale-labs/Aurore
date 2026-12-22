// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include "aurore/views/cells/cell_detail.hpp"

#include <algorithm>
#include <aurore/core/icon_provider.hpp>
#include <aurore/views/theme_icon.hpp>

#include "../control_paint.hpp"

namespace aurore
{

namespace
{
    const std::string CHEVRON = "\u203a";

    // A field's in a row: the value of a setting, a few words
    constexpr float FIELD_WIDTH = 200;
}

constexpr std::string_view detailCellXML = R"xml(
    <aurore:Box
        width="auto"
        height="@style/aurore/sidebar/item_height"
        focusable="true"
        paddingTop="12.5"
        paddingBottom="12.5"
        paddingLeft="@style/aurore/listitem/descriptionIndent"
        paddingRight="@style/aurore/listitem/descriptionIndent"
        alignItems="center">

        <aurore:Label
            id="aurore/rediocell/title"
            width="auto"
            height="auto"
            grow="1"
            fontSize="@style/aurore/sidebar/item_font_size"
            marginRight="@style/aurore/listitem/descriptionIndent" />

        <aurore:Label
            id="aurore/rediocell/detail"
            horizontalAlign="right"
            maxWidth="300"
            height="auto"
            shrink="0"
            fontSize="@style/aurore/sidebar/item_font_size"
            textColor="@theme/aurore/list/listItem_value_color"/>

        <aurore:Label
            id="aurore/rediocell/chevron"
            visibility="gone"
            width="auto"
            height="auto"
            shrink="0"
            marginLeft="10"
            fontSize="@style/aurore/sidebar/item_font_size"
            textColor="@theme/aurore/list/listItem_value_color" />

    </aurore:Box>
)xml";

DetailCell::DetailCell()
{
    this->inflateFromXMLString(detailCellXML);
    // Found now: onLayout() compares them with the children it has then
    this->built = this->title.getView() && this->detail.getView();
    this->growWithText();

    this->chevron->setText(CHEVRON);

    this->registerStringXMLAttribute("title", [this](std::string value)
        { this->title->setText(value); });
    this->registerBoolXMLAttribute("opens", [this](bool value)
        { this->setOpens(value); });

    this->dressAsRow();
}

void DetailCell::onRowForm()
{
    this->showOpens();
    this->placeDetail();
    if (!this->getRowSpec())
        this->title->setAlpha(1.0f);
}

void DetailCell::onRowPressed(float press)
{
    // WinUI's TextFillColorSecondary
    const bool dark = Application::getThemeVariant() == ThemeVariant::DARK;
    this->title->setAlpha(markMix(1.0f, dark ? 0.773f : 0.693f, press));
}

void DetailCell::keepDetailBeside(bool beside)
{
    this->beside = beside;
    this->placeDetail();
}

void DetailCell::placeDetail()
{
    const ListSpec* spec = this->getRowSpec();
    const bool under     = spec && spec->valueHeight > 0.0f && !this->beside && !this->field;
    this->lineCount      = 0;
    if (under == (this->lines != nullptr))
    {
        this->fitDetail();
        return;
    }
    const auto& children = this->getChildren();
    Style style          = Application::getStyle();
    const float indent   = style["aurore/listitem/descriptionIndent"];
    if (under)
    {
        const auto first = std::find(children.begin(), children.end(), this->title.getView());
        if (first == children.end() || std::find(children.begin(), children.end(), this->detail.getView()) == children.end())
            return; // moved by the app
        const size_t at = first - children.begin();
        this->removeView(this->title, false);
        this->removeView(this->detail, false);
        this->lines = new Box(Axis::COLUMN);
        this->lines->setWidth(0);
        this->lines->setGrow(1);
        this->lines->setMarginRight(spec->arrowGap);
        this->lines->setAlignItems(AlignItems::STRETCH);
        this->title->setGrow(0);
        this->title->setMarginRight(0);
        this->detail->setMaxWidth(View::AUTO);
        this->detail->setHorizontalAlign(HorizontalAlign::LEFT);
        this->detail->setFontSize(spec->value.size);
        this->detail->setRoomOnTheLeft(0);
        this->lines->addView(this->title);
        this->lines->addView(this->detail);
        this->addView(this->lines, at);
        this->fitDetail();
        return;
    }
    const size_t at = std::find(children.begin(), children.end(), this->lines) - children.begin();
    this->lines->removeView(this->title, false);
    this->lines->removeView(this->detail, false);
    this->removeView(this->lines);
    this->lines = nullptr;
    this->title->setGrow(1);
    this->title->setMarginRight(indent);
    this->detail->setMaxWidth(300);
    this->detail->setHorizontalAlign(HorizontalAlign::RIGHT);
    this->detail->setFontSize(style["aurore/sidebar/item_font_size"]);
    this->detail->setHeight(View::AUTO);
    this->detail->setMarginTop(0);
    this->addView(this->title, at);
    this->addView(this->detail, at + 1);
    if (spec)
        this->setRowHeight(spec->rowHeight);
}

void DetailCell::fitDetail()
{
    const ListSpec* spec = this->getRowSpec();
    if (!this->lines || !spec)
        return;
    // A label is as high as its size: what is left of its line goes around it
    const bool two = this->detail->getVisibility() != Visibility::GONE && !this->detail->getFullText().empty();
    // Asked at each layout, which a change starts again
    if (this->lineCount == (two ? 2 : 1))
        return;
    this->lineCount   = two ? 2 : 1;
    const float above = (spec->title.line - spec->title.size) / 2, under = (spec->value.line - spec->value.size) / 2;
    this->lines->setPadding(two ? above : 0.0f, 0, two ? under : 0.0f, 0);
    this->detail->setMarginTop(two ? above + under : 0.0f);
    this->detail->setHeight(two ? View::AUTO : 0.0f);
    this->setRowHeight(two ? spec->valueHeight : spec->rowHeight);
}

void DetailCell::showOpens()
{
    const ListSpec* spec = this->getRowSpec();
    if (this->arrow && !spec)
    {
        this->removeView(this->arrow);
        this->arrow = nullptr;
    }
    if (spec && this->opens && !this->arrow)
    {
        // GNOME's rows have go-next, a chevron in its icons only
        const bool next = icon_provider::active() == "adwaita";
        this->arrow     = makeIconLabel(next ? "arrow_forward" : "chevron_right", spec->arrow);
        this->arrow->setDimensions(spec->arrow, spec->arrow);
        this->arrow->setShrink(0);
        if (spec->quietArrow)
            this->arrow->setThemeColor("textColor", "aurore/text_secondary");
        this->arrow->setMarginLeft(spec->arrowGap);
        this->addView(this->arrow);
    }
    if (this->arrow)
        this->arrow->setVisibility(this->opens ? Visibility::VISIBLE : Visibility::GONE);
    this->chevron->setVisibility(this->opens && !this->arrow ? Visibility::VISIBLE : Visibility::GONE);
}

void DetailCell::setOpens(bool opens)
{
    this->opens = opens;
    this->showOpens();
}

void DetailCell::setFieldShown(bool shown)
{
    const ControlKit kit = shown ? ControlField::kitOf() : ControlKit::NONE;
    const bool wanted    = kit != ControlKit::NONE && fieldSpec(kit).inRow;
    if (wanted == (this->field != nullptr))
        return;
    size_t at      = 0;
    View* standing = this->field ? (View*)this->field : (View*)this->detail.getView();
    while (at < this->getChildren().size() && this->getChildren()[at] != standing)
        at++;
    if (at == this->getChildren().size()) // moved by the app
        return;
    if (wanted)
    {
        this->removeView(this->detail, false);
        this->field = new ControlField(kit);
        this->field->setWidth(FIELD_WIDTH);
        this->field->setShrink(0);
        this->field->setLabel(this->detail);
        this->field->setOwner(this);
        this->addView(this->field, at);
        return;
    }
    this->field->removeView(this->detail, false);
    this->removeView(this->field);
    this->field = nullptr;
    this->detail->setWidth(View::AUTO);
    this->detail->setShrink(0);
    this->detail->setGrow(0);
    this->detail->setHorizontalAlign(HorizontalAlign::RIGHT);
    this->addView(this->detail, at);
}

bool DetailCell::getOpens()
{
    return this->opens;
}

void DetailCell::setText(std::string title)
{
    this->title->setText(title);
}

void DetailCell::setTextColor(NVGcolor color)
{
    this->title->setTextColor(color);
}

void DetailCell::setDetailText(std::string title)
{
    // The older way to say that a line opens something, "12 changes  ›" or
    // "›" alone: kept working, drawn as the chevron.
    if (title.size() >= CHEVRON.size() && title.compare(title.size() - CHEVRON.size(), CHEVRON.size(), CHEVRON) == 0)
    {
        title.resize(title.size() - CHEVRON.size());
        while (!title.empty() && title.back() == ' ')
            title.pop_back();
        this->setOpens(true);
    }
    bool changed = this->detail->getFullText() != title;
    this->detail->setText(title);
    this->fitDetail();
    if (changed)
        this->announceAccessibilityValue();
}

void DetailCell::setDetailTextColor(NVGcolor color)
{
    this->detail->setTextColor(color);
}

// A detail longer than its box takes the line's free room, up to the title (or
// what stands between them) before being cut.
void DetailCell::onLayout()
{
    RecyclerCell::onLayout();

    // Not built yet (the layouts made while its XML is read)
    if (!this->built)
        return;

    if (this->lines)
    {
        this->fitDetail(); // its text may have been set on the label itself
        return;
    }

    // Where what stands before the detail ends. The detail found among the
    // children: an app may have moved it in a box of its own.
    float end = -1;
    for (View* child : this->getChildren())
    {
        if (child == this->detail.getView())
        {
            this->detail->setRoomOnTheLeft(end < 0 ? 0.0f : std::max(0.0f, child->getLocalX() - end));
            return;
        }
        if (child->getVisibility() == Visibility::GONE)
            continue;
        if (child == this->title.getView())
            end = child->getLocalX() + this->title->getDrawnWidth() + this->title->getMarginRight();
        else
            end = child->getLocalX() + child->getWidth();
    }
}

View* DetailCell::create()
{
    return new DetailCell();
}

bool DetailCell::setBoundText(const std::string& text)
{
    this->setText(text);
    return true;
}

std::string DetailCell::getDefaultAccessibilityLabel()
{
    return this->title->getFullText();
}

std::string DetailCell::getDefaultAccessibilityValue()
{
    std::string value;
    for (View* child : this->getChildren())
    {
        // The chevron of a line that opens something is not read out.
        if (child == this->title || child == this->chevron || child == this->arrow || child->isFocusable())
            continue;
        if (child == this->lines)
        {
            child = this->detail;
            if (child->getVisibility() != Visibility::VISIBLE)
                continue;
        }
        std::string text = child->getAccessibilityText();
        size_t chevron;
        while ((chevron = text.find(CHEVRON)) != std::string::npos)
            text.erase(chevron, CHEVRON.size());
        while (!text.empty() && text.back() == ' ')
            text.pop_back();
        if (!text.empty())
            value += (value.empty() ? "" : ", ") + text;
    }
    return value;
}

} // namespace aurore
