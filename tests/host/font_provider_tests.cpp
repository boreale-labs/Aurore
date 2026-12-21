// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/font_provider.hpp: the ids, their expansion per
// platform, and the variable-font check (fontstash draws a variable font's
// default instance: the loader must know when it does).
#include <cstring>
#include <string>
#include <vector>
#include "check.h"

#include <aurore/core/font_provider.hpp>

using namespace aurore;
using V = std::vector<std::string>;

// A font's table directory: `tags` are 4-letter tables, no data behind them
static std::vector<unsigned char> directory(const V& tags, size_t offset = 0, bool collection = false)
{
    std::vector<unsigned char> out(offset + 12 + 16 * tags.size() + 16, 0);
    if (collection)
    {
        memcpy(out.data(), "ttcf", 4);
        out[11] = 1; // one face
        out[15] = (unsigned char)offset; // at `offset`
    }
    out[offset + 5] = (unsigned char)tags.size();
    for (size_t i = 0; i < tags.size(); i++)
        memcpy(&out[offset + 12 + 16 * i], tags[i].c_str(), 4);
    return out;
}

static void test_expand()
{
    V unknown;
    CHECK((font_provider::expand({ "system-ui" }, "windows") == V { "segoe-ui-variable", "segoe-ui" }));
    CHECK((font_provider::expand({ "system-ui" }, "linux") == V { "sans-serif" }));
    CHECK((font_provider::expand({ "system-ui" }, "android") == V { "roboto" }));
    CHECK((font_provider::expand({ "system-ui" }, "macos") == V { "system-ui" }));
    CHECK(font_provider::expand({ "system-ui" }, "other").empty());
    // order kept, repeats dropped, unknown ids named and skipped
    CHECK((font_provider::expand({ "segoe-ui", "ghost", "system-ui", "inter" }, "windows", &unknown)
        == V { "segoe-ui", "segoe-ui-variable", "inter" }));
    CHECK((unknown == V { "ghost" }));
    CHECK(font_provider::expand({}, "windows").empty());
    CHECK(font_provider::isKnown("inter"));
    CHECK(!font_provider::isKnown(""));
}

static void test_variable()
{
    auto plain = directory({ "cmap", "glyf", "head" });
    auto var   = directory({ "cmap", "fvar", "glyf" });
    CHECK(!font_provider::isVariable(plain.data(), plain.size()));
    CHECK(font_provider::isVariable(var.data(), var.size()));
    // a collection: its first face is read
    auto ttc = directory({ "fvar" }, 16, true);
    CHECK(font_provider::isVariable(ttc.data(), ttc.size()));
    // hostile input: nothing, too short, a table count past the end
    CHECK(!font_provider::isVariable(nullptr, 0));
    CHECK(!font_provider::isVariable(var.data(), 8));
    auto cut = var;
    cut.resize(12 + 16);
    CHECK(!font_provider::isVariable(cut.data(), cut.size()));
    auto huge = plain;
    huge[4]   = 0xff;
    huge[5]   = 0xff;
    CHECK(!font_provider::isVariable(huge.data(), huge.size()));
    CHECK(!font_provider::isVariableFile("/nonexistent/font.ttf"));
}

int main()
{
    test_expand();
    test_variable();
    return CHECK_DONE("font_provider");
}
