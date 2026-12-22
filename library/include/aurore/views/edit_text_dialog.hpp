// SPDX-FileCopyrightText: borealis contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/control_field.hpp>
#include <aurore/views/label.hpp>

namespace aurore
{
class EditTextDialog : public Box
{
  public:
    EditTextDialog();
    ~EditTextDialog() override;
    void open();
    void setText(const std::string& value);
    void setHeaderText(const std::string& value);
    void setHintText(const std::string& value);
    void setCountText(const std::string& value);
    void setCursor(int cursor);
    bool isTranslucent() override;
    void onLayout() override;
    Event<Point>* getLayoutEvent();
    Event<>* getBackspaceEvent();
    Event<>* getCancelEvent();
    Event<>* getSubmitEvent();
    /// Y: the whole text taken out (to type another in place of the one given)
    Event<>* getClearEvent();
    Event<std::string>* getClipboardEvent();
    void updateUI();

    /// Ctrl+A (Cmd+A on Apple's systems): the whole text selected
    void selectAll();
    bool isAllSelected();
    /// Whether the text was selected, and it is not any more: what the
    /// keyboard does next replaces it (typed, pasted) or removes it.
    bool takeSelection();

    /// The text in the platform's field, on a profile that names one (its
    /// `field` slot); true by default
    void setFieldShown(bool shown);
    ControlField* getField() { return this->field; }

  private:
    std::string content;
    std::string hint;
    Event<Point> layoutEvent;
    Event<> backspaceEvent, cancelEvent, summitEvent, clearEvent;
    Event<std::string> clipboardEvent;
    bool init           = false;
    ControlField* field = nullptr;

    AURORE_BIND(aurore::Label, header, "aurore/dialog/header");
    AURORE_BIND(aurore::Label, label, "aurore/dialog/label");
    AURORE_BIND(aurore::Label, count, "aurore/dialog/count");
    AURORE_BIND(aurore::Box, container, "aurore/container");
};
}
