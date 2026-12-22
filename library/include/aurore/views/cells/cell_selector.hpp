// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>
#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/cells/cell_detail.hpp>
#include <aurore/views/control_dropdown.hpp>
#include <aurore/views/recycler.hpp>

namespace aurore
{

class SelectorCell : public DetailCell
{
  public:
    SelectorCell();

    void init(std::string title, std::vector<std::string> data, int selected, Event<int>::Callback callback, Event<int>::Callback dismissCb = [](int) {});

    void setData(std::vector<std::string> data)
    {
        this->data = data;
    }

    void setSelection(int selection, bool silent = false);
    int getSelection()
    {
        return selection;
    }

    Event<int>* getEvent()
    {
        return &event;
    }

    /// The platform's own control, on a profile that has one (its `dropdown` and
    /// `list` slots); nullptr where the value is text and a Dropdown opens
    ControlDropdown* getDropdown() const { return this->dropdown; }

    static View* create();

  protected:
    void onRowForm() override;
    RowState getRowState() override;

    int selection;
    std::vector<std::string> data;

    Event<int> event;
    Event<int>::Callback dismissCb;
    void updateUI();

  private:
    ControlDropdown* dropdown = nullptr;
    void showDropdown(ControlKit kit);
};

} // namespace aurore
