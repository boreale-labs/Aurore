// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/view/emoji_label.hpp>

#include <sys/stat.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

#ifdef USE_LIBROMFS
#include <romfs/romfs.hpp>
#endif

#include <aurore/cadran/util/emoji.hpp>

#include "emoji_space.hpp"

namespace emoji_label
{

namespace
{
    // A picture's side, in ems: a little under the blank glyph, for some air on its sides.
    constexpr float SIDE = 1.1f;

    // Whether the resources hold `path` ("img/…").
    bool asset_exists(const std::string& path)
    {
#ifdef USE_LIBROMFS
        try
        {
            return romfs::get(path).valid();
        }
        catch (const std::exception&)
        {
            return false;
        }
#else
        struct stat st;
        return stat((std::string(AURORE_RESOURCES) + path).c_str(), &st) == 0 && S_ISREG(st.st_mode);
#endif
    }

    // Puts the blank glyph behind `font`; false when it cannot be drawn with it.
    bool add_space(NVGcontext* vg, int font)
    {
        uint32_t point = 0;
        utf8::decode_loose(emoji_space::GLYPH, 0, &point);
        if (font == aurore::FONT_INVALID)
            return false;
        const char* name = "cadran/emoji-space";
        int space        = nvgFindFont(vg, name);
        if (space == aurore::FONT_INVALID)
            space = nvgCreateFontMem(vg, name, const_cast<unsigned char*>(emoji_space::FONT), sizeof(emoji_space::FONT), 0);
        if (space == aurore::FONT_INVALID || !nvgFontHasGlyph(vg, space, point))
            return false;
        for (int i = 0, other; (other = nvgGetFallbackFont(vg, font, i)) != aurore::FONT_INVALID; i++)
            if (other == space)
                return true;
        return nvgAddFallbackFontId(vg, font, space) != 0;
    }
} // namespace

std::string picture(const std::string& icon)
{
    // Only hex digits and dashes reach the path
    if (icon.empty() || icon.find_first_not_of("0123456789abcdef-") != std::string::npos)
        return "";
    // Signs of text that have an emoji's twin
    static const std::map<std::string, std::string> TWINS = {
        { "2605", "2b50" }, { "2606", "2b50" }, { "2713", "2714" }, { "2715", "2716" }, { "2717", "2716" }, { "2718", "2716" }
    };
    const auto twin = TWINS.find(icon);
    for (const std::string& name : { twin == TWINS.end() ? icon : twin->second, icon.substr(0, icon.find('-')) })
    {
        const std::string path = "img/emoji/" + name + ".png";
        if (asset_exists(path))
            return path;
    }
    return "";
}

EmojiLabel::EmojiLabel(std::function<std::string(const std::string&)> find)
    : find(std::move(find))
{
}

void EmojiLabel::setText(const std::string& text)
{
    this->source = text;
    this->images.clear();
    this->order.clear();
    this->placedWidth = -1;

    NVGcontext* vg = aurore::Application::getNVGContext();
    std::map<std::string, size_t> known; // by path
    std::string out;
    bool room = true; // the font can leave room for a picture; asked at the first one
    for (size_t i = 0; i < text.size();)
    {
        const emoji::Found found = emoji::sequence_at(text, i);
        if (!found.length)
        {
            uint32_t cp    = 0;
            const size_t n = utf8::decode_loose(text, i, &cp);
            if (!emoji::is_modifier(cp))
                out.append(text, i, n);
            i += n;
            continue;
        }
        i += found.length;
        const std::string path = room ? this->find(found.icon) : "";
        if (!path.empty() && this->order.empty())
            room = add_space(vg, this->getFont());
        if (path.empty() || !room)
        {
            // One space where there was one on each side
            if (i < text.size() && text[i] == ' ' && (out.empty() || out.back() == ' ' || out.back() == '\n'))
                i++;
            continue;
        }
        const auto [it, first] = known.try_emplace(path, this->images.size());
        if (first)
        {
            auto image = std::make_unique<aurore::Image>();
            image->setImageFromRes(path);
            this->images.push_back(std::move(image));
        }
        this->order.push_back(it->second);
        out += emoji_space::GLYPH;
    }
    aurore::Label::setText(out);
}

void EmojiLabel::place(NVGcontext* vg, float width, float height)
{
    const bool wrapped      = this->isWrapping && !this->animating;
    const std::string& text = wrapped || this->animating ? this->fullText : this->truncatedText;
    const float size        = this->getDrawnFontSize();
    const float side        = size * SIDE;
    if (width == this->placedWidth && height == this->placedHeight && size == this->placedSize && wrapped == this->placedWrapped && this->horizontalAlign == this->placedAlign
        && text == this->placedText)
        return;
    this->placedWidth   = width;
    this->placedHeight  = height;
    this->placedSize    = size;
    this->placedWrapped = wrapped;
    this->placedText    = text;
    this->placedAlign   = this->horizontalAlign;
    this->spots.clear();

    // As Label::draw() sets it, from the left: each row is moved after
    nvgSave(vg);
    nvgFontSize(vg, size);
    nvgFontFaceId(vg, this->getFont());
    nvgFontQuality(vg, this->fontQuality);
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgTextLetterSpacing(vg, this->getLetterSpacing(size));
    float rowHeight = 0;
    nvgTextMetrics(vg, nullptr, nullptr, &rowHeight);

    const float align = this->horizontalAlign == aurore::HorizontalAlign::LEFT || this->animating ? 0.0f
        : this->horizontalAlign == aurore::HorizontalAlign::CENTER                                ? 0.5f
                                                                                                  : 1.0f;
    float y           = wrapped || this->verticalAlign == aurore::VerticalAlign::TOP ? 0.0f
                  : this->verticalAlign == aurore::VerticalAlign::BOTTOM             ? height - size
                                                                                     : (height - size) / 2;
    std::vector<NVGglyphPosition> positions;
    size_t next     = 0;
    const char* at  = text.c_str();
    const char* end = at + text.size();
    NVGtextRow row;
    while (next < this->order.size() && nvgTextBreakLines(vg, at, end, wrapped ? width : 1e6f, &row, 1))
    {
        positions.resize((size_t)(row.end - row.start) + 1);
        const int count  = nvgTextGlyphPositions(vg, 0, 0, row.start, row.end, positions.data(), (int)positions.size());
        const float left = (width - row.width) * align;
        for (int i = 0; i < count && next < this->order.size(); i++)
            if (std::strncmp(positions[i].str, emoji_space::GLYPH, sizeof(emoji_space::GLYPH) - 1) == 0)
                this->spots.push_back({ this->order[next++], left + positions[i].x + size * (emoji_space::ADVANCE - SIDE) / 2, y + (size - side) / 2 });
        y += rowHeight * this->lineHeight;
        at = row.next;
    }
    nvgTextLetterSpacing(vg, 0);
    nvgRestore(vg);
}

void EmojiLabel::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    aurore::Label::draw(vg, x, y, width, height, style, ctx);
    if (this->order.empty() || width == 0)
        return;
    this->place(vg, width, height);

    const float side = this->getDrawnFontSize() * SIDE;
    const auto each  = [&](float left)
    {
        for (const Spot& spot : this->spots)
        {
            const int texture = this->images[spot.picture]->getTexture();
            if (!texture)
                continue;
            nvgBeginPath(vg);
            nvgRect(vg, left + spot.x, y + spot.y, side, side);
            nvgFillPaint(vg, a(nvgImagePattern(vg, left + spot.x, y + spot.y, side, side, 0, texture, 1.0f)));
            nvgFill(vg);
        }
    };
    if (!this->animating)
        return each(x);
    // Scrolling, as Label::draw() does it
    nvgSave(vg);
    nvgIntersectScissor(vg, x, y - side, width, height + 2 * side);
    each(x - this->scrollingAnimation);
    if (this->scrollingAnimation > 0)
        each(x - this->scrollingAnimation + this->textWidth() + style["aurore/label/scrolling_animation_spacing"]);
    nvgRestore(vg);
}

} // namespace emoji_label
