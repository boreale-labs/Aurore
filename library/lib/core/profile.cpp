// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/profile.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

namespace aurore
{

namespace
{

    std::string trim(std::string_view s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a])))
            a++;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
            b--;
        return std::string(s.substr(a, b - a));
    }

    std::string lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
            { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    // "a, b ,c" -> {a, b, c}, empty items dropped
    std::vector<std::string> splitList(std::string_view s)
    {
        std::vector<std::string> out;
        size_t start = 0;
        while (start <= s.size())
        {
            size_t comma     = s.find(',', start);
            std::string item = trim(s.substr(start, comma == std::string_view::npos ? std::string_view::npos : comma - start));
            if (!item.empty())
                out.push_back(item);
            if (comma == std::string_view::npos)
                break;
            start = comma + 1;
        }
        return out;
    }

    // Comment: `#` or `;` at the start of a line, or ` #` after a value.
    // A value that begins with one is a colour.
    std::string stripComment(std::string_view line)
    {
        std::string s = trim(line);
        if (s.empty() || s[0] == '#' || s[0] == ';')
            return "";
        size_t from = s.find('=');
        from        = from == std::string::npos ? from : s.find_first_not_of(" \t", from + 1);
        size_t hash = s.find(" #", from == std::string::npos ? 0 : from);
        if (hash != std::string::npos)
            s.resize(hash);
        return trim(s);
    }

    bool validId(const std::string& id)
    {
        if (id.empty() || id.size() > 32)
            return false;
        return std::all_of(id.begin(), id.end(), [](unsigned char c)
            { return std::islower(c) || std::isdigit(c) || c == '-' || c == '_'; });
    }

} // namespace

ProfileParse parseProfile(std::string_view text)
{
    ProfileParse out;
    Profile& p = out.profile;
    std::string section;
    bool sawId = false;
    int number = 0;

    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t eol           = text.find('\n', pos);
        std::string_view raw = text.substr(pos, eol == std::string_view::npos ? std::string_view::npos : eol - pos);
        pos                  = eol == std::string_view::npos ? text.size() + 1 : eol + 1;
        number++;

        std::string line = stripComment(raw);
        if (line.empty())
            continue;
        const std::string where = "line " + std::to_string(number) + ": ";

        if (line.front() == '[')
        {
            if (line.back() != ']')
            {
                out.warnings.push_back(where + "a section without its closing bracket");
                section = "?";
                continue;
            }
            section = lower(trim(std::string_view(line).substr(1, line.size() - 2)));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            out.warnings.push_back(where + "no `key = value`, skipped");
            continue;
        }
        const std::string key   = trim(std::string_view(line).substr(0, eq));
        const std::string value = trim(std::string_view(line).substr(eq + 1));
        if (key.empty())
        {
            out.warnings.push_back(where + "an empty key, skipped");
            continue;
        }

        if (section.empty())
        {
            if (key == "schema")
            {
                char* end   = nullptr;
                long schema = std::strtol(value.c_str(), &end, 10);
                if (value.empty() || *end != '\0' || schema < 1)
                    out.warnings.push_back(where + "schema is a whole number from 1, not \"" + value + "\"");
                else
                {
                    p.schema = static_cast<int>(schema);
                    if (schema > PROFILE_SCHEMA)
                        out.newer = true;
                }
            }
            else if (key == "name")
                p.name = value;
            else if (key == "inherit")
                p.inherit = value;
            else
                p.unknown[key] = value;
        }
        else if (section == "profile")
        {
            if (key == "id")
            {
                p.id  = lower(value);
                sawId = true;
            }
            else if (key == "name")
                p.name = value;
            else if (key == "inherit")
                p.inherit = value;
            else if (key == "variants")
                p.variants = splitList(value);
            else
                p.unknown["profile." + key] = value;
        }
        else if (section == "components")
            p.components[key] = lower(value);
        else if (section == "behavior")
            p.behavior[key] = lower(value);
        else if (section == "providers")
            p.providers[key] = splitList(value);
        else if (section == "motion")
            p.motion[key] = value; // not lower-cased: a curve's names are read case-blind later
        else if (section == "scroll")
            p.scroll[key] = value;
        else if (section == "elevation")
            p.elevation[key] = lower(value);
        else if (section == "colors")
            p.colors[key] = value;
        else if (section == "light")
            p.light[key] = value;
        else if (section == "dark")
            p.dark[key] = value;
        else if (section == "metrics")
            p.metrics[key] = value;
        else if (section == "type")
            p.type[key] = value;
        else
            p.unknown[section + "." + key] = value; // a section of a later version: kept, not read
    }

    if (out.newer)
    {
        out.warnings.push_back("schema " + std::to_string(p.schema) + " is newer than this app reads (" + std::to_string(PROFILE_SCHEMA)
            + "): the file is ignored");
        return out; // absent, never an error
    }
    if (!sawId || !validId(p.id))
    {
        out.warnings.push_back("no valid `[profile] id` (lower case letters, digits, - and _): the file is ignored");
        return out;
    }
    if (p.name.empty())
        p.name = p.id;
    out.ok = true;
    return out;
}

Profile neutralProfile()
{
    Profile p;
    p.id       = PROFILE_NEUTRAL;
    p.name     = "Aurore";
    p.variants = { "light", "dark" };
    return p;
}

ProfileRegistry::ProfileRegistry()
{
    profiles.emplace(PROFILE_NEUTRAL, neutralProfile());
}

bool ProfileRegistry::add(Profile profile)
{
    if (!validId(profile.id))
        return false;
    std::string id = profile.id;
    profiles.insert_or_assign(std::move(id), std::move(profile));
    return true;
}

ProfileParse ProfileRegistry::addText(std::string_view text)
{
    ProfileParse parsed = parseProfile(text);
    // The neutral profile is not replaced by a file: it is the fallback
    if (parsed.ok && parsed.profile.id == PROFILE_NEUTRAL)
    {
        parsed.ok = false;
        parsed.warnings.push_back("the id \"aurore\" is the built-in neutral profile: the file is ignored");
    }
    if (parsed.ok)
        add(parsed.profile);
    return parsed;
}

const Profile* ProfileRegistry::find(std::string_view id) const
{
    auto it = profiles.find(id);
    return it == profiles.end() ? nullptr : &it->second;
}

std::vector<std::string> ProfileRegistry::ids() const
{
    std::vector<std::string> out;
    for (const auto& entry : profiles)
        out.push_back(entry.first);
    return out;
}

Profile ProfileRegistry::resolve(std::string_view id, std::vector<std::string>* warnings) const
{
    auto warn = [&](std::string message)
    {
        if (warnings)
            warnings->push_back(std::move(message));
    };
    const Profile* start = find(id);
    if (!start)
    {
        warn("unknown profile \"" + std::string(id) + "\": the neutral profile serves");
        return neutralProfile();
    }

    // The chain from the profile up to the neutral one, a cycle cut
    std::vector<const Profile*> chain { start };
    std::set<std::string> seen { start->id };
    const Profile* current = start;
    while (!current->inherit.empty())
    {
        std::string parentId = current->inherit;
        if (parentId.rfind("builtin:", 0) == 0)
            parentId.erase(0, 8);
        const Profile* parent = find(parentId);
        if (!parent)
        {
            warn("\"" + current->id + "\" inherits \"" + current->inherit + "\", which is unknown: the neutral profile serves");
            parent = find(PROFILE_NEUTRAL);
        }
        if (!seen.insert(parent->id).second)
        {
            warn("\"" + current->id + "\" inherits \"" + parent->id + "\" in a cycle: cut there");
            break;
        }
        chain.push_back(parent);
        current = parent;
    }

    // From the root down: the child's keys win
    Profile out;
    for (auto it = chain.rbegin(); it != chain.rend(); ++it)
    {
        const Profile& layer = **it;
        for (const auto& [k, v] : layer.components)
            out.components[k] = v;
        for (const auto& [k, v] : layer.behavior)
            out.behavior[k] = v;
        for (const auto& [k, v] : layer.providers)
            out.providers[k] = v;
        for (const auto& [k, v] : layer.motion)
            out.motion[k] = v;
        for (const auto& [k, v] : layer.scroll)
            out.scroll[k] = v;
        for (const auto& [k, v] : layer.elevation)
            out.elevation[k] = v;
        for (const auto& [k, v] : layer.colors)
            out.colors[k] = v;
        for (const auto& [k, v] : layer.light)
            out.light[k] = v;
        for (const auto& [k, v] : layer.dark)
            out.dark[k] = v;
        for (const auto& [k, v] : layer.metrics)
            out.metrics[k] = v;
        for (const auto& [k, v] : layer.type)
            out.type[k] = v;
        for (const auto& [k, v] : layer.unknown)
            out.unknown[k] = v;
        if (!layer.variants.empty())
            out.variants = layer.variants;
    }
    out.schema  = start->schema;
    out.id      = start->id;
    out.name    = start->name;
    out.inherit = start->inherit;
    return out;
}

std::string chooseProfile(const ProfileRegistry& registry, std::string_view forced, std::string_view app, std::string_view user,
    std::string_view platform, std::string* why)
{
    struct Candidate
    {
        std::string_view id;
        const char* origin;
    };
    const Candidate candidates[] = {
        { forced, "AURORE_PROFILE or --profile" },
        { app, "the app" },
        { user, "the user's preference" },
        { platform, "the platform" },
    };
    std::string skipped;
    std::string winner = PROFILE_NEUTRAL;
    std::string origin = "the neutral default";
    for (const Candidate& c : candidates)
    {
        if (c.id.empty())
            continue;
        if (registry.find(c.id))
        {
            winner = std::string(c.id);
            origin = c.origin;
            break;
        }
        skipped += std::string(skipped.empty() ? "" : ", ") + "\"" + std::string(c.id) + "\" from " + c.origin;
    }
    if (why)
        *why = origin + (skipped.empty() ? "" : " (unknown, skipped: " + skipped + ")");
    return winner;
}

} // namespace aurore
