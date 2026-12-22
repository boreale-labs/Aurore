// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include "native_look.hpp"

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "../../views/control_paint.hpp"

using aurore::ControlColors;
using aurore::ControlKit;
using aurore::markColor;
using aurore::markFade;
using aurore::markFillRect;
using aurore::markMix;
using aurore::markMixColor;
using aurore::markStrokeRect;

namespace cadran::native
{

ControlKit kit()
{
    const ControlKit named = aurore::parseControlKit(aurore::Application::getVariant("button"));
    return aurore::badgeSpec(named) ? named : ControlKit::NONE;
}

Tone tone_of(const std::string& key)
{
    return key.starts_with("cadran/teal") || key.starts_with("cadran/pill_ok") ? Tone::OK
        : key.starts_with("cadran/amber")                                      ? Tone::WARN
        : key.starts_with("cadran/coral")                                      ? Tone::DANGER
                                                                               : Tone::QUIET;
}

ToneColors tone_colors(ControlKit kit, Tone tone, aurore::FrameContext* ctx)
{
    const ControlColors c = ControlColors::of(kit, ctx);
    const int variant     = c.dark ? 1 : 0;
    const int row         = (int)tone;
    if (kit == ControlKit::BREEZE)
    {
        // Badge.qml: the colour of the line, a fifth of it in the fill, and the text
        // with a sixth of that fill. Information has the highlight's
        const NVGcolor semantic[] = { c.fill, markColor(0x27ae60), markColor(0xf67400), markColor(0xda4453) };
        const NVGcolor line       = semantic[row];
        return { markFade(line, 0.2f), line, markMixColor(c.text, markMixColor(c.background, line, 0.2f), 0.17f) };
    }
    if (kit == ControlKit::FLUENT)
    {
        // WinUI's SystemFillColor<level> and <level>Background, CardStrokeColorDefault around
        constexpr uint32_t FILL[2][4] = { { 0, 0xdff6dd, 0xfff4ce, 0xfde7e9 }, { 0, 0x393d1b, 0x433519, 0x442726 } };
        constexpr uint32_t INK[2][4]  = { { 0, 0x0f7b0f, 0x9d5d00, 0xc42b1c }, { 0, 0x6ccb5f, 0xfce100, 0xff99a4 } };
        const NVGcolor line           = c.dark ? nvgRGBA(0, 0, 0, 0x19) : nvgRGBA(0, 0, 0, 0x0f);
        if (tone == Tone::QUIET)
            return { c.dark ? nvgRGBA(255, 255, 255, 0x08) : nvgRGBA(0, 0, 0, 0x06), c.dark ? nvgRGBA(255, 255, 255, 0x15) : line, ctx->theme["cadran/text2"] };
        return { markColor(FILL[variant][row]), line, markColor(INK[variant][row]) };
    }
    // libadwaita's standalone colours on 15 % of them, as its .destructive-action; what is only
    // said as a button, 10 % of the text's
    constexpr uint32_t INK[2][4] = { { 0, 0x007c3d, 0x905400, 0xc30000 }, { 0, 0x78e9ab, 0xffc252, 0xff938c } };
    if (tone == Tone::QUIET)
        return { ctx->theme["aurore/button/default_enabled_background"], nvgRGBA(0, 0, 0, 0), c.text };
    const NVGcolor ink = markColor(INK[variant][row]);
    return { markFade(ink, 0.15f), nvgRGBA(0, 0, 0, 0), ink };
}

// ---------------------------------------------------------------------------

void ChipFace::draw(NVGcontext* vg, aurore::Box* chip, float x, float y, float width, float height, aurore::FrameContext* ctx)
{
    const ControlKit kit = native::kit();
    if (kit == ControlKit::NONE)
        return;
    const ControlColors c          = ControlColors::of(kit, ctx);
    const aurore::MotionSpec state = aurore::markStateMotion(kit);
    const float ms                 = aurore::Motion::scaled(state.duration);
    const bool held                = chip->hasStyleState(aurore::StyleState::PRESSED);
    this->hover.to(chip->hasStyleState(aurore::StyleState::HOVER) || (kit == ControlKit::BREEZE && held) ? 1.0f : 0.0f, ms, state.curve);
    this->press.to(held ? 1.0f : 0.0f, ms, state.curve);
    this->on.to(this->checked ? 1.0f : 0.0f, ms, state.curve);
    const float hover = this->hover.get(), press = this->press.get(), on = this->on.get();
    const float radius = chip->getCornerRadius(), alpha = chip->getAlpha();
    const NVGcolor rest = ctx->theme["aurore/button/default_enabled_background"];

    if (kit == ControlKit::FLUENT)
    {
        if (on < 1.0f)
            aurore::markFluentButton(vg, x, y, width, height, radius, c.dark, rest, hover, press, true, alpha * (1.0f - on));
        if (on > 0.0f)
            aurore::markFluentAccent(vg, x, y, width, height, radius, c.dark, c.fill, hover, press, true, alpha * on);
        // Pressed, the text goes to its secondary ink
        const float quiet = this->checked ? (c.dark ? 0.5f : 0.7f) : (c.dark ? 0.773f : 0.693f);
        for (aurore::View* child : chip->getChildren())
            child->setAlpha(markMix(1.0f, quiet, press));
    }
    else if (kit == ControlKit::ADWAITA)
    {
        // 10, 15 and 30 % of the text's colour; checked, 30, 35 and 40
        const float off   = markMix(markMix(1.0f, 1.5f, hover), 3.0f, press);
        const float lit   = markMix(markMix(3.0f, 3.5f, hover), 4.0f, press);
        const float share = markMix(off, lit, on);
        NVGcolor fill     = rest.a < 1.0f ? markFade(rest, share) : markMixColor(rest, c.text, (share - 1.0f) * 0.1f);
        fill.a            = std::min(fill.a, 1.0f);
        markFillRect(vg, x, y, width, height, radius, markFade(fill, alpha));
    }
    else
    {
        // DefaultChipBackground.qml: the window's colour, or a fifth of the highlight
        // checked and three tenths pressed; its line, the highlight under the pointer
        const float lit = std::max(on, press);
        markFillRect(vg, x, y, width, height, radius, markFade(c.background, (1.0f - lit) * alpha));
        markFillRect(vg, x, y, width, height, radius, markFade(c.fill, markMix(0.2f * on, 0.3f, press) * alpha));
        const NVGcolor line = markMixColor(markMixColor(markColor(c.dark ? 0x474c51 : 0xc2c5c9), markFade(c.fill, 0.9f), on), c.fill, hover);
        markStrokeRect(vg, x, y, width, height, radius, 1, markFade(markMixColor(line, markFade(c.fill, 0.7f), press), alpha));
    }
}

// ---------------------------------------------------------------------------

Badge::Badge()
    : aurore::Box(aurore::Axis::ROW)
{
}

bool Badge::fit(aurore::Label* label, aurore::View* before, bool lines)
{
    this->toolkit = native::kit();
    if (this->toolkit == ControlKit::NONE)
        return false;
    const aurore::BadgeSpec& spec = *aurore::badgeSpec(this->toolkit);
    this->words                   = label;
    this->icon                    = dynamic_cast<CadranIcon*>(before);
    this->mark                    = dynamic_cast<kit::Mark*>(before);
    const float under             = lines ? std::max(0.0f, (spec.height - spec.text.line) / 2) : 0.0f;
    if (lines)
        this->setMinHeight(spec.height);
    else
        this->setHeight(spec.height);
    this->setMinWidth(spec.height);
    this->setJustifyContent(aurore::JustifyContent::CENTER);
    this->setPadding(under, spec.padding, under, before ? spec.iconPadding : spec.padding);
    this->setCornerRadius(spec.height / 2);
    this->setHighlightCornerRadius(spec.height / 2);
    this->setThemeColor("backgroundColor", "");
    this->setBackground(aurore::ViewBackground::NONE);
    this->setThemeColor("borderColor", "");
    this->setBorderThickness(0);
    label->setFontSize(spec.text.size);
    label->setFontWeight(spec.text.weight);
    if (before)
        before->setMarginRight(spec.iconGap);
    return true;
}

void Badge::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    // A background the app gave stays the app's
    if (this->toolkit != ControlKit::NONE && this->getBackground() == aurore::ViewBackground::NONE)
    {
        const aurore::BadgeSpec& spec = *aurore::badgeSpec(this->toolkit);
        const ToneColors colors       = tone_colors(this->toolkit, this->mark ? tone_of(this->mark->color_key()) : this->tone, ctx);
        const float radius            = std::min(this->getCornerRadius(), height / 2);
        markFillRect(vg, x, y, width, height, radius, this->a(colors.fill));
        markStrokeRect(vg, x, y, width, height, radius, spec.border, this->a(colors.border));
        this->words->setTextColor(colors.ink);
        if (this->mark)
            this->mark->set_ink(colors.ink);
        if (this->icon)
            this->icon->setColor(colors.ink);
    }
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

// ---------------------------------------------------------------------------

void draw_count(NVGcontext* vg, aurore::FrameContext* ctx, float cx, float cy, const std::string& text, float docked, float alpha)
{
    const ControlKit kit          = native::kit();
    const aurore::BadgeSpec& spec = *aurore::badgeSpec(kit);
    const ControlColors c         = ControlColors::of(kit, ctx);
    const float size              = markMix(spec.countText.size, spec.dockedText.size, docked);
    const float height            = markMix(spec.count, spec.docked, docked);
    const float sides             = markMix(spec.countPadding, spec.dockedPadding, docked);

    nvgFontFaceId(vg, aurore::Application::getFontForWeight(aurore::Application::getDefaultFont(), spec.countText.weight));
    nvgFontSize(vg, size);
    float bounds[4];
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    const float words = nvgTextBounds(vg, 0, 0, text.c_str(), nullptr, bounds);
    const float width = std::max(height, std::ceil(words + 2 * sides));
    const float x = cx - width / 2, y = cy - height / 2;

    NVGcolor ink;
    float lift = 0;
    if (kit == ControlKit::FLUENT)
    {
        // InfoBadge at its caution level; its text leaves 2 under it
        markFillRect(vg, x, y, width, height, height / 2, markFade(markColor(c.dark ? 0xfce100 : 0x9d5d00), alpha));
        ink  = c.dark ? nvgRGB(0, 0, 0) : nvgRGB(255, 255, 255);
        lift = 1;
    }
    else if (kit == ControlKit::ADWAITA)
    {
        // 40 % of the text's colour in a side bar; the accent on an icon (needs-attention)
        NVGcolor quiet = c.text;
        quiet.a        = 0.4f;
        markFillRect(vg, x, y, width, height, height / 2, markFade(markMixColor(quiet, c.fill, docked), alpha));
        ink = nvgRGB(255, 255, 255);
    }
    else
    {
        const ToneColors colors = tone_colors(kit, Tone::WARN, ctx);
        // On an icon, the page under it: the badge is translucent
        markFillRect(vg, x, y, width, height, height / 2, markFade(c.background, alpha * docked));
        markFillRect(vg, x, y, width, height, height / 2, markFade(colors.fill, alpha));
        markStrokeRect(vg, x, y, width, height, height / 2, spec.border, markFade(colors.border, alpha));
        ink = colors.ink;
    }
    nvgFillColor(vg, markFade(ink, alpha));
    nvgText(vg, cx, cy + size * 0.045f - lift, text.c_str(), nullptr);
}

void lift_card(aurore::Box* card)
{
    if (native::kit() == ControlKit::NONE)
        return;
    card->setElevation(aurore::ElevationRole::CARD);
    if (const aurore::ElevationSpec* spec = aurore::Elevation::spec(aurore::ElevationRole::CARD); spec && !spec->border)
        card->setBorderThickness(0);
}

} // namespace cadran::native

// ---------------------------------------------------------------------------

float cadran::kit::corner(float radius)
{
    const ControlKit kit = native::kit();
    if (kit == ControlKit::NONE)
        return aurore::dp(radius);
    const float control = aurore::chipSpec(kit)->radius;
    if (radius <= RADIUS_ICON)
        return control;
    if (radius <= RADIUS_ROW) // a row on its own, a table: the platform's list
        return aurore::listSpec(kit)->radius;
    if (radius < RADIUS_MODAL)
        return aurore::cardRadius(kit);
    // OverlayCornerRadius; libadwaita's $alert_radius; Breeze has one corner
    return kit == ControlKit::ADWAITA ? 18.0f : aurore::cardRadius(kit);
}
