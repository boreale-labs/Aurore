// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/osk_model.hpp>

#include <cerrno>
#include <cstdlib>

namespace aurore
{

namespace
{
    // The bytes of one UTF-8 character starting at `lead`
    size_t utf8Size(unsigned char lead)
    {
        if (lead >= 0xF0)
            return 4;
        if (lead >= 0xE0)
            return 3;
        if (lead >= 0xC0)
            return 2;
        return 1;
    }

    int utf8Count(std::string_view text)
    {
        int n = 0;
        for (unsigned char c : text)
            n += (c & 0xC0) != 0x80;
        return n;
    }

    bool isDigit(std::string_view c)
    {
        return c.size() == 1 && c[0] >= '0' && c[0] <= '9';
    }

    OskKey chr(std::string_view c)
    {
        return OskKey { OskKeyKind::CHAR, std::string(c), std::string(c) };
    }

    void addChars(std::vector<OskKey>& row, std::string_view chars, bool upper)
    {
        for (char c : chars)
        {
            char shown = upper && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
            row.push_back(chr(std::string_view(&shown, 1)));
        }
    }
} // namespace

OskModel::OskModel(std::string initial, int maxLength, int disableMask, bool numberOnly)
    : content(std::move(initial))
    , limit(maxLength)
    , mask(disableMask)
    , numberOnly(numberOnly)
    , current(numberOnly ? OskPage::NUMBER : OskPage::LOWER)
{
    // A given text longer than the limit is cut to it, so the count never exceeds it
    while (this->limit > 0 && utf8Count(this->content) > this->limit)
        this->backspace();
}

int OskModel::length() const
{
    return utf8Count(this->content);
}

void OskModel::setPage(OskPage page)
{
    if (this->numberOnly)
        return;
    this->current = page == OskPage::NUMBER ? OskPage::SYMBOLS : page;
    this->oneShot = false;
}

void OskModel::toggleShift()
{
    if (this->numberOnly)
        return;
    if (this->current == OskPage::LOWER)
    {
        this->current = OskPage::UPPER;
        this->oneShot = true;
    }
    else
    {
        this->current = OskPage::LOWER;
        this->oneShot = false;
    }
}

void OskModel::toggleSymbols()
{
    if (this->numberOnly)
        return;
    this->current = this->current == OskPage::SYMBOLS ? OskPage::LOWER : OskPage::SYMBOLS;
    this->oneShot = false;
}

std::vector<std::vector<OskKey>> OskModel::rows() const
{
    std::vector<std::vector<OskKey>> rows;
    auto finish = [&](std::vector<std::vector<OskKey>> r)
    {
        // The keys the mask or the page forbids are left out, empty rows with them
        std::vector<std::vector<OskKey>> out;
        for (auto& row : r)
        {
            std::vector<OskKey> kept;
            for (auto& key : row)
                if (key.kind != OskKeyKind::CHAR || this->allowed(key.text))
                    kept.push_back(std::move(key));
            if (!kept.empty())
                out.push_back(std::move(kept));
        }
        return out;
    };

    std::vector<std::vector<OskKey>> r;
    if (this->current == OskPage::NUMBER)
    {
        r.push_back({ chr("1"), chr("2"), chr("3") });
        r.push_back({ chr("4"), chr("5"), chr("6") });
        r.push_back({ chr("7"), chr("8"), chr("9") });
        r.push_back({ chr("-"), chr("0"), OskKey { OskKeyKind::BACKSPACE, "del", "" } });
        r.push_back({ OskKey { OskKeyKind::ENTER, "OK", "" } });
        return finish(std::move(r));
    }

    std::vector<OskKey> digits;
    addChars(digits, "1234567890", false);
    r.push_back(std::move(digits));

    if (this->current == OskPage::SYMBOLS)
    {
        std::vector<OskKey> a, b;
        addChars(a, "-/:;()$&@\"", false);
        addChars(b, ".,?!'#%+=_", false);
        r.push_back(std::move(a));
        r.push_back(std::move(b));
        std::vector<OskKey> c;
        addChars(c, "*~^<>[]{}|\\", false);
        r.push_back(std::move(c));
    }
    else
    {
        const bool upper = this->current == OskPage::UPPER;
        std::vector<OskKey> a, b, c;
        c.push_back(OskKey { OskKeyKind::SHIFT, upper ? "SHIFT" : "shift", "" });
        addChars(a, "qwertyuiop", upper);
        addChars(b, "asdfghjkl", upper);
        addChars(c, "zxcvbnm", upper);
        r.push_back(std::move(a));
        r.push_back(std::move(b));
        r.push_back(std::move(c));
    }

    std::vector<OskKey> last;
    last.push_back(OskKey { OskKeyKind::SYMBOLS, this->current == OskPage::SYMBOLS ? "abc" : "123", "" });
    if (!(this->mask & KEYBOARD_DISABLE_SPACE))
        last.push_back(OskKey { OskKeyKind::SPACE, "space", " " });
    last.push_back(OskKey { OskKeyKind::BACKSPACE, "del", "" });
    last.push_back(OskKey { OskKeyKind::ENTER, "OK", "" });
    r.push_back(std::move(last));
    return finish(std::move(r));
}

bool OskModel::allowed(std::string_view character) const
{
    if (character.empty() || character.size() != utf8Size(static_cast<unsigned char>(character[0])))
        return false;
    if (this->numberOnly)
        return isDigit(character) || character == "-";
    if (character == " ")
        return !(this->mask & KEYBOARD_DISABLE_SPACE);
    if (character == "@")
        return !(this->mask & KEYBOARD_DISABLE_AT);
    if (character == "%")
        return !(this->mask & KEYBOARD_DISABLE_PERCENT);
    if (character == "/")
        return !(this->mask & KEYBOARD_DISABLE_FORWSLASH);
    if (character == "\\")
        return !(this->mask & KEYBOARD_DISABLE_BACKSLASH);
    if (isDigit(character))
        return !(this->mask & KEYBOARD_DISABLE_NUMBERS);
    return true;
}

bool OskModel::accepts(std::string_view character) const
{
    if (!this->allowed(character))
        return false;
    if (this->limit > 0 && this->length() >= this->limit)
        return false;
    // A minus only opens a number
    return !(this->numberOnly && character == "-" && !this->content.empty());
}

bool OskModel::insert(std::string_view character)
{
    if (!this->accepts(character))
        return false;
    this->content.append(character);
    if (this->oneShot && this->current == OskPage::UPPER)
    {
        this->current = OskPage::LOWER;
        this->oneShot = false;
    }
    return true;
}

bool OskModel::backspace()
{
    if (this->content.empty())
        return false;
    size_t end = this->content.size();
    do
        end--;
    while (end > 0 && (static_cast<unsigned char>(this->content[end]) & 0xC0) == 0x80);
    this->content.erase(end);
    return true;
}

void OskModel::clear()
{
    this->content.clear();
}

bool OskModel::number(long* value) const
{
    if (this->content.empty() || this->content == "-")
        return false;
    errno        = 0;
    char* end    = nullptr;
    const long v = std::strtol(this->content.c_str(), &end, 10);
    if (errno != 0 || end == this->content.c_str() || *end != '\0')
        return false;
    *value = v;
    return true;
}

} // namespace aurore
