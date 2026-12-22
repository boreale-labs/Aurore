// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <aurore/core/application.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/gesture.hpp>
#include <aurore/views/state_layer.hpp>

#include "control_paint.hpp"

namespace aurore
{

namespace
{
    // Material 3's StateTokens, and the times of its state layer (material3-ripple, Ripple.kt)
    constexpr float HOVER_OPACITY = 0.08f;
    constexpr float PRESS_OPACITY = 0.1f;
    constexpr float HOVER_MS      = 15.0f;
    constexpr size_t MOST_WAVES   = 10; // RippleDrawable.MAX_RIPPLES

    // Notes where a press starts, and leaves it to the view's own recognizers
    class TouchPoint : public GestureRecognizer
    {
      public:
        explicit TouchPoint(StateLayer* layer)
            : layer(layer)
        {
        }

        GestureState recognitionLoop(TouchState touch, MouseState mouse, View*, Sound*) override
        {
            if (touch.phase == TouchPhase::START)
                this->layer->setTouch(touch.position);
            else if (touch.phase == TouchPhase::NONE && mouse.leftButton == TouchPhase::START)
                this->layer->setTouch(mouse.position);
            return GestureState::FAILED;
        }

      private:
        StateLayer* layer;
    };
}

void StateLayer::follow(View* owner)
{
    owner->addGestureRecognizer(new TouchPoint(this));
}

void StateLayer::draw(NVGcontext* vg, View* owner, float x, float y, float width, float height, float radius, NVGcolor ink, bool enabled)
{
    this->draw(vg, owner, x, y, width, height, std::array { radius, radius, radius, radius }, ink, enabled);
}

void StateLayer::draw(NVGcontext* vg, View* owner, float x, float y, float width, float height, const std::array<float, 4>& radii, NVGcolor ink, bool enabled)
{
    const float most = std::min(width, height) / 2;
    const auto shape = [&]()
    {
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x, y, width, height, std::min(radii[0], most), std::min(radii[1], most), std::min(radii[2], most), std::min(radii[3], most));
    };
    const auto tint = [&](float opacity)
    {
        if (opacity <= 0.0f)
            return;
        shape();
        nvgFillColor(vg, markFade(ink, opacity));
        nvgFill(vg);
    };
    if (!enabled)
        this->waves.clear();
    const bool pressed = enabled && owner->hasStyleState(StyleState::PRESSED);
    const float alpha  = owner->getAlpha();
    this->hover.to(enabled && owner->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, Motion::scaled(HOVER_MS), MotionCurve(EasingFunction::linear));
    tint(HOVER_OPACITY * this->hover.get() * alpha);

    if (Application::getReduceMotion())
    {
        this->waves.clear();
        this->held = pressed;
        if (pressed)
            tint(PRESS_OPACITY * alpha);
        return;
    }

    if (pressed && !this->held && this->waves.size() < MOST_WAVES)
    {
        auto wave  = std::make_unique<Wave>();
        wave->from = this->touch;
        wave->progress.addStep(RIPPLE_HELD, (int32_t)Motion::scaled(RIPPLE_ENTER_MS), MotionCurve::fromBezier(0.4f, 0, 0.2f, 1));
        wave->progress.setEndCallback([](bool)
            { Application::requestRedraw(); }); // it may have been let go meanwhile
        wave->progress.start();
        this->waves.push_back(std::move(wave));
    }
    if (pressed != this->held)
        this->touch.reset();
    this->held = pressed;

    const Point middle(x + width / 2, y + height / 2);
    for (size_t i = 0; i < this->waves.size(); i++)
    {
        Wave& wave = *this->waves[i];
        // Let go, it first finishes to come in
        if (!wave.leaving && !wave.progress.isRunning() && !(pressed && i + 1 == this->waves.size()))
        {
            wave.leaving = true;
            wave.progress.reset(RIPPLE_HELD);
            wave.progress.addStep(1.0f, (int32_t)Motion::scaled(RIPPLE_EXIT_MS), EasingFunction::linear);
            wave.progress.start();
        }
        const Point from    = wave.from.value_or(middle);
        const RippleSpot at = rippleAt(wave.progress.getValue(), width, height);
        if (at.opacity <= 0.0f || at.outer <= 0.0f)
            continue;
        const float cx = markMix(from.x, middle.x, at.centred), cy = markMix(from.y, middle.y, at.centred);
        shape();
        const NVGcolor colour = markFade(ink, PRESS_OPACITY * at.opacity * alpha);
        nvgFillPaint(vg, nvgRadialGradient(vg, cx, cy, at.inner, at.outer, colour, markFade(colour, 0)));
        nvgFill(vg);
    }
    std::erase_if(this->waves, [](const std::unique_ptr<Wave>& wave)
        { return wave->leaving && !wave->progress.isRunning(); });
}

} // namespace aurore
