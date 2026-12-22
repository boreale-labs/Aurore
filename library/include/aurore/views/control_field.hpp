// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/box.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>

namespace aurore
{

/**
 * The box of a text field, drawn as a platform's toolkit does (the `field`
 * slot of a profile, docs/profiles.md). A box around a label: an InputCell
 * shows its value in one, the dialog where a text is typed its text. It takes
 * no focus of its own.
 */
class ControlField : public Box
{
  public:
    explicit ControlField(ControlKit kit);

    /// The kit the profile names for its text fields
    static ControlKit kitOf();

    ControlKit getKit() const { return this->kit; }

    /// The text shown in it, moved there (its caret and its selection take the platform's look)
    void setLabel(Label* label);

    /// The view whose hover it shows, the cell it is in
    void setOwner(View* owner);

    /// Whether the text is being edited: the accent's line, outline or ring
    void setEdited(bool edited);

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  private:
    ControlKit kit;
    Label* label = nullptr;
    View* owner  = nullptr;
    bool edited  = false;
    ControlTransition hover;
};

} // namespace aurore
