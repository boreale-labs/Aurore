// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/type_scale.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace aurore::type_scale
{

namespace
{
    std::string_view trim(std::string_view text)
    {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
            text.remove_prefix(1);
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r'))
            text.remove_suffix(1);
        return text;
    }

    bool number(std::string_view text, float* out)
    {
        std::string copy(trim(text));
        if (copy.empty())
            return false;
        char* end = nullptr;
        float v   = std::strtof(copy.c_str(), &end);
        if (*end != '\0' || std::isnan(v) || std::isinf(v))
            return false;
        *out = v;
        return true;
    }
} // namespace

bool isRole(std::string_view name)
{
    return std::ranges::find(ROLES, name) != std::end(ROLES);
}

int clampWeight(int weight)
{
    int rounded = (weight + 50) / 100 * 100;
    return std::clamp(rounded, 100, 900);
}

std::optional<Role> parse(std::string_view text)
{
    std::vector<std::string_view> parts;
    size_t from = 0;
    while (true)
    {
        size_t comma = text.find(',', from);
        parts.push_back(text.substr(from, comma == std::string_view::npos ? comma : comma - from));
        if (comma == std::string_view::npos)
            break;
        from = comma + 1;
    }
    if (parts.empty() || parts.size() > 3)
        return std::nullopt;

    Role role;
    if (!number(parts[0], &role.size) || role.size < 4 || role.size > 200)
        return std::nullopt;
    role.line = std::round(role.size * 1.4f);
    if (parts.size() >= 2)
    {
        if (!number(parts[1], &role.line) || role.line < 4 || role.line > 400)
            return std::nullopt;
    }
    if (parts.size() == 3)
    {
        float weight = 0;
        if (!number(parts[2], &weight) || weight < 100 || weight > 900)
            return std::nullopt;
        role.weight = clampWeight((int)weight);
    }
    return role;
}

std::optional<std::vector<Tracking>> parseTracking(std::string_view text)
{
    std::vector<Tracking> out;
    while (true)
    {
        const size_t comma     = text.find(',');
        std::string_view entry = trim(text.substr(0, comma));
        float values[3];
        for (int i = 0; i < 3; i++)
        {
            const size_t space = i < 2 ? entry.find_first_of(" \t") : std::string_view::npos;
            if (!number(entry.substr(0, space), &values[i]))
                return std::nullopt;
            entry = space == std::string_view::npos ? std::string_view() : trim(entry.substr(space));
        }
        if (values[0] < 4 || values[0] > 200 || values[1] < 100 || values[1] > 900 || std::fabs(values[2]) > 10)
            return std::nullopt;
        out.push_back({ values[0], clampWeight((int)values[1]), values[2] });
        if (comma == std::string_view::npos)
            return out;
        text.remove_prefix(comma + 1);
    }
}

float trackingOf(const std::vector<Tracking>& entries, float size, int weight)
{
    for (const Tracking& entry : entries)
        if (entry.weight == weight && std::fabs(entry.size - size) < 0.01f)
            return entry.space;
    return 0;
}

std::map<std::string, Role> read(const std::map<std::string, std::string>& type, std::vector<std::string>* rejected)
{
    std::map<std::string, Role> out;
    for (const auto& [name, text] : type)
    {
        if (name == TRACKING)
        {
            if (!parseTracking(text) && rejected)
                rejected->push_back(name + " = " + text);
            continue;
        }
        std::optional<Role> role = isRole(name) ? parse(text) : std::nullopt;
        if (role)
            out[name] = *role;
        else if (rejected)
            rejected->push_back(name + " = " + text);
    }
    return out;
}

std::map<std::string, float> derivedMetrics(const std::map<std::string, Role>& roles)
{
    std::map<std::string, float> out;
    if (auto it = roles.find("body"); it != roles.end())
    {
        out["aurore/label/default_font_size"]   = it->second.size;
        out["aurore/label/default_line_height"] = it->second.lineRatio();
        out["aurore/sidebar/item_font_size"]    = it->second.size;
        out["aurore/dropdown/listItemTextSize"] = it->second.size;
    }
    if (auto it = roles.find("label"); it != roles.end())
    {
        out["aurore/button/text_size"] = it->second.size;
        out["aurore/header/font_size"] = it->second.size;
    }
    if (auto it = roles.find("title"); it != roles.end())
        out["aurore/applet_frame/header_title_font_size"] = it->second.size;
    return out;
}

Role neutral(std::string_view name)
{
    if (name == "caption")
        return { 16, 22, 400 };
    if (name == "label")
        return { 18, 25, 400 };
    if (name == "subtitle")
        return { 22, 31, 400 };
    if (name == "body_strong")
        return { 20, 28, 600 };
    if (name == "title")
        return { 28, 36, 600 };
    if (name == "title_large")
        return { 36, 46, 700 };
    return { 20, 33, 400 }; // body
}

} // namespace aurore::type_scale
