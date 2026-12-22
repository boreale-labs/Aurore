// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/label.hpp>

namespace aurore
{

// A simple header with a title, an optional subtitle, a rectangle on the left
// and a separator; or, with the profile's `list` slot, the title of a group of
// rows as the platform writes it (docs/profiles.md, "Lists")
class Header : public Box
{
  public:
    Header();

    void setTitle(std::string text);
    void setSubtitle(std::string text);

    /// Back to the first form whatever the profile says: for a kit that
    /// dresses its headers itself (Cadran)
    void setPlain();

    static View* create();

  private:
    AURORE_BIND(Label, title, "aurore/header/title");
    AURORE_BIND(Label, subtitle, "aurore/header/subtitle");
    AURORE_BIND(View, rectangle, "aurore/header/rectangle");

    bool plain = true;
};

} // namespace aurore
