// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/bind.hpp>
#include <aurore/core/box.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/state_layer.hpp>

namespace aurore
{

// Style and colors of different buttons styles
// Border color entries can be empty if thickness is 0
// Highlight padding can be empty
// Background color entries can be empty
// Border thickness can be empty
// The rest is mandatory
typedef struct ButtonStyle
{
    // Regular values
    ShadowType shadowType;
    bool hideHighlightBackground;

    // Style entries
    std::string highlightPadding;
    std::string borderThickness;

    // Theme entries
    std::string enabledBackgroundColor;
    std::string enabledLabelColor;
    std::string enabledBorderColor;

    std::string disabledBackgroundColor;
    std::string disabledLabelColor;
    std::string disabledBorderColor;

    /// Under a platform's button (the `button` slot), drawn as its primary one with this
    /// style's colours: what removes something. A translucent background keeps
    /// libadwaita's .destructive-action.
    bool filled = false;
} ButtonStyle;

// primary action button (different background color than default, to catch the eye)
inline const ButtonStyle BUTTONSTYLE_PRIMARY = {
    .shadowType              = ShadowType::GENERIC,
    .hideHighlightBackground = true,

    .highlightPadding = "aurore/button/primary_highlight_padding",
    .borderThickness  = "",

    .enabledBackgroundColor = "aurore/button/primary_enabled_background",
    .enabledLabelColor      = "aurore/button/primary_enabled_text",
    .enabledBorderColor     = "",

    .disabledBackgroundColor = "aurore/button/primary_disabled_background",
    .disabledLabelColor      = "aurore/button/primary_disabled_text",
    .disabledBorderColor     = "",
};

// between primary and default - text color is different, background color is the same
inline const ButtonStyle BUTTONSTYLE_HIGHLIGHT = {
    .shadowType              = ShadowType::GENERIC,
    .hideHighlightBackground = true,

    .highlightPadding = "",
    .borderThickness  = "",

    .enabledBackgroundColor = "aurore/button/default_enabled_background",
    .enabledLabelColor      = "aurore/button/highlight_enabled_text",
    .enabledBorderColor     = "",

    .disabledBackgroundColor = "aurore/button/default_disabled_background",
    .disabledLabelColor      = "aurore/button/highlight_disabled_text",
    .disabledBorderColor     = "",
};

// default, plain button
inline const ButtonStyle BUTTONSTYLE_DEFAULT = {
    .shadowType              = ShadowType::GENERIC,
    .hideHighlightBackground = true,

    .highlightPadding = "",
    .borderThickness  = "",

    .enabledBackgroundColor = "aurore/button/default_enabled_background",
    .enabledLabelColor      = "aurore/button/default_enabled_text",
    .enabledBorderColor     = "",

    .disabledBackgroundColor = "aurore/button/default_disabled_background",
    .disabledLabelColor      = "aurore/button/default_disabled_text",
    .disabledBorderColor     = "",
};

// text and a border
inline const ButtonStyle BUTTONSTYLE_BORDERED = {
    .shadowType              = ShadowType::NONE,
    .hideHighlightBackground = false,

    .highlightPadding = "",
    .borderThickness  = "aurore/button/border_thickness",

    .enabledBackgroundColor = "",
    .enabledLabelColor      = "aurore/button/default_enabled_text",
    .enabledBorderColor     = "aurore/button/enabled_border_color",

    .disabledBackgroundColor = "",
    .disabledLabelColor      = "aurore/button/default_disabled_text",
    .disabledBorderColor     = "aurore/button/disabled_border_color",
};

// only text
inline const ButtonStyle BUTTONSTYLE_BORDERLESS = {
    .shadowType              = ShadowType::NONE,
    .hideHighlightBackground = false,

    .highlightPadding = "",
    .borderThickness  = "",

    .enabledBackgroundColor = "",
    .enabledLabelColor      = "aurore/button/default_enabled_text",
    .enabledBorderColor     = "",

    .disabledBackgroundColor = "",
    .disabledLabelColor      = "aurore/button/default_disabled_text",
    .disabledBorderColor     = "",
};

// only text, in the accent: Material's text button, the buttons of its dialogs
inline const ButtonStyle BUTTONSTYLE_TEXT = {
    .shadowType              = ShadowType::NONE,
    .hideHighlightBackground = true,

    .highlightPadding = "",
    .borderThickness  = "",

    .enabledBackgroundColor = "",
    .enabledLabelColor      = "aurore/button/highlight_enabled_text",
    .enabledBorderColor     = "",

    .disabledBackgroundColor = "",
    .disabledLabelColor      = "aurore/button/highlight_disabled_text",
    .disabledBorderColor     = "",
};

enum class ButtonState
{
    ENABLED = 0, // the user can select and click on the button
    DISABLED, // the user can select but not click on the button (greyed out)
};

// A button
class Button : public Box
{
  public:
    Button();

    void onFocusGained() override;
    void onLayout() override;
    void onFocusLost() override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    static View* create();

    /**
     * Sets the style of the button. can be a pointer to one of the
     * BUTTONSTYLE constants or any other user created style.
     */
    void setStyle(const ButtonStyle* style);

    /**
     * Sets the state of the button.
     */
    void setState(ButtonState state);

    /**
     * Gets the state of the button.
     */
    ButtonState getState();

    /**
     * Sets the text of the button.
     */
    void setText(std::string text);

    /**
     * Sets the font sise of the button.
     */
    void setFontSize(float value);

    /**
     * Override style text color of the button.
     */
    void setTextColor(NVGcolor color);

    /**
     * Returns the text of the button
     */
    std::string getText();

    // textColor: its label's.
    bool getStyleProperty(const std::string& name, StyleValue* value) override;
    bool setStyleProperty(const std::string& name, const StyleValue& value) override;
    bool setBoundText(const std::string& text) override;

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::BUTTON; }
    std::string getDefaultAccessibilityLabel() override { return this->getText(); }
    // The label inside the button, for views that build on it
    Label* getLabelView() { return this->label; }
    // The platform whose button this one is drawn as (the profile's `button` slot)
    ControlKit getControlKit() const { return this->kit; }

  private:
    const ButtonStyle* style = &BUTTONSTYLE_DEFAULT;
    ButtonState state        = ButtonState::ENABLED;

    NVGcolor textColor;
    bool textColorOverritten = false;
    bool pill                = false; ///< the profile's "pill" button variant (see onLayout)

    /// The fill a toolkit's variant ("fluent", "adwaita", "breeze", "material") draws itself, with its states
    enum class Fill
    {
        NONE, ///< another variant, or a style with colours of its own
        PLAIN,
        ACCENT,
        OUTLINE, ///< "material" only, as the next
        TEXT,
    };
    ControlKit kit = ControlKit::NONE; ///< the toolkit the profile's button variant names
    Fill fill      = Fill::NONE;
    ControlTransition hover, press;
    StateLayer layer; ///< "material"'s hover and ripple

    void applyStyle();
    void drawFluent(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawAdwaita(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawMaterial(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawBreeze(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);

    AURORE_BIND(Label, label, "aurore/button/label");
};

} // namespace aurore
