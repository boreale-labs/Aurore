// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/application.hpp>
#include <aurore/core/font.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/theme_icon.hpp>

#ifdef AURORE_ICON_THEMES
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <vector>
#define NANOSVG_IMPLEMENTATION
#include <aurore/extern/nanosvg/nanosvg.h>
#endif

namespace aurore
{

#ifdef AURORE_ICON_THEMES
namespace
{
    // The theme icons parsed so far, by file (a null entry: unreadable, not asked twice)
    std::map<std::string, std::shared_ptr<NSVGimage>>& cache()
    {
        static std::map<std::string, std::shared_ptr<NSVGimage>> icons;
        return icons;
    }

    std::shared_ptr<NSVGimage> load(const std::string& path)
    {
        auto& icons = cache();
        if (auto it = icons.find(path); it != icons.end())
            return it->second;
        std::shared_ptr<NSVGimage> image(nsvgParseFromFile(path.c_str(), "px", 96), nsvgDelete);
        if (!image || image->width <= 0 || image->height <= 0 || !image->shapes)
        {
            Logger::warning("Icon theme: {} could not be read as an SVG", path);
            image.reset();
        }
        else
            Logger::verbose("Icon theme: read {} ({}x{})", path, image->width, image->height);
        icons[path] = image;
        return image;
    }

    // Is the point inside the polygon of the path's control points (even-odd)?
    bool inside(const NSVGpath* path, float px, float py)
    {
        bool in = false;
        for (int i = 0, j = path->npts - 1; i < path->npts; j = i++)
        {
            float xi = path->pts[i * 2], yi = path->pts[i * 2 + 1];
            float xj = path->pts[j * 2], yj = path->pts[j * 2 + 1];
            if (((yi > py) != (yj > py)) && (px < (xj - xi) * (py - yi) / (yj - yi) + xi))
                in = !in;
        }
        return in;
    }

    /// A label that draws an SVG (a theme's icon) as nanovg paths in the text colour
    class ThemeIconLabel : public Label
    {
      public:
        ThemeIconLabel(std::shared_ptr<NSVGimage> image, float rotate)
            : image(std::move(image))
            , rotate(rotate)
        {
        }

        void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override
        {
            float side = std::min(width, height);
            if (float size = this->getFontSize(); size > 0)
                side = std::min(side, size);
            if (side <= 0)
                return;
            float scale  = side / std::max(this->image->width, this->image->height);
            NVGcolor ink = this->a(this->getTextColor());

            nvgSave(vg);
            nvgTranslate(vg, x + width / 2, y + height / 2);
            if (this->rotate != 0)
                nvgRotate(vg, this->rotate * 3.14159265f / 180.0f);
            nvgScale(vg, scale, scale);
            nvgTranslate(vg, -this->image->width / 2, -this->image->height / 2);

            for (NSVGshape* shape = this->image->shapes; shape; shape = shape->next)
            {
                if (!(shape->flags & NSVG_FLAGS_VISIBLE))
                    continue;
                NVGcolor c = ink;
                c.a *= std::clamp(shape->opacity, 0.0f, 1.0f);

                // The paths' depth gives the holes of an even-odd fill
                bool filled = shape->fill.type != NSVG_PAINT_NONE && shape->fill.type != NSVG_PAINT_UNDEF;
                if (filled)
                {
                    nvgBeginPath(vg);
                    for (NSVGpath* path = shape->paths; path; path = path->next)
                        this->addPath(vg, path, shape, shape->fillRule == NSVG_FILLRULE_EVENODD);
                    nvgFillColor(vg, c);
                    nvgFill(vg);
                }
                if (shape->stroke.type == NSVG_PAINT_COLOR && shape->strokeWidth > 0)
                {
                    nvgBeginPath(vg);
                    for (NSVGpath* path = shape->paths; path; path = path->next)
                        this->addPath(vg, path, shape, false);
                    nvgStrokeColor(vg, c);
                    nvgStrokeWidth(vg, shape->strokeWidth);
                    nvgLineCap(vg, shape->strokeLineCap == NSVG_CAP_ROUND ? NVG_ROUND : shape->strokeLineCap == NSVG_CAP_SQUARE ? NVG_SQUARE
                                                                                                                                : NVG_BUTT);
                    nvgLineJoin(vg, shape->strokeLineJoin == NSVG_JOIN_ROUND ? NVG_ROUND : shape->strokeLineJoin == NSVG_JOIN_BEVEL ? NVG_BEVEL
                                                                                                                                    : NVG_MITER);
                    nvgMiterLimit(vg, shape->miterLimit);
                    nvgStroke(vg);
                }
            }
            nvgRestore(vg);
        }

      private:
        void addPath(NVGcontext* vg, NSVGpath* path, NSVGshape* shape, bool evenOdd)
        {
            if (path->npts < 4)
                return;
            nvgMoveTo(vg, path->pts[0], path->pts[1]);
            for (int i = 0; i + 3 < path->npts; i += 3)
            {
                const float* p = &path->pts[i * 2];
                nvgBezierTo(vg, p[2], p[3], p[4], p[5], p[6], p[7]);
            }
            if (path->closed)
                nvgClosePath(vg);
            if (evenOdd)
            {
                // nanovg fills non-zero: a path inside an odd number of others is a hole
                int depth = 0;
                for (NSVGpath* other = shape->paths; other; other = other->next)
                    if (other != path && inside(other, path->pts[0], path->pts[1]))
                        depth++;
                nvgPathWinding(vg, depth % 2 ? NVG_HOLE : NVG_SOLID);
            }
        }

        std::shared_ptr<NSVGimage> image;
        float rotate;
    };
} // namespace
#endif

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
        static const std::vector<std::string> dirs = icon_theme::searchDirs();
        std::string logical                        = icon_provider::logicalName(text);
        icon_theme::Entry entry;
        std::string path = logical.empty() ? std::string() : icon_theme::find(dirs, active, logical, &entry);
        if (path.empty())
            Logger::debug("Icon theme {}: no icon for \"{}\", drawn in Material", active, logical.empty() ? text : logical);
        else if (auto image = load(path))
        {
            // Same measures as the glyph (the label sizes itself from its text), drawn as vectors
            auto* themed = new ThemeIconLabel(std::move(image), entry.rotate);
            themed->setFont(label->getFont());
            themed->setFontSize(size);
            themed->setSingleLine(true);
            themed->setHorizontalAlign(HorizontalAlign::CENTER);
            themed->setVerticalAlign(VerticalAlign::CENTER);
            themed->setText(icon_provider::translate("material", text));
            delete label;
            return themed;
        }
    }
#endif
    return label;
}

} // namespace aurore
