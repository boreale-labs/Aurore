// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/top_screen.hpp>
#include <aurore/core/util.hpp>
#include <aurore/views/applet_frame.hpp>
#include <aurore/views/dialog.hpp>
#include <aurore/views/hint.hpp>
#include <aurore/views/sidebar.hpp>

using namespace aurore::literals;

namespace aurore
{

static constexpr const char* HEADER_ID = "aurore/applet_frame/header";
static constexpr const char* FOOTER_ID = "aurore/applet_frame/footer";

constexpr std::string_view appletFrameXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="column"
        justifyContent="spaceBetween">

        <!-- Header -->
        <aurore:Box
            id="aurore/applet_frame/header"
            width="auto"
            height="@style/aurore/applet_frame/header_height"
            axis="row"
            justifyContent="spaceBetween"
            paddingLeft="@style/aurore/applet_frame/header_padding_sides"
            paddingRight="@style/aurore/applet_frame/header_padding_sides"
            marginLeft="@style/aurore/applet_frame/padding_sides"
            marginRight="@style/aurore/applet_frame/padding_sides"
            lineColor="@theme/aurore/applet_frame/separator"
            lineBottom="1px">

            <aurore:Box
                width="auto"
                height="auto"
                axis="row"
                paddingTop="@style/aurore/applet_frame/header_padding_top_bottom"
                paddingBottom="@style/aurore/applet_frame/header_padding_top_bottom">
                <aurore:Image
                    id="aurore/applet_frame/title_icon"
                    width="auto"
                    height="auto"
                    marginRight="@style/aurore/applet_frame/header_image_title_spacing"
                    visibility="gone" />

                <aurore:Label
                    id="aurore/applet_frame/title_label"
                    width="auto"
                    height="auto"
                    marginTop="@style/aurore/applet_frame/header_title_top_offset"
                    fontSize="@style/aurore/applet_frame/header_title_font_size" />
            </aurore:Box>

            <aurore:Box
                id="aurore/applet_frame/hint_box"
                width="auto"
                height="auto"
                marginTop="@style/aurore/applet_frame/header_title_top_offset"
                axis="row"/>

        </aurore:Box>

        <!-- Content will be injected here with grow="1.0" -->

        <!--
            Footer
            Direction inverted so that the bottom left text can be
            set to visibility="gone" without affecting the hint
        -->
        <aurore:BottomBar
            id="aurore/applet_frame/footer"/>

    </aurore:Box>
)xml";

// The large title, cut where the bar begins
class AppletFrame::LargeTitle : public Label
{
  public:
    float top = 0; ///< in the window

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override
    {
        nvgSave(vg);
        nvgIntersectScissor(vg, x, this->top, width, y + height - this->top);
        Label::draw(vg, x, y, width, height, style, ctx);
        nvgRestore(vg);
    }
};

AppletFrame::AppletFrame()
{
    this->inflateFromXMLString(appletFrameXML);
    header->setThemeArea(ThemeArea::HEADER);

    // Edge to edge: the header and the footer grow into the safe area,
    // their backgrounds up to the window's edges
    header->setBoxSizing(BoxSizing::CONTENT_BOX);
    header->setSafeArea(SafeAreaEdges::TOP);
    footer->setBoxSizing(BoxSizing::CONTENT_BOX);
    footer->setSafeArea(SafeAreaEdges::BOTTOM);
    Box::setSafeArea(SafeAreaEdges::HORIZONTAL);

    this->forwardXMLAttribute("iconInterpolation", this->icon, "interpolation");

    AURORE_REGISTER_ENUM_XML_ATTRIBUTE(
        "style", HeaderStyle, this->setHeaderStyle,
        {
            { "regular", HeaderStyle::REGULAR },
            { "popup", HeaderStyle::POPUP },
        });

    this->registerBoolXMLAttribute("headerHidden", [this](bool value)
        { this->setHeaderVisibility(value ? Visibility::GONE : Visibility::VISIBLE); });

    this->registerBoolXMLAttribute("headerOnTopScreen", [this](bool value)
        { this->setHeaderOnTopScreen(value); });

    this->topScreenSubscription = TopScreen::getAvailabilityChanged()->subscribe([this](bool)
        { this->applyHeaderVisibility(); });

    this->registerBoolXMLAttribute("footerHidden", [this](bool value)
        {
        if(HIDE_BOTTOM_BAR)
            this->setFooterVisibility(Visibility::GONE);
        else
            this->setFooterVisibility(value ? Visibility::GONE : Visibility::VISIBLE); });

    this->registerAction(
        "hints/back"_i18n, BUTTON_B, [this](View* view)
        {
            // A frame given its content by setContentView alone has an
            // empty stack: dismiss the frame itself
            if (this->contentViewStack.empty())
                this->dismiss();
            else
                this->contentViewStack.back()->dismiss();
            return true; },
        false, false, SOUND_BACK);

    if (Application::getVariant("header") == "large-title")
        this->useLargeTitle();
}

void AppletFrame::useLargeTitle()
{
    const LargeTitleSpec& spec = largeTitleSpec();

    // The bar: the title in the middle of the row of buttons, no rule under it
    header->setHeight(spec.barHeight);
    header->setMargins(0, 0, 0, 0);
    header->setPaddingLeft(spec.inset);
    header->setPaddingRight(spec.inset);
    header->setLineBottom(0);
    Box* row = title->getParent();
    row->setPositionType(PositionType::ABSOLUTE);
    row->setPositionTop(0);
    row->setPositionLeft(spec.inset);
    row->setPositionRight(spec.inset);
    row->setHeight(spec.buttonRow);
    row->setPaddingTop(0);
    row->setPaddingBottom(0);
    row->setJustifyContent(JustifyContent::CENTER);
    row->setAlignItems(AlignItems::CENTER);
    title->setMarginTop(0);
    title->setFontSize(spec.smallSize);
    title->setFontWeight(spec.smallWeight);
    title->setSingleLine(true);
    hintBox->setMarginTop(0);
    hintBox->setMarginLeft(View::AUTO);
    hintBox->setHeight(spec.buttonRow);
    hintBox->setAlignItems(AlignItems::CENTER);

    largeTitle = new LargeTitle();
    largeTitle->setId("aurore/applet_frame/large_title");
    largeTitle->detach();
    largeTitle->setCulled(false);
    largeTitle->setFontSize(spec.titleSize);
    largeTitle->setFontWeight(spec.titleWeight);
    largeTitle->setSingleLine(true);
    largeTitle->setHeight(spec.titleLine);
    largeTitle->setText(title->getFullText());
    this->addView(largeTitle);
}

void AppletFrame::useRegularHeader()
{
    if (!largeTitle)
        return;
    this->setTitleList(nullptr);
    this->removeView(largeTitle);
    largeTitle = nullptr;

    Style appStyle    = Application::getStyle();
    const float inset = appStyle["aurore/applet_frame/header_padding_sides"], side = appStyle["aurore/applet_frame/padding_sides"];
    const float top = appStyle["aurore/applet_frame/header_padding_top_bottom"], drop = appStyle["aurore/applet_frame/header_title_top_offset"];
    header->setHeight(appStyle["aurore/applet_frame/header_height"]);
    header->setMargins(0, side, 0, side);
    header->setPaddingLeft(inset);
    header->setPaddingRight(inset);
    header->setLineBottom(1);
    Box* row = title->getParent();
    row->setPositionType(PositionType::RELATIVE);
    row->setPositionTop(0);
    row->setPositionLeft(0);
    row->setPositionRight(0);
    row->setHeight(View::AUTO);
    row->setPaddingTop(top);
    row->setPaddingBottom(top);
    row->setJustifyContent(JustifyContent::FLEX_START);
    row->setAlignItems(AlignItems::STRETCH);
    title->setMarginTop(drop);
    title->setFontSize(appStyle["aurore/applet_frame/header_title_font_size"]);
    title->setFontWeight(400);
    title->setSingleLine(false);
    title->setAlpha(1.0f);
    hintBox->setMarginTop(drop);
    hintBox->setMarginLeft(0);
    hintBox->setHeight(View::AUTO);
    hintBox->setAlignItems(AlignItems::STRETCH);
}

void AppletFrame::setTitleList(ScrollingFrame* list)
{
    if (titleList && !titleListAlive.expired() && titleList != list)
        titleList->setTopInset(0);
    titleList      = list;
    titleListAlive = list ? list->aliveToken() : std::weak_ptr<void>();
}

// The list that starts at the top of the content and takes most of its width:
// the one the large title leaves with
static ScrollingFrame* listAtTop(View* view, const Rect& content)
{
    if (!view || view->getVisibility() == Visibility::GONE || view->isDetached())
        return nullptr;
    const Rect frame = view->getFrame();
    if (std::fabs(frame.getMinY() - content.getMinY()) > 1.0f || frame.getWidth() * 2 < content.getWidth())
        return nullptr;
    if (dynamic_cast<Sidebar*>(view))
        return nullptr;
    if (auto* list = dynamic_cast<ScrollingFrame*>(view))
        return list;
    if (auto* box = dynamic_cast<Box*>(view))
        for (View* child : box->getChildren())
            if (ScrollingFrame* list = listAtTop(child, content))
                return list;
    return nullptr;
}

void AppletFrame::updateLargeTitle()
{
    const LargeTitleSpec& spec = largeTitleSpec();
    const bool shown           = header->getVisibility() != Visibility::GONE && !title->getFullText().empty() && style == HeaderStyle::REGULAR;
    ScrollingFrame* list       = shown && contentView ? listAtTop(contentView, contentView->getFrame()) : nullptr;
    this->setTitleList(list);
    if (list)
        list->setTopInset(spec.largeHeight);
    // Nothing that scrolls: it stays, and the content is under it
    const float height = spec.barHeight + (shown && !list ? spec.largeHeight : 0.0f);
    if (header->getHeight() - header->getSafeAreaPadding().top != height)
        header->setHeight(height);

    const float offset = list ? list->getDrawnOffsetY() : 0.0f;
    const Rect bar     = header->getFrame();
    const float bottom = bar.getMinY() + header->getSafeAreaPadding().top + spec.barHeight;
    largeTitle->setVisibility(shown ? Visibility::VISIBLE : Visibility::INVISIBLE);
    if (largeTitle->getFullText() != title->getFullText())
        largeTitle->setText(title->getFullText());
    if (const float width = bar.getWidth() - spec.inset * 2; largeTitle->getWidth() != width)
        largeTitle->setWidth(width);
    largeTitle->top = bottom;
    largeTitle->setDetachedPosition(bar.getMinX() - this->getX() + spec.inset, bottom - this->getY() + spec.titleTop - offset);

    const bool small = !shown || largeTitleHidden(spec, offset);
    this->smallTitle.to(small ? 1.0f : 0.0f, Motion::duration(MotionRole::SHOW, 200), Motion::curve(MotionRole::SHOW, EasingFunction::cubicOut));
    title->setAlpha(std::clamp(this->smallTitle.get(), 0.0f, 1.0f));
}

void AppletFrame::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (largeTitle)
        this->updateLargeTitle();
    Box::draw(vg, x, y, width, height, style, ctx);
}

AppletFrame::AppletFrame(View* contentView)
    : AppletFrame::AppletFrame()
{
    contentViewStack.push_back(contentView);
    setContentView(contentView);
}

void AppletFrame::setIcon(std::string path)
{
    if (path.empty())
    {
        this->icon->setVisibility(Visibility::GONE);
    }
    else
    {
        this->icon->setVisibility(Visibility::VISIBLE);
        this->icon->setImageFromFile(path);
    }
}

AppletFrame::~AppletFrame()
{
    TopScreen::getAvailabilityChanged()->unsubscribe(this->topScreenSubscription);
    if (aurore::Logger::isEnabled(aurore::LogLevel::LOG_DEBUG))
        aurore::Logger::debug("delete AppletFrame {}", this->describe());
}

void AppletFrame::setHeaderVisibility(Visibility visibility)
{
    this->headerVisibility = visibility;
    this->applyHeaderVisibility();
}

void AppletFrame::setHeaderOnTopScreen(bool onTopScreen)
{
    this->headerOnTopScreen = onTopScreen;
    this->applyHeaderVisibility();
}

void AppletFrame::applyHeaderVisibility()
{
    if (!header)
        return;
    // The title alone: its box and the hint box, empty
    bool titleOnly        = header->getChildren().size() == 2 && hintBox && hintBox->getChildren().empty();
    bool onTop            = this->headerOnTopScreen && this->style == HeaderStyle::REGULAR && TopScreen::isAvailable() && titleOnly;
    Visibility visibility = onTop ? Visibility::GONE : this->headerVisibility;
    if (header->getVisibility() == visibility)
        return;
    header->setVisibility(visibility);
    this->reapplySafeArea();
}

void AppletFrame::willAppear(bool resetState)
{
    // Views added to the header since it was made keep it on this screen
    this->applyHeaderVisibility();
    Box::willAppear(resetState);
}

void AppletFrame::setFooterVisibility(Visibility visibility)
{
    footer->setVisibility(visibility);
    this->reapplySafeArea();
}

void AppletFrame::setSafeArea(SafeAreaEdges edges)
{
    this->safeAreaManaged = false;
    Box::setSafeArea(edges);
}

// The header or the footer: one of the frame's own children (not yet there
// while the frame is inflated, maybe taken out by an app), not one of a frame
// in the content
static bool isBar(View* child, const char* id)
{
    return child && child->getId() == id;
}

SafeAreaEdges AppletFrame::appliedSafeArea(SafeAreaEdges reach)
{
    if (!this->safeAreaManaged)
        return Box::appliedSafeArea(reach);
    // The sides, and the top or the bottom where no bar takes it
    bool headerShown = false, footerShown = false;
    for (View* child : this->getChildren())
    {
        headerShown |= isBar(child, HEADER_ID) && child->getVisibility() != Visibility::GONE;
        footerShown |= isBar(child, FOOTER_ID) && child->getVisibility() != Visibility::GONE;
    }
    SafeAreaEdges edges = SafeAreaEdges::HORIZONTAL;
    if (!headerShown)
        edges = edges | SafeAreaEdges::TOP;
    if (!footerShown)
        edges = edges | SafeAreaEdges::BOTTOM;
    // A bar of the content's own goes to the edge itself
    if (auto* content = dynamic_cast<Box*>(this->contentView))
        edges = edges & ~content->getBarEdges();
    return edges & reach;
}

SafeAreaEdges AppletFrame::childSafeAreaReach(View* child, SafeAreaEdges reach, SafeAreaEdges applied)
{
    if (!this->safeAreaManaged)
        return Box::childSafeAreaReach(child, reach, applied);
    // The bars take the top and the bottom the frame left them; the
    // content, between them, nothing
    if (isBar(child, HEADER_ID))
        return reach & SafeAreaEdges::TOP & ~applied;
    if (isBar(child, FOOTER_ID))
        return reach & SafeAreaEdges::BOTTOM & ~applied;
    if (auto* content = dynamic_cast<Box*>(child); content && child == this->contentView && footer->getVisibility() == Visibility::GONE)
        return reach & content->getBarEdges() & ~applied;
    return SafeAreaEdges::NONE;
}

void AppletFrame::setTitle(std::string title)
{
    this->title->setText(title);
}

void AppletFrame::pushContentView(View* view)
{
    contentViewStack.push_back(view);
    setContentView(view);
    Application::giveFocus(view);
}

void AppletFrame::popContentView(std::function<void(void)> cb)
{
    if (contentViewStack.size() <= 1)
    {
        if (!Application::popActivity(TransitionAnimation::FADE, cb))
        {
#ifndef IOS // Do not close the app in iOS
            auto dialog = new aurore::Dialog("hints/exit_hint"_i18n);
            dialog->addButton("hints/cancel"_i18n, []() {});
            dialog->addButton("hints/ok"_i18n, []()
                { Application::quit(); });
            dialog->open();
#endif
        }
        return;
    }

    View* lastView = contentViewStack.back();
    contentViewStack.pop_back();

    View* newView = contentViewStack.back();
    setContentView(newView);
    Application::giveFocus(newView);
    if (cb)
        cb();

    lastView->freeView();
}

void AppletFrame::popToRootContentView(std::function<void(void)> cb)
{
    while (contentViewStack.size() > 1)
    {
        popContentView();
    }
    cb();
}

void AppletFrame::setContentView(View* view)
{
    if (this->contentView)
    {
        // Remove the node
        this->removeView(this->contentView, false);
        this->contentView = nullptr;
    }

    if (!view)
        return;

    this->contentView = view;

    this->contentView->setDimensions(View::AUTO, View::AUTO);
    this->contentView->setGrow(1.0f);

    this->addView(this->contentView, 1);

    this->updateAppletFrameItem();
}

void AppletFrame::handleXMLElement(tinyxml2::XMLElement* element)
{
    if (this->contentView)
        fatal("aurore:AppletFrame can only have one child XML element");

    View* view = View::createFromXMLElement(element);
    contentViewStack.push_back(view);
    setContentView(view);
}

void AppletFrame::updateAppletFrameItem()
{
    hintBox->clearViews(false);

    setTitle(contentView->getAppletFrameItem()->title);
    setIcon(contentView->getAppletFrameItem()->iconPath);

    if (contentView->getAppletFrameItem()->getHintView())
        hintBox->addView(contentView->getAppletFrameItem()->getHintView());
    this->applyHeaderVisibility();
}

void AppletFrame::setHeaderStyle(HeaderStyle style)
{
    this->style = style;

    Style appStyle = Application::getStyle();
    switch (style)
    {
        case HeaderStyle::REGULAR:
            if (largeTitle)
                break; // updateLargeTitle()
            header->setHeight(appStyle["aurore/applet_frame/header_height"]);
            title->setFontSize(appStyle["aurore/applet_frame/header_title_font_size"]);
            break;
        case HeaderStyle::POPUP:
            //            header->setHeight(appStyle["aurore/applet_frame/dropdown_header_height"]);
            //            title->setFontSize(appStyle["aurore/applet_frame/dropdown_header_title_font_size"]);
            break;
        default:
            break;
    }
    this->applyHeaderVisibility();
}

View* AppletFrame::create()
{
    return new AppletFrame();
}

} // namespace aurore
