// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for cadran/util/safe_text.cpp and markdown.cpp: what
// text from GitHub keeps (valid UTF-8, no control, bidi or zero-width character, cut
// between two characters; notes cut after a whole line), versions, and
// GitHub-flavoured Markdown as blocks
// (headings, paragraphs and their line breaks, lists, tasks, code, quotes and
// alerts, rules, tables, HTML, inline marks, entities, emoji) with its bounds
// (MAX_SOURCE bytes read, at most MAX_BLOCKS blocks…), in linear time, and
// the fuzzer's invariants on the hostile inputs known.
#include <chrono>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>
#include "check.h"

#include <aurore/cadran/util/emoji.hpp>
#include <aurore/cadran/util/markdown.hpp>
#include <aurore/cadran/util/safe_text.hpp>

using markdown::Block;

static void test_safe_text()
{
    using safe_text::clean;
    CHECK(clean("plain", 100, false) == "plain");
    CHECK(clean("caf\xC3\xA9 \xE2\x9C\x93", 100, false) == "caf\xC3\xA9 \xE2\x9C\x93"); // café ✓ kept
    // Invalid UTF-8: a stray continuation byte, an overlong '/', a surrogate, past U+10FFFF, cut short.
    CHECK(clean("a\x80"
                "b",
              100, false)
        == "ab");
    CHECK(clean("a\xC0\xAF"
                "b",
              100, false)
        == "ab");
    CHECK(clean("a\xED\xA0\x80"
                "b",
              100, false)
        == "ab");
    CHECK(clean("a\xF4\x90\x80\x80"
                "b",
              100, false)
        == "ab");
    CHECK(clean("a\xE2\x82", 100, false) == "a");
    // Controls: gone; tab: a space; CRLF: LF; LF: a space unless multiline.
    CHECK(clean(std::string("a\0b\x1B[31mc\x7F", 9), 100, false) == "ab[31mc");
    CHECK(clean("a\xC2\x85"
                "b",
              100, false)
        == "ab"); // NEL (C1)
    CHECK(clean("a\tb\r\nc", 100, true) == "a b\nc");
    CHECK(clean("a\nb", 100, false) == "a b");
    CHECK(clean("a\xE2\x80\xA8"
                "b",
              100, true)
        == "a\nb");
    // Bidi overrides and isolates, marks, zero-width characters, BOM: gone
    // (a right-to-left override no longer makes "evil" + "txt.exe" read as "evilexe.txt").
    CHECK(clean("evil\xE2\x80\xAEtxt.exe", 100, false) == "eviltxt.exe");
    CHECK(clean("\xE2\x81\xA6x\xE2\x81\xA9\xE2\x80\x8F\xD8\x9C\xE2\x80\x8B\xE2\x80\x8C\xE2\x81\xA0\xEF\xBB\xBFy", 100, false) == "xy");
    // Cut between two characters, never inside one.
    CHECK(clean("ab\xC3\xA9", 3, false) == "ab");
    CHECK(clean("ab\xC3\xA9", 4, false) == "ab\xC3\xA9");

    // Notes: cleaned on several lines, cut at the end of a whole line.
    using safe_text::clean_notes;
    CHECK(clean_notes("one\r\ntwo\nthree", 100) == "one\ntwo\nthree");
    CHECK(clean_notes("one\ntwo\nthree", 13) == "one\ntwo\nthree" && clean_notes("one\ntwo\nthree", 12) == "one\ntwo");
    CHECK(clean_notes("one\ntwo\nthree", 7) == "one\ntwo" && clean_notes("one\ntwo\nthree", 6) == "one");
    CHECK(clean_notes("a long first line\nx", 5).empty() && clean_notes("", 0).empty());
    CHECK(clean_notes("a\x80\nb", 3) == "a\nb"); // measured once cleaned

    CHECK(safe_text::is_version("1.2.0") && safe_text::is_version("1.3.0-rc.1") && safe_text::is_version("2.0.0+build_5"));
    CHECK(!safe_text::is_version("") && !safe_text::is_version("../1.0") && !safe_text::is_version("1.0 beta") && !safe_text::is_version("-1") && !safe_text::is_version("1.0\xE2\x80\xAE") && !safe_text::is_version(std::string(41, '1')));
}

static void test_inline()
{
    using markdown::inline_text;
    CHECK(inline_text("**bold** and *it* and _it_ and ~~gone~~") == "bold and it and it and gone");
    // "_" inside a word is no emphasis, "*" is (as on GitHub); alone, both stay.
    CHECK(inline_text("snake_case_name, 2*3*4, a * b _ c") == "snake_case_name, 234, a * b _ c");
    CHECK(inline_text("see [the docs](https://x/y_(z)) or [ref][1]") == "see the docs or ref");
    CHECK(inline_text("![logo](https://x/l.png) shot") == "logo shot");
    CHECK(inline_text("run `make **check**` now") == "run make **check** now");
    CHECK(inline_text("a <b>bold</b> <img src=x onerror=alert(1)> b") == "a bold b");
    CHECK(inline_text("line<br>next") == "line\nnext");
    CHECK(inline_text("<https://github.com>") == "https://github.com");
    CHECK(inline_text("a &amp; b &lt;c&gt; &#233; &#x2192; &bogus; &") == "a & b <c> \xC3\xA9 \xE2\x86\x92 &bogus; &");
    // A reference cannot bring a control or bidi character back.
    CHECK(inline_text("x&#x202E;y&#27;z&#0;") == "xyz&#0;");
    CHECK(inline_text("\\*not emphasis\\* \\[x\\]") == "*not emphasis* [x]");
    CHECK(inline_text("\xF0\x9F\x9A\x80 Features \xE2\x9C\xA8") == "Features"); // 🚀 … ✨
    CHECK(inline_text(":rocket: Features") == "Features" && inline_text("`:rocket:`") == ":rocket:");
    CHECK(inline_text("[[[[[deep]]]]](u)").find("deep") != std::string::npos);
}

static void test_emoji()
{
    // One emoji, whatever it is made of; its name without the selector and the tone.
    const auto whole = [](const std::string& s, const char* icon)
    {
        const emoji::Found found = emoji::sequence_at(s, 0);
        return found.length == s.size() && found.icon == icon && emoji::icon_at(s) == icon;
    };
    CHECK(whole("\U0001F916", "1f916"));
    CHECK(whole("\U0001F5BC\uFE0F", "1f5bc")); // 🖼️
    CHECK(whole("\U0001F1EB\U0001F1F7", "1f1eb-1f1f7")); // 🇫🇷
    CHECK(whole("1\uFE0F\u20E3", "31-20e3") && whole("#\u20E3", "23-20e3"));
    CHECK(whole("\U0001F44D\U0001F3FD", "1f44d")); // 👍🏽
    CHECK(whole("\U0001F468\U0001F3FD\u200D\U0001F4BB", "1f468-200d-1f4bb")); // 👨🏽‍💻
    CHECK(whole("\U0001F3F3\uFE0F\u200D\U0001F308", "1f3f3-200d-1f308")); // 🏳️‍🌈
    CHECK(whole("\U0001F926\u200D\u2642\uFE0F", "1f926-200d-2642")); // 🤦‍♂️
    CHECK(whole("\U0001F3F4\U000E0067\U000E0062\U000E0065\U000E006E\U000E0067\U000E007F", "1f3f4-e0067-e0062-e0065-e006e-e0067-e007f"));
    CHECK(whole("\u25B6\uFE0F", "25b6") && whole("\u2139\uFE0F", "2139")); // ▶️ ℹ️
    // Two flags are two emoji; a joiner with nothing to join is not taken.
    CHECK(emoji::sequence_at("\U0001F1EB\U0001F1F7\U0001F1E9\U0001F1EA", 0).length == 8);
    CHECK(emoji::sequence_at("\U0001F680\u200Dx", 0).length == 4);
    // Text: figures, a sign without its selector, a modifier alone.
    for (const char* text : { "1", "12", "#4", "*", "\u25B6", "\u2192", "\u00A9", "\uFE0F", "\u20E3", "\u200D", "a", "" })
        CHECK(!emoji::sequence_at(text, 0).length);

    // Shortcodes: sorted for the search, each found, its emoji read back as its name.
    for (size_t i = 0; i < std::size(emoji::CODES); i++)
    {
        const emoji::Code& code = emoji::CODES[i];
        CHECK(i == 0 || std::string_view(emoji::CODES[i - 1].name) < code.name);
        CHECK(emoji::icon_at(std::string(":") + code.name + ":") == code.icon);
        CHECK(whole(emoji::text_of(code.icon), code.icon));
    }
    CHECK(emoji::icon_at(":robot: x") == "1f916" && emoji::icon_at(":+1:") == "1f44d" && emoji::icon_at(":fr:") == "1f1eb-1f1f7");
    CHECK(emoji::icon_at(":no_such_code:").empty() && emoji::icon_at("::").empty() && emoji::icon_at(":robot").empty());
    CHECK(emoji::drop(":robot: `:robot:` 12:30:45 :nope: \U0001F680.") == " `:robot:` 12:30:45 :nope: .");
    CHECK(emoji::drop("1\uFE0F\u20E3 first") == "1 first" && emoji::drop("\u25B6\uFE0F play") == "\u25B6 play");

    const auto text = [](const std::string& md)
    {
        const auto b = markdown::parse(md);
        return b.size() == 1 ? b[0].text : "?";
    };
    // In a text they stay, as emoji.
    CHECK(text(":robot: I have created a release *beep* *boop*") == "\U0001F916 I have created a release beep boop");
    CHECK(text("Done :tada::rocket: **:bug:** [:link: here](u)") == "Done \U0001F389\U0001F680 \U0001F41B \U0001F517 here");
    CHECK(text("a :white_check_mark: b \U0001F468\u200D\U0001F4BB c") == "a \u2705 b \U0001F468\u200D\U0001F4BB c");
    // What only looks like one is left alone, code first.
    CHECK(text("at 12:30:45, std::top::x, 1:100:5, a:x:b, http://h:80:x") == "at 12:30:45, std::top::x, 1:100:5, a:x:b, http://h:80:x");
    CHECK(text(":no_such_code: and `:robot:` and \\:robot:") == ":no_such_code: and :robot: and :robot:");
    const auto fence = markdown::parse("```\n:robot:\n```");
    CHECK(fence.size() == 1 && fence[0].lines.size() == 1 && fence[0].lines[0] == ":robot:");
    // A heading and a bullet open on theirs; a task and a number have their own mark.
    const auto b = markdown::parse("## :rocket: Features\n- :fr: French\n- [x] :bug: fixed\n1. :bug: first\n### \U0001F680\n| :key: | b |\n|---|---|\n> :eyes: look\n");
    if (CHECK(b.size() == 7))
    {
        CHECK(b[0].icon == "1f680" && b[0].text == "Features");
        CHECK(b[1].icon == "1f1eb-1f1f7" && b[1].text == "French");
        CHECK(b[2].icon.empty() && b[2].text == "\U0001F41B fixed" && b[3].icon.empty() && b[3].text == "\U0001F41B first");
        CHECK(b[4].icon.empty() && b[4].text == "\U0001F680");
        CHECK(b[5].rows[0][0] == "\U0001F511" && b[6].text == "\U0001F440 look");
    }
    // Runs of colons, in linear time.
    CHECK(!markdown::parse(std::string(60000, ':')).empty() && !markdown::parse(":" + std::string(60000, 'a')).empty());
}

static void test_blocks()
{
    const std::string md       = "# Title\n"
                                 "Setext\n"
                                 "======\n"
                                 "## \xF0\x9F\x9A\x80 Features ##\n"
                                 "First line\n"
                                 "second line\n"
                                 "\n"
                                 "- item **one**\n"
                                 "  continued\n"
                                 "  - nested\n"
                                 "        - deep\n"
                                 "1. first\n"
                                 "12) twelfth\n"
                                 "- [x] done\n"
                                 "- [ ] todo\n"
                                 "* plain\n"
                                 "\n"
                                 "```cpp\n"
                                 "int main() { return 0; }\n"
                                 "  indented\n"
                                 "```\n"
                                 "> quoted\n"
                                 "> more\n"
                                 "\n"
                                 "> [!WARNING]\n"
                                 "> Careful\n"
                                 "\n"
                                 "---\n"
                                 "| a | b \\| c |\n"
                                 "|---|:-:|\n"
                                 "| 1 | 2 |\n"
                                 "| 3 |\n"
                                 "\n"
                                 "<!-- hidden\n"
                                 "still hidden -->\n"
                                 "<details>\n"
                                 "<summary>More</summary>\n"
                                 "inside <!-- gone --> text\n"
                                 "</details>\n";
    const std::vector<Block> b = markdown::parse(md);
    if (!CHECK(b.size() == 19))
    {
        for (const Block& x : b)
            std::printf("  %d [%s]\n", (int)x.kind, x.text.c_str());
        return;
    }
    CHECK(b[0].kind == Block::Heading && b[0].level == 1 && b[0].text == "Title");
    CHECK(b[1].kind == Block::Heading && b[1].level == 1 && b[1].text == "Setext");
    CHECK(b[2].kind == Block::Heading && b[2].level == 2 && b[2].text == "Features" && b[2].icon == "1f680");
    CHECK(b[3].kind == Block::Paragraph && b[3].text == "First line\nsecond line");
    CHECK(b[4].kind == Block::Item && b[4].level == 0 && b[4].number == 0 && b[4].text == "item one continued" && b[4].task < 0);
    CHECK(b[5].kind == Block::Item && b[5].level == 1 && b[5].text == "nested");
    CHECK(b[6].kind == Block::Item && b[6].level == markdown::MAX_DEPTH && b[6].text == "deep");
    CHECK(b[7].kind == Block::Item && b[7].number == 1 && b[7].text == "first");
    CHECK(b[8].kind == Block::Item && b[8].number == 12 && b[8].text == "twelfth");
    CHECK(b[9].task == 1 && b[9].text == "done" && b[10].task == 0 && b[10].text == "todo");
    CHECK(b[11].kind == Block::Item && b[11].text == "plain");
    CHECK(b[12].kind == Block::Code && b[12].lines.size() == 2 && b[12].lines[1] == "  indented");
    CHECK(b[13].kind == Block::Quote && b[13].alert.empty() && b[13].text == "quoted\nmore");
    CHECK(b[14].kind == Block::Quote && b[14].alert == "warning" && b[14].text == "Careful");
    CHECK(b[15].kind == Block::Rule);
    CHECK(b[16].kind == Block::Table && b[16].rows.size() == 3 && b[16].rows[0].size() == 2 && b[16].rows[0][1] == "b | c" && b[16].rows[1][0] == "1" && b[16].rows[2].size() == 1);
    CHECK(b[17].kind == Block::Heading && b[17].level == 4 && b[17].text == "More");
    CHECK(b[18].kind == Block::Paragraph && b[18].text == "inside text");
}

static void test_bounds()
{
    // Never more than MAX_BLOCKS blocks, MAX_CODE_LINES (and "…") code lines, MAX_COLUMNS columns.
    std::string many;
    for (int i = 0; i < 1000; i++)
        many += "- item\n";
    CHECK(markdown::parse(many).size() == markdown::MAX_BLOCKS);
    std::string code = "```\n";
    for (int i = 0; i < 500; i++)
        code += "line\n";
    const auto c = markdown::parse(code); // never closed: to the end
    CHECK(c.size() == 1 && c[0].lines.size() == markdown::MAX_CODE_LINES + 1);
    const auto t = markdown::parse("|1|2|3|4|5|6|7|8|\n|-|-|-|-|-|-|-|-|\n");
    CHECK(t.size() == 1 && t[0].rows[0].size() == markdown::MAX_COLUMNS);
    // Hostile input: no crash, nothing left that could be read as markup by the view.
    CHECK(markdown::parse("").empty() && markdown::parse("\n\n\n").empty());
    CHECK(markdown::parse(std::string(100000, '[')).size() == 1);
    CHECK(markdown::parse(std::string(100000, '`')).size() <= 1);
    // Runs that used to be scanned to the end once per character.
    CHECK(markdown::parse(std::string(100000, '<')).size() == 1);
    CHECK(markdown::parse(std::string(100000, '<') + ">").size() == 1);
    CHECK(markdown::parse(std::string(100000, '&')).size() == 1);
    std::string scripted;
    for (int i = 0; i < 10000; i++)
        scripted += "<scripted ";
    CHECK(markdown::parse(scripted).size() == 1); // not an element: its text stays
    CHECK(markdown::inline_text("a << b <br> c &amp; d &toolongname; e") == "a << b\nc & d &toolongname; e");
    CHECK(markdown::parse("<!--").empty());
    // Raw HTML elements go with what they hold, whatever their case; a
    // look-alike tag does not swallow the text after it.
    const auto html = markdown::parse("a <SCRIPT type=x>alert(1)</script> b <style>p{}</style>c <scripted> d <script>never closed");
    CHECK(html.size() == 1 && html[0].text == "a b c d");
    const auto bidi = markdown::parse("# a\xE2\x80\xAE"
                                      "b");
    CHECK(bidi.size() == 1 && bidi[0].text == "ab");
}

namespace
{
double milliseconds_to_parse(const std::string& md, size_t* blocks = nullptr)
{
    const auto start  = std::chrono::steady_clock::now();
    const auto parsed = markdown::parse(md);
    const double ms   = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    if (blocks)
        *blocks = parsed.size();
    return ms;
}

bool valid_utf8(const std::string& s)
{
    return safe_text::clean(s, s.size(), true) == s;
}
} // namespace

// Runs of one character that took quadratic time. The bounds are generous:
// they are met hundreds of times over, where the quadratic parse missed them.
static void test_linear_time()
{
    // 60000 '>': 110 ms when each level copied the line, under 1 ms now
    CHECK(milliseconds_to_parse(std::string(60000, '>')) < 60);
    CHECK(milliseconds_to_parse(std::string(60000, '>') + " quoted") < 60);
    std::string spaced;
    for (int i = 0; i < 20000; i++)
        spaced += "> ";
    size_t blocks = 0;
    CHECK(milliseconds_to_parse(spaced + "deep", &blocks) < 60);
    CHECK(blocks == 1);

    // Past MAX_SOURCE, the rest is not read: a megabyte of anything is quick
    for (char c : { '>', '[', '<', '`', '*', '&', '|', ':' })
        CHECK(milliseconds_to_parse(std::string(1 << 20, c)) < 250);
}

static void test_nested_quotes()
{
    // Quotes in quotes are flattened into one
    const auto b = markdown::parse("> > > deep\n>> also\n> >\t> [!TIP]\n> tip");
    if (!CHECK(b.size() == 2))
        return;
    CHECK(b[0].kind == Block::Quote && b[0].text == "deep\nalso");
    CHECK(b[1].kind == Block::Quote && b[1].alert == "tip" && b[1].text == "tip");
}

static void test_max_source()
{
    // The first MAX_SOURCE bytes are read, not what follows
    const std::string md = "# Kept\n" + std::string(markdown::MAX_SOURCE, 'a') + "\n# Past the bound\n";
    const auto b         = markdown::parse(md);
    CHECK(!b.empty() && b[0].text == "Kept");
    for (const Block& block : b)
        CHECK(block.text.find("Past") == std::string::npos);
}

// What the fuzzer (tests/fuzz/markdown_fuzz.cpp) checks on each input, here
// on the hostile ones known
static void test_hostile_inputs()
{
    std::vector<std::string> inputs = {
        std::string(100000, '['),
        std::string(100000, '(') + "[](",
        "[a](" + std::string(5000, '(') + ")",
        std::string(3000, '-') + " x",
        "```\n" + std::string(100000, '\n'),
        std::string(20000, '|') + "\n" + std::string(20000, '-'),
        "<details>" + std::string(2000, '<') + "<summary>",
        std::string("a\0b\xff\xfe\xc0\x80", 8),
        "&#x110000; &#xD800; &#99999999999; &;",
    };
    std::string nested;
    for (int i = 0; i < 200; i++)
        nested += std::string(i * 2, ' ') + "- item\n";
    inputs.push_back(nested);

    for (const std::string& in : inputs)
    {
        const auto blocks = markdown::parse(in);
        CHECK(blocks.size() <= markdown::MAX_BLOCKS);
        for (const Block& b : blocks)
        {
            CHECK(valid_utf8(b.text) && valid_utf8(b.alert) && valid_utf8(b.icon));
            CHECK(b.icon.size() <= 64);
            if (b.kind == Block::Heading)
                CHECK(b.level >= 1 && b.level <= 6);
            if (b.kind == Block::Item)
                CHECK(b.level >= 0 && b.level <= markdown::MAX_DEPTH);
            CHECK(b.lines.size() <= markdown::MAX_CODE_LINES + 1);
            CHECK(b.rows.size() <= markdown::MAX_ROWS + 1);
            for (const auto& row : b.rows)
                CHECK(row.size() <= markdown::MAX_COLUMNS);
        }
        (void)markdown::inline_text(in);
    }
}

int main()
{
    test_safe_text();
    test_inline();
    test_emoji();
    test_blocks();
    test_bounds();
    test_linear_time();
    test_nested_quotes();
    test_max_source();
    test_hostile_inputs();
    return CHECK_DONE("safe text, versions, inline and block Markdown, and bounds assertions passed");
}
