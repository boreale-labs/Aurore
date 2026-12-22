// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/views/control_dropdown.hpp>

#include <algorithm>
#include <cmath>

#include <aurore/core/activity.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/elevated_surface.hpp>
#include <aurore/views/scrolling_frame.hpp>
#include <aurore/views/theme_icon.hpp>

#include "control_paint.hpp"

using namespace aurore::literals;

namespace aurore
{

namespace
{
    constexpr float LONGEST_VALUE = 300; // a DetailCell's
    constexpr float SEARCH_MARGIN = 6; // libadwaita's .dropdown-searchbar
    constexpr float TEXT_LINE     = 20; // what a line of text takes in a line of the list
    constexpr float WINUI_FADE    = 83; // ms the value takes to come back under WinUI's list
    constexpr float WINUI_RISE    = 2; // its paddings: 5 over the text, 7 under it

    // The platform's own icon when its set is there, else a place where draw() draws it
    View* dropdownIcon(ControlKit kit, const std::string& name, float size, bool* drawn)
    {
        const std::string& icons = icon_provider::active();
        const bool own           = kit == ControlKit::FLUENT ? icons.starts_with("segoe") : kit == ControlKit::ADWAITA && icons == "adwaita";
        View* icon;
        if (own)
            icon = makeIconLabel(name, size);
        else
            icon = new Box();
        *drawn = !own;
        icon->setDimensions(size, size);
        icon->setShrink(0);
        return icon;
    }

    // An open line of three points around (cx, cy)
    void drawAngle(NVGcontext* vg, float cx, float cy, float halfWidth, float halfHeight, float stroke, NVGlineCap cap, NVGcolor color)
    {
        nvgSave(vg);
        nvgLineCap(vg, cap);
        nvgLineJoin(vg, cap == NVG_ROUND ? NVG_ROUND : NVG_MITER);
        nvgBeginPath(vg);
        nvgMoveTo(vg, cx - halfWidth, cy - halfHeight);
        nvgLineTo(vg, cx, cy + halfHeight);
        nvgLineTo(vg, cx + halfWidth, cy - halfHeight);
        nvgStrokeWidth(vg, stroke);
        nvgStrokeColor(vg, color);
        nvgStroke(vg);
        nvgRestore(vg);
    }

    // WinUI's TextFillColorSecondary, as a share of the text's colour
    float quietInk(const ControlColors& c) { return c.dark ? 0.773f : 0.693f; }

    // Breeze's highlighted text, the same on its two schemes
    NVGcolor breezeHighlightedInk() { return markColor(0xfcfcfc); }
}

// ControlDropdown

ControlKit ControlDropdown::kitOf()
{
    const ControlKit kit = parseControlKit(Application::getVariant("dropdown"));
    return dropdownSpec(kit) ? kit : ControlKit::NONE;
}

ControlDropdown::ControlDropdown(ControlKit kit)
    : Box(Axis::ROW)
    , kit(kit)
    , spec(*dropdownSpec(kit))
    , link(std::make_shared<DropdownLink>())
{
    this->link->control = this;
    this->setFocusable(false);
    this->setAlignItems(AlignItems::CENTER);
    if (this->spec.boxHeight > 0)
        this->setMinHeight(this->spec.boxHeight);
    if (this->spec.boxMinWidth > 0)
        this->setMinWidth(this->spec.boxMinWidth);
    this->setPaddingLeft(this->spec.boxPadding);
    this->setPaddingRight(this->spec.arrowInset);
    this->arrow = dropdownIcon(kit, "expand_more", this->spec.arrow, &this->arrowDrawn);
    this->arrow->setMarginLeft(this->spec.arrowGap);
    this->addView(this->arrow);
}

ControlDropdown::~ControlDropdown()
{
    this->link->control = nullptr;
}

void ControlDropdown::setLabel(Label* label)
{
    this->label = label;
    label->setMargins(0, 0, this->kit == ControlKit::FLUENT ? WINUI_RISE : 0, 0);
    label->setHorizontalAlign(HorizontalAlign::LEFT);
    label->setMaxWidth(this->spec.rowHeight > 0 ? View::AUTO : LONGEST_VALUE);
    label->setGrow(1);
    label->setShrink(1);
    label->setSingleLine(true);
    label->setThemeColor("textColor", "aurore/text");
    if (this->spec.labelTop <= 0)
    {
        this->addView(label, 0);
        return;
    }
    label->setGrow(0);
    label->setMinHeight(this->spec.valueLine);
    this->lines = new Box(Axis::COLUMN);
    this->lines->setAlignItems(AlignItems::STRETCH);
    this->lines->setWidth(0);
    this->lines->setGrow(1);
    this->lines->setPadding(this->spec.labelTop, 0, this->spec.boxHeight - this->spec.labelTop - this->spec.labelLine - this->spec.valueLine, 0);
    this->lines->addView(label);
    this->addView(this->lines, 0);
}

void ControlDropdown::setTitle(Label* title)
{
    if (!this->lines)
        return;
    this->title = title;
    title->setMargins(0, 0, 0, 0);
    title->setGrow(0);
    title->setSingleLine(true);
    title->setFontSize(this->spec.labelSize);
    title->setMinHeight(this->spec.labelLine);
    title->setThemeColor("textColor", ""); // draw() colours it
    this->lines->addView(title, 0);
}

void ControlDropdown::releaseLabels()
{
    Box* from = this->lines ? this->lines : this;
    if (this->title)
    {
        from->removeView(this->title, false);
        this->title->setMinHeight(View::AUTO);
    }
    if (this->label)
    {
        from->removeView(this->label, false);
        this->label->setMinHeight(View::AUTO);
    }
    this->title = this->label = nullptr;
}

void ControlDropdown::setOwner(View* owner)
{
    this->owner = owner;
    if (owner)
        owner->setTracksPointer(true);
}

Rect ControlDropdown::getAnchor()
{
    return this->spec.tail > 0 ? this->arrow->getFrame() : this->getFrame();
}

void ControlDropdown::open(const std::string& title, const std::vector<std::string>& values, int selected, Event<int>::Callback chosen, Event<int>::Callback dismissed)
{
    if (this->link->open || values.empty())
        return;
    const float size = this->label ? this->label->getFontSize() : Application::getStyle()["aurore/dropdown/listItemTextSize"];
    auto* list       = new DropdownList(this->kit, title, values, size, selected, this->link, std::move(chosen), std::move(dismissed));
    Application::pushActivity(new Activity(list), TransitionAnimation::FADE);
}

void ControlDropdown::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const ControlColors c   = ControlColors::of(this->kit, ctx);
    const MotionSpec motion = markStateMotion(this->kit);
    const float ms          = Motion::scaled(motion.duration);
    const bool open         = this->link->open;
    const bool held         = this->owner && this->owner->hasStyleState(StyleState::PRESSED);
    const bool over         = this->owner && this->owner->hasStyleState(StyleState::HOVER);
    const NVGcolor button   = ctx->theme["aurore/button/default_enabled_background"];
    const Rect at           = this->arrow->getFrame();
    const float cx = at.getMidX(), cy = at.getMidY();

    if (this->kit == ControlKit::FLUENT)
    {
        this->hover.to(over ? 1.0f : 0.0f, ms, motion.curve);
        this->press.to(held ? 1.0f : 0.0f, ms, motion.curve);
        const float press = this->press.get(), quiet = quietInk(c);
        markFluentButton(vg, x, y, width, height, this->spec.boxRadius, c.dark, button, this->hover.get(), press, true, this->getAlpha());
        if (this->label)
            this->label->setAlpha(markMix(1.0f, quiet, press) * this->link->content);
        if (this->arrowDrawn)
            drawAngle(vg, cx, cy, 5, 2.5f, 1, NVG_ROUND, this->a(markFade(c.text, quiet)));
        else
            this->arrow->setAlpha(quiet);
    }
    else if (this->kit == ControlKit::BREEZE)
    {
        // The focus is on its cell: the box shows it, as Breeze's does
        const bool focused = this->owner && this->owner->isFocused() && Application::getInputType() != InputType::TOUCH;
        this->hover.to(open || held || over || focused ? 1.0f : 0.0f, ms, motion.curve);
        this->press.to(open || held ? 1.0f : 0.0f, ms, motion.curve);
        markBreezeButton(vg, x, y, width, height, this->spec.boxRadius, button, button, markMixColor(button, c.text, 0.2f), c.fill, this->hover.get(), this->press.get(), true, this->getAlpha());
        drawAngle(vg, cx, cy, 4.5f, 2.25f, 1, NVG_BUTT, this->a(c.text));
    }
    else if (this->kit == ControlKit::MATERIAL)
    {
        // TextFieldDefaults: the line, its label and what they become with the focus, which its open
        // list has too. TrailingIcon turns the arrow at once
        static const MotionSpec spatial = parseMotionSpec("spring(1400, 0.9)").value();
        static const MotionSpec effects = parseMotionSpec("spring(3800, 1)").value();
        const bool focused              = open || (this->owner && this->owner->isFocused() && Application::getInputType() != InputType::TOUCH);
        this->press.to(focused ? 1.0f : 0.0f, Motion::scaled(effects.duration), effects.curve);
        this->line.to(focused ? 2.0f : 1.0f, Motion::scaled(spatial.duration), spatial.curve);
        const float lit = markClamp(this->press.get()), thick = std::max(0.0f, this->line.get());
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x, y, width, height, this->spec.boxRadius, this->spec.boxRadius, 0, 0);
        nvgFillColor(vg, this->a(c.highest));
        nvgFill(vg);
        markFillRect(vg, x, y + height - thick, width, thick, 0, this->a(markMixColor(c.mutedInk, c.fill, lit)));
        if (this->title)
        {
            const NVGcolor now = this->title->getTextColor(), ink = markMixColor(c.mutedInk, c.fill, lit);
            if (now.r != ink.r || now.g != ink.g || now.b != ink.b || now.a != ink.a)
                this->title->setTextColor(ink);
        }
        // Icons.Filled.ArrowDropDown, 10 by 5 a little under the middle
        const float half = this->spec.arrow * 5 / 24, middle = this->spec.arrow / 24 / 2, way = open ? -1.0f : 1.0f;
        nvgBeginPath(vg);
        nvgMoveTo(vg, cx - half, cy + way * (middle - half / 2));
        nvgLineTo(vg, cx, cy + way * (middle + half / 2));
        nvgLineTo(vg, cx + half, cy + way * (middle - half / 2));
        nvgClosePath(vg);
        nvgFillColor(vg, this->a(c.mutedInk));
        nvgFill(vg);
    }
    else if (this->arrowDrawn)
        drawAngle(vg, cx, cy, 4, 2, 2, NVG_ROUND, this->a(c.text));

    Box::draw(vg, x, y, width, height, style, ctx);
}

// DropdownItem

DropdownItem::DropdownItem(ControlKit kit, const std::string& text, float fontSize, bool chosen)
    : Box(Axis::ROW)
    , kit(kit)
    , spec(*dropdownSpec(kit))
    , chosen(chosen)
{
    this->setFocusable(true);
    this->setAlignItems(AlignItems::CENTER);
    this->setPaddingLeft(this->spec.itemPadding);
    this->setPaddingRight(this->spec.itemPadding);
    this->setCornerRadius(this->spec.itemRadius);
    this->setHighlightCornerRadius(this->spec.itemRadius);
    this->setHideClickAnimation(true);
    this->setTracksPointer(true);
    // WinUI's and Material's have a ring; the others light their line
    this->setHideHighlightBackground(true);
    this->setHideHighlight(kit != ControlKit::FLUENT && kit != ControlKit::MATERIAL);

    this->label = new Label();
    this->label->setText(text);
    this->label->setFontSize(fontSize);
    this->label->setSingleLine(kit != ControlKit::MATERIAL); // two of its lines fit
    this->label->setShrink(1);
    if (kit == ControlKit::FLUENT)
        this->label->setMarginBottom(WINUI_RISE);
    if (kit == ControlKit::MATERIAL)
        this->layer.follow(this);
    this->addView(this->label);

    if (this->spec.check > 0 && chosen)
    {
        this->check = dropdownIcon(kit, "check", this->spec.check, &this->checkDrawn);
        this->check->setMarginLeft(this->spec.checkGap);
        this->addView(this->check);
    }
    this->pill.set(1);
    this->addGestureRecognizer(new TapGestureRecognizer(this));
}

void DropdownItem::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    const ControlColors c = ControlColors::of(this->kit, ctx);
    const bool pressed    = this->hasStyleState(StyleState::PRESSED);
    const bool hovered    = this->hasStyleState(StyleState::HOVER);
    const float radius    = this->spec.itemRadius;

    if (this->kit == ControlKit::FLUENT)
    {
        // ComboBoxItem: the chosen line has the fill a hovered one takes, and the other way round
        const NVGcolor secondary = c.dark ? nvgRGBA(255, 255, 255, 0x0f) : nvgRGBA(0, 0, 0, 0x09);
        const NVGcolor tertiary  = c.dark ? nvgRGBA(255, 255, 255, 0x0a) : nvgRGBA(0, 0, 0, 0x06);
        if (this->chosen || hovered || pressed)
            markFillRect(vg, x, y, width, height, radius, this->a(this->chosen ? (hovered && !pressed ? tertiary : secondary) : pressed ? tertiary
                                                                                                                                        : secondary));
        this->label->setAlpha(pressed ? quietInk(c) : 1.0f);
        if (this->chosen)
        {
            this->pill.to(pressed ? this->spec.pillPressed : 1.0f, Motion::scaled(167), MotionCurve::fromBezier(0, 0, 0, 1));
            const float tall = this->spec.pill * this->pill.get();
            markFillRect(vg, x, y + (height - tall) / 2, this->spec.pillWidth, tall, this->spec.pillWidth / 2, this->a(c.fill));
        }
    }
    else if (this->kit == ControlKit::ADWAITA)
    {
        // $menu_hover_color and $menu_active_color, without a transition (_menus.scss)
        const bool focused = this->isFocused() && Application::getInputType() == InputType::GAMEPAD;
        if (pressed || hovered || focused)
            markFillRect(vg, x, y, width, height, radius, this->a(markFade(c.text, pressed ? 0.19f : 0.1f)));
        if (this->checkDrawn)
        {
            const Rect at             = this->check->getFrame();
            const MarkPoint points[3] = { { 3, 8.5f }, { 6.5f, 12 }, { 13.5f, 4.5f } };
            markCheck(vg, at.getMinX(), at.getMinY(), points, 1, 2, NVG_ROUND, this->a(c.text));
        }
    }
    else if (this->kit == ControlKit::MATERIAL)
    {
        // Compose marks no line; Material Components' own lists fill the chosen one (simpleItemSelectedColor)
        if (this->chosen)
            markFillRect(vg, x, y, width, height, radius, this->a(c.container));
        const NVGcolor ink = this->chosen ? c.onContainer : c.text;
        if (this->chosen && !this->inkOn)
        {
            this->inkOn = true;
            this->label->setThemeColor("textColor", "aurore/button/default_enabled_text");
        }
        this->layer.draw(vg, this, x, y, width, height, radius, ink, true);
    }
    else
    {
        // Breeze's highlight, a third of the accent in its outline; the whole of it pressed
        if (pressed || this->current)
        {
            markFillRect(vg, x, y, width, height, radius, this->a(markFade(c.fill, pressed ? 1.0f : 0.3f)));
            markStrokeRect(vg, x, y, width, height, radius, 1, this->a(c.fill));
        }
        if (pressed != this->inkOn)
        {
            this->inkOn = pressed;
            if (pressed)
                this->label->setTextColor(breezeHighlightedInk());
            else
                this->label->setThemeColor("textColor", "aurore/text");
        }
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// DropdownList

DropdownList::DropdownList(ControlKit kit, const std::string& title, const std::vector<std::string>& values, float fontSize, int selected,
    std::shared_ptr<DropdownLink> link, Event<int>::Callback chosen, Event<int>::Callback dismissed)
    : Box(Axis::COLUMN)
    , kit(kit)
    , spec(*dropdownSpec(kit))
    , title(title)
    , link(std::move(link))
    , chosen(std::move(chosen))
    , dismissed(std::move(dismissed))
    , selected(std::clamp(selected, 0, std::max(0, (int)values.size() - 1)))
    , current(this->selected)
{
    this->link->open = true;

    // Outside the list: a touch or a click closes it
    this->addGestureRecognizer(new TapGestureRecognizer(this, [this]()
        { this->close(-1); }, TapGestureConfig(false, SOUND_NONE, SOUND_NONE, SOUND_BACK)));
    this->registerAction("hints/back"_i18n, BUTTON_B, [this](View*)
        {
        // The search first, as GtkSearchEntry's
        if (this->filtering)
        {
            this->search.reset();
            this->filter();
        }
        else
            this->close(-1);
        return true; }, false, false, SOUND_BACK);

    // A finger's lines are higher: WinUI's, opened by a touch
    const bool finger = Application::getInputType() == InputType::TOUCH && !Application::isDrawCursor();
    const float grown = TEXT_LINE * std::max(0.0f, Application::getTextScale() - 1.0f);
    this->itemHeight  = (finger ? this->spec.touchHeight : this->spec.itemHeight) + grown;

    this->frame = new ScrollingFrame();
    this->frame->setPositionType(PositionType::ABSOLUTE);
    // Between two lines is not outside
    this->frame->addGestureRecognizer(new TapGestureRecognizer([](TapGestureStatus, Sound*) {}));
    auto* lines = new Box(Axis::COLUMN);
    lines->setAlignItems(AlignItems::STRETCH);
    const float border = this->spec.border, sides = this->spec.itemMargin - border;
    lines->setPadding(this->spec.top - border, sides, this->spec.bottom - border, sides);
    lines->setGap(this->spec.itemGap);
    for (int i = 0; i < (int)values.size(); i++)
    {
        auto* item = new DropdownItem(kit, values[i], fontSize, i == this->selected);
        item->setHeight(this->itemHeight);
        item->setShrink(0);
        item->registerClickAction([this, i](View*)
            {
            if (this->items[i]->getVisibility() == Visibility::VISIBLE) // left out by the search otherwise
                this->close(i);
            return true; });
        // Each line keeps the room of the mark
        const float mark = this->spec.check > 0 ? this->spec.check + this->spec.checkGap : 0.0f;
        this->widest     = std::max(this->widest, markTextWidth(item->getLabel()) + mark + this->spec.itemPadding * 2);
        this->items.push_back(item);
        lines->addView(item);
    }
    this->frame->setContentView(lines);
    this->addView(this->frame);
    this->place();
}

DropdownList::~DropdownList()
{
    this->link->open    = false;
    this->link->content = 1.0f;
}

void DropdownList::place()
{
    this->window = Size(Application::contentWidth, Application::contentHeight);
    if (this->link->control)
        this->anchor = this->link->control->getAnchor();
    // The lines a search leaves, under its field
    int count = 0, line = 0;
    for (int i = 0; i < (int)this->items.size(); i++)
    {
        if (i == this->selected)
            line = count;
        count += this->items[i]->getVisibility() == Visibility::VISIBLE;
    }
    DropdownSpec spec = this->spec;
    const float field = this->filtering ? fieldSpec(ControlKit::ADWAITA).height + SEARCH_MARGIN * 2 : 0.0f;
    spec.top += field;
    this->fit          = placeDropdown(spec, { this->anchor.getMinX(), this->anchor.getMinY(), this->anchor.getWidth(), this->anchor.getHeight(), this->window.width, this->window.height },
                 this->widest, std::max(count, 1), this->filtering ? 0 : line, this->itemHeight);
    const float border = this->spec.border;
    this->frame->setPositionLeft(this->fit.x + border);
    this->frame->setPositionTop(this->fit.y + border + field);
    this->frame->setDimensions(this->fit.width - border * 2, this->fit.height - border * 2 - field);
    this->frame->setContentOffsetY(this->fit.scroll, false);
    if (Logger::isEnabled(LogLevel::LOG_VERBOSE))
        Logger::verbose("Drop-down list: {} lines, {}x{} at {},{}, scrolled by {}", this->items.size(), this->fit.width, this->fit.height, this->fit.x, this->fit.y, this->fit.scroll);
}

View* DropdownList::getDefaultFocus()
{
    if (this->items.empty())
        return nullptr;
    if (this->items[this->selected]->getVisibility() == Visibility::VISIBLE)
        return this->items[this->selected];
    for (DropdownItem* item : this->items)
        if (item->getVisibility() == Visibility::VISIBLE)
            return item;
    return nullptr;
}

bool DropdownList::takesTyping()
{
    return !this->closing && Application::getTypeAhead(true).mode != TypeAheadSpec::Mode::NONE;
}

bool DropdownList::isTyping()
{
    return this->search.isActive(Application::getTypeAhead(true), getCPUTimeUsec() / 1000);
}

bool DropdownList::typed(const std::string& character)
{
    TypeAheadSpec spec = Application::getTypeAhead(true);
    if (spec.mode == TypeAheadSpec::Mode::FIELD) // here it has its own
        spec.mode = TypeAheadSpec::Mode::FILTER;
    const auto textAt = [this](int i)
    { return this->items[i]->getLabel()->getFullText(); };
    const int64_t now = getCPUTimeUsec() / 1000;
    const int count   = (int)this->items.size();
    const auto focus  = std::find(this->items.begin(), this->items.end(), Application::getCurrentFocus());
    const int current = focus == this->items.end() ? this->current : (int)(focus - this->items.begin());
    const int line    = character == "\b" ? this->search.erase(spec, now, count, textAt) : this->search.type(spec, character, now, count, current, textAt);
    Logger::debug("Drop-down list: {} byte(s) typed, line {} of {}", this->search.getText().size(), line, count);
    if (spec.mode == TypeAheadSpec::Mode::FILTER)
    {
        if (this->search.getText().empty() && !this->filtering)
            return false;
        View* before = Application::getCurrentFocus();
        this->filter();
        return Application::getCurrentFocus() != before;
    }
    if (line < 0)
        return false;
    Application::giveFocus(this->items[line]);
    return true;
}

// GtkDropDown's search (enable-search): only the lines that start with the text stay
void DropdownList::filter()
{
    const std::string typed = foldForTypeAhead(this->search.getText());
    this->filtering         = !typed.empty();
    for (DropdownItem* item : this->items)
        item->setVisibility(foldForTypeAhead(item->getLabel()->getFullText()).starts_with(typed) ? Visibility::VISIBLE : Visibility::GONE);
    this->place();
    // The first line left, or the chosen one again once all are back
    View* first = this->filtering ? nullptr : this->getDefaultFocus();
    for (size_t i = 0; i < this->items.size() && !first; i++)
        if (this->items[i]->getVisibility() == Visibility::VISIBLE)
            first = this->items[i];
    if (first)
        Application::giveFocus(first);
    Application::requestRedraw();
}

float DropdownList::getShowAnimationDuration(TransitionAnimation)
{
    return Application::getReduceMotion() ? 0.0f : std::max(this->spec.open, this->spec.close);
}

void DropdownList::run(float ms, std::function<void(bool)> then)
{
    this->moving = true;
    this->clock.stop();
    this->clock.reset(0.0f);
    this->clock.addStep(ms, (int32_t)std::lround(Motion::scaled(ms)), EasingFunction::linear);
    this->clock.setEndCallback([this, then](bool finished)
        {
        this->moving = false;
        then(finished); });
    this->clock.start();
}

void DropdownList::show(std::function<void(void)> cb, bool animate, float)
{
    const bool moves = animate && this->isHidden() && this->spec.open > 0 && Motion::scaled(this->spec.open) >= 1;
    if (!moves)
    {
        Box::show(cb, false, 0);
        return;
    }
    Box::show([]() {}, false, 0);
    this->run(this->spec.open, [cb](bool)
        {
        if (cb)
            cb(); });
}

void DropdownList::hide(std::function<void(void)> cb, bool animated, float)
{
    const bool moves = animated && !this->isHidden() && this->spec.close > 0 && Motion::scaled(this->spec.close) >= 1;
    if (!moves)
    {
        Box::hide(cb, false, 0);
        return;
    }
    this->closing = true;
    this->run(this->spec.close, [this, cb](bool finished)
        {
        if (finished)
            Box::hide(cb, false, 0); });
}

void DropdownList::close(int index)
{
    if (this->closing)
        return;
    this->closing = true;
    if (index >= 0 && this->chosen)
        this->chosen(index);
    const bool left = Application::popActivity(TransitionAnimation::FADE, [dismissed = this->dismissed, index]()
        {
        if (index >= 0 && dismissed)
            dismissed(index); });
    if (!left) // the app keeps it
        this->closing = false;
}

void DropdownList::drawSurface(NVGcontext* vg, FrameContext* ctx)
{
    const bool dark        = ControlColors::of(this->kit, ctx).dark;
    const NVGcolor surface = ctx->theme[this->kit == ControlKit::MATERIAL ? "aurore/highlight/background" : "aurore/background"]; // surfaceContainer
    const float x = this->fit.x, y = this->fit.y, w = this->fit.width, h = this->fit.height, r = this->spec.radius;

    if (this->kit == ControlKit::BREEZE)
    {
        // The popup of qqc2-desktop-style's ComboBox, a Kirigami ShadowedRectangle: its size of 8 is
        // half under the edge, a blur of 4 here
        static const ElevationSpec SHADOW = { .shadows = { { 0, 2, 4, 0, { 0.3f, 0.3f } } }, .tone = {}, .material = {}, .scrim = {} };
        const SurfaceShape shape { Rect(x, y, w, h), { r, r, r, r } };
        drawElevationShadows(vg, SHADOW, dark, shape, nvgRGB(0, 0, 0), this->getAlpha());
        markFillRect(vg, x, y, w, h, r, this->a(surface));
        markStrokeRect(vg, x, y, w, h, r, this->spec.border, this->a(ctx->theme["aurore/dropdown/border"]));
        return;
    }

    // The outline is the first of the menu's shadows, around the shape
    const float inset = this->spec.border;
    const SurfaceShape shape { Rect(x + inset, y + inset, w - inset * 2, h - inset * 2), { r - inset, r - inset, r - inset, r - inset } };
    const ElevationSpec* menu = Elevation::spec(ElevationRole::MENU);
    static const ElevationSpec PLAIN {};
    if (menu)
        drawElevationShadows(vg, *menu, dark, shape, ctx->theme["aurore/shadow"], this->getAlpha());
    else // a profile that lifts nothing
        markStrokeRect(vg, x, y, w, h, r, 1, this->a(ctx->theme["aurore/dropdown/border"]));

    drawElevatedBackground(vg, menu ? *menu : PLAIN, dark, shape, surface, this->getAlpha(), Application::getWindowMaterial() == WindowMaterial::NONE);

    if (this->spec.tail <= 0)
        return;
    // GtkPopover's arrow: as high as half of its base, over the edge it leaves from
    const float tail = this->spec.tail, tipX = std::clamp(this->anchor.getMidX(), x + r + tail, x + w - r - tail);
    const float edge = this->fit.above ? y + h : y, out = this->fit.above ? 1.0f : -1.0f;
    if (menu && !menu->shadows.empty() && menu->shadows.front().blur <= 0)
    {
        NVGcolor line = ctx->theme["aurore/shadow"];
        line.a *= menu->shadows.front().opacity[dark];
        nvgBeginPath(vg);
        nvgMoveTo(vg, tipX - tail - 0.5f, edge + out * 0.5f);
        nvgLineTo(vg, tipX, edge + out * (tail + 0.7f));
        nvgLineTo(vg, tipX + tail + 0.5f, edge + out * 0.5f);
        nvgStrokeWidth(vg, 1);
        nvgStrokeColor(vg, this->a(line));
        nvgStroke(vg);
    }
    nvgBeginPath(vg);
    nvgMoveTo(vg, tipX - tail, edge);
    nvgLineTo(vg, tipX, edge + out * tail);
    nvgLineTo(vg, tipX + tail, edge);
    nvgFillColor(vg, this->a(elevatedColor(menu ? *menu : PLAIN, dark, surface)));
    nvgFill(vg);
}

// Material's DropdownMenuContent: from 80 % of its size, at the edge it shares with the control
// (FastSpatial), its opacity ahead (FastEffects). Returns that opacity.
float DropdownList::grow(NVGcontext* vg, float ms)
{
    static const MotionSpec spatial = parseMotionSpec("spring(1400, 0.9)").value();
    static const MotionSpec effects = parseMotionSpec("spring(3800, 1)").value();
    const auto part                 = [this, ms](const MotionSpec& spring)
    { return this->closing ? 1.0f - spring.progress(ms) : spring.progress(ms); };
    const float scale = markMix(0.8f, 1.0f, part(spatial));
    const float cx = this->fit.x + this->fit.width / 2, cy = this->fit.above ? this->fit.y + this->fit.height : this->fit.y;
    nvgTranslate(vg, cx, cy);
    nvgScale(vg, scale, scale);
    nvgTranslate(vg, -cx, -cy);
    return markClamp(part(effects));
}

void DropdownList::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->window.width != Application::contentWidth || this->window.height != Application::contentHeight)
        this->place();

    if (this->kit == ControlKit::BREEZE)
    {
        // One line is lit, the last the focus or the pointer came to
        View* focus = Application::getCurrentFocus();
        for (int i = 0; i < (int)this->items.size(); i++)
            if (this->items[i]->hasStyleState(StyleState::HOVER) || (focus == this->items[i] && focus != this->lastFocus))
                this->current = i;
        this->lastFocus = focus;
        for (int i = 0; i < (int)this->items.size(); i++)
            this->items[i]->setCurrent(i == this->current);
    }

    const float ms = this->moving ? this->clock.getValue() : this->closing ? this->spec.close
                                                                           : this->spec.open;
    nvgSave(vg);
    float shown = 1.0f;
    if (this->kit == ControlKit::FLUENT)
    {
        // SplitOpenThemeAnimation and SplitCloseThemeAnimation (ThemeAnimations.cpp)
        const float middle = this->anchor.getMidY();
        if (this->moving)
        {
            const float part = this->fit.height * dropdownReveal(ms, !this->closing, (middle - this->fit.y - this->fit.height / 2) / this->fit.height);
            nvgIntersectScissor(vg, 0, middle - part / 2, width, part);
        }
        const float last = this->spec.close - WINUI_FADE, gone = markClamp((ms - last) / WINUI_FADE);
        if (this->closing && this->moving)
            shown = 1.0f - gone;
        this->link->content = this->closing ? gone : 1.0f - 0.5f * markClamp(ms / WINUI_FADE);
    }
    else if (this->kit == ControlKit::MATERIAL)
    {
        if (this->moving)
            shown = this->grow(vg, ms);
        // The focus is drawn over the window, at the line's place once the list has grown
        for (DropdownItem* item : this->items)
            item->setHideHighlight(this->moving);
    }
    else if (this->kit == ControlKit::BREEZE && this->moving)
    {
        const float part = MotionCurve(EasingFunction::quadraticInOut).at(markClamp(ms / (this->closing ? this->spec.close : this->spec.open)));
        shown            = this->closing ? 1.0f - part : part;
    }
    if (this->alpha.getValue() != shown && !this->isHidden())
        this->alpha = std::max(shown, 0.001f); // at 0 it would not be drawn again

    this->drawSurface(vg, ctx);
    if (this->filtering)
        markSearchEntry(vg, this->fit.x + SEARCH_MARGIN, this->fit.y + SEARCH_MARGIN, this->fit.width - SEARCH_MARGIN * 2, this->search.getText(), true,
            ControlColors::of(this->kit, ctx), this->getAlpha());
    Box::draw(vg, x, y, width, height, style, ctx);
    nvgRestore(vg);
}

} // namespace aurore
