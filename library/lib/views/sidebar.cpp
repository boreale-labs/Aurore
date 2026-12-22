// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 WerWolv
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/elevated_surface.hpp>
#include <aurore/views/sidebar.hpp>
#include <aurore/views/theme_icon.hpp>

#include "control_paint.hpp"

using namespace aurore::literals;

namespace aurore
{

static bool isBottomKit(NavigationKit kit)
{
    return kit == NavigationKit::MATERIAL || kit == NavigationKit::UIKIT;
}

static bool isMaterialKit(NavigationKit kit)
{
    return kit == NavigationKit::MATERIAL || kit == NavigationKit::MATERIAL_RAIL;
}

static std::string sidebarFormOf(const std::string& variant)
{
    // Before the window: the size it will have
    const bool shown = Application::contentWidth > 0 && Application::contentHeight > 0;
    return std::string(navigationFormIn(variant, shown ? Application::contentWidth : (float)Application::ORIGINAL_WINDOW_WIDTH,
        shown ? Application::contentHeight : (float)Application::ORIGINAL_WINDOW_HEIGHT));
}

constexpr std::string_view sidebarItemXML = R"xml(
    <aurore:Box
        width="auto"
        height="@style/aurore/sidebar/item_height"
        focusable="true" >

        <aurore:Rectangle
            id="aurore/sidebar/item_accent"
            width="@style/aurore/sidebar/item_accent_rect_width"
            height="auto"
            visibility="invisible"
            color="@theme/aurore/sidebar/active_item"
            marginTop="@style/aurore/sidebar/item_accent_margin_top_bottom"
            marginBottom="@style/aurore/sidebar/item_accent_margin_top_bottom"
            marginLeft="@style/aurore/sidebar/item_accent_margin_sides"
            marginRight="@style/aurore/sidebar/item_accent_margin_sides" />

        <aurore:Label
            id="aurore/sidebar/item_label"
            width="auto"
            height="auto"
            grow="1.0"
            fontSize="@style/aurore/sidebar/item_font_size"
            marginTop="@style/aurore/sidebar/item_accent_margin_top_bottom"
            marginBottom="@style/aurore/sidebar/item_accent_margin_top_bottom"
            marginRight="@style/aurore/sidebar/item_accent_margin_sides" />

    </aurore:Box>
)xml";

SidebarItem::SidebarItem()
    : Box(Axis::ROW)
{
    this->inflateFromXMLString(sidebarItemXML);

    this->registerStringXMLAttribute("label", [this](std::string value)
        { this->setLabel(value); });

    this->setFocusSound(SOUND_FOCUS_SIDEBAR);

    this->setForm(sidebarFormOf(Application::getVariant("sidebar")));

    this->registerAction(
        "hints/ok"_i18n, BUTTON_A, [this](View* view)
        {
            // Into the content: beside the list, above a bar, under the tabs
            Application::onControllerButtonPressed(isBottomKit(this->kit) ? BUTTON_NAV_UP : this->variant == "tabbar" ? BUTTON_NAV_DOWN
                                                                                                     : BUTTON_NAV_RIGHT,
                false);
            if (this->onChosen)
                this->onChosen();
            return true; },
        false, false, SOUND_CLICK_SIDEBAR);

    this->layer.follow(this);
    this->addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus status, Sound* soundToPlay)
        {
        if (this->active)
        {
            if (status.state == GestureState::END && this->onChosen)
                this->onChosen();
            return;
        }

        // A platform's own form shows the press itself (dress())
        if (this->kit == NavigationKit::NONE)
            this->playClickAnimation(status.state != GestureState::UNSURE);

        switch (status.state)
        {
            case GestureState::UNSURE:
                *soundToPlay = SOUND_FOCUS_SIDEBAR;
                break;
            case GestureState::FAILED:
            case GestureState::INTERRUPTED:
                *soundToPlay = SOUND_TOUCH_UNFOCUS;
                break;
            case GestureState::END:
                *soundToPlay = SOUND_CLICK_SIDEBAR;
                Application::giveFocus(this);
                if (this->onChosen)
                    this->onChosen();
                break;
            default:
                break;
        } }));
}

namespace
{
    // Each platform's inks on its bar or pane, where no theme key holds them
    NVGcolor navigationInk(bool dark, float onLight, float onDark)
    {
        return dark ? nvgRGBAf(1, 1, 1, onDark) : nvgRGBAf(0, 0, 0, onLight);
    }

    void navigationRect(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor color)
    {
        if (w <= 0.0f || h <= 0.0f || color.a <= 0.0f)
            return;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, w, h, std::min(r, std::min(w, h) / 2));
        nvgFillColor(vg, color);
        nvgFill(vg);
    }

    // The profile marks the focus by a fill, without a ring
    bool focusFills()
    {
        const std::string& focus = Application::getVariant("focus");
        return focus == "fill" || focus == "hover";
    }

    // Material 3's inset ring, around the pill and not the whole item
    bool focusRings() { return Application::getVariant("focus") == "ring-material"; }

    // The colours of an item's texts, set when they change: each set asks for a frame
    void navigationTextColor(Label* label, NVGcolor color)
    {
        const NVGcolor now = label->getTextColor();
        if (now.r != color.r || now.g != color.g || now.b != color.b || now.a != color.a)
            label->setTextColor(color);
    }
}

void SidebarItem::setForm(const std::string& variant, bool wide)
{
    Style style   = Application::getStyle();
    this->variant = variant;
    this->kit     = parseNavigationKit(variant);
    this->wide    = wide;

    // As the layout above has them (a list), whatever the form was before
    const float margin = style["aurore/sidebar/item_accent_margin_top_bottom"];
    const float side   = style["aurore/sidebar/item_accent_margin_sides"];
    this->setAxis(Axis::ROW);
    this->setAlignItems(AlignItems::STRETCH);
    this->setWidth(View::AUTO);
    this->setHeight(style["aurore/sidebar/item_height"]);
    this->setGrow(0.0f);
    this->setMargins(0, 0, 0, 0);
    this->setHighlightCornerRadius(style["aurore/highlight/corner_radius"]);
    this->setHideHighlightBackground(this->kit != NavigationKit::NONE); // it has its own marks
    // Material's focus is a state layer on the pill (dress()), not a fill of the item
    // and Breeze's is a lighter fill of the one chosen
    this->setHideHighlight((isMaterialKit(this->kit) && (focusFills() || focusRings())) || this->kit == NavigationKit::BREEZE);
    this->accent->setWidth(style["aurore/sidebar/item_accent_rect_width"]);
    this->accent->setMargins(margin, side, margin, side);
    this->accent->setVisibility(this->active ? Visibility::VISIBLE : Visibility::INVISIBLE);
    this->label->setWidth(View::AUTO);
    this->label->setHeight(View::AUTO);
    this->label->setAlignSelf(AlignSelf::AUTO);
    this->label->setGrow(1.0f);
    this->label->setMargins(margin, side, margin, 0);
    this->label->setFontSize(style["aurore/sidebar/item_font_size"]);
    this->label->setHorizontalAlign(HorizontalAlign::LEFT);
    this->label->setSingleLine(false);
    this->label->setVisibility(Visibility::VISIBLE);
    if (this->icon)
        this->icon->setVisibility(this->kit == NavigationKit::NONE ? Visibility::GONE : Visibility::VISIBLE);

    if (variant == "rail")
    {
        this->label->setFontSize(16);
        this->label->setHorizontalAlign(HorizontalAlign::CENTER);
        this->label->setSingleLine(true);
    }
    else if (variant == "tabbar")
    {
        // The active tab is underlined (draw()), not marked by the side bar
        this->accent->setWidth(0);
        this->accent->setMarginLeft(0);
        this->accent->setMarginRight(0);
        this->label->setHorizontalAlign(HorizontalAlign::CENTER);
        this->label->setSingleLine(true);
        this->label->setMarginLeft(24);
        this->label->setMarginRight(24);
        this->setGrow(1.0f);
    }
    if (this->kit == NavigationKit::NONE)
        return;

    this->accent->setVisibility(Visibility::GONE);
    this->label->setThemeColor("textColor", ""); // dress() colours it
    this->label->setSingleLine(true);
    this->setTracksPointer(true);
    this->mark.set(this->active ? 1.0f : 0.0f);
    this->lit.set(this->active ? 1.0f : 0.0f);

    if (isPane(this->kit))
    {
        const PaneSpec& spec = paneSpec(this->kit);
        this->setHeight(spec.itemHeight);
        this->setMargins(spec.itemMarginTop, spec.itemMarginSides, spec.itemMarginTop, spec.itemMarginSides);
        this->setHighlightCornerRadius(spec.radius);
        this->label->setFontSize(spec.labelSize);
        this->label->setHeight(spec.itemHeight);
        this->label->setMargins(0, spec.labelRight, 0, this->icon ? spec.labelLeft : spec.labelAlone);
        if (this->icon)
        {
            this->icon->setFontSize(spec.icon);
            this->icon->setDimensions(spec.iconColumn, spec.itemHeight);
            this->icon->setMargins(0, 0, 0, 0);
        }
        this->label->setVisibility(this->folded ? Visibility::GONE : Visibility::VISIBLE);
        return;
    }

    // An item is as tall as the bar inside its padding: the tops of the spec
    // are the bar's
    const BottomBarSpec& spec = bottomBarSpec(this->kit, wide);
    const float height        = spec.height - spec.padding * 2;
    this->setHeight(height);
    this->setHighlightCornerRadius(spec.indicatorHeight / 2);
    this->label->setFontSize(spec.labelSize);
    this->label->setGrow(0.0f);
    this->label->setHeight(spec.labelLine);
    this->label->setHorizontalAlign(HorizontalAlign::CENTER);
    if (this->icon)
    {
        this->icon->setFontSize(spec.icon);
        this->icon->setDimensions(spec.icon, spec.icon);
    }
    if (spec.beside)
    {
        this->setAlignItems(AlignItems::CENTER);
        this->label->setMargins(0, spec.labelRight, 0, this->icon ? spec.labelLeft - spec.iconLeft - spec.icon : spec.labelRight);
        if (this->icon)
            this->icon->setMargins(0, 0, 0, spec.iconLeft);
        return;
    }
    // Every item the same width, whatever it says
    if (isMaterialKit(this->kit) && !this->icon)
        this->label->setAlignSelf(AlignSelf::CENTER); // as wide as its text, which the pill is around
    this->setAxis(Axis::COLUMN);
    this->setAlignItems(AlignItems::STRETCH);
    if (this->kit != NavigationKit::MATERIAL_RAIL)
    {
        this->setWidth(0);
        this->setGrow(1.0f);
    }
    const float labelTop = spec.labelTop - spec.padding, iconTop = spec.iconTop - spec.padding;
    this->label->setMargins(this->icon ? labelTop - iconTop - spec.icon : (height - spec.labelLine) / 2, 0, 0, 0);
    if (this->icon)
    {
        this->icon->setAlignSelf(AlignSelf::CENTER);
        this->icon->setMargins(iconTop, 0, 0, 0);
    }
}

void SidebarItem::setFolded(bool folded)
{
    if (folded == this->folded)
        return;
    this->folded = folded;
    // Nothing to scroll in a label that does not show
    this->label->setAutoAnimate(!folded);
    this->label->setAnimated(!folded && this->isFocused());
    if (isPane(this->kit))
        this->label->setVisibility(folded ? Visibility::GONE : Visibility::VISIBLE);
}

void SidebarItem::setIcon(const std::string& icon)
{
    if (this->icon)
        this->removeView(this->icon);
    this->icon = nullptr;
    if (!icon.empty())
    {
        this->icon = makeIconLabel(icon, bottomBarSpec(this->kit, this->wide).icon);
        this->icon->setHorizontalAlign(HorizontalAlign::CENTER);
        this->addView(this->icon, 1); // after the accent
    }
    this->setForm(this->variant, this->wide);
}

void SidebarItem::setActive(bool active)
{
    if (active == this->active)
        return;

    if (active)
    {
        this->activeEvent.fire(this);

        if (this->kit == NavigationKit::NONE)
        {
            this->accent->setVisibility(Visibility::VISIBLE);
            this->label->setThemeColor("textColor", "aurore/sidebar/active_item");
        }
    }
    else if (this->kit == NavigationKit::NONE)
    {
        this->accent->setVisibility(Visibility::INVISIBLE);
        this->label->setThemeColor("textColor", "aurore/text");
    }

    this->active = active;
}

// What the platform draws behind the item, and its colours. The mark that goes
// from one item to another is the sidebar's.
void SidebarItem::dress(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const bool hover = this->hasStyleState(StyleState::HOVER), press = this->hasStyleState(StyleState::PRESSED);
    const float on = this->active ? 1.0f : 0.0f;
    NVGcolor ink, label;
    int weight = 400;
    switch (this->kit)
    {
        case NavigationKit::MATERIAL:
        case NavigationKit::MATERIAL_RAIL:
        {
            // NavigationBar.kt, NavigationRail.kt: the pill opens from its centre, the colours cross
            static const MotionSpec spatial = parseMotionSpec("spring(1400, 0.9)").value();
            static const MotionSpec effects = parseMotionSpec("spring(1600, 1)").value();
            this->mark.to(on, Motion::scaled(spatial.duration), spatial.curve);
            this->lit.to(on, Motion::scaled(effects.duration), effects.curve);
            const float open          = std::max(0.0f, this->mark.get());
            const float lit           = std::clamp(this->lit.get(), 0.0f, 1.0f);
            const ControlColors c     = ControlColors::of(ControlKit::MATERIAL, ctx);
            const BottomBarSpec& spec = bottomBarSpec(this->kit, this->wide);
            // Without an icon it is around the label, wide enough for it
            const float pill   = this->icon ? spec.indicatorWidth : std::min(width, std::max(spec.indicatorWidth, this->label->getTextWidth() + spec.labelLine * 2));
            const float top    = y + (this->icon ? spec.indicatorTop : (height - spec.indicatorHeight) / 2);
            const float centre = x + width / 2;
            NVGcolor fill      = c.container;
            fill.a *= lit;
            navigationRect(vg, centre - pill * open / 2, top, pill * open, spec.indicatorHeight, spec.indicatorHeight / 2, a(fill));
            ink   = nvgLerpRGBA(c.mutedInk, c.onContainer, lit);
            label = nvgLerpRGBA(c.mutedInk, this->icon ? c.secondary : c.onContainer, lit);
            this->layer.draw(vg, this, centre - pill / 2, top, pill, spec.indicatorHeight, spec.indicatorHeight / 2, ink, true);
            if (Application::getInputType() != InputType::TOUCH && focusRings())
                markFocusRing(vg, centre - pill / 2, top, pill, spec.indicatorHeight, spec.indicatorHeight / 2,
                    a(ctx->theme["aurore/highlight/color1"]), a(ctx->theme["aurore/highlight/inner"]), this->getHighlightAlpha());
            else if (Application::getInputType() != InputType::TOUCH && focusFills() && this->isFocused())
            {
                NVGcolor wash = ink;
                wash.a        = 0.1f;
                navigationRect(vg, centre - pill / 2, top, pill, spec.indicatorHeight, spec.indicatorHeight / 2, a(wash));
            }
            weight = spec.labelWeight;
            break;
        }
        case NavigationKit::UIKIT:
        {
            const ControlColors c     = ControlColors::of(ControlKit::UIKIT, ctx);
            const BottomBarSpec& spec = bottomBarSpec(this->kit, this->wide);
            this->lit.to(on, Motion::duration(MotionRole::SHOW, 200), Motion::curve(MotionRole::SHOW, EasingFunction::cubicOut));
            ink = label = nvgLerpRGBA(c.dark ? nvgRGB(255, 255, 255) : nvgRGB(16, 16, 16), c.fill, std::clamp(this->lit.get(), 0.0f, 1.0f));
            weight      = this->active ? spec.labelWeightActive : spec.labelWeight;
            break;
        }
        case NavigationKit::ADWAITA:
        {
            // _sidebars.scss and _common.scss: a share of the text's colour, at once
            const NVGcolor text = ControlColors::of(ControlKit::ADWAITA, ctx).text;
            const float share   = this->active ? (press ? 0.19f : hover ? 0.13f
                                                                        : 0.1f)
                                               : (press ? 0.16f : hover ? 0.07f
                                                                        : 0.0f);
            navigationRect(vg, x, y, width, height, paneSpec(this->kit).radius, a(markFade(text, share)));
            ink = label = text;
            break;
        }
        case NavigationKit::BREEZE:
        {
            // Breeze's drawPanelItemViewItemPrimitive: the highlight for the one chosen or
            // pressed, a tint of it under the pointer, and QColor::lighter(110) for both
            const ControlColors c = ControlColors::of(ControlKit::BREEZE, ctx);
            const float radius    = paneSpec(this->kit).radius;
            const bool focus      = this->isFocused() && Application::getInputType() != InputType::TOUCH;
            NVGcolor bright       = c.fill;
            for (float* channel : { &bright.r, &bright.g, &bright.b })
                *channel = std::min(1.0f, *channel * 1.1f);
            if (this->active || press)
                navigationRect(vg, x, y, width, height, radius, a(hover || press || focus ? bright : c.fill));
            else if (hover)
            {
                // The fill ends in the middle of the outline
                navigationRect(vg, x + 0.5f, y + 0.5f, width - 1, height - 1, radius - 0.5f, a(markFade(c.fill, 0.3f)));
                markStrokeRect(vg, x, y, width, height, radius, 1, a(markFade(c.fill, 0.8f)));
            }
            ink = label = this->active || press ? c.onFill : c.text;
            break;
        }
        default:
        {
            // NavigationViewItem: the subtle fills, the same for the one chosen
            const bool dark      = ControlColors::of(ControlKit::FLUENT, ctx).dark;
            const auto secondary = navigationInk(dark, 0.035f, 0.059f), tertiary = navigationInk(dark, 0.024f, 0.039f);
            const bool strong = this->active ? !hover || press : hover && !press;
            if (this->active || hover || press)
                navigationRect(vg, x, y, width, height, paneSpec(this->kit).radius, a(strong ? secondary : tertiary));
            ink = label = press ? navigationInk(dark, 0.62f, 0.773f) : navigationInk(dark, 0.894f, 1.0f);
            break;
        }
    }
    if (this->icon)
        navigationTextColor(this->icon, ink);
    navigationTextColor(this->label, label);
    this->label->setFontWeight(weight);
}

void SidebarItem::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->kit != NavigationKit::NONE)
        this->dress(vg, x, y, width, height, ctx);

    Box::draw(vg, x, y, width, height, style, ctx);

    if (this->variant == "tabbar" && this->active)
    {
        nvgBeginPath(vg);
        nvgFillColor(vg, a(ctx->theme["aurore/sidebar/active_item"]));
        nvgRoundedRect(vg, x + 16, y + height - 6, width - 32, 4, 2);
        nvgFill(vg);
    }
}

void SidebarItem::onFocusGained()
{
    Box::onFocusGained();

    if (this->group)
        this->group->setActive(this);
}

void SidebarItem::onFocusLost()
{
    Box::onFocusLost();
}

void SidebarItem::setGroup(SidebarItemGroup* group)
{
    this->group = group;

    if (group)
        group->add(this);
}

GenericEvent* SidebarItem::getActiveEvent()
{
    return &this->activeEvent;
}

void SidebarItem::setLabel(std::string label)
{
    this->label->setText(label);
}

// The menu button of a compact pane (PaneToggleButtonStyle)
class Sidebar::PaneButton : public Box
{
  public:
    PaneButton(const CompactPaneSpec& spec, float side, std::function<void()> clicked)
        : Box(Axis::ROW)
        , spec(spec)
        , icon(makeIconLabel("menu", spec.buttonIcon))
    {
        this->setId("aurore/sidebar/pane_button");
        this->setAccessibilityRole(AccessibilityRole::BUTTON);
        this->setAccessibilityLabel("hints/open"_i18n);
        this->setFocusable(true);
        this->setHideHighlightBackground(true);
        this->setHighlightCornerRadius(spec.buttonRadius);
        this->setDimensions(spec.buttonWidth, spec.button);
        this->setMargins(spec.buttonTop, 0, spec.buttonBottom, side);
        this->setAlignSelf(AlignSelf::FLEX_START);
        this->setTracksPointer(true);
        icon->setDimensions(spec.buttonWidth, spec.button);
        icon->setHorizontalAlign(HorizontalAlign::CENTER);
        this->addView(icon);
        this->registerClickAction([clicked](View*)
            {
            clicked();
            return true; });
        this->addGestureRecognizer(new TapGestureRecognizer(this, clicked));
    }

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override
    {
        const bool dark = ControlColors::of(ControlKit::FLUENT, ctx).dark, press = this->hasStyleState(StyleState::PRESSED);
        if (press || this->hasStyleState(StyleState::HOVER))
            navigationRect(vg, x, y, width, height, spec.buttonRadius, a(press ? navigationInk(dark, 0.024f, 0.039f) : navigationInk(dark, 0.035f, 0.059f)));
        navigationTextColor(icon, press ? navigationInk(dark, 0.62f, 0.773f) : navigationInk(dark, 0.894f, 1.0f));
        Box::draw(vg, x, y, width, height, style, ctx);
    }

  private:
    const CompactPaneSpec& spec;
    Label* icon;
};

Sidebar::Sidebar()
{
    this->setScrollingBehavior(ScrollingBehavior::CENTERED);
    this->setThemeArea(ThemeArea::SIDEBAR);

    this->contentBox = new Box();
    this->setContentView(this->contentBox);
    this->setScrollingIndicatorVisible(false);

    this->variant = Application::getVariant("sidebar");
    this->applyForm();

    // Back closes an open pane first; else it is whoever's above
    this->registerAction(
        "hints/back"_i18n, BUTTON_B, [this](View*)
        {
            if (!this->paneOpen)
                return false;
            this->setPaneOpen(false);
            return true; },
        true, false, SOUND_BACK);
}

void Sidebar::updateCompact()
{
    const CompactPaneSpec* spec = compactPaneSpec(this->kit);
    const float window          = Application::contentWidth > 0 ? Application::contentWidth : (float)Application::ORIGINAL_WINDOW_WIDTH;
    bool items = false, icons = true;
    for (View* child : this->contentBox->getChildren())
        if (auto* item = dynamic_cast<SidebarItem*>(child))
        {
            items = true;
            icons &= item->hasIcon(); // one without would show nothing
        }
    const bool compact = spec && window < spec->below && items && icons;
    if (compact == this->isCompact())
        return;

    this->paneOpen = this->overContent = false;
    this->paneWidth.stop();
    if (compact)
    {
        this->paneWidth.reset(spec->length);
        this->paneButton = new PaneButton(*spec, paneSpec(this->kit).itemMarginSides, [this]()
            { this->setPaneOpen(!this->paneOpen); });
        this->contentBox->setPaddingTop(0);
        this->contentBox->addView(this->paneButton, 0);
        this->contentBox->setDefaultFocusedIndex(1); // the button is there on the way up
        this->layOutCompact();
        return;
    }
    if (this->paneButton->isFocused())
        if (SidebarItem* item = this->activeItem())
            Application::giveFocus(item);
    this->contentBox->removeView(this->paneButton);
    this->paneButton = nullptr;
    this->contentBox->setDefaultFocusedIndex(0);
    if (isPane(this->kit))
        this->contentBox->setPaddingTop(paneSpec(this->kit).paddingTop);
    this->setMarginRight(0);
    this->setShrink(1);
    this->setWidth(Application::getStyle()["aurore/tab_frame/sidebar_width"]);
    for (View* child : this->contentBox->getChildren())
        if (auto* item = dynamic_cast<SidebarItem*>(child))
            item->setFolded(false);
}

void Sidebar::layOutCompact()
{
    const CompactPaneSpec& spec = *compactPaneSpec(this->kit);
    // Open, it takes no more room beside the content than folded
    this->setShrink(0);
    this->setWidth(this->overContent ? spec.openLength : spec.length);
    this->setMarginRight(this->overContent ? spec.length - spec.openLength : 0);
    for (View* child : this->contentBox->getChildren())
        if (auto* item = dynamic_cast<SidebarItem*>(child))
            item->setFolded(!this->overContent);
}

void Sidebar::setPaneOpen(bool open)
{
    if (!this->isCompact() || open == this->paneOpen)
        return;
    const CompactPaneSpec& spec = *compactPaneSpec(this->kit);
    this->paneOpen              = open;
    if (!this->overContent)
    {
        this->overContent = true;
        this->layOutCompact();
    }
    // SplitView's transitions, cut short from where the pane is
    static const MotionCurve curve = parseMotionCurve("bezier(0.1, 0.9, 0.2, 1)").value();
    const float to                 = open ? spec.openLength : spec.length;
    const float duration           = Application::getReduceMotion() ? 0.0f : Motion::scaled(open ? spec.openDuration : spec.closeDuration);
    const auto closed              = [this]()
    {
        this->overContent = false;
        this->layOutCompact();
    };
    this->paneWidth.stop();
    this->paneWidth.reset(this->paneWidth.getValue());
    if (duration <= 0.0f)
    {
        this->paneWidth.reset(to);
        if (!open)
            closed();
        this->invalidate();
        return;
    }
    this->paneWidth.addStep(to, (int32_t)std::lround(duration), curve);
    this->paneWidth.setEndCallback([this, closed](bool finished)
        {
        if (finished && !this->paneOpen && this->isCompact())
            closed(); });
    this->paneWidth.start();
}

float Sidebar::getShownWidth()
{
    return this->overContent ? this->paneWidth.getValue() : this->getWidth();
}

View* Sidebar::hitTest(Point point)
{
    if (this->overContent && point.x >= this->getX() + this->getShownWidth())
        return nullptr;
    return ScrollingFrame::hitTest(point);
}

void Sidebar::applyForm()
{
    Style style      = Application::getStyle();
    this->form       = sidebarFormOf(this->variant);
    this->kit        = parseNavigationKit(this->form);
    this->wide       = Application::getWidthClass() != WidthClass::COMPACT;
    this->horizontal = this->variant == "tabbar" || this->isBottomBar();

    this->contentBox->setAxis(this->horizontal ? Axis::ROW : Axis::COLUMN);
    this->contentBox->setJustifyContent(JustifyContent::FLEX_START);
    this->contentBox->setHeight(View::AUTO);
    // A platform's own pane lies on the window, its own bar draws itself
    this->setBackground(this->kit == NavigationKit::NONE ? ViewBackground::SIDEBAR : ViewBackground::NONE);

    if (this->variant == "rail")
        this->contentBox->setPadding(16, 8, 16, 8);
    else if (this->variant == "tabbar")
        this->contentBox->setPadding(0, 16, 0, 16);
    else if (this->isBottomBar())
    {
        const BottomBarSpec& spec = bottomBarSpec(this->kit, this->wide);
        const float side          = spec.margin + spec.padding;
        this->contentBox->setPadding(spec.padding, side, side, side);
        this->contentBox->setHeight(spec.height + spec.margin);
        this->contentBox->setJustifyContent(JustifyContent::CENTER);
        this->setHeight(this->getBarHeight());
    }
    else if (this->kit == NavigationKit::MATERIAL_RAIL)
        this->contentBox->setPadding(railSpec().padding, 0, railSpec().padding, 0);
    else if (isPane(this->kit))
        this->contentBox->setPadding(paneSpec(this->kit).paddingTop, 0, paneSpec(this->kit).paddingTop, 0);
    else
        this->contentBox->setPadding(
            style["aurore/sidebar/padding_top"],
            style["aurore/sidebar/padding_right"],
            style["aurore/sidebar/padding_bottom"],
            style["aurore/sidebar/padding_left"]);

    bool first = true;
    for (View* child : this->contentBox->getChildren())
    {
        if (auto* separator = dynamic_cast<SidebarSeparator*>(child))
            separator->setPane(this->kit);
        auto* item = dynamic_cast<SidebarItem*>(child);
        if (!item)
            continue;
        item->setForm(this->form, this->wide);
        if (!first)
            this->spaceItem(item);
        first = false;
    }
    this->marked = this->markedBefore = nullptr;
    if (this->isCompact())
        this->contentBox->setPaddingTop(0);
    this->updateCompact();
}

// After another one
void Sidebar::spaceItem(SidebarItem* item)
{
    const float gap = bottomBarSpec(this->kit, this->wide).gap;
    if (this->isBottomBar())
        item->setMarginLeft(gap);
    else if (this->kit == NavigationKit::MATERIAL_RAIL)
        item->setMarginTop(gap);
}

float Sidebar::getBarHeight() const
{
    // The bar grows over the safe area; one that floats keeps its place in the window
    const BottomBarSpec& spec = bottomBarSpec(this->kit, this->wide);
    return spec.height + (spec.margin > 0 ? spec.margin : this->bottomInset);
}

void Sidebar::useList()
{
    this->variant = "list";
    this->setHeight(View::AUTO);
    this->applyForm();
}

void Sidebar::onWindowSizeChanged()
{
    ScrollingFrame::onWindowSizeChanged();
    if (this->form != sidebarFormOf(this->variant) || (this->isBottomBar() && this->wide != (Application::getWidthClass() != WidthClass::COMPACT)))
        this->applyForm();
    this->updateCompact();
}

void Sidebar::applySafeArea(SafeAreaEdges reach)
{
    if (this->isBottomBar())
    {
        const float inset = Application::isSafeAreaInUse() && hasEdge(reach, SafeAreaEdges::BOTTOM) ? Application::getSafeArea().bottom : 0.0f;
        if (inset != this->bottomInset)
        {
            this->bottomInset = inset;
            this->applyForm();
        }
        reach = reach & ~SafeAreaEdges::BOTTOM;
    }
    ScrollingFrame::applySafeArea(reach);
}

SidebarItem* Sidebar::activeItem()
{
    for (View* child : this->contentBox->getChildren())
        if (auto* item = dynamic_cast<SidebarItem*>(child); item && item->isActive())
            return item;
    return nullptr;
}

void Sidebar::followActive(float x)
{
    SidebarItem* active = this->activeItem();
    if (active == this->marked)
        return;
    const bool first = !this->marked || !active;
    if (!first && this->kit == NavigationKit::UIKIT)
    {
        // From where it is, on its way or not
        const float t    = this->travel.get();
        const Rect was   = this->marked->getFrame();
        const float left = was.getMinX() - x;
        this->fromLeft   = this->markedBefore ? this->fromLeft + (left - this->fromLeft) * t : left;
        this->fromWidth  = this->markedBefore ? this->fromWidth + (was.getWidth() - this->fromWidth) * t : was.getWidth();
    }
    this->markedBefore = first ? nullptr : this->marked;
    this->marked       = active;
    this->travel.set(first ? 1.0f : 0.0f);
    if (first)
        return;
    if (this->kit == NavigationKit::UIKIT)
        this->travel.to(1.0f, Motion::duration(MotionRole::TOGGLE, 300), Motion::curve(MotionRole::TOGGLE, EasingFunction::cubicOut));
    else
        this->travel.to(1.0f, Motion::scaled(paneSpec(this->kit).duration), EasingFunction::linear);
}

// The bar at the bottom, and iOS's mark, behind the items
void Sidebar::drawBar(NVGcontext* vg, float x, float y, float width, FrameContext* ctx)
{
    const BottomBarSpec& spec = bottomBarSpec(this->kit, this->wide);
    if (this->kit == NavigationKit::MATERIAL)
    {
        navigationRect(vg, x, y, width, spec.height + this->bottomInset, 0, a(ControlColors::of(ControlKit::MATERIAL, ctx).surface));
        return;
    }
    auto& items = this->contentBox->getChildren();
    if (items.empty())
        return;
    const bool dark   = ControlColors::of(ControlKit::UIKIT, ctx).dark;
    const float left  = items.front()->getFrame().getMinX() - spec.padding;
    const float right = items.back()->getFrame().getMaxX() + spec.padding;
    const float round = spec.height / 2;

    // Liquid Glass at rest over a plain page: a light, or dark, capsule, its
    // fine edge and a soft shadow (nothing of the page shows through)
    const float blur = 24, drop = 6;
    nvgBeginPath(vg);
    nvgRect(vg, left - blur, y - blur, right - left + blur * 2, spec.height + blur * 2 + drop);
    nvgFillPaint(vg, a(nvgBoxGradient(vg, left, y + drop, right - left, spec.height, round, blur, nvgRGBAf(0, 0, 0, dark ? 0.35f : 0.09f), nvgRGBAf(0, 0, 0, 0))));
    nvgFill(vg);
    navigationRect(vg, left, y, right - left, spec.height, round, a(dark ? nvgRGB(29, 29, 29) : nvgRGB(247, 247, 247)));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, left + 0.25f, y + 0.25f, right - left - 0.5f, spec.height - 0.5f, round - 0.25f);
    nvgStrokeWidth(vg, 0.5f);
    nvgStrokeColor(vg, a(dark ? nvgRGB(70, 70, 70) : nvgRGBAf(0, 0, 0, 0.16f)));
    nvgStroke(vg);

    this->followActive(x);
    if (!this->marked)
        return;
    const Rect to  = this->marked->getFrame();
    const float t  = this->markedBefore ? this->travel.get() : 1.0f;
    const float at = this->markedBefore ? this->fromLeft + (to.getMinX() - x - this->fromLeft) * t : to.getMinX() - x;
    const float w  = this->markedBefore ? this->fromWidth + (to.getWidth() - this->fromWidth) * t : to.getWidth();
    navigationRect(vg, x + at, y + spec.indicatorTop, w, spec.indicatorHeight, spec.indicatorHeight / 2, a(dark ? nvgRGB(56, 56, 59) : nvgRGB(226, 226, 227)));
}

// AdwNavigationSplitView's sidebar and Kirigami's drawer: a surface of their own
// (Kirigami's is the View colour, a list's) and, inside, the line toward the content
void Sidebar::drawPane(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    // As Aurore's own list, it lies on the window's material itself
    if (Application::getWindowMaterial() == WindowMaterial::NONE)
        navigationRect(vg, x, y, width, height, 0, a(ctx->theme[this->kit == NavigationKit::BREEZE ? "aurore/list/background" : "aurore/sidebar/background"]));
    const float edge = paneSpec(this->kit).edge;
    // Behind another window, Plasma's is lighter, as its bar's
    const bool faded = this->kit == NavigationKit::BREEZE && !Application::isWindowFocused();
    navigationRect(vg, x + width - edge, y, edge, height, 0, a(ctx->theme[faded ? "aurore/dropdown/border" : "aurore/sidebar/edge"]));
}

// Windows' mark at the left of the item chosen, over the items
void Sidebar::drawPaneIndicator(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    this->followActive(x);
    if (!this->marked)
        return;
    const PaneSpec& spec = paneSpec(this->kit);
    const auto topOf     = [&spec](View* item)
    { return item->getFrame().getMidY() - spec.indicatorHeight / 2; };
    const float to          = topOf(this->marked);
    const PaneIndicator now = this->markedBefore ? paneIndicatorAt(spec, topOf(this->markedBefore), to, this->travel.get() * spec.duration)
                                                 : PaneIndicator { to, spec.indicatorHeight };
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y, width, height);
    navigationRect(vg, this->marked->getFrame().getMinX(), now.top, spec.indicatorWidth, now.height, spec.indicatorRadius,
        a(ControlColors::of(ControlKit::FLUENT, ctx).fill));
    nvgRestore(vg);
}

// Over the content, as far as it has come: the acrylic and the shadow of a menu
void Sidebar::drawOpenPane(NVGcontext* vg, float x, float y, float height, FrameContext* ctx)
{
    const bool dark    = ControlColors::of(ControlKit::FLUENT, ctx).dark;
    const float radius = compactPaneSpec(this->kit)->radius;
    const SurfaceShape shape { Rect(x, y, this->getShownWidth(), height), { 0, radius, radius, 0 } };
    static const ElevationSpec PLAIN {};
    const ElevationSpec* menu = Elevation::spec(ElevationRole::MENU);
    if (menu)
        drawElevationShadows(vg, *menu, dark, shape, ctx->theme["aurore/shadow"], this->getAlpha());
    drawElevatedBackground(vg, menu ? *menu : PLAIN, dark, shape, ctx->theme["aurore/background"], this->getAlpha(), Application::getWindowMaterial() == WindowMaterial::NONE);
}

void Sidebar::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->held)
        return;
    if (this->overContent)
    {
        this->drawOpenPane(vg, x, y, height, ctx);
        nvgSave(vg);
        nvgIntersectScissor(vg, x, y, this->getShownWidth(), height);
        ScrollingFrame::draw(vg, x, y, width, height, style, ctx);
        this->drawPaneIndicator(vg, x, y, this->getShownWidth(), height, ctx);
        nvgRestore(vg);
        return;
    }
    if (this->isBottomBar())
        this->drawBar(vg, x, y, width, ctx);
    else if (this->kit == NavigationKit::MATERIAL_RAIL)
        navigationRect(vg, x, y, width, height, 0, a(ctx->theme["aurore/background"]));
    else if (isPane(this->kit) && paneSpec(this->kit).edge > 0.0f)
        this->drawPane(vg, x, y, width, height, ctx);
    ScrollingFrame::draw(vg, x, y, width, height, style, ctx);
    if (this->kit == NavigationKit::FLUENT)
        this->drawPaneIndicator(vg, x, y, width, height, ctx);
}

void Sidebar::addItem(std::string label, GenericEvent::Callback focusCallback)
{
    this->addItem(label, "", focusCallback);
}

void Sidebar::addItem(std::string label, const std::string& icon, GenericEvent::Callback focusCallback)
{
    SidebarItem* item = new SidebarItem();
    item->setGroup(&this->group);
    item->setLabel(label);
    item->setForm(this->form, this->wide);
    if (!icon.empty())
        item->setIcon(icon);
    if (!this->contentBox->getChildren().empty())
        this->spaceItem(item);
    item->getActiveEvent()->subscribe(focusCallback);

    item->setOnChosen([this]()
        { this->setPaneOpen(false); });
    item->setFolded(this->isCompact() && !this->overContent);

    this->contentBox->addView(item);
    this->updateCompact();
}

SidebarItem* Sidebar::getItem(int position)
{
    auto& children = this->contentBox->getChildren();
    if (position >= 0 && this->isCompact())
        position++; // the menu button is before them
    if (position < 0 || (size_t)position >= children.size())
        return nullptr;
    // nullptr for a separator
    return dynamic_cast<SidebarItem*>(children[position]);
}

void Sidebar::addSeparator()
{
    if (this->horizontal || isMaterialKit(this->kit))
        return; // a row of tabs has no rule between groups, nor has Material's rail
    auto* separator = new SidebarSeparator();
    separator->setPane(this->kit);
    this->contentBox->addView(separator);
}

void Sidebar::clearItems()
{
    this->marked = this->markedBefore = nullptr;
    if (this->isCompact())
    {
        this->contentBox->removeView(this->paneButton);
        this->paneButton = nullptr;
        this->paneOpen = this->overContent = false;
        this->paneWidth.stop();
    }
    this->contentBox->clearViews();
    group.clear();
}

View* Sidebar::create()
{
    return new Sidebar();
}

void SidebarItemGroup::add(SidebarItem* item)
{
    this->items.push_back(item);
}

void SidebarItemGroup::setActive(SidebarItem* active)
{
    for (SidebarItem* item : this->items)
    {
        if (item == active)
            item->setActive(true);
        else
            item->setActive(false);
    }
}

void SidebarItemGroup::clear()
{
    this->items.clear();
}

SidebarSeparator::SidebarSeparator()
{
    this->setPane(NavigationKit::NONE);
}

void SidebarSeparator::setPane(NavigationKit kit)
{
    this->kit = kit;
    this->setHeight(isPane(kit) ? paneSpec(kit).separatorTop + 1 + paneSpec(kit).separatorBottom : Application::getStyle()["aurore/sidebar/separator_height"]);
}

void SidebarSeparator::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (isPane(this->kit))
    {
        const PaneSpec& spec = paneSpec(this->kit);
        NVGcolor line        = ctx->theme["aurore/sidebar/separator"];
        if (this->kit == NavigationKit::FLUENT)
            line = navigationInk(ControlColors::of(ControlKit::FLUENT, ctx).dark, 0.059f, 0.082f);
        else if (this->kit == NavigationKit::BREEZE)
            line = ctx->theme["aurore/dialog/border"]; // a line on the View colour
        navigationRect(vg, x + spec.separatorSides, y + spec.separatorTop, width - spec.separatorSides * 2, 1, 0, a(line));
        return;
    }
    float midY = y + height / 2;

    nvgBeginPath(vg);
    nvgFillColor(vg, a(ctx->theme["aurore/sidebar/separator"]));
    nvgRect(vg, x, midY, width, 1);
    nvgFill(vg);
}

} // namespace aurore
