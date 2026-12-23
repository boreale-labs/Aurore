// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

#include <aurore/cadran/ui/horizon.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

namespace cadran::horizon
{

namespace
{
    constexpr float LINE       = 12; // the line's thickness
    constexpr float KNOB       = 11;
    constexpr float LIGHT      = 17;
    constexpr float HALO       = 76;
    constexpr float LIGHT_HIGH = 118; // over the line
    constexpr float WORDS      = 18;
    constexpr float WORDS_GAP  = 8; // from the line to the words
    constexpr float WORDS_NEAR = 14; // between two of them
    constexpr float MARK_GAP   = 10; // from a picture to the line
    constexpr float MARKS_NEAR = 6;
    constexpr float SIDE       = 210; // the ends of the top bar
    constexpr float CHANGE_US  = 320000.0f;

    bool light_theme() { return aurore::Application::getThemeVariant() == aurore::ThemeVariant::LIGHT; }

    NVGcolor steel(aurore::Theme theme) { return light_theme() ? nvgRGB(255, 255, 255) : theme["cadran/text"]; }

    float mix(float a, float b, float t) { return a + (b - a) * t; }

    aurore::Label* words(const char* ink)
    {
        aurore::Label* label = kit::label("", WORDS, ink);
        label->setSingleLine(true);
        label->setShrink(1);
        return label;
    }

    void say(aurore::Label* label, const std::string& text)
    {
        label->setText(text);
        label->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    }
} // namespace

bool wanted()
{
    return aurore::Application::getVariant("home") == "horizon";
}

mosaic::Tabs* places(const std::vector<std::string>& names, int selected)
{
    return new mosaic::Tabs(names, selected, mosaic::Tabs::Mark::PILL);
}

aurore::Box* top_bar(aurore::View* brand, aurore::View* places, aurore::View* end)
{
    auto* bar = new aurore::Box(aurore::Axis::ROW);
    bar->setAlignItems(aurore::AlignItems::CENTER);
    bar->setHeight(aurore::dp(84));
    // Both sides as wide as each other, whatever is in them: the places stay in the middle
    const auto side = [bar](aurore::View* view, aurore::JustifyContent justify)
    {
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setAlignItems(aurore::AlignItems::CENTER);
        box->setJustifyContent(justify);
        box->setWidth(0);
        box->setMinWidth(aurore::dp(SIDE));
        box->setGrow(1);
        if (view)
            box->addView(view);
        bar->addView(box);
    };
    side(brand, aurore::JustifyContent::FLEX_START);
    if (places)
    {
        places->setShrink(1);
        bar->addView(places);
    }
    side(end, aurore::JustifyContent::FLEX_END);
    return bar;
}

ShoreLine::ShoreLine(float high)
    : aurore::Box(aurore::Axis::ROW)
    , above(high)
{
    this->setFocusable(false);
    this->setAlignItems(aurore::AlignItems::FLEX_START);
    this->setJustifyContent(aurore::JustifyContent::SPACE_BETWEEN);
    this->setPaddingTop(aurore::dp(this->above + LINE / 2 + WORDS_GAP));

    // Room is left for the word between them, in any language
    this->start = words("cadran/text2");
    this->start->setMaxWidthPercentage(30);
    this->addView(this->start);

    this->last = new aurore::Box(aurore::Axis::ROW);
    this->last->setMaxWidthPercentage(45);
    this->last->setShrink(1);
    this->end = words("cadran/text");
    mosaic::make_strong(this->end);
    this->end->setShrink(0);
    this->last->addView(this->end);
    this->note = words("cadran/text2");
    this->note->setMarginLeft(aurore::dp(6));
    this->last->addView(this->note);
    this->addView(this->last);

    this->word = words("cadran/text");
    mosaic::make_strong(this->word);
    this->word->setPositionType(aurore::PositionType::ABSOLUTE);
    this->word->setPositionTop(aurore::dp(this->above + LINE / 2 + WORDS_GAP));
    this->word->setPositionLeft(0);
    this->addView(this->word);

    this->set_ends("", "");
    this->set_word(0, "");
}

float ShoreLine::along(float at) const
{
    return this->to == this->from ? 0.0f : std::clamp((at - this->from) / (this->to - this->from), 0.0f, 1.0f);
}

void ShoreLine::set_range(float first, float final)
{
    if (first == this->from && final == this->to)
        return;
    this->from  = first;
    this->to    = final;
    this->since = 0;
    // What it showed was on another scale: the next parts do not come from there
    this->rescaled = !this->parts.empty();
    aurore::Application::requestRedraw();
}

void ShoreLine::set_parts(std::vector<Part> to_show)
{
    const float t = motion::ease_out(motion::progress(this->since, CHANGE_US));
    // From where the line is now, were it still moving
    for (size_t i = 0; i < this->parts.size() && i < this->before.size(); i++)
    {
        this->before[i].from = mix(this->before[i].from, this->parts[i].from, t);
        this->before[i].to   = mix(this->before[i].to, this->parts[i].to, t);
    }
    const bool shown = !this->parts.empty() && !std::exchange(this->rescaled, false);
    this->parts      = std::move(to_show);
    // A new part grows from where it begins
    for (size_t i = this->before.size(); i < this->parts.size(); i++)
        this->before.push_back({ this->parts[i].from, this->parts[i].from });
    this->before.resize(this->parts.size());
    this->since = shown && effects::motion() ? motion::now() : 0;
    aurore::Application::requestRedraw();
}

void ShoreLine::add_mark(float at, aurore::View* view)
{
    view->setPositionType(aurore::PositionType::ABSOLUTE);
    view->setPositionLeft(0);
    view->setPositionTop(0);
    this->marks.push_back({ at, view });
    this->addView(view);
}

void ShoreLine::clear_marks()
{
    for (const Mark& mark : std::exchange(this->marks, {}))
        aurore::Box::removeView(mark.view);
}

void ShoreLine::removeView(aurore::View* view, bool free)
{
    std::erase_if(this->marks, [view](const Mark& mark)
        { return mark.view == view; });
    aurore::Box::removeView(view, free);
}

void ShoreLine::clearViews(bool free)
{
    for (const Mark& mark : std::exchange(this->marks, {}))
        aurore::Box::removeView(mark.view, free);
}

void ShoreLine::set_light(float at, bool to_the_end)
{
    this->light = at;
    this->lit   = true;
    this->way   = to_the_end;
    aurore::Application::requestRedraw();
}

void ShoreLine::clear_light()
{
    this->lit = false;
    aurore::Application::requestRedraw();
}

void ShoreLine::set_ends(const std::string& first, const std::string& final, const std::string& after)
{
    // An empty first one still holds the last at the end of the line
    this->start->setText(first);
    say(this->end, final);
    say(this->note, after);
}

void ShoreLine::set_word(float at, const std::string& text)
{
    this->word_at = at;
    say(this->word, text);
    aurore::Application::requestRedraw(); // the same text elsewhere
}

void ShoreLine::place(float width)
{
    const auto show = [](aurore::View* view, bool shown)
    {
        const auto wanted = shown ? aurore::Visibility::VISIBLE : aurore::Visibility::INVISIBLE;
        if (view->getVisibility() != wanted)
            view->setVisibility(wanted);
    };
    // The last one first: it keeps its place
    std::vector<std::pair<float, float>> taken;
    for (auto mark = this->marks.rbegin(); mark != this->marks.rend(); ++mark)
    {
        const float wide = mark->view->getWidth(), near = aurore::dp(MARKS_NEAR);
        const float left = std::clamp(this->along(mark->at) * width - wide / 2, 0.0f, std::max(0.0f, width - wide));
        const bool room  = std::ranges::none_of(taken, [&](const auto& one)
             { return left < one.second + near && one.first < left + wide + near; });
        show(mark->view, room);
        if (!room)
            continue;
        taken.emplace_back(left, left + wide);
        mark->view->setTranslationX(left);
        mark->view->setTranslationY(aurore::dp(this->above - LINE / 2 - MARK_GAP) - mark->view->getHeight());
    }

    if (this->word->getFullText().empty())
        return;
    const float wide = this->word->getWidth(), near = aurore::dp(WORDS_NEAR);
    const float low  = this->start->getWidth() > 0 ? this->start->getWidth() + near : 0.0f;
    const float high = width - wide - (this->last->getWidth() > 0 ? this->last->getWidth() + near : 0.0f);
    show(this->word, low <= high);
    if (low <= high)
        this->word->setTranslationX(std::clamp(this->along(this->word_at) * width - wide / 2, low, high));
}

void ShoreLine::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx)
{
    this->place(width);
    const float thick = aurore::dp(LINE), round = thick / 2, middle = y + aurore::dp(this->above), top = middle - round;
    aurore::Theme theme = ctx->theme;

    NVGcolor track = steel(theme);
    track.a        = light_theme() ? 0.75f : 0.24f;
    nvgBeginPath(vg);
    nvgRoundedRect(vg, x, top, width, thick, round);
    nvgFillColor(vg, this->a(track));
    nvgFill(vg);

    const float t = motion::ease_out(motion::progress(this->since, CHANGE_US));
    const auto at = [&](size_t i)
    {
        const Part &old = this->before[i], &now = this->parts[i];
        return std::pair { mix(this->along(old.from), this->along(now.from), t) * width, mix(this->along(old.to), this->along(now.to), t) * width };
    };
    // Those with something to show, now or a moment ago
    const float least = std::min(this->from, this->to), most = std::max(this->from, this->to);
    std::vector<size_t> seen;
    for (size_t i = 0; i < this->parts.size(); i++)
    {
        const Part& part         = this->parts[i];
        const auto [left, right] = at(i);
        if (right - left >= 0.5f || (part.to > part.from && part.to >= least && part.from <= most))
            seen.push_back(i);
    }
    for (size_t n = 0; n < seen.size(); n++)
    {
        const size_t i     = seen[n];
        auto [left, right] = at(i);
        // Square where it meets another, round where it stands alone
        const bool joins  = n > 0 && std::abs(at(seen[n - 1]).second - left) < 0.5f;
        const bool joined = n + 1 < seen.size() && std::abs(at(seen[n + 1]).first - right) < 0.5f;
        if (!joins && !joined && right - left < thick)
        {
            left  = std::clamp((left + right - thick) / 2, 0.0f, std::max(0.0f, width - thick));
            right = left + thick;
        }
        const float first = joins ? 0 : std::min(round, right - left), final = joined ? 0 : std::min(round, right - left);
        NVGcolor ink = theme[mosaic::ink_of(this->parts[i].tone)];
        if (this->parts[i].ahead)
            ink.a *= 0.42f;
        nvgBeginPath(vg);
        nvgRoundedRectVarying(vg, x + left, top, right - left, thick, first, final, final, first);
        nvgFillColor(vg, this->a(ink));
        nvgFill(vg);
    }
    if (t < 1.0f)
        aurore::Application::requestRedraw();
    else
        this->since = 0;

    if (this->lit)
        this->draw_light(vg, x, middle, width, theme);
    aurore::Box::draw(vg, x, y, width, height, style, ctx);
}

void ShoreLine::draw_light(NVGcontext* vg, float x, float line, float width, aurore::Theme theme)
{
    const NVGcolor white = steel(theme);
    const float lx = x + this->along(this->light) * width, ly = line - aurore::dp(LIGHT_HIGH);

    // Its way to the end of the day: down a curve, level at first
    const float ex = x + width - aurore::dp(56), ey = line - aurore::dp(64), room = ex - lx - aurore::dp(LIGHT + 8);
    if (this->way && room > aurore::dp(24))
    {
        const int dots = std::min(64, (int)(room / aurore::dp(9)));
        nvgBeginPath(vg);
        for (int i = 0; i <= dots; i++)
        {
            const float u = (float)i / (float)dots;
            nvgCircle(vg, ex - room * (1 - u), mix(ly, ey, u * u), aurore::dp(1.3f));
        }
        NVGcolor ink = theme["cadran/text"]; // the light's own would be lost in a pale sky
        ink.a        = light_theme() ? 0.45f : 0.8f;
        nvgFillColor(vg, this->a(ink));
        nvgFill(vg);
    }

    const float halo = aurore::dp(HALO);
    NVGcolor glow = nvgRGB(255, 190, 110), gone = glow;
    glow.a = light_theme() ? 0.45f : 0.50f;
    gone.a = 0;
    nvgBeginPath(vg);
    nvgCircle(vg, lx, ly, halo);
    nvgFillPaint(vg, this->a(nvgRadialGradient(vg, lx, ly, 0, halo, glow, gone)));
    nvgFill(vg);
    nvgBeginPath(vg);
    nvgCircle(vg, lx, ly, aurore::dp(LIGHT));
    nvgFillColor(vg, this->a(white));
    nvgFill(vg);

    // The same moment on the line, ringed to be seen on any part
    nvgBeginPath(vg);
    nvgCircle(vg, lx, line, aurore::dp(KNOB));
    nvgFillColor(vg, this->a(white));
    nvgFill(vg);
    nvgStrokeColor(vg, this->a(theme[light_theme() ? "cadran/text" : "aurore/background"]));
    nvgStrokeWidth(vg, aurore::dp(3));
    nvgStroke(vg);
}
} // namespace cadran::horizon
