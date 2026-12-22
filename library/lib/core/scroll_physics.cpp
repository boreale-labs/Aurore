// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/scroll_physics.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include <aurore/core/logger.hpp>

namespace aurore
{

namespace
{

    std::optional<ScrollSpec> scrollSpec;
    float scrollWheelLines = 3.0f;

    // Android's OverScroller, in dp (160 a inch): its constants, and the
    // position along the fling as a table of 100 points
    const float SPLINE_RATE               = std::log(0.78f) / std::log(0.9f);
    constexpr float SPLINE_INFLEXION      = 0.35f;
    constexpr float SPLINE_PHYSICAL_COEFF = 9.80665f * 39.37f * 160.0f * 0.84f;
    constexpr float SPLINE_MAX_VELOCITY   = 8000.0f; // ViewConfiguration, dp/s
    constexpr int SPLINE_SAMPLES          = 100;

    std::array<float, SPLINE_SAMPLES + 1> makeSpline()
    {
        constexpr float P1 = 0.5f * SPLINE_INFLEXION;
        constexpr float P2 = SPLINE_INFLEXION; // 1 - END_TENSION * (1 - INFLEXION), END_TENSION 1
        std::array<float, SPLINE_SAMPLES + 1> table {};
        for (int i = 0; i < SPLINE_SAMPLES; i++)
        {
            // The cubic is given by its parameter: found by halves for each time
            const float time = (float)i / SPLINE_SAMPLES;
            float low = 0.0f, high = 1.0f, x = 0.5f, coef = 0.0f;
            for (int n = 0; n < 40; n++)
            {
                x                        = (low + high) / 2.0f;
                coef                     = 3.0f * x * (1.0f - x);
                const float tx           = coef * ((1.0f - x) * P1 + x * P2) + x * x * x;
                (tx > time ? high : low) = x;
            }
            table[i] = coef * ((1.0f - x) * 0.5f + x) + x * x * x;
        }
        table[SPLINE_SAMPLES] = 1.0f;
        return table;
    }

    const std::array<float, SPLINE_SAMPLES + 1>& spline()
    {
        static const std::array<float, SPLINE_SAMPLES + 1> table = makeSpline();
        return table;
    }

    float splineDeceleration(float friction, float velocity)
    {
        return std::log(SPLINE_INFLEXION * std::fabs(velocity) / (friction * SPLINE_PHYSICAL_COEFF));
    }

    std::string scrollTrim(std::string_view s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace((unsigned char)s[a]))
            a++;
        while (b > a && std::isspace((unsigned char)s[b - 1]))
            b--;
        return std::string(s.substr(a, b - a));
    }

    // `a, b`: numbers, all finite and from 0 up
    std::optional<std::vector<float>> scrollNumbers(std::string_view text)
    {
        std::vector<float> out;
        size_t start = 0;
        while (true)
        {
            size_t comma     = text.find(',', start);
            std::string item = scrollTrim(text.substr(start, comma == std::string_view::npos ? comma : comma - start));
            char* end        = nullptr;
            float value      = std::strtof(item.c_str(), &end);
            if (item.empty() || *end != '\0' || !std::isfinite(value) || value < 0.0f)
                return std::nullopt;
            out.push_back(value);
            if (comma == std::string_view::npos)
                return out;
            start = comma + 1;
        }
    }

    struct ScrollCall
    {
        std::string name;
        std::vector<float> args;
        float arg(size_t i, float fallback) const { return i < this->args.size() ? this->args[i] : fallback; }
    };

    // `name(a, b)` or `name`
    std::optional<ScrollCall> scrollCall(std::string_view text)
    {
        ScrollCall call;
        std::string s = scrollTrim(text);
        size_t open   = s.find('(');
        call.name     = scrollTrim(std::string_view(s).substr(0, open));
        if (open == std::string::npos)
            return call;
        if (s.back() != ')')
            return std::nullopt;
        auto args = scrollNumbers(std::string_view(s).substr(open + 1, s.size() - open - 2));
        if (!args)
            return std::nullopt;
        call.args = *args;
        return call;
    }

    bool readFling(const std::string& text, ScrollSpec& spec)
    {
        auto call = scrollCall(text);
        if (!call || call->args.empty() || call->args.size() > 2 || call->args[0] <= 0.0f)
            return false;
        if (call->name == "decay")
            spec.fling.kind = ScrollFling::Kind::DECAY;
        else if (call->name == "spline")
            spec.fling.kind = ScrollFling::Kind::SPLINE;
        else if (call->name == "deceleration")
            spec.fling.kind = ScrollFling::Kind::DECELERATION;
        else
            return false;
        spec.fling.rate   = call->args[0];
        spec.fling.factor = call->arg(1, 1.0f);
        return true;
    }

    bool readEdge(const std::string& text, ScrollSpec& spec)
    {
        auto call = scrollCall(text);
        if (!call)
            return false;
        if (call->name == "none" && call->args.empty())
            spec.edge = ScrollEdge::NONE;
        else if (call->name == "stretch" && call->args.empty())
            spec.edge = ScrollEdge::STRETCH;
        else if (call->name == "rubber" && call->args.size() == 1 && call->args[0] > 0.0f)
        {
            spec.edge   = ScrollEdge::RUBBER;
            spec.rubber = call->args[0];
        }
        else if (call->name == "glow" && !call->args.empty() && call->args.size() <= 2)
        {
            spec.edge         = ScrollEdge::GLOW;
            spec.glowMax      = call->args[0];
            spec.glowFlingMax = call->arg(1, call->args[0]);
        }
        else
            return false;
        return true;
    }

    bool readBounce(const std::string& text, ScrollSpec& spec)
    {
        auto call = scrollCall(text);
        if (!call || call->args.empty() || call->args[0] <= 0.0f)
            return false;
        if (call->name == "decay" && call->args.size() <= 2)
            spec.bounce = { ScrollBounce::Kind::DECAY, call->args[0], 1.0f, call->arg(1, 1.0f) };
        else if (call->name == "spring" && call->args.size() >= 2 && call->args.size() <= 3 && call->args[1] > 0.0f && call->args[1] <= 1.0f)
            spec.bounce = { ScrollBounce::Kind::SPRING, call->args[0], call->args[1], call->arg(2, 1.0f) };
        else
            return false;
        return true;
    }

    bool readWheel(const std::string& text, ScrollSpec& spec)
    {
        auto call = scrollCall(text);
        if (!call || call->args.size() != 1 || call->args[0] <= 0.0f)
            return false;
        if (call->name == "px")
            spec.wheel.kind = ScrollWheel::Kind::PX;
        else if (call->name == "lines")
            spec.wheel.kind = ScrollWheel::Kind::LINES;
        else if (call->name == "page")
            spec.wheel.kind = ScrollWheel::Kind::PAGE;
        else
            return false;
        spec.wheel.value = call->args[0];
        return true;
    }

    bool readMotion(const std::string& text, MotionSpec& motion)
    {
        if (scrollTrim(text) == "none")
        {
            motion = { 0.0f, EasingFunction::linear };
            return true;
        }
        auto parsed = parseMotionSpec(text);
        if (parsed)
            motion = *parsed;
        return parsed.has_value();
    }

    bool readNumber(const std::string& text, float& value)
    {
        auto numbers = scrollNumbers(text);
        if (!numbers || numbers->size() != 1)
            return false;
        value = numbers->front();
        return true;
    }

    // One opacity, or the light theme's and the dark one's
    bool readOpacity(const std::string& text, float (&value)[2])
    {
        auto numbers = scrollNumbers(text);
        if (!numbers || numbers->size() > 2 || numbers->front() > 1.0f || numbers->back() > 1.0f)
            return false;
        value[0] = numbers->front();
        value[1] = numbers->back();
        return true;
    }

    // `a | b`: whether it is b
    bool readChoice(const std::string& text, const char* no, const char* yes, bool& value)
    {
        const std::string s = scrollTrim(text);
        if (s != no && s != yes)
            return false;
        value = s == yes;
        return true;
    }

    // Whether the key is known; `ok` whether its value could be read
    bool readScrollKey(const std::string& key, const std::string& text, ScrollSpec& spec, bool& ok)
    {
        ScrollBarSpec& bar = spec.bar;
        if (key == "fling")
            ok = readFling(text, spec);
        else if (key == "overscroll")
            ok = readEdge(text, spec);
        else if (key == "bounce")
            ok = readBounce(text, spec);
        else if (key == "wheel")
            ok = readWheel(text, spec);
        else if (key == "wheel_motion")
            ok = readMotion(text, spec.wheelMotion);
        else if (key == "wheel_elastic")
            ok = readNumber(text, spec.wheelElastic);
        else if (key == "bar_width")
            ok = readNumber(text, bar.width);
        else if (key == "bar_width_hover")
            ok = readNumber(text, bar.widthHover);
        else if (key == "bar_margin")
            ok = readNumber(text, bar.margin);
        else if (key == "bar_margin_hover")
            ok = readNumber(text, bar.marginHover);
        else if (key == "bar_inset")
            ok = readNumber(text, bar.inset);
        else if (key == "bar_min_length")
            ok = readNumber(text, bar.minLength);
        else if (key == "bar_radius")
            ok = readNumber(text, bar.radius);
        else if (key == "bar_opacity")
            ok = readOpacity(text, bar.opacity);
        else if (key == "bar_opacity_hover")
            ok = readOpacity(text, bar.opacityHover);
        else if (key == "bar_track_opacity")
            ok = readNumber(text, bar.trackOpacity) && bar.trackOpacity <= 1.0f;
        else if (key == "bar_color")
            ok = readChoice(text, "text", "ink", bar.ink);
        else if (key == "bar_color_hover")
            ok = readChoice(text, "same", "accent", bar.hoverAccent);
        else if (key == "bar_show")
            ok = readChoice(text, "scroll", "pointer", bar.pointerShows);
        else if (key == "bar_hide")
            ok = readChoice(text, "never", "auto", bar.autoHide);
        else if (key == "bar_delay")
            ok = readNumber(text, bar.delay);
        else if (key == "bar_fade")
            ok = readMotion(text, bar.fade);
        else if (key == "bar_fade_in")
            ok = readMotion(text, bar.fadeIn);
        else if (key == "bar_resize")
            ok = readMotion(text, bar.resize);
        else if (key == "bar_hover_delay")
            ok = readNumber(text, bar.hoverDelay);
        else if (key == "bar_leave_delay")
            ok = readNumber(text, bar.leaveDelay);
        else
            return false;
        return true;
    }

} // namespace

float ScrollFling::release(float velocity) const
{
    const float v = velocity * this->factor;
    return this->kind == Kind::SPLINE ? std::clamp(v, -SPLINE_MAX_VELOCITY, SPLINE_MAX_VELOCITY) : v;
}

float ScrollFling::duration(float velocity) const
{
    const float v = std::fabs(this->release(velocity));
    if (v <= 0.0f)
        return 0.0f;
    switch (this->kind)
    {
        case Kind::DECAY:
            // Until it is slower than 10 px/s
            return std::max(0.0f, std::log(v / 10.0f) / this->rate);
        case Kind::SPLINE:
            return std::exp(splineDeceleration(this->rate, v) / (SPLINE_RATE - 1.0f));
        case Kind::DECELERATION:
            return v / this->rate;
    }
    return 0.0f;
}

float ScrollFling::distance(float velocity, float seconds) const
{
    const float v    = this->release(velocity);
    const float last = this->duration(velocity);
    const float t    = std::clamp(seconds, 0.0f, last);
    if (last <= 0.0f)
        return 0.0f;
    switch (this->kind)
    {
        case Kind::DECAY:
            return v / this->rate * (1.0f - std::exp(-this->rate * t));
        case Kind::SPLINE:
        {
            const float total = this->rate * SPLINE_PHYSICAL_COEFF * std::exp(SPLINE_RATE / (SPLINE_RATE - 1.0f) * splineDeceleration(this->rate, v));
            const float place = t / last * SPLINE_SAMPLES;
            const int index   = std::min((int)place, SPLINE_SAMPLES - 1);
            const float share = spline()[index] + (place - index) * (spline()[index + 1] - spline()[index]);
            return std::copysign(total * share, v);
        }
        case Kind::DECELERATION:
            return v * t - std::copysign(this->rate, v) * t * t / 2.0f;
    }
    return 0.0f;
}

float ScrollFling::speed(float velocity, float seconds) const
{
    const float v    = this->release(velocity);
    const float last = this->duration(velocity);
    if (last <= 0.0f || seconds >= last)
        return 0.0f;
    switch (this->kind)
    {
        case Kind::DECAY:
            return v * std::exp(-this->rate * seconds);
        case Kind::SPLINE:
        {
            // The slope of the table's segment, as OverScroller reads it
            const float step = last / SPLINE_SAMPLES;
            const float from = std::min(std::floor(seconds / step), (float)SPLINE_SAMPLES - 1) * step;
            return (this->distance(velocity, from + step) - this->distance(velocity, from)) / step;
        }
        case Kind::DECELERATION:
            return v - std::copysign(this->rate, v) * seconds;
    }
    return 0.0f;
}

float ScrollBounce::at(float over, float velocity, float seconds) const
{
    const float v = velocity * this->absorption;
    if (this->kind == Kind::DECAY)
        return (over + v * seconds) * std::exp(-this->stiffness * seconds);

    const float w = std::sqrt(this->stiffness);
    if (this->ratio >= 1.0f)
        return (over + (v + w * over) * seconds) * std::exp(-w * seconds);
    const float damped = w * std::sqrt(1.0f - this->ratio * this->ratio);
    const float sine   = (v + this->ratio * w * over) / damped;
    return std::exp(-this->ratio * w * seconds) * (over * std::cos(damped * seconds) + sine * std::sin(damped * seconds));
}

float ScrollWheel::step(float viewport, float lines) const
{
    switch (this->kind)
    {
        case Kind::PX:
            return this->value;
        case Kind::LINES:
            return lines > 0.0f ? this->value * lines : viewport;
        case Kind::PAGE:
            return std::pow(std::max(viewport, 1.0f), this->value);
    }
    return this->value;
}

float ScrollSpec::resist(float pull, float viewport) const
{
    if (viewport <= 0.0f)
        return 0.0f;
    const float far = std::fabs(pull);
    switch (this->edge)
    {
        case ScrollEdge::NONE:
            return 0.0f;
        case ScrollEdge::RUBBER:
            return std::copysign((1.0f - 1.0f / (far * this->rubber / viewport + 1.0f)) * viewport, pull);
        case ScrollEdge::GLOW:
            return std::copysign(std::min(far, this->glowMax), pull);
        case ScrollEdge::STRETCH:
            return std::copysign(std::min(far, viewport), pull);
    }
    return 0.0f;
}

float ScrollSpec::unresist(float over, float viewport) const
{
    if (this->edge != ScrollEdge::RUBBER || viewport <= 0.0f)
        return over;
    const float far = std::min(std::fabs(over), viewport * 0.99f);
    return std::copysign(far * viewport / (this->rubber * (viewport - far)), over);
}

float ScrollSpec::resistSlope(float pull, float viewport) const
{
    if (this->edge == ScrollEdge::GLOW)
        return 1.0f;
    if (this->edge != ScrollEdge::RUBBER || viewport <= 0.0f)
        return 0.0f; // Android gives back a pull from rest, whatever the finger's speed
    const float k = 1.0f + std::fabs(pull) * this->rubber / viewport;
    return this->rubber / (k * k);
}

std::optional<ScrollSpec> parseScrollSpec(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings)
{
    if (table.empty())
        return std::nullopt;
    ScrollSpec spec;
    for (const auto& [key, text] : table)
    {
        // Read apart: a value half read leaves nothing behind
        ScrollSpec next  = spec;
        bool ok          = false;
        const bool known = readScrollKey(key, text, next, ok);
        if (ok)
            spec = next;
        else if (warnings)
            warnings->push_back("[scroll] " + key + (known ? " = \"" + text + "\": not a value it takes, skipped" : ": not a key of scrolling, skipped"));
    }
    if (!table.contains("bar_width_hover"))
        spec.bar.widthHover = spec.bar.width;
    if (!table.contains("bar_margin_hover"))
        spec.bar.marginHover = spec.bar.margin;
    if (!table.contains("bar_opacity_hover"))
        std::copy(std::begin(spec.bar.opacity), std::end(spec.bar.opacity), std::begin(spec.bar.opacityHover));
    return spec;
}

void ScrollSettings::load(const std::map<std::string, std::string>& table, std::vector<std::string>* warnings)
{
    scrollSpec = parseScrollSpec(table, warnings);
    Logger::debug("Scroll: {}", scrollSpec ? "the profile's own movement and bars" : "the usual movement (no [scroll] in the profile)");
}

const ScrollSpec* ScrollSettings::spec()
{
    return scrollSpec ? &*scrollSpec : nullptr;
}

void ScrollSettings::setWheelLines(std::optional<float> lines)
{
    const float value = lines && std::isfinite(*lines) ? std::min(*lines, 100.0f) : 3.0f;
    if (value != scrollWheelLines)
        Logger::info("Scroll: the system's wheel scrolls {}", value > 0.0f ? std::to_string((int)value) + " line(s) a notch" : "a page a notch");
    scrollWheelLines = value;
}

float ScrollSettings::wheelLines()
{
    return scrollWheelLines;
}

ScrollGlide ScrollGlide::fling(const ScrollSpec& spec, float offset, float velocity, float limit, float viewport)
{
    ScrollGlide glide;
    glide.spec     = spec;
    glide.limit    = std::max(0.0f, limit);
    glide.start    = std::clamp(offset, 0.0f, glide.limit);
    glide.velocity = velocity;
    glide.flingEnd = spec.fling.duration(velocity);

    const float target = velocity < 0.0f ? 0.0f : glide.limit;
    const float room   = std::fabs(target - glide.start);
    if (std::fabs(spec.fling.distance(velocity, glide.flingEnd)) <= room)
        return glide;

    // It meets the edge on the way: when, by halves (the distance only grows)
    float low = 0.0f, high = glide.flingEnd;
    for (int i = 0; i < 40; i++)
    {
        const float middle                                                     = (low + high) / 2.0f;
        (std::fabs(spec.fling.distance(velocity, middle)) < room ? low : high) = middle;
    }
    const float impact = spec.fling.speed(velocity, high);
    glide.flingEnd     = high;
    glide.edge         = target;
    if (spec.edge != ScrollEdge::NONE)
        glide.startBounce(high, 0.0f, impact, viewport);
    return glide;
}

ScrollGlide ScrollGlide::bounce(const ScrollSpec& spec, float over, float velocity, float limit, float viewport)
{
    ScrollGlide glide;
    glide.spec  = spec;
    glide.limit = std::max(0.0f, limit);
    glide.edge  = over < 0.0f ? 0.0f : glide.limit;
    glide.start = glide.edge;
    if (spec.edge != ScrollEdge::NONE && over != 0.0f)
        glide.startBounce(0.0f, over, velocity, viewport);
    return glide;
}

void ScrollGlide::startBounce(float when, float over, float velocity, float viewport)
{
    this->bounces  = true;
    this->flingEnd = when;
    this->over0    = over;
    this->over0V   = velocity;
    this->cap      = this->spec.edge == ScrollEdge::GLOW ? this->spec.glowFlingMax : viewport;
    if (std::fabs(over) >= this->cap)
        return; // let go from beyond: it only comes back
    for (int ms = 1; ms < 1000; ms++)
        if (std::fabs(this->spec.bounce.at(over, velocity, ms / 1000.0f)) > this->cap)
        {
            this->capAt = ms / 1000.0f;
            return;
        }
}

ScrollGlide::State ScrollGlide::at(float seconds) const
{
    State state;
    if (seconds < this->flingEnd)
    {
        state.offset = std::clamp(this->start + this->spec.fling.distance(this->velocity, seconds), 0.0f, this->limit);
        state.done   = false;
        return state;
    }
    if (!this->bounces)
    {
        state.offset = std::clamp(this->start + this->spec.fling.distance(this->velocity, this->flingEnd), 0.0f, this->limit);
        return state;
    }

    state.offset         = this->edge;
    const float side     = this->over0 != 0.0f ? this->over0 : this->over0V;
    const float t        = seconds - this->flingEnd;
    const bool capped    = this->capAt >= 0.0f && t >= this->capAt;
    const float from     = capped ? std::copysign(this->cap, side) : this->over0;
    const float speed    = capped ? 0.0f : this->over0V;
    const float local    = capped ? t - this->capAt : t;
    const float over     = this->spec.bounce.at(from, speed, local);
    const float next     = this->spec.bounce.at(from, speed, local + 0.001f);
    const bool returning = std::fabs(next) <= std::fabs(over);
    // Back at the edge, or through it: it stays there
    if (local > 0.0f && (over * side <= 0.0f || (returning && std::fabs(over) < 0.1f)))
        return state;
    state.over = over;
    state.done = local > 5.0f;
    return state;
}

ScrollThumb scrollThumb(const ScrollSpec& spec, float viewport, float content, float offset, float over)
{
    ScrollThumb thumb;
    const float track = viewport - 2.0f * spec.bar.inset;
    const float limit = content - viewport;
    if (track <= 0.0f || limit <= 0.0f)
        return thumb;
    thumb.length = std::min(track, std::max(spec.bar.minLength, track * viewport / content));
    if (spec.edge == ScrollEdge::RUBBER && over != 0.0f)
        thumb.length = std::min(thumb.length, std::max(8.0f, thumb.length - std::fabs(over)));
    thumb.position = spec.bar.inset + (track - thumb.length) * std::clamp(offset / limit, 0.0f, 1.0f);
    return thumb;
}

float androidStretch(float pull)
{
    const float far = std::min(std::fabs(pull), 1.0f);
    return 0.016f * far + 0.016f * (1.0f - std::exp(-far * 2.7182818f / 0.33f));
}

} // namespace aurore
