// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <aurore/core/activity.hpp>
#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/touch/long_press_gesture.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/context_menu.hpp>
#include <aurore/views/elevated_surface.hpp>
#include <aurore/views/image.hpp>
#include <aurore/views/rectangle.hpp>
#include <aurore/views/theme_icon.hpp>

using namespace aurore::literals;

namespace aurore
{

namespace
{
    constexpr float PANEL_MARGIN = 16; // from the screen's edges
    constexpr float ANCHOR_GAP   = 8;

    // Material 3's DropdownMenu (Menu.kt, MenuTokens): against its anchor, from
    // its narrowest to its widest, and 80 % of its size when closed
    constexpr float MENU_MIN_WIDTH = 112;
    constexpr float MENU_MAX_WIDTH = 280;
    constexpr float MENU_CLOSED    = 0.8f;
    constexpr float MENU_LINE      = 20; // labelLarge

    bool isMaterialMenu() { return Application::getVariant("menu") == "material"; }

    // A picture for a path, a Material Icons glyph otherwise
    View* makeIcon(const std::string& icon)
    {
        if (icon.empty())
            return nullptr;

        if (icon.starts_with("@res/") || icon.contains('/') || icon.contains('.'))
        {
            auto* image = new Image();
            image->setImageFromFile(icon);
            image->setScalingType(ImageScalingType::FIT);
            return image;
        }

        return makeIconLabel(icon, Application::getStyle()["aurore/menu/icon_size"]);
    }
}

// ContextMenuItem

ContextMenuItem::ContextMenuItem(const std::string& text, View* icon)
    : Box(Axis::ROW)
{
    Style style         = Application::getStyle();
    const float padding = style["aurore/menu/item_padding"];
    this->setFocusable(true);
    // DropdownMenuItem is as high as its text when that takes more lines than it has room for
    if (isMaterialMenu())
        this->setMinHeight(style["aurore/menu/item_height"]);
    else
        this->setHeight(style["aurore/menu/item_height"]);
    this->setAlignItems(AlignItems::CENTER);
    this->setPaddingLeft(padding);
    this->setPaddingRight(padding);
    const float corner = style["aurore/menu/item_radius"];
    this->setCornerRadius(corner);
    const std::string& focus = Application::getVariant("focus");
    if (focus == "ring-inset")
    {
        // libadwaita's modelbutton: the focus and the pointer light the line the same way
        this->tinted = true;
        this->setHideHighlight(true);
        this->setHideClickAnimation(true);
        this->setTracksPointer(true);
    }
    if (isMaterialMenu())
    {
        this->material = true;
        this->setHideClickAnimation(true);
        this->setTracksPointer(true);
        this->layer.follow(this);
    }
    if (focus == "ring-double")
    {
        // WinUI's menu items keep the default FocusVisualMargin (0): both lines are inside
        this->setHighlightPadding(-3);
        this->setHighlightCornerRadius(std::max(0.0f, corner - 3));
    }
    else
        this->setHighlightCornerRadius(corner);

    if (icon)
    {
        const float size = style["aurore/menu/icon_size"];
        icon->setDimensions(size, size);
        icon->setMarginRight(style["aurore/menu/icon_gap"]);
        icon->setShrink(0);
        if (auto* glyph = dynamic_cast<Label*>(icon); glyph && this->material)
            glyph->setThemeColor("textColor", "aurore/text_secondary"); // onSurfaceVariant
        this->addView(icon);
    }

    this->label = new Label();
    this->label->setText(text);
    this->label->setFontSize(style["aurore/menu/item_text_size"]);
    this->label->setSingleLine(!this->material);
    if (this->material)
    {
        this->label->setFontWeight(500);
        // A label is as high as its letters: what is left of a line goes around them
        const float size = style["aurore/menu/item_text_size"], around = std::max(0.0f, (MENU_LINE - size) / 2);
        this->label->setLineHeight(MENU_LINE / size);
        this->label->setMarginTop(around);
        this->label->setMarginBottom(around);
    }
    this->label->setGrow(1);
    this->label->setShrink(1);
    this->addView(this->label);

    this->addGestureRecognizer(new TapGestureRecognizer(this));
}

// libadwaita's $menu_hover_color and $menu_active_color, without a transition (_menus.scss)
void ContextMenuItem::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (this->tinted)
    {
        const bool pressed = this->hasStyleState(StyleState::PRESSED);
        const bool lit     = pressed || this->hasStyleState(StyleState::HOVER)
            || (this->isFocused() && Application::getInputType() == InputType::GAMEPAD);
        if (lit)
        {
            NVGcolor ink = ctx->theme["aurore/text"];
            ink.a *= pressed ? 0.19f : 0.1f;
            nvgBeginPath(vg);
            nvgRoundedRect(vg, x, y, width, height, this->getCornerRadius());
            nvgFillColor(vg, this->a(ink));
            nvgFill(vg);
        }
    }
    if (this->material)
        this->layer.draw(vg, this, x, y, width, height, this->getCornerRadius(), ctx->theme["aurore/text"], true);
    Box::draw(vg, x, y, width, height, style, ctx);
}

// ContextMenu

ContextMenu::ContextMenu(View* anchor)
    : Box(Axis::COLUMN)
    , anchor(anchor)
    , material(isMaterialMenu())
{
    this->dimBackground();

    // Outside the panel: a touch or a click closes the menu
    this->addGestureRecognizer(new TapGestureRecognizer(this, [this]()
        { this->close(); }, TapGestureConfig(false, SOUND_NONE, SOUND_NONE, SOUND_BACK)));

    this->panel = new Box(Axis::COLUMN);
    this->panel->setPositionType(PositionType::ABSOLUTE);
    Style style = Application::getStyle();
    if (this->material)
    {
        this->panel->setMinWidth(MENU_MIN_WIDTH);
        this->panel->setMaxWidth(MENU_MAX_WIDTH);
    }
    else
        this->panel->setWidth(style["aurore/menu/width"]);
    this->panel->setGap(style["aurore/menu/item_gap"]);
    const float padding = style["aurore/menu/padding"];
    this->panel->setPadding(padding, this->material ? 0 : padding, padding, this->material ? 0 : padding);
    this->panel->setCornerRadius(style["aurore/menu/corner_radius"]);
    this->panel->setThemeColor("backgroundColor", this->material ? "aurore/highlight/background" : "aurore/background"); // surfaceContainer, or lifted by its tone
    this->panel->setThemeColor("borderColor", "aurore/sidebar/separator");
    this->panel->setBorderThickness(1);
    this->panel->setBorderInside(true);
    this->panel->setShadowType(ShadowType::GENERIC);
    this->panel->setShadowVisibility(true);
    this->panel->setElevation(ElevationRole::MENU);
    if (const ElevationSpec* spec = Elevation::spec(ElevationRole::MENU); spec && !spec->border)
        this->panel->setBorderThickness(0);
    // A touch on the panel, between its lines, is not a touch outside
    this->panel->addGestureRecognizer(new TapGestureRecognizer([](TapGestureStatus, Sound*) {}));
    this->addView(this->panel);

    this->registerAction("hints/back"_i18n, BUTTON_B, [this](View*)
        {
        this->close();
        return true; }, false, false, SOUND_BACK);
}

// A light dim: the screen it was opened from stays readable
void ContextMenu::dimBackground()
{
    NVGcolor backdrop = Application::getTheme()["aurore/backdrop"];
    backdrop.a *= 0.4f;
    this->setBackgroundColor(elevationScrim(ElevationRole::MENU, backdrop));
}

void ContextMenu::onThemeChanged()
{
    this->dimBackground();
    Box::onThemeChanged();
}

void ContextMenu::setTitle(const std::string& text)
{
    if (!this->title)
    {
        this->title = new Label();
        Style style = Application::getStyle();
        this->title->setFontSize(style["aurore/menu/title_text_size"]);
        this->title->setSingleLine(true);
        this->title->setThemeColor("textColor", "aurore/header/subtitle");
        this->title->setMarginLeft(style["aurore/menu/item_padding"]);
        this->title->setMarginRight(style["aurore/menu/item_padding"]);
        this->title->setMarginTop(6);
        this->title->setMarginBottom(6);
        this->panel->addView(this->title, 0);
    }
    this->title->setText(text);
}

ContextMenuItem* ContextMenu::addItem(const std::string& label, std::function<void()> action, const std::string& icon)
{
    return this->addItem(label, action, makeIcon(icon));
}

ContextMenuItem* ContextMenu::addItem(const std::string& label, std::function<void()> action, View* icon)
{
    auto* item = new ContextMenuItem(label, icon);
    item->registerClickAction([this, action](View*)
        {
        this->close(action);
        return true; });
    this->panel->addView(item);
    return item;
}

void ContextMenu::addSeparator()
{
    Style style        = Application::getStyle();
    const float margin = style["aurore/menu/separator_margin"];
    const float inset  = style["aurore/menu/separator_inset"];
    auto* line         = new Rectangle();
    line->setThemeColor("color", "aurore/sidebar/separator");
    line->setHeight(1);
    line->setMarginTop(margin);
    line->setMarginBottom(margin);
    line->setMarginLeft(inset);
    line->setMarginRight(inset);
    this->panel->addView(line);
}

View* ContextMenu::getDefaultFocus()
{
    for (View* child : this->panel->getChildren())
        if (View* focus = child->getDefaultFocus())
            return focus;
    return nullptr;
}

void ContextMenu::open()
{
    // Where the anchor is now: the menu does not follow it afterwards
    if (this->anchor)
        this->anchorFrame = this->anchor->getFrame();
    this->anchor = nullptr;

    Application::pushActivity(new Activity(this), this->material ? TransitionAnimation::NONE : TransitionAnimation::FADE); // it comes in by itself (grow)
}

void ContextMenu::close(std::function<void()> then)
{
    if (this->closing)
        return;
    this->closing = true;

    Application::popActivity(TransitionAnimation::FADE, [then]()
        {
        if (then)
            then(); });
}

// Placed when drawn, once its size is known: not from onLayout(), which yoga
// calls in the middle of its layout
void ContextMenu::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    this->place();
    if (this->material)
        this->grow();
    Box::draw(vg, x, y, width, height, style, ctx);
}

// Material's DropdownMenuContent: it grows from the point of its anchor, with the
// spring of what moves (FastSpatial), and appears with that of the colours (FastEffects)
void ContextMenu::grow()
{
    static const MotionSpec spatial = parseMotionSpec("spring(1400, 0.9)").value();
    static const MotionSpec effects = parseMotionSpec("spring(3800, 1)").value();
    const float to                  = this->closing ? 0.0f : 1.0f;
    this->grown.to(to, Motion::scaled(spatial.duration), spatial.curve);
    this->shown.to(to, Motion::scaled(effects.duration), effects.curve);
    const float scale = MENU_CLOSED + (1.0f - MENU_CLOSED) * this->grown.get();

    // calculateTransformOrigin: the edge it shares with the anchor, else the middle of what they share
    const auto origin = [](float from, float to, float anchorFrom, float anchorTo)
    {
        if (from >= anchorTo)
            return 0.0f;
        if (to <= anchorFrom)
            return 1.0f;
        return to <= from ? 0.0f : ((std::max(from, anchorFrom) + std::min(to, anchorTo)) / 2 - from) / (to - from);
    };
    const float left = this->placed.x, top = this->placed.y;
    const float width = this->panel->getWidth(), height = this->panel->getHeight();
    const float px = origin(left, left + width, this->anchorFrame.getMinX(), this->anchorFrame.getMaxX());
    const float py = origin(top, top + height, this->anchorFrame.getMinY(), this->anchorFrame.getMaxY());
    this->panel->setScale(scale); // around its middle
    this->panel->setTranslationX((px - 0.5f) * width * (1.0f - scale));
    this->panel->setTranslationY((py - 0.5f) * height * (1.0f - scale));
    this->panel->setAlpha(std::clamp(this->shown.get(), 0.0f, 1.0f));
}

// Below the anchor, else above, else as low as fits; its left edge on the
// anchor's, kept on screen
void ContextMenu::place()
{
    float screenWidth  = this->getWidth();
    float screenHeight = this->getHeight();
    float width        = this->panel->getWidth();
    float height       = this->panel->getHeight();
    if (screenWidth <= 0 || height <= 0)
        return;

    const float gap = this->material ? 0.0f : ANCHOR_GAP;
    float top       = this->anchorFrame.getMaxY() + gap;
    if (top + height > screenHeight - PANEL_MARGIN)
    {
        top = this->anchorFrame.getMinY() - gap - height;
        if (top < PANEL_MARGIN)
            top = std::max(PANEL_MARGIN, screenHeight - PANEL_MARGIN - height);
    }

    float left = this->anchorFrame.getMinX();
    if (this->material && left + width > screenWidth - PANEL_MARGIN)
        left = this->anchorFrame.getMaxX() - width; // its right edge on the anchor's
    left = std::clamp(left, PANEL_MARGIN, std::max(PANEL_MARGIN, screenWidth - PANEL_MARGIN - width));

    // Only when it moves: setting the position lays the screen out again
    if ((int)top != (int)this->placed.y || (int)left != (int)this->placed.x)
    {
        this->placed = Point(left, top);
        this->panel->setPositionTop(top);
        this->panel->setPositionLeft(left);
    }
}

void ContextMenu::attach(View* view, std::function<void(ContextMenu* menu)> fill, ControllerButton button,
    const std::string& hint, bool longPress)
{
    auto show = [view, fill]()
    {
        auto* menu = new ContextMenu(view);
        fill(menu);
        menu->open();
    };

    view->registerAction(hint.empty() ? "hints/options"_i18n : hint, button, [show](View*)
        {
        show();
        return true; });

    if (longPress)
        view->addGestureRecognizer(new LongPressGestureRecognizer(view, [view, show]()
            {
            Application::giveFocus(view);
            show(); }));
}

} // namespace aurore
