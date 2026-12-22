// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include "aurore/views/cells/cell_selector.hpp"

#include <algorithm>
#include <ranges>

#include "aurore/views/dropdown.hpp"

namespace aurore
{

SelectorCell::SelectorCell()
{
    detail->setThemeColor("textColor", "aurore/list/listItem_value_color");

    this->registerClickAction([this](View* view)
        {
        const auto choose = [this](int selected)
        { this->setSelection(selected, false); };
        if (this->dropdown)
        {
            this->dropdown->open(this->title->getFullText(), data, selection, choose, this->dismissCb);
            return true;
        }
        Dropdown* dropdown = new Dropdown(
            this->title->getFullText(), data, choose, selection, this->dismissCb);
        Application::pushActivity(new Activity(dropdown));
        return true; });

    // Not from DetailCell's constructor: this is not a SelectorCell yet there
    this->onRowForm();
}

void SelectorCell::onRowForm()
{
    const ListSpec* row = this->getRowSpec();
    // The value goes in the control, not under the title
    const DropdownSpec* control = row ? dropdownSpec(ControlDropdown::kitOf()) : nullptr;
    this->keepDetailBeside(control && control->labelTop > 0);
    DetailCell::onRowForm();
    this->showDropdown(row ? ControlDropdown::kitOf() : ControlKit::NONE);
    if (!this->dropdown || this->dropdown->getSpec().rowHeight <= 0)
        return;
    // The title over the control, which is as wide as the row
    const DropdownSpec& spec = this->dropdown->getSpec();
    const float line         = this->getPaddingBottom();
    this->setHeight(spec.rowHeight + line);
    this->setPaddingBottom(spec.boxBottom + line);
    this->growWithText();
}

// Swaps the value for the platform's control around it, and back
void SelectorCell::showDropdown(ControlKit kit)
{
    if ((kit != ControlKit::NONE) == (this->dropdown != nullptr))
        return;
    const auto& children = this->getChildren();
    View* standing       = this->dropdown ? (View*)this->dropdown : (View*)this->detail.getView();
    const auto found     = std::ranges::find(children, standing);
    if (found == children.end()) // moved by the app
        return;
    const size_t at = found - children.begin();
    if (kit != ControlKit::NONE)
    {
        this->removeView(this->detail, false);
        this->dropdown = new ControlDropdown(kit);
        this->dropdown->setLabel(this->detail);
        this->dropdown->setOwner(this);
        this->addView(this->dropdown, at);
        if (const DropdownSpec& spec = this->dropdown->getSpec(); spec.rowHeight > 0)
        {
            this->setAxis(Axis::COLUMN);
            this->setAlignItems(AlignItems::STRETCH);
            this->setJustifyContent(JustifyContent::FLEX_END);
            if (spec.labelTop > 0)
            {
                this->removeView(this->title, false);
                this->dropdown->setTitle(this->title);
            }
            else
            {
                this->title->setGrow(0);
                this->title->setMarginBottom(spec.labelGap);
            }
            this->dropdown->setMarginLeft(spec.boxLeft);
            this->dropdown->setMarginRight(spec.boxRight);
        }
        return;
    }
    const bool inside = this->dropdown->getSpec().labelTop > 0;
    this->dropdown->releaseLabels();
    this->removeView(this->dropdown);
    this->dropdown = nullptr;
    this->setAxis(Axis::ROW);
    this->setAlignItems(AlignItems::CENTER);
    this->setJustifyContent(JustifyContent::FLEX_START);
    if (inside)
    {
        Style style = Application::getStyle();
        this->title->setMarginRight(style["aurore/listitem/descriptionIndent"]);
        this->title->setFontSize(style["aurore/sidebar/item_font_size"]);
        this->title->setSingleLine(false);
        this->title->setThemeColor("textColor", "aurore/text");
    }
    this->title->setGrow(1);
    this->title->setMarginBottom(0);
    this->detail->setMargins(0, 0, 0, 0);
    this->detail->setAlpha(1);
    this->detail->setGrow(0);
    this->detail->setShrink(0);
    this->detail->setMaxWidth(300);
    this->detail->setSingleLine(false);
    this->detail->setHorizontalAlign(HorizontalAlign::RIGHT);
    this->detail->setThemeColor("textColor", "aurore/list/listItem_value_color");
    this->addView(this->detail, at);
    if (inside)
        this->addView(this->title, at);
}

// WinUI's card, Kirigami's and Material's rows stay still: the control on them shows it all.
// libadwaita's row is the control.
RecyclerCell::RowState SelectorCell::getRowState()
{
    if (!this->dropdown)
        return RowState::SHOWN;
    if (this->dropdown->getSpec().boxHeight > 0)
        return RowState::HIDDEN;
    return this->dropdown->isOpen() ? RowState::LIT : RowState::SHOWN;
}

void SelectorCell::init(std::string title, std::vector<std::string> data, int selected, Event<int>::Callback callback, Event<int>::Callback dismissCb)
{
    this->title->setText(title);
    this->data      = data;
    this->selection = selected;
    this->dismissCb = dismissCb;
    this->event.subscribe(callback);
    updateUI();
}

void SelectorCell::setSelection(int selection, bool silent)
{
    this->selection = selection;
    if (!silent)
        this->event.fire(selection);
    updateUI();
}

void SelectorCell::updateUI()
{
    auto text = data[selection];
    this->detail->setText(text);
    this->fitDetail();
}

View* SelectorCell::create()
{
    return new SelectorCell();
}

} // namespace aurore
