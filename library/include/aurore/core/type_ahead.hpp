// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// Typing letters goes to the line of a list that starts with them, as each
// platform does it (docs/profiles.md, "Typing in a list"). The part that needs
// no window.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace aurore
{

/// How typing searches a list (`[behavior] type-ahead` and `type-ahead-dropdown`)
struct TypeAheadSpec
{
    enum class Mode
    {
        NONE, ///< typing does nothing
        LETTER, ///< each letter goes to the next line that starts with it: they are never put together
        PREFIX, ///< the letters typed close together are the start of the line
        FIELD, ///< the same from the top of the list, with the text shown in a small field
        FILTER, ///< a field over the list, which keeps only the lines that start with the text
    };

    Mode mode   = Mode::NONE;
    int timeout = 0; ///< ms without a key after which another search starts
    bool cycle  = false; ///< the same letter again goes to the next line that starts with it

    bool operator==(const TypeAheadSpec&) const = default;
};

/// `none`, `letter`, `filter`, `<ms>`, `<ms> cycle` or `<ms> field`. Nothing for
/// anything else.
std::optional<TypeAheadSpec> parseTypeAhead(std::string_view text);

/// UTF-8 text as it is compared: in lower case, without accents nor the spaces
/// it starts with, full-width letters as the usual ones, katakana as hiragana.
std::string foldForTypeAhead(std::string_view text);

/// One code point as UTF-8
std::string characterToUtf8(char32_t code);

/// One search in a list: what was typed so far and where it goes
class TypeAhead
{
  public:
    /// Line `i`'s text
    using TextAt = std::function<std::string(int)>;

    /**
     * One character (UTF-8) typed at `now` (ms) in a list of `count` lines with
     * the focus on `current` (-1: none). The line to go to, or -1 when none
     * starts with it: the focus stays.
     */
    int type(const TypeAheadSpec& spec, std::string_view character, int64_t now, int count, int current, const TextAt& textAt);

    /// The next (`step` 1) or previous (-1) line that starts with the text typed, -1 past the last
    int next(int step, int count, int current, const TextAt& textAt) const;

    /// Takes back the last character; the line to go to, as type()
    int erase(const TypeAheadSpec& spec, int64_t now, int count, const TextAt& textAt);

    /// Whether another character would be added to the search
    bool isActive(const TypeAheadSpec& spec, int64_t now) const;

    /// What was typed, as it was
    const std::string& getText() const { return this->text; }

    /// Starts the time over: the search goes on
    void renew(int64_t now) { this->last = now; }

    void reset() { this->text.clear(); }

  private:
    std::string text;
    int64_t last = 0; ///< when the last key came, ms

    static int find(const std::string& prefix, int from, int count, const TextAt& textAt);
};

/// A list typing searches, found from the focus up (RecyclerFrame, DropdownList)
class TypeAheadTarget
{
  public:
    virtual ~TypeAheadTarget() = default;

    /// Whether letters typed now search it
    virtual bool takesTyping() = 0;
    /// Whether a search is under way: every letter is then its own, a space too
    virtual bool isTyping() = 0;
    /// Whether Backspace takes back a letter rather than leave the screen
    virtual bool erasesTyping() { return false; }
    /// Whether it is over everything else: a letter is never another view's button
    virtual bool ownsLetters() { return false; }
    /// One character typed (UTF-8), "\b" for Backspace. Whether it went to a line.
    virtual bool typed(const std::string& character) = 0;
};

} // namespace aurore
