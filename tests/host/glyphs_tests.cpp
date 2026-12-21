// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/glyphs.hpp: the set a controller's name stands for, the
// names of `[behavior] glyphs`, and the glyph of each button in each set.
#include <string>
#include "check.h"

#include <aurore/core/glyphs.hpp>

using namespace aurore;

static void test_names()
{
    CHECK(glyphSetFromName("nintendo") == GlyphSet::NINTENDO);
    CHECK(glyphSetFromName("playstation") == GlyphSet::PLAYSTATION);
    CHECK(glyphSetFromName("xbox") == GlyphSet::XBOX);
    CHECK(glyphSetFromName("keyboard") == GlyphSet::KEYBOARD);
    // "auto" and what no set is called: nothing, so the caller picks
    CHECK(!glyphSetFromName("auto"));
    CHECK(!glyphSetFromName("Xbox"));
    CHECK(!glyphSetFromName(""));
    for (GlyphSet set : { GlyphSet::NINTENDO, GlyphSet::PLAYSTATION, GlyphSet::XBOX, GlyphSet::KEYBOARD })
        CHECK(glyphSetFromName(glyphSetName(set)) == set);
}

static void test_controller_names()
{
    CHECK(glyphSetFromControllerName("DualSense Wireless Controller") == GlyphSet::PLAYSTATION);
    CHECK(glyphSetFromControllerName("PS4 Controller") == GlyphSet::PLAYSTATION);
    CHECK(glyphSetFromControllerName("Sony Interactive Entertainment Wireless Controller") == GlyphSet::PLAYSTATION);
    CHECK(glyphSetFromControllerName("Nintendo Switch Pro Controller") == GlyphSet::NINTENDO);
    CHECK(glyphSetFromControllerName("Joy-Con (L)") == GlyphSet::NINTENDO);
    CHECK(glyphSetFromControllerName("Xbox Series X Controller") == GlyphSet::XBOX);
    // Unknown, or nothing: the gamepad databases follow the Xbox pad
    CHECK(glyphSetFromControllerName("8BitDo Pro 2") == GlyphSet::XBOX);
    CHECK(glyphSetFromControllerName("") == GlyphSet::XBOX);
}

static void test_glyphs()
{
    // The Nintendo set is the Switch font's code points, unchanged
    CHECK(glyphFor(GlyphSet::NINTENDO, BUTTON_A) == "\uE0E0");
    CHECK(glyphFor(GlyphSet::NINTENDO, BUTTON_RB) == "\uE0E5");
    CHECK(glyphFor(GlyphSet::NINTENDO, BUTTON_DOWN) == "\uE0EC");
    CHECK(glyphFor(GlyphSet::NINTENDO, BUTTON_GUIDE) == "\uE152");

    // Each other set: its own face buttons, the code point plus its offset
    CHECK(glyphFor(GlyphSet::PLAYSTATION, BUTTON_A) == "\uE2E0");
    CHECK(glyphFor(GlyphSet::PLAYSTATION, BUTTON_LT) == "\uE2E6");
    CHECK(glyphFor(GlyphSet::PLAYSTATION, BUTTON_LSB) == "\uE304");
    CHECK(glyphFor(GlyphSet::XBOX, BUTTON_B) == "\uE4E1");
    CHECK(glyphFor(GlyphSet::XBOX, BUTTON_START) == "\uE4EF");
    CHECK(glyphFor(GlyphSet::KEYBOARD, BUTTON_A) == "\uE6E0");
    CHECK(glyphFor(GlyphSet::KEYBOARD, BUTTON_LEFT) == "\uE6ED");

    // What a set draws like the Switch keeps its code point
    CHECK(glyphFor(GlyphSet::PLAYSTATION, BUTTON_UP) == "\uE0EB");
    CHECK(glyphFor(GlyphSet::XBOX, BUTTON_LSB) == "\uE104");
    CHECK(glyphFor(GlyphSet::KEYBOARD, BUTTON_LT) == "\uE0E6");
    CHECK(glyphFor(GlyphSet::KEYBOARD, BUTTON_RSB) == "\uE105");
}

int main()
{
    test_names();
    test_controller_names();
    test_glyphs();
    return CHECK_DONE("glyphs");
}
