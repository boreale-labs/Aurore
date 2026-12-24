// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 WerWolv
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <tinyxml2.h>
#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/core/util.hpp>
#include <aurore/views/tab_frame.hpp>

using namespace aurore::literals;

constexpr std::string_view tabFrameContentXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="row">

        <aurore:Sidebar
            id="aurore/tab_frame/sidebar"
            width="@style/aurore/tab_frame/sidebar_width"
            height="auto" />

        <!-- Content will be injected here with grow="1.0" -->

    </aurore:Box>
)xml";

namespace aurore
{

static constexpr float RAIL_WIDTH    = 120.0f;
static constexpr float TABBAR_HEIGHT = 64.0f;

TabFrame::TabFrame()
{
    this->inflateFromXMLString(tabFrameContentXML);

    // The profile's sidebar variant: a narrow rail, or a row of tabs on top
    const std::string& variant = Application::getVariant("sidebar");
    if (variant == "rail")
    {
        this->sidebar->setWidth(RAIL_WIDTH);
    }
    else if (variant == "tabbar")
    {
        this->setAxis(Axis::COLUMN);
        this->sidebar->setWidthPercentage(100);
        this->sidebar->setHeight(TABBAR_HEIGHT);
    }
    else if (this->sidebar->isBottomBar() || this->sidebar->getNavigationKit() == NavigationKit::MATERIAL_RAIL)
        this->placeBar();
    else if (isPane(this->sidebar->getNavigationKit()) && paneSpec(this->sidebar->getNavigationKit()).widthPercent > 0.0f)
    {
        // AdwNavigationSplitView: a share of the window, within limits
        const PaneSpec& spec = paneSpec(this->sidebar->getNavigationKit());
        this->sidebar->setWidthPercentage(spec.widthPercent);
        this->sidebar->setMinWidth(spec.minWidth);
        this->sidebar->setMaxWidth(spec.maxWidth);
        this->sidebar->setShrink(0);
    }
    Logger::verbose("TabFrame: sidebar variant \"{}\"", variant.empty() ? "list" : variant);
}

// Under the content, or Material's rail beside it
void TabFrame::placeBar()
{
    const bool under = this->sidebar->isBottomBar();
    this->setAxis(under ? Axis::COLUMN : Axis::ROW);
    this->sidebar->setWidth(under ? View::AUTO : railSpec().width);
    this->sidebar->setHeight(under ? this->sidebar->getBarHeight() : View::AUTO);
    this->sidebar->setShrink(0);
    this->orderContent();
}

void TabFrame::orderContent()
{
    if (!this->activeTab || (this->getChildren().front() == this->activeTab) == this->sidebar->isBottomBar())
        return;
    this->removeView(this->activeTab, false);
    this->addTabContent(this->activeTab);
}

void TabFrame::onWindowSizeChanged()
{
    Box::onWindowSizeChanged();
    // The sidebar has just taken the form it has in this window
    if (this->sidebar->isBottomBar() || this->sidebar->getNavigationKit() == NavigationKit::MATERIAL_RAIL)
        this->placeBar();
}

View* TabFrame::hitTest(Point point)
{
    if (!this->sidebar->isPaneOpen() || this->getVisibility() != Visibility::VISIBLE || !this->getFrame().pointInside(point))
        return Box::hitTest(point);
    if (View* inPane = this->sidebar->hitTest(point))
        return inPane;
    if (!this->dismissLayer)
    {
        // SplitView's LightDismissLayer
        this->dismissLayer = new Box();
        this->dismissLayer->detach();
        this->dismissLayer->addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus status, Sound*)
            {
            if (status.state == GestureState::END)
                this->sidebar->setPaneOpen(false); }));
        this->addView(this->dismissLayer);
    }
    this->dismissLayer->setDetachedPosition(0, 0);
    this->dismissLayer->setDimensions(this->getWidth(), this->getHeight());
    return this->dismissLayer;
}

void TabFrame::onChildFocusGained(View* directChild, View* focusedView)
{
    Box::onChildFocusGained(directChild, focusedView);
    if (directChild != this->sidebar)
        this->sidebar->setPaneOpen(false);
}

void TabFrame::useList()
{
    const std::string& variant = Application::getVariant("sidebar");
    if (variant.empty() || variant == "list")
        return;
    this->setAxis(Axis::ROW);
    this->sidebar->useList();
    this->sidebar->setMinWidth(View::AUTO);
    this->sidebar->setMaxWidth(View::AUTO);
    this->sidebar->setWidth(Application::getStyle()["aurore/tab_frame/sidebar_width"]);
    this->orderContent(); // the list comes first
}

SafeAreaEdges TabFrame::getBarEdges()
{
    return this->sidebar->isBottomBar() ? SafeAreaEdges::BOTTOM : SafeAreaEdges::NONE;
}

SafeAreaEdges TabFrame::appliedSafeArea(SafeAreaEdges reach)
{
    return Box::appliedSafeArea(reach) & ~this->getBarEdges();
}

SafeAreaEdges TabFrame::childSafeAreaReach(View* child, SafeAreaEdges reach, SafeAreaEdges applied)
{
    // The bottom is the bar's, when there is one
    const SafeAreaEdges bar = this->getBarEdges();
    if (child == this->sidebar)
        return Box::childSafeAreaReach(child, reach & ~bar, applied) | (reach & bar);
    return Box::childSafeAreaReach(child, reach & ~bar, applied);
}

void TabFrame::addTabContent(View* content)
{
    // addView calls willAppear
    if (this->sidebar->isBottomBar())
        this->addView(content, 0);
    else
        this->addView(content);
}

void TabFrame::addTab(std::string label, TabViewCreator creator)
{
    this->addTab(label, "", creator);
}

void TabFrame::addTab(std::string label, const std::string& icon, TabViewCreator creator)
{
    int index = this->tabCount++;
    this->sidebar->addItem(label, icon, [this, creator, index](aurore::View* view)
        {
        // Only trigger when the sidebar item gains focus
        if (!view->isFocused())
            return;

        // A kept tab shown again
        auto kept = this->keepTabs ? this->keptTabs.find(index) : this->keptTabs.end();
        if (kept != this->keptTabs.end() && kept->second == this->activeTab)
            return;

        // Remove the existing tab if it exists
        if (this->activeTab)
        {
            // will call willDisappear, and delete it unless it is kept
            bool keepIt = false;
            for (auto& tab : this->keptTabs)
                keepIt |= tab.second == this->activeTab;
            this->removeView(this->activeTab, !keepIt);
            this->activeTab = nullptr;
        }

        if (kept != this->keptTabs.end())
        {
            this->addTabContent(kept->second);
            this->activeTab = kept->second;
            return;
        }

        // Add the new tab
        View* newContent = creator();

        if (!newContent)
            return;

        newContent->setGrow(1.0f);
        this->addTabContent(newContent);

        this->activeTab = newContent;
        if (this->keepTabs)
            this->keptTabs[index] = newContent;

        newContent->registerAction(
            "hints/back"_i18n, BUTTON_B, [this, newContent](View* view) {
                // The button gives the tab itself. A finger or the mouse gives what
                // it touched (the footer's hint, a header's button) and has no
                // sidebar to go back to: it is the screen's own back. The input
                // type would not tell: still TOUCH for the first press after a touch.
                if (view == newContent || !this->goBackAbove(view))
                    Application::giveFocus(this->sidebar);
                return true;
            },
            false, false, SOUND_BACK); });
}

bool TabFrame::goBackAbove(View* touched)
{
    for (View* above = this; above; above = above->getParent())
    {
        const auto actions = above->getActions(); // a copy: an action may free the view
        for (const auto& action : actions)
            if (*action == BUTTON_B && action->isAvailable() && action->getActionListener()(touched))
                return true;
    }
    return false;
}

void TabFrame::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    // Over a window material, and beside Windows' own pane whatever is behind,
    // the content is a layer with an edge toward the sidebar, which lies on the
    // material (or the window's background) itself
    const bool layered = Application::getWindowMaterial() != WindowMaterial::NONE || this->sidebar->getNavigationKit() == NavigationKit::FLUENT;
    if (this->activeTab && layered && !this->sidebar->isBottomBar())
    {
        const Rect tab     = this->activeTab->getFrame();
        const bool onTop   = this->getAxis() == Axis::COLUMN;
        const float left   = onTop ? x : tab.getMinX() - this->activeTab->getMarginLeft();
        const float top    = onTop ? this->sidebar->getFrame().getMaxY() : y;
        const float right  = x + width;
        const float bottom = y + height;
        const float radius = onTop ? 0.0f : style["aurore/tab_frame/layer_radius"];

        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, left, top, right - left, bottom - top, radius, 0.0f, 0.0f, 0.0f);
        nvgFillColor(vg, a(ctx->theme["aurore/window/layer"]));
        nvgFill(vg);

        // One unit wide, inside the layer: its left and top edges, or its top alone
        nvgBeginPath(vg);
        if (onTop)
            nvgMoveTo(vg, left, top + 0.5f);
        else
        {
            nvgMoveTo(vg, left + 0.5f, bottom);
            nvgLineTo(vg, left + 0.5f, top + radius);
            if (radius > 0.5f)
                nvgArcTo(vg, left + 0.5f, top + 0.5f, left + radius, top + 0.5f, radius - 0.5f);
            else
                nvgLineTo(vg, left + 0.5f, top + 0.5f);
        }
        nvgLineTo(vg, right, top + 0.5f);
        nvgStrokeWidth(vg, 1.0f);
        nvgStrokeColor(vg, a(ctx->theme["aurore/window/layer_border"]));
        nvgStroke(vg);
    }
    const bool over = this->sidebar->isOverContent();
    this->sidebar->holdDrawing(over);
    Box::draw(vg, x, y, width, height, style, ctx);
    if (!over)
        return;
    this->sidebar->holdDrawing(false);
    this->sidebar->frame(ctx);
}

void TabFrame::focusTab(int position)
{
    SidebarItem* item = this->sidebar->getItem(position);
    if (item)
        Application::giveFocus(item);
}

void TabFrame::clearTabs()
{
    this->sidebar->clearItems();
    this->tabCount = 0;
    this->freeKeptTabs();
}

void TabFrame::setKeepTabs(bool keep)
{
    this->keepTabs = keep;
    if (!keep)
        this->freeKeptTabs();
}

void TabFrame::freeKeptTabs()
{
    // The one shown stays (freed when replaced, as without keeping); the
    // others are not in the tree and are deleted here
    for (auto& tab : this->keptTabs)
        if (tab.second != this->activeTab)
            delete tab.second;
    this->keptTabs.clear();
}

TabFrame::~TabFrame()
{
    this->freeKeptTabs();
}

void TabFrame::addSeparator()
{
    this->sidebar->addSeparator();
}

void TabFrame::handleXMLElement(tinyxml2::XMLElement* element)
{
    std::string name = element->Name();

    if (name == "aurore:Tab")
    {
        const tinyxml2::XMLAttribute* labelAttribute = element->FindAttribute("label");

        if (!labelAttribute)
            fatal("\"label\" attribute missing from \"" + name + "\" tab");

        std::string label = View::getStringXMLAttributeValue(labelAttribute->Value());

        const tinyxml2::XMLAttribute* iconAttribute = element->FindAttribute("icon");
        const std::string icon                      = iconAttribute ? View::getStringXMLAttributeValue(iconAttribute->Value()) : "";

        tinyxml2::XMLElement* viewElement = element->FirstChildElement();

        if (viewElement)
        {
            this->addTab(label, icon, [viewElement]
                { return View::createFromXMLElement(viewElement); });

            if (viewElement->NextSiblingElement())
                fatal("\"aurore:Tab\" can only contain one child element");
        }
        else
        {
            this->addTab(label, icon, []
                { return nullptr; });
        }
    }
    else if (name == "aurore:Separator")
    {
        this->addSeparator();
    }
    else
    {
        fatal("Unknown child element \"" + name + "\" for \"aurore:Tab\"");
    }
}

View* TabFrame::create()
{
    return new TabFrame();
}

} // namespace aurore
