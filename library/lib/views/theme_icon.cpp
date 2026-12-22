// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/font.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/platform.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/theme_icon.hpp>

#ifdef AURORE_ICON_THEMES
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <vector>
#define NANOSVG_IMPLEMENTATION
#include <aurore/extern/nanosvg/nanosvg.h>
#endif

namespace aurore
{

#ifdef AURORE_ICON_THEMES
namespace
{
    // One contour of a shape, ready for nanovg, which fills by winding: a
    // filled shape's contours are turned so that each is an outline or a hole
    struct Contour
    {
        std::vector<float> points; // x, y: a start, then cubic Bezier curves
        bool closed = false;
        bool hole   = false; // fills only
    };

    struct Paint
    {
        icon_theme::Ink ink = icon_theme::Ink::TEXT;
        uint32_t color      = 0; // 0xRRGGBB, for Ink::OWN
        float alpha         = 1;
    };

    struct Layer
    {
        Paint paint;
        std::vector<Contour> contours;
        bool stroke = false;
        float width = 1, miter = 4;
        int cap = NVG_BUTT, join = NVG_MITER;
    };

    struct Icon
    {
        float width = 0, height = 0;
        std::vector<Layer> layers;
        bool strokes = false; // one of the layers is a stroke
    };

    // The contour as a polygon, its curves cut in `steps` segments
    std::vector<float> flatten(const std::vector<float>& points, int steps)
    {
        std::vector<float> out = { points[0], points[1] };
        for (size_t i = 0; i + 7 < points.size(); i += 6)
        {
            const float* p = &points[i];
            for (int step = 1; step <= steps; step++)
            {
                float t = (float)step / (float)steps, u = 1 - t;
                float a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;
                out.push_back(a * p[0] + b * p[2] + c * p[4] + d * p[6]);
                out.push_back(a * p[1] + b * p[3] + c * p[5] + d * p[7]);
            }
        }
        return out;
    }

    // 1 or -1: the way the polygon turns
    int direction(const std::vector<float>& polygon)
    {
        float area = 0;
        for (size_t i = 0, j = polygon.size() - 2; i < polygon.size(); j = i, i += 2)
            area += polygon[j] * polygon[i + 1] - polygon[i] * polygon[j + 1];
        return area < 0 ? -1 : 1;
    }

    bool inside(const std::vector<float>& polygon, float x, float y)
    {
        bool in = false;
        for (size_t i = 0, j = polygon.size() - 2; i < polygon.size(); j = i, i += 2)
        {
            float xi = polygon[i], yi = polygon[i + 1], xj = polygon[j], yj = polygon[j + 1];
            if (((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi) + xi))
                in = !in;
        }
        return in;
    }

    // Most of the points: two contours may touch
    bool contains(const std::vector<float>& outer, const std::vector<float>& inner)
    {
        size_t in = 0, all = inner.size() / 2;
        for (size_t i = 0; i < all; i++)
            in += inside(outer, inner[i * 2], inner[i * 2 + 1]) ? 1 : 0;
        return in * 2 > all;
    }

    Contour contourOf(const NSVGpath* path)
    {
        Contour out;
        out.points.assign(path->pts, path->pts + path->npts * 2);
        out.closed = path->closed;
        return out;
    }

    // The contours that bound the filled area. The SVG's rule counts, on each
    // side of a contour, the contours around (non-zero: with their direction,
    // even-odd: their number); one with paint on both sides bounds nothing.
    std::vector<Contour> fillContours(const NSVGshape* shape)
    {
        std::vector<Contour> contours;
        std::vector<std::vector<float>> polygons;
        for (const NSVGpath* path = shape->paths; path; path = path->next)
            if (path->npts >= 4)
            {
                contours.push_back(contourOf(path));
                polygons.push_back(flatten(contours.back().points, 8));
            }

        const bool evenOdd = shape->fillRule == NSVG_FILLRULE_EVENODD;
        auto filled        = [evenOdd](int count)
        { return evenOdd ? count % 2 != 0 : count != 0; };
        std::vector<Contour> out;
        for (size_t i = 0; i < contours.size(); i++)
        {
            int around = 0;
            for (size_t j = 0; j < contours.size(); j++)
                if (j != i && contains(polygons[j], polygons[i]))
                    around += evenOdd ? 1 : direction(polygons[j]);
            const bool before = filled(around);
            if (before == filled(around + (evenOdd ? 1 : direction(polygons[i]))))
                continue;
            out.push_back(contours[i]);
            out.back().hole = before;
        }
        return out;
    }

    // The layer's coverage on a grid of `pixels` by `pixels`, 0 to 1: each
    // pixel's exact covered area, from the signed areas its edges leave on
    // their right (outlines and holes turn opposite ways, see fillContours).
    // nanovg's own antialiasing widens a line that is not on whole pixels, which
    // shows on icons of 16 to 32 pixels made of lines of one.
    std::vector<float> coverage(const Icon& icon, const Layer& layer, int pixels, float rotate)
    {
        std::vector<float> area((size_t)pixels * pixels, 0.0f);
        const float scale = (float)pixels / std::max(icon.width, icon.height), half = (float)pixels / 2;
        const float angle = rotate * 3.14159265f / 180.0f, cosine = std::cos(angle), sine = std::sin(angle);
        auto edge = [&](float x0, float y0, float x1, float y1)
        {
            if (y0 == y1)
                return;
            const float dir = y0 < y1 ? 1.0f : -1.0f;
            if (y0 > y1)
                std::swap(x0, x1), std::swap(y0, y1);
            const float slope = (x1 - x0) / (y1 - y0), size = (float)pixels;
            for (int row = std::max(0, (int)std::floor(y0)); row < pixels && (float)row < y1; row++)
            {
                // The part of the edge in this row, its ends kept in the grid
                const float top = std::max(y0, (float)row), bottom = std::min(y1, (float)row + 1);
                if (bottom <= top)
                    continue;
                float left = std::clamp(x0 + (top - y0) * slope, 0.0f, size), right = std::clamp(x0 + (bottom - y0) * slope, 0.0f, size);
                if (left > right)
                    std::swap(left, right);
                const float height = (bottom - top) * dir;
                float* line        = &area[(size_t)row * pixels];
                const int first = (int)left, last = std::max(first, (int)std::ceil(right) - 1);
                // Up to each column, the share of the part and how much of the pixel is on its right
                float before = 0, previous = 0;
                for (int column = first; column <= last && column < pixels; column++)
                {
                    const float a = std::max(left, (float)column), b = std::min(right, (float)column + 1);
                    const float share   = right > left ? (b - a) / (right - left) : 1.0f;
                    const float covered = before + share * ((float)column + 1 - (a + b) / 2);
                    line[column] += height * (covered - previous);
                    before += share;
                    previous = covered;
                }
                if (last + 1 < pixels)
                    line[last + 1] += height * (1 - previous);
            }
        };
        for (const Contour& contour : layer.contours)
        {
            std::vector<float> points = flatten(contour.points, 16);
            const bool turned         = (direction(points) > 0) == contour.hole;
            for (size_t i = 0; i < points.size(); i += 2)
            {
                float x = (points[i] - icon.width / 2) * scale, y = (points[i + 1] - icon.height / 2) * scale;
                points[i]     = x * cosine - y * sine + half;
                points[i + 1] = x * sine + y * cosine + half;
            }
            for (size_t i = 0, j = points.size() - 2; i < points.size(); j = i, i += 2)
                if (turned)
                    edge(points[i], points[i + 1], points[j], points[j + 1]);
                else
                    edge(points[j], points[j + 1], points[i], points[i + 1]);
        }

        std::vector<float> out((size_t)pixels * pixels);
        for (int row = 0; row < pixels; row++)
        {
            float sum = 0;
            for (int column = 0; column < pixels; column++)
            {
                sum += area[(size_t)row * pixels + column];
                out[(size_t)row * pixels + column] = std::min(1.0f, std::abs(sum));
            }
        }
        return out;
    }

    // False for a gradient, which is not drawn
    bool paintOf(const NSVGpaint& from, float opacity, const std::string& provider, Paint& out)
    {
        if (from.type != NSVG_PAINT_COLOR)
            return false;
        // NanoSVG's colours are 0xAABBGGRR, the alpha being the paint's own opacity
        uint32_t rgb = (from.color & 0xFF) << 16 | (from.color & 0xFF00) | (from.color >> 16 & 0xFF);
        out.ink      = icon_theme::inkOf(rgb, provider);
        out.color    = rgb;
        out.alpha    = std::clamp(opacity, 0.0f, 1.0f) * (float)(from.color >> 24) / 255.0f;
        return true;
    }

    // The icons parsed so far, by provider and file (a null entry: not drawable, not asked twice)
    std::shared_ptr<const Icon> load(const std::string& provider, const std::string& path)
    {
        static std::map<std::string, std::shared_ptr<const Icon>> icons;
        const std::string key = provider + ":" + path;
        if (auto it = icons.find(key); it != icons.end())
            return it->second;
        icons[key] = nullptr;

        std::ifstream file(path, std::ios::binary);
        std::stringstream text;
        text << file.rdbuf();
        std::string svg = icon_theme::markInks(text.str(), provider); // the parser writes in it
        std::unique_ptr<NSVGimage, void (*)(NSVGimage*)> image(nsvgParse(svg.data(), "px", 96), nsvgDelete);
        if (!image || image->width <= 0 || image->height <= 0 || !image->shapes)
        {
            Logger::warning("Icon theme: {} could not be read as an SVG", path);
            return nullptr;
        }

        auto icon    = std::make_shared<Icon>();
        icon->width  = image->width;
        icon->height = image->height;
        for (const NSVGshape* shape = image->shapes; shape; shape = shape->next)
        {
            if (!(shape->flags & NSVG_FLAGS_VISIBLE))
                continue;
            if (shape->fill.type == NSVG_PAINT_LINEAR_GRADIENT || shape->fill.type == NSVG_PAINT_RADIAL_GRADIENT)
            {
                Logger::debug("Icon theme: {} has gradients, not drawn", path);
                return nullptr;
            }
            Layer fill;
            if (paintOf(shape->fill, shape->opacity, provider, fill.paint))
            {
                fill.contours = fillContours(shape);
                icon->layers.push_back(std::move(fill));
            }
            Layer stroke;
            if (shape->strokeWidth > 0 && paintOf(shape->stroke, shape->opacity, provider, stroke.paint))
            {
                icon->strokes = true;
                stroke.stroke = true;
                stroke.width  = shape->strokeWidth;
                stroke.miter  = shape->miterLimit;
                stroke.cap    = shape->strokeLineCap == NSVG_CAP_ROUND ? NVG_ROUND : shape->strokeLineCap == NSVG_CAP_SQUARE ? NVG_SQUARE
                                                                                                                             : NVG_BUTT;
                stroke.join   = shape->strokeLineJoin == NSVG_JOIN_ROUND ? NVG_ROUND : shape->strokeLineJoin == NSVG_JOIN_BEVEL ? NVG_BEVEL
                                                                                                                                : NVG_MITER;
                for (const NSVGpath* path = shape->paths; path; path = path->next)
                    if (path->npts >= 4)
                        stroke.contours.push_back(contourOf(path));
                icon->layers.push_back(std::move(stroke));
            }
        }
        Logger::verbose("Icon theme: read {} ({}x{}, {} layers)", path, icon->width, icon->height, icon->layers.size());
        return icons[key] = icon;
    }

    // The theme's icon for a size; null when no theme of the chain has one that can be drawn
    std::shared_ptr<const Icon> lookUp(const std::string& provider, const std::string& logical, float size, float& rotate)
    {
        static const std::vector<std::string> dirs = icon_theme::searchDirs();
        static std::map<std::string, std::vector<std::string>> chains; // by provider
        auto chain = chains.find(provider);
        if (chain == chains.end())
        {
            std::string user = Application::getPlatform()->getSystemIconTheme(provider);
            chain            = chains.emplace(provider, icon_theme::chain(dirs, provider, user)).first;
            std::string all;
            for (const auto& theme : chain->second)
                all += (all.empty() ? "" : ", ") + theme;
            Logger::info("Icon provider {}: themes {}", provider, all);
        }

        struct Found
        {
            std::shared_ptr<const Icon> icon;
            float rotate = 0;
        };
        static std::map<std::string, Found> found;
        std::string key = provider + ":" + logical + ":" + std::to_string(size);
        auto it         = found.find(key);
        if (it == found.end())
        {
            Found result;
            icon_theme::Entry entry;
            for (const auto& path : icon_theme::find(dirs, chain->second, provider, logical, size, &entry))
                if ((result.icon = load(provider, path)))
                    break;
            result.rotate = entry.rotate;
            it            = found.emplace(key, result).first;
        }
        rotate = it->second.rotate;
        return it->second.icon;
    }

    /// A label that draws a theme's icon as nanovg paths, in the interface's colours
    class ThemeIconLabel : public Label
    {
      public:
        ThemeIconLabel(std::string provider, std::string logical)
            : provider(std::move(provider))
            , logical(std::move(logical))
        {
        }

        ~ThemeIconLabel() override { this->releaseMasks(); }

        void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override
        {
            float side = std::min(width, height);
            if (float size = this->getFontSize(); size > 0)
                side = std::min(side, size);
            side = icon_theme::drawnSize(this->provider, side);
            if (side <= 0)
                return;
            if (side != this->side)
            {
                this->releaseMasks();
                this->side = side;
                this->icon = lookUp(this->provider, this->logical, side, this->rotate);
            }
            if (!this->icon)
                return;

            nvgSave(vg);
            nvgTranslate(vg, x + (width - side) / 2, y + (height - side) / 2);

            // The icons are drawn on a pixel grid: a corner on one of the
            // screen's pixels and a whole number of them, unless it is turned
            float t[6];
            nvgCurrentTransform(vg, t);
            const bool upright = t[1] == 0 && t[2] == 0 && t[0] > 0 && t[3] > 0;
            const int pixels   = upright ? (int)std::round(side * t[0]) : 0;
            if (upright)
                nvgTranslate(vg, (std::round(t[4]) - t[4]) / t[0], (std::round(t[5]) - t[5]) / t[3]);

            if (pixels > 0 && pixels <= MAX_MASK && !this->icon->strokes)
                this->drawMasks(vg, pixels, (float)pixels / t[0]);
            else
                this->drawPaths(vg, side);
            nvgRestore(vg);
        }

      private:
        // Above, a line that is not on whole pixels no longer shows
        static constexpr int MAX_MASK = 128;

        void releaseMasks()
        {
            for (int mask : this->masks)
                nvgDeleteImage(Application::getNVGContext(), mask);
            this->masks.clear();
            this->maskPixels = 0;
        }

        // One texture per layer, white: the colour is given as it is drawn, so
        // that it follows the text's
        void drawMasks(NVGcontext* vg, int pixels, float side)
        {
            if (this->maskPixels != pixels)
            {
                this->releaseMasks();
                this->maskPixels = pixels;
                std::vector<unsigned char> rgba((size_t)pixels * pixels * 4, 255);
                for (const Layer& layer : this->icon->layers)
                {
                    std::vector<float> alpha = coverage(*this->icon, layer, pixels, this->rotate);
                    for (size_t i = 0; i < alpha.size(); i++)
                        rgba[i * 4 + 3] = (unsigned char)std::lround(alpha[i] * 255);
                    this->masks.push_back(nvgCreateImageRGBA(vg, pixels, pixels, NVG_IMAGE_NEAREST, rgba.data()));
                }
            }
            for (size_t i = 0; i < this->masks.size(); i++)
            {
                NVGpaint paint   = nvgImagePattern(vg, 0, 0, side, side, 0, this->masks[i], 1);
                paint.innerColor = paint.outerColor = this->colorOf(this->icon->layers[i].paint);
                nvgBeginPath(vg);
                nvgRect(vg, 0, 0, side, side);
                nvgFillPaint(vg, paint);
                nvgFill(vg);
            }
        }

        void drawPaths(NVGcontext* vg, float side)
        {
            float scale = side / std::max(this->icon->width, this->icon->height);
            nvgTranslate(vg, side / 2, side / 2);
            if (this->rotate != 0)
                nvgRotate(vg, this->rotate * 3.14159265f / 180.0f);
            nvgScale(vg, scale, scale);
            nvgTranslate(vg, -this->icon->width / 2, -this->icon->height / 2);

            for (const Layer& layer : this->icon->layers)
            {
                nvgBeginPath(vg);
                for (const Contour& contour : layer.contours)
                {
                    const std::vector<float>& p = contour.points;
                    nvgMoveTo(vg, p[0], p[1]);
                    for (size_t i = 2; i + 5 < p.size(); i += 6)
                        nvgBezierTo(vg, p[i], p[i + 1], p[i + 2], p[i + 3], p[i + 4], p[i + 5]);
                    if (contour.closed)
                        nvgClosePath(vg);
                    if (!layer.stroke)
                        nvgPathWinding(vg, contour.hole ? NVG_HOLE : NVG_SOLID);
                }
                if (layer.stroke)
                {
                    nvgStrokeColor(vg, this->colorOf(layer.paint));
                    nvgStrokeWidth(vg, layer.width);
                    nvgLineCap(vg, layer.cap);
                    nvgLineJoin(vg, layer.join);
                    nvgMiterLimit(vg, layer.miter);
                    nvgStroke(vg);
                }
                else
                {
                    nvgFillColor(vg, this->colorOf(layer.paint));
                    nvgFill(vg);
                }
            }
        }

        NVGcolor colorOf(const Paint& paint)
        {
            auto rgb = [](uint32_t c)
            { return nvgRGB(c >> 16 & 0xFF, c >> 8 & 0xFF, c & 0xFF); };
            NVGcolor color;
            switch (paint.ink)
            {
                case icon_theme::Ink::TEXT:
                    color = this->getTextColor();
                    break;
                case icon_theme::Ink::BACKGROUND:
                    color = Application::getTheme()["aurore/background"];
                    break;
                case icon_theme::Ink::HIGHLIGHT:
                    // Breeze's is the accent as it fills a button, not the one made to be read as text
                    color = Application::getTheme()[this->provider == "breeze" ? "aurore/button/primary_enabled_background" : "aurore/accent"];
                    break;
                case icon_theme::Ink::OWN:
                    color = rgb(paint.color);
                    break;
                default:
                    color = rgb(icon_theme::inkColor(paint.ink, this->provider, Application::getThemeVariant() == ThemeVariant::DARK));
            }
            color.a *= paint.alpha;
            return this->a(color);
        }

        std::string provider, logical;
        std::shared_ptr<const Icon> icon;
        float side = 0, rotate = 0;
        std::vector<int> masks;
        int maskPixels = 0;
    };
} // namespace
#endif

Label* makeThemeIconLabel(const std::string& logical, float size)
{
#ifdef AURORE_ICON_THEMES
    const std::string& active = icon_provider::active();
    float rotate              = 0;
    if (!logical.empty() && icon_provider::isTheme(active) && lookUp(active, logical, icon_theme::drawnSize(active, size), rotate))
    {
        auto* themed = new ThemeIconLabel(active, logical);
        themed->setFontSize(size);
        themed->setSingleLine(true);
        themed->setHorizontalAlign(HorizontalAlign::CENTER);
        themed->setVerticalAlign(VerticalAlign::CENTER);
        return themed;
    }
#endif
    return nullptr;
}

Label* makeIconLabel(const std::string& text, float size)
{
    auto* label = new Label();
    int font    = Application::getFont(icon_provider::activeFont());
    label->setFont(font != FONT_INVALID ? font : Application::getFont(FONT_MATERIAL_ICONS));
    label->setFontSize(size);
    label->setSingleLine(true);
    label->setHorizontalAlign(HorizontalAlign::CENTER);
    label->setVerticalAlign(VerticalAlign::CENTER);
    label->setText(font != FONT_INVALID ? icon_provider::translate(icon_provider::active(), text) : text);

#ifdef AURORE_ICON_THEMES
    const std::string& active = icon_provider::active();
    if (icon_provider::isTheme(active))
    {
        std::string logical = icon_provider::logicalName(text);
        if (Label* themed = makeThemeIconLabel(logical, size))
        {
            // Same measures as the glyph: the label sizes itself from its text
            themed->setFont(label->getFont());
            themed->setText(icon_provider::translate("material", text));
            delete label;
            return themed;
        }
        Logger::debug("Icon theme {}: no icon for \"{}\", drawn in Material", active, logical.empty() ? text : logical);
    }
#endif
    return label;
}

} // namespace aurore
