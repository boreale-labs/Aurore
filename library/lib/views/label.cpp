// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#include <yoga/Yoga.h>

#include <cmath>
#include <utility>

#include <aurore/core/application.hpp>
#include <aurore/core/bidi.hpp>
#include <aurore/core/font.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/util.hpp>
#include <aurore/views/label.hpp>

#include "../core/view_attributes.hpp"

namespace aurore
{

#define ELLIPSIS "\u2026"

static size_t strLen(const std::string& str)
{
    size_t res = 0, inc = 0;
    while (inc < str.length())
    {
        if (str[inc] & 0x80)
            if (str[inc] & 0x20)
                if (str[inc] & 0x10)
                    inc += 4;
                else
                    inc += 3;
            else
                inc += 2;
        else
            inc += 1;
        res++;
    }
    return res;
}

static void computeLabelHeight(Label* label, float width, YGMeasureMode widthMode, float height, YGMeasureMode heightMode, YGSize* size, float* originalBounds)
{
    label->setIsWrapping(false);

    float requiredHeight = originalBounds[3] - originalBounds[1];
    if (heightMode == YGMeasureModeUndefined || heightMode == YGMeasureModeAtMost)
    {
        // Grow the label vertically as much as possible
        if (heightMode == YGMeasureModeAtMost)
            size->height = std::min(requiredHeight, height);
        else
            size->height = requiredHeight;
    }
    else if (heightMode == YGMeasureModeExactly)
    {
        size->height = height;
    }
    else
    {
        fatal("Unsupported Label height measure mode: " + std::to_string(heightMode));
    }
}

// The letter spacing of a label while it measures or draws: the other texts of
// the frame have none
class SpacedLetters
{
  public:
    SpacedLetters(NVGcontext* vg, float spacing)
        : vg(vg)
    {
        nvgTextLetterSpacing(vg, spacing);
    }
    ~SpacedLetters() { nvgTextLetterSpacing(this->vg, 0); }
    SpacedLetters(const SpacedLetters&)            = delete;
    SpacedLetters& operator=(const SpacedLetters&) = delete;

  private:
    NVGcontext* vg;
};

static YGSize labelMeasureFunc(YGNodeConstRef node, float width, YGMeasureMode widthMode, float height, YGMeasureMode heightMode)
{
    NVGcontext* vg       = Application::getNVGContext();
    auto* label          = (Label*)YGNodeGetContext(node);
    std::string fullText = label->getFullText();

    YGSize size = {
        .width  = width,
        .height = height,
    };

    // No text: no size but the one imposed (not the room it may take: an
    // empty detail beside a title would take its room)
    if (fullText.empty())
    {
        if (widthMode != YGMeasureModeExactly)
            size.width = 0;
        if (heightMode != YGMeasureModeExactly)
            size.height = 0;
        return size;
    }

    // XXX: workaround for a Yoga bug
    if (widthMode == YGMeasureModeAtMost && (width == 0 || std::isnan(width)))
    {
        widthMode = YGMeasureModeUndefined;
        width     = NAN;
    }

    // A width of 0 is the flex basis of a label that grows into its row: its
    // height is made at the width it ends up with (measured again then), not
    // one character per line, which a row would take for its own height.
    const bool zeroBasis = widthMode == YGMeasureModeExactly && width == 0;
    if (zeroBasis)
    {
        widthMode = YGMeasureModeUndefined;
        width     = NAN;
    }

    // Setup nvg state for the measurements
    nvgFontSize(vg, label->getFullFontSize());
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFontFaceId(vg, label->getFont());
    nvgTextLineHeight(vg, label->getLineHeight());
    const SpacedLetters spaced(vg, label->getLetterSpacing(label->getFullFontSize()));

    // Measure the needed width for the ellipsis
    float bounds[4];
    nvgTextBounds(vg, 0, 0, ELLIPSIS, nullptr, bounds);
    float ellipsisWidth = bounds[2] - bounds[0];
    label->setEllipsisWidth(ellipsisWidth);

    // Measure the needed width for the fullText
    nvgTextBounds(vg, 0, 0, fullText.c_str(), nullptr, bounds);
    float requiredWidth = bounds[2] - bounds[0] - 0.5f;
    label->setRequiredWidth(requiredWidth);

    // XXX: This is an approximation since the given width here may not match the actual final width of the view
    float availableWidth = std::isnan(width) ? std::numeric_limits<float>::max() : width;

    // Width
    if (widthMode == YGMeasureModeUndefined || widthMode == YGMeasureModeAtMost)
    {
        // Grow the label horizontally as much as possible
        if (widthMode == YGMeasureModeAtMost)
            size.width = std::min(requiredWidth, availableWidth);
        else
            size.width = requiredWidth;
    }
    else if (widthMode == YGMeasureModeExactly)
    {
        size.width = width;
    }
    else
    {
        fatal("Unsupported Label width measure mode: " + std::to_string(widthMode));
    }

    // Height
    // Measure the required height, with wrapping

    // Is wrapping necessary and allowed ?
    // (Not when it shrinks to fit instead: on one line at its size or larger.)
    bool fits = false;
    if (availableWidth < requiredWidth && label->isShrinkingToFit() && label->getFullFontSize() > label->getFontSize()
        && !fullText.contains("\n"))
    {
        float small[4];
        nvgFontSize(vg, label->getFontSize());
        nvgTextLetterSpacing(vg, label->getLetterSpacing(label->getFontSize()));
        nvgTextBounds(vg, 0, 0, fullText.c_str(), nullptr, small);
        nvgFontSize(vg, label->getFullFontSize());
        nvgTextLetterSpacing(vg, label->getLetterSpacing(label->getFullFontSize()));
        fits = small[2] - small[0] - 0.5f <= availableWidth;
    }
    if ((availableWidth < requiredWidth || fullText.contains("\n")) && !label->isSingleLine() && !fits)
    {
        float boxBounds[4];
        nvgTextBoxBounds(vg, 0, 0, availableWidth, fullText.c_str(), nullptr, boxBounds);

        float requiredHeight = boxBounds[3] - boxBounds[1];

        // Undefined height mode, always wrap
        if (heightMode == YGMeasureModeUndefined)
        {
            label->setIsWrapping(true);
            size.height = requiredHeight;
        }
        // At most height mode, see if we have enough space
        else if (heightMode == YGMeasureModeAtMost)
        {
            if (height >= requiredHeight)
            {
                label->setIsWrapping(true);
                size.height = requiredHeight;
            }
            else
            {
                computeLabelHeight(label, width, widthMode, height, heightMode, &size, bounds);
            }
        }
        // Exactly mode, see if we have enough space
        else if (heightMode == YGMeasureModeExactly)
        {
            if (height >= requiredHeight)
            {
                label->setIsWrapping(true);
                size.height = height;
            }
            else
            {
                computeLabelHeight(label, width, widthMode, height, heightMode, &size, bounds);
            }
        }
        else
        {
            fatal("Unsupported Label height measure mode: " + std::to_string(heightMode));
        }
    }
    // No wrapping necessary or allowed, return the normal height
    else
    {
        computeLabelHeight(label, width, widthMode, height, heightMode, &size, bounds);
    }

    if (zeroBasis)
        size.width = 0;
    return size;
}

void Label::setCursor(int cursor)
{
    this->cursor       = cursor;
    this->cursor_blink = aurore::getCPUTimeUsec();
}

void Label::setCursorLook(float width, std::optional<NVGcolor> color)
{
    this->cursorWidth = width;
    this->cursorColor = color;
}

void Label::setSelectionLook(NVGcolor background, std::optional<NVGcolor> ink)
{
    this->selectionColor = background;
    this->selectionInk   = ink;
}

void Label::setSelected(bool selected)
{
    if (this->selected == selected)
        return;
    this->selected     = selected;
    this->cursor_blink = aurore::getCPUTimeUsec();
    this->invalidate();
}

const View::CommonAttributes& Label::classAttributes()
{
    static const CommonAttributes table = []
    {
        CommonAttributes reg = View::commonAttributes();

        // Register XML attributes
        reg.registerStringXMLAttribute("text", [](View* self, std::string value)
            { static_cast<Label*>(self)->setText(value); });

        reg.registerFloatXMLAttribute("fontSize", [](View* self, float value)
            { static_cast<Label*>(self)->setFontSize(value); });

        reg.registerFloatXMLAttribute("fontQuality", [](View* self, float value)
            { static_cast<Label*>(self)->setFontQuality(value); });

        reg.registerStringXMLAttribute("fontFamily", [](View* self, std::string value)
            { static_cast<Label*>(self)->setFontFamily(value); });

        reg.registerColorXMLAttribute("textColor", [](View* self, NVGcolor color)
            { static_cast<Label*>(self)->setTextColor(color); });

        reg.registerFloatXMLAttribute("lineHeight", [](View* self, float value)
            { static_cast<Label*>(self)->setLineHeight(value); });

        reg.registerFloatXMLAttribute("fontWeight", [](View* self, float value)
            { static_cast<Label*>(self)->setFontWeight((int)value); });

        reg.registerFloatXMLAttribute("letterSpacing", [](View* self, float value)
            { static_cast<Label*>(self)->setLetterSpacing(value); });

        // The size, the line height and the weight of a role of the profile's type scale
        reg.registerStringXMLAttribute("typeRole", [](View* self, std::string value)
            { static_cast<Label*>(self)->setTypeRole(value); });

        reg.registerBoolXMLAttribute("animated", [](View* self, bool value)
            { static_cast<Label*>(self)->setAnimated(value); });

        reg.registerBoolXMLAttribute("autoAnimate", [](View* self, bool value)
            { static_cast<Label*>(self)->setAutoAnimate(value); });

        reg.registerBoolXMLAttribute("singleLine", [](View* self, bool value)
            { static_cast<Label*>(self)->setSingleLine(value); });

        reg.registerFloatXMLAttribute("cursor", [](View* self, float value)
            { static_cast<Label*>(self)->setCursor(value); });

        AURORE_COMMON_ENUM_XML_ATTRIBUTE(
            "horizontalAlign", HorizontalAlign, static_cast<Label*>(self)->setHorizontalAlign,
            {
                { "left", HorizontalAlign::LEFT },
                { "center", HorizontalAlign::CENTER },
                { "right", HorizontalAlign::RIGHT },
            });

        AURORE_COMMON_ENUM_XML_ATTRIBUTE(
            "verticalAlign", VerticalAlign, static_cast<Label*>(self)->setVerticalAlign,
            {
                { "baseline", VerticalAlign::BASELINE },
                { "top", VerticalAlign::TOP },
                { "center", VerticalAlign::CENTER },
                { "bottom", VerticalAlign::BOTTOM },
            });
        return reg;
    }();
    return table;
}

Label::Label()
{
    Style style = Application::getStyle();

    // Default attributes
    this->font        = Application::getDefaultFont();
    this->fontSize    = style["aurore/label/default_font_size"];
    this->lineHeight  = style["aurore/label/default_line_height"];
    this->fontQuality = 1.0f;
    this->setThemeColor("textColor", "aurore/text");

    this->setHighlightPadding(style["aurore/label/highlight_padding"]);

    // Setup the custom measure function
    YGNodeSetMeasureFunc(this->ygNode, [](YGNodeConstRef node, float width, YGMeasureMode widthMode, float height, YGMeasureMode heightMode)
        {
            // Yoga reads an undefined or negative size as 0, with a warning
            YGSize size = labelMeasureFunc(node, width, widthMode, height, heightMode);
            return YGSize { std::isnan(size.width) ? 0.0f : std::max(size.width, 0.0f), std::isnan(size.height) ? 0.0f : std::max(size.height, 0.0f) }; });

    // Set the max width and height to 100% to avoid overflowing
    // The view will be shortened if the text is too long
    YGNodeStyleSetMaxWidthPercent(this->ygNode, 100);
    YGNodeStyleSetMaxHeightPercent(this->ygNode, 100);

    this->shareAttributes(classAttributes());
}

void Label::setAnimated(bool animated)
{
    // Any alignment: a text that scrolls is wider than its label, so it
    // starts from the left whatever its alignment when it fits
    if (animated == this->animated || this->isWrapping)
        return;

    this->animated = animated;

    this->resetScrollingAnimation();
}

void Label::setAutoAnimate(bool autoAnimate)
{
    this->autoAnimate = autoAnimate;
}

void Label::setHorizontalAlign(HorizontalAlign align)
{
    this->horizontalAlign = align;
}

void Label::setVerticalAlign(VerticalAlign align)
{
    this->verticalAlign = align;
}

void Label::onFocusGained()
{
    View::onFocusGained();

    if (this->autoAnimate)
        this->setAnimated(true);
}

void Label::onFocusLost()
{
    View::onFocusLost();

    if (this->autoAnimate)
        this->setAnimated(false);
}

void Label::onParentFocusGained(View* focusedView)
{
    View::onParentFocusGained(focusedView);

    if (this->autoAnimate)
        this->setAnimated(true);
}

void Label::onParentFocusLost(View* focusedView)
{
    View::onParentFocusLost(focusedView);

    if (this->autoAnimate)
        this->setAnimated(false);
}

void Label::setTextColor(NVGcolor color)
{
    if (this->transitionStyle("textColor", StyleValue::of(color)))
        return;
    this->textColor = color;
}

bool Label::getStyleProperty(const std::string& name, StyleValue* value)
{
    if (name != "textColor")
        return View::getStyleProperty(name, value);
    *value = StyleValue::of(this->textColor);
    return true;
}

bool Label::setStyleProperty(const std::string& name, const StyleValue& value)
{
    if (name != "textColor")
        return View::setStyleProperty(name, value);
    if (value.type != StyleValue::Type::COLOR)
        return false;
    this->setTextColor(value.color);
    return true;
}

bool Label::setBoundText(const std::string& text)
{
    this->setText(text);
    return true;
}

void Label::onTextScaleChanged()
{
    if (YGNodeHasMeasureFunc(this->getYGNode()))
        YGNodeMarkDirty(this->getYGNode());
}

void Label::bindText(Observable<std::string>& text)
{
    this->setText(text.get());
    this->keepSubscription(text.subscribe([this](const std::string& value)
        { this->setText(value); }));
}

std::string Label::STConverter(const std::string& text)
{
#if defined(OPENCC) && not defined(USE_LIBROMFS)
    static bool skip = Application::getLocale() != LOCALE_ZH_HANT && Application::getLocale() != LOCALE_ZH_TW;
    if (skip || !OPENCC_ON)
        return text;
    static opencc::SimpleConverter converter = opencc::SimpleConverter(std::string(AURORE_RESOURCES) + "opencc/s2t.json");
    return converter.Convert(text);
#endif
    return text;
}

void Label::setText(const std::string& logicalText)
{
#ifdef AURORE_USE_FRIBIDI
    // Measured and drawn in display order
    const std::string text = bidiVisual(logicalText);
#else
    const std::string& text = logicalText;
#endif
#ifdef OPENCC
    static bool trans = Application::getLocale() == LOCALE_ZH_HANT || Application::getLocale() == LOCALE_ZH_TW;
    if (trans && OPENCC_ON)
    {
        const std::string converted = Label::STConverter(text);
        // The same text: nothing to lay out again (invalidate() lays the
        // whole screen out).
        if (converted == this->fullText)
            return;
        this->truncatedText = converted;
        this->fullText      = converted;
        this->stringLength  = strLen(this->fullText);
    }
    else
    {
        if (text == this->fullText)
            return;
        this->truncatedText = text;
        this->fullText      = text;
        this->stringLength  = strLen(this->fullText);
    }
    this->invalidate();
#else
    // The same text: nothing to lay out again (invalidate() lays the whole
    // screen out).
    if (text == this->fullText)
        return;
    this->truncatedText = text;
    this->fullText      = text;
    this->stringLength  = strLen(text);

    this->invalidate();
#endif
}

void Label::setSingleLine(bool singleLine)
{
    this->singleLine = singleLine;

    this->invalidate();
}

void Label::setFontSize(float value)
{
    this->fontSize = value;

    this->invalidate();
}

void Label::setFontScale(float scale)
{
    FONT_SCALE = scale;
}

float Label::getFontScale()
{
    return FONT_SCALE;
}

void Label::setFontScaled(bool scaled)
{
    this->fontScaled = scaled;

    this->invalidate();
}

void Label::setFontScaleMax(float max)
{
    if (max == this->fontScaleMax)
        return;
    this->fontScaleMax = max;

    YGNodeMarkDirty(this->ygNode);
    this->invalidate();
}

void Label::setShrinkToFit(bool shrink)
{
    this->shrinkToFit = shrink;

    this->invalidate();
}

void Label::setShrinkToFitMin(float size)
{
    this->shrinkMin = size;
    this->invalidate();
}

bool Label::isShrinkingToFit()
{
    return this->shrinkToFit;
}

float Label::getFullFontSize()
{
    if (!this->fontScaled)
        return this->fontSize;
    return this->fontSize * std::min(FONT_SCALE, this->fontScaleMax);
}

float Label::getDrawnFontSize()
{
    return this->getFullFontSize() * this->fitScale;
}

float Label::textWidth()
{
    return this->shrinkToFit ? this->fittedWidth : this->requiredWidth;
}

void Label::setFontQuality(float value)
{
    this->fontQuality = value;

    this->invalidate();
}

void Label::setLineHeight(float value)
{
    this->lineHeight = value;

    this->invalidate();
}

void Label::setIsWrapping(bool isWrapping)
{
    this->isWrapping = isWrapping;
}

bool Label::isSingleLine()
{
    return this->singleLine;
}

enum NVGalign Label::getNVGVerticalAlign()
{
    switch (this->verticalAlign)
    {
        default:
        case VerticalAlign::BASELINE:
            return NVG_ALIGN_BASELINE;
        case VerticalAlign::TOP:
            return NVG_ALIGN_TOP;
        case VerticalAlign::CENTER:
            return NVG_ALIGN_MIDDLE;
        case VerticalAlign::BOTTOM:
            return NVG_ALIGN_BOTTOM;
    }
}

enum NVGalign Label::getNVGHorizontalAlign()
{
    switch (this->horizontalAlign)
    {
        default:
        case HorizontalAlign::LEFT:
            return NVG_ALIGN_LEFT;
        case HorizontalAlign::CENTER:
            return NVG_ALIGN_CENTER;
        case HorizontalAlign::RIGHT:
            return NVG_ALIGN_RIGHT;
    }
}

// The edit cursor alone, where nvgTextWithCursor and nvgTextBoxWithCursor put it in a text aligned to
// the left (`breakWidth` 0: a single line), with a width, a colour and an opacity of its own
static void drawOwnCaret(NVGcontext* vg, float x, float y, float breakWidth, const std::string& text, int position,
    float fontSize, float lineHeight, float caretWidth, NVGcolor color, float alpha)
{
    const char* start = text.c_str();
    const char* end   = start + text.size();
    if (breakWidth > 0)
    {
        float rowHeight = 0;
        nvgTextMetrics(vg, nullptr, nullptr, &rowHeight);
        NVGtextRow row;
        const char* rest = start;
        while (nvgTextBreakLines(vg, rest, end, breakWidth, &row, 1))
        {
            start = row.start;
            rest  = row.next;
            // The last row keeps what is left: the end of the text
            if (row.size >= position || rest >= end)
            {
                end = row.end;
                break;
            }
            position -= row.size;
            y += rowHeight * lineHeight;
        }
    }

    const char* before = start;
    while (position > 0 && before < end)
    {
        before++;
        while (before < end && (*before & 0xC0) == 0x80)
            before++;
        position--;
    }

    nvgSave(vg);
    // The pen after the text before it: the text drawn again, seen through
    nvgFillColor(vg, nvgRGBAf(0, 0, 0, 0));
    const float pen = before > start ? nvgText(vg, x, y, start, before) : x;
    color.a *= alpha;
    nvgFillColor(vg, color);
    nvgBeginPath(vg);
    nvgRect(vg, pen, y, caretWidth, fontSize);
    nvgFill(vg);
    nvgRestore(vg);
}

// Behind the text, on each of its lines
void Label::drawSelection(NVGcontext* vg, float x, float y, float width)
{
    NVGcolor color = this->selectionColor.value_or(this->textColor);
    if (!this->selectionColor)
        color.a *= 0.25f;
    const float align = this->horizontalAlign == HorizontalAlign::LEFT ? 0.0f : this->horizontalAlign == HorizontalAlign::CENTER ? 0.5f
                                                                                                                                 : 1.0f;
    float rowHeight   = 0;
    nvgTextMetrics(vg, nullptr, nullptr, &rowHeight);
    // As much above the letters as below, where the lines are spaced out
    y -= rowHeight * (this->lineHeight - 1) / 2;
    rowHeight *= this->lineHeight;

    nvgBeginPath(vg);
    const std::string& text = this->isWrapping ? this->fullText : this->truncatedText;
    const char* rest        = text.c_str();
    const char* end         = rest + text.size();
    NVGtextRow row;
    while (nvgTextBreakLines(vg, rest, end, this->isWrapping ? width : 1e6f, &row, 1))
    {
        nvgRect(vg, x + (width - row.width) * align, y, row.width, rowHeight);
        y += rowHeight;
        rest = row.next;
    }
    nvgFillColor(vg, a(color));
    nvgFill(vg);
}

void Label::draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx)
{
    if (width == 0)
        return;

    enum NVGalign horizAlign = this->getNVGHorizontalAlign();
    enum NVGalign vertAlign  = this->getNVGVerticalAlign();
    int cursor_position      = -1;
    float caretAlpha         = 1.0f;
    const bool ownCaret      = horizAlign == NVG_ALIGN_LEFT && (this->cursorColor || this->cursorWidth != 1.0f);

    nvgFontSize(vg, this->getDrawnFontSize());
    nvgTextAlign(vg, horizAlign | vertAlign);
    nvgFontFaceId(vg, this->getFont());
    nvgFontQuality(vg, this->fontQuality);
    nvgTextLineHeight(vg, this->lineHeight);
    const SpacedLetters spaced(vg, this->getLetterSpacing(this->getDrawnFontSize()));

    const bool selected = this->selected && !this->fullText.empty() && !this->animating;
    if (selected)
    {
        const float drawn = this->getDrawnFontSize() * this->lineHeight;
        const float top   = this->isWrapping || vertAlign == NVG_ALIGN_TOP ? y : vertAlign == NVG_ALIGN_BOTTOM ? y + height - drawn
                                                                                                               : y + (height - drawn) / 2;
        this->drawSelection(vg, x, top, width);
    }
    nvgFillColor(vg, a(selected ? this->selectionInk.value_or(this->textColor) : this->textColor));

    // Edit cursor: blinking, or still with the motion reduced
    if (!selected && this->cursor >= std::to_underlying(CursorPosition::END))
    {
        const CaretBlink& blink = Application::getCaretBlink();
        const int64_t elapsed   = aurore::getCPUTimeUsec() - cursor_blink;
        bool still              = Application::getReduceMotion();
        // The cursor blinks between frames nothing else asks for
        if (!still && blink.movesAfter(elapsed))
            Application::requestRedraw();
        caretAlpha = still ? 1.0f : blink.alphaAt(elapsed);
        // Faded, or with a look of its own, it is drawn apart from the text: only where the pen can be followed, from the left
        if (caretAlpha < 1.0f && horizAlign != NVG_ALIGN_LEFT)
            caretAlpha = caretAlpha < 0.5f ? 0.0f : 1.0f;
        if (caretAlpha > 0.0f)
        {
            cursor_position = this->cursor;
            // At the end: after the last character drawn
            if (this->cursor == std::to_underlying(CursorPosition::END))
            {
                const std::string& drawn = this->animating || this->isWrapping ? this->fullText : this->truncatedText;
                cursor_position          = 0;
                for (unsigned char c : drawn)
                    cursor_position += (c & 0xC0) != 0x80;
            }
        }
    }

    const bool apart = caretAlpha < 1.0f || ownCaret;

    // Animated text
    if (this->animating)
    {
        nvgSave(vg);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | vertAlign);
        // Cut on its sides only: what a letter has above or below its line of 1 em is kept, half a line at most
        const float line    = this->getDrawnFontSize() * lineHeight;
        const float clipped = std::max(line, height);
        nvgIntersectScissor(vg, x, y - line / 2, width, clipped + line);

        float baseX   = x - this->scrollingAnimation;
        float spacing = style["aurore/label/scrolling_animation_spacing"];

        nvgText(vg, baseX, y + height / 2.0f, this->fullText.c_str(), nullptr);

        if (this->scrollingAnimation > 0)
            nvgText(vg, baseX + this->textWidth() + spacing, y + height / 2.0f, this->fullText.c_str(), nullptr);

        nvgRestore(vg);
    }
    // Wrapped text
    else if (this->isWrapping)
    {
        nvgTextAlign(vg, horizAlign | NVG_ALIGN_TOP);
        nvgTextBoxWithCursor(vg, x, y, width, this->fullText.c_str(), nullptr, apart ? -1 : cursor_position);
        if (apart && cursor_position >= 0)
            drawOwnCaret(vg, x, y, width, this->fullText, cursor_position, this->getDrawnFontSize(), this->lineHeight, this->cursorWidth, a(this->cursorColor.value_or(this->textColor)), caretAlpha);
    }
    // Truncated text
    else
    {
        float textX = x;
        float textY = y;

        if (horizAlign == NVG_ALIGN_CENTER)
            textX += width / 2;
        else if (horizAlign == NVG_ALIGN_RIGHT)
            textX += width;

        if (vertAlign == NVG_ALIGN_MIDDLE || vertAlign == NVG_ALIGN_BASELINE)
            textY += height / 2.0f;
        else if (vertAlign == NVG_ALIGN_BOTTOM)
            textY += height;

        nvgTextWithCursor(vg, textX, textY, this->truncatedText.c_str(), nullptr, apart ? -1 : cursor_position);
        if (apart && cursor_position >= 0)
            drawOwnCaret(vg, textX, textY, 0, this->truncatedText, cursor_position, this->getDrawnFontSize(), this->lineHeight, this->cursorWidth, a(this->cursorColor.value_or(this->textColor)), caretAlpha);
    }
}

void Label::stopScrollingAnimation()
{
    // Extra check to avoid stopping inexisting timers on labels that
    // are never animated
    if (!this->animating)
        return;

    this->scrollingTimer.stop();
    this->scrollingTimer.reset();

    this->scrollingAnimation = 0.0f;

    this->animating = false;
}

void Label::onScrollTimerFinished()
{
    // Reduced motion: the text stays cut, it does not scroll
    if (Application::getReduceMotion())
        return;

    Style style = Application::getStyle();

    // Step 2: actual scrolling animation
    float target   = this->textWidth() + style["aurore/label/scrolling_animation_spacing"];
    float duration = target / style["aurore/animations/label_scrolling_speed"];

    this->scrollingAnimation.reset();

    this->scrollingAnimation.addStep(target, duration, EasingFunction::linear);

    this->scrollingAnimation.setEndCallback([this](bool finished)
        {
        // Start over if the scrolling animation ended naturally
        if (finished)
            this->startScrollTimer(); });

    this->scrollingAnimation.start();

    this->animating = true;
}

void Label::startScrollTimer()
{
    if (Application::getReduceMotion())
        return;

    Style style = Application::getStyle();

    // Step 1: timer before starting to scroll
    this->scrollingAnimation = 0.0f;

    this->scrollingTimer.reset();

    this->scrollingTimer.setDuration(style["aurore/animations/label_scrolling_timer"]);

    this->scrollingTimer.setEndCallback([this](bool finished)
        { this->onScrollTimerFinished(); });

    this->scrollingTimer.start();

    this->animating = true;
}

void Label::resetScrollingAnimation()
{
    // Stop it
    this->stopScrollingAnimation();

    // Restart it if it needs to be
    if (this->animated)
    {
        float width = this->getWidth();

        // Hidden or empty, it has nothing to scroll, whatever it measured before
        if (width > 0 && !this->fullText.empty() && width < this->textWidth())
            this->startScrollTimer();
    }
}

void Label::onLayout()
{
    float width = this->getWidth();

    if (width == 0)
    {
        this->resetScrollingAnimation();
        return;
    }

    // Yoga may take the final size from its cache after measuring at another
    // one: the last measure then says nothing of this layout. A text whose
    // lines all fit in the size it got wraps (1 px: sizes are rounded).
    if (!this->isWrapping && !this->singleLine && !this->shrinkToFit && !this->fullText.empty()
        && (width < this->requiredWidth || this->fullText.contains("\n")))
    {
        auto vg = Application::getNVGContext();
        nvgFontSize(vg, this->getFullFontSize());
        nvgFontFaceId(vg, this->getFont());
        nvgTextLineHeight(vg, this->lineHeight);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        const SpacedLetters spaced(vg, this->getLetterSpacing(this->getFullFontSize()));
        float box[4];
        nvgTextBoxBounds(vg, 0, 0, width, this->fullText.c_str(), nullptr, box);
        if (this->getHeight() + 1.0f >= box[3] - box[1])
            this->isWrapping = true;
    }

    // Too narrow for its larger text: smaller, down to the size asked
    // (requiredWidth is measured at the full size).
    float required = this->requiredWidth;
    this->fitScale = 1.0f;
    if (this->shrinkToFit && !this->fullText.empty() && width < required && !this->isWrapping)
    {
        const float full  = this->getFullFontSize();
        const float floor = this->shrinkMin > 0 ? std::min(this->shrinkMin, this->fontSize) : this->fontSize;
        if (full > floor)
        {
            auto vg = Application::getNVGContext();
            nvgFontFaceId(vg, this->getFont());
            nvgTextLineHeight(vg, this->lineHeight);
            nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
            float bounds[4];
            float size = std::max(floor, full * width / required);
            for (;;)
            {
                nvgFontSize(vg, size);
                const SpacedLetters spaced(vg, this->getLetterSpacing(size));
                nvgTextBounds(vg, 0, 0, this->fullText.c_str(), nullptr, bounds);
                required = bounds[2] - bounds[0] - 0.5f;
                if (required <= width || size <= floor)
                    break;
                size = std::max(floor, size - 0.25f);
            }
            this->fitScale = size / full;
        }
    }
    this->fittedWidth = required;

    this->cutText();

    this->resetScrollingAnimation(); // either stops it or restarts it with the new text
}

void Label::cutText()
{
    float width = this->getWidth();
    if (this->horizontalAlign == HorizontalAlign::RIGHT)
        width += this->roomOnTheLeft;

    // Prebake clipping
    if (!this->fullText.empty() && width < this->fittedWidth && !this->isWrapping)
    {
        // Compute the position of the ellipsis (in chars), should the string be truncated
        // Cannot do it in the measure function because the margins are not applied yet there
        auto vg = Application::getNVGContext();
        nvgFontSize(vg, this->getDrawnFontSize());
        // From the left whatever the label's alignment: aligned right, every
        // position is negative (half of them centered) and nothing is cut
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
        nvgFontFaceId(vg, this->getFont());
        nvgTextLineHeight(vg, this->lineHeight);
        const SpacedLetters spaced(vg, this->getLetterSpacing(this->getDrawnFontSize()));

        std::vector<NVGglyphPosition> positions;
        positions.resize(stringLength);
        nvgTextGlyphPositions(vg, 0, 0, fullText.c_str(), nullptr, positions.data(), stringLength);

        const char* start   = fullText.c_str();
        this->truncatedText = fullText;
        for (auto& i : positions)
        {
            if (i.str == start)
                continue;
            if (i.str >= start + fullText.size())
                break;
            if (i.maxx + this->ellipsisWidth > width)
            {
                this->truncatedText = fullText.substr(0, i.str - start) + ELLIPSIS;
                break;
            }
        }
    }
    else
    {
        this->truncatedText = this->fullText;
    }
}

void Label::setRoomOnTheLeft(float room)
{
    if (room == this->roomOnTheLeft)
        return;
    this->roomOnTheLeft = room;
    // Its box does not change: nothing to lay out again
    if (this->getWidth() > 0)
        this->cutText();
}

float Label::getDrawnWidth()
{
    if (this->isWrapping || this->horizontalAlign != HorizontalAlign::LEFT)
        return this->getWidth();
    return std::min(this->getWidth(), this->textWidth());
}

void Label::setFont(int font)
{
    if (font == FONT_INVALID || font == this->font)
        return;

    this->font = font;
    this->invalidate();
}

bool Label::setFontFamily(const std::string& name)
{
    int font = Application::getFont(name);
    if (font == FONT_INVALID)
    {
        Logger::warning("Label: no font loaded as \"{}\"", name);
        return false;
    }

    this->setFont(font);
    return true;
}

int Label::getFont()
{
    return this->fontWeight == 400 ? this->font : Application::getFontForWeight(this->font, this->fontWeight);
}

void Label::setFontWeight(int weight)
{
    weight = type_scale::clampWeight(weight);
    if (weight == this->fontWeight)
        return;
    this->fontWeight = weight;
    this->invalidate();
}

void Label::setLetterSpacing(std::optional<float> spacing)
{
    if (spacing == this->letterSpacing)
        return;
    this->letterSpacing = spacing;
    this->invalidate();
}

float Label::getLetterSpacing(float fontSize)
{
    const float spacing = this->letterSpacing.value_or(Application::getLetterSpacing(this->fontSize, this->fontWeight));
    return spacing == 0.0f || this->fontSize <= 0.0f ? 0.0f : spacing * fontSize / this->fontSize;
}

int Label::getFontWeight()
{
    return this->fontWeight;
}

void Label::setTypeRole(const std::string& name)
{
    if (!type_scale::isRole(name))
    {
        Logger::warning("Label: \"{}\" is not a type role", name);
        return;
    }
    const type_scale::Role role = Application::getTypeRole(name);
    this->typeRole              = name;
    this->setFontSize(role.size);
    this->setLineHeight(role.lineRatio());
    this->setFontWeight(role.weight);
}

const std::string& Label::getTypeRole()
{
    return this->typeRole;
}

float Label::getFontSize()
{
    return this->fontSize;
}

float Label::getFontQuality()
{
    return this->fontQuality;
}

float Label::getLineHeight()
{
    return this->lineHeight;
}

NVGcolor Label::getTextColor()
{
    return this->textColor;
}

std::string Label::getFullText()
{
    return this->fullText;
}

bool Label::isTruncated()
{
    return this->truncatedText != this->fullText;
}

void Label::setRequiredWidth(float requiredWidth)
{
    this->requiredWidth = requiredWidth;
}

void Label::setEllipsisWidth(float ellipsisWidth)
{
    this->ellipsisWidth = ellipsisWidth;
}

Label::~Label()
{
    this->stopScrollingAnimation();
}

View* Label::create()
{
    return new Label();
}

} // namespace aurore
