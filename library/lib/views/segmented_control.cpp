// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/segmented_control.hpp>

#include <tinyxml2.h>

#include <algorithm>
#include <array>
#include <cmath>

#include <aurore/core/application.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/touch/tap_gesture.hpp>

#include "control_paint.hpp"

namespace aurore
{

namespace
{
    // Without a kit: a capsule, as Aurore's other controls
    constexpr SegmentedSpec SEGMENTED_PLAIN = { .height = 44, .inset = 4, .radius = 22, .selectedRadius = 18, .border = 0, .padding = 20, .gap = 0, .divider = 0, .pillWidth = 0, .pillHeight = 0, .slides = true };

    // Material's check, before the text of the selected segment
    constexpr float SEGMENT_CHECK = 18, SEGMENT_CHECK_GAP = 8;

    // The mark of one segment of a filled control, its outer corners the track's
    void markSegment(NVGcontext* vg, float x, float y, float w, float h, float outer, bool first, bool last, NVGcolor color)
    {
        if (color.a <= 0.0f)
            return;
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x, y, w, h, first ? outer : 0, last ? outer : 0, last ? outer : 0, first ? outer : 0);
        nvgFillColor(vg, color);
        nvgFill(vg);
    }
}

// ---------------------------------------------------------------------------

Segment::Segment(SegmentedControl* control, const std::string& text)
    : Box(Axis::ROW)
    , control(control)
    , text(text)
{
    const ControlKit kit      = control->getKit();
    const SegmentedSpec& spec = control->spec();
    this->setFocusable(true);
    this->setTracksPointer(true);
    this->setAlignItems(AlignItems::CENTER);
    this->setJustifyContent(JustifyContent::CENTER);
    this->setHeight(spec.height - spec.inset * 2);
    this->setHighlightCornerRadius(spec.selectedRadius > 0 && spec.pillHeight <= 0 ? spec.selectedRadius : spec.radius);
    if (kit != ControlKit::FLUENT) // WinUI's keep their width, from the left
        this->setGrow(1);

    this->label = new Label();
    switch (kit)
    {
        case ControlKit::NONE:
            // The highlight's own background would hide the mark
            this->setHideHighlightBackground(true);
            this->label->setFontSize(18);
            break;
        case ControlKit::UIKIT: // smaller than its other controls' text
            this->label->setFontSize(14);
            this->label->setFontWeight(500);
            break;
        case ControlKit::MATERIAL:
            this->label->setFontSize(14);
            this->label->setFontWeight(500);
            break;
        case ControlKit::ADWAITA:
            this->label->setTypeRole("body_strong");
            break;
        default:
            this->label->setTypeRole("label");
            break;
    }
    this->label->setSingleLine(true);
    this->label->setAutoAnimate(false);
    this->label->setText(text);
    this->addView(this->label);

    this->registerClickAction([this](View*)
        {
        this->control->select(this);
        return true; });
    if (kit == ControlKit::MATERIAL)
        this->layer.follow(this);
    this->addGestureRecognizer(new TapGestureRecognizer(this));
}

float Segment::naturalWidth()
{
    const SegmentedSpec& spec = this->control->spec();
    NVGcontext* vg            = Application::getNVGContext();
    nvgSave(vg);
    nvgFontSize(vg, this->label->getDrawnFontSize());
    nvgFontFaceId(vg, this->label->getFont());
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    const float text = nvgTextBounds(vg, 0, 0, this->text.c_str(), nullptr, nullptr);
    nvgRestore(vg);
    const float check = this->control->getKit() == ControlKit::MATERIAL ? SEGMENT_CHECK + SEGMENT_CHECK_GAP : 0;
    return std::ceil(text) + check + spec.padding * 2;
}

void Segment::ink(NVGcolor color)
{
    const NVGcolor now = this->label->getTextColor();
    if (now.r != color.r || now.g != color.g || now.b != color.b || now.a != color.a)
        this->label->setTextColor(color);
}

bool Segment::getDefaultAccessibilitySelected()
{
    return this->control->getSegment(this->control->getSelected()) == this;
}

void Segment::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const ControlKit kit      = this->control->getKit();
    const ControlColors c     = ControlColors::of(kit, ctx);
    const SegmentedSpec& spec = this->control->spec();
    const float on = this->on.get(), lit = markClamp(on);
    const float hover = this->hover.get(), press = this->press.get();

    switch (kit)
    {
        case ControlKit::FLUENT:
        {
            this->ink(markMixColor(markMixColor(c.text, markTint(c, 0.62f, 0.773f), hover), markTint(c, 0.447f, 0.529f), press));
            const float w = markMix(spec.pillWidth / 4, spec.pillWidth, on);
            if (lit > 0)
                markFillRect(vg, x + (width - w) / 2, y + height - spec.pillHeight, w, spec.pillHeight, spec.selectedRadius, this->a(markFade(c.fill, lit)));
            break;
        }
        case ControlKit::APPKIT:
            this->ink(markMixColor(c.text, c.onFill, lit));
            break;
        case ControlKit::MATERIAL:
        {
            this->ink(markMixColor(c.text, c.onContainer, lit));
            // The check opens from its lower left; the text leaves it its room
            const float room = SEGMENT_CHECK + SEGMENT_CHECK_GAP;
            this->label->setTranslationX(room / 2 * on);
            if (lit > 0)
            {
                const float left = x + (width - this->label->getWidth() - room) / 2, size = SEGMENT_CHECK * on;
                nvgSave(vg);
                nvgTranslate(vg, left, y + height / 2 + SEGMENT_CHECK / 2 - size);
                nvgScale(vg, on, on);
                markCheck(vg, 0, 0, { { 3.1f, 9.3f }, { 6.6f, 12.7f }, { 14.9f, 4.5f } }, 1, 1.6f, NVG_BUTT, this->a(markFade(c.onContainer, lit)));
                nvgRestore(vg);
            }
            break;
        }
        case ControlKit::NONE:
        {
            // As the mark passes under it
            const float near = markClamp(1 - std::fabs(this->control->mark.get() - (float)(std::find(this->control->segments.begin(), this->control->segments.end(), this) - this->control->segments.begin())));
            this->ink(markMixColor(c.text, c.onFill, near));
            break;
        }
        default:
            this->ink(c.text);
            break;
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// ---------------------------------------------------------------------------

SegmentedControl::SegmentedControl()
    : Box(Axis::ROW)
    , kit(parseControlKit(Application::getVariant("segmented")))
{
    const SegmentedSpec& spec = this->spec();
    this->setHeight(spec.height);
    this->setPadding(spec.inset);
    this->setShrink(0);
    this->registerFloatXMLAttribute("selected", [this](float index)
        {
        // Read before its segments, or after them
        const size_t wanted = index > 0 ? (size_t)index : 0;
        if (this->segments.empty())
        {
            this->selected = wanted;
            this->mark.set((float)wanted);
        }
        else
            this->setSelected(wanted, false); });
}

const SegmentedSpec& SegmentedControl::spec() const
{
    return this->kit == ControlKit::NONE ? SEGMENTED_PLAIN : segmentedSpec(this->kit);
}

void SegmentedControl::setSegments(const std::vector<std::string>& texts)
{
    this->segments.clear();
    this->clearViews();
    this->selected = 0;
    this->mark.set(0);
    for (const std::string& text : texts)
        this->addSegment(text);
}

void SegmentedControl::addSegment(const std::string& text)
{
    auto* segment = new Segment(this, text);
    if (!this->segments.empty())
        segment->setMarginLeft(this->spec().gap);
    segment->on.set(this->segments.size() == this->selected ? 1.0f : 0.0f);
    this->segments.push_back(segment);
    this->addView(segment);
    this->share();
}

void SegmentedControl::share()
{
    // WinUI's selector bar and libadwaita's toggles are as wide as their text
    const bool same = this->kit != ControlKit::FLUENT && this->kit != ControlKit::ADWAITA;
    float widest    = 0;
    for (Segment* segment : this->segments)
        widest = std::max(widest, segment->naturalWidth());
    for (Segment* segment : this->segments)
        segment->setWidth(same ? widest : segment->naturalWidth());
}

void SegmentedControl::setSelected(size_t index, bool animated)
{
    if (index >= this->segments.size() || index == this->selected)
        return;
    this->selected   = index;
    const float ms   = animated ? Motion::duration(MotionRole::SEGMENT, 200) : 0;
    const auto curve = Motion::curve(MotionRole::SEGMENT, EasingFunction::cubicOut);
    // AppKit and Material change the colours at once; only Material's check moves
    const bool atOnce = this->kit == ControlKit::APPKIT;
    this->mark.to((float)index, ms, curve);
    for (size_t i = 0; i < this->segments.size(); i++)
        this->segments[i]->on.to(i == index ? 1.0f : 0.0f, atOnce || (this->kit == ControlKit::MATERIAL && i != index) ? 0 : ms, curve);
    this->invalidate();
}

void SegmentedControl::select(Segment* segment)
{
    const size_t index = std::find(this->segments.begin(), this->segments.end(), segment) - this->segments.begin();
    if (index >= this->segments.size() || index == this->selected)
        return;
    this->setSelected(index);
    segment->announceAccessibilityValue();
    this->selectedEvent.fire(index);
}

View* SegmentedControl::getDefaultFocus()
{
    if (this->selected < this->segments.size())
        if (View* focus = this->segments[this->selected]->getDefaultFocus())
            return focus;
    return Box::getDefaultFocus();
}

void SegmentedControl::handleXMLElement(tinyxml2::XMLElement* element)
{
    const std::string name = element->Name();
    if (name != "aurore:Segment")
        fatal("Unknown child element \"" + name + "\" for \"aurore:SegmentedControl\"");
    const tinyxml2::XMLAttribute* label = element->FindAttribute("label");
    if (!label)
        fatal("\"label\" attribute missing from \"" + name + "\"");
    this->addSegment(View::getStringXMLAttributeValue(label->Value()));
}

void SegmentedControl::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const SegmentedSpec& spec = this->spec();
    const ControlColors c     = ControlColors::of(this->kit, ctx);
    const MotionSpec motion   = markStateMotion(this->kit);
    const size_t count        = this->segments.size();

    for (Segment* segment : this->segments)
    {
        segment->hover.to(segment->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, Motion::scaled(motion.duration), motion.curve);
        segment->press.to(segment->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f, Motion::scaled(motion.duration), motion.curve);
    }

    // The track
    switch (this->kit)
    {
        case ControlKit::FLUENT:
            break;
        case ControlKit::APPKIT:
            markShadow(vg, x, y, width, height, spec.radius, 0.5f, 2, 0.12f * this->getAlpha());
            markFillRect(vg, x, y, width, height, spec.radius, this->a(c.dark ? nvgRGBAf(1, 1, 1, 0.25f) : nvgRGB(255, 255, 255)));
            markStrokeRect(vg, x, y, width, height, spec.radius, spec.border, this->a(markTint(c, 0.1f, 0.0f)));
            break;
        case ControlKit::UIKIT:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(markColor(0x767680, c.dark ? 0.24f : 0.12f)));
            break;
        case ControlKit::ADWAITA:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(markFade(c.text, 0.1f)));
            break;
        case ControlKit::NONE:
            markFillRect(vg, x, y, width, height, spec.radius, this->a(markTint(c, 0.08f, 0.1f)));
            break;
        default:
            break;
    }

    // The mark of the selected segment, on its way from the last one
    if (spec.slides && count > 0)
    {
        const float at    = std::clamp(this->mark.get(), 0.0f, (float)count - 1);
        const size_t from = (size_t)at, to = std::min(from + 1, count - 1);
        const float part = at - from;
        // A spring goes past the ends
        const float past = (this->mark.get() - at) * this->segments[from]->getWidth();
        const float left = markMix(this->segments[from]->getX(), this->segments[to]->getX(), part) + past;
        const float w    = markMix(this->segments[from]->getWidth(), this->segments[to]->getWidth(), part);
        const float top = y + spec.inset, h = height - spec.inset * 2;
        if (this->kit == ControlKit::BREEZE)
        {
            // The shadow stays outside: the mark is seen through
            nvgBeginPath(vg);
            nvgRect(vg, left - 7, top - 4, w + 14, h + 14);
            nvgRoundedRect(vg, left, top, w, h, spec.selectedRadius);
            nvgPathWinding(vg, NVG_HOLE);
            nvgFillPaint(vg, nvgBoxGradient(vg, left, top + 3, w, h, spec.selectedRadius, 7, nvgRGBAf(0, 0, 0, 0.15f * this->getAlpha()), nvgRGBAf(0, 0, 0, 0)));
            nvgFill(vg);
            markFillRect(vg, left, top, w, h, spec.selectedRadius, this->a(markFade(c.fill, 0.2f)));
            markStrokeRect(vg, left, top, w, h, spec.selectedRadius, spec.border, this->a(c.fill));
        }
        else if (this->kit == ControlKit::UIKIT)
        {
            markShadow(vg, left, top, w, h, spec.selectedRadius, 2, 6, 0.08f * this->getAlpha());
            markFillRect(vg, left, top, w, h, spec.selectedRadius, this->a(markColor(c.dark ? 0x6c6c71 : 0xffffff)));
        }
        else
            markFillRect(vg, left, top, w, h, spec.selectedRadius, this->a(c.fill));
    }

    for (size_t i = 0; i < count; i++)
    {
        Segment* segment = this->segments[i];
        const float sx = segment->getX(), sw = segment->getWidth(), top = y + spec.inset, h = height - spec.inset * 2;
        const float lit = markClamp(segment->on.get()), hover = segment->hover.get(), press = segment->press.get();
        switch (this->kit)
        {
            case ControlKit::APPKIT:
                markSegment(vg, sx, top, sw, h, spec.radius, i == 0, i + 1 == count, this->a(markFade(c.fill, lit)));
                break;
            case ControlKit::MATERIAL:
                markSegment(vg, sx, top, sw, h, spec.radius, i == 0, i + 1 == count, this->a(i == this->selected ? c.container : nvgRGBAf(0, 0, 0, 0)));
                {
                    const float first = i == 0 ? spec.radius : 0.0f, last = i + 1 == count ? spec.radius : 0.0f;
                    segment->layer.draw(vg, segment, sx, top, sw, h, std::array { first, last, last, first }, i == this->selected ? c.onContainer : c.text);
                }
                break;
            case ControlKit::ADWAITA:
                markFillRect(vg, sx, top, sw, h, spec.selectedRadius, this->a(markFade(c.text, (1 - lit) * markMix(0.07f * hover, 0.16f, press))));
                if (lit > 0)
                {
                    if (!c.dark)
                        markShadow(vg, sx, top, sw, h, spec.selectedRadius, 1, 4, 0.1f * lit * this->getAlpha());
                    markFillRect(vg, sx, top, sw, h, spec.selectedRadius, this->a(markFade(nvgRGBAf(1, 1, 1, c.dark ? 0.2f : 1.0f), lit)));
                }
                break;
            case ControlKit::BREEZE:
                markFillRect(vg, sx, top, sw, h, spec.radius, this->a(markFade(c.text, 0.1f * hover)));
                break;
            default:
                break;
        }
        // The line between two segments, not beside the selected one (Material draws them all)
        if (i == 0 || spec.divider <= 0)
            continue;
        const float beside = std::max(lit, markClamp(this->segments[i - 1]->on.get()));
        const float lineX  = sx - spec.gap / 2 - 0.5f;
        NVGcolor line      = this->kit == ControlKit::MATERIAL ? c.outline
                 : this->kit == ControlKit::ADWAITA            ? markFade(c.text, 0.15f * (1 - beside))
                 : this->kit == ControlKit::APPKIT             ? markFade(nvgRGBAf(0, 0, 0, c.dark ? 0.12f : 0.22f), 1 - beside)
                                                               : markFade(markTint(c, 0.09f, 0.13f), 1 - beside);
        markFillRect(vg, lineX, y + (height - spec.divider) / 2, 1, spec.divider, 0, this->a(line));
    }
    if (this->kit == ControlKit::MATERIAL)
        markStrokeRect(vg, x, y, width, height, spec.radius, spec.border, this->a(c.outline));

    Box::draw(vg, x, y, width, height, style, ctx);
}

View* SegmentedControl::create()
{
    return new SegmentedControl();
}

} // namespace aurore
