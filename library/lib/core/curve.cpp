// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

// The curves an Animatable moves along: Tweeny's easings, a cubic Bezier, a
// damped spring. Plain math, no window: host tests build it alone.

#include <tweeny/easing.h>
#include <algorithm>
#include <cmath>
#include <aurore/core/curve.hpp>

namespace aurore
{

// `easing` between `start` and `end` at `position` (0 to 1), Tweeny's curve
static float easeBetween(EasingFunction easing, float position, float start, float end)
{
    switch (easing)
    {
        case EasingFunction::def:
            return tweeny::easing::def(position, start, end);
        case EasingFunction::linear:
            return tweeny::easing::linear(position, start, end);
        case EasingFunction::stepped:
            return tweeny::easing::stepped(position, start, end);
        case EasingFunction::quadraticIn:
            return tweeny::easing::quadraticIn(position, start, end);
        case EasingFunction::quadraticOut:
            return tweeny::easing::quadraticOut(position, start, end);
        case EasingFunction::quadraticInOut:
            return tweeny::easing::quadraticInOut(position, start, end);
        case EasingFunction::cubicIn:
            return tweeny::easing::cubicIn(position, start, end);
        case EasingFunction::cubicOut:
            return tweeny::easing::cubicOut(position, start, end);
        case EasingFunction::cubicInOut:
            return tweeny::easing::cubicInOut(position, start, end);
        case EasingFunction::quarticIn:
            return tweeny::easing::quarticIn(position, start, end);
        case EasingFunction::quarticOut:
            return tweeny::easing::quarticOut(position, start, end);
        case EasingFunction::quarticInOut:
            return tweeny::easing::quarticInOut(position, start, end);
        case EasingFunction::quinticIn:
            return tweeny::easing::quinticIn(position, start, end);
        case EasingFunction::quinticOut:
            return tweeny::easing::quinticOut(position, start, end);
        case EasingFunction::quinticInOut:
            return tweeny::easing::quinticInOut(position, start, end);
        case EasingFunction::sinusoidalIn:
            return tweeny::easing::sinusoidalIn(position, start, end);
        case EasingFunction::sinusoidalOut:
            return tweeny::easing::sinusoidalOut(position, start, end);
        case EasingFunction::sinusoidalInOut:
            return tweeny::easing::sinusoidalInOut(position, start, end);
        case EasingFunction::exponentialIn:
            return tweeny::easing::exponentialIn(position, start, end);
        case EasingFunction::exponentialOut:
            return tweeny::easing::exponentialOut(position, start, end);
        case EasingFunction::exponentialInOut:
            return tweeny::easing::exponentialInOut(position, start, end);
        case EasingFunction::circularIn:
            return tweeny::easing::circularIn(position, start, end);
        case EasingFunction::circularOut:
            return tweeny::easing::circularOut(position, start, end);
        case EasingFunction::circularInOut:
            return tweeny::easing::circularInOut(position, start, end);
        case EasingFunction::bounceIn:
            return tweeny::easing::bounceIn(position, start, end);
        case EasingFunction::bounceOut:
            return tweeny::easing::bounceOut(position, start, end);
        case EasingFunction::bounceInOut:
            return tweeny::easing::bounceInOut(position, start, end);
        case EasingFunction::elasticIn:
            return tweeny::easing::elasticIn(position, start, end);
        case EasingFunction::elasticOut:
            return tweeny::easing::elasticOut(position, start, end);
        case EasingFunction::elasticInOut:
            return tweeny::easing::elasticInOut(position, start, end);
        case EasingFunction::backIn:
            return tweeny::easing::backIn(position, start, end);
        case EasingFunction::backOut:
            return tweeny::easing::backOut(position, start, end);
        case EasingFunction::backInOut:
            return tweeny::easing::backInOut(position, start, end);
        case EasingFunction::emphasized:
        {
            // The path of Android's fast_out_extra_slow_in, cut where its two cubics meet
            constexpr float MEET_X = 0.166666f, MEET_Y = 0.4f;
            constexpr CubicBezier START { 0.3f, 0.0f, 0.8f, 0.15f }, END { 0.05f, 0.7f, 0.1f, 1.0f };
            float y = position < MEET_X ? MEET_Y * START.at(position / MEET_X)
                                        : MEET_Y + (1.0f - MEET_Y) * END.at((position - MEET_X) / (1.0f - MEET_X));
            return start + (end - start) * y;
        }
    }
    return end;
}

float ease(EasingFunction easing, float position)
{
    return easeBetween(easing, position, 0.0f, 1.0f);
}

float CubicBezier::at(float position) const
{
    if (position <= 0.0f)
        return 0.0f;
    if (position >= 1.0f)
        return 1.0f;
    auto bx = [this](float t)
    { return 3.0f * (1 - t) * (1 - t) * t * x1 + 3.0f * (1 - t) * t * t * x2 + t * t * t; };
    auto by = [this](float t)
    { return 3.0f * (1 - t) * (1 - t) * t * y1 + 3.0f * (1 - t) * t * t * y2 + t * t * t; };
    auto dx = [this](float t)
    { return 3.0f * (1 - t) * (1 - t) * x1 + 6.0f * (1 - t) * t * (x2 - x1) + 3.0f * t * t * (1 - x2); };

    // Newton from the time itself (x is nearly linear in t), bisection when it stalls
    float t = position;
    for (int i = 0; i < 8; i++)
    {
        float err = bx(t) - position;
        if (std::fabs(err) < 1e-6f)
            return by(t);
        float slope = dx(t);
        if (std::fabs(slope) < 1e-6f)
            break;
        t -= err / slope;
    }
    float low = 0.0f, high = 1.0f;
    t = position;
    for (int i = 0; i < 40; i++)
    {
        float x = bx(t);
        if (std::fabs(x - position) < 1e-6f)
            break;
        if (x < position)
            low = t;
        else
            high = t;
        t = (low + high) / 2.0f;
    }
    return by(t);
}

Spring Spring::make(float stiffness, float ratio)
{
    Spring spring;
    spring.stiffness = std::clamp(stiffness, 1.0f, 100000.0f);
    spring.ratio     = std::clamp(ratio, 0.05f, 10.0f);

    // The last moment it is further than 0.2 % from the target, to the millisecond
    float last = 0.0f;
    for (float t = 0.0f; t < 8.0f; t += 0.001f)
        if (std::fabs(spring.at(t) - 1.0f) > 0.002f)
            last = t;
    spring.settle = last + 0.001f;
    return spring;
}

Spring Spring::makeByDuration(float durationSeconds, float bounce)
{
    float omega = 6.2831853f / std::max(durationSeconds, 0.05f);
    return make(omega * omega, 1.0f - std::clamp(bounce, -0.9f, 0.95f));
}

float Spring::at(float seconds) const
{
    if (seconds <= 0.0f)
        return 0.0f;
    const double w0 = std::sqrt((double)stiffness), z = ratio, t = seconds;
    if (z < 1.0 - 1e-6)
    {
        double wd = w0 * std::sqrt(1.0 - z * z);
        return (float)(1.0 - std::exp(-z * w0 * t) * (std::cos(wd * t) + z * w0 / wd * std::sin(wd * t)));
    }
    if (z <= 1.0 + 1e-6)
        return (float)(1.0 - (1.0 + w0 * t) * std::exp(-w0 * t));
    double s  = std::sqrt(z * z - 1.0);
    double r1 = -w0 * (z - s), r2 = -w0 * (z + s);
    double a = r2 / (r1 - r2), b = -r1 / (r1 - r2);
    return (float)(1.0 + a * std::exp(r1 * t) + b * std::exp(r2 * t));
}

MotionCurve MotionCurve::fromBezier(float x1, float y1, float x2, float y2)
{
    MotionCurve curve;
    curve.kind   = Kind::BEZIER;
    curve.bezier = { std::clamp(x1, 0.0f, 1.0f), y1, std::clamp(x2, 0.0f, 1.0f), y2 };
    return curve;
}

MotionCurve MotionCurve::fromSpring(Spring spring)
{
    MotionCurve curve;
    curve.kind   = Kind::SPRING;
    curve.spring = spring;
    return curve;
}

float MotionCurve::apply(float position, float from, float to) const
{
    if (kind == Kind::EASING)
        return easeBetween(easing, position, from, to);
    return from + (to - from) * this->at(position);
}

float MotionCurve::at(float position) const
{
    switch (kind)
    {
        case Kind::EASING:
            return ease(easing, position);
        case Kind::BEZIER:
            return bezier.at(position);
        case Kind::SPRING:
            // The end is the target, whatever the ringing left
            return position >= 1.0f ? 1.0f : spring.at(std::max(position, 0.0f) * spring.settle);
    }
    return 1.0f;
}

bool MotionCurve::operator==(const MotionCurve& other) const
{
    if (kind != other.kind)
        return false;
    switch (kind)
    {
        case Kind::EASING:
            return easing == other.easing;
        case Kind::BEZIER:
            return bezier.x1 == other.bezier.x1 && bezier.y1 == other.bezier.y1 && bezier.x2 == other.bezier.x2
                && bezier.y2 == other.bezier.y2;
        case Kind::SPRING:
            return spring.stiffness == other.spring.stiffness && spring.ratio == other.spring.ratio;
    }
    return false;
}

} // namespace aurore
