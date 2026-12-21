// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The profile's component variants (docs/profiles.md): sidebar (list, rail,
// tabbar), dialog (center, sheet, sheet-top), toast (top-right, bottom-center,
// bottom-right), button (rect, pill), focus (ring, ring-thin, fill, hover).
// Each is picked by a registered profile; an unknown variant, or none, is the
// core's own look. The screens Cadran dresses (an AppletFrame with a header)
// keep Cadran's own look for now, so these tests draw the core's views bare.

#include <string>
#include <aurore.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

// A profile that picks one variant for one slot
void useVariant(const std::string& slot, const std::string& variant)
{
    aurore::Application::registerProfile("schema = 1\n[profile]\nid = t-" + slot + "-" + variant + "\n[components]\n" + slot + " = " + variant + "\n");
    aurore::Application::forceProfile("t-" + slot + "-" + variant);
    aurore::Application::refreshProfile();
}

void resetProfile()
{
    aurore::Application::forceProfile("");
    aurore::Application::refreshProfile();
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
            return box; });
    return tabs;
}

} // namespace

AURORE_TEST(no_variant_is_the_core_look)
{
    Harness h;
    AURORE_CHECK(aurore::Application::getVariant("sidebar").empty());
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    AURORE_CHECK_EQ(tabs->getView("aurore/tab_frame/sidebar")->getWidth(), aurore::Application::getStyle()["aurore/tab_frame/sidebar_width"]);
}

AURORE_TEST(sidebar_rail_is_narrow)
{
    Harness h;
    useVariant("sidebar", "rail");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    auto* sidebar = tabs->getView("aurore/tab_frame/sidebar");
    AURORE_CHECK_EQ(sidebar->getWidth(), 120.0f);
    AURORE_CHECK(h.matchesReference("variants_sidebar_rail"));
    resetProfile();
}

AURORE_TEST(sidebar_tabbar_is_a_row_on_top)
{
    Harness h;
    useVariant("sidebar", "tabbar");
    auto* tabs = makeTabs();
    h.push(new aurore::Activity(tabs));
    h.settle();
    auto* sidebar = tabs->getView("aurore/tab_frame/sidebar");
    AURORE_CHECK_EQ(sidebar->getHeight(), 64.0f);
    AURORE_CHECK(sidebar->getWidth() > 600.0f);
    AURORE_CHECK_EQ(sidebar->getY(), tabs->getY());
    // Left and right move between tabs, as up and down in the list
    aurore::View* first = h.focus();
    h.tap(aurore::BUTTON_RIGHT);
    AURORE_CHECK(h.focus() != first);
    AURORE_CHECK(h.matchesReference("variants_sidebar_tabbar"));
    resetProfile();
}

AURORE_TEST(dialog_sheet_top_hangs_from_the_top)
{
    Harness h;
    useVariant("dialog", "sheet-top");
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->addButton("Delete", [] {});
    dialog->open();
    h.settle();
    auto* applet = dialog->getView("aurore/dialog/applet");
    AURORE_CHECK(applet->getY() <= dialog->getY() + 1.0f);
    AURORE_CHECK(applet->getWidth() < dialog->getWidth() - 1.0f);
    AURORE_CHECK(h.matchesReference("variants_dialog_sheet_top"));
    resetProfile();
}

AURORE_TEST(dialog_sheet_sits_at_the_bottom)
{
    Harness h;
    useVariant("dialog", "sheet");
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->addButton("Delete", [] {});
    dialog->open();
    h.settle();
    auto* applet = dialog->getView("aurore/dialog/applet");
    AURORE_CHECK(applet->getY() + applet->getHeight() >= dialog->getY() + dialog->getHeight() - 1.0f);
    AURORE_CHECK(applet->getWidth() >= dialog->getWidth() - 1.0f);
    AURORE_CHECK(h.matchesReference("variants_dialog_sheet"));
    resetProfile();
}

AURORE_TEST(dialog_center_is_unchanged)
{
    Harness h;
    useVariant("dialog", "center");
    auto* dialog = new aurore::Dialog("Delete this profile?");
    dialog->addButton("Cancel", [] {});
    dialog->open();
    h.settle();
    auto* applet = dialog->getView("aurore/dialog/applet");
    AURORE_CHECK(applet->getY() + applet->getHeight() < dialog->getY() + dialog->getHeight() - 50.0f);
    resetProfile();
}

AURORE_TEST(toast_bottom_center_stacks_from_the_bottom)
{
    Harness h;
    useVariant("toast", "bottom-center");
    h.push(new aurore::Activity(new aurore::Box()));
    h.settle();
    aurore::Application::notify("Profile saved");
    aurore::Application::notify("Backup done");
    h.step(20);
    AURORE_CHECK(h.matchesReference("variants_toast_bottom_center"));
    resetProfile();
}

AURORE_TEST(button_pill_rounds_fully)
{
    Harness h;
    useVariant("button", "pill");
    auto* button = new aurore::Button();
    button->setText("Apply");
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setPadding(60);
    button->setWidth(220);
    box->addView(button);
    h.push(new aurore::Activity(box));
    h.settle();
    AURORE_CHECK(button->getCornerRadius() >= button->getHeight() / 2);
    AURORE_CHECK(h.matchesReference("variants_button_pill"));
    resetProfile();
}

AURORE_TEST(focus_variants_draw_differently)
{
    for (const char* variant : { "ring", "ring-thin", "fill", "hover" })
    {
        Harness h;
        useVariant("focus", variant);
        auto* a = new aurore::Button();
        a->setText("Apply");
        auto* b = new aurore::Button();
        b->setText("Cancel");
        b->setMarginTop(20);
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setPadding(60);
        box->addView(a);
        box->addView(b);
        h.push(new aurore::Activity(box));
        h.settle();
        h.step(30);
        AURORE_CHECK(h.matchesReference(std::string("variants_focus_") + variant));
        resetProfile();
    }
}

// The core's own look, named: no variant and the variant that is the default
// draw the same pictures (and are the "before" of the others)
AURORE_TEST(default_look_is_the_same_with_or_without_the_default_names)
{
    for (const char* named : { "", "core" })
    {
        Harness h;
        if (*named)
        {
            aurore::Application::registerProfile(std::string("schema = 1\n[profile]\nid = t-core\n[components]\n")
                + "sidebar = list\ndialog = center\ntoast = top-right\nbutton = rect\nfocus = ring\n");
            aurore::Application::forceProfile("t-core");
            aurore::Application::refreshProfile();
        }
        auto* tabs = makeTabs();
        h.push(new aurore::Activity(tabs));
        h.settle();
        aurore::Application::notify("Profile saved");
        h.step(20);
        AURORE_CHECK(h.matchesReference("variants_default_sidebar_toast"));
        auto* dialog = new aurore::Dialog("Delete this profile?");
        dialog->addButton("Cancel", [] {});
        dialog->addButton("Delete", [] {});
        dialog->open();
        h.settle();
        AURORE_CHECK(h.matchesReference("variants_default_dialog"));
        resetProfile();
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
