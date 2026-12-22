// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/native_scroll.hpp>

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/core/activity.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/view.hpp>

namespace aurore
{

namespace
{
    // Slower than this, a release is a stop (Android's minimum fling, dp/s)
    constexpr float MIN_FLING = 50.0f;
    // The wheel past an edge lets go this long after its last event (GTK), ms
    constexpr float WHEEL_HOLD = 50.0f;
    // Events of a momentum that already bounced are left out until the wheel
    // has been still this long, ms
    constexpr Time WHEEL_GAP = 150;
    // A trackpad's momentum shrinks from event to event: this many in a row
    constexpr int MOMENTUM_EVENTS = 3;
    // Closer than this, the wheel does not animate (Kirigami), px
    constexpr float WHEEL_NEAR = 2.0f;
    // The pointer is on the bar this far from the edge at least, px
    constexpr float HOVER_REACH = 12.0f;

    // A colour at `alpha` times its own opacity. Named for this file: a unity build puts
    // every anonymous namespace in one
    NVGcolor barShade(NVGcolor color, float alpha)
    {
        color.a *= alpha;
        return color;
    }

    Time nowMs()
    {
        return getCPUTimeUsec() / 1000;
    }
} // namespace

float NativeScroll::Fade::at(Time now) const
{
    const float ms = Motion::scaled(this->motion.duration);
    if (ms <= 0.0f || now - this->start >= ms)
        return this->to;
    return this->motion.curve.apply(std::max(0.0f, (float)(now - this->start) / ms), this->from, this->to);
}

bool NativeScroll::Fade::moving(Time now) const
{
    return this->from != this->to && now - this->start < Motion::scaled(this->motion.duration);
}

void NativeScroll::Fade::go(float target, Time now, const MotionSpec& motion)
{
    if (target == this->to)
        return;
    this->from   = this->at(now);
    this->to     = target;
    this->start  = now;
    this->motion = motion;
}

NativeScroll::NativeScroll(Host host)
    : host(std::move(host))
{
}

float NativeScroll::viewport() const
{
    return this->host.vertical ? this->host.view->getHeight() : this->host.view->getWidth();
}

float NativeScroll::limit() const
{
    return std::max(0.0f, this->host.content() - this->viewport());
}

void NativeScroll::sync()
{
    if (this->mode == Mode::IDLE)
    {
        this->position = std::clamp(this->host.offset(), 0.0f, this->limit());
        this->over     = 0.0f;
    }
}

void NativeScroll::show(float position, float over)
{
    const ScrollSpec* spec = ScrollSettings::spec();
    this->position         = std::clamp(position, 0.0f, this->limit());
    this->over             = spec && !Application::getReduceMotion() ? over : 0.0f;
    this->host.move(this->position, spec && spec->edge == ScrollEdge::RUBBER ? this->over : 0.0f);
    Application::requestRedraw();
}

void NativeScroll::run(Mode mode)
{
    this->mode    = mode;
    this->elapsed = 0.0f;
    if (mode == Mode::GLIDE || mode == Mode::WHEEL || mode == Mode::HOLD)
        this->start();
    else
        this->stop();
}

void NativeScroll::cancel()
{
    if (this->mode == Mode::IDLE)
        return;
    this->over = 0.0f;
    this->run(Mode::IDLE);
}

void NativeScroll::letGo(float velocity)
{
    const ScrollSpec* spec = ScrollSettings::spec();
    if (!spec || (this->over == 0.0f && std::fabs(velocity) < MIN_FLING))
    {
        this->show(this->position, 0.0f);
        this->run(Mode::IDLE);
        return;
    }
    const float view = this->viewport();
    this->glide      = this->over != 0.0f
             ? ScrollGlide::bounce(*spec, this->over, velocity * spec->resistSlope(spec->unresist(this->over, view), view), this->limit(), view)
             : ScrollGlide::fling(*spec, this->position, velocity, this->limit(), view);
    Logger::verbose("Scroll: let go at {} ({} past the edge), {} px/s", this->position, this->over, velocity);
    this->run(Mode::GLIDE);
}

void NativeScroll::gesture(const PanGestureStatus& status)
{
    if (!ScrollSettings::spec())
        return;
    this->sync();

    if (status.deltaOnly)
    {
        if (this->mode != Mode::DRAG && this->mode != Mode::THUMB)
            this->wheel(this->along(status.wheel));
        return;
    }

    switch (status.state)
    {
        case GestureState::UNSURE:
            this->press(status);
            break;
        case GestureState::START:
        case GestureState::STAY:
        case GestureState::END:
            this->drag(status);
            break;
        default:
            // Taken by another view, or a second finger
            if (this->mode == Mode::DRAG)
                this->letGo(0.0f);
            else if (this->mode == Mode::THUMB)
                this->run(Mode::IDLE);
            break;
    }
}

void NativeScroll::press(const PanGestureStatus& status)
{
    if (this->mode == Mode::DRAG)
        this->letGo(0.0f); // a second finger: the drag ends without a word
    // A touch stops what glides, but not an edge giving back
    else if (this->over == 0.0f && this->mode != Mode::IDLE)
        this->run(Mode::IDLE);

    this->pressedBar = status.mouse && this->hovered && this->drawnOpacity > 0.0f;
    this->pressAt    = this->along(status.position);
    this->pressFrom  = this->position;
}

void NativeScroll::drag(const PanGestureStatus& status)
{
    const ScrollSpec& spec = *ScrollSettings::spec();
    const float view       = this->viewport();
    const float limit      = this->limit();

    if (status.state == GestureState::START)
    {
        this->dragBase = this->position + spec.unresist(this->over, view);
        this->run(this->pressedBar ? Mode::THUMB : Mode::DRAG);
    }

    if (this->mode == Mode::THUMB)
    {
        // The thumb stays under the pointer
        const ScrollThumb bar = scrollThumb(spec, view, this->host.content(), this->position, 0.0f);
        const float room      = view - 2.0f * spec.bar.inset - bar.length;
        if (room > 0.0f)
            this->show(this->pressFrom + (this->along(status.position) - this->pressAt) * limit / room, 0.0f);
        if (status.state == GestureState::END)
            this->run(Mode::IDLE);
        return;
    }
    if (this->mode != Mode::DRAG)
        return;

    const float raw    = this->dragBase - (this->along(status.position) - this->along(status.startPosition));
    const float inside = std::clamp(raw, 0.0f, limit);
    // Content that fits has no edge to pull
    this->show(inside, limit > 0.0f ? spec.resist(raw - inside, view) : 0.0f);
    if (status.state == GestureState::END)
        this->letGo(limit > 0.0f ? this->along(status.acceleration.velocity) : 0.0f);
}

void NativeScroll::wheel(float notches)
{
    const ScrollSpec& spec = *ScrollSettings::spec();
    const float limit      = this->limit();
    const float step       = spec.wheel.step(this->viewport(), ScrollSettings::wheelLines());
    const float delta      = -notches * step;
    if (delta == 0.0f || limit <= 0.0f)
        return;

    const Time now       = nowMs();
    const bool sameSide  = delta * this->ignoredSide > 0.0f;
    const bool following = now - this->lastWheel < WHEEL_GAP && std::fabs(delta) <= std::fabs(this->lastStep);
    const bool shrinks   = now - this->lastWheel < WHEEL_GAP && std::fabs(delta) < std::fabs(this->lastStep) && delta * this->lastStep > 0.0f;
    this->shrinking      = shrinks ? this->shrinking + 1 : 0;
    this->lastWheel      = now;
    this->lastStep       = delta;
    if (sameSide && following)
        return; // the end of a momentum that already bounced
    this->ignoredSide = 0.0f;

    if (spec.wheelMotion.duration > 0.0f && !Application::getReduceMotion())
    {
        const float from   = this->mode == Mode::WHEEL ? this->wheelTo : this->position;
        this->wheelTo      = std::clamp(from + delta, 0.0f, limit);
        this->wheelFrom    = this->position;
        const float length = std::fabs(this->wheelTo - this->wheelFrom);
        // Shorter for less than a notch, down to a quarter (Kirigami)
        this->wheelMs = Motion::scaled(spec.wheelMotion.duration) * std::clamp(length / step, 0.25f, 1.0f);
        if (length <= WHEEL_NEAR)
        {
            this->show(this->wheelTo, 0.0f);
            this->run(Mode::IDLE);
        }
        else
            this->run(Mode::WHEEL);
        return;
    }
    this->wheelPast(delta, now);
}

void NativeScroll::wheelPast(float delta, Time now)
{
    const ScrollSpec& spec = *ScrollSettings::spec();
    const float limit      = this->limit();
    const bool elastic     = spec.wheelElastic > 0.0f && (spec.edge == ScrollEdge::RUBBER || spec.edge == ScrollEdge::GLOW) && !Application::getReduceMotion();

    if (!elastic)
    {
        this->show(this->position + delta, 0.0f);
        this->run(Mode::IDLE);
        return;
    }

    // From where it is, the way past the edge counted as the wheel's own
    this->wheelPull    = this->over / spec.wheelElastic;
    const float raw    = this->position + this->wheelPull + delta;
    const float inside = std::clamp(raw, 0.0f, limit);
    this->wheelPull    = raw - inside;
    const float most   = spec.edge == ScrollEdge::GLOW ? spec.glowMax : this->viewport();
    this->show(inside, std::clamp(this->wheelPull * spec.wheelElastic, -most, most));
    if (this->over == 0.0f)
    {
        this->run(Mode::IDLE);
        return;
    }
    if (spec.edge == ScrollEdge::RUBBER && this->shrinking >= MOMENTUM_EVENTS)
    {
        // The fingers left the trackpad: the edge gives back now, and what is
        // left of the momentum does not hold it
        this->ignoredSide = delta;
        this->letGo(0.0f);
        return;
    }
    this->run(Mode::HOLD);
}

bool NativeScroll::onUpdate(Time delta)
{
    this->elapsed += (float)delta;
    switch (this->mode)
    {
        case Mode::GLIDE:
        {
            const ScrollGlide::State state = this->glide.at(Application::getReduceMotion() ? 1000.0f : this->elapsed / 1000.0f);
            this->show(state.offset, state.over);
            if (!state.done)
                return true;
            break;
        }
        case Mode::WHEEL:
        {
            const ScrollSpec* spec = ScrollSettings::spec();
            const float share      = this->wheelMs > 0.0f ? std::min(1.0f, this->elapsed / this->wheelMs) : 1.0f;
            this->show(spec ? spec->wheelMotion.curve.apply(share, this->wheelFrom, this->wheelTo) : this->wheelTo, 0.0f);
            if (share < 1.0f)
                return true;
            break;
        }
        case Mode::HOLD:
            if (this->elapsed >= WHEEL_HOLD)
                this->letGo(0.0f);
            if (this->mode != Mode::IDLE)
                return true;
            break;
        default:
            break;
    }
    this->mode = Mode::IDLE;
    return false;
}

void NativeScroll::beforeContent(NVGcontext* vg, const Rect& frame)
{
    const ScrollSpec* spec = ScrollSettings::spec();
    const float view       = this->viewport();
    if (!spec || spec->edge != ScrollEdge::STRETCH || this->over == 0.0f || view <= 0.0f)
        return;
    // Android bends the content a little more near the pulled edge; an even
    // scale has the same ends, and is never 0.5 % of the view away from it
    const float scale = 1.0f + androidStretch(this->over / view);
    if (this->host.vertical)
    {
        const float edge = this->over < 0.0f ? frame.getMinY() : frame.getMaxY();
        nvgTranslate(vg, 0.0f, edge);
        nvgScale(vg, 1.0f, scale);
        nvgTranslate(vg, 0.0f, -edge);
    }
    else
    {
        const float edge = this->over < 0.0f ? frame.getMinX() : frame.getMaxX();
        nvgTranslate(vg, edge, 0.0f);
        nvgScale(vg, scale, 1.0f);
        nvgTranslate(vg, -edge, 0.0f);
    }
}

void NativeScroll::afterContent(NVGcontext* vg, const Rect& frame, bool showBar, bool autoHide)
{
    const ScrollSpec* spec = ScrollSettings::spec();
    this->thumb            = Rect();
    this->drawnOpacity     = 0.0f;
    if (!spec)
        return;
    if (spec->edge == ScrollEdge::GLOW && this->over != 0.0f)
        this->drawGlow(vg, frame);
    if (showBar && this->limit() > 0.0f)
        this->drawBar(vg, frame, autoHide && spec->bar.autoHide);
    else
        this->lastOffset = this->host.offset(); // a move from here on shows it
}

void NativeScroll::drawGlow(NVGcontext* vg, const Rect& frame) const
{
    // libadwaita's `overshoot`: a box as deep as the pull, with two halves of
    // ellipses on the edge, as wide as the view: 12 % of the text's colour over
    // 3 % of the box (even up to 85 % of the way), and 5 % over half of it
    const float depth = std::fabs(this->over);
    NVGcolor color    = Application::getTheme()["aurore/text"];
    const float x     = this->host.vertical ? frame.getMidX() : (this->over < 0.0f ? frame.getMinX() : frame.getMaxX());
    const float y     = this->host.vertical ? (this->over < 0.0f ? frame.getMinY() : frame.getMaxY()) : frame.getMidY();
    const float half  = (this->host.vertical ? frame.getWidth() : frame.getHeight()) / 2.0f;
    const auto light  = [&](float reach, float alpha, float even)
    {
        if (reach <= 0.0f || half <= 0.0f)
            return;
        nvgSave(vg);
        nvgTranslate(vg, x, y);
        nvgScale(vg, this->host.vertical ? half : reach, this->host.vertical ? reach : half);
        nvgBeginPath(vg);
        nvgCircle(vg, 0.0f, 0.0f, 1.0f);
        nvgFillPaint(vg, nvgRadialGradient(vg, 0.0f, 0.0f, even, 1.0f, barShade(color, alpha), barShade(color, 0.0f)));
        nvgFill(vg);
        nvgRestore(vg);
    };
    light(depth * 0.03f, 0.12f, 0.85f);
    light(depth * 0.5f, 0.05f, 0.0f);
}

Rect NativeScroll::place(const Rect& frame, float position, float length, float width, float margin) const
{
    if (this->host.vertical)
        return Rect(frame.getMaxX() - margin - width, frame.getMinY() + position, width, length);
    return Rect(frame.getMinX() + position, frame.getMaxY() - margin - width, length, width);
}

void NativeScroll::drawBar(NVGcontext* vg, const Rect& frame, bool autoHide)
{
    const ScrollSpec& spec   = *ScrollSettings::spec();
    const ScrollBarSpec& bar = spec.bar;
    // The screenshots that compare hold still: a bar that comes and goes is
    // left out, as the usual one is
    if (autoHide && effects::still())
        return;

    const Time now      = nowMs();
    const float offset  = this->mode == Mode::IDLE ? std::clamp(this->host.offset(), 0.0f, this->limit()) : this->position;
    const float along   = offset + this->over;
    const Point pointer = Application::getMouseState().position;
    const bool first    = this->lastMove == 0;
    // Where the view starts, or was put before it was drawn, is not a move
    const bool scrolled  = along != this->lastOffset && this->lastOffset != UNSEEN;
    const auto& stack    = Application::getActivitiesStack();
    const bool reachable = Application::isDrawCursor() && !stack.empty() && stack.back() == this->host.view->getParentActivity();
    const bool inside    = reachable && Rect(frame).pointInside(pointer);
    const bool pointed   = inside && (pointer.x != this->lastPointer.x || pointer.y != this->lastPointer.y);
    this->lastOffset     = along;
    this->lastPointer    = pointer;

    const float reach  = std::max(HOVER_REACH, bar.widthHover + bar.marginHover);
    const float toEdge = this->host.vertical ? frame.getMaxX() - pointer.x : frame.getMaxY() - pointer.y;
    const bool on      = this->mode == Mode::THUMB || (inside && toEdge <= reach && (!autoHide || bar.pointerShows || this->shown.at(now) > 0.0f));
    if (on != this->hovered)
    {
        this->hovered    = on;
        this->hoverSince = now;
    }

    if (scrolled || on || (pointed && bar.pointerShows))
        this->lastMove = now;
    else if (first)
        this->lastMove = now - (Time)bar.delay - 1; // hidden to start with
    if (!autoHide)
    {
        this->shown.from = this->shown.to = 1.0f;
    }
    else
        this->shown.go(now - this->lastMove <= (Time)bar.delay ? 1.0f : 0.0f, now, now - this->lastMove <= (Time)bar.delay ? bar.fadeIn : bar.fade);

    const Time waited = now - this->hoverSince;
    if (waited >= (Time)(on ? bar.hoverDelay : bar.leaveDelay))
        this->wide.go(on ? 1.0f : 0.0f, now, bar.resize);

    // Until it is at rest: shown and waiting to go, on its way, or about to widen
    if (this->shown.moving(now) || this->wide.moving(now) || (autoHide && this->shown.to > 0.0f) || this->wide.to != (on ? 1.0f : 0.0f))
        Application::requestRedraw();

    const float shown = std::clamp(this->shown.at(now), 0.0f, 1.0f);
    if (shown <= 0.0f)
        return;
    const float wide    = std::clamp(this->wide.at(now), 0.0f, 1.0f);
    const bool dark     = Application::getThemeVariant() == ThemeVariant::DARK;
    const float width   = bar.width + (bar.widthHover - bar.width) * wide;
    const float margin  = bar.margin + (bar.marginHover - bar.margin) * wide;
    const float opacity = (bar.opacity[dark] + (bar.opacityHover[dark] - bar.opacity[dark]) * wide) * shown;
    const float radius  = bar.radius < 0.0f ? width / 2.0f : std::min(bar.radius, width / 2.0f);

    Theme theme    = Application::getTheme();
    NVGcolor rest  = bar.ink ? (dark ? nvgRGB(255, 255, 255) : nvgRGB(0, 0, 0)) : theme["aurore/text"];
    NVGcolor color = bar.hoverAccent ? nvgLerpRGBA(rest, theme["aurore/accent"], wide) : rest;

    const auto fill = [&](const Rect& rect, float alpha)
    {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, rect.getMinX(), rect.getMinY(), rect.getWidth(), rect.getHeight(), radius);
        nvgFillColor(vg, barShade(color, alpha));
        nvgFill(vg);
    };
    if (bar.trackOpacity > 0.0f && wide > 0.0f)
        fill(this->place(frame, bar.inset, this->viewport() - 2.0f * bar.inset, width, margin), bar.trackOpacity * wide * shown);

    const ScrollThumb at = scrollThumb(spec, this->viewport(), this->host.content(), offset, this->over);
    this->thumb          = this->place(frame, at.position, at.length, width, margin);
    this->drawnOpacity   = opacity;
    fill(this->thumb, opacity);
}

} // namespace aurore
