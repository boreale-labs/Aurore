// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <math.h>

#include <aurore/core/application.hpp>
#include <aurore/core/touch/tap_gesture.hpp>
#include <aurore/views/button.hpp>
#include <aurore/views/elevated_surface.hpp>

#include "control_paint.hpp"

namespace aurore
{

// Breeze's Button_MinWidth (80) and the frame margins around it, less the room for its shadow
constexpr float BREEZE_MIN_WIDTH = 82;

// Material 3's ButtonDefaults: MinWidth, and the sides of a button that is only text
constexpr float MATERIAL_MIN_WIDTH  = 58;
constexpr float MATERIAL_TEXT_SIDES = 12;

namespace
{
    // The shadow of Material 3's level 1, as the [elevation] of the profile writes it
    const ElevationSpec& materialLevel1()
    {
        static const ElevationSpec spec = []
        {
            ElevationSpec s;
            s.shadows = { { 0, 1, 2, 0, { 0.3f, 0.3f } }, { 0, 1, 3, 1, { 0.15f, 0.15f } } };
            return s;
        }();
        return spec;
    }
}

constexpr std::string_view buttonXML = R"xml(
    <aurore:Box
        width="auto"
        height="auto"
        axis="row"
        focusable="true"
        justifyContent="center"
        alignItems="center"
        paddingTop="@style/aurore/button/padding_top_bottom"
        paddingRight="@style/aurore/button/padding_sides"
        paddingBottom="@style/aurore/button/padding_top_bottom"
        paddingLeft="@style/aurore/button/padding_sides"
        cornerRadius="@style/aurore/button/corner_radius"
        highlightCornerRadius="@style/aurore/button/corner_radius">

    <aurore:Label
        id="aurore/button/label"
        width="auto"
        height="auto"
        fontSize="@style/aurore/button/text_size"
        horizontalAlign="center" />

    </aurore:Box>
)xml";

Button::Button()
{
    this->inflateFromXMLString(buttonXML);

    this->forwardXMLAttribute("text", this->label);
    this->forwardXMLAttribute("singleLine", this->label);
    this->forwardXMLAttribute("fontSize", this->label);
    this->forwardXMLAttribute("textColor", this->label);
    this->forwardXMLAttribute("lineHeight", this->label);
    this->forwardXMLAttribute("animated", this->label);
    this->forwardXMLAttribute("autoAnimate", this->label);
    this->forwardXMLAttribute("textHorizontalAlign", this->label, "horizontalAlign");

    this->registerColorXMLAttribute("textColor", [this](NVGcolor color)
        { this->setTextColor(color); });

    AURORE_REGISTER_ENUM_XML_ATTRIBUTE(
        "style", const ButtonStyle*, this->setStyle,
        {
            { "default", &BUTTONSTYLE_DEFAULT },
            { "primary", &BUTTONSTYLE_PRIMARY },
            { "highlight", &BUTTONSTYLE_HIGHLIGHT },
            { "bordered", &BUTTONSTYLE_BORDERED },
            { "borderless", &BUTTONSTYLE_BORDERLESS },
            { "text", &BUTTONSTYLE_TEXT },
        });

    AURORE_REGISTER_ENUM_XML_ATTRIBUTE(
        "state", ButtonState, this->setState,
        {
            { "enabled", ButtonState::ENABLED },
            { "disabled", ButtonState::DISABLED },
        });

    // The toolkits that draw their button here; the others' names say nothing yet
    this->kit = parseControlKit(Application::getVariant("button"));
    if (this->kit != ControlKit::FLUENT && this->kit != ControlKit::ADWAITA && this->kit != ControlKit::BREEZE
        && this->kit != ControlKit::MATERIAL)
        this->kit = ControlKit::NONE;
    if (this->kit != ControlKit::NONE)
        this->setTracksPointer(true);
    if (this->kit == ControlKit::ADWAITA)
        this->label->setFontWeight(700);
    if (this->kit == ControlKit::BREEZE)
        this->setMinWidth(BREEZE_MIN_WIDTH);
    if (this->kit == ControlKit::MATERIAL)
    {
        this->label->setFontWeight(500);
        this->setMinWidth(MATERIAL_MIN_WIDTH);
        this->layer.follow(this);
    }

    this->applyStyle();

    // The profile's button variant: "fluent" draws WinUI's (drawFluent),
    // "adwaita" libadwaita's (drawAdwaita), "breeze" KDE's (drawBreeze), "material"
    // Android's (drawMaterial), on "pill"'s shape; "pill" rounds the ends fully (half the height, set when laid out); "rect", or
    // none, keeps the style's corner radius.
    if (Application::getVariant("button") == "pill" || this->kit == ControlKit::MATERIAL)
    {
        this->pill = true;
    }

    this->addGestureRecognizer(new TapGestureRecognizer(this));
}

void Button::applyStyle()
{
    Style style = Application::getStyle();

    this->setShadowType(this->style->shadowType);
    this->setHideHighlightBackground(this->style->hideHighlightBackground);

    if (this->style->highlightPadding != "")
        this->setHighlightPadding(style[this->style->highlightPadding]);
    else
        this->setHighlightPadding(0.0f);

    if (this->style->borderThickness != "")
        this->setBorderThickness(style[this->style->borderThickness]);
    else
        this->setBorderThickness(0.0f);

    std::string backgroundColor;
    std::string textColor;
    std::string borderColor;

    switch (this->state)
    {
        case ButtonState::ENABLED:
            backgroundColor = this->style->enabledBackgroundColor;
            textColor       = this->style->enabledLabelColor;
            borderColor     = this->style->enabledBorderColor;

            break;
        case ButtonState::DISABLED:
            backgroundColor = this->style->disabledBackgroundColor;
            textColor       = this->style->disabledLabelColor;
            borderColor     = this->style->disabledBorderColor;

            break;
    }

    const bool wasOwn = this->fill != Fill::NONE;
    this->fill        = Fill::NONE;
    if (this->kit != ControlKit::NONE && this->style->enabledBackgroundColor == BUTTONSTYLE_DEFAULT.enabledBackgroundColor)
        this->fill = Fill::PLAIN;
    else if (this->kit != ControlKit::NONE && this->style->enabledBackgroundColor == BUTTONSTYLE_PRIMARY.enabledBackgroundColor)
        this->fill = Fill::ACCENT;
    else if (this->kit == ControlKit::MATERIAL && this->style->enabledBackgroundColor.empty())
        this->fill = this->style->enabledBorderColor.empty() ? Fill::TEXT : Fill::OUTLINE;
    if (this->kit == ControlKit::MATERIAL)
    {
        const float sides = this->fill == Fill::TEXT ? MATERIAL_TEXT_SIDES : style["aurore/button/padding_sides"];
        this->setPaddingLeft(sides);
        this->setPaddingRight(sides);
    }
    if (this->fill == Fill::OUTLINE || this->fill == Fill::TEXT)
    {
        // OutlinedButton's quiet ink and TextButton's accent, where the style takes the core's
        if (textColor == BUTTONSTYLE_BORDERED.enabledLabelColor)
            textColor = this->fill == Fill::TEXT ? BUTTONSTYLE_HIGHLIGHT.enabledLabelColor : "aurore/text_secondary";
        else if (textColor == BUTTONSTYLE_BORDERED.disabledLabelColor)
            textColor = BUTTONSTYLE_PRIMARY.disabledLabelColor;
        this->setBorderThickness(0.0f); // drawn here, inside the edge
    }
    if (this->fill != Fill::NONE)
    {
        // An outline or nothing lifts it, not a shadow
        this->setShadowType(ShadowType::NONE);
        backgroundColor = "";
        // libadwaita's ring: 1 px off a filled button, inside the others
        if (this->kit == ControlKit::ADWAITA)
            this->setHighlightPadding(this->fill == Fill::ACCENT ? 3.0f : 0.0f);
        // Breeze only tints its default button: the text keeps its ink
        if (this->kit == ControlKit::BREEZE && this->fill == Fill::ACCENT && this->state == ButtonState::ENABLED)
            textColor = BUTTONSTYLE_DEFAULT.enabledLabelColor;
    }
    // Its pressed look takes the place of the pulse
    if (wasOwn != (this->fill != Fill::NONE))
        this->setHideClickAnimation(!wasOwn);

    if (backgroundColor != "")
        this->setThemeColor("backgroundColor", backgroundColor);
    else
    {
        this->setThemeColor("backgroundColor", "");
        this->setBackground(ViewBackground::NONE);
    }

    if (textColorOverritten)
    {
        this->label->setThemeColor("textColor", "");
        this->label->setTextColor(this->textColor);
    }
    else
        this->label->setThemeColor("textColor", textColor);

    if (this->getBorderThickness() > 0.0f)
        this->setThemeColor("borderColor", borderColor);
    else
        this->setThemeColor("borderColor", "");
}

void Button::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    // A background the app gave stays the app's
    if (this->fill != Fill::NONE && this->getBackground() == ViewBackground::NONE)
    {
        if (this->kit == ControlKit::ADWAITA)
            this->drawAdwaita(vg, x, y, width, height, ctx);
        else if (this->kit == ControlKit::BREEZE)
            this->drawBreeze(vg, x, y, width, height, ctx);
        else if (this->kit == ControlKit::MATERIAL)
            this->drawMaterial(vg, x, y, width, height, ctx);
        else
            this->drawFluent(vg, x, y, width, height, ctx);
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

// WinUI's Button and AccentButtonStyle (Button_themeresources.xaml): the states
// fade in 83 ms, and the outline is darker (dark theme: lighter) along the edge
// the light catches, over 3 px
void Button::drawFluent(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const bool enabled      = this->state == ButtonState::ENABLED;
    const bool accent       = this->fill == Fill::ACCENT;
    const ControlColors c   = ControlColors::of(ControlKit::FLUENT, ctx);
    const MotionSpec motion = markStateMotion(ControlKit::FLUENT);
    const float ms          = Motion::scaled(motion.duration);
    this->hover.to(enabled && this->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, ms, motion.curve);
    this->press.to(enabled && this->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f, ms, motion.curve);
    const float hover = this->hover.get(), press = this->press.get();
    const float radius = this->getCornerRadius();

    NVGcolor fill = ctx->theme[enabled ? this->style->enabledBackgroundColor : this->style->disabledBackgroundColor];
    if (accent || fill.a >= 1.0f)
        fill = markFade(fill, markMix(markMix(1.0f, 0.9f, hover), 0.8f, press)); // so does a theme's own surface
    else if (enabled)
        fill = markMixColor(markMixColor(fill, c.dark ? nvgRGBA(255, 255, 255, 0x15) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x80), hover),
            c.dark ? nvgRGBA(255, 255, 255, 0x08) : nvgRGBA(0xf9, 0xf9, 0xf9, 0x4d), press);

    // The plain one's fill stops inside its translucent outline, the accent's goes under it
    const float inset = accent ? 0.0f : 1.0f;
    markFillRect(vg, x + inset, y + inset, width - inset * 2, height - inset * 2, std::max(0.0f, radius - inset), this->a(fill));

    NVGcolor edge, sides;
    if (accent)
    {
        edge  = nvgRGBA(0, 0, 0, c.dark ? 0x23 : 0x66);
        sides = nvgRGBA(255, 255, 255, 0x14);
        edge  = markFade(edge, enabled ? 1.0f - press : 0.0f);
        sides = markFade(sides, enabled ? 1.0f - press : 0.0f);
    }
    else
    {
        sides = c.dark ? nvgRGBA(255, 255, 255, 0x12) : nvgRGBA(0, 0, 0, 0x0f);
        edge  = markMixColor(c.dark ? nvgRGBA(255, 255, 255, 0x18) : nvgRGBA(0, 0, 0, 0x29), sides, enabled ? press : 1.0f);
    }
    // Along the top for the plain one on dark, the bottom for the others
    const bool top   = c.dark && !accent;
    const float from = top ? y + 1 : y + height - 1, to = top ? y + 3 : y + height - 3;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x + 0.5f, y + 0.5f, width - 1, height - 1, std::max(0.0f, std::min(radius, std::min(width, height) / 2) - 0.5f));
    nvgStrokePaint(vg, nvgLinearGradient(vg, 0, from, 0, to, this->a(edge), this->a(sides)));
    nvgStrokeWidth(vg, 1);
    nvgStroke(vg);

    // Pressed, the text goes to its secondary ink
    const float quiet = accent ? (c.dark ? 0.5f : 0.7f) : (c.dark ? 0.773f : 0.693f);
    this->label->setAlpha(markMix(1.0f, quiet, press));
}

// libadwaita's button and .suggested-action (_buttons.scss): a flat fill whose
// tint grows under the pointer and pressed, in 200 ms
void Button::drawAdwaita(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const bool enabled      = this->state == ButtonState::ENABLED;
    const MotionSpec motion = markStateMotion(ControlKit::ADWAITA);
    const float ms          = Motion::scaled(motion.duration);
    this->hover.to(enabled && this->hasStyleState(StyleState::HOVER) ? 1.0f : 0.0f, ms, motion.curve);
    this->press.to(enabled && this->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f, ms, motion.curve);
    const float hover = this->hover.get(), press = this->press.get();
    const NVGcolor ink = ctx->theme[this->style->enabledLabelColor];

    NVGcolor fill = ctx->theme[enabled ? this->style->enabledBackgroundColor : this->style->disabledBackgroundColor];
    if (this->fill == Fill::ACCENT)
        fill = enabled ? markMixColor(markMixColor(fill, ink, 0.1f * hover * (1 - press)), nvgRGB(0, 0, 6), 0.2f * press)
                       : markFade(ctx->theme[this->style->enabledBackgroundColor], 0.5f); // the whole button at --disabled-opacity
    else if (fill.a < 1.0f)
        fill = markFade(fill, markMix(markMix(1.0f, 1.5f, hover), 3.0f, press)); // 10, 15 and 30 % of the text's colour
    else
        fill = markMixColor(fill, ink, markMix(0.05f * hover, 0.2f, press)); // a theme's own surface
    fill.a = std::min(fill.a, 1.0f);
    markFillRect(vg, x, y, width, height, this->getCornerRadius(), this->a(fill));
}

// Breeze's button (breezehelper.cpp, renderButtonFrame): an outline that takes the
// highlight under the pointer or pressed, a line of shadow under it at rest, and
// the highlight mixed in the fill of the default one and of what is pressed. The
// view is the frame; the shadow is outside. The focus is the profile's "frame".
void Button::drawBreeze(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const bool enabled      = this->state == ButtonState::ENABLED;
    const bool accent       = this->fill == Fill::ACCENT;
    const ControlColors c   = ControlColors::of(ControlKit::BREEZE, ctx);
    const MotionSpec motion = markStateMotion(ControlKit::BREEZE);
    const float ms          = Motion::scaled(motion.duration);
    const bool held         = enabled && this->hasStyleState(StyleState::PRESSED);
    this->hover.to(held || (enabled && this->hasStyleState(StyleState::HOVER)) ? 1.0f : 0.0f, ms, motion.curve);
    this->press.to(held ? 1.0f : 0.0f, ms, motion.curve);
    const float hover = this->hover.get(), press = this->press.get();
    const float radius = this->getCornerRadius();

    const NVGcolor button = ctx->theme[enabled ? BUTTONSTYLE_DEFAULT.enabledBackgroundColor : BUTTONSTYLE_DEFAULT.disabledBackgroundColor];
    const NVGcolor ink    = ctx->theme[enabled ? BUTTONSTYLE_DEFAULT.enabledLabelColor : BUTTONSTYLE_DEFAULT.disabledLabelColor];
    NVGcolor fill         = button;
    NVGcolor outline      = markMixColor(button, ink, 0.2f);
    if (accent && enabled)
    {
        fill    = markMixColor(button, c.fill, 0.2f);
        outline = markMixColor(c.fill, outline, 0.5f);
    }
    else if (accent)
    {
        const NVGcolor off = ctx->theme[this->style->disabledBackgroundColor];
        fill               = markMixColor(button, off, 0.2f);
        outline            = markMixColor(off, outline, 0.5f);
    }

    if (enabled)
        markStrokeRect(vg, x, y + 1, width, height, radius, 1, this->a(nvgRGBAf(0, 0, 0, 0.125f * (1.0f - press))));
    markFillRect(vg, x, y, width, height, radius, this->a(markMixColor(fill, markMixColor(button, c.fill, 0.3f), press)));
    markStrokeRect(vg, x, y, width, height, radius, 1, this->a(markMixColor(outline, c.fill, hover)));
}

// Material 3's Button, FilledTonalButton, OutlinedButton and TextButton
// (Button.kt): a flat shape, lifted by one level under the pointer, and the
// state layer in the colour of the text. The focus is the profile's "ring-material".
void Button::drawMaterial(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx)
{
    const bool enabled = this->state == ButtonState::ENABLED;
    const float radius = std::min(this->getCornerRadius(), std::min(width, height) / 2);
    if (this->fill == Fill::PLAIN || this->fill == Fill::ACCENT)
    {
        // ButtonElevation's own time, not a role of the motion
        this->hover.to(enabled && this->hasStyleState(StyleState::HOVER) && !this->hasStyleState(StyleState::PRESSED) ? 1.0f : 0.0f,
            Motion::scaled(120), MotionCurve::fromBezier(0.4f, 0, 0.2f, 1));
        if (const float lift = this->hover.get(); lift > 0.0f)
        {
            const SurfaceShape shape { Rect(x, y, width, height), { radius, radius, radius, radius } };
            drawElevationShadows(vg, materialLevel1(), ControlColors::of(ControlKit::MATERIAL, ctx).dark, shape, ctx->theme["aurore/shadow"], this->getAlpha() * lift);
        }
        markFillRect(vg, x, y, width, height, radius, this->a(ctx->theme[enabled ? this->style->enabledBackgroundColor : this->style->disabledBackgroundColor]));
    }
    this->layer.draw(vg, this, x, y, width, height, radius, this->label->getTextColor(), enabled);
    if (this->fill == Fill::OUTLINE)
        markStrokeRect(vg, x, y, width, height, radius, Application::getStyle()["aurore/button/border_thickness"],
            this->a(ctx->theme[enabled ? this->style->enabledBorderColor : this->style->disabledBorderColor]));
}

void Button::onLayout()
{
    Box::onLayout();
    if (!this->pill)
        return;
    const float radius = this->getHeight() / 2;
    this->setCornerRadius(radius);
    this->setHighlightCornerRadius(radius);
}

void Button::onFocusGained()
{
    Box::onFocusGained();

    this->setShadowVisibility(false);
}

void Button::onFocusLost()
{
    Box::onFocusLost();

    this->setShadowVisibility(true);
}

void Button::setStyle(const ButtonStyle* style)
{
    this->style         = style;
    textColorOverritten = false;
    this->applyStyle();
}

void Button::setState(ButtonState state)
{
    this->state = state;
    this->setStyleState(StyleState::DISABLED, state == ButtonState::DISABLED);
    this->applyStyle();
    this->setActionsAvailable(state == ButtonState::ENABLED);
}

ButtonState Button::getState()
{
    return this->state;
}

void Button::setTextColor(NVGcolor color)
{
    textColor           = color;
    textColorOverritten = true;
    applyStyle();
}

void Button::setText(std::string text)
{
    this->label->setText(text);
}

void Button::setFontSize(float value)
{
    this->label->setFontSize(value);
}

std::string Button::getText()
{
    return label->getFullText();
}

bool Button::getStyleProperty(const std::string& name, StyleValue* value)
{
    if (name != "textColor")
        return Box::getStyleProperty(name, value);
    *value = StyleValue::of(this->label->getTextColor());
    return true;
}

bool Button::setStyleProperty(const std::string& name, const StyleValue& value)
{
    if (name != "textColor")
        return Box::setStyleProperty(name, value);
    if (value.type != StyleValue::Type::COLOR)
        return false;
    if (!this->transitionStyle("textColor", value))
        this->label->setTextColor(value.color);
    return true;
}

bool Button::setBoundText(const std::string& text)
{
    this->setText(text);
    return true;
}

View* Button::create()
{
    return new Button();
}

} // namespace aurore
