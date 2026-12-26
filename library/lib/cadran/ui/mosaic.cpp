// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/ui/mosaic.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/hooks.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/ui/motion.hpp>
#include <aurore/cadran/ui/prefs.hpp>
#include <aurore/cadran/ui/ui.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>
#include <aurore/views/hint.hpp>

namespace cadran::mosaic
{

namespace
{
    constexpr float TILE_RADIUS = 24;
    constexpr float TILE_SIDES  = 24;
    constexpr float TILE_TOP    = 22;
    constexpr float TILE_BOTTOM = 20;
    constexpr float TITLE_SIZE  = 24;
    constexpr float NOTE_SIZE   = 19;
    constexpr float FIGURE_SIZE = 68;
    constexpr float SMALLEST    = 17; // no text of the look under it at the normal text size

    constexpr const char* STRONG_FACE = "cadran/strong";

    // The theme's keys that are the look's third surface and the ink on the fills
    constexpr const char* QUIET_FILL = "aurore/button/default_enabled_background";
    constexpr const char* FILL_INK   = "aurore/button/primary_enabled_text";
    constexpr const char* FILL       = "cadran/teal_fill";

    bool light_theme() { return aurore::Application::getThemeVariant() == aurore::ThemeVariant::LIGHT; }

    // A small count or caption
    aurore::Label* caption(const std::string& text, float size, const char* color_key)
    {
        aurore::Label* label = kit::label(text, size, color_key);
        label->setSingleLine(true);
        return label;
    }

    aurore::Label* strong(const std::string& text, float size, const char* color_key, int weight = 600)
    {
        aurore::Label* label = kit::label(text, size, color_key);
        make_strong(label, weight);
        label->setSingleLine(true);
        return label;
    }

    // Smaller before it is cut
    void may_shrink(aurore::Label* label)
    {
        label->setShrink(1);
        label->setShrinkToFit(true);
        label->setShrinkToFitMin(aurore::dp(SMALLEST));
    }

    void pressable(aurore::Box* box, float radius)
    {
        box->setFocusable(true);
        box->setHideHighlightBackground(true);
        box->setCornerRadius(radius);
        box->setHighlightCornerRadius(radius);
        box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    }

    class Backdrop : public aurore::View
    {
      public:
        Backdrop()
        {
            this->setFocusable(false);
            this->setPositionType(aurore::PositionType::ABSOLUTE);
            this->setPositionTop(0);
            this->setPositionLeft(0);
            this->setWidth(aurore::Application::contentWidth);
            this->setHeight(aurore::Application::contentHeight);
        }

        void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext* ctx) override
        {
            static const bool off = ui::env_flag("CADRAN_NOGLOW");
            if (off || !ui::prefs().glow || effects::light() || aurore::Application::getWindowMaterial() != aurore::WindowMaterial::NONE)
                return;
            light(vg, x, y, x, y, width * 0.70f, height * 0.58f, ctx->theme[FILL], 0.17f);
            light(vg, x + width, y + height, x + width - width * 0.55f, y + height - height * 0.69f, width * 0.55f, height * 0.69f,
                ctx->theme["cadran/violet"], 0.11f);
        }

      private:
        // A quarter of an ellipse of light, its middle at (cx, cy), in the rectangle given
        static void light(NVGcontext* vg, float cx, float cy, float x, float y, float width, float height, NVGcolor color, float alpha)
        {
            NVGcolor clear = color;
            color.a        = alpha;
            clear.a        = 0;
            nvgSave(vg);
            nvgTranslate(vg, cx, cy);
            nvgScale(vg, 1.0f, height / width);
            const NVGpaint paint = nvgRadialGradient(vg, 0, 0, 0, width * 0.7f, color, clear);
            nvgBeginPath(vg);
            nvgRect(vg, x - cx, (y - cy) * width / height, width, width);
            nvgFillPaint(vg, paint);
            nvgFill(vg);
            nvgRestore(vg);
        }
    };

    // The glass of a pane: the theme's surface, the landscape seen through it
    void draw_glass(NVGcontext* vg, aurore::View* view, float x, float y, float width, float height, float radius, aurore::Theme theme)
    {
        NVGcolor glass = theme[light_theme() ? "cadran/surf" : "aurore/background"];
        glass.a        = (light_theme() ? 0.80f : 0.72f) * view->getAlpha();
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, width, height, radius);
        nvgFillColor(vg, glass);
        nvgFill(vg);
    }

    // Its edge, a pixel of the screen
    void draw_edge(NVGcontext* vg, aurore::View* view, float x, float y, float width, float height, float radius, aurore::Theme theme)
    {
        NVGcolor edge = theme["cadran/text"];
        edge.a        = 0.14f * view->getAlpha();
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x + 0.5f, y + 0.5f, width - 1, height - 1, radius - 0.5f);
        nvgStrokeColor(vg, edge);
        nvgStrokeWidth(vg, 1);
        nvgStroke(vg);
    }

    // Pressed, the whole view dips about its middle, as a chip does (kit::Chip)
    template <typename Draw>
    void dip(const aurore::Rect& at, float press, NVGcontext* vg, Draw&& draw)
    {
        const float scale = 1.0f - 0.03f * press;
        nvgSave(vg);
        nvgTranslate(vg, at.getMidX(), at.getMidY());
        nvgScale(vg, scale, scale);
        nvgTranslate(vg, -at.getMidX(), -at.getMidY());
        draw();
        nvgRestore(vg);
    }

    class Pane : public aurore::Box
    {
      public:
        Pane()
            : aurore::Box(aurore::Axis::ROW)
        {
        }
        void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override
        {
            draw_glass(vg, this, x, y, width, height, height / 2, ctx->theme);
            draw_edge(vg, this, x, y, width, height, height / 2, ctx->theme);
            aurore::Box::draw(vg, x, y, width, height, style, ctx);
        }
    };

    // What A does on the stage: the text's ink filled, the background's written on it
    aurore::Box* offer(const std::string& text, const std::string& icon)
    {
        constexpr float HEIGHT = 42;
        auto* button           = new aurore::Box(aurore::Axis::ROW);
        button->setAlignItems(aurore::AlignItems::CENTER);
        button->setHeight(aurore::dp(HEIGHT));
        button->setPadding(0, aurore::dp(20), 0, aurore::dp(icon.empty() ? 20 : 16));
        button->setCornerRadius(aurore::dp(HEIGHT / 2));
        button->setThemeColor("backgroundColor", "cadran/text");
        button->setShrink(1);
        if (!icon.empty())
        {
            CadranIcon* mark = kit::icon(icon.c_str(), 20, "aurore/background");
            mark->setMarginRight(aurore::dp(8));
            mark->setShrink(0);
            button->addView(mark);
        }
        aurore::Label* words = strong(text, NOTE_SIZE, "aurore/background");
        may_shrink(words);
        button->addView(words);
        return button;
    }

    class Radio : public aurore::View
    {
      public:
        Radio(bool on, float size)
            : chosen(on)
        {
            this->setFocusable(false);
            this->setWidth(aurore::dp(size));
            this->setHeight(aurore::dp(size));
            this->setShrink(0);
        }

        void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext* ctx) override
        {
            const float line = std::max(2.0f, width * 0.11f), r = width / 2;
            const NVGcolor ink = this->a(ctx->theme[this->chosen ? "cadran/teal" : "cadran/text2"]);
            nvgBeginPath(vg);
            nvgCircle(vg, x + r, y + height / 2, r - line / 2);
            nvgStrokeColor(vg, ink);
            nvgStrokeWidth(vg, line);
            nvgStroke(vg);
            if (!this->chosen)
                return;
            nvgBeginPath(vg);
            nvgCircle(vg, x + r, y + height / 2, r - line * 2.3f);
            nvgFillColor(vg, ink);
            nvgFill(vg);
        }

        bool chosen;
    };
} // namespace

void make_strong(aurore::Label* label, int weight)
{
    // Aurore's own text font has a single weight: the app's face, when it brought one
    if (const int face = aurore::Application::getFont(STRONG_FACE); face != aurore::FONT_INVALID)
        label->setFont(face);
    else
        label->setFontWeight(weight);
}

bool wanted()
{
    return aurore::Application::getVariant("home") == "mosaic";
}

bool has_backdrop() { return wanted() || horizon::wanted(); }

const char* ink_of(Tone tone)
{
    switch (tone)
    {
        case Tone::ACCENT:
            return "cadran/teal";
        case Tone::WARN:
            return "cadran/amber";
        case Tone::DANGER:
            return "cadran/coral";
        case Tone::QUIET:
            break;
    }
    return "cadran/text2";
}

bool load_strong_face(const std::string& path)
{
    if (!aurore::Application::loadFontFromFile(STRONG_FACE, path))
    {
        aurore::Logger::warning("cadran: the font \"{}\" was not read from {}, the usual one is used", STRONG_FACE, path);
        return false;
    }
    // fontstash looks one level deep: each of the text's fonts
    NVGcontext* vg = aurore::Application::getNVGContext();
    const int font = aurore::Application::getFont(STRONG_FACE);
    const int text = aurore::Application::getDefaultFont();
    std::vector<int> behind { text };
    for (int i = 0, other; (other = nvgGetFallbackFont(vg, text, i)) != aurore::FONT_INVALID; i++)
        behind.push_back(other);
    for (int other : behind)
        if (other != aurore::FONT_INVALID && other != font)
            nvgAddFallbackFontId(vg, font, other);
    aurore::Logger::debug("cadran: the font \"{}\" read from {}, {} behind it", STRONG_FACE, path, behind.size());
    return true;
}

bool has_strong_face()
{
    return aurore::Application::getFont(STRONG_FACE) != aurore::FONT_INVALID;
}

aurore::View* make_backdrop() { return new Backdrop(); }

aurore::View* radio_mark(bool chosen, float size) { return new Radio(chosen, size); }

void set_radio_mark(aurore::View* mark, bool chosen)
{
    auto* radio = dynamic_cast<Radio*>(mark);
    if (!radio || radio->chosen == chosen)
        return;
    radio->chosen = chosen;
    aurore::Application::requestRedraw();
}

// ---------------------------------------------------------------------------
// Landscape
// ---------------------------------------------------------------------------

Landscape::Landscape()
{
    this->setFocusable(false);
    this->setPositionType(aurore::PositionType::ABSOLUTE);
    this->setPositionTop(0);
    this->setPositionLeft(0);
    this->setWidth(aurore::Application::contentWidth);
    this->setHeight(aurore::Application::contentHeight);
}

aurore::Image* Landscape::add_picture(float x, float y, float width, float height)
{
    // Of the screen it is given for, stretched to the window's
    const float across = aurore::Application::contentWidth / 1280.0f, down = aurore::Application::contentHeight / 720.0f;
    auto* picture = new aurore::Image();
    picture->setFocusable(false);
    picture->setScalingType(aurore::ImageScalingType::STRETCH);
    picture->setPositionType(aurore::PositionType::ABSOLUTE);
    picture->setPositionLeft(x * across);
    picture->setPositionTop(y * down);
    picture->setWidth(width * across);
    picture->setHeight(height * down);
    this->addView(picture);
    this->pictures.push_back(picture);
    return picture;
}

void Landscape::clear_pictures()
{
    this->mirrored = nullptr;
    for (aurore::Image* picture : std::exchange(this->pictures, {}))
        aurore::Box::removeView(picture);
}

void Landscape::removeView(aurore::View* view, bool free)
{
    std::erase(this->pictures, view);
    if (this->mirrored == view)
        this->mirrored = nullptr;
    aurore::Box::removeView(view, free);
}

void Landscape::clearViews(bool free)
{
    this->mirrored = nullptr;
    this->pictures.clear();
    aurore::Box::clearViews(free);
}

float Landscape::down(float y)
{
    return y * aurore::Application::contentHeight / 720.0f;
}

void Landscape::set_shore(float y)
{
    this->shore = y;
    aurore::Application::requestRedraw();
}

void Landscape::reflect(aurore::Image* picture, float strength)
{
    this->mirrored = std::ranges::find(this->pictures, picture) != this->pictures.end() ? picture : nullptr;
    this->mirror   = std::clamp(strength, 0.0f, 1.0f);
    aurore::Application::requestRedraw();
}

void Landscape::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    // A theme's own picture is the landscape then
    if (!aurore::Theme::getBackground(aurore::Application::getThemeVariant()).hasImage())
    {
        const NVGcolor ground = ctx->theme["aurore/background"];
        const NVGcolor sky    = nvgLerpRGBA(ground, ctx->theme[FILL], light_theme() ? 0.10f : 0.16f);
        nvgBeginPath(vg);
        nvgRect(vg, x, y, width, height);
        nvgFillPaint(vg, this->a(nvgLinearGradient(vg, x, y, x, y + height * 0.8f, sky, ground)));
        nvgFill(vg);
        if (this->shore >= 0 && this->pictures.empty())
            this->draw_hills(vg, x, width, y + this->shore * height / 720.0f, ctx->theme);
    }
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
    if (this->veil > 0)
        this->draw_veil(vg, x, y, width, height, ctx->theme);
    if (this->shore >= 0)
        this->draw_shore(vg, x, y, width, height, style, ctx);
}

void Landscape::set_veil(float strength, float width)
{
    this->veil   = std::clamp(strength, 0.0f, 1.0f);
    this->veiled = width;
    aurore::Application::requestRedraw();
}

void Landscape::draw_veil(NVGcontext* vg, float x, float y, float width, float height, aurore::Theme theme)
{
    NVGcolor thick = theme["aurore/background"], gone = thick;
    gone.a = 0;
    // Down to the shore, or over the whole screen without one
    const float deep = this->shore >= 0 ? this->shore * height / 720.0f : height;
    thick.a          = this->veil;
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width * this->veiled, deep);
    nvgFillPaint(vg, this->a(nvgLinearGradient(vg, x, y, x + width * this->veiled, y, thick, gone)));
    nvgFill(vg);
    // Held behind the bar of the places, then gone
    const float held = aurore::dp(60), bar = aurore::dp(140);
    thick.a = this->veil * 0.85f;
    nvgBeginPath(vg);
    nvgRect(vg, x, y, width, held + bar);
    nvgFillPaint(vg, this->a(nvgLinearGradient(vg, x, y + held, x, y + held + bar, thick, gone)));
    nvgFill(vg);
    // The water a picture has of its own; a reflection has its veil already
    if (this->shore < 0 || this->mirrored)
        return;
    thick.a = this->veil;
    nvgBeginPath(vg);
    nvgRect(vg, x, y + deep, width, bar);
    nvgFillPaint(vg, this->a(nvgLinearGradient(vg, x, y + deep, x, y + deep + bar, thick, gone)));
    nvgFill(vg);
}

void Landscape::draw_hills(NVGcontext* vg, float x, float width, float at, aurore::Theme theme)
{
    constexpr int STEPS   = 64;
    const NVGcolor ground = theme["aurore/background"];
    // The far one, then the near one, darker
    for (const int near : { 0, 1 })
    {
        const float high = aurore::dp(near ? 44 : 96), turn = near ? 2.4f : 0.0f;
        nvgBeginPath(vg);
        nvgMoveTo(vg, x, at);
        for (int i = 0; i <= STEPS; i++)
        {
            const float u = (float)i / STEPS * NVG_PI * 2;
            const float h = 0.62f + 0.20f * std::sin(u * 1.5f + turn) + 0.12f * std::sin(u * 4.0f + turn * 2) + 0.06f * std::sin(u * 9.0f + turn);
            nvgLineTo(vg, x + width * (float)i / STEPS, at - high * h);
        }
        nvgLineTo(vg, x + width, at);
        nvgClosePath(vg);
        nvgFillColor(vg, this->a(nvgLerpRGBA(ground, theme[light_theme() ? "cadran/text2" : FILL], near ? 0.26f : 0.15f)));
        nvgFill(vg);
    }
}

void Landscape::draw_shore(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    const NVGcolor ground = ctx->theme["aurore/background"];
    const float at = y + this->shore * height / 720.0f, deep = y + height - at;
    const auto water = [&](const NVGpaint& paint)
    {
        nvgBeginPath(vg);
        nvgRect(vg, x, at, width, deep);
        nvgFillPaint(vg, this->a(paint));
        nvgFill(vg);
    };
    if (this->mirrored && this->mirrored->getTexture() != 0)
    {
        // What the picture has under the shore, if anything, is not seen through it
        water(nvgLinearGradient(vg, x, at, x, at + 1, ground, ground));
        const aurore::Rect frame = this->mirrored->getFrame();
        nvgSave(vg);
        nvgIntersectScissor(vg, x, at, width, deep);
        nvgTranslate(vg, 0, at * 2);
        nvgScale(vg, 1, -1);
        nvgGlobalAlpha(vg, this->mirror);
        this->mirrored->draw(vg, frame.getMinX(), frame.getMinY(), frame.getWidth(), frame.getHeight(), style, ctx);
        nvgRestore(vg);
        NVGcolor thin = ground;
        thin.a        = light_theme() ? 0.45f : 0.30f;
        water(nvgLinearGradient(vg, x, at, x, at + deep * 0.62f, thin, ground));
    }
    // The land: the background at night, the ink of the text at dawn
    const NVGcolor land = light_theme() ? nvgLerpRGBA(ctx->theme["cadran/text2"], ctx->theme["cadran/violet"], 0.25f)
                                        : nvgLerpRGBA(ground, nvgRGB(0, 0, 0), 0.55f);
    nvgBeginPath(vg);
    nvgRect(vg, x, at - aurore::dp(1), width, aurore::dp(5));
    nvgFillColor(vg, this->a(land));
    nvgFill(vg);
}

// ---------------------------------------------------------------------------
// State, Tile, Stage
// ---------------------------------------------------------------------------

State::State(float size)
    : aurore::Box(aurore::Axis::ROW)
{
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setShrink(1);
    auto* mark = new aurore::Box();
    mark->setWidth(aurore::dp(8));
    mark->setHeight(aurore::dp(8));
    mark->setCornerRadius(aurore::dp(4));
    mark->setMarginRight(aurore::dp(8));
    mark->setShrink(0);
    this->dot = mark;
    this->addView(this->dot);
    this->label = kit::label("", size, "cadran/text2");
    this->label->setSingleLine(true);
    may_shrink(this->label);
    this->addView(this->label);
    this->set("");
}

void State::set(const std::string& text, Tone tone)
{
    this->words = text;
    this->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    this->dot->setVisibility(tone == Tone::QUIET ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    this->label->setText(text);
    // In order, the dot alone is in the accent
    this->label->setThemeColor("textColor", tone == Tone::ACCENT ? "cadran/text" : ink_of(tone));
    static_cast<aurore::Box*>(this->dot)->setThemeColor("backgroundColor", ink_of(tone));
    if (tone == Tone::QUIET)
    {
        this->label->setFont(aurore::Application::getDefaultFont());
        this->label->setFontWeight(400);
    }
    else
        make_strong(this->label);
}

Tile::Tile(const std::string& name, const std::string& icon, bool low)
    : aurore::Box(low ? aurore::Axis::ROW : aurore::Axis::COLUMN)
{
    this->setAlignItems(low ? aurore::AlignItems::CENTER : aurore::AlignItems::STRETCH);
    this->setPadding(low ? 0 : aurore::dp(TILE_TOP), aurore::dp(TILE_SIDES), low ? 0 : aurore::dp(TILE_BOTTOM), aurore::dp(TILE_SIDES));
    this->setAccessibilityRole(aurore::AccessibilityRole::CELL);
    this->setHideClickAnimation(true); // it dips instead
    pressable(this, aurore::dp(TILE_RADIUS));

    if (!icon.empty())
    {
        CadranIcon* mark = kit::icon(icon.c_str(), 30, "cadran/teal");
        mark->setShrink(0);
        mark->setAlignSelf(low ? aurore::AlignSelf::CENTER : aurore::AlignSelf::FLEX_START);
        if (low)
            mark->setMarginRight(aurore::dp(18));
        this->addView(mark);
    }
    if (!low)
    {
        auto* room = new aurore::Box();
        room->setGrow(1);
        this->addView(room);
    }

    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setAlignItems(aurore::AlignItems::STRETCH);
    words->setShrink(low ? 1 : 0);
    if (low)
        words->setGrow(1);
    this->title = kit::display(name, TITLE_SIZE);
    this->title->setSingleLine(true);
    may_shrink(this->title);
    words->addView(this->title);
    this->state = new State();
    this->state->setMarginTop(aurore::dp(low ? 7 : 11));
    words->addView(this->state);
    this->addView(words);
}

void Tile::set_title(const std::string& name) { this->title->setText(name); }

void Tile::frame(aurore::FrameContext* ctx)
{
    if (const float press = effects::motion() ? this->getClickAlpha() : 0.0f; press > 0.0f)
        dip(this->getFrame(), press, ctx->vg, [&]
            { aurore::Box::frame(ctx); });
    else
        aurore::Box::frame(ctx);
}

void Tile::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    draw_glass(vg, this, x, y, width, height, this->getCornerRadius(), ctx->theme);
    draw_edge(vg, this, x, y, width, height, this->getCornerRadius(), ctx->theme);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

Stage::Stage(const std::string& name, float ground_at, float arc_radius)
    : aurore::Box(aurore::Axis::COLUMN)
    , ground(ground_at)
    , radius(arc_radius)
{
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setPaddingTop(aurore::dp(TILE_TOP - 4)); // none beside: its share of a row would grow with it
    this->setAccessibilityRole(aurore::AccessibilityRole::CELL);
    this->setHideClickAnimation(true);
    pressable(this, aurore::dp(TILE_RADIUS));

    this->title = kit::display(name, TITLE_SIZE);
    this->title->setSingleLine(true);
    this->title->setMargins(0, aurore::dp(TILE_SIDES), 0, aurore::dp(TILE_SIDES));
    may_shrink(this->title);
    this->addView(this->title);

    // The figure and its note, between the top of the arc and what stands on the ground
    const float top = this->ground - this->radius;
    auto* middle    = new aurore::Box(aurore::Axis::COLUMN);
    middle->setPositionType(aurore::PositionType::ABSOLUTE);
    middle->setPositionTop(aurore::dp(top + this->radius * 0.11f));
    middle->setHeight(aurore::dp(this->radius * 0.56f));
    middle->setPositionLeftPercentage(50);
    middle->setWidth(aurore::dp(this->radius * 1.56f));
    middle->setMarginLeft(aurore::dp(-this->radius * 0.78f));
    middle->setAlignItems(aurore::AlignItems::CENTER);
    middle->setJustifyContent(aurore::JustifyContent::CENTER);
    this->figure = new CadranDigits();
    this->figure->setSmallUnits(false);
    this->figure->setFitParent(true);
    this->figure->setFontSize(aurore::dp(FIGURE_SIZE));
    this->figure->setThemeColor("textColor", "cadran/text");
    this->figure->setMarginBottom(aurore::dp(1));
    middle->addView(this->figure);
    this->note = strong("", NOTE_SIZE, "cadran/text");
    this->note->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    this->note->setLineHeight(1.3f);
    may_shrink(this->note);
    middle->addView(this->note);
    this->addView(middle);

    this->foot = new aurore::Box(aurore::Axis::ROW);
    this->foot->setPositionType(aurore::PositionType::ABSOLUTE);
    this->foot->setPositionTop(aurore::dp(this->ground + 8));
    this->foot->setPositionLeft(aurore::dp(TILE_SIDES));
    this->foot->setPositionRight(aurore::dp(TILE_SIDES));
    this->foot->setJustifyContent(aurore::JustifyContent::CENTER);
    this->addView(this->foot);

    this->set_figure("");
    this->set_note("");
}

void Stage::set_figure(const std::string& text)
{
    this->figure->setText(text);
    this->figure->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    this->note->setSingleLine(!text.empty());
}

void Stage::set_note(const std::string& text)
{
    this->note->setText(text);
    this->note->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}

void Stage::set_offer(const std::string& text, const std::string& icon)
{
    this->foot->clearViews();
    if (!text.empty())
        this->foot->addView(offer(text, icon));
}

void Stage::set_arc(float behind, Tone what)
{
    this->part = behind < 0 ? -1.0f : std::min(behind, 1.0f);
    this->tone = what;
    aurore::Application::requestRedraw();
}

void Stage::frame(aurore::FrameContext* ctx)
{
    if (const float press = effects::motion() ? this->getClickAlpha() : 0.0f; press > 0.0f)
        dip(this->getFrame(), press, ctx->vg, [&]
            { aurore::Box::frame(ctx); });
    else
        aurore::Box::frame(ctx);
}

void Stage::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    draw_edge(vg, this, x, y, width, height, this->getCornerRadius(), ctx->theme);
    if (this->part >= 0)
        this->draw_arc(vg, x + width / 2, y + aurore::dp(this->ground), ctx);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

void Stage::draw_arc(NVGcontext* vg, float cx, float at, aurore::FrameContext* ctx)
{
    const float r = aurore::dp(this->radius), line = aurore::dp(10), turned = NVG_PI * (1 + this->part);
    const NVGcolor ink = ctx->theme[ink_of(this->tone)], steel = light_theme() ? nvgRGB(255, 255, 255) : ctx->theme["cadran/text"];
    const auto stroke = [&](float from, float to, const NVGpaint& paint)
    {
        nvgBeginPath(vg);
        nvgArc(vg, cx, at, r, from, to, NVG_CW);
        nvgStrokePaint(vg, paint);
        nvgStrokeWidth(vg, line);
        nvgStroke(vg);
    };
    const auto flat = [&](NVGcolor color, float alpha)
    {
        color.a = alpha;
        return this->a(nvgLinearGradient(vg, cx, at - r, cx, at, color, color));
    };
    nvgSave(vg);
    nvgLineCap(vg, NVG_BUTT);
    stroke(turned, NVG_PI * 2, flat(steel, light_theme() ? 0.75f : 0.28f));
    if (this->part > 0)
        stroke(NVG_PI, turned, flat(ink, 1));
    // In the water, from the shore down: the two feet, fading
    const float shore = at + aurore::dp(14), depth = aurore::dp(42);
    const auto mirrored = [&](float from, float to, NVGcolor color, float alpha)
    {
        NVGcolor clear = color;
        color.a        = alpha;
        clear.a        = 0;
        nvgBeginPath(vg);
        nvgArc(vg, cx, at, r, from, to, NVG_CW);
        nvgStrokePaint(vg, this->a(nvgLinearGradient(vg, cx, shore, cx, shore + depth, color, clear)));
        nvgStrokeWidth(vg, line);
        nvgStroke(vg);
    };
    nvgSave(vg);
    nvgIntersectScissor(vg, cx - r - line, shore, (r + line) * 2, depth);
    mirrored(NVG_PI * 0.5f, NVG_PI, this->part > 0 ? ink : steel, this->part > 0 ? 0.35f : 0.12f);
    mirrored(0, NVG_PI * 0.5f, this->part >= 1 ? ink : steel, this->part >= 1 ? 0.35f : 0.12f);
    nvgRestore(vg);

    // The light, where the day is
    const float lx = cx + r * std::cos(turned), ly = at + r * std::sin(turned), halo = aurore::dp(42);
    NVGcolor glow = nvgRGB(255, 190, 110), gone = glow;
    glow.a = light_theme() ? 0.40f : 0.50f;
    gone.a = 0;
    nvgBeginPath(vg);
    nvgCircle(vg, lx, ly, halo);
    nvgFillPaint(vg, this->a(nvgRadialGradient(vg, lx, ly, 0, halo, glow, gone)));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, lx, ly, aurore::dp(12));
    nvgFillColor(vg, this->a(steel));
    nvgFill(vg);
    nvgRestore(vg);
}

// ---------------------------------------------------------------------------
// Grid, shortcut
// ---------------------------------------------------------------------------

namespace
{
    // A row or a stack: which tile is next is the grid's to say
    class Part : public aurore::Box
    {
      public:
        Part(aurore::Axis axis, Grid* whole)
            : aurore::Box(axis)
            , grid(whole)
        {
            this->setAlignItems(aurore::AlignItems::STRETCH);
        }
        aurore::View* getNextFocus(aurore::FocusDirection direction, aurore::View*) override { return this->grid->getNextFocus(direction, this); }

      private:
        Grid* grid;
    };

    // What takes the focus in a part, tile by tile
    void collect(aurore::Box* box, std::vector<aurore::View*>& tiles)
    {
        for (aurore::View* view : box->getChildren())
        {
            if (auto* part = dynamic_cast<Part*>(view))
                collect(part, tiles);
            else if (aurore::View* target = view->getDefaultFocus())
                tiles.push_back(target);
        }
    }

    void take_share(aurore::View* view, float share, aurore::Axis axis)
    {
        view->setGrow(share);
        // The share alone, not its text's size
        if (axis == aurore::Axis::ROW)
            view->setWidth(0);
        else
            view->setHeight(0);
    }
} // namespace

Grid::Grid(float space)
    : aurore::Box(aurore::Axis::COLUMN)
    , gap(space)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setGap(aurore::dp(space));
}

aurore::Box* Grid::make_part(aurore::Axis axis)
{
    auto* part = new Part(axis, this);
    part->setGap(aurore::dp(this->gap));
    return part;
}

void Grid::add_row(float height)
{
    aurore::Box* row = this->make_part(aurore::Axis::ROW);
    if (height > 0)
    {
        row->setHeight(aurore::dp(height));
        row->setShrink(0);
    }
    else
        take_share(row, 1, aurore::Axis::COLUMN);
    this->addView(row);
}

void Grid::add(aurore::View* view, float share)
{
    if (this->getChildren().empty())
        this->add_row();
    if (share > 0)
        take_share(view, share, aurore::Axis::ROW);
    static_cast<aurore::Box*>(this->getChildren().back())->addView(view);
}

void Grid::add_stack(const std::vector<aurore::View*>& views, float share)
{
    aurore::Box* stack = this->make_part(aurore::Axis::COLUMN);
    for (aurore::View* view : views)
    {
        take_share(view, 1, aurore::Axis::COLUMN);
        stack->addView(view);
    }
    this->add(stack, share);
}

aurore::View* Grid::getNextFocus(aurore::FocusDirection direction, aurore::View*)
{
    using aurore::FocusDirection;
    const bool vertical = direction == FocusDirection::UP || direction == FocusDirection::DOWN;
    const bool forward  = direction == FocusDirection::DOWN || direction == FocusDirection::RIGHT;
    // Along the way pressed, and across it
    struct Span
    {
        float from, to, low, high;
    };
    const auto span = [vertical](const aurore::View* view)
    {
        const aurore::Rect at = const_cast<aurore::View*>(view)->getFrame();
        return vertical ? Span { at.getMinY(), at.getMaxY(), at.getMinX(), at.getMaxX() } : Span { at.getMinX(), at.getMaxX(), at.getMinY(), at.getMaxY() };
    };

    std::vector<aurore::View*> tiles;
    for (aurore::View* row : this->getChildren())
        collect(static_cast<aurore::Box*>(row), tiles);
    aurore::View* focus = aurore::Application::getCurrentFocus();
    if (std::ranges::find(tiles, focus) != tiles.end())
    {
        const Span here = span(focus);
        if (focus != this->reached || vertical != this->upright)
            this->middle = (here.low + here.high) / 2;

        aurore::View* best = nullptr;
        float distance     = 0;
        for (aurore::View* view : tiles)
        {
            const Span there = span(view);
            const float way  = forward ? there.from - here.to : here.from - there.to;
            if (view == focus || way < -1)
                continue;
            // Left and right stay beside the tile left
            if (!vertical && (there.high <= here.low || there.low >= here.high))
                continue;
            const float aside = std::max({ there.low - this->middle, this->middle - there.high, 0.0f });
            const float away  = way + aside * 3;
            if (!best || away < distance)
            {
                best     = view;
                distance = away;
            }
        }
        if (best)
        {
            this->reached = best;
            this->upright = vertical;
            return best;
        }
    }
    this->reached = nullptr;
    return this->hasParent() ? this->getParent()->getNextFocus(direction, this) : nullptr;
}

aurore::Box* shortcut(const std::string& icon, const std::string& text, const std::string& state, float height)
{
    auto* box = new Pane();
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setHeight(aurore::dp(height));
    box->setPadding(0, aurore::dp(18), 0, aurore::dp(15));
    box->setAccessibilityRole(aurore::AccessibilityRole::BUTTON);
    pressable(box, aurore::dp(height / 2));
    if (!icon.empty())
    {
        CadranIcon* mark = kit::icon(icon.c_str(), 20, "cadran/text");
        mark->setMarginRight(aurore::dp(8));
        mark->setShrink(0);
        box->addView(mark);
    }
    box->addView(strong(text, NOTE_SIZE, "cadran/text"));
    if (!state.empty())
    {
        aurore::Label* said = strong(state, NOTE_SIZE, "cadran/amber", 700);
        said->setMarginLeft(aurore::dp(8));
        box->addView(said);
    }
    return box;
}

// ---------------------------------------------------------------------------
// Tabs
// ---------------------------------------------------------------------------

namespace
{
    constexpr float PILL_SIDES = 20;
} // namespace

Tabs::Tabs(const std::vector<std::string>& names, int selected, Mark what)
    : aurore::Box(aurore::Axis::ROW)
    , mark(what)
    , current(names.empty() ? 0 : std::clamp(selected, 0, (int)names.size() - 1))
    , left(current)
    , self(std::shared_ptr<Tabs*>(new Tabs*(this)))
{
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setHeight(aurore::dp(44));
    // The pills have their space in them
    const bool pill = what == Mark::PILL;
    this->setGap(aurore::dp(pill ? 6 : 28));
    // A touch finds boxes, not a label that takes no focus; as high as the row
    const auto touchable = [this](aurore::Label* label, std::function<void()> touched)
    {
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setAlignItems(aurore::AlignItems::CENTER);
        box->setAlignSelf(aurore::AlignSelf::STRETCH);
        box->addView(label);
        box->addGestureRecognizer(new aurore::TapGestureRecognizer(box, std::move(touched)));
        this->addView(box);
        return box;
    };
    const auto key = [this, &touchable](int end, aurore::ControllerButton button)
    {
        this->keys[end] = kit::label(aurore::Hint::getKeyIcon(button), 26, "cadran/text");
        touchable(this->keys[end], [this, end]()
            { this->step(end ? 1 : -1); })
            ->setShrink(0);
    };
    key(0, aurore::BUTTON_LB);
    for (size_t i = 0; i < names.size(); i++)
    {
        const bool shown     = (int)i == this->current;
        aurore::Label* label = strong(names[i], pill ? 19 : 21, this->ink(shown), pill ? 600 : 700);
        may_shrink(label);
        label->setAccessibilityRole(aurore::AccessibilityRole::TAB);
        this->labels.push_back(label);
        aurore::Box* box = touchable(label, [this, i]()
            { this->select((int)i); });
        box->setShrink(1);
        if (pill)
            box->setPadding(0, aurore::dp(PILL_SIDES), 0, aurore::dp(PILL_SIDES));
    }
    key(1, aurore::BUTTON_RB);
}

const char* Tabs::ink(bool shown) const
{
    if (this->mark == Mark::PILL)
        return shown ? "aurore/background" : "cadran/text";
    return shown ? "cadran/text" : "cadran/text2";
}

void Tabs::bind(aurore::View* screen)
{
    if (!screen)
        return;
    const std::weak_ptr<Tabs*> tabs = this->self;
    for (const int step : { -1, 1 })
        screen->registerAction("", step < 0 ? aurore::BUTTON_LB : aurore::BUTTON_RB, [tabs, step](aurore::View*)
            {
            if (const auto alive = tabs.lock())
                (*alive)->step(step);
            return true; }, true, true, aurore::SOUND_FOCUS_CHANGE);
}

void Tabs::step(int by)
{
    const int count = static_cast<int>(this->labels.size());
    int index       = this->current + by;
    if (this->wraps && count > 0)
        index = (index % count + count) % count;
    this->select(index);
}

void Tabs::select(int index)
{
    if (index < 0 || index >= (int)this->labels.size() || index == this->current)
        return;
    this->left    = this->current;
    this->current = index;
    this->since   = effects::motion() ? motion::now() : 0;
    for (size_t i = 0; i < this->labels.size(); i++)
        this->labels[i]->setThemeColor("textColor", this->ink((int)i == index));
    aurore::Application::requestRedraw();
    if (this->on_change)
        this->on_change(index);
}

void Tabs::set_name(int index, const std::string& name)
{
    if (index >= 0 && index < (int)this->labels.size())
        this->labels[index]->setText(name);
}

void Tabs::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    // The keys of the pad in hand now
    for (const int end : { 0, 1 })
        if (const std::string icon = aurore::Hint::getKeyIcon(end ? aurore::BUTTON_RB : aurore::BUTTON_LB); this->keys[end]->getFullText() != icon)
            this->keys[end]->setText(icon);
    // The line is over the names, the pill behind them
    if (this->mark == Mark::PILL)
        this->draw_mark(vg, y, height, ctx);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
    if (this->mark == Mark::LINE)
        this->draw_mark(vg, y, height, ctx);
}

void Tabs::draw_mark(NVGcontext* vg, float y, float height, aurore::FrameContext* ctx)
{
    if (this->labels.empty())
        return;
    const bool pill         = this->mark == Mark::PILL;
    const float t           = motion::ease_out(motion::progress(this->since, 160000.0f));
    const aurore::Rect from = this->labels[this->left]->getFrame(), to = this->labels[this->current]->getFrame();
    const float aside = pill ? aurore::dp(PILL_SIDES) : 0;
    const float start = from.getMinX() + (to.getMinX() - from.getMinX()) * t - aside;
    const float end   = from.getMaxX() + (to.getMaxX() - from.getMaxX()) * t + aside;
    const float line  = pill ? height : aurore::dp(5);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, start, y + height - line, end - start, line, line / 2);
    nvgFillColor(vg, this->a(ctx->theme[pill ? "cadran/text" : "cadran/teal"]));
    nvgFill(vg);
    if (t < 1.0f)
        aurore::Application::requestRedraw();
    else
        this->since = 0;
}

// ---------------------------------------------------------------------------
// Column
// ---------------------------------------------------------------------------

Column::Column()
    : aurore::Box(aurore::Axis::COLUMN)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setGap(aurore::dp(4));
}

void Column::add_group(const std::string& name)
{
    if (!this->entries.empty())
        this->group++;
    aurore::Label* label = caption(name, SMALLEST, "cadran/text2");
    label->setMarginLeft(aurore::dp(14));
    label->setMarginTop(aurore::dp(this->entries.empty() ? 0 : 10));
    label->setMarginBottom(aurore::dp(4));
    this->addView(label);
}

int Column::add(const std::string& name, const std::string& count, Lead lead, const std::string& mark)
{
    const int index = (int)this->entries.size();
    Entry entry;
    entry.lead  = lead;
    entry.group = this->group;
    entry.row   = new aurore::Box(aurore::Axis::ROW);
    entry.row->setAlignItems(aurore::AlignItems::CENTER);
    entry.row->setHeight(aurore::dp(lead == Lead::ICON || lead == Lead::INITIAL ? 48 : 44));
    entry.row->setPadding(0, aurore::dp(14), 0, aurore::dp(14));
    entry.row->setAccessibilityRole(aurore::AccessibilityRole::CELL);
    pressable(entry.row, aurore::dp(14));

    if (lead == Lead::RADIO)
    {
        entry.radio = radio_mark(false, 22);
        entry.radio->setMarginRight(aurore::dp(13));
        entry.row->addView(entry.radio);
    }
    else if (lead == Lead::ICON || lead == Lead::INITIAL)
    {
        const bool disc = lead == Lead::INITIAL;
        entry.square    = new aurore::Box(aurore::Axis::ROW);
        entry.square->setWidth(aurore::dp(36));
        entry.square->setHeight(aurore::dp(36));
        entry.square->setShrink(0);
        entry.square->setCornerRadius(aurore::dp(disc ? 18 : 11));
        entry.square->setAlignItems(aurore::AlignItems::CENTER);
        entry.square->setJustifyContent(aurore::JustifyContent::CENTER);
        entry.square->setMarginRight(aurore::dp(13));
        if (disc)
        {
            // The accounts' colours in turn, as their avatars everywhere; the navy on them
            static constexpr const char* DISCS[] = { "cadran/avatar0", "cadran/avatar1", "cadran/avatar2", "cadran/avatar3" };
            const auto before                    = std::ranges::count_if(this->entries, [](const Entry& e)
                                   { return e.lead == Lead::INITIAL; });
            entry.square->setThemeColor("backgroundColor", DISCS[before % 4]);
            entry.square->addView(strong(mark, 18, "cadran/navy", 700));
        }
        else
        {
            entry.icon = kit::icon(mark.c_str(), 22, "cadran/text");
            entry.square->addView(entry.icon);
        }
        entry.row->addView(entry.square);
    }

    aurore::Label* label = strong(name, 20, "cadran/text");
    label->setGrow(1);
    label->setShrink(1);
    entry.row->addView(label);
    entry.count = caption(count, SMALLEST, "cadran/text2");
    entry.count->setMarginLeft(aurore::dp(10));
    entry.count->setShrink(0);
    entry.row->addView(entry.count);

    entry.row->registerClickAction([this, index](aurore::View*)
        {
        this->choose(index);
        if (this->on_choose)
            this->on_choose(index);
        return true; });
    this->addView(entry.row);
    entry.name = name;
    this->entries.push_back(entry);
    this->set_count(index, count);
    this->show(this->entries.back());
    return index;
}

void Column::set_count(int index, const std::string& count)
{
    if (index < 0 || index >= (int)this->entries.size())
        return;
    Entry& entry         = this->entries[index];
    aurore::Label* label = entry.count;
    label->setText(count);
    // Without the letter of its disc
    entry.row->setAccessibilityLabel(count.empty() ? entry.name : entry.name + ", " + count);
    label->setVisibility(count.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}

void Column::choose(int index)
{
    if (index < 0 || index >= (int)this->entries.size())
        return;
    for (Entry& entry : this->entries)
    {
        const bool on = &entry == &this->entries[index];
        if (entry.group != this->entries[index].group || entry.chosen == on)
            continue;
        entry.chosen = on;
        this->show(entry);
    }
}

bool Column::is_chosen(int index) const
{
    return index >= 0 && index < (int)this->entries.size() && this->entries[index].chosen;
}

aurore::View* Column::entry(int index) const
{
    return index >= 0 && index < (int)this->entries.size() ? this->entries[index].row : nullptr;
}

void Column::show(Entry& entry)
{
    entry.row->setThemeColor("backgroundColor", entry.chosen ? "cadran/surf2" : "cadran/none");
    entry.row->setAccessibilitySelected(entry.chosen);
    entry.count->setThemeColor("textColor", entry.chosen ? "cadran/teal" : "cadran/text2");
    if (entry.radio)
        set_radio_mark(entry.radio, entry.chosen);
    if (entry.icon)
    {
        entry.square->setThemeColor("backgroundColor", entry.chosen ? FILL : QUIET_FILL);
        entry.icon->setThemeColor("color", entry.chosen ? FILL_INK : "cadran/text");
    }
}

} // namespace cadran::mosaic
