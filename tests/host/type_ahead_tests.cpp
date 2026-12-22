// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Letters typed in a list, without a window: the profile's text, how lines are
// compared, and where each platform's rule goes.

#include <aurore/core/type_ahead.hpp>

#include <string>
#include <vector>

#include "check.h"

using namespace aurore;

namespace
{

using Mode = TypeAheadSpec::Mode;

struct List
{
    std::vector<std::string> lines;
    TypeAheadSpec spec;
    TypeAhead search;
    int at      = -1;
    int64_t now = 1000;

    List(const char* rule, std::vector<std::string> lines)
        : lines(std::move(lines))
        , spec(*parseTypeAhead(rule))
    {
    }

    TypeAhead::TextAt text() const
    {
        return [this](int i)
        { return this->lines[i]; };
    }

    /// The line it is on once `letters` were typed, 50 ms apart, after `wait` ms
    int type(const std::string& letters, int wait = 50)
    {
        this->now += wait;
        for (char c : letters)
        {
            const int to = this->search.type(this->spec, std::string(1, c), this->now, (int)this->lines.size(), this->at, this->text());
            this->at     = to >= 0 ? to : this->at;
            this->now += 50;
        }
        return this->at;
    }
};

const std::vector<std::string> FRUITS = { "Apple", "Apricot", "Banana", "Blackberry", "Blueberry", "Cherry", "Aaron's rod" };

} // namespace

static void test_parse()
{
    CHECK(parseTypeAhead("none")->mode == Mode::NONE);
    CHECK(parseTypeAhead("letter")->mode == Mode::LETTER);
    CHECK(parseTypeAhead("filter")->mode == Mode::FILTER);
    CHECK((*parseTypeAhead("400") == TypeAheadSpec { .mode = Mode::PREFIX, .timeout = 400 }));
    CHECK((*parseTypeAhead("1000 cycle") == TypeAheadSpec { .mode = Mode::PREFIX, .timeout = 1000, .cycle = true }));
    CHECK((*parseTypeAhead("5000 field") == TypeAheadSpec { .mode = Mode::FIELD, .timeout = 5000 }));
    for (const char* wrong : { "", "0", "-5", "fast", "400 ", "400 twice", "400cycle", "99999999999", "none field" })
        CHECK(!parseTypeAhead(wrong).has_value());
}

static void test_fold()
{
    CHECK(foldForTypeAhead("Éclair À LA Crème") == "eclair a la creme");
    CHECK(foldForTypeAhead("E\u0301clair") == "eclair"); // the accent apart
    CHECK(foldForTypeAhead("Œuvre, Straße, Æsir") == "oeuvre, strasse, aesir");
    CHECK(foldForTypeAhead("  \u3000Łódź") == "lodz");
    CHECK(foldForTypeAhead("ΆΛΦΑ") == "αλφα" && foldForTypeAhead("ЁЛКА") == "елка");
    CHECK(foldForTypeAhead("Ｆｕｌｌ　１") == "full 1"); // full width
    CHECK(foldForTypeAhead("カタカナ") == "かたかな");
    CHECK(foldForTypeAhead("漢字 한글 🎮") == "漢字 한글 🎮");
    foldForTypeAhead("\xC3"); // cut short: nothing read past it
    foldForTypeAhead("a\xF0\x9F");
    foldForTypeAhead("\xFF\x80");
    CHECK(characterToUtf8(U'é') == "é" && characterToUtf8(U'漢') == "漢" && characterToUtf8(U'🎮') == "🎮" && characterToUtf8(U'a') == "a");
}

static void test_prefix()
{
    // WinUI's combo box: a second, no cycle on a letter
    List list("1000", FRUITS);
    CHECK(list.type("b") == 2);
    CHECK(list.type("lu") == 4); // "blu"
    CHECK(list.type("b", 1100) == 2); // another search: after the line it is on, then round
    CHECK(list.type("b", 1100) == 3);
    CHECK(list.type("x", 1100) == 3); // nothing: it stays
    CHECK(list.type("c") == 3); // "xc"
    CHECK(list.type("c", 1100) == 5);
    CHECK(list.type("aa", 1100) == 6); // two letters, not twice one

    // Its first letter keeps the line that the second still fits
    List again("1000", FRUITS);
    again.at = 0;
    CHECK(again.type("a") == 1 && again.type("pr") == 1);

    // Qt's 400 ms
    List qt("400", FRUITS);
    CHECK(qt.type("b") == 2 && qt.type("l", 300) == 3);
    CHECK(qt.type("a", 500) == 6);
}

static void test_cycle()
{
    // Win32's list view and WebKit: the same letter goes on, another one makes a text
    List list("1000 cycle", FRUITS);
    CHECK(list.type("b") == 2 && list.type("b") == 3 && list.type("b") == 4 && list.type("b") == 2);
    CHECK(list.type("bl", 1100) == 3);
    List accents("1000 cycle", { "Etna", "Écho", "Êta", "Zinc" });
    CHECK(accents.type("e") == 0 && accents.type("e") == 1 && accents.type("e") == 2);
}

static void test_letter()
{
    // Qt Quick's ComboBox: "bl" is b, then l
    List list("letter", FRUITS);
    CHECK(list.type("b") == 2 && list.type("b") == 3);
    CHECK(list.type("l") == 3);
    CHECK(list.type("c") == 5 && list.type("a") == 6 && list.type("a") == 0);
    CHECK(!list.search.isActive(list.spec, list.now));
}

static void test_field()
{
    // GtkTreeView: from the first row, then Up and Down among those found
    List list("5000 field", FRUITS);
    list.at = 4;
    CHECK(list.type("b") == 2);
    CHECK(list.search.next(1, 7, 2, list.text()) == 3 && list.search.next(1, 7, 4, list.text()) == -1);
    CHECK(list.search.next(-1, 7, 3, list.text()) == 2 && list.search.next(-1, 7, 2, list.text()) == -1);
    CHECK(list.type("lu", 4000) == 4 && list.search.getText() == "blu");
    CHECK(list.search.erase(list.spec, list.now, 7, list.text()) == 3 && list.search.getText() == "bl");
    // A whole character goes at once
    list.search.reset();
    list.search.type(list.spec, "é", list.now, 7, 0, list.text());
    CHECK(list.search.erase(list.spec, list.now, 7, list.text()) == -1 && list.search.getText().empty());
}

static void test_edges()
{
    List none("none", FRUITS);
    CHECK(none.type("b") == -1);
    List empty("1000", {});
    CHECK(empty.type("b") == -1);
    List list("1000", { "New Game", "Newer", "", " Spaced" });
    CHECK(list.type(" ") == -1 && !list.search.isActive(list.spec, list.now)); // no search starts with a space
    CHECK(list.type("new g") == 0);
    CHECK(list.type("s", 1100) == 3);
    list.at = 99; // the list shrank
    CHECK(list.type("n", 1100) == 0);
}

int main()
{
    test_parse();
    test_fold();
    test_prefix();
    test_cycle();
    test_letter();
    test_field();
    test_edges();
    return CHECK_DONE("type_ahead");
}
