// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/ime.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace aurore
{

/// The pages of Aurore's own on-screen keyboard
enum class OskPage
{
    LOWER, ///< letters, lower case
    UPPER, ///< letters, upper case
    SYMBOLS, ///< digits and punctuation
    NUMBER, ///< a number pad (digits and a minus), what openForNumber shows
};

/// What a key does
enum class OskKeyKind
{
    CHAR, ///< types `text`
    SHIFT, ///< lower and upper case
    SYMBOLS, ///< letters and symbols
    BACKSPACE,
    SPACE,
    ENTER, ///< submits
};

struct OskKey
{
    OskKeyKind kind = OskKeyKind::CHAR;
    std::string label; ///< what the key shows
    std::string text; ///< what it types (CHAR, SPACE)
};

/**
 * The state of an on-screen keyboard without a window: the text typed, its
 * limits and the pages of keys. A platform without a system keyboard (the PS5:
 * none is callable from a title) shows it with OnScreenKeyboard; the logic is
 * here to be tested on its own.
 *
 * The text is UTF-8 and counted in code points: `maxLength` is a number of
 * characters, a backspace takes out one.
 */
class OskModel
{
  public:
    /// `maxLength` <= 0: no limit. `disableMask`: KeyboardKeyDisableBitmask.
    /// `numberOnly`: the number pad, digits and a leading minus.
    OskModel(std::string initial, int maxLength, int disableMask, bool numberOnly);

    const std::string& text() const { return this->content; }
    /// The text in code points
    int length() const;
    int maxLength() const { return this->limit; }
    bool isNumberOnly() const { return this->numberOnly; }

    OskPage page() const { return this->current; }
    void setPage(OskPage page);
    /// Shift on letters (lower <-> upper), symbols back to letters; no effect on the number pad
    void toggleShift();
    void toggleSymbols();

    /// The rows of keys of the current page, with the keys the mask removes left out
    std::vector<std::vector<OskKey>> rows() const;

    /// Types `character` (one UTF-8 character); false when refused (full, a key the mask or the number pad forbids).
    /// A typed capital goes back to lower case, as a phone's one-shot shift.
    bool insert(std::string_view character);
    /// Takes the last character out; false when empty
    bool backspace();
    void clear();

    /// Whether `character` could be typed now
    bool accepts(std::string_view character) const;

    /// The number the text spells (the number pad); false when it is empty or only "-"
    bool number(long* value) const;

  private:
    /// Whether the key exists on this keyboard (the mask, the number pad), full or not
    bool allowed(std::string_view character) const;

    std::string content;
    int limit;
    int mask;
    bool numberOnly;
    OskPage current;
    bool oneShot = false; ///< upper case set by a single tap on shift
};

} // namespace aurore
