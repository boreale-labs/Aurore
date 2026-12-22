// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>

#include <aurore/core/application.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/views/icon_button.hpp>
#include <aurore/views/theme_icon.hpp>

namespace aurore
{

IconButton::IconButton()
{
    this->text = this->getLabelView();

    this->registerFilePathXMLAttribute("icon", [this](const std::string& value)
        { this->setIcon(value); });
    this->registerStringXMLAttribute("glyph", [this](const std::string& value)
        { this->setGlyph(value); });
    this->registerFloatXMLAttribute("iconSize", [this](float value)
        { this->setIconSize(value); });
}

void IconButton::replaceIcon(View* view)
{
    if (this->icon)
        this->removeView(this->icon);
    this->icon  = view;
    this->glyph = nullptr;

    if (view)
    {
        view->setDimensions(this->iconSize, this->iconSize);
        view->setShrink(0);
        this->addView(view, 0);
    }
    this->updateShape();
}

void IconButton::setIcon(const std::string& path)
{
    auto* image = new Image();
    image->setScalingType(ImageScalingType::FIT);
    image->setImageFromFile(path);
    this->replaceIcon(image);
}

void IconButton::setGlyph(const std::string& text)
{
    auto* label = makeIconLabel(text, this->iconSize);
    this->replaceIcon(label);
    this->glyph = label;
}

void IconButton::setIconView(View* view)
{
    this->replaceIcon(view);
}

void IconButton::setIconSize(float size)
{
    this->iconSize = size;
    if (this->icon)
        this->icon->setDimensions(size, size);
    if (this->glyph)
        this->glyph->setFontSize(size);
    this->updateShape();
}

void IconButton::setText(const std::string& text)
{
    Button::setText(text);
    this->updateShape();
}

// With no text: the icon alone, in a round button. A desktop's is square, as high as
// its button with a text, and brings the icon closer to one.
void IconButton::updateShape()
{
    const ChipSpec* desktop = chipSpec(this->getControlKit());
    bool iconOnly           = this->icon && this->text->getFullText().empty();
    Visibility vis          = iconOnly ? Visibility::GONE : Visibility::VISIBLE;

    if (this->text->getVisibility() != vis)
        this->text->setVisibility(vis);

    if (this->icon)
    {
        float gap = iconOnly ? 0 : desktop ? desktop->iconGap
                                           : 12;
        if (this->icon->getMarginRight() != gap)
            this->icon->setMarginRight(gap);
        // A desktop's button is as high with a small icon as with its text alone: a
        // line of text there is higher than the icon, a label only as its font
        const float over = desktop && !iconOnly && this->iconSize <= desktop->text.line ? std::min(0.0f, (this->text->getFontSize() - this->iconSize) / 2) : 0.0f;
        this->icon->setMarginTop(over);
        this->icon->setMarginBottom(over);
    }

    if (iconOnly && desktop)
    {
        // Breeze's own is 32, its 34 being the one with a text; libadwaita's .image-button, 34
        const float box  = this->getControlKit() == ControlKit::BREEZE ? 32.0f : desktop->height;
        const float side = std::max(0.0f, (std::max(box, this->iconSize + 8) - this->iconSize) / 2);
        this->setPadding(side, side, side, side);
        this->setMinWidth(0);
    }
    else if (this->icon && desktop)
    {
        // libadwaita's .image-text-button: 9 at both sides, and 2 more around the words
        Style style         = Application::getStyle();
        const bool adwaita  = this->getControlKit() == ControlKit::ADWAITA;
        const float sides   = style["aurore/button/padding_sides"];
        const float upright = style["aurore/button/padding_top_bottom"];
        this->setPadding(upright, adwaita ? desktop->iconPadding + 2 : sides, upright, adwaita ? desktop->iconPadding : sides);
    }
    else if (iconOnly)
    {
        float side = Application::getStyle()["aurore/button/padding_top_bottom"];
        if (this->getPaddingLeft() != side)
            this->setPadding(side, side, side, side);
        float radius = this->iconSize / 2 + side;
        if (this->getCornerRadius() != radius)
        {
            this->setCornerRadius(radius);
            this->setHighlightCornerRadius(radius);
        }
    }
}

// "text" is forwarded to the label: the shape follows it
bool IconButton::applyXMLAttribute(const std::string& name, const std::string& value)
{
    bool applied = Button::applyXMLAttribute(name, value);
    if (name == "text")
        this->updateShape();
    return applied;
}

void IconButton::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    // The glyph in the text's colour, whatever the style and the state set it to
    if (this->glyph)
        this->glyph->setTextColor(this->text->getTextColor());
    Button::draw(vg, x, y, width, height, style, ctx);
}

View* IconButton::create()
{
    return new IconButton();
}

} // namespace aurore
