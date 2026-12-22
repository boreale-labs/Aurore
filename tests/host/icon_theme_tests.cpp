// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/icon_theme.hpp: the search folders, and looking a
// logical icon up in a theme written in a temporary folder (Adwaita's and
// Breeze's layouts).
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "check.h"

#include <aurore/core/icon_theme.hpp>

using namespace aurore;
using V = std::vector<std::string>;

static void touch(const std::string& path)
{
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << "<svg/>";
}

static void test_ids()
{
    CHECK(icon_theme::isTheme("adwaita"));
    CHECK(icon_theme::isTheme("breeze"));
    CHECK(!icon_theme::isTheme("material"));
    CHECK(!icon_theme::isTheme(""));
    CHECK(icon_theme::folder("adwaita") == "Adwaita");
    CHECK(icon_theme::folder("breeze") == "breeze");
    CHECK(icon_theme::folder("phosphor").empty());
}

static void test_entry()
{
    CHECK(icon_theme::entry("adwaita", "settings").file == "emblem-system-symbolic");
    CHECK(icon_theme::entry("breeze", "settings").file == "configure");
    CHECK(icon_theme::entry("breeze", "settings").rotate == 0);
    // Breeze has one "more" icon (vertical dots): the horizontal one is it, turned
    CHECK(icon_theme::entry("breeze", "more_vert").rotate == 0);
    auto more = icon_theme::entry("breeze", "more_horiz");
    CHECK(more.file == "overflow-menu");
    CHECK(more.rotate == 90);
    CHECK(icon_theme::entry("adwaita", "ghost").file.empty());
    CHECK(icon_theme::entry("material", "settings").file.empty());
}

static void test_search_dirs()
{
    CHECK((icon_theme::searchDirs("", "", "/home/a") == V { "/home/a/.local/share/icons", "/home/a/.icons", "/usr/local/share/icons", "/usr/share/icons" }));
    CHECK((icon_theme::searchDirs("/data", "/x:/y/", "/home/a") == V { "/data/icons", "/home/a/.icons", "/x/icons", "/y/icons" }));
    // empty items and repeats are dropped
    CHECK((icon_theme::searchDirs("", "/x::/x", "") == V { "/x/icons" }));
    CHECK(icon_theme::searchDirs("", "", "").size() == 2);
}

static void write(const std::string& path, const std::string& text)
{
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream(path) << text;
}

static const char* const ADWAITA_INDEX = "[Icon Theme]\nName=Adwaita\nInherits=hicolor\nDirectories=16x16/actions,symbolic/actions,symbolic/status\n"
                                         "[16x16/actions]\nSize=16\nType=Fixed\n"
                                         "[symbolic/actions]\nSize=16\nMinSize=8\nMaxSize=512\nType=Scalable\n"
                                         "[symbolic/status]\nSize=16\nMinSize=8\nMaxSize=512\nType=Scalable\n";
static const char* const BREEZE_INDEX  = "[Icon Theme]\nName=Breeze\nInherits=hicolor\nDirectories=actions/16,actions/22,places/16,actions/64\nScaledDirectories=actions/16@2x\n"
                                         "[actions/16]\nSize=16\nType=Fixed\n[actions/22]\nSize=22\nType=Fixed\n[places/16]\nSize=16\nType=Fixed\n"
                                         "[actions/64]\nSize=64\nMinSize=48\nMaxSize=256\nType=Scalable\n[actions/16@2x]\nSize=16\nScale=2\nType=Fixed\n";

static void test_find()
{
    char tpl[]       = "/tmp/aurore_icons_XXXXXX";
    std::string root = mkdtemp(tpl);
    std::string a = root + "/icons/Adwaita/", b = root + "/icons/breeze/", p = root + "/icons/Paper/";
    write(a + "index.theme", ADWAITA_INDEX);
    touch(a + "symbolic/actions/edit-find-symbolic.svg");
    touch(a + "symbolic/status/dialog-error-symbolic.svg");
    write(b + "index.theme", BREEZE_INDEX);
    for (const char* file : { "actions/22/configure.svg", "actions/16/configure.svg", "actions/64/configure.svg", "actions/16@2x/configure.svg", "places/16/folder.svg", "actions/22/process-working-symbolic.svg" })
        touch(b + file);
    // A theme of the user's, with one icon, that inherits from Breeze; and one that inherits from itself
    write(p + "index.theme", "# a comment\n[Icon Theme]\nInherits = breeze, hicolor\nDirectories=22/actions\n[22/actions]\nSize=22\n");
    touch(p + "22/actions/configure.svg");
    write(root + "/icons/Loop/index.theme", "[Icon Theme]\nInherits=Loop\nDirectories=\n");
    V dirs = { root + "/nowhere", root + "/icons" };

    CHECK(icon_theme::available(dirs, "adwaita"));
    CHECK(icon_theme::available(dirs, "breeze"));
    CHECK(!icon_theme::available(dirs, "material"));
    CHECK(!icon_theme::available({ root + "/nowhere" }, "adwaita"));

    // The user's theme, what it inherits, the stock one; hicolor and what is not there, never
    CHECK((icon_theme::chain(dirs, "breeze", "") == V { "breeze" }));
    CHECK((icon_theme::chain(dirs, "breeze", "Paper") == V { "Paper", "breeze" }));
    CHECK((icon_theme::chain(dirs, "adwaita", "Paper") == V { "Paper", "breeze", "Adwaita" }));
    CHECK((icon_theme::chain(dirs, "adwaita", "Loop") == V { "Loop", "Adwaita" }));
    CHECK((icon_theme::chain(dirs, "adwaita", "Ghost") == V { "Adwaita" }));
    CHECK((icon_theme::chain(dirs, "adwaita", "hicolor") == V { "Adwaita" }));
    CHECK((icon_theme::chain(dirs, "adwaita", "../Paper") == V { "Adwaita" }));
    CHECK(icon_theme::chain(dirs, "material", "Paper").empty());

    CHECK((icon_theme::find(dirs, { "Adwaita" }, "adwaita", "search", 24) == V { a + "symbolic/actions/edit-find-symbolic.svg" }));
    CHECK((icon_theme::find(dirs, { "Adwaita" }, "adwaita", "error", 24) == V { a + "symbolic/status/dialog-error-symbolic.svg" }));
    // a theme without the file, a logical name nobody knows, a provider that is no theme
    CHECK(icon_theme::find(dirs, { "Adwaita" }, "adwaita", "settings", 24).empty());
    CHECK(icon_theme::find(dirs, { "Adwaita" }, "adwaita", "ghost", 24).empty());
    CHECK(icon_theme::find(dirs, { "Adwaita" }, "material", "search", 24).empty());

    // Breeze: the drawing made for the size, then a larger one, a smaller one, and those of denser screens
    const V small = icon_theme::find(dirs, { "breeze" }, "breeze", "settings", 16);
    CHECK(small.size() == 4 && small[0] == b + "actions/16/configure.svg" && small[1] == b + "actions/22/configure.svg" && small[3] == b + "actions/16@2x/configure.svg");
    CHECK(icon_theme::find(dirs, { "breeze" }, "breeze", "settings", 22).front() == b + "actions/22/configure.svg");
    CHECK(icon_theme::find(dirs, { "breeze" }, "breeze", "settings", 32).front() == b + "actions/64/configure.svg");
    CHECK(icon_theme::find(dirs, { "breeze" }, "breeze", "settings", 100).front() == b + "actions/64/configure.svg");
    CHECK((icon_theme::find(dirs, { "breeze" }, "breeze", "folder", 22) == V { b + "places/16/folder.svg" }));
    CHECK(icon_theme::find(dirs, { "breeze" }, "breeze", "progress", 32).front() == b + "actions/22/process-working-symbolic.svg");
    // The user's theme before the stock one, which has what it lacks
    CHECK(icon_theme::find(dirs, { "Paper", "breeze" }, "breeze", "settings", 16).front() == p + "22/actions/configure.svg");
    CHECK(icon_theme::find(dirs, { "Paper", "breeze" }, "breeze", "folder", 16).front() == b + "places/16/folder.svg");

    icon_theme::Entry e;
    icon_theme::find(dirs, { "breeze" }, "breeze", "more_horiz", 22, &e);
    CHECK(e.rotate == 90);

    std::filesystem::remove_all(root);
}

static void test_ini()
{
    const char* text = "[Icons]\r\nTheme=breeze-dark\r\n[Settings]\n# gtk-icon-theme-name=No\ngtk-icon-theme-name = Papirus\n";
    CHECK(icon_theme::iniValue(text, "Icons", "Theme") == "breeze-dark");
    CHECK(icon_theme::iniValue(text, "Settings", "gtk-icon-theme-name") == "Papirus");
    CHECK(icon_theme::iniValue(text, "Settings", "Theme").empty());
    CHECK(icon_theme::iniValue(text, "KDE", "Theme").empty());
    CHECK(icon_theme::iniValue("", "Icons", "Theme").empty());
}

static void test_drawn_size()
{
    // Kirigami's roundedIconSize
    const float sizes[][2] = { { 12, 12 }, { 16, 16 }, { 21, 16 }, { 22, 22 }, { 24, 22 }, { 31, 22 }, { 32, 32 }, { 47, 32 }, { 48, 48 }, { 63, 48 }, { 64, 64 }, { 80, 80 } };
    for (const auto& s : sizes)
        CHECK(icon_theme::drawnSize("breeze", s[0]) == s[1]);
    CHECK(icon_theme::drawnSize("adwaita", 24) == 24);
}

static void test_inks()
{
    using icon_theme::Ink;
    // Breeze: `currentColor` is the colour of the element's class, or of the one around
    std::string svg = icon_theme::markInks("<?xml version=\"1.0\"?><svg><!-- <g class=\"ColorScheme-Text\"> --><path style=\"fill:currentColor\" class=\"ColorScheme-NegativeText\"/>"
                                           "<g class='ColorScheme-Highlight'><path fill=\"currentColor\"/></g><path fill=\"currentColor\"/><path fill=\"#112233\"/></svg>",
        "breeze");
    CHECK(svg == "<?xml version=\"1.0\"?><svg><!-- <g class=\"ColorScheme-Text\"> --><path style=\"fill:#fe01f6\" class=\"ColorScheme-NegativeText\"/>"
                 "<g class='ColorScheme-Highlight'><path fill=\"#fe01f2\"/></g><path fill=\"#fe01f0\"/><path fill=\"#112233\"/></svg>");
    CHECK(icon_theme::inkOf(0xFE01F6, "breeze") == Ink::NEGATIVE);
    CHECK(icon_theme::inkOf(0xFE01F2, "breeze") == Ink::HIGHLIGHT);
    CHECK(icon_theme::inkOf(0xFE01F0, "breeze") == Ink::TEXT);
    CHECK(icon_theme::inkOf(0x112233, "breeze") == Ink::OWN);
    CHECK(icon_theme::inkOf(0xFE01F7, "breeze") == Ink::OWN);

    // Adwaita: everything is the text's, but what GTK's classes name
    CHECK(icon_theme::markInks("<svg><path class=\"error\" fill=\"#2e3436\"/><g class=\"warning\"><path/></g></svg>", "adwaita")
        == "<svg><path class=\"error\" fill=\"#2e3436\" style=\"fill:#fe01f6\"/><g class=\"warning\" style=\"fill:#fe01f5\"><path/></g></svg>");
    CHECK(icon_theme::inkOf(0x2E3436, "adwaita") == Ink::TEXT);
    CHECK(icon_theme::inkOf(0xFE01F5, "adwaita") == Ink::NEUTRAL);

    // Text cut short: kept as it is, no crash
    CHECK(icon_theme::markInks("<svg><path fill=\"currentColor\"", "breeze") == "<svg><path fill=\"currentColor\"");
    CHECK(icon_theme::markInks("</g></svg>", "breeze") == "</g></svg>");
    CHECK(icon_theme::markInks("", "breeze").empty());

    CHECK(icon_theme::inkColor(Ink::NEGATIVE, "breeze", true) == 0xDA4453);
    CHECK(icon_theme::inkColor(Ink::NEGATIVE, "adwaita", false) == 0xC30000);
    CHECK(icon_theme::inkColor(Ink::NEGATIVE, "adwaita", true) == 0xFF938C);
}

int main()
{
    test_ids();
    test_entry();
    test_search_dirs();
    test_find();
    test_ini();
    test_drawn_size();
    test_inks();
    return CHECK_DONE("icon_theme");
}
