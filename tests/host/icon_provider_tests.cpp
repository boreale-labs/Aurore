// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/icon_provider.hpp: the ids, their expansion per
// platform, the glyph of a logical name, and the translation of Material
// code points to the active provider's.
#include <string>
#include <vector>
#include "check.h"

#include <aurore/core/icon_provider.hpp>

using namespace aurore;
using V = std::vector<std::string>;

static void test_expand()
{
    V unknown;
    CHECK((icon_provider::expand({ "segoe-fluent", "segoe-mdl2", "material" }, "windows") == V { "segoe-fluent", "segoe-mdl2", "material" }));
    // the Segoe fonts do not exist elsewhere; Material is the last resort
    CHECK((icon_provider::expand({ "segoe-fluent", "segoe-mdl2" }, "linux") == V { "material" }));
    CHECK((icon_provider::expand({ "segoe-fluent" }, "windows") == V { "segoe-fluent", "material" }));
    CHECK((icon_provider::expand({ "ghost", "segoe-mdl2", "segoe-mdl2" }, "windows", &unknown) == V { "segoe-mdl2", "material" }));
    CHECK((unknown == V { "ghost" }));
    CHECK((icon_provider::expand({}, "windows") == V { "material" }));
    CHECK(icon_provider::isKnown("material"));
    CHECK(!icon_provider::isKnown(""));
    CHECK(icon_provider::windowsFontFile("segoe-fluent") == "SegoeIcons.ttf");
    CHECK(icon_provider::windowsFontFile("segoe-mdl2") == "segmdl2.ttf");
    CHECK(icon_provider::windowsFontFile("material").empty());
    // the bundled providers exist everywhere and name their font
    CHECK((icon_provider::expand({ "phosphor", "material-symbols" }, "macos") == V { "phosphor", "material-symbols", "material" }));
    CHECK((icon_provider::expand({ "phosphor" }, "linux") == V { "phosphor", "material" }));
    CHECK(icon_provider::bundledFontFile("phosphor") == "iconfont/phosphor.ttf");
    CHECK(icon_provider::bundledFontFile("material-symbols") == "iconfont/material-symbols.ttf");
    CHECK(icon_provider::bundledFontFile("material").empty());
    // the icon themes are SVG, read from the system: Linux only
    CHECK(icon_provider::isTheme("adwaita"));
    CHECK(icon_provider::isTheme("breeze"));
    CHECK(!icon_provider::isTheme("phosphor"));
    CHECK((icon_provider::expand({ "adwaita", "material" }, "linux") == V { "adwaita", "material" }));
    CHECK((icon_provider::expand({ "breeze" }, "linux") == V { "breeze", "material" }));
    CHECK((icon_provider::expand({ "adwaita", "breeze" }, "windows") == V { "material" }));
    CHECK((icon_provider::expand({ "breeze" }, "android") == V { "material" }));
    CHECK(icon_provider::bundledFontFile("adwaita").empty());
    CHECK(icon_provider::bundledFontFile("segoe-fluent").empty());
}

static void test_glyph()
{
    CHECK(icon_provider::glyph("material", "settings") == "\uE8B8");
    CHECK(icon_provider::glyph("segoe-fluent", "settings") == "\uE713");
    CHECK(icon_provider::glyph("segoe-mdl2", "close") == "\uE711");
    // Material Symbols keeps Material's code points; Phosphor has its own
    CHECK(icon_provider::glyph("material-symbols", "settings") == "\uE8B8");
    CHECK(icon_provider::glyph("phosphor", "settings") == "\uE270");
    CHECK(icon_provider::glyph("phosphor", "home") == "\uE2C2");
    CHECK(icon_provider::glyph("phosphor", "ghost").empty());
    CHECK(icon_provider::glyph("segoe-fluent", "ghost").empty());
    CHECK(icon_provider::glyph("ghost", "settings").empty());
}

static void test_logical_name()
{
    CHECK(icon_provider::logicalName("\uE8B8") == "settings");
    CHECK(icon_provider::logicalName("more_vert") == "more_vert");
    // the first of the icons that share a code point
    CHECK(icon_provider::logicalName("\uE5D4") == "more_vert");
    CHECK(icon_provider::logicalName("Rename").empty());
    CHECK(icon_provider::logicalName("\uE999").empty());
    CHECK(icon_provider::logicalName("").empty());
    // a theme has no glyph: the text comes back, to be drawn in Material
    CHECK(icon_provider::glyph("adwaita", "settings").empty());
    CHECK(icon_provider::translate("breeze", "settings") == "settings");
}

static void test_translate()
{
    // a Material code point follows the provider: more_vert is "..." in Segoe
    CHECK(icon_provider::translate("segoe-fluent", "\uE5D4") == "\uE712");
    CHECK(icon_provider::translate("segoe-fluent", "\uE8B8") == "\uE713");
    // a logical name too, with Material as well
    CHECK(icon_provider::translate("segoe-fluent", "search") == "\uE721");
    CHECK(icon_provider::translate("material", "search") == "\uE8B6");
    CHECK(icon_provider::translate("phosphor", "\uE8B8") == "\uE270");
    CHECK(icon_provider::translate("phosphor", "settings") == "\uE270");
    CHECK(icon_provider::translate("material-symbols", "\uE8B8") == "\uE8B8");
    CHECK(icon_provider::translate("material", "\uE8B6") == "\uE8B6");
    // what is neither stays: other text, several glyphs, an unknown code point
    CHECK(icon_provider::translate("segoe-fluent", "Rename") == "Rename");
    CHECK(icon_provider::translate("segoe-fluent", "\uE8B8\uE8B6") == "\uE8B8\uE8B6");
    CHECK(icon_provider::translate("segoe-fluent", "\uE999") == "\uE999");
    CHECK(icon_provider::translate("segoe-fluent", "").empty());
    // hostile bytes: a lone continuation byte, a truncated sequence
    CHECK(icon_provider::translate("segoe-fluent", "\x80") == "\x80");
    CHECK(icon_provider::translate("segoe-fluent", "\xEE\xA2") == "\xEE\xA2");
}

static void test_active()
{
    CHECK(icon_provider::active() == "material");
    CHECK(icon_provider::activeFont() == "material");
    icon_provider::setActive("segoe-fluent", "system-icons");
    CHECK(icon_provider::active() == "segoe-fluent");
    CHECK(icon_provider::activeFont() == "system-icons");
    icon_provider::setActive("material", "material");
}

int main()
{
    test_expand();
    test_glyph();
    test_logical_name();
    test_translate();
    test_active();
    return CHECK_DONE("icon_provider");
}
