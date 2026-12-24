// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <aurore/core/application.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/elevated_surface.hpp>
#include <aurore/views/recycler.hpp>

#include "control_paint.hpp"

namespace aurore
{

RecyclerCell::RecyclerCell()
{
    this->setLineBottom(1);
    this->showSeparator(true);

    setHeight(Application::getStyle()["aurore/dropdown/listItemHeight"]);

    this->registerClickAction([this](View* view)
        {
        RecyclerFrame* recycler = dynamic_cast<RecyclerFrame*>(getParent()->getParent());
        if (recycler)
            recycler->getDataSource()->didSelectRowAt(recycler, indexPath);
        return true; });

    subscription = Application::getGlobalInputTypeChangeEvent()->subscribe([this](InputType type)
        {
        bool isTouch = type == InputType::TOUCH;
        this->showSeparator(isTouch || !this->focused); });

    this->addGestureRecognizer(new TapGestureRecognizer(this));
}

RecyclerCell::~RecyclerCell()
{
    Application::getGlobalInputTypeChangeEvent()->unsubscribe(subscription);
}

RecyclerCell* RecyclerCell::create()
{
    return new RecyclerCell();
}

void RecyclerCell::setIndexPath(IndexPath value)
{
    indexPath = value;

    if (!this->row)
        this->setLineTop(value.row == 0 ? 1 : 0);
}

void RecyclerCell::dressAsRow(bool radio)
{
    this->radio = radio;
    this->row   = listSpec(parseControlKit(Application::getVariant("list")), this->recycled);
    if (this->row)
        this->applyRow();
}

void RecyclerCell::setRecycled()
{
    this->recycled = true;
    if (this->row)
        this->dressAsRow(this->radio);
}

void RecyclerCell::applyRow()
{
    const ListSpec& spec = *this->row;
    // A line of a RecyclerFrame has no margins: it holds the line under it
    const float line = this->recycled && spec.joined ? spec.gap : 0.0f;
    this->setHeight((this->radio ? spec.radioHeight : spec.rowHeight) + line);
    this->setPadding(0, spec.padding, line, spec.padding);
    if (spec.radiusActive > 0.0f && !this->layer)
    {
        this->layer = std::make_unique<StateLayer>();
        this->layer->follow(this);
        this->corner.set(spec.radius);
    }
    this->setMarginBottom(this->recycled ? 0.0f : spec.gap);
    this->setLineTop(0);
    this->setLineBottom(0);
    this->setHighlightCornerRadius(spec.radius);
    this->setHighlightPadding(spec.joined ? 1.0f : 0.0f); // libadwaita's ring is astride the edge
    this->setHideHighlightBackground(true);
    this->setHideHighlight(spec.focus > 0.0f);
    this->setHideClickAnimation(true);
    this->setTracksPointer(true);
    if (this->growsWithText)
        this->growWithText();
    this->onRowForm();
}

void RecyclerCell::setRowHeight(float height)
{
    if (!this->row)
        return;
    height += this->recycled && this->row->joined ? this->row->gap : 0.0f;
    if (const YGValue now = YGNodeStyleGetHeight(this->getYGNode()); now.unit == YGUnitPoint && now.value == height)
        return;
    this->setHeight(height);
    if (this->growsWithText)
        this->growWithText();
}

void RecyclerCell::setPlainRow()
{
    if (!this->row)
        return;
    const YGValue under = YGNodeStyleGetMargin(this->getYGNode(), YGEdgeBottom);
    if (!this->recycled && under.unit == YGUnitPoint && under.value == this->row->gap)
        this->setMarginBottom(0); // else the app's
    this->row          = nullptr;
    Style style        = Application::getStyle();
    const float indent = style["aurore/listitem/descriptionIndent"], side = this->radio ? 0.0f : indent;
    this->setHeight(style["aurore/sidebar/item_height"]);
    this->setPadding(12.5f, side, 12.5f, side);
    this->setLineBottom(1);
    this->setHighlightCornerRadius(style["aurore/highlight/corner_radius"]);
    this->setHighlightSquareCorners({});
    this->setHighlightPadding(0);
    this->setHideHighlightBackground(false);
    this->setHideHighlight(false);
    this->setHideClickAnimation(false);
    this->setTracksPointer(false);
    if (this->growsWithText)
        this->growWithText();
    this->onRowForm();
}

RecyclerCell* RecyclerCell::joinedRow(int step)
{
    Box* parent = this->getParent();
    if (!this->row || !this->row->joined || !parent)
        return nullptr;
    const auto& children = parent->getChildren();
    if (this->recycled)
    {
        // In no order there: found by their place in the data
        for (View* child : children)
            if (auto* cell = static_cast<RecyclerCell*>(child); cell->indexPath.section == this->indexPath.section && cell->indexPath.row == this->indexPath.row + step && cell->indexPath.row >= 0)
                return cell->row ? cell : nullptr;
        return nullptr;
    }
    auto at = std::find(children.begin(), children.end(), this);
    while (at != children.end() && (step > 0 || at != children.begin()))
    {
        at += step;
        if (at == children.end())
            return nullptr;
        if ((*at)->getVisibility() == Visibility::GONE)
            continue;
        auto* cell = dynamic_cast<RecyclerCell*>(*at);
        if (!cell || !cell->row || cell->getBackground() != ViewBackground::NONE)
            return nullptr;
        // Side by side, or set apart by the app: another card
        RecyclerCell *above = step > 0 ? this : cell, *under = step > 0 ? cell : this;
        const bool touches = std::fabs(under->getY() - above->getY() - above->getHeight() - this->row->gap) < 0.6f && std::fabs(under->getX() - above->getX()) < 0.6f;
        return touches ? cell : nullptr;
    }
    return nullptr;
}

void RecyclerCell::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    // A background the app gave stays the app's
    if (this->row && this->getBackground() == ViewBackground::NONE)
    {
        if (this->row->joined)
            this->drawJoinedRow(vg, x, y, width, height, ctx);
        else if (this->layer && this->row->radiusActive > 0.0f)
            this->drawMaterialRow(vg, x, y, width, height, ctx);
        else
            this->drawFluentRow(vg, x, y, width, height, ctx);
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// A part of the card its neighbours are on too: libadwaita's .boxed-list
// (_lists.scss, _misc.scss) and Kirigami Addons' FormCard. Each row draws its own
// slice, as those out of sight are not drawn.
void RecyclerCell::drawJoinedRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const ListSpec& spec  = *this->row;
    const bool breeze     = spec.focus > 0.0f;
    const ControlColors c = ControlColors::of(breeze ? ControlKit::BREEZE : ControlKit::ADWAITA, ctx);
    RecyclerCell* under   = this->joinedRow(1);
    // The rows of a RecyclerFrame out of sight are not there: the data says
    bool first = !this->joinedRow(-1), last = !under;
    if (this->recycled)
    {
        height -= spec.gap;
        first               = this->indexPath.row <= 0;
        RecyclerFrame* list = this->getParent() ? dynamic_cast<RecyclerFrame*>(this->getParent()->getParent()) : nullptr;
        if (list && list->getDataSource())
            last = this->indexPath.row + 1 >= list->getDataSource()->numberOfRows(list, (int)this->indexPath.section);
    }

    const RowState look = this->getRowState();
    const bool live     = this->isFocusable() && look != RowState::HIDDEN;
    const bool hovered = live && (look == RowState::LIT || this->hasStyleState(StyleState::HOVER)), pressed = live && this->hasStyleState(StyleState::PRESSED);
    const bool focused = live && this->isFocused() && Application::getInputType() != InputType::TOUCH;
    const float share  = pressed ? spec.pressed : focused && spec.focus > 0.0f ? spec.focus
         : hovered                                                             ? spec.hover
                                                                               : 0.0f;
    this->wash.to(share, Motion::scaled(spec.fade), breeze ? MotionCurve(EasingFunction::linear) : markStateMotion(ControlKit::ADWAITA).curve);
    this->busy.to(breeze && share > 0.0f ? 1.0f : 0.0f, Motion::scaled(200), EasingFunction::quadraticInOut);

    this->setHighlightSquareCorners({ !first, !first, !last, !last });

    // The card goes on over and under the slice where it has other rows
    static constexpr float BEYOND = 60.0f;
    const float top = first ? y : y - BEYOND, bottom = last ? y + height : y + height + spec.gap + BEYOND;
    const float upper = first ? spec.radius : 0.0f, lower = last ? spec.radius : 0.0f;
    nvgSave(vg);
    nvgIntersectScissor(vg, x - BEYOND, first ? top - BEYOND : y, width + BEYOND * 2, (last ? bottom + BEYOND : y + height + spec.gap) - (first ? top - BEYOND : y));

    static const ElevationSpec CARD_SHADOW = { .shadows = { { 0, 1, 3, 1, { 0.07f, 0.07f } }, { 0, 2, 6, 2, { 0.03f, 0.03f } } }, .tone = {}, .material = {}, .scrim = {} };
    const SurfaceShape card { Rect(x - spec.border, top - spec.border, width + spec.border * 2, bottom - top + spec.border * 2), { upper, upper, lower, lower } };
    if (!breeze)
    {
        drawElevationShadows(vg, CARD_SHADOW, c.dark, card, nvgRGB(0, 0, 6), this->getAlpha());
        // The first of them is a line of 1
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x - 0.5f, top - 0.5f, width + 1, bottom - top + 1, upper > 0.0f ? upper + 0.5f : 0.0f, upper > 0.0f ? upper + 0.5f : 0.0f,
            lower > 0.0f ? lower + 0.5f : 0.0f, lower > 0.0f ? lower + 0.5f : 0.0f);
        nvgStrokeWidth(vg, 1);
        nvgStrokeColor(vg, this->a(nvgRGBAf(0, 0, 6 / 255.0f, 0.03f)));
        nvgStroke(vg);
    }
    else
    {
        // Kirigami's ShadowedRectangle: the text's colour at 10 %, over 8 (dark: 4), half of it
        // under the card; a little less as measured on its own render
        const float size = (c.dark ? 4.0f : 8.0f) * 0.9f, reach = size / 2 + 1;
        nvgBeginPath(vg);
        nvgRect(vg, card.box.getMinX() - reach, card.box.getMinY() - reach, card.box.getWidth() + reach * 2, card.box.getHeight() + reach * 2);
        nvgRoundedRectVarying(vg, card.box.getMinX(), card.box.getMinY(), card.box.getWidth(), card.box.getHeight(), upper, upper, lower, lower);
        nvgPathWinding(vg, NVG_HOLE);
        nvgFillPaint(vg, nvgBoxGradient(vg, card.box.getMinX(), card.box.getMinY(), card.box.getWidth(), card.box.getHeight(), spec.radius, size, this->a(markFade(c.text, 0.1f)), this->a(markFade(c.text, 0.0f))));
        nvgFill(vg);
    }
    const auto path = [&](float inset, float from, float to)
    {
        const float r1 = upper > 0.0f ? std::max(0.0f, upper - inset - spec.border) : 0.0f, r2 = lower > 0.0f ? std::max(0.0f, lower - inset - spec.border) : 0.0f;
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x + inset, from + inset, width - inset * 2, to - from - inset * 2, r1, r1, r2, r2);
    };
    path(0, top, bottom);
    nvgFillColor(vg, this->a(ctx->theme["aurore/list/background"]));
    nvgFill(vg);
    if (spec.border > 0.0f)
    {
        path(-spec.border / 2, top, bottom);
        nvgStrokeWidth(vg, spec.border);
        nvgStrokeColor(vg, this->a(ctx->theme["aurore/list/border"]));
        nvgStroke(vg);
    }
    if (const float wash = this->wash.get(); wash > 0.0f)
    {
        path(0, y, y + height);
        nvgFillColor(vg, this->a(markFade(c.text, wash)));
        nvgFill(vg);
    }
    if (!last)
    {
        const float shown = 1.0f - std::max(this->busy.get(), under ? under->busy.get() : 0.0f);
        markFillRect(vg, x + spec.separatorInset, y + height, width - spec.separatorInset * 2, spec.gap, 0, this->a(markFade(ctx->theme["aurore/list/separator"], shown)));
    }
    nvgRestore(vg);
}

// The CommunityToolkit's SettingsCard, or in a RecyclerFrame WinUI's
// ListViewItem, which only has a fill under the pointer
void RecyclerCell::drawFluentRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const ListSpec& spec    = *this->row;
    const bool dark         = ControlColors::of(ControlKit::FLUENT, ctx).dark;
    const MotionSpec motion = markStateMotion(ControlKit::FLUENT);
    const float ms          = Motion::scaled(spec.fade);
    const bool live         = this->isFocusable() && this->getRowState() != RowState::HIDDEN;
    this->hover.to(live && this->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, ms, motion.curve);
    this->press.to(live && this->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f, ms, motion.curve);
    const float hover = this->hover.get(), press = this->press.get();
    this->onRowPressed(press);

    if (spec.border <= 0.0f)
    {
        // SubtleFillColorSecondary and Tertiary; the backplate is 4 and 2 inside
        const NVGcolor over = dark ? nvgRGBA(255, 255, 255, 0x0f) : nvgRGBA(0, 0, 0, 0x09), held = dark ? nvgRGBA(255, 255, 255, 0x0a) : nvgRGBA(0, 0, 0, 0x06);
        markFillRect(vg, x + 4, y + 2, width - 8, height - 4, spec.radius, this->a(press > 0.0f ? held : markFade(over, hover)));
        return;
    }

    const NVGcolor fill = markMixColor(markMixColor(ctx->theme["aurore/list/background"], dark ? nvgRGBA(255, 255, 255, 0x15) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x80), hover),
        dark ? nvgRGBA(255, 255, 255, 0x08) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x4d), press);
    markFillRect(vg, x + 1, y + 1, width - 2, height - 2, spec.radius - 1, this->a(fill));

    // CardStrokeColorDefault; ControlElevationBorder under the pointer, darker (on dark:
    // lighter) over 3 px of the edge the light catches; ControlStrokeColorDefault pressed
    const NVGcolor rest = ctx->theme["aurore/list/border"], sides = dark ? nvgRGBA(255, 255, 255, 0x12) : nvgRGBA(0, 0, 0, 0x0f);
    const NVGcolor lit  = dark ? nvgRGBA(255, 255, 255, 0x18) : nvgRGBA(0, 0, 0, 0x29);
    const NVGcolor edge = markMixColor(markMixColor(rest, lit, hover), sides, press), around = markMixColor(rest, sides, std::max(hover, press));
    const float from = dark ? y + 1 : y + height - 1, to = dark ? y + 3 : y + height - 3;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.5f, y + 0.5f, width - 1, height - 1, spec.radius - 0.5f);
    nvgStrokePaint(vg, nvgLinearGradient(vg, 0, from, 0, to, this->a(edge), this->a(around)));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);
}

// Material 3's ListItem: on the page's own colour, the hover and the ripple over the
// whole row, whose corners open under the pointer and further pressed or focused
void RecyclerCell::drawMaterialRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const ListSpec& spec    = *this->row;
    const MotionSpec motion = markStateMotion(ControlKit::MATERIAL);
    const bool live         = this->isFocusable() && this->getRowState() != RowState::HIDDEN;
    const bool focused      = this->isFocused() && Application::getInputType() != InputType::TOUCH;
    const bool active       = focused || (live && this->hasStyleState(StyleState::PRESSED));
    const bool hovered      = live && this->hasStyleState(StyleState::HOVER);
    this->corner.to(active ? spec.radiusActive : hovered ? spec.radiusHover
                                                         : spec.radius,
        Motion::scaled(motion.duration), motion.curve);
    const float radius = std::max(0.0f, this->corner.get());
    this->setHighlightCornerRadius(radius);
    this->layer->draw(vg, this, x, y, width, height, radius, ctx->theme["aurore/text"], live);
}

void RecyclerCell::onFocusGained()
{
    // Called when a child of ours gets focused, in that case it's the Image

    Box::onFocusGained();

    this->showSeparator(Application::getInputType() == InputType::TOUCH);
}

// The separator lines, hidden under the focus highlight
void RecyclerCell::growWithText()
{
    this->growsWithText = true;
    YGValue height      = YGNodeStyleGetHeight(this->getYGNode());
    this->grownFrom     = height.unit == YGUnitPoint ? height.value : 0.0f;
    float scale         = Application::getTextScale();
    if (height.unit == YGUnitPoint && scale > 1.0f)
    {
        YGNodeStyleSetMinHeight(this->getYGNode(), height.value * scale);
        this->grown = true;
    }
    else if (this->grown)
    {
        YGNodeStyleSetMinHeight(this->getYGNode(), YGUndefined);
        this->grown = false;
    }
}

void RecyclerCell::onTextScaleChanged()
{
    Box::onTextScaleChanged();
    // A height set since (Cadran's rows) is kept, as it is when the screen is
    // opened with that text size
    const YGValue height = YGNodeStyleGetHeight(this->getYGNode());
    if (this->growsWithText && height.unit == YGUnitPoint && height.value == this->grownFrom)
        this->growWithText();
}

void RecyclerCell::showSeparator(bool show)
{
    if (show)
        this->setThemeColor("lineColor", "aurore/sidebar/separator");
    else
    {
        this->setThemeColor("lineColor", "");
        this->setLineColor(TRANSPARENT);
    }
}

void RecyclerCell::onFocusLost()
{
    // Called when a child of ours losts focused, in that case it's the Image

    Box::onFocusLost();
    this->showSeparator(true);
}

RecyclerHeader::RecyclerHeader()
{
    this->header = new Header();
    this->addView(header);
    header->setGrow(1);
    if (listSpec(parseControlKit(Application::getVariant("list"))))
        this->setLineBottom(0); // the title is over the card
}

void RecyclerHeader::setTitle(std::string title)
{
    this->header->setTitle(title);
}

void RecyclerHeader::setSubtitle(std::string subtitle)
{
    this->header->setSubtitle(subtitle);
}

RecyclerHeader* RecyclerHeader::create()
{
    return new RecyclerHeader();
}

RecyclerCell* RecyclerDataSource::cellForHeader(RecyclerFrame* recycler, int section)
{
    RecyclerHeader* header = (RecyclerHeader*)recycler->dequeueReusableCell("aurore::Header");
    std::string title      = this->titleForHeader(recycler, section);
    header->setTitle(title);
    header->setVisibility(title.empty() ? Visibility::GONE : Visibility::VISIBLE);
    header->setHeight(title.empty() ? 0 : View::AUTO);
    return header;
}

float RecyclerDataSource::heightForHeader(RecyclerFrame* recycler, int section)
{
    if (section == 0)
        return 0;
    return 44;
}

RecyclerContentBox::RecyclerContentBox(RecyclerFrame* recycler)
    : Box(Axis::COLUMN)
    , recycler(recycler)
{
}

View* RecyclerContentBox::getNextFocus(FocusDirection direction, View* currentView)
{
    return this->recycler->getNextCellFocus(direction, currentView);
}

View* RecyclerFrame::getNextCellFocus(FocusDirection direction, View* currentView)
{
    void* parentUserData = currentView->getParentUserData();

    // Return nullptr immediately if focus direction mismatches the box axis (clang-format refuses to split it in multiple lines...)
    if ((this->contentBox->getAxis() == Axis::ROW && direction != FocusDirection::LEFT && direction != FocusDirection::RIGHT) || (this->contentBox->getAxis() == Axis::COLUMN && direction != FocusDirection::UP && direction != FocusDirection::DOWN))
    {
        View* next = getParentNavigationDecision(this, nullptr, direction);
        if (!next && hasParent())
            next = getParent()->getNextFocus(direction, this);
        return next;
    }

    // With the field of a search open, the rows that start with its text (GtkTreeView)
    if (this->searchBack != ACTION_NONE && this->contentBox->getAxis() == Axis::COLUMN)
    {
        const std::vector<size_t> rows = this->searchedRows();
        const int next                 = this->search.next(direction == FocusDirection::DOWN ? 1 : -1, (int)rows.size(), this->focusedRow(rows), this->searchedText(rows));
        this->renewSearch();
        return next < 0 ? nullptr : this->showRow(rows[next]);
    }

    // Traverse the children
    size_t offset = 1; // which way we are going in the children list

    if ((this->contentBox->getAxis() == Axis::ROW && direction == FocusDirection::LEFT) || (this->contentBox->getAxis() == Axis::COLUMN && direction == FocusDirection::UP))
    {
        offset = -1;
    }

    size_t currentFocusIndex = *((size_t*)parentUserData) + offset;
    View* currentFocus       = nullptr;

    while (!currentFocus && currentFocusIndex >= 0 && currentFocusIndex < this->cacheIndexPathData.size())
    {
        for (auto it : this->contentBox->getChildren())
        {
            if (*((size_t*)it->getParentUserData()) == currentFocusIndex)
            {
                currentFocus = it->getDefaultFocus();
                break;
            }
        }
        currentFocusIndex += offset;
    }

    currentFocus = getParentNavigationDecision(this, currentFocus, direction);
    if (!currentFocus && hasParent())
        currentFocus = getParent()->getNextFocus(direction, this);
    return currentFocus;
}

RecyclerFrame::RecyclerFrame()
{
    registerCell("aurore::Header", []()
        { return RecyclerHeader::create(); });

    // Padding
    this->registerFloatXMLAttribute("paddingTop", [this](float value)
        { this->setPaddingTop(value); });

    this->registerFloatXMLAttribute("paddingRight", [this](float value)
        { this->setPaddingRight(value); });

    this->registerFloatXMLAttribute("paddingBottom", [this](float value)
        { this->setPaddingBottom(value); });

    this->registerFloatXMLAttribute("paddingLeft", [this](float value)
        { this->setPaddingLeft(value); });

    this->registerFloatXMLAttribute("padding", [this](float value)
        { this->setPadding(value); });

    this->setScrollingBehavior(ScrollingBehavior::CENTERED);

    // Create content box
    this->contentBox = new RecyclerContentBox(this);
    this->setContentView(this->contentBox);
}

RecyclerFrame::~RecyclerFrame()
{
    if (this->dataSource && this->deleteDataSource)
        delete dataSource;

    delete this->keptAside;
    for (auto it : queueMap)
    {
        for (auto item : *it.second)
            delete item;
        delete it.second;
    }
}

void RecyclerFrame::setDataSource(RecyclerDataSource* source, bool deleteDataSource)
{
    if (this->dataSource && this->deleteDataSource)
        delete this->dataSource;

    this->dataSource       = source;
    this->deleteDataSource = deleteDataSource;
    if (layouted)
        reloadData();
}

RecyclerDataSource* RecyclerFrame::getDataSource() const
{
    return this->dataSource;
}

void RecyclerFrame::reloadData()
{
    if (!layouted)
        return;

    // The cells are queued for reuse, not freed: a focus left on one would
    // follow it to whatever row it shows next. It is given back below to the
    // list's selected cell.
    bool focusHere = false;
    for (View* v = Application::getCurrentFocus(); v; v = v->getParent())
        if (v == this->contentBox)
            focusHere = true;

    auto children = this->contentBox->getChildren();
    for (auto const& child : children)
    {
        queueReusableCell((RecyclerCell*)child);
        this->removeCell(child);
    }

    visibleMin = UINT_MAX;
    visibleMax = 0;

    renderedFrame            = Rect();
    renderedFrame.size.width = getWidth();

    setContentOffsetY(0, false);

    if (dataSource)
    {
        cacheCellFrames();
        Rect frame  = getLocalFrame();
        int counter = 0;
        for (int section = 0; section < dataSource->numberOfSections(this); section++)
        {
            for (int row = -1; row < dataSource->numberOfRows(this, section); row++)
            {
                addCellAt(counter++, true);
                if (renderedFrame.getMaxY() > frame.getMaxY())
                    break;
            }
        }

        selectRowAt(defaultCellFocus, false);
    }

    if (focusHere)
    {
        View* focus = this->contentBox->getDefaultFocus();
        Application::giveFocus(focus ? focus : this->getDefaultFocus());
    }
}

void RecyclerFrame::registerCell(std::string identifier, std::function<RecyclerCell*()> allocation)
{
    queueMap.insert(std::make_pair(identifier, new std::vector<RecyclerCell*>()));
    allocationMap.insert(std::make_pair(identifier, allocation));
}

RecyclerCell* RecyclerFrame::dequeueReusableCell(std::string identifier)
{
    RecyclerCell* cell = nullptr;
    auto it            = queueMap.find(identifier);

    if (it != queueMap.end())
    {
        std::vector<RecyclerCell*>* vector = it->second;
        if (!vector->empty())
        {
            cell = vector->back();
            vector->pop_back();
        }
        else
        {
            cell                  = allocationMap.at(identifier)();
            cell->reuseIdentifier = identifier;
            cell->setRecycled();
            cell->detach();
        }
    }

    if (cell)
        cell->prepareForReuse();

    return cell;
}

// TODO: Implement it normally
void RecyclerFrame::selectRowAt(IndexPath indexPath, bool animated)
{
    if (!dataSource || this->cacheFramesData.empty())
        return;

    // A section or row out of the data (a Dropdown with no selection, a list
    // that shrank) would read past the cached frames: keep to the last one
    size_t sections = dataSource->numberOfSections(this);
    if (sections == 0)
        return;
    if (indexPath.section >= sections)
        indexPath.section = sections - 1;
    int rows = dataSource->numberOfRows(this, indexPath.section);
    if (indexPath.row >= rows)
        indexPath.row = rows - 1;
    if (indexPath.row < -1)
        indexPath.row = -1;

    size_t count = 0;
    float offset = 0;

    for (size_t j = 0; j < indexPath.section; j++)
        for (int i = -1; i < (dataSource->numberOfRows(this, j)); i++)
        {
            offset += this->cacheFramesData[count++].height;
        }

    for (int i = -1; i <= indexPath.row; i++)
        offset += this->cacheFramesData[count++].height;

    offset += this->getTopInset() - this->getHeight() / 2;
    this->setContentOffsetY(offset, animated);
    this->cellsRecyclingLoop();

    for (View* view : contentBox->getChildren())
    {
        if (*((size_t*)view->getParentUserData()) == count - 1)
        {
            contentBox->setLastFocusedView(view);
            break;
        }
    }
}

void RecyclerFrame::queueReusableCell(RecyclerCell* cell)
{
    if (this->keepsFocused && !this->keptAside)
        for (View* view = Application::getCurrentFocus(); view; view = view->hasParent() ? view->getParent() : nullptr)
            if (view == cell)
            {
                this->keptAside = cell;
                return;
            }
    queueMap.at(cell->reuseIdentifier)->push_back(cell);
}

void RecyclerFrame::cacheCellFrames()
{
    cacheFramesData.clear();
    cacheIndexPathData.clear();
    cacheEstimated.clear();
    Rect frame = getFrame();
    Point currentOrigin;

    if (dataSource)
    {
        for (int section = 0; section < dataSource->numberOfSections(this); section++)
        {
            for (int row = -1; row < dataSource->numberOfRows(this, section); row++)
            {
                cacheIndexPathData.push_back(IndexPath(section, row));

                float height = row == -1 ? dataSource->heightForHeader(this, section) : dataSource->heightForRow(this, IndexPath(section, row));

                cacheEstimated.push_back(height == -1);
                if (height == -1)
                    height = estimatedRowHeight;

                cacheFramesData.push_back(Size(frame.getWidth(), height));
                currentOrigin.y += height;
            }
        }
        contentBox->setHeight(currentOrigin.y + paddingTop + paddingBottom);
    }
}

// The rows are laid out for the width, and the window of built rows follows the
// height: a banner or a keyboard that shrinks the visible area has to recompose
// the list too, not only a change of width.
bool RecyclerFrame::checkSize()
{
    float width  = getWidth();
    float height = getHeight();
    bool changed = ((int)oldWidth != (int)width && width != 0) || ((int)oldHeight != (int)height && height != 0);
    if (changed)
        Logger::debug("RecyclerFrame: size {}x{} -> {}x{}, reload", (int)oldWidth, (int)oldHeight, (int)width, (int)height);
    else
        Logger::verbose("RecyclerFrame: size {}x{} unchanged", (int)width, (int)height);
    oldWidth  = width;
    oldHeight = height;
    return changed;
}

// The visible part of the list sits wholly beyond the rows built (a jump to a
// far row): building the rows in between, one by one, only to give them back
// would cost them all. Start again from the row at the top of the view.
void RecyclerFrame::jumpToVisibleRows(const Rect& visibleFrame)
{
    float top    = visibleFrame.getMinY() - paddingTop;
    size_t first = 0;
    float offset = 0;
    while (first + 1 < cacheFramesData.size() && offset + cacheFramesData[first].height <= top)
        offset += cacheFramesData[first++].height;

    auto children = this->contentBox->getChildren();
    for (auto const& child : children)
    {
        queueReusableCell((RecyclerCell*)child);
        this->removeCell(child);
    }

    visibleMin = UINT_MAX;
    visibleMax = 0;

    renderedFrame.origin.x    = 0;
    renderedFrame.origin.y    = offset;
    renderedFrame.size.width  = getWidth();
    renderedFrame.size.height = 0;

    Logger::debug("Recycler: jump to row {} of {}", first, cacheFramesData.size());
    addCellAt(first, true);
}

void RecyclerFrame::cellsRecyclingLoop()
{
    Rect visibleFrame = getVisibleFrame();

    // Rows built, none of them in view: rebuild from the row in view
    if (visibleMin != UINT_MAX && !cacheFramesData.empty() && !this->contentBox->getChildren().empty() && (this->keepsFocused || renderedFrame.getMaxY() + paddingTop < visibleFrame.getMinY() || renderedFrame.getMinY() + paddingTop > visibleFrame.getMaxY()))
        jumpToVisibleRows(visibleFrame);

    // The cells given back in this pass, told once (a jump through a long list
    // gives back hundreds: a line each drowned the journal)
    size_t destroyedAbove = 0, destroyedBelow = 0;
    const size_t minBefore = visibleMin, maxBefore = visibleMax;

    while (true)
    {
        RecyclerCell* minCell = nullptr;
        for (auto it : contentBox->getChildren())
            if (*((size_t*)it->getParentUserData()) == visibleMin)
                minCell = (RecyclerCell*)it;

        if (!minCell || minCell->getDetachedPosition().y + minCell->getHeight() >= visibleFrame.getMinY())
            break;

        float cellHeight = minCell->getHeight();
        renderedFrame.origin.y += cellHeight;
        renderedFrame.size.height -= cellHeight;

        queueReusableCell(minCell);
        this->removeCell(minCell);

        destroyedAbove++;
        visibleMin++;
    }

    while (true)
    {
        RecyclerCell* maxCell = nullptr;
        for (auto it : contentBox->getChildren())
            if (*((size_t*)it->getParentUserData()) == visibleMax)
                maxCell = (RecyclerCell*)it;

        if (!maxCell || maxCell->getDetachedPosition().y <= visibleFrame.getMaxY())
            break;

        float cellHeight = maxCell->getHeight();
        renderedFrame.size.height -= cellHeight;

        queueReusableCell(maxCell);
        this->removeCell(maxCell);

        destroyedBelow++;
        visibleMax--;
    }

    if (destroyedAbove)
        Logger::debug("RecyclerFrame: {} cell(s) given back above, #{} to #{}", destroyedAbove, minBefore, minBefore + destroyedAbove - 1);
    if (destroyedBelow)
        Logger::debug("RecyclerFrame: {} cell(s) given back below, #{} to #{}", destroyedBelow, maxBefore - destroyedBelow + 1, maxBefore);

    while (visibleMin - 1 < cacheFramesData.size() && renderedFrame.getMinY() > visibleFrame.getMinY() - paddingTop)
    {
        int i = visibleMin - 1;
        addCellAt(i, false);
    }

    while (visibleMax + 1 < cacheFramesData.size() && renderedFrame.getMaxY() < visibleFrame.getMaxY() - paddingBottom)
    {
        int i = visibleMax + 1;
        addCellAt(i, true);
    }
}

void RecyclerFrame::addCellAt(size_t index, size_t downSide)
{
    IndexPath indexPath = cacheIndexPathData[index];

    RecyclerCell* cell;
    if (indexPath.row == -1)
        cell = dataSource->cellForHeader(this, indexPath.section);
    else
    {
        cell = dataSource->cellForRow(this, indexPath);
        if (!cell->getRowSpec())
            cell->setLineBottom(1);
    }

    cell->setWidth(renderedFrame.getWidth() - paddingLeft - paddingRight);
    Point cellOrigin = Point(renderedFrame.getMinX() + paddingLeft,
        (downSide ? renderedFrame.getMaxY() : renderedFrame.getMinY() - cell->getHeight()) + paddingTop);

    cell->setDetachedPosition(cellOrigin.x, cellOrigin.y);
    cell->setIndexPath(indexPath);

    this->contentBox->getChildren().insert(this->contentBox->getChildren().end(), cell);

    // Allocate and set parent userdata
    size_t* userdata = (size_t*)malloc(sizeof(size_t));
    *userdata        = index;

    cell->setParent(this->contentBox, userdata);

    // Layout and events
    this->contentBox->invalidate();
    cell->View::willAppear();

    if (index < visibleMin)
        visibleMin = index;

    if (index > visibleMax)
        visibleMax = index;

    Rect cellFrame = cell->getFrame();

    if (!downSide)
        renderedFrame.origin.y -= cellFrame.getHeight();

    renderedFrame.size.height += cellFrame.getHeight();

    cacheEstimated[index] = false;
    if (cellFrame.getHeight() != cacheFramesData[index].height)
    {
        float delta = cellFrame.getHeight() - cacheFramesData[index].height;
        contentBox->setHeight(contentBox->getHeight() + delta);
        cacheFramesData[index].height = cellFrame.getHeight();
    }
}

void RecyclerFrame::removeCell(View* view)
{
    if (!view)
        return;

    // Find the index of the view
    size_t index;
    bool found     = false;
    auto& children = this->contentBox->getChildren();

    for (size_t i = 0; i < children.size(); i++)
    {
        View* child = children[i];

        if (child == view)
        {
            found = true;
            index = i;
            break;
        }
    }

    if (!found)
        return;

    // Remove it
    children.erase(children.begin() + index);

    view->willDisappear(true);

    this->invalidate();
}

// The cells kept for reuse too: they come back in the theme drawn now
void RecyclerFrame::onThemeChanged()
{
    ScrollingFrame::onThemeChanged();
    for (auto& [identifier, cells] : this->queueMap)
        for (RecyclerCell* cell : *cells)
            cell->onThemeChanged();
}

void RecyclerFrame::onLayout()
{
    ScrollingFrame::onLayout();
    this->contentBox->setWidth(this->getWidth());
    if (checkSize())
    {
        layouted = true;
        reloadData();
    }
}

void RecyclerFrame::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    this->releaseCell();
    cellsRecyclingLoop();
    ScrollingFrame::draw(vg, x, y, width, height, style, ctx);
    if (this->searchBack != ACTION_NONE)
        this->drawSearch(vg, x, y, width, height, ctx);
}

// Typing in the list (docs/profiles.md, "Typing in a list")

// Only a drop-down list keeps the lines found alone
TypeAheadSpec RecyclerFrame::searchSpec()
{
    TypeAheadSpec spec = Application::getTypeAhead();
    if (spec.mode == TypeAheadSpec::Mode::FILTER)
        spec = { .mode = TypeAheadSpec::Mode::FIELD, .timeout = 5000 };
    return spec;
}

static int64_t searchNow()
{
    return getCPUTimeUsec() / 1000;
}

std::vector<size_t> RecyclerFrame::searchedRows() const
{
    std::vector<size_t> rows;
    rows.reserve(this->cacheIndexPathData.size());
    for (size_t i = 0; i < this->cacheIndexPathData.size(); i++)
        if (this->cacheIndexPathData[i].row >= 0)
            rows.push_back(i);
    return rows;
}

TypeAhead::TextAt RecyclerFrame::searchedText(const std::vector<size_t>& rows)
{
    return [this, &rows](int i)
    { return this->dataSource->textForRow(this, this->cacheIndexPathData[rows[i]]); };
}

int RecyclerFrame::focusedRow(const std::vector<size_t>& rows) const
{
    for (View* view = Application::getCurrentFocus(); view && view->hasParent(); view = view->getParent())
        if (view->getParent() == this->contentBox)
        {
            const auto at = std::lower_bound(rows.begin(), rows.end(), *(size_t*)view->getParentUserData());
            return at != rows.end() && *at == *(size_t*)view->getParentUserData() ? (int)(at - rows.begin()) : -1;
        }
    return -1;
}

std::string RecyclerFrame::getTypedText()
{
    return this->isTyping() ? this->search.getText() : "";
}

bool RecyclerFrame::takesTyping()
{
    if (!this->dataSource || searchSpec().mode == TypeAheadSpec::Mode::NONE)
        return false;
    return std::any_of(this->cacheIndexPathData.begin(), this->cacheIndexPathData.end(), [this](const IndexPath& path)
        { return path.row >= 0 && !this->dataSource->textForRow(this, path).empty(); });
}

bool RecyclerFrame::isTyping()
{
    return this->search.isActive(searchSpec(), searchNow());
}

bool RecyclerFrame::erasesTyping()
{
    return this->searchBack != ACTION_NONE;
}

bool RecyclerFrame::typed(const std::string& character)
{
    const TypeAheadSpec spec       = searchSpec();
    const std::vector<size_t> rows = this->searchedRows();
    const auto textAt              = this->searchedText(rows);
    const int row                  = character == "\b" ? this->search.erase(spec, searchNow(), (int)rows.size(), textAt)
                                                       : this->search.type(spec, character, searchNow(), (int)rows.size(), this->focusedRow(rows), textAt);
    // What is typed may be private: its length only
    Logger::debug("RecyclerFrame: {} byte(s) typed, row {} of {}", this->search.getText().size(), row, rows.size());
    if (spec.mode == TypeAheadSpec::Mode::FIELD && !this->search.getText().empty())
        this->renewSearch();
    else
        this->endSearch(); // the last letter was taken back, or the profile has no field
    if (row < 0)
        return false;
    View* focus = this->showRow(rows[row]);
    if (!focus)
        return false;
    Application::giveFocus(focus);
    this->releaseCell();
    return true;
}

void RecyclerFrame::releaseCell()
{
    if (!this->keptAside)
        return;
    for (View* view = Application::getCurrentFocus(); view; view = view->hasParent() ? view->getParent() : nullptr)
        if (view == this->keptAside)
            return;
    this->queueReusableCell(std::exchange(this->keptAside, nullptr));
}

View* RecyclerFrame::showRow(size_t index)
{
    const auto built = [this, index]() -> View*
    {
        for (View* cell : this->contentBox->getChildren())
            if (*(size_t*)cell->getParentUserData() == index)
                return cell->getDefaultFocus();
        return nullptr;
    };
    if (View* focus = built())
        return focus;
    this->releaseCell();
    // The cell that has the focus must not come back as this row: it would not gain it
    this->refineHeights();
    this->keepsFocused = true;
    this->selectRowAt(this->cacheIndexPathData[index], false);
    this->keepsFocused = false;
    return built();
}

void RecyclerFrame::refineHeights()
{
    float height = 0;
    for (View* cell : this->contentBox->getChildren())
        if (this->cacheIndexPathData[*(size_t*)cell->getParentUserData()].row >= 0)
            height = cell->getHeight();
    if (height <= 0)
        return;
    float delta = 0;
    for (size_t i = 0; i < this->cacheFramesData.size(); i++)
        if (this->cacheEstimated[i] && this->cacheIndexPathData[i].row >= 0)
        {
            delta += height - this->cacheFramesData[i].height;
            this->cacheFramesData[i].height = height;
        }
    if (delta != 0)
        this->contentBox->setHeight(this->contentBox->getHeight() + delta);
}

void RecyclerFrame::renewSearch()
{
    if (this->searchBack == ACTION_NONE)
        this->searchBack = this->registerAction(
            "", BUTTON_B, [this](View*)
            {
            this->endSearch();
            return true; }, true, false, SOUND_BACK);
    if (!this->searchEnd)
    {
        this->searchEnd = std::make_unique<RepeatingTimer>();
        this->searchEnd->setCallback([this]()
            { this->endSearch(); });
    }
    this->search.renew(searchNow());
    this->searchEnd->stop();
    this->searchEnd->start(searchSpec().timeout);
    Application::requestRedraw();
}

void RecyclerFrame::endSearch()
{
    if (this->searchBack == ACTION_NONE)
        return;
    this->search.reset();
    this->unregisterAction(this->searchBack);
    this->searchBack = ACTION_NONE;
    this->searchEnd->stop();
    Application::requestRedraw();
}

// GtkTreeView's search: a popover with an entry at the bottom of the list
// (gtktreeview.c), dressed as libadwaita's
void RecyclerFrame::drawSearch(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    static constexpr float INSET = 8, RADIUS = 15, WIDE = 200, OVER = 12;
    const float inner = std::min(WIDE, width - INSET * 4), entry = fieldSpec(ControlKit::ADWAITA).height;
    const float across = inner + INSET * 2, tall = entry + INSET * 2;
    const float left = std::round(x + (width - across) / 2), top = std::round(y + height - tall - OVER);

    const ControlColors c = ControlColors::of(ControlKit::ADWAITA, ctx);
    const SurfaceShape shape { Rect(left, top, across, tall), { RADIUS, RADIUS, RADIUS, RADIUS } };
    const ElevationSpec* menu = Elevation::spec(ElevationRole::MENU);
    static const ElevationSpec PLAIN {};
    if (menu)
        drawElevationShadows(vg, *menu, c.dark, shape, ctx->theme["aurore/shadow"], this->getAlpha());
    else
        markStrokeRect(vg, left, top, across, tall, RADIUS, 1, this->a(ctx->theme["aurore/dropdown/border"]));
    drawElevatedBackground(vg, menu ? *menu : PLAIN, c.dark, shape, ctx->theme["aurore/background"], this->getAlpha(), true);

    markSearchEntry(vg, left + INSET, top + INSET, inner, this->search.getText(), false, c, this->getAlpha());
}

void RecyclerFrame::setPadding(float padding)
{
    this->setPadding(padding, padding, padding, padding);
}

void RecyclerFrame::setPadding(float top, float right, float bottom, float left)
{
    paddingTop    = top;
    paddingRight  = right;
    paddingBottom = bottom;
    paddingLeft   = left;

    this->reloadData();
}

void RecyclerFrame::setPaddingTop(float top)
{
    paddingTop = top;
    this->reloadData();
}

void RecyclerFrame::setPaddingRight(float right)
{
    paddingRight = right;
    this->reloadData();
}

void RecyclerFrame::setPaddingBottom(float bottom)
{
    paddingBottom = bottom;
    this->reloadData();
}

void RecyclerFrame::setPaddingLeft(float left)
{
    paddingLeft = left;
    this->reloadData();
}

View* RecyclerFrame::create()
{
    return new RecyclerFrame();
}

} // namespace aurore
