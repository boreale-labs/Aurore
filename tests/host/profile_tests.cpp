// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/profile.hpp: the file format (absent, newer schema,
// unknown keys), the registry, inheritance and the choice order.
#include <string>
#include <string_view>
#include <vector>
#include "check.h"

#include <aurore/core/profile.hpp>

using namespace aurore;

static const char* WINDOWS = R"(schema = 1
name = Windows
inherit = builtin:aurore
[profile]
id = windows
variants = light, dark
[components]
sidebar = TabBar   # a variant of the core
dialog  = center
[behavior]
confirm = a
[metrics]
aurore/button/corner_radius = 4
[providers]
font = system-ui
icons = segoe-fluent, material
[later]
x = 1
)";

static void test_parse()
{
    ProfileParse p = parseProfile(WINDOWS);
    CHECK(p.ok);
    CHECK(p.profile.id == "windows");
    CHECK(p.profile.name == "Windows");
    CHECK(p.profile.inherit == "builtin:aurore");
    CHECK(p.profile.variants.size() == 2);
    CHECK(p.profile.components["sidebar"] == "tabbar");
    CHECK(p.profile.behavior["confirm"] == "a");
    CHECK(p.profile.providers["icons"].size() == 2 && p.profile.providers["icons"][1] == "material");
    CHECK(p.profile.metrics["aurore/button/corner_radius"] == "4");
    CHECK(p.profile.unknown["later.x"] == "1"); // kept, not an error
}

static void test_absent_or_invalid()
{
    CHECK(!parseProfile("").ok);
    CHECK(!parseProfile("[components]\nsidebar = list\n").ok); // no id
    CHECK(!parseProfile("[profile]\nid = Bad Id!\n").ok);
    CHECK(parseProfile("[profile]\nid = ok\nnonsense\n[broken\n").ok); // bad lines skipped, warned
    CHECK(!parseProfile("[profile]\nid = ok\nnonsense\n").warnings.empty());
}

static void test_newer_schema_is_absent()
{
    ProfileParse p = parseProfile("schema = 2\n[profile]\nid = future\n[components]\nsidebar = hologram\n");
    CHECK(!p.ok);
    CHECK(p.newer);
    ProfileRegistry registry;
    registry.addText("schema = 99\n[profile]\nid = future\n");
    CHECK(registry.find("future") == nullptr);
    // a missing schema counts as 1
    CHECK(parseProfile("[profile]\nid = old\n").ok);
}

static void test_colors()
{
    ProfileParse p = parseProfile("[profile]\nid = a\n[colors]\nwarning = #ffcc00 # both\n"
                                  "[light]\naccent = #0067c0\n[dark]\naccent=#4cc2ff\naurore/highlight/inner = #000000b3\n");
    CHECK(p.ok);
    CHECK(p.warnings.empty());
    // A value that begins with a # is a colour, one after it a comment
    CHECK(p.profile.colors["warning"] == "#ffcc00");
    CHECK(p.profile.light["accent"] == "#0067c0");
    CHECK(p.profile.dark["accent"] == "#4cc2ff");
    CHECK(p.profile.dark["aurore/highlight/inner"] == "#000000b3");

    ProfileRegistry registry;
    registry.addText("[profile]\nid = a\n[light]\naccent = #0067c0\ntext = #1a1a1a\n");
    registry.addText("[profile]\nid = b\ninherit = a\n[light]\naccent = #112233\n");
    Profile resolved = registry.resolve("b");
    CHECK(resolved.light["accent"] == "#112233");
    CHECK(resolved.light["text"] == "#1a1a1a");
    CHECK(resolved.dark.empty());
}

static void test_unknown_keys_kept()
{
    ProfileParse p = parseProfile("flavour = x\n[profile]\nid = a\nmood = calm\n");
    CHECK(p.ok);
    CHECK(p.profile.unknown["flavour"] == "x");
    CHECK(p.profile.unknown["profile.mood"] == "calm");
}

static void test_registry_and_inheritance()
{
    ProfileRegistry registry;
    CHECK(registry.find("aurore") != nullptr);
    CHECK(registry.addText(WINDOWS).ok);
    CHECK(registry.addText("[profile]\nid = win11\ninherit = windows\n[components]\ndialog = sheet\n[behavior]\nconfirm = b\n").ok);

    std::vector<std::string> warnings;
    Profile resolved = registry.resolve("win11", &warnings);
    CHECK(warnings.empty());
    CHECK(resolved.id == "win11");
    CHECK(resolved.components["dialog"] == "sheet"); // the child wins
    CHECK(resolved.components["sidebar"] == "tabbar"); // from the parent
    CHECK(resolved.behavior["confirm"] == "b");
    CHECK(resolved.providers["font"][0] == "system-ui");
    CHECK(resolved.variants.size() == 2);
}

static void test_cycle_and_unknown_parent()
{
    ProfileRegistry registry;
    registry.addText("[profile]\nid = a\ninherit = b\n");
    registry.addText("[profile]\nid = b\ninherit = a\n");
    registry.addText("[profile]\nid = orphan\ninherit = nowhere\n");
    std::vector<std::string> warnings;
    Profile a = registry.resolve("a", &warnings);
    CHECK(a.id == "a");
    CHECK(!warnings.empty());
    warnings.clear();
    CHECK(registry.resolve("orphan", &warnings).id == "orphan");
    CHECK(!warnings.empty());
    warnings.clear();
    CHECK(registry.resolve("nope", &warnings).id == "aurore"); // unknown: the neutral one
    CHECK(!warnings.empty());
}

static void test_neutral_not_replaced()
{
    ProfileRegistry registry;
    ProfileParse p = registry.addText("[profile]\nid = aurore\n[components]\nsidebar = rail\n");
    CHECK(!p.ok);
    CHECK(registry.find("aurore")->components.empty());
}

static void test_choice_order()
{
    ProfileRegistry registry;
    registry.addText("[profile]\nid = windows\n");
    registry.addText("[profile]\nid = macos\n");
    registry.addText("[profile]\nid = gnome\n");
    std::string why;
    // Without Cadran's profile, the neutral one
    CHECK(chooseProfile(registry, "", "", "", &why) == "aurore");
    CHECK(chooseProfile(registry, "ghost", "", "", &why) == "aurore");
    registry.addText("[profile]\nid = boreale\n");
    CHECK(chooseProfile(registry, "macos", "gnome", "windows", &why) == "macos");
    CHECK(chooseProfile(registry, "", "gnome", "windows", &why) == "gnome");
    CHECK(chooseProfile(registry, "", "", "windows", &why) == "windows");
    CHECK(chooseProfile(registry, "", "", "aurore", &why) == "aurore"); // the neutral one, on purpose
    CHECK(chooseProfile(registry, "", "", "", &why) == "boreale");
    CHECK(why.find("skipped") == std::string::npos);
    // an id nobody registered is skipped, the next one serves
    CHECK(chooseProfile(registry, "ghost", "", "macos", &why) == "macos");
    CHECK(why.find("ghost") != std::string::npos);
    CHECK(chooseProfile(registry, "ghost", "", "ghost2", &why) == "boreale");
}

// Who has Cadran's screens (`screens = cadran`): Boréale, and the desktops' and
// phones' profiles; not the consoles', which are the core's own screens
static void test_builtin_screens()
{
    ProfileRegistry registry;
    for (std::string_view text : builtinProfileTexts())
        CHECK(registry.addText(text).ok);
    for (const char* id : { "boreale", "windows", "macos", "gnome", "kde", "android", "ios", "web", "mosaique", "horizon" })
    {
        CHECK(registry.find(id) != nullptr);
        CHECK(registry.resolve(id).components["screens"] == "cadran");
    }
    for (const char* id : { "aurore", "switch", "vita", "3ds", "ps4" })
    {
        CHECK(registry.find(id) != nullptr);
        CHECK(registry.resolve(id).components.count("screens") == 0);
    }
    // Boréale is the neutral profile with those screens, and nothing else
    const Profile boreale = registry.resolve("boreale");
    CHECK(boreale.name == "Boréale");
    CHECK(boreale.components.size() == 1);
    CHECK(boreale.behavior.empty() && boreale.providers.empty() && boreale.metrics.empty() && boreale.motion.empty());
    CHECK(boreale.colors.empty() && boreale.light.empty() && boreale.dark.empty() && boreale.unknown.empty());

    // Mosaïque is an appearance an app offers: Boréale's screens in tiles, never
    // chosen by itself
    Profile mosaique = registry.resolve("mosaique");
    CHECK(mosaique.name == "Mosaïque");
    CHECK(mosaique.components["home"] == "mosaic");
    CHECK(mosaique.components["picker"] == "side");
    CHECK(mosaique.components["focus"] == "ring-halo");
    CHECK(mosaique.unknown.empty());
    // Horizon too, on its own: Mosaïque may go without it
    Profile horizon = registry.resolve("horizon");
    CHECK(horizon.name == "Horizon");
    CHECK(horizon.inherit == "builtin:boreale");
    CHECK(horizon.components["home"] == "horizon");
    CHECK(horizon.unknown.empty());
    CHECK(chooseProfile(registry, "", "", "", nullptr) == "boreale");
}

static void test_builtin_switch()
{
    std::vector<std::string_view> texts = builtinProfileTexts();
    CHECK(!texts.empty());
    ProfileRegistry registry;
    for (std::string_view text : texts)
        CHECK(registry.addText(text).ok);
    const Profile* sw = registry.find("switch");
    CHECK(sw != nullptr);
    if (!sw)
        return;
    CHECK(sw->schema == PROFILE_SCHEMA);
    CHECK(sw->inherit == "builtin:aurore");
    CHECK(sw->components.at("sidebar") == "list");
    CHECK(sw->metrics.at("aurore/tab_frame/sidebar_width") == "410");
    CHECK(sw->unknown.empty());
}

int main()
{
    test_parse();
    test_absent_or_invalid();
    test_newer_schema_is_absent();
    test_colors();
    test_unknown_keys_kept();
    test_registry_and_inheritance();
    test_cycle_and_unknown_parent();
    test_neutral_not_replaced();
    test_choice_order();
    test_builtin_screens();
    test_builtin_switch();
    return CHECK_DONE("profile");
}
