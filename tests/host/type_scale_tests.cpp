// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/type_scale.hpp: reading a role (`size, line, weight`),
// what is refused, the metrics the roles set, and `[type]` in a profile file
// (read, inherited, a newer file's unknown roles kept apart).
#include <string>
#include "check.h"

#include <aurore/core/profile.hpp>
#include <aurore/core/type_scale.hpp>

using namespace aurore;
using type_scale::Role;

static void test_parse()
{
    auto full = type_scale::parse("14, 20, 600");
    CHECK(full.has_value());
    CHECK((*full == Role { 14, 20, 600 }));

    // The weight left out is 400, the line left out 1.4 times the size
    CHECK((*type_scale::parse("14, 20") == Role { 14, 20, 400 }));
    CHECK((*type_scale::parse("13") == Role { 13, 18, 400 }));
    CHECK((*type_scale::parse("  17 ,22,  650 ") == Role { 17, 22, 700 })); // rounded to the hundred
    CHECK((*type_scale::parse("12.5, 16.5, 100") == Role { 12.5f, 16.5f, 100 }));

    CHECK(!type_scale::parse(""));
    CHECK(!type_scale::parse("big"));
    CHECK(!type_scale::parse("14, , 400"));
    CHECK(!type_scale::parse("14, 20, bold"));
    CHECK(!type_scale::parse("14, 20, 400, 5"));
    CHECK(!type_scale::parse("3, 20, 400")); // too small
    CHECK(!type_scale::parse("300, 20, 400")); // too big
    CHECK(!type_scale::parse("14, 500, 400"));
    CHECK(!type_scale::parse("14, 20, 50"));
    CHECK(!type_scale::parse("14, 20, 1000"));
    CHECK(!type_scale::parse("nan, 20, 400"));
    CHECK(!type_scale::parse("14x"));
}

static void test_ratio_and_weight()
{
    CHECK(type_scale::clampWeight(400) == 400);
    CHECK(type_scale::clampWeight(449) == 400);
    CHECK(type_scale::clampWeight(450) == 500);
    CHECK(type_scale::clampWeight(-5) == 100);
    CHECK(type_scale::clampWeight(5000) == 900);
    CHECK(((Role { 14, 21, 400 }).lineRatio() == 1.5f));
    CHECK(((Role { 0, 21, 400 }).lineRatio() == 1.0f));
}

static void test_read()
{
    std::vector<std::string> rejected;
    auto roles = type_scale::read({ { "body", "14, 20" }, { "title", "28, 36, 600" }, { "ghost", "10, 12" }, { "caption", "tiny" } }, &rejected);
    CHECK(roles.size() == 2);
    CHECK(roles.count("body") == 1 && roles.count("title") == 1);
    CHECK(rejected.size() == 2); // an unknown role and a bad value, both named
    CHECK(type_scale::isRole("body_strong"));
    CHECK(!type_scale::isRole("ghost"));
    CHECK(!type_scale::isRole(""));
}

static void test_tracking()
{
    const auto entries = type_scale::parseTracking("16 400 0.5,  14\t500   0.1, 12.5 400 -0.2");
    CHECK(entries && entries->size() == 3);
    CHECK((entries->at(1) == type_scale::Tracking { 14, 500, 0.1f }));
    CHECK(type_scale::trackingOf(*entries, 16, 400) == 0.5f);
    CHECK(type_scale::trackingOf(*entries, 16, 500) == 0.0f); // of this weight only
    CHECK(type_scale::trackingOf(*entries, 15, 400) == 0.0f);
    CHECK(type_scale::trackingOf({}, 16, 400) == 0.0f);
    for (const char* bad : { "", "16", "16 400", "16 400 wide", "16 400 0.5 1", "16 400 0.5,", "2 400 0.5", "16 50 0.5", "16 400 11" })
        CHECK(!type_scale::parseTracking(bad));

    // Beside the roles in [type], and not one of them
    std::vector<std::string> rejected;
    CHECK(type_scale::read({ { "body", "16, 24" }, { "tracking", "16 400 0.5" } }, &rejected).size() == 1);
    CHECK(rejected.empty());
    type_scale::read({ { "tracking", "wide" } }, &rejected);
    CHECK(rejected.size() == 1);
}

static void test_derived()
{
    auto none = type_scale::derivedMetrics({});
    CHECK(none.empty());

    auto roles   = type_scale::read({ { "body", "14, 21, 400" }, { "label", "13, 18, 500" }, { "title", "28, 36, 600" } });
    auto derived = type_scale::derivedMetrics(roles);
    CHECK(derived.at("aurore/label/default_font_size") == 14);
    CHECK(derived.at("aurore/label/default_line_height") == 1.5f);
    CHECK(derived.at("aurore/sidebar/item_font_size") == 14);
    CHECK(derived.at("aurore/dropdown/listItemTextSize") == 14);
    CHECK(derived.at("aurore/button/text_size") == 13);
    CHECK(derived.at("aurore/header/font_size") == 13);
    CHECK(derived.at("aurore/applet_frame/header_title_font_size") == 28);

    // Only for the roles the profile has
    auto onlyTitle = type_scale::derivedMetrics(type_scale::read({ { "title", "20" } }));
    CHECK(onlyTitle.size() == 1);
}

static void test_neutral()
{
    for (std::string_view name : type_scale::ROLES)
    {
        Role role = type_scale::neutral(name);
        CHECK(role.size >= 4 && role.line >= role.size);
        CHECK(role.weight >= 100 && role.weight <= 900);
    }
    // Larger roles are not smaller
    CHECK(type_scale::neutral("title").size > type_scale::neutral("body").size);
    CHECK(type_scale::neutral("caption").size < type_scale::neutral("body").size);
}

static void test_profile_file()
{
    ProfileParse p = parseProfile(R"(schema = 1
[profile]
id = test
[type]
body = 14, 20, 400
title = 28, 36, 600
)");
    CHECK(p.ok);
    CHECK(p.profile.type.size() == 2);
    CHECK(p.profile.type.at("title") == "28, 36, 600");
    CHECK(p.profile.unknown.empty()); // [type] is not a section of a later version

    // Inheritance: the child's roles win, the parent's others stay
    ProfileRegistry registry;
    registry.addText(R"(schema = 1
[profile]
id = parent
[type]
body = 14, 20, 400
caption = 12, 16, 400
)");
    registry.addText(R"(schema = 1
[profile]
id = child
inherit = parent
[type]
body = 15, 21, 400
)");
    Profile child = registry.resolve("child");
    CHECK(child.type.at("body") == "15, 21, 400");
    CHECK(child.type.at("caption") == "12, 16, 400");
}

int main()
{
    test_parse();
    test_ratio_and_weight();
    test_read();
    test_tracking();
    test_derived();
    test_neutral();
    test_profile_file();
    return CHECK_DONE("type_scale");
}
