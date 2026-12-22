// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `switch` profile (resources/profiles/switch.theme, built into the
// library): choosing it changes no metric of the core, and the layers of the
// style stack in the order the docs say (table, profile, app, theme file).

#include <aurore.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/test/harness.hpp>

#include <cmath>
#include <map>
#include <string>

using aurore::test::Harness;

namespace
{

struct ForcedProfile
{
    explicit ForcedProfile(const std::string& id)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~ForcedProfile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

bool near(float a, float b)
{
    return std::fabs(a - b) < 0.0001f;
}

} // namespace

AURORE_TEST(switch_profile_is_built_in_and_picked_by_id)
{
    Harness harness;
    const aurore::Profile* profile = aurore::Application::getProfiles().find("switch");
    AURORE_CHECK(profile != nullptr);
    AURORE_CHECK_EQ(profile->components.at("sidebar"), std::string("list"));
    AURORE_CHECK_EQ(profile->components.at("focus"), std::string("ring"));
    AURORE_CHECK_EQ(profile->components.at("hints"), std::string("footer"));
    AURORE_CHECK(profile->metrics.size() > 80);
    {
        ForcedProfile forced("switch");
        AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("switch"));
    }
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("boreale"));
}

AURORE_TEST(switch_profile_changes_no_metric)
{
    Harness harness;
    aurore::StyleValues* values    = aurore::getStyle().getValues();
    const aurore::Profile* profile = aurore::Application::getProfiles().find("switch");
    AURORE_CHECK(profile != nullptr);
    if (!profile)
        return;

    // The core's own look: the default profile puts Cadran's sizes over it
    ForcedProfile neutral("aurore");
    std::map<std::string, float> before;
    for (const auto& [name, text] : profile->metrics)
    {
        // Every key of the file is a metric the core has, so the file is the table
        AURORE_CHECK(values->hasMetric(name));
        before[name] = values->getRawMetric(name);
    }
    ForcedProfile forced("switch");
    for (const auto& [name, was] : before)
        AURORE_CHECK(near(values->getRawMetric(name), was));
}

AURORE_TEST(profile_metrics_sit_between_the_table_and_the_code)
{
    Harness harness;
    aurore::StyleValues* values = aurore::getStyle().getValues();
    aurore::Application::registerProfile("[profile]\nid = wide\n[metrics]\naurore/highlight/stroke_width = 7\naurore/sidebar/item_height = 90\n");
    float table = values->getRawMetric("aurore/highlight/stroke_width");
    {
        ForcedProfile forced("wide");
        AURORE_CHECK(near(values->getRawMetric("aurore/highlight/stroke_width"), 7));
        // what the code or the app adds on purpose wins over the profile
        values->addMetric("aurore/sidebar/item_height", 55);
        AURORE_CHECK(near(values->getRawMetric("aurore/sidebar/item_height"), 55));
        // and so does a theme file's [metrics]
        values->setOverlay({ { "aurore/highlight/stroke_width", 3 } });
        AURORE_CHECK(near(values->getRawMetric("aurore/highlight/stroke_width"), 3));
        values->setOverlay({});
        AURORE_CHECK(near(values->getRawMetric("aurore/highlight/stroke_width"), 7));
    }
    AURORE_CHECK(near(values->getRawMetric("aurore/highlight/stroke_width"), table));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
