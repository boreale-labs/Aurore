// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/cells/cell_detail.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/recycler.hpp>

namespace aurore
{

/// What a BooleanCell is drawn with, on a profile that has the control
enum class BooleanControl
{
    TOGGLE, ///< the profile's switch, at the end of the line (`SWITCH` is a macro of the console build)
    CHECKBOX, ///< the profile's check box, before the title
    TEXT, ///< the words "On" and "Off", as without a profile's control
};

/**
 * A line that is on or off. It says so in words, or with the platform's own
 * switch or check box when the profile names one (the `switch` and `checkbox`
 * slots, docs/profiles.md).
 */
class BooleanCell : public DetailCell
{
  public:
    BooleanCell();

    /// The control it is drawn with, a switch by default. XML: control="switch|checkbox|text".
    void setControl(BooleanControl control);
    /// The mark drawn in place of the words, null when there is none.
    ControlMark* getMark() { return this->mark; }

    void init(std::string title, bool isOn, std::function<void(bool)> callback);

    void setOn(bool on, bool animated = true);
    bool isOn()
    {
        return state;
    }

    Event<bool>* getEvent()
    {
        return &event;
    }

    static View* create();

  private:
    bool state        = false;
    ControlMark* mark = nullptr;
    float baseDetailTextSize;

    Animatable scale = 1;
    Event<bool> event;

    void updateUI();
    void scaleTick();

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::TOGGLE; }
    // "on" or "off", whether its detail is shown or not.
    std::string getDefaultAccessibilityValue() override;
};

} // namespace aurore
