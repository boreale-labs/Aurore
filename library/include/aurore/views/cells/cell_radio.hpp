// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/recycler.hpp>

namespace aurore
{

/// The mark of a RadioCell: the profile's radio button (its `radio` slot), or
/// Aurore's round check mark.
class CheckBox : public ControlMark
{
  public:
    CheckBox();
    virtual void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    /// Aurore's own mark, whatever the profile
    void usePlainMark();

    static View* create();

  private:
    bool plain = false;
};

class RadioCell : public RecyclerCell
{
  public:
    RadioCell();

    /// Draws Aurore's check mark at the end of the line even on a profile that
    /// has a radio button of its own (a list one picks from, as a Dropdown's).
    void setPlainMark();

    void setSelected(bool selected);
    bool getSelected();

    AURORE_BIND(Label, title, "aurore/rediocell/title");
    AURORE_BIND(CheckBox, checkbox, "aurore/rediocell/checkbox");

    static View* create();

    bool setBoundText(const std::string& text) override
    {
        this->title->setText(text);
        return true;
    }

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::CELL; }
    std::string getDefaultAccessibilityLabel() override { return this->title->getFullText(); }
    bool getDefaultAccessibilitySelected() override { return this->selected; }

    void onRowForm() override;

  private:
    /// What is around the mark and the title, for the form of the row and of the mark
    void placeMark();

    bool selected = false;
    ControlKit kit;
};

} // namespace aurore
