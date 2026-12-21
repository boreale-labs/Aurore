// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/icon_theme.hpp: the search folders, and looking a
// logical icon up in a theme written in a temporary folder (Adwaita's and
// Breeze's layouts).
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include "check.h"

#include <aurore/core/icon_theme.hpp>

using namespace aurore;
using V = std::vector<std::string>;

static void touch(const std::string& path)
{
    for (size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1))
        mkdir(path.substr(0, at).c_str(), 0755);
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

static void test_find()
{
    char tpl[]       = "/tmp/aurore_icons_XXXXXX";
    std::string root = mkdtemp(tpl);
    touch(root + "/icons/Adwaita/symbolic/actions/edit-find-symbolic.svg");
    touch(root + "/icons/Adwaita/symbolic/status/dialog-error-symbolic.svg");
    touch(root + "/icons/Adwaita/symbolic/ui/window-close-symbolic.svg");
    touch(root + "/icons/breeze/actions/22/configure.svg");
    touch(root + "/icons/breeze/places/16/folder.svg");
    touch(root + "/icons/breeze/actions/16/configure.svg");
    V dirs = { root + "/nowhere", root + "/icons" };

    CHECK(icon_theme::available(dirs, "adwaita"));
    CHECK(icon_theme::available(dirs, "breeze"));
    CHECK(!icon_theme::available(dirs, "material"));
    CHECK(!icon_theme::available({ root + "/nowhere" }, "adwaita"));

    CHECK(icon_theme::find(dirs, "adwaita", "search") == root + "/icons/Adwaita/symbolic/actions/edit-find-symbolic.svg");
    CHECK(icon_theme::find(dirs, "adwaita", "error") == root + "/icons/Adwaita/symbolic/status/dialog-error-symbolic.svg");
    CHECK(icon_theme::find(dirs, "adwaita", "close") == root + "/icons/Adwaita/symbolic/ui/window-close-symbolic.svg");
    // a theme without the file, a logical name nobody knows, a provider that is no theme
    CHECK(icon_theme::find(dirs, "adwaita", "settings").empty());
    CHECK(icon_theme::find(dirs, "adwaita", "ghost").empty());
    CHECK(icon_theme::find(dirs, "material", "search").empty());
    // Breeze: the size 22 before 16
    CHECK(icon_theme::find(dirs, "breeze", "settings") == root + "/icons/breeze/actions/22/configure.svg");
    CHECK(icon_theme::find(dirs, "breeze", "folder") == root + "/icons/breeze/places/16/folder.svg");
    icon_theme::Entry e;
    icon_theme::find(dirs, "breeze", "more_horiz", &e);
    CHECK(e.rotate == 90);

    std::string cmd = "rm -rf " + root;
    CHECK(std::system(cmd.c_str()) == 0);
}

int main()
{
    test_ids();
    test_entry();
    test_search_dirs();
    test_find();
    return CHECK_DONE("icon_theme");
}
