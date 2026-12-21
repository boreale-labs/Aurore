// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/core/osk_model.hpp>
#include <aurore/views/label.hpp>

#include <functional>
#include <string>

namespace aurore
{

/**
 * Aurore's own keyboard, drawn by the app: for a platform whose system
 * keyboard a title cannot call (the PS5). The D-pad moves between keys, A types
 * the key, X takes a character out, Y types a space, LB is shift, RB the symbols,
 * Options submits and B cancels. A touch on a key types it.
 *
 * Opened by open(), which pushes it as an activity; `onSubmit` gets the text
 * once the keyboard is gone, `onCancel` when it is dismissed. The logic is
 * OskModel's.
 */
class OnScreenKeyboard : public Box
{
  public:
    OnScreenKeyboard(OskModel model, std::string header, std::string subText);
    ~OnScreenKeyboard() override;

    void open();
    bool isTranslucent() override { return true; }

    OskModel& getModel() { return this->model; }
    /// What a key does (also what a tap or A on it calls)
    void press(const OskKey& key);

    std::function<void(const std::string&)> onSubmit;
    std::function<void()> onCancel;

  private:
    void rebuild();
    void updateText();
    void close(bool submit);

    OskModel model;
    bool closing = false;

    AURORE_BIND(Label, header, "aurore/osk/header");
    AURORE_BIND(Label, sub, "aurore/osk/sub");
    AURORE_BIND(Label, label, "aurore/osk/text");
    AURORE_BIND(Label, count, "aurore/osk/count");
    AURORE_BIND(Box, keys, "aurore/osk/keys");
};

} // namespace aurore
