// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <aurore/core/dynamic_color.hpp>
#include <aurore/core/elevation.hpp>

namespace aurore
{

namespace
{
    ElevationTable elevationInUse;

    constexpr const char* ELEVATION_ROLE_NAMES[ELEVATION_ROLE_COUNT] = { "", "menu", "dialog", "sheet", "toast", "card" };

    // Numbers separated by blanks and commas, all of them finite
    bool readNumbers(std::string_view text, std::vector<float>& out)
    {
        std::string item;
        const auto flush = [&]
        {
            if (item.empty())
                return true;
            char* end     = nullptr;
            const float v = std::strtof(item.c_str(), &end);
            item.clear();
            out.push_back(v);
            return *end == '\0' && std::isfinite(v);
        };
        for (char c : text)
        {
            if (c != ' ' && c != '\t' && c != ',')
                item += c;
            else if (!flush())
                return false;
        }
        return flush();
    }

    bool isShare(float v)
    {
        return v >= 0.0f && v <= 1.0f;
    }

    // `x y blur spread light dark`, one after the other with commas between, or `none`
    bool readShadows(std::string_view text, std::vector<ShadowLayer>& out)
    {
        if (text == "none")
            return true;
        while (true)
        {
            const size_t comma = text.find(',');
            std::vector<float> n;
            if (!readNumbers(text.substr(0, comma), n) || n.size() != 6 || n[2] < 0.0f || !isShare(n[4]) || !isShare(n[5]))
                return false;
            out.push_back({ n[0], n[1], n[2], n[3], { n[4], n[5] } });
            if (comma == std::string_view::npos)
                return true;
            text.remove_prefix(comma + 1);
        }
    }

    bool readEntry(ElevationSpec& spec, std::string_view what, const std::string& value)
    {
        if (what.empty())
        {
            std::vector<ShadowLayer> layers;
            if (!readShadows(value, layers))
                return false;
            spec.shadows = std::move(layers);
            return true;
        }
        if (what == "_border")
        {
            spec.border = value != "none";
            return value == "none" || value == "line";
        }
        std::vector<float> n;
        if (!readNumbers(value, n))
            return false;
        if (what == "_tone" && n.size() == 2 && std::fabs(n[0]) <= 100.0f && std::fabs(n[1]) <= 100.0f)
            spec.tone = { n[0], n[1] };
        else if (what == "_scrim" && n.size() == 2 && isShare(n[0]) && isShare(n[1]))
            spec.scrim = { n[0], n[1] };
        else if (what == "_material" && n.size() == 6 && n[0] > 0.0f && n[1] >= 0.0f && std::all_of(n.begin() + 2, n.end(), isShare))
            spec.material = SurfaceMaterial { n[0], n[1], { n[2], n[3] }, { n[4], n[5] } };
        else
            return false;
        return true;
    }
} // namespace

const char* elevationRoleName(ElevationRole role)
{
    return ELEVATION_ROLE_NAMES[(int)role];
}

ElevationTable parseElevation(const std::map<std::string, std::string>& section, std::vector<std::string>* warnings)
{
    ElevationTable table;
    for (const auto& [key, value] : section)
    {
        const size_t cut       = std::min(key.find('_'), key.size());
        const std::string name = key.substr(0, cut);
        bool ok                = false;
        for (int i = 1; i < ELEVATION_ROLE_COUNT && !ok; i++)
        {
            if (name != ELEVATION_ROLE_NAMES[i])
                continue;
            const auto known   = table.find((ElevationRole)i);
            ElevationSpec spec = known == table.end() ? ElevationSpec() : known->second;
            ok                 = readEntry(spec, std::string_view(key).substr(cut), value);
            if (ok)
                table[(ElevationRole)i] = std::move(spec);
        }
        if (!ok && warnings)
            warnings->push_back("[elevation] " + key + " = \"" + value + "\" is not understood, skipped");
    }
    return table;
}

void Elevation::load(const std::map<std::string, std::string>& section, std::vector<std::string>* warnings)
{
    elevationInUse = parseElevation(section, warnings);
}

const ElevationSpec* Elevation::spec(ElevationRole role)
{
    const auto it = elevationInUse.find(role);
    return it == elevationInUse.end() ? nullptr : &it->second;
}

uint32_t shiftTone(uint32_t rgb, float delta)
{
    if (delta == 0.0f)
        return rgb;
    const Hct hct = hctFromRgb(rgb);
    return rgbFromHct(hct.hue, hct.chroma, std::clamp(hct.tone + (double)delta, 0.0, 100.0));
}

std::array<float, 3> shadowRampOpacities(float opacity)
{
    std::array<float, 3> out {};
    float before = 0.0f; // what the ramps already drawn add up to
    for (size_t i = 0; i < out.size(); i++)
    {
        const float share = opacity * SHADOW_RAMPS[i].weight;
        out[i]            = before < 1.0f ? share / (1.0f - before) : 0.0f;
        before += share;
    }
    return out;
}

float shadowInset(float opacity, float sigma)
{
    return 0.25f * opacity * sigma;
}

float shadowCornerRadius(float radius, float sigma)
{
    // 1.87: the least difference with a rounded box blurred for real, from 4 to
    // 28 px corners and 2 to 32 px of deviation (at most 5 % of the opacity)
    return std::hypot(radius, 1.87f * sigma);
}

} // namespace aurore
