// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <aurore/core/animation.hpp>
#include <aurore/core/application.hpp>

namespace aurore
{

Animatable::Animatable(float value)
    : currentValue(value)
{
}

void Animatable::onReset()
{
    this->startValue = this->currentValue;
    this->steps.clear();
    this->elapsed = 0;
    this->total   = 0;
}

void Animatable::reset(float initialValue)
{
    this->currentValue = initialValue;
    FiniteTicking::reset();
}

void Animatable::reset()
{
    FiniteTicking::reset();
}

void Animatable::onRewind()
{
    this->elapsed      = 0;
    this->currentValue = this->startValue;
}

void Animatable::addStep(float targetValue, int32_t duration, EasingFunction easing)
{
    this->addStep(targetValue, duration, MotionCurve(easing));
}

void Animatable::addStep(float targetValue, int32_t duration, const MotionCurve& curve)
{
    duration = std::max<int32_t>(duration, 0);
    this->steps.push_back({ targetValue, duration, curve });
    this->total += duration;
}

float Animatable::getProgress()
{
    if (this->total <= 0)
        return this->steps.empty() ? 0.0f : 1.0f;
    return std::min(1.0f, (float)this->elapsed / (float)this->total);
}

bool Animatable::onUpdate(retro_time_t delta)
{
    if (this->total <= 0 && !this->steps.empty())
    {
        // Steps without any time (reduced motion): the target at once
        this->currentValue = this->valueAt(0);
        return false;
    }
    if (this->total <= 0 || this->elapsed >= this->total)
        return false;

    this->elapsed      = std::min<int64_t>(this->total, this->elapsed + std::max<int64_t>(delta, 0));
    this->currentValue = this->valueAt(this->elapsed);
    return true;
}

float Animatable::valueAt(int64_t time) const
{
    // Each step from where the previous one ends, a step of no duration at once
    float from     = this->startValue;
    int64_t offset = 0;
    for (const Step& step : this->steps)
    {
        if (time < offset + step.duration)
        {
            return step.curve.apply((float)(time - offset) / (float)step.duration, from, step.target);
        }
        offset += step.duration;
        from = step.target;
    }
    return from;
}

float Animatable::getValue()
{
    return this->currentValue;
}

Animatable::operator float() const
{
    return this->currentValue;
}

Animatable::operator float()
{
    return this->currentValue;
}

void Animatable::operator=(const float value)
{
    // Views set the same value on every frame (an alpha, a scroll
    // indicator): resetting cleared the steps each time, an allocation per
    // frame. Nothing to reset when it holds that value with no step pending.
    if (!this->isRunning() && this->currentValue == value && this->total == 0)
        return;

    this->reset(value);
}

bool Animatable::operator==(const float value)
{
    return this->currentValue == value;
}

#define HIGHLIGHT_SPEED 125.0f

static double highlightGradientX = 0;
static double highlightGradientY = 0;
static double highlightColor     = 0;
static bool highlightStill       = false;

void setHighlightAnimationStill(bool still)
{
    highlightStill = still;
}

void updateHighlightAnimation()
{
    if (highlightStill || !Application::hasActiveEvent())
        return;

    Time currentTime = getCPUTimeUsec() / 1000;

    // Update variables
    highlightGradientX = (cos((double)currentTime / HIGHLIGHT_SPEED / 3.0) + 1.0) / 2.0;
    highlightGradientY = (sin((double)currentTime / HIGHLIGHT_SPEED / 3.0) + 1.0) / 2.0;
    highlightColor     = (sin((double)currentTime / HIGHLIGHT_SPEED * 2.0) + 1.0) / 2.0;
}

void getHighlightAnimation(float* gradientX, float* gradientY, float* color)
{
    if (gradientX)
        *gradientX = (float)highlightGradientX;

    if (gradientY)
        *gradientY = (float)highlightGradientY;

    if (color)
        *color = (float)highlightColor;
}

} // namespace aurore
