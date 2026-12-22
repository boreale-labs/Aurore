// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/control_field.hpp>
#include <aurore/views/recycler.hpp>

namespace aurore
{

class DetailCell : public RecyclerCell
{
  public:
    DetailCell();

    void setText(std::string title);
    void setTextColor(NVGcolor color);
    void setDetailText(std::string title);
    void setDetailTextColor(NVGcolor color);
    /// A chevron "›" at the end of the line, for a line that opens a screen of
    /// its own (or another tab): the sign that it can be pressed. XML:
    /// `opens="true"`. A detail that ends with "›" ("12 changes  ›") turns it
    /// on and is shown without it.
    void setOpens(bool opens);
    bool getOpens();

    /// The detail in a text field, on a profile whose rows show one (the
    /// `field` slot); the same as before on the others. An InputCell asks for it.
    void setFieldShown(bool shown);
    ControlField* getField() { return this->field; }

    AURORE_BIND(Label, title, "aurore/rediocell/title");
    AURORE_BIND(Label, detail, "aurore/rediocell/detail");
    AURORE_BIND(Label, chevron, "aurore/rediocell/chevron");

    static View* create();

    bool setBoundText(const std::string& text) override;

    void onLayout() override;

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::CELL; }
    // Its title.
    std::string getDefaultAccessibilityLabel() override;
    // Its detail, and any other text shown in it (a state, a note).
    std::string getDefaultAccessibilityValue() override;

    void onRowForm() override;
    void onRowPressed(float press) override;

  private:
    /// The mark at the end: the platform's icon on its own row, else the chevron
    void showOpens();

    bool opens          = false;
    Label* arrow        = nullptr; ///< that icon
    bool built          = false; // title and detail found
    ControlField* field = nullptr;
};

} // namespace aurore
