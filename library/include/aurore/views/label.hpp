// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <optional>

#include <aurore/core/animation.hpp>
#include <aurore/core/observable.hpp>
#include <aurore/core/timer.hpp>
#include <aurore/core/view.hpp>
#ifdef OPENCC
#define Opencc_BUILT_AS_STATIC
#include <opencc.h>
#endif

namespace aurore
{

/// Where a label's lines sit across its width.
enum class HorizontalAlign
{
    LEFT,
    CENTER,
    RIGHT,
};

/// Where a label's text sits in its height.
enum class VerticalAlign
{
    BASELINE,
    TOP,
    CENTER,
    BOTTOM,
};

/// An edit cursor's place in a label's text (Label::setCursor).
enum class CursorPosition
{
    UNSET = -2,
    END   = -1,
    START = 0,
};

/// Some text. The Label will automatically grow as much as possible.
/// If there is enough space, the label dimensions will fit the text.
/// If there is not enough horizontal space available, it will wrap and expand its height.
/// If there is not enough vertical space available to wrap, the text will be truncated instead.
/// The truncated text will animate if the Label or one of its parents is focused.
/// Animation will be disabled if the alignment is other than LEFT.
/// Warning: to wrap, the label width MUST be constrained
class Label : public View
{
  public:
    /// An empty label in the default font, size and colour.
    Label();
    ~Label() override;

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void onLayout() override;
    void onFocusGained() override;
    void onFocusLost() override;
    void onParentFocusGained(View* focusedView) override;
    void onParentFocusLost(View* focusedView) override;

    /**
     * Sets the text of the label.
     */
    virtual void setText(const std::string& text);

    /**
     * Sets the alignment of the text inside
     * the view. Will not move the view, only
     * the text inside.
     *
     * Default is CENTER.
     */
    void setHorizontalAlign(HorizontalAlign align);

    /**
     * Sets the alignment of the text inside
     * the view. Will not move the view, only
     * the text inside.
     *
     * Only applies to single-line labels.
     *
     * Default is CENTER.
     */
    void setVerticalAlign(VerticalAlign align);

    /// The font size asked, in layout units (drawn times the font scale).
    void setFontSize(float value);
    /// Every label drawn `scale` times its size (1 by default), but those
    /// that keep theirs (setFontScaled(false)). It can change at any time:
    /// the labels then need laying out again (their nodes marked dirty).
    /// getFontSize() gives the size asked. Application::setTextScale does
    /// both.
    static void setFontScale(float scale);
    /// See setFontScale().
    static float getFontScale();
    /// false: this label keeps its size whatever the font scale.
    void setFontScaled(bool scaled);
    /// This label drawn at most `max` times its size, whatever the scale
    /// (with a scale of 1, as asked: nothing changes).
    void setFontScaleMax(float max);
    /// A single line its box is too narrow for, at a scale above 1: drawn
    /// smaller until it fits, never below the size asked (then cut as
    /// before), rather than wrapped. Nothing changes at a scale of 1.
    void setShrinkToFit(bool shrink);
    /// See setShrinkToFit().
    bool isShrinkingToFit();
    /// With shrinkToFit: drawn as small as `size`, under the size asked and at
    /// any scale, before being cut (0, the default: the size asked).
    void setShrinkToFitMin(float size);
    /// The size it is drawn at, and the same before any shrinking to fit
    /// (what the text is measured at).
    float getDrawnFontSize();
    float getFullFontSize();
    /// nanovg's quality for the glyphs (1 by default).
    void setFontQuality(float value);
    /// The height of a line, as a multiple of the font size.
    void setLineHeight(float value);
    /// The text's colour (setThemeColor follows a theme key instead).
    void setTextColor(NVGcolor color);

    /// The font this label is drawn with (the app's default one unless set):
    /// by its id, or by the name it was loaded under (Application::loadFont*).
    /// A name not loaded leaves the font as it was. XML: fontFamily="name".
    void setFont(int font);
    bool setFontFamily(const std::string& name);

    /// The font id the label draws with (the face of its weight when the font has one).
    int getFont();

    /**
     * The weight of the text, 100 to 900 (400 by default), rounded to the
     * hundred. Drawn with the font's own face at that weight: a variable
     * font's axis, or the static face a platform registered
     * (Application::getFontForWeight); a font with one weight is drawn as it
     * is. XML: fontWeight="600".
     */
    void setFontWeight(int weight);
    int getFontWeight();

    /**
     * The space added after each letter, in the units of the font size; it grows
     * with the font scale. Without one, the platform's own for a text of this
     * size and weight (the `tracking` of a profile's `[type]`, docs/profiles.md):
     * nothing on most. XML: letterSpacing="0.5".
     */
    void setLetterSpacing(std::optional<float> spacing);
    /// The space as drawn at `fontSize`, the font scale and a shrinking to fit counted
    float getLetterSpacing(float fontSize);

    /**
     * Takes the size, line height and weight of a role of the profile's type
     * scale (`caption`, `label`, `body`, `body_strong`, `subtitle`, `title`,
     * `title_large`: docs/profiles.md, `[type]`). Later setFontSize,
     * setLineHeight and setFontWeight calls change it again. XML: typeRole="title".
     */
    void setTypeRole(const std::string& name);
    const std::string& getTypeRole();
    /// The font size asked, before the font scale.
    float getFontSize();
    float getFontQuality();
    float getLineHeight();
    NVGcolor getTextColor();

    /// The width the text takes on one line, at the size it is drawn
    float getTextWidth() { return this->textWidth(); }

    /// The whole text, as set (not cut to fit).
    std::string getFullText();

    bool getStyleProperty(const std::string& name, StyleValue* value) override;
    bool setStyleProperty(const std::string& name, const StyleValue& value) override;
    bool setBoundText(const std::string& text) override;
    void onTextScaleChanged() override;

    /// Its own Observable: the label shows its value, now and at each change,
    /// as long as it lives.
    void bindText(Observable<std::string>& text);
    /// The text as laid out does not fit: it is drawn cut, with an ellipsis.
    bool isTruncated();

    /// Makes a label for XML (`<aurore:Label>`).
    static View* create();

    /**
     * Free room beside the label, on its left: a text aligned to the right that
     * is too long for the label is drawn over it before being cut. Set by a view
     * that knows what is next to its label, once laid out (DetailCell). 0 by
     * default; without effect on the other alignments.
     */
    void setRoomOnTheLeft(float room);
    /// How far the text drawn goes from the label's left edge: the text's width
    /// when it is shorter than the label, on one line and aligned to the left,
    /// else the label's.
    float getDrawnWidth();

    /// Set by the measure function: the width the text needs on one line.
    void setRequiredWidth(float requiredWidth);
    /// Set by the measure function: the width of the ellipsis.
    void setEllipsisWidth(float ellipsisWidth);

    /**
     * If an "animated" label is too large to fit its bounds, the full text will
     * be displayed in a scrolling animation instead of being truncated
     * with an ellipsis ("...").
     *
     * Unless the autoAnimate flag is set to false, a label will automatically
     * be set to "animated" if it is focused or if one of its parent is.
     */
    void setAnimated(bool animated);

    /**
     * Controls whether focus changes automatically animates the label or not.
     * Doesn't stop the ongoing animation should there be one.
     */
    void setAutoAnimate(bool autoAnimate);

    /**
     * A single-line label will not wrap and increase its
     * height, even if the remaining vertical space allows it.
     *
     * Instead, it will always be truncated (if too large) to fit the horizontal space.
     */
    void setSingleLine(bool singleLine);

    /// See setSingleLine().
    bool isSingleLine();

    /**
     * Internal flag set by the measure function.
     */
    void setIsWrapping(bool isWrapping);

    /**
     * Simplified Chinese to Traditional Chinese
     */
    static std::string STConverter(const std::string& text);

    static inline bool OPENCC_ON   = true; ///< STConverter() applied to Traditional Chinese text
    static inline float FONT_SCALE = 1.0f; ///< The font scale (setFontScale())
    /// Draws a blinking edit cursor before the byte `cursor` (CursorPosition::END: at the end; UNSET: none).
    void setCursor(int cursor);

    /// The cursor's width, and its colour (nullopt: the text's). 1 by default.
    void setCursorLook(float width, std::optional<NVGcolor> color = std::nullopt);

    /// Shows the whole text as selected: `background` behind it, the text in
    /// `ink` (nullopt: its own colour), no cursor. See setSelected().
    void setSelectionLook(NVGcolor background, std::optional<NVGcolor> ink = std::nullopt);
    void setSelected(bool selected);
    bool isSelected() const { return this->selected; }

  protected:
    /// The XML attributes of every view and of this class, one table for the
    /// process (View::shareAttributes()).
    static const CommonAttributes& classAttributes();

    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::LABEL; }
    std::string getDefaultAccessibilityLabel() override { return this->getFullText(); }

    std::string truncatedText;
    std::string fullText;

    int font;
    int fontWeight = 400;
    std::optional<float> letterSpacing;
    std::string typeRole;
    float fontSize;
    bool fontScaled    = true;
    float fontScaleMax = 1e6f;
    bool shrinkToFit   = false;
    float shrinkMin    = 0; ///< setShrinkToFitMin
    float fitScale     = 1.0f; ///< from onLayout, when shrinkToFit
    float fittedWidth  = 0; ///< the text's width at that scale
    float textWidth(); ///< the text's width as drawn
    void cutText(); ///< truncatedText, from the width laid out
    float lineHeight;
    float fontQuality;

    NVGcolor textColor;

    float requiredWidth    = 0;
    unsigned ellipsisWidth = 0;
    float roomOnTheLeft    = 0; ///< setRoomOnTheLeft
    size_t stringLength    = 0;

    bool singleLine = false;
    bool isWrapping = false;

    bool autoAnimate  = true;
    bool animated     = false; ///< should it animate?
    bool animating    = false; ///< currently animating?
    int cursor        = -2;
    Time cursor_blink = 0;
    float cursorWidth = 1;
    std::optional<NVGcolor> cursorColor;
    bool selected = false;
    std::optional<NVGcolor> selectionColor; ///< the text's, seen through, until setSelectionLook
    std::optional<NVGcolor> selectionInk;
    void drawSelection(NVGcontext* vg, float x, float y, float width);

    Timer scrollingTimer;
    Animatable scrollingAnimation;

    void stopScrollingAnimation();
    void resetScrollingAnimation();

    void startScrollTimer();
    void onScrollTimerFinished();

    HorizontalAlign horizontalAlign = HorizontalAlign::LEFT;
    VerticalAlign verticalAlign     = VerticalAlign::CENTER;

    enum NVGalign getNVGHorizontalAlign();
    enum NVGalign getNVGVerticalAlign();
};

} // namespace aurore
