// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The `kde`, `android`, `ios` and `web` profiles (resources/profiles/*.theme,
// built into the library): each is registered, picks the forms the docs name,
// writes only metrics the core has, and draws the same screen and dialog every
// time (tests/references/profile_<id>_*.png).

#include <cmath>
#include <map>
#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/test/harness.hpp>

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

struct Expected
{
    std::string id;
    std::map<std::string, std::string> components;
    std::string font;
};

const std::vector<Expected>& expected()
{
    static const std::vector<Expected> table = {
        { "kde", { { "sidebar", "list" }, { "dialog", "center" }, { "toast", "bottom-right" }, { "button", "rect" }, { "focus", "ring-thin" }, { "page", "slide-fade" }, { "switch", "breeze" }, { "checkbox", "breeze" }, { "radio", "breeze" }, { "slider", "breeze" }, { "field", "breeze" }, { "progress", "breeze" }, { "segmented", "breeze" } }, "sans-serif" },
        { "android", { { "sidebar", "navigation-bar" }, { "dialog", "sheet" }, { "toast", "bottom-center" }, { "button", "pill" }, { "focus", "fill" }, { "page", "shift" }, { "switch", "material" }, { "checkbox", "material" }, { "radio", "material" }, { "slider", "material" }, { "field", "material" }, { "progress", "material" }, { "segmented", "material" } }, "roboto" },
        { "ios", { { "sidebar", "tab-bar-bottom" }, { "header", "large-title" }, { "dialog", "sheet" }, { "button", "pill" }, { "focus", "ring-thin" }, { "page", "parallax" }, { "switch", "uikit" }, { "checkbox", "uikit" }, { "radio", "uikit" }, { "slider", "uikit" }, { "field", "uikit" }, { "progress", "uikit" }, { "segmented", "uikit" } }, "system-ui" },
        { "web", {}, "inter" },
    };
    return table;
}

aurore::TabFrame* makeTabs()
{
    auto* tabs = new aurore::TabFrame();
    for (const char* name : { "Overview", "Network", "Storage", "About" })
        tabs->addTab(name, [name]
            {
            auto* box = new aurore::Box(aurore::Axis::COLUMN);
            box->setPadding(40);
            auto* label = new aurore::Label();
            label->setText(std::string(name) + " settings");
            box->addView(label);
            auto* button = new aurore::Button();
            button->setText("Apply");
            button->setWidth(260);
            box->addView(button);
            auto* second = new aurore::Button();
            second->setText("Reset");
            second->setWidth(260);
            box->addView(second);
            return box; });
    return tabs;
}

} // namespace

AURORE_TEST(profiles_are_built_in_with_their_forms)
{
    Harness harness;
    for (const Expected& want : expected())
    {
        const aurore::Profile* profile = aurore::Application::getProfiles().find(want.id);
        AURORE_CHECK(profile != nullptr);
        if (!profile)
            continue;
        AURORE_CHECK_EQ(profile->components.size(), want.components.size());
        for (const auto& [slot, variant] : want.components)
        {
            AURORE_CHECK(profile->components.count(slot) == 1);
            if (profile->components.count(slot))
                AURORE_CHECK_EQ(profile->components.at(slot), variant);
        }
        AURORE_CHECK(profile->providers.count("accent") == 1);
        AURORE_CHECK(profile->providers.count("font") == 1);
        if (profile->providers.count("font"))
            AURORE_CHECK_EQ(profile->providers.at("font").front(), want.font);
    }
}

AURORE_TEST(profiles_write_only_metrics_the_core_has)
{
    Harness harness;
    aurore::StyleValues* values = aurore::getStyle().getValues();
    for (const Expected& want : expected())
    {
        const aurore::Profile* profile = aurore::Application::getProfiles().find(want.id);
        AURORE_CHECK(profile != nullptr);
        if (!profile)
            continue;
        for (const auto& [name, text] : profile->metrics)
        {
            AURORE_CHECK(values->hasMetric(name));
            size_t used = 0;
            float value = std::stof(text, &used);
            AURORE_CHECK(used == text.size());
            AURORE_CHECK(!std::isnan(value));
        }
    }
}

AURORE_TEST(choosing_a_profile_picks_its_variants)
{
    Harness harness;
    for (const Expected& want : expected())
    {
        ForcedProfile forced(want.id);
        AURORE_CHECK_EQ(aurore::Application::getProfileId(), want.id);
        for (const char* slot : { "sidebar", "dialog", "toast", "button", "focus" })
        {
            auto it = want.components.find(slot);
            AURORE_CHECK_EQ(aurore::Application::getVariant(slot), it == want.components.end() ? std::string() : it->second);
        }
    }
    AURORE_CHECK_EQ(aurore::Application::getProfileId(), std::string("aurore"));
}

AURORE_TEST(web_profile_is_the_neutral_look)
{
    Harness harness;
    aurore::StyleValues* values    = aurore::getStyle().getValues();
    const aurore::Profile* profile = aurore::Application::getProfiles().find("web");
    AURORE_CHECK(profile != nullptr);
    if (!profile)
        return;
    AURORE_CHECK(profile->metrics.empty());
    float before = values->getRawMetric("aurore/button/corner_radius");
    ForcedProfile forced("web");
    AURORE_CHECK(std::fabs(values->getRawMetric("aurore/button/corner_radius") - before) < 0.0001f);
}

namespace
{

// One test per picture: a Harness is made and unmade for each
void drawScreen(const std::string& id)
{
    Harness h;
    ForcedProfile forced(id);
    h.push(new aurore::Activity(makeTabs()));
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_" + id + "_screen"));
}

void drawDialog(const std::string& id)
{
    Harness h;
    ForcedProfile forced(id);
    h.push(new aurore::Activity(makeTabs()));
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->addButton("Delete", [] {});
    dialog->open();
    h.settle();
    AURORE_CHECK(h.matchesReference("profile_" + id + "_dialog"));
}

} // namespace

AURORE_TEST(kde_draws_its_screen) { drawScreen("kde"); }
AURORE_TEST(kde_draws_its_dialog) { drawDialog("kde"); }
AURORE_TEST(android_draws_its_screen) { drawScreen("android"); }
AURORE_TEST(android_draws_its_dialog) { drawDialog("android"); }
AURORE_TEST(ios_draws_its_screen) { drawScreen("ios"); }
AURORE_TEST(ios_draws_its_dialog) { drawDialog("ios"); }
AURORE_TEST(web_draws_its_screen) { drawScreen("web"); }
AURORE_TEST(web_draws_its_dialog) { drawDialog("web"); }

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
