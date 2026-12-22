// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/animation.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/view.hpp>

namespace aurore
{

/**
 * How far a task is, from 0 to 1, or that it goes on for a time nobody knows
 * (setIndeterminate). Drawn as the platform's own on a native profile (the
 * `progress` slot, docs/profiles.md), with the slider's colours elsewhere. It
 * takes the width it is given.
 *
 *     <aurore:ProgressBar value="0.4"/>
 *     <aurore:ProgressBar indeterminate="true"/>
 */
class ProgressBar : public View
{
  public:
    ProgressBar();

    void setValue(float value);
    float getValue() const { return this->value; }

    void setIndeterminate(bool indeterminate);
    bool isIndeterminate() const { return this->indeterminate; }

    ControlKit getKit() const { return this->kit; }

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void willAppear(bool resetState = false) override;
    void willDisappear(bool resetState = false) override;

    static View* create();

  protected:
    std::string getDefaultAccessibilityValue() override;

  private:
    ControlKit kit;
    float value        = 0;
    bool indeterminate = false;
    bool shown         = false;
    Animatable phase   = 0.0f; ///< from 0 to 1 of the loop of an unknown length

    void loop();
};

} // namespace aurore
