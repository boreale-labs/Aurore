// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <bit>
#include <optional>
#include <aurore/platforms/desktop/pair_kerning.hpp>

namespace aurore::native_text
{

namespace
{
    using Bytes = std::span<const unsigned char>;

    // Big endian, 0 past the end: a damaged font has no kerning, or a wrong one
    uint32_t u16(Bytes bytes, size_t at)
    {
        return at + 2 <= bytes.size() ? (uint32_t)(bytes[at] << 8 | bytes[at + 1]) : 0;
    }

    uint32_t u32(Bytes bytes, size_t at)
    {
        return u16(bytes, at) << 16 | u16(bytes, at + 2);
    }

    constexpr uint32_t tag(const char (&name)[5])
    {
        return (uint32_t)(unsigned char)name[0] << 24 | (uint32_t)(unsigned char)name[1] << 16 | (uint32_t)(unsigned char)name[2] << 8 | (unsigned char)name[3];
    }

    // The table of a font file; empty when it is not there
    Bytes findTable(Bytes file, size_t font, uint32_t wanted)
    {
        const uint32_t count = u16(file, font + 4);
        for (uint32_t i = 0; i < count; i++)
        {
            const size_t record = font + 12 + (size_t)i * 16;
            if (u32(file, record) != wanted)
                continue;
            const size_t offset = u32(file, record + 8), length = u32(file, record + 12);
            return offset < file.size() ? file.subspan(offset, std::min(length, file.size() - offset)) : Bytes {};
        }
        return {};
    }

    // Among `count` records of `stride` bytes sorted by glyph, the one of `glyph`, or
    // whose range (first, last) holds it
    std::optional<size_t> search(Bytes table, size_t records, uint32_t count, size_t stride, bool ranges, uint32_t glyph)
    {
        uint32_t low = 0, high = count;
        while (low < high)
        {
            const uint32_t middle = (low + high) / 2;
            const size_t record   = records + (size_t)middle * stride;
            if (glyph < u16(table, record))
                high = middle;
            else if (glyph > u16(table, record + (ranges ? 2 : 0)))
                low = middle + 1;
            else
                return record;
        }
        return std::nullopt;
    }

    // The rank of a glyph in a coverage table; nothing when it is not covered
    std::optional<uint32_t> covered(Bytes table, size_t at, uint32_t glyph)
    {
        const uint32_t format = u16(table, at), count = u16(table, at + 2);
        if (format != 1 && format != 2)
            return std::nullopt;
        auto record = search(table, at + 4, count, format == 1 ? 2 : 6, format == 2, glyph);
        if (!record)
            return std::nullopt;
        if (format == 1)
            return (uint32_t)((*record - at - 4) / 2);
        return u16(table, *record + 4) + glyph - u16(table, *record);
    }

    // The class of a glyph; 0 is that of the glyphs not listed
    uint32_t classOf(Bytes table, size_t at, uint32_t glyph)
    {
        const uint32_t format = u16(table, at);
        if (format == 1)
        {
            const uint32_t first = u16(table, at + 2);
            return glyph >= first && glyph - first < u16(table, at + 4) ? u16(table, at + 6 + (size_t)(glyph - first) * 2) : 0;
        }
        if (format != 2)
            return 0;
        auto record = search(table, at + 4, u16(table, at + 2), 6, true, glyph);
        return record ? u16(table, *record + 4) : 0;
    }

    // What a pair adjustment subtable says of two glyphs, in font units; nothing when
    // it does not know them, and the next subtable is asked
    std::optional<int> adjust(Bytes table, size_t at, uint32_t left, uint32_t right)
    {
        const auto rank = covered(table, at + u16(table, at + 2), left);
        if (!rank)
            return std::nullopt;
        const uint32_t first = u16(table, at + 4), second = u16(table, at + 6); // the values each glyph has
        const size_t values = (size_t)(std::popcount(first) + std::popcount(second)) * 2;
        // The advance comes after the placements
        auto advance = [&](size_t record)
        { return first & 4 ? (int)(int16_t)u16(table, record + (size_t)std::popcount(first & 3) * 2) : 0; };

        if (u16(table, at) == 1)
        {
            if (*rank >= u16(table, at + 8))
                return std::nullopt;
            const size_t set  = at + u16(table, at + 10 + (size_t)*rank * 2);
            const auto record = search(table, set + 2, u16(table, set), 2 + values, false, right);
            return record ? std::optional(advance(*record + 2)) : std::nullopt;
        }
        if (u16(table, at) != 2)
            return std::nullopt;
        const uint32_t leftClass = classOf(table, at + u16(table, at + 8), left), rightClass = classOf(table, at + u16(table, at + 10), right);
        const uint32_t columns = u16(table, at + 14);
        if (leftClass >= u16(table, at + 12) || rightClass >= columns)
            return std::nullopt;
        return advance(at + 16 + ((size_t)leftClass * columns + rightClass) * values);
    }
} // namespace

PairKerning::PairKerning(const unsigned char* data, size_t size, int face)
{
    const Bytes file(data, data ? size : 0);
    size_t font = 0;
    if (u32(file, 0) == tag("ttcf"))
    {
        if (face < 0 || (uint32_t)face >= u32(file, 8))
            return;
        font = u32(file, 12 + (size_t)face * 4);
    }
    if (const uint32_t units = u16(findTable(file, font, tag("head")), 18))
        this->unitsPerEm = (float)units;
    this->gpos = findTable(file, font, tag("GPOS"));

    // The lookups the `kern` features name, in the order of the table
    const size_t features = u16(this->gpos, 6), list = u16(this->gpos, 8);
    if (features == 0 || list == 0)
        return;
    std::vector<uint32_t> indices;
    for (uint32_t i = 0; i < u16(this->gpos, features); i++)
    {
        const size_t record = features + 2 + (size_t)i * 6;
        if (u32(this->gpos, record) != tag("kern"))
            continue;
        const size_t feature = features + u16(this->gpos, record + 4);
        for (uint32_t j = 0; j < u16(this->gpos, feature + 2); j++)
            if (const uint32_t index = u16(this->gpos, feature + 4 + (size_t)j * 2); std::ranges::find(indices, index) == indices.end())
                indices.push_back(index);
    }
    std::ranges::sort(indices);

    constexpr uint32_t PAIR = 2, EXTENSION = 9;
    for (const uint32_t index : indices)
    {
        if (index >= u16(this->gpos, list))
            break;
        const size_t lookup = list + u16(this->gpos, list + 2 + (size_t)index * 2);
        Lookup pairs;
        for (uint32_t i = 0; i < u16(this->gpos, lookup + 4); i++)
        {
            size_t at     = lookup + u16(this->gpos, lookup + 6 + (size_t)i * 2);
            uint32_t type = u16(this->gpos, lookup);
            if (type == EXTENSION) // the same, further than 16 bits reach
            {
                type = u16(this->gpos, at + 2);
                at += u32(this->gpos, at + 4);
            }
            if (type == PAIR)
                pairs.push_back(at);
        }
        if (!pairs.empty())
            this->lookups.push_back(std::move(pairs));
    }
}

float PairKerning::operator()(int left, int right) const
{
    if (left <= 0 || right <= 0)
        return 0;
    int units = 0;
    for (const Lookup& lookup : this->lookups)
        for (const size_t at : lookup)
            if (auto value = adjust(this->gpos, at, (uint32_t)left, (uint32_t)right))
            {
                units += *value;
                break;
            }
    return (float)units / this->unitsPerEm;
}

} // namespace aurore::native_text
