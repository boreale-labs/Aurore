// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/motion.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <aurore/core/logger.hpp>

namespace aurore
{

namespace
{

    std::array<std::optional<MotionSpec>, MOTION_ROLE_COUNT> motionSpecs;
    float motionSystemScale = 1.0f;

    constexpr const char* MOTION_ROLE_NAMES[MOTION_ROLE_COUNT] = { "show", "hide", "highlight", "press", "collapse", "scroll", "toast", "dropdown",
        "page_in", "page_out", "dialog", "sheet", "dialog_out", "dialog_fade", "sheet_out", "toggle", "check", "radio", "segment" };

    struct MotionEasingName
    {
        const char* name; // lower case, without - or _
        EasingFunction easing;
    };

    constexpr MotionEasingName MOTION_EASING_NAMES[] = {
        { "linear", EasingFunction::linear },
        { "stepped", EasingFunction::stepped },
        { "quadraticin", EasingFunction::quadraticIn },
        { "quadraticout", EasingFunction::quadraticOut },
        { "quadraticinout", EasingFunction::quadraticInOut },
        { "cubicin", EasingFunction::cubicIn },
        { "cubicout", EasingFunction::cubicOut },
        { "cubicinout", EasingFunction::cubicInOut },
        { "quarticin", EasingFunction::quarticIn },
        { "quarticout", EasingFunction::quarticOut },
        { "quarticinout", EasingFunction::quarticInOut },
        { "quinticin", EasingFunction::quinticIn },
        { "quinticout", EasingFunction::quinticOut },
        { "quinticinout", EasingFunction::quinticInOut },
        { "sinusoidalin", EasingFunction::sinusoidalIn },
        { "sinusoidalout", EasingFunction::sinusoidalOut },
        { "sinusoidalinout", EasingFunction::sinusoidalInOut },
        { "exponentialin", EasingFunction::exponentialIn },
        { "exponentialout", EasingFunction::exponentialOut },
        { "exponentialinout", EasingFunction::exponentialInOut },
        { "circularin", EasingFunction::circularIn },
        { "circularout", EasingFunction::circularOut },
        { "circularinout", EasingFunction::circularInOut },
        { "bouncein", EasingFunction::bounceIn },
        { "bounceout", EasingFunction::bounceOut },
        { "bounceinout", EasingFunction::bounceInOut },
        { "elasticin", EasingFunction::elasticIn },
        { "elasticout", EasingFunction::elasticOut },
        { "elasticinout", EasingFunction::elasticInOut },
        { "backin", EasingFunction::backIn },
        { "backout", EasingFunction::backOut },
        { "backinout", EasingFunction::backInOut },
        { "emphasized", EasingFunction::emphasized },
    };

    std::string motionTrim(std::string_view s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace((unsigned char)s[a]))
            a++;
        while (b > a && std::isspace((unsigned char)s[b - 1]))
            b--;
        return std::string(s.substr(a, b - a));
    }

    // Numbers separated by commas, all of them finite
    bool parseMotionNumbers(std::string_view text, std::vector<float>& out)
    {
        size_t start = 0;
        while (start <= text.size())
        {
            size_t comma     = text.find(',', start);
            std::string item = motionTrim(text.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
            if (item.empty())
                return false;
            char* end = nullptr;
            float v   = std::strtof(item.c_str(), &end);
            if (*end != '\0' || !std::isfinite(v))
                return false;
            out.push_back(v);
            if (comma == std::string_view::npos)
                break;
            start = comma + 1;
        }
        return true;
    }

    std::string motionNumberText(float v)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof buffer, "%g", (double)v);
        return buffer;
    }

} // namespace

float MotionSpec::progress(float ms) const
{
    if (ms >= this->duration)
        return 1.0f;
    return ms <= 0.0f ? 0.0f : this->curve.at(ms / this->duration);
}

float MotionSpec::arrival() const
{
    if (this->curve.kind == MotionCurve::Kind::SPRING)
        for (float ms = 1.0f; ms < this->duration; ms += 1.0f)
            if (this->progress(ms) >= 1.0f)
                return ms;
    return this->duration;
}

const char* motionRoleName(MotionRole role)
{
    return MOTION_ROLE_NAMES[(int)role];
}

std::optional<MotionCurve> parseMotionCurve(std::string_view text)
{
    std::string s = motionTrim(text);
    std::string lower;
    for (char c : s)
        lower += (char)std::tolower((unsigned char)c);

    size_t open = lower.find('(');
    if (open != std::string::npos)
    {
        if (lower.back() != ')')
            return std::nullopt;
        std::string fn = motionTrim(std::string_view(lower).substr(0, open));
        std::vector<float> n;
        if (!parseMotionNumbers(std::string_view(lower).substr(open + 1, lower.size() - open - 2), n))
            return std::nullopt;
        if ((fn == "bezier" || fn == "cubic-bezier") && n.size() == 4)
        {
            // x is time: it must stay in [0, 1], or the curve is not a function
            if (n[0] < 0 || n[0] > 1 || n[2] < 0 || n[2] > 1)
                return std::nullopt;
            return MotionCurve::fromBezier(n[0], n[1], n[2], n[3]);
        }
        if (fn == "spring" && n.size() == 2 && n[0] > 0 && n[1] > 0)
            return MotionCurve::fromSpring(Spring::make(n[0], n[1]));
        if (fn == "spring-bounce" && n.size() == 2 && n[0] > 0)
            return MotionCurve::fromSpring(Spring::makeByDuration(n[0], n[1]));
        return std::nullopt;
    }

    std::string key;
    for (char c : lower)
        if (c != '-' && c != '_' && !std::isspace((unsigned char)c))
            key += c;
    for (const MotionEasingName& entry : MOTION_EASING_NAMES)
        if (key == entry.name)
            return MotionCurve(entry.easing);
    return std::nullopt;
}

std::optional<MotionSpec> parseMotionSpec(std::string_view text, std::string* why)
{
    auto fail = [&](const std::string& message) -> std::optional<MotionSpec>
    {
        if (why)
            *why = message;
        return std::nullopt;
    };
    std::string s = motionTrim(text);
    if (s.empty())
        return fail("empty");

    MotionSpec spec;
    bool hasDuration = false;
    if (std::isdigit((unsigned char)s[0]) || s[0] == '.')
    {
        char* end      = nullptr;
        float duration = std::strtof(s.c_str(), &end);
        if (!std::isfinite(duration) || duration < 0 || duration > 10000)
            return fail("the duration is 0 to 10000 ms");
        std::string rest = motionTrim(end);
        if (rest.rfind("ms", 0) == 0)
            rest = motionTrim(std::string_view(rest).substr(2));
        spec.duration = duration;
        hasDuration   = true;
        s             = rest;
    }
    // No curve after a duration: linear would surprise, the platform's own are never linear
    if (s.empty())
        return fail("no curve (bezier(...), spring(...) or an easing name)");
    auto curve = parseMotionCurve(s);
    if (!curve)
        return fail("\"" + s + "\" is no curve (bezier(x1,y1,x2,y2), spring(stiffness,ratio), spring-bounce(duration,bounce) or an easing)");
    spec.curve = *curve;
    if (!hasDuration)
    {
        if (spec.curve.kind != MotionCurve::Kind::SPRING)
            return fail("a Bezier or an easing needs a duration (\"200 bezier(...)\")");
        spec.duration = std::round(spec.curve.settleMs());
    }
    return spec;
}

std::string motionCurveText(const MotionCurve& curve)
{
    switch (curve.kind)
    {
        case MotionCurve::Kind::BEZIER:
            return "bezier(" + motionNumberText(curve.bezier.x1) + ", " + motionNumberText(curve.bezier.y1) + ", " + motionNumberText(curve.bezier.x2)
                + ", " + motionNumberText(curve.bezier.y2) + ")";
        case MotionCurve::Kind::SPRING:
            return "spring(" + motionNumberText(curve.spring.stiffness) + ", " + motionNumberText(curve.spring.ratio) + ")";
        case MotionCurve::Kind::EASING:
            for (const MotionEasingName& entry : MOTION_EASING_NAMES)
                if (entry.easing == curve.easing)
                    return entry.name;
    }
    return "linear";
}

void Motion::clear()
{
    for (auto& spec : motionSpecs)
        spec.reset();
}

void Motion::load(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings)
{
    Motion::clear();
    int count = 0;
    for (const auto& [key, text] : table)
    {
        int role = -1;
        for (int i = 0; i < MOTION_ROLE_COUNT; i++)
            if (key == MOTION_ROLE_NAMES[i])
                role = i;
        if (role < 0)
        {
            if (warnings)
                warnings->push_back("[motion] " + key + ": not a role of movement, skipped");
            continue;
        }
        std::string why;
        auto spec = parseMotionSpec(text, &why);
        if (!spec)
        {
            if (warnings)
                warnings->push_back("[motion] " + key + " = \"" + text + "\": " + why + ", skipped");
            continue;
        }
        motionSpecs[role] = *spec;
        count++;
        Logger::verbose("Motion: {} = {} ms, {}", key, spec->duration, motionCurveText(spec->curve));
    }
    Logger::debug("Motion: {} role(s) from the profile", count);
}

const MotionSpec* Motion::spec(MotionRole role)
{
    const auto& entry = motionSpecs[(int)role];
    return entry ? &*entry : nullptr;
}

void Motion::setSystemScale(float scale)
{
    if (!std::isfinite(scale) || scale < 0)
        scale = 1.0f;
    scale = std::min(scale, 10.0f);
    if (scale != motionSystemScale)
        Logger::info("Motion: the system's animation speed is {}x{}", scale, scale == 0.0f ? " (no movement)" : "");
    motionSystemScale = scale;
}

float Motion::systemScale()
{
    return motionSystemScale;
}

bool Motion::systemReduced()
{
    return motionSystemScale <= 0.0f;
}

float Motion::scaled(float duration)
{
    return motionSystemScale == 1.0f ? duration : duration * motionSystemScale;
}

float Motion::baseDuration(MotionRole role, float fallback)
{
    const MotionSpec* s = Motion::spec(role);
    return s ? s->duration : fallback;
}

float Motion::duration(MotionRole role, float fallback)
{
    return Motion::scaled(Motion::baseDuration(role, fallback));
}

MotionCurve Motion::curve(MotionRole role, const MotionCurve& fallback)
{
    const MotionSpec* s = Motion::spec(role);
    return s ? s->curve : fallback;
}

} // namespace aurore
