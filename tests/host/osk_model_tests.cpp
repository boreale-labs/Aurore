// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// OskModel: the text of Aurore's own on-screen keyboard (the PS5's), its
// limits, its pages, and the keys a platform's mask removes.
#include "check.h"

#include <aurore/core/osk_model.hpp>

using namespace aurore;

static bool hasKey(const OskModel& m, const std::string& text)
{
    for (auto& row : m.rows())
        for (auto& key : row)
            if (key.kind == OskKeyKind::CHAR && key.text == text)
                return true;
    return false;
}

static bool hasKind(const OskModel& m, OskKeyKind kind)
{
    for (auto& row : m.rows())
        for (auto& key : row)
            if (key.kind == kind)
                return true;
    return false;
}

static void test_typing_and_backspace()
{
    OskModel m("", 0, 0, false);
    CHECK(m.insert("a"));
    CHECK(m.insert("b"));
    CHECK(m.text() == "ab");
    CHECK(m.backspace());
    CHECK(m.text() == "a");
    CHECK(m.backspace());
    CHECK(!m.backspace());
    m.insert("x");
    m.clear();
    CHECK(m.text().empty());
}

static void test_limit_counts_characters()
{
    OskModel m("", 3, 0, false);
    CHECK(m.insert("\xC3\xA9")); // é, two bytes
    CHECK(m.insert("\xE3\x81\x82")); // あ, three bytes
    CHECK(m.insert("c"));
    CHECK(m.length() == 3);
    CHECK(!m.insert("d")); // full
    CHECK(m.backspace()); // takes the whole character out
    CHECK(m.insert("d"));
    CHECK(m.backspace());
    CHECK(m.backspace());
    CHECK(m.text() == "\xC3\xA9");
    CHECK(!m.insert("\xE3\x81")); // a half character
}

static void test_given_text_cut_to_the_limit()
{
    OskModel m("abcdef", 4, 0, false);
    CHECK(m.text() == "abcd");
    OskModel unlimited("abcdef", 0, 0, false);
    CHECK(unlimited.text() == "abcdef");
}

static void test_shift_is_one_shot()
{
    OskModel m("", 0, 0, false);
    CHECK(m.page() == OskPage::LOWER);
    CHECK(hasKey(m, "q") && !hasKey(m, "Q"));
    m.toggleShift();
    CHECK(m.page() == OskPage::UPPER);
    CHECK(hasKey(m, "Q"));
    m.insert("Q");
    CHECK(m.page() == OskPage::LOWER);
    m.toggleSymbols();
    CHECK(m.page() == OskPage::SYMBOLS);
    CHECK(hasKey(m, "@"));
    m.toggleSymbols();
    CHECK(m.page() == OskPage::LOWER);
}

static void test_mask_removes_keys()
{
    OskModel m("", 0, KEYBOARD_DISABLE_SPACE | KEYBOARD_DISABLE_NUMBERS, false);
    CHECK(!hasKind(m, OskKeyKind::SPACE));
    CHECK(!hasKey(m, "1"));
    CHECK(!m.insert(" "));
    CHECK(!m.insert("7"));
    CHECK(m.insert("a"));
    m.toggleSymbols();
    OskModel at("", 0, KEYBOARD_DISABLE_AT | KEYBOARD_DISABLE_PERCENT | KEYBOARD_DISABLE_FORWSLASH | KEYBOARD_DISABLE_BACKSLASH, false);
    at.toggleSymbols();
    CHECK(!hasKey(at, "@") && !hasKey(at, "%") && !hasKey(at, "/") && !hasKey(at, "\\"));
    CHECK(hasKey(at, "#"));
}

static void test_a_full_text_keeps_its_keys()
{
    OskModel m("ab", 2, 0, false);
    CHECK(hasKey(m, "c"));
    CHECK(!m.insert("c"));
}

static void test_number_pad()
{
    OskModel m("", 5, 0, true);
    CHECK(m.page() == OskPage::NUMBER);
    m.toggleShift();
    m.toggleSymbols();
    CHECK(m.page() == OskPage::NUMBER);
    CHECK(!m.insert("a"));
    CHECK(m.insert("-"));
    CHECK(!m.insert("-")); // a minus only opens a number
    long v = 0;
    CHECK(!m.number(&v)); // "-" alone is no number
    CHECK(m.insert("4"));
    CHECK(m.insert("2"));
    CHECK(m.number(&v) && v == -42);
    OskModel empty("", 5, 0, true);
    CHECK(!empty.number(&v));
    OskModel big("", 0, 0, true);
    for (int i = 0; i < 30; i++)
        big.insert("9");
    CHECK(!big.number(&v)); // out of range
}

int main()
{
    test_typing_and_backspace();
    test_limit_counts_characters();
    test_given_text_cut_to_the_limit();
    test_shift_is_one_shot();
    test_mask_removes_keys();
    test_a_full_text_keeps_its_keys();
    test_number_pad();
    return CHECK_DONE("osk model: all checks passed");
}
