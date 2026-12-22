// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/type_ahead.hpp>

#include <charconv>

#include "type_ahead_fold.hpp"

namespace aurore
{

namespace
{
    // One code point, a byte that starts none standing for itself
    char32_t foldNext(std::string_view text, size_t* at)
    {
        const auto byte = [&](size_t i)
        { return (unsigned char)text[i]; };
        const unsigned char lead = byte(*at);
        const size_t size        = lead < 0xC0 ? 1 : lead < 0xE0 ? 2
                   : lead < 0xF0                                 ? 3
                                                                 : 4;
        if (size == 1 || *at + size > text.size())
        {
            (*at)++;
            return lead;
        }
        char32_t code = lead & (0x7F >> size);
        for (size_t i = 1; i < size; i++)
            code = code << 6 | (byte(*at + i) & 0x3F);
        *at += size;
        return code;
    }

    void foldAppend(std::string& out, char32_t code)
    {
        if (code < 0x80)
            out += (char)code;
        else if (code < 0x800)
        {
            out += (char)(0xC0 | code >> 6);
            out += (char)(0x80 | (code & 0x3F));
        }
        else if (code < 0x10000)
        {
            out += (char)(0xE0 | code >> 12);
            out += (char)(0x80 | (code >> 6 & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
        else
        {
            out += (char)(0xF0 | code >> 18);
            out += (char)(0x80 | (code >> 12 & 0x3F));
            out += (char)(0x80 | (code >> 6 & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
        }
    }

    const char* foldLetters(char32_t code)
    {
        switch (code)
        {
            case 0xDF: // ß
            case 0x1E9E:
                return "ss";
            case 0xC6: // Æ
            case 0xE6:
                return "ae";
            case 0x152: // Œ
            case 0x153:
                return "oe";
            case 0xDE: // Þ
            case 0xFE:
                return "th";
            case 0x132: // Ĳ
            case 0x133:
                return "ij";
            default:
                return nullptr;
        }
    }

    bool foldIsMark(char32_t code) { return (code >= 0x300 && code <= 0x36F) || code == 0x3099 || code == 0x309A; }

    bool foldIsSpace(char32_t code) { return code == ' ' || code == '\t' || code == 0xA0 || code == 0x3000; }

    // The single letter a text repeats, else nothing
    std::string foldRepeated(const std::string& text)
    {
        size_t at = 0;
        if (text.empty())
            return "";
        const char32_t first = foldNext(text, &at);
        const size_t size    = at;
        while (at < text.size())
            if (foldNext(text, &at) != first)
                return "";
        return text.substr(0, size);
    }
}

std::optional<TypeAheadSpec> parseTypeAhead(std::string_view text)
{
    if (text == "none")
        return TypeAheadSpec {};
    if (text == "letter")
        return TypeAheadSpec { .mode = TypeAheadSpec::Mode::LETTER };
    if (text == "filter")
        return TypeAheadSpec { .mode = TypeAheadSpec::Mode::FILTER };
    TypeAheadSpec spec { .mode = TypeAheadSpec::Mode::PREFIX };
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), spec.timeout);
    if (error != std::errc() || spec.timeout <= 0 || spec.timeout > 60000)
        return std::nullopt;
    text.remove_prefix(end - text.data());
    if (text == " cycle")
        spec.cycle = true;
    else if (text == " field")
        spec.mode = TypeAheadSpec::Mode::FIELD;
    else if (!text.empty())
        return std::nullopt;
    return spec;
}

std::string foldForTypeAhead(std::string_view text)
{
    std::string out;
    size_t at = 0;
    while (at < text.size())
    {
        char32_t code = foldNext(text, &at);
        if (foldIsMark(code) || (out.empty() && foldIsSpace(code)))
            continue;
        if (const char* several = foldLetters(code))
        {
            out += several;
            continue;
        }
        if (code >= 0xFF01 && code <= 0xFF5E)
            code -= 0xFEE0;
        if (code >= 'A' && code <= 'Z')
            code += 'a' - 'A';
        else if (code >= 0x30A1 && code <= 0x30F6)
            code -= 0x60;
        else if (code == 0xA0 || code == 0x3000)
            code = ' ';
        else
            for (const type_ahead::FoldBlock& block : type_ahead::FOLD_BLOCKS)
                if (code >= block.first && code <= block.last)
                    code = block.to[code - block.first];
        foldAppend(out, code);
    }
    return out;
}

std::string characterToUtf8(char32_t code)
{
    std::string out;
    foldAppend(out, code);
    return out;
}

bool TypeAhead::isActive(const TypeAheadSpec& spec, int64_t now) const
{
    if (this->text.empty())
        return false;
    return spec.mode == TypeAheadSpec::Mode::FILTER || (spec.mode != TypeAheadSpec::Mode::LETTER && now - this->last <= spec.timeout);
}

// From `from` to the end, then from the start
int TypeAhead::find(const std::string& prefix, int from, int count, const TextAt& textAt)
{
    if (prefix.empty())
        return -1;
    for (int i = 0; i < count; i++)
    {
        const int index = (from + i) % count;
        if (foldForTypeAhead(textAt(index)).starts_with(prefix))
            return index;
    }
    return -1;
}

int TypeAhead::type(const TypeAheadSpec& spec, std::string_view character, int64_t now, int count, int current, const TextAt& textAt)
{
    using Mode = TypeAheadSpec::Mode;
    if (spec.mode == Mode::NONE || character.empty())
        return -1;
    const bool added = this->isActive(spec, now);
    if (!added)
    {
        this->text.clear();
        if (foldForTypeAhead(character).empty())
            return -1; // no line starts with a space
    }
    this->text += character;
    this->last = now;
    if (count <= 0)
        return -1;

    const std::string typed = foldForTypeAhead(this->text);
    if (spec.mode == Mode::FIELD || spec.mode == Mode::FILTER)
        return find(typed, 0, count, textAt);

    const int here = current >= 0 && current < count ? current : -1;
    if (spec.cycle && added)
        if (const std::string letter = foldRepeated(typed); !letter.empty())
            return find(letter, here + 1, count, textAt);
    // Another search leaves the line it is on; more letters may keep it
    return find(typed, added && here >= 0 ? here : here + 1, count, textAt);
}

int TypeAhead::next(int step, int count, int current, const TextAt& textAt) const
{
    const std::string typed = foldForTypeAhead(this->text);
    if (typed.empty())
        return -1;
    for (int i = current + step; i >= 0 && i < count; i += step)
        if (foldForTypeAhead(textAt(i)).starts_with(typed))
            return i;
    return -1;
}

int TypeAhead::erase(const TypeAheadSpec& spec, int64_t now, int count, const TextAt& textAt)
{
    if (!this->isActive(spec, now))
        return -1;
    while (!this->text.empty() && ((unsigned char)this->text.back() & 0xC0) == 0x80)
        this->text.pop_back();
    if (!this->text.empty())
        this->text.pop_back();
    this->last = now;
    return find(foldForTypeAhead(this->text), 0, count, textAt);
}

} // namespace aurore
