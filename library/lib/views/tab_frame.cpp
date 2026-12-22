// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 WerWolv
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <tinyxml2.h>
#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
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
    Logger::verbose("TabFrame: sidebar variant \"{}\"", variant.empty() ? "list" : variant);
}

void TabFrame::addTab(std::string label, TabViewCreator creator)
{
    int index = this->tabCount++;
    this->sidebar->addItem(label, [this, creator, index](aurore::View* view)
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
            this->addView(kept->second); // addView calls willAppear
            this->activeTab = kept->second;
            return;
        }

        // Add the new tab
        View* newContent = creator();

        if (!newContent)
            return;

        newContent->setGrow(1.0f);
        this->addView(newContent); // addView calls willAppear

        this->activeTab = newContent;
        if (this->keepTabs)
            this->keptTabs[index] = newContent;

        newContent->registerAction(
            "hints/back"_i18n, BUTTON_B, [this](View* view) {
                if (Application::getInputType() == InputType::TOUCH)
                    this->dismiss();
                else
                    Application::giveFocus(this->sidebar);
                return true;
            },
            false, false, SOUND_BACK); });
}

void TabFrame::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    // Over a window material the content is a layer with an edge toward the
    // sidebar, which lies on the material itself
    if (this->activeTab && Application::getWindowMaterial() != WindowMaterial::NONE)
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
    Box::draw(vg, x, y, width, height, style, ctx);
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

        tinyxml2::XMLElement* viewElement = element->FirstChildElement();

        if (viewElement)
        {
            this->addTab(label, [viewElement]
                { return View::createFromXMLElement(viewElement); });

            if (viewElement->NextSiblingElement())
                fatal("\"aurore:Tab\" can only contain one child element");
        }
        else
        {
            this->addTab(label, []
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
