// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <yoga/Yoga.h>
#include <aurore/core/application.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/recycler.hpp>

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

    this->setLineTop(value.row == 0 ? 1 : 0);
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
    if (this->growsWithText)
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
    queueMap.at(cell->reuseIdentifier)->push_back(cell);
}

void RecyclerFrame::cacheCellFrames()
{
    cacheFramesData.clear();
    cacheIndexPathData.clear();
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
    if (visibleMin != UINT_MAX && !cacheFramesData.empty() && !this->contentBox->getChildren().empty() && (renderedFrame.getMaxY() + paddingTop < visibleFrame.getMinY() || renderedFrame.getMinY() + paddingTop > visibleFrame.getMaxY()))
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
    cellsRecyclingLoop();
    ScrollingFrame::draw(vg, x, y, width, height, style, ctx);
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
