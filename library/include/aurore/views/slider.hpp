// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/rectangle.hpp>

namespace aurore
{

class SliderPointer;

/**
 * A value from 0 to 1. Drawn as the platform's own slider when the profile
 * names one (the `slider` slot, docs/profiles.md).
 */
class Slider : public Box
{
  public:
    Slider();

    void onLayout() override;
    View* getDefaultFocus() override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    void setProgress(float progress);

    float getProgress();

    Event<float>* getProgressEvent();

    void setStep(float step);

    /**
     * When above 0, the D-pad moves the slider by this much a press (held,
     * it repeats), on a grid of that step, instead of gliding at `step` a
     * second. 0 by default.
     */
    void setDiscreteStep(float step);

    /**
     * Fired with the value once the user lets go (the D-pad released, the
     * finger lifted), where getProgressEvent fires at every change: to save
     * or apply a value only once it is chosen.
     */
    Event<float>* getInputProgressEvent();

    // Whether the user is moving it now (D-pad held, finger down)
    bool isProgressing();

    /// The size of the round knob; the platform's own thumb keeps its size.
    void setPointerSize(float size);

    /// Whose slider it is drawn as
    ControlKit getKit() const { return this->kit; }

    static View* create();

  protected:
    // The knob takes the focus and says these: a slider, its cell's title,
    // its value as "40%".
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::SLIDER; }
    std::string getDefaultAccessibilityLabel() override;
    std::string getDefaultAccessibilityValue() override;

  private:
    int announced = -1; // the value last said, in percent
    void announceValue();

    Rectangle* line;
    Rectangle* lineEmpty;
    SliderPointer* pointer;
    ControlKit kit;

    Event<float> progressEvent;
    Event<float> inputProgressEvent;
    float discreteStep = 0;
    bool progressing   = false;

    float progress = 1;
    float step     = 0.5f;

    void buttonsProcessing();
    void moveByStep(int direction);
    void updateUI();
};

} // namespace aurore
