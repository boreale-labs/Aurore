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
    constexpr float TILE_RADIUS = 26;
    constexpr float TILE_SIDES  = 24;
    constexpr float TILE_TOP    = 22;
    constexpr float TILE_BOTTOM = 20;
    constexpr float TITLE_SIZE  = 25;
    constexpr float NOTE_SIZE   = 19;
    constexpr float PILL_HEIGHT = 34;
    constexpr float PILL_TEXT   = 18;
    constexpr float SMALLEST    = 17; // no text of the look under it at the normal text size
    // The display face's figures, as tall as the pixel font's at the same size
    constexpr float DISPLAY_FIGURES = 0.76f;

    const char* const FACES[] = { "cadran/pixel", "cadran/mono", "cadran/strong" };

    const char* face_name(Face face) { return FACES[static_cast<int>(face)]; }

    // The theme's keys that are the look's third surface and the ink on the fills
    constexpr const char* QUIET_FILL = "aurore/button/default_enabled_background";
    constexpr const char* FILL_INK   = "aurore/button/primary_enabled_text";
    constexpr const char* FILL       = "cadran/teal_fill";

    bool light_theme() { return aurore::Application::getThemeVariant() == aurore::ThemeVariant::LIGHT; }

    // A small count or caption: the MONO font when there is one
    aurore::Label* mono(const std::string& text, float size, const char* color_key)
    {
        aurore::Label* label = kit::label(text, size, color_key);
        if (const int font = aurore::Application::getFont(face_name(Face::MONO)); font != aurore::FONT_INVALID)
            label->setFont(font);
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

    struct Inks
    {
        const char* fill;
        const char* text; // nullptr: whichever of the two themes' inks reads on it
    };

    Inks inks_of(Tone tone)
    {
        switch (tone)
        {
            case Tone::ACCENT:
                return { FILL, FILL_INK };
            case Tone::WARN:
                return { "cadran/amber_fill", nullptr };
            case Tone::DANGER:
                return { "cadran/coral_fill", nullptr };
            case Tone::WHITE:
                return { nullptr, nullptr };
            case Tone::QUIET:
                break;
        }
        return { QUIET_FILL, "cadran/text" };
    }

    // A filled pill: what it is filled with is looked up as it is drawn, and so is the
    // ink of its text where no key of the theme holds it
    class Pill : public aurore::Box
    {
      public:
        Pill(const std::string& text, Tone tone, const std::string& icon_name)
            : aurore::Box(aurore::Axis::ROW)
            , inks(inks_of(tone))
        {
            this->setAlignItems(aurore::AlignItems::CENTER);
            this->setHeight(aurore::dp(PILL_HEIGHT));
            this->setPadding(0, aurore::dp(15), 0, aurore::dp(icon_name.empty() ? 15 : 12));
            this->setCornerRadius(aurore::dp(PILL_HEIGHT / 2));
            this->setHighlightCornerRadius(aurore::dp(PILL_HEIGHT / 2));
            this->setShrink(1);
            const char* key = this->inks.text ? this->inks.text : "cadran/text";
            if (!icon_name.empty())
            {
                this->icon = kit::icon(icon_name.c_str(), 18, key);
                this->icon->setMarginRight(aurore::dp(7));
                this->icon->setShrink(0);
                this->addView(this->icon);
            }
            this->words = strong(text, PILL_TEXT, key);
            may_shrink(this->words);
            this->addView(this->words);
            this->follow_theme();
        }

        void onThemeChanged() override
        {
            aurore::Box::onThemeChanged();
            this->follow_theme();
        }

        void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx) override
        {
            nvgBeginPath(vg);
            nvgRoundedRect(vg, x, y, width, height, std::min(this->getCornerRadius(), height / 2));
            nvgFillColor(vg, this->a(this->fill(ctx->theme)));
            nvgFill(vg);
            aurore::Box::draw(vg, x, y, width, height, style, ctx);
        }

      private:
        NVGcolor fill(aurore::Theme theme) const { return this->inks.fill ? theme[this->inks.fill] : nvgRGB(255, 255, 255); }

        void follow_theme()
        {
            if (this->inks.text)
                return;
            // The dark ink is one theme's background or the other's text
            aurore::Theme theme  = aurore::Application::getTheme();
            const NVGcolor under = this->fill(theme), one = theme["cadran/text"], other = theme["aurore/background"];
            const char* key = aurore::Theme::contrast(one, under) >= aurore::Theme::contrast(other, under) ? "cadran/text" : "aurore/background";
            this->words->setThemeColor("textColor", key);
            if (this->icon)
                this->icon->setThemeColor("color", key);
        }

        Inks inks;
        aurore::Label* words = nullptr;
        CadranIcon* icon     = nullptr;
    };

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
    if (const int face = aurore::Application::getFont(face_name(Face::STRONG)); face != aurore::FONT_INVALID)
        label->setFont(face);
    else
        label->setFontWeight(weight);
}

bool wanted()
{
    return aurore::Application::getVariant("home") == "mosaic";
}

bool load_face(Face face, const std::string& path)
{
    const std::string name = face_name(face);
    if (!aurore::Application::loadFontFromFile(name, path))
    {
        aurore::Logger::warning("cadran: the font \"{}\" was not read from {}, the usual one is used", name, path);
        return false;
    }
    // fontstash looks one level deep: each of the text's fonts, the display face first
    // for the figures
    NVGcontext* vg = aurore::Application::getNVGContext();
    const int font = aurore::Application::getFont(name);
    std::vector<int> behind;
    if (face == Face::PIXEL)
        behind = { aurore::Application::getFont("cadran/digits"), aurore::Application::getFont("cadran/bold") };
    const int text = aurore::Application::getDefaultFont();
    behind.push_back(text);
    for (int i = 0, other; (other = nvgGetFallbackFont(vg, text, i)) != aurore::FONT_INVALID; i++)
        behind.push_back(other);
    for (int other : behind)
        if (other != aurore::FONT_INVALID && other != font)
            nvgAddFallbackFontId(vg, font, other);
    aurore::Logger::debug("cadran: the font \"{}\" read from {}, {} behind it", name, path, behind.size());
    return true;
}

bool has_face(Face face)
{
    return aurore::Application::getFont(face_name(face)) != aurore::FONT_INVALID;
}

aurore::View* make_backdrop() { return new Backdrop(); }

aurore::Box* pill(const std::string& text, Tone tone, const std::string& icon) { return new Pill(text, tone, icon); }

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
// Tile
// ---------------------------------------------------------------------------

Picture::Picture(Placement placement)
    : place(placement)
{
    this->setFocusable(false);
    this->setPositionType(aurore::PositionType::ABSOLUTE);
    this->setPositionRight(aurore::dp(placement.right));
    this->setPositionBottom(aurore::dp(placement.bottom));
    this->setHeight(aurore::dp(placement.height));
    this->setWidth(0); // its picture's, once it has one
    this->setCulled(false);
    this->setClipsToBounds(false); // its tile cuts it, not its own upright frame
}

void Picture::innerSetImage(int texture)
{
    aurore::Image::innerSetImage(texture);
    if (this->originalImageHeight > 0)
        this->setWidth(aurore::dp(this->place.height) * this->originalImageWidth / this->originalImageHeight);
}

void Picture::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext*)
{
    aurore::Box* tile = this->getParent();
    if (this->texture == 0 || !tile || width <= 0)
        return;
    const aurore::Rect frame = tile->getFrame();
    const auto turn          = [&]
    {
        nvgTranslate(vg, x + width / 2, y + height / 2);
        nvgRotate(vg, nvgDegToRad(this->place.angle));
    };
    nvgSave(vg);
    if (this->place.radius > 0)
    {
        // A cover: its own corners, the tile's straight edges
        nvgIntersectScissor(vg, frame.getMinX(), frame.getMinY(), frame.getWidth(), frame.getHeight());
        turn();
        nvgBeginPath(vg);
        nvgRoundedRect(vg, -width / 2, -height / 2, width, height, aurore::dp(this->place.radius));
        nvgFillPaint(vg, nvgImagePattern(vg, -width / 2, -height / 2, width, height, 0, this->texture, this->getAlpha()));
        nvgFill(vg);
    }
    else
    {
        // A cut-out: the tile's whole shape painted with it, its rounded corners included,
        // within the picture's own rectangle (past it, its edge pixels would be repeated)
        nvgSave(vg);
        turn();
        const NVGpaint paint = nvgImagePattern(vg, -width / 2, -height / 2, width, height, 0, this->texture, this->getAlpha());
        nvgIntersectScissor(vg, -width / 2, -height / 2, width, height);
        // The paint keeps the turn it was made under, the path is the tile's
        nvgFillPaint(vg, paint);
        nvgRotate(vg, -nvgDegToRad(this->place.angle));
        nvgTranslate(vg, -(x + width / 2), -(y + height / 2));
        nvgBeginPath(vg);
        nvgRoundedRect(vg, frame.getMinX(), frame.getMinY(), frame.getWidth(), frame.getHeight(), tile->getCornerRadius());
        nvgFill(vg);
        nvgRestore(vg);
    }
    nvgRestore(vg);
}

Tile::Tile(const std::string& name)
    : aurore::Box(aurore::Axis::COLUMN)
{
    this->setAlignItems(aurore::AlignItems::FLEX_START);
    this->setPadding(aurore::dp(TILE_TOP), aurore::dp(TILE_SIDES), aurore::dp(TILE_BOTTOM), aurore::dp(TILE_SIDES));
    this->setAccessibilityRole(aurore::AccessibilityRole::CELL);
    this->setHideClickAnimation(true); // it dips instead
    pressable(this, aurore::dp(TILE_RADIUS));

    this->title = kit::display("", TITLE_SIZE);
    this->title->setLineHeight(1.1f);
    this->title->setShrink(0);
    this->addView(this->title);

    this->figure = new CadranDigits();
    this->figure->setSmallUnits(true);
    this->figure->setFace(face_name(Face::PIXEL));
    this->figure->setVisibility(aurore::Visibility::GONE);
    this->addView(this->figure);

    this->note = strong("", NOTE_SIZE, "cadran/text2");
    this->note->setLineHeight(1.3f);
    may_shrink(this->note);
    this->note->setVisibility(aurore::Visibility::GONE);
    this->addView(this->note);

    auto* room = new aurore::Box();
    room->setGrow(1);
    this->addView(room);

    this->foot = new aurore::Box(aurore::Axis::ROW);
    this->foot->setShrink(0);
    this->foot->setAlignSelf(aurore::AlignSelf::STRETCH);
    this->foot->setMarginLeft(aurore::dp(-2));
    this->addView(this->foot);

    this->set_title(name);
    this->show_inks();
}

void Tile::set_title(const std::string& name) { this->title->setText(cadran::upper(name)); }

void Tile::set_figure(const std::string& text, float size)
{
    this->figure->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    if (text.empty())
        return;
    const float drawn = aurore::dp(has_face(Face::PIXEL) ? size : size * DISPLAY_FIGURES);
    this->figure->setFontSize(drawn);
    this->figure->setText(text);
    // The view is as high as a line of text; the figures, two thirds of it
    this->figure->setMarginTop(aurore::dp(size * 0.36f - 7) - drawn * 0.14f);
    this->figure->setMarginBottom(-drawn * 0.14f);
}

void Tile::set_note(const std::string& text)
{
    this->note->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    // On one line, made smaller when it has to be, but where the app breaks it
    this->note->setSingleLine(text.find('\n') == std::string::npos);
    this->note->setText(text);
    this->note->setMarginTop(aurore::dp(8));
}

void Tile::set_pill(const std::string& text, Tone tone, const std::string& icon)
{
    this->foot->clearViews();
    if (!text.empty())
        this->foot->addView(pill(text, tone, icon));
}

void Tile::set_filled(bool on)
{
    this->filled = on;
    this->show_inks();
}

void Tile::show_inks()
{
    this->title->setThemeColor("textColor", this->filled ? FILL_INK : "cadran/text");
    this->figure->setThemeColor("textColor", this->filled ? FILL_INK : "cadran/text");
    this->note->setThemeColor("textColor", this->filled ? FILL_INK : "cadran/text2");
    // A state on the fill, a caption elsewhere
    const int small = aurore::Application::getFont(face_name(Face::MONO));
    if (this->filled)
        make_strong(this->note);
    else
    {
        this->note->setFontWeight(400);
        this->note->setFont(small == aurore::FONT_INVALID ? aurore::Application::getDefaultFont() : small);
    }
}

Picture* Tile::add_picture(Placement placement)
{
    auto* picture = new Picture(placement);
    this->addView(picture, this->pictures.size()); // under the words
    this->pictures.push_back(picture);
    return picture;
}

void Tile::clear_pictures()
{
    for (Picture* picture : this->pictures)
        this->removeView(picture);
    this->pictures.clear();
}

void Tile::frame(aurore::FrameContext* ctx)
{
    // Pressed, the whole tile dips about its middle, as a chip does (kit::Chip)
    const float press = effects::motion() ? this->getClickAlpha() : 0.0f;
    if (press <= 0.0f)
    {
        aurore::Box::frame(ctx);
        return;
    }
    const aurore::Rect at = this->getFrame();
    const float scale     = 1.0f - 0.03f * press;
    nvgSave(ctx->vg);
    nvgTranslate(ctx->vg, at.getMidX(), at.getMidY());
    nvgScale(ctx->vg, scale, scale);
    nvgTranslate(ctx->vg, -at.getMidX(), -at.getMidY());
    aurore::Box::frame(ctx);
    nvgRestore(ctx->vg);
}

void Tile::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    const float radius = this->getCornerRadius();
    const auto shape   = [&](float down)
    {
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y + down, width, height, radius);
    };
    // White on a pale screen: a line under it keeps its foot
    if (light_theme())
    {
        shape(aurore::dp(2));
        nvgFillColor(vg, this->a(ctx->theme["cadran/line"]));
        nvgFill(vg);
    }
    NVGpaint paint;
    if (this->filled)
    {
        const NVGcolor fill = ctx->theme[FILL];
        paint               = nvgLinearGradient(vg, x, y, x + width * 0.55f, y + height, nvgLerpRGBA(fill, nvgRGB(255, 255, 255), 0.10f), fill);
    }
    else
        paint = nvgLinearGradient(vg, x + width * 0.4f, y, x + width * 0.6f, y + height, ctx->theme[light_theme() ? "cadran/surf" : "cadran/surf2"],
            ctx->theme["cadran/surf"]);
    shape(0);
    nvgFillPaint(vg, this->a(paint));
    nvgFill(vg);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

// ---------------------------------------------------------------------------
// Grid, shortcut
// ---------------------------------------------------------------------------

Grid::Grid(float space)
    : aurore::Box(aurore::Axis::COLUMN)
    , gap(space)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setGap(aurore::dp(space));
}

void Grid::add_row(float height)
{
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setAlignItems(aurore::AlignItems::STRETCH);
    row->setGap(aurore::dp(this->gap));
    if (height > 0)
    {
        row->setHeight(aurore::dp(height));
        row->setShrink(0);
    }
    else
    {
        row->setGrow(1);
        row->setHeight(0);
    }
    this->addView(row);
}

void Grid::add(aurore::View* view, float share)
{
    if (this->getChildren().empty())
        this->add_row();
    if (share > 0)
    {
        view->setGrow(share);
        view->setWidth(0); // the share alone, not its text's width
    }
    static_cast<aurore::Box*>(this->getChildren().back())->addView(view);
}

aurore::View* Grid::getNextFocus(aurore::FocusDirection direction, aurore::View* current)
{
    if (direction != aurore::FocusDirection::UP && direction != aurore::FocusDirection::DOWN)
        return aurore::Box::getNextFocus(direction, current);

    const auto& rows = this->getChildren();
    const auto at    = std::ranges::find(rows, current);
    // The tile left: the focus, or the tile around it
    aurore::View* focus = aurore::Application::getCurrentFocus();
    if (at == rows.end() || !focus)
        return aurore::Box::getNextFocus(direction, current);
    if (focus != this->reached)
        this->middle = focus->getFrame().getMidX();

    const int step = direction == aurore::FocusDirection::UP ? -1 : 1;
    for (auto i = (at - rows.begin()) + step; i >= 0 && i < (std::ptrdiff_t)rows.size(); i += step)
    {
        auto* row = dynamic_cast<aurore::Box*>(rows[i]);
        if (!row)
            continue;
        aurore::View* best = nullptr;
        float distance     = 0;
        for (aurore::View* view : row->getChildren())
        {
            aurore::View* target = view->getDefaultFocus();
            if (!target)
                continue;
            const aurore::Rect frame = view->getFrame();
            const float away         = std::max({ frame.getMinX() - this->middle, this->middle - frame.getMaxX(), 0.0f });
            if (!best || away < distance)
            {
                best     = target;
                distance = away;
            }
        }
        if (best)
        {
            this->reached = best;
            return best;
        }
    }
    this->reached = nullptr;
    return this->hasParent() ? this->getParent()->getNextFocus(direction, this) : nullptr;
}

aurore::Box* shortcut(const std::string& icon, const std::string& text, const std::string& state)
{
    auto* box = new aurore::Box(aurore::Axis::ROW);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setHeight(aurore::dp(46));
    box->setPadding(0, aurore::dp(18), 0, aurore::dp(18));
    box->setThemeColor("backgroundColor", "cadran/surf");
    box->setAccessibilityRole(aurore::AccessibilityRole::BUTTON);
    pressable(box, aurore::dp(15));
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

Tabs::Tabs(const std::vector<std::string>& names, int selected)
    : aurore::Box(aurore::Axis::ROW)
    , current(names.empty() ? 0 : std::clamp(selected, 0, (int)names.size() - 1))
    , left(current)
    , self(std::shared_ptr<Tabs*>(new Tabs*(this)))
{
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setHeight(aurore::dp(44));
    this->setGap(aurore::dp(28));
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
            { this->select(this->current + (end ? 1 : -1)); })
            ->setShrink(0);
    };
    key(0, aurore::BUTTON_LB);
    for (size_t i = 0; i < names.size(); i++)
    {
        const bool shown     = (int)i == this->current;
        aurore::Label* label = strong(names[i], 21, shown ? "cadran/text" : "cadran/text2", 700);
        may_shrink(label);
        label->setAccessibilityRole(aurore::AccessibilityRole::TAB);
        this->labels.push_back(label);
        touchable(label, [this, i]()
            { this->select((int)i); })
            ->setShrink(1);
    }
    key(1, aurore::BUTTON_RB);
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
                (*alive)->select((*alive)->current + step);
            return true; }, true, true, aurore::SOUND_FOCUS_CHANGE);
}

void Tabs::select(int index)
{
    if (index < 0 || index >= (int)this->labels.size() || index == this->current)
        return;
    this->left    = this->current;
    this->current = index;
    this->since   = effects::motion() ? motion::now() : 0;
    for (size_t i = 0; i < this->labels.size(); i++)
        this->labels[i]->setThemeColor("textColor", (int)i == index ? "cadran/text" : "cadran/text2");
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
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
    if (this->labels.empty())
        return;
    const float t           = motion::ease_out(motion::progress(this->since, 160000.0f));
    const aurore::Rect from = this->labels[this->left]->getFrame(), to = this->labels[this->current]->getFrame();
    const float start = from.getMinX() + (to.getMinX() - from.getMinX()) * t;
    const float end   = from.getMaxX() + (to.getMaxX() - from.getMaxX()) * t;
    const float line  = aurore::dp(5);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, start, y + height - line, end - start, line, line / 2);
    nvgFillColor(vg, this->a(ctx->theme["cadran/teal"]));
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
    aurore::Label* label = mono(name, SMALLEST, "cadran/text2");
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
    entry.count = mono(count, SMALLEST, "cadran/text2");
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
