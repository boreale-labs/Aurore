// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/font_provider.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace aurore::font_provider
{

namespace
{
    uint32_t be32(const unsigned char* p)
    {
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    }

    uint16_t be16(const unsigned char* p)
    {
        return (uint16_t)(p[0] << 8 | p[1]);
    }

    std::vector<std::string> systemUi(std::string_view platform)
    {
        if (platform == "windows")
            return { "segoe-ui-variable", "segoe-ui" };
        if (platform == "linux")
            return { "sans-serif" };
        if (platform == "android")
            return { "roboto" };
        // macOS: CoreText's system font, named by "system-ui" itself
        if (platform == "macos")
            return { "system-ui" };
        return {};
    }
} // namespace

bool isKnown(std::string_view id)
{
    return std::ranges::find(KNOWN, id) != std::end(KNOWN);
}

std::vector<std::string> expand(const std::vector<std::string>& choices, std::string_view platform,
    std::vector<std::string>* unknown)
{
    std::vector<std::string> out;
    auto add = [&](const std::string& id)
    {
        if (std::ranges::find(out, id) == out.end())
            out.push_back(id);
    };
    for (auto& id : choices)
    {
        if (!isKnown(id))
        {
            if (unknown)
                unknown->push_back(id);
            continue;
        }
        if (id == "system-ui")
            for (auto& own : systemUi(platform))
                add(own);
        else
            add(id);
    }
    return out;
}

bool isVariable(const unsigned char* data, size_t size)
{
    if (!data || size < 12)
        return false;
    size_t offset = 0;
    if (memcmp(data, "ttcf", 4) == 0)
    {
        if (size < 16 || be32(data + 8) == 0)
            return false;
        offset = be32(data + 12);
    }
    if (offset > size || size - offset < 12)
        return false;
    uint16_t tables = be16(data + offset + 4);
    for (uint16_t i = 0; i < tables; i++)
    {
        size_t record = offset + 12 + 16 * (size_t)i;
        if (record + 16 > size)
            return false;
        if (memcmp(data + record, "fvar", 4) == 0)
            return true;
    }
    return false;
}

bool isVariableFile(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    // The header and the table directory of the first face are all it needs
    std::vector<unsigned char> head(16 + 4 + 12 + 16 * 64 + 4096);
    size_t read = fread(head.data(), 1, head.size(), file);
    fclose(file);
    return isVariable(head.data(), read);
}

} // namespace aurore::font_provider
