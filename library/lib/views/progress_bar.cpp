// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/progress_bar.hpp>

#include <algorithm>
#include <cmath>

#include <aurore/core/application.hpp>

#include "control_paint.hpp"

namespace aurore
{

namespace
{
    // Breeze's groove: its ink at 20 %, then 70 % of that, over the window
    constexpr float BREEZE_GROOVE = 0.14f;

    // Without a kit: the slider's line
    constexpr ProgressBarSpec PROGRESS_PLAIN = { .height = 7, .radius = 3.5f, .track = 7, .trackRadius = 3.5f, .gap = 0, .stop = 0, .cycle = 1500 };
}

ProgressBar::ProgressBar()
    : kit(parseControlKit(Application::getVariant("progress")))
{
    this->setFocusable(false);
    this->setHeight(this->kit == ControlKit::NONE ? PROGRESS_PLAIN.height : progressBarSpec(this->kit).height);
    this->registerFloatXMLAttribute("value", [this](float value)
        { this->setValue(value); });
    this->registerBoolXMLAttribute("indeterminate", [this](bool value)
        { this->setIndeterminate(value); });
}

void ProgressBar::setValue(float value)
{
    value = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    if (value == this->value)
        return;
    this->value = value;
    this->invalidate();
}

void ProgressBar::setIndeterminate(bool indeterminate)
{
    if (indeterminate == this->indeterminate)
        return;
    this->indeterminate = indeterminate;
    if (indeterminate && this->shown)
        this->loop();
    else
        this->phase.stop();
    this->invalidate();
}

void ProgressBar::loop()
{
    this->phase.stop();
    this->phase.reset(0.0f);
    this->phase.addStep(1.0f, (int32_t)(this->kit == ControlKit::NONE ? PROGRESS_PLAIN : progressBarSpec(this->kit)).cycle, EasingFunction::linear);
    this->phase.setEndCallback([this](bool finished)
        {
        if (finished)
            this->loop(); });
    this->phase.start();
}

void ProgressBar::willAppear(bool resetState)
{
    this->shown = true;
    if (this->indeterminate)
        this->loop();
}

void ProgressBar::willDisappear(bool resetState)
{
    this->shown = false;
    this->phase.stop();
}

void ProgressBar::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const ProgressBarSpec& spec = this->kit == ControlKit::NONE ? PROGRESS_PLAIN : progressBarSpec(this->kit);
    const ControlColors c       = ControlColors::of(this->kit, ctx);
    const float barY = y + (height - spec.height) / 2, trackY = y + (height - spec.track) / 2;

    NVGcolor track, fill = c.fill;
    switch (this->kit)
    {
        case ControlKit::NONE:
            track = ctx->theme["aurore/slider/line_empty"];
            fill  = ctx->theme["aurore/slider/line_filled"];
            break;
        case ControlKit::FLUENT:
            track = markTint(c, 0.447f, 0.545f);
            break;
        case ControlKit::MATERIAL:
            track = c.container;
            break;
        case ControlKit::ADWAITA:
            track = markFade(c.text, 0.15f);
            break;
        case ControlKit::BREEZE:
            track = markMixColor(c.background, c.text, BREEZE_GROOVE);
            break;
        default: // Apple's, fainter when nobody knows the length
            track = this->indeterminate ? markTint(c, 0.036f, 0.05f) : markTint(c, 0.1f, 0.125f);
            break;
    }
    auto bar = [&](float from, float to, NVGcolor color)
    { markFillRect(vg, x + from, barY, to - from, spec.height, spec.radius, this->a(color)); };

    std::array<ProgressRun, 2> runs = { ProgressRun { 0, this->value }, ProgressRun { 0, 0 } };
    if (this->indeterminate)
        runs = this->kit == ControlKit::NONE ? progressRuns(ControlKit::APPKIT, this->phase) : progressRuns(this->kit, this->phase);

    if (this->kit == ControlKit::MATERIAL)
    {
        // The track is what the runs leave, short of them by the gap
        std::sort(runs.begin(), runs.end(), [](const ProgressRun& a, const ProgressRun& b)
            { return a.from < b.from; });
        float from = 0;
        for (const ProgressRun& run : runs)
        {
            if (run.to <= run.from)
                continue;
            if (run.from * width - spec.gap > from)
                markFillRect(vg, x + from, trackY, run.from * width - spec.gap - from, spec.track, spec.trackRadius, this->a(track));
            from = std::max(from, run.to * width + spec.gap);
        }
        if (width > from)
            markFillRect(vg, x + from, trackY, width - from, spec.track, spec.trackRadius, this->a(track));
        if (!this->indeterminate && from <= width - spec.stop)
            markFillRect(vg, x + width - spec.stop, y + (height - spec.stop) / 2, spec.stop, spec.stop, spec.stop / 2, this->a(fill));
    }
    else if (this->kit != ControlKit::BREEZE && !(this->indeterminate && this->kit == ControlKit::FLUENT)) // WinUI's has no track then, Breeze's has an outline
        markFillRect(vg, x, trackY, width, spec.track, spec.trackRadius, this->a(track));

    if (this->kit == ControlKit::BREEZE)
    {
        // renderProgressBarGroove (breezehelper.cpp): a face up to the middle of the outline, and
        // that outline, 20 % of the ink, over it: the track, then what is done
        const auto groove = [&](float length, NVGcolor face, NVGcolor ink)
        {
            markFillRect(vg, x + 0.5f, barY + 0.5f, length - 1, spec.height - 1, spec.radius, this->a(face));
            markStrokeRect(vg, x, barY, length, spec.height, spec.radius, 1, this->a(markFade(ink, 0.2f)));
        };
        if (!this->indeterminate)
        {
            groove(width, track, c.text);
            const float to = std::floor(this->value * width);
            if (to <= 0)
                return;
            // Never narrower than its two round ends: cut there
            nvgSave(vg);
            nvgIntersectScissor(vg, x, barY, to, spec.height);
            groove(std::max(to, spec.height), markMixColor(c.background, fill, 0.7f), fill);
            nvgRestore(vg);
            return;
        }
        bar(0, width, markMixColor(c.background, fill, 0.3f));
        // Stripes of the accent, one in two
        for (float at = (this->phase - 1) * PROGRESS_STRIPE * 2; at < width; at += PROGRESS_STRIPE * 2)
        {
            nvgSave(vg);
            nvgIntersectScissor(vg, x + at, barY, PROGRESS_STRIPE, spec.height);
            bar(0, width, fill);
            nvgRestore(vg);
        }
        return;
    }

    if (this->indeterminate && (this->kit == ControlKit::APPKIT || this->kit == ControlKit::UIKIT || this->kit == ControlKit::NONE))
    {
        // A light with a tail, seen through the bar's shape
        const float tail = progressRuns(ControlKit::APPKIT, this->phase)[0].from * width;
        const float head = (this->phase * 4 / 3) * width;
        if (head <= 0)
            return;
        nvgSave(vg);
        nvgIntersectScissor(vg, x + tail, barY, width - tail, spec.height);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, barY, std::min(head, width), spec.height, std::min(spec.radius, std::min(head, width) / 2));
        NVGcolor clear = this->a(fill);
        clear.a        = 0;
        nvgFillPaint(vg, nvgLinearGradient(vg, x + head - width / 3, 0, x + head, 0, clear, this->a(fill)));
        nvgFill(vg);
        nvgRestore(vg);
        return;
    }

    for (const ProgressRun& run : runs)
        if (run.to > run.from)
            bar(run.from * width, run.to * width, fill);
}

std::string ProgressBar::getDefaultAccessibilityValue()
{
    return this->indeterminate ? "" : accessibilityPercent(this->value);
}

View* ProgressBar::create()
{
    return new ProgressBar();
}

} // namespace aurore
