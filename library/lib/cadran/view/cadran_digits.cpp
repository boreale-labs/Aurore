// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/view/cadran_digits.hpp>

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

namespace
{
constexpr float ROLL_US = 240000.0f; // a digit's roll, in µs
} // namespace

CadranDigits::CadranDigits()
{
    this->setThemeColor("textColor", "aurore/text");
    this->font = aurore::Application::getFont("cadran/digits");
    if (this->font == aurore::FONT_INVALID)
        this->font = aurore::Application::getDefaultFont();
    this->setFocusable(false);
    this->registerStringXMLAttribute("text", [this](std::string value)
        { this->setText(value); });
    this->registerFloatXMLAttribute("fontSize", [this](float value)
        { this->setFontSize(value); });
    this->registerColorXMLAttribute("textColor", [this](NVGcolor value)
        { this->setTextColor(value); });
    this->registerFloatXMLAttribute("fitWidth", [this](float value)
        { this->setFitWidth(value); });
    this->registerBoolXMLAttribute("fitParent", [this](bool value)
        { this->setFitParent(value); });
    this->registerBoolXMLAttribute("followsTextSize", [this](bool value)
        { this->setFollowsTextSize(value); });
    this->measure();
}

void CadranDigits::setText(const std::string& value)
{
    // A text shown, replaced by another: the old one rolls out as the new
    // one rolls in (not the first text, nor a placeholder's dash).
    if (value != this->text && this->rolls && this->drawn && !this->text.empty() && this->text != "\u2014" && effects::motion())
    {
        this->leaving      = this->text;
        this->leaving_size = this->drawSize;
        this->roll_since   = motion::now();
    }
    this->text = value;
    this->measure();
}

void CadranDigits::setRolls(bool on) { this->rolls = on; }

void CadranDigits::setFontSize(float value)
{
    this->fontSize = value;
    this->measure();
}

void CadranDigits::setTextFont(int weight)
{
    this->font    = aurore::Application::getFontForWeight(aurore::Application::getDefaultFont(), weight);
    this->spacing = 0.0f;
    this->measure();
}

bool CadranDigits::setFace(const std::string& name, float letters)
{
    const int face = aurore::Application::getFont(name);
    if (face == aurore::FONT_INVALID)
        return false;
    this->font    = face;
    this->spacing = letters;
    this->measure();
    return true;
}

void CadranDigits::setTextColor(NVGcolor value)
{
    if (!this->transitionStyle("textColor", aurore::StyleValue::of(value)))
        this->color = value;
}

bool CadranDigits::getStyleProperty(const std::string& name, aurore::StyleValue* value)
{
    if (name != "textColor")
        return aurore::View::getStyleProperty(name, value);
    *value = aurore::StyleValue::of(this->color);
    return true;
}

bool CadranDigits::setStyleProperty(const std::string& name, const aurore::StyleValue& value)
{
    if (name != "textColor")
        return aurore::View::setStyleProperty(name, value);
    if (value.type != aurore::StyleValue::Type::COLOR)
        return false;
    this->setTextColor(value.color);
    return true;
}

void CadranDigits::setFollowsTextSize(bool follows)
{
    this->followsTextSize = follows;
    this->measure();
}

void CadranDigits::setFitWidth(float width)
{
    this->fitWidth = width;
    this->measure();
}

void CadranDigits::setFitParent(bool fit) { this->fitParent = fit; }

void CadranDigits::setSmallUnits(bool small)
{
    this->smallUnits = small;
    this->measure();
}

namespace
{
constexpr float UNIT_SHARE = 0.5f; // a word's size beside the figures
} // namespace

template <typename Fn>
void CadranDigits::eachRun(std::string_view of, Fn&& fn) const
{
    auto is_figure = [](char c)
    { return c >= '0' && c <= '9'; };
    if (!this->smallUnits || std::none_of(of.begin(), of.end(), is_figure))
    {
        fn(of, true);
        return;
    }
    std::size_t from = 0;
    for (std::size_t i = 1; i <= of.size(); i++)
    {
        // A word's UTF-8 bytes stay together: none is a figure
        if (i == of.size() || is_figure(of[i]) != is_figure(of[from]))
        {
            fn(of.substr(from, i - from), is_figure(of[from]));
            from = i;
        }
    }
}

float CadranDigits::advance(NVGcontext* vg, float size) const
{
    float total = 0.0f, bounds[4] = { 0, 0, 0, 0 };
    this->eachRun(this->text, [&](std::string_view piece, bool figure)
        {
            const float s = figure ? size : size * UNIT_SHARE;
            nvgFontSize(vg, s);
            nvgTextLetterSpacing(vg, this->spacing * s);
            total += nvgTextBounds(vg, 0, 0, piece.data(), piece.data() + piece.size(), bounds); });
    nvgTextLetterSpacing(vg, 0);
    return total;
}

void CadranDigits::measure()
{
    NVGcontext* vg = aurore::Application::getNVGContext();
    nvgFontFaceId(vg, this->font);
    const float size = this->fontSize * (this->followsTextSize ? aurore::Label::getFontScale() : 1.0f);
    float width      = this->advance(vg, size);
    this->drawSize   = size;
    if (this->fitWidth > 0.0f && width > this->fitWidth)
    {
        this->drawSize = std::max(10.0f, size * this->fitWidth / width);
        width          = this->advance(vg, this->drawSize);
    }
    this->setWidth(std::ceil(width));
    this->setHeight(std::ceil(size * 1.15f));
    this->invalidate();
}

void CadranDigits::write(NVGcontext* vg, std::string_view what, float size, float x, float y, float height) const
{
    // One run when the text has no figure to draw large, or only figures
    bool single = true;
    this->eachRun(what, [&](std::string_view piece, bool)
        { single = single && piece.size() == what.size(); });
    if (single)
    {
        nvgFontSize(vg, size);
        nvgTextLetterSpacing(vg, this->spacing * size);
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_MIDDLE);
        nvgText(vg, x, y + height / 2.0f, what.data(), what.data() + what.size());
    }
    else
    {
        // One baseline, the figures centred as a single-size text would be.
        float ascender = 0.0f, descender = 0.0f, line = 0.0f;
        nvgFontSize(vg, size);
        nvgTextMetrics(vg, &ascender, &descender, &line);
        const float baseline = y + height / 2.0f + (ascender + descender) / 2.0f;
        nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
        float at = x;
        this->eachRun(what, [&](std::string_view piece, bool figure)
            {
                const float s = figure ? size : size * UNIT_SHARE;
                nvgFontSize(vg, s);
                nvgTextLetterSpacing(vg, this->spacing * s);
                at = nvgText(vg, at, baseline, piece.data(), piece.data() + piece.size()); });
    }
    nvgTextLetterSpacing(vg, 0);
}

void CadranDigits::draw(NVGcontext* vg, float x, float y, float width, float height,
    aurore::Style style, aurore::FrameContext* ctx)
{
    (void)style;
    (void)ctx;
    // The parent's width known once laid out, or changed: the text fitted
    // to it, drawn at that size from the next frame.
    if (this->fitParent && this->getParent())
    {
        const float room = std::floor(this->getParent()->getWidth());
        if (room > 0.0f && room != this->fitWidth)
            this->setFitWidth(room);
    }
    this->drawn = true;
    nvgFontFaceId(vg, this->font);
    const float t = motion::progress(this->roll_since, ROLL_US);
    if (t >= 1.0f)
    {
        this->roll_since = 0;
        nvgFillColor(vg, this->color);
        this->write(vg, this->text, this->drawSize, x, y, height);
        return;
    }
    // Rolling: the old text up and out, the new one in from below, both
    // within the line (a little above and below it, for the descenders).
    const float e      = motion::ease_out(t);
    const float travel = height * 0.6f;
    nvgSave(vg);
    nvgIntersectScissor(vg, x - 4.0f, y - 2.0f, std::max(width, this->getWidth()) + 8.0f, height + 4.0f);
    NVGcolor old_ink = this->color, new_ink = this->color;
    old_ink.a *= 1.0f - e;
    new_ink.a *= e;
    nvgFillColor(vg, old_ink);
    this->write(vg, this->leaving, this->leaving_size, x, y - travel * e, height);
    nvgFillColor(vg, new_ink);
    this->write(vg, this->text, this->drawSize, x, y + travel * (1.0f - e), height);
    nvgRestore(vg);
}

aurore::View* CadranDigits::create() { return new CadranDigits(); }
