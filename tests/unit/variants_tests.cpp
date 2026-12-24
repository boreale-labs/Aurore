// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The profile's component variants (docs/profiles.md): sidebar (list, rail,
// tabbar), dialog (center, sheet, sheet-top, fluent, adwaita, breeze), toast (top-right, bottom-center,
// bottom-right), button (rect, pill), focus (ring, ring-thin, ring-double,
// ring-inset, frame, fill, hover),
// switch, checkbox, radio, slider, field, progress and segmented (a platform's
// own controls).
// Each is picked by a registered profile; an unknown variant, or none, is the
// core's own look. They are added to `boreale`, whose screens Cadran dresses (an
// AppletFrame with a header), so these tests draw the core's views bare.

#include <cmath>
#include <string>
#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/views/edit_text_dialog.hpp>

using aurore::test::Harness;

namespace
{

// A profile that picks one variant for one slot
void useVariant(const std::string& slot, const std::string& variant)
{
    aurore::Application::registerProfile("schema = 1\ninherit = builtin:boreale\n[profile]\nid = t-" + slot + "-" + variant + "\n[components]\n" + slot + " = " + variant + "\n");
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
    // A goes under the tabs, into the content
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(dynamic_cast<aurore::Button*>(h.focus()) != nullptr);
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

static bool near(float is, float wanted)
{
    return std::abs(is - wanted) <= 1.0f;
}

// A platform's own dialog: its card fits its text and its buttons, in the
// platform's limits, and the buttons are where the platform puts them
static aurore::Dialog* ask(Harness& h, const std::string& variant, const std::vector<std::string>& buttons,
    const std::string& text = "It will be removed from this console. This cannot be undone.")
{
    useVariant("dialog", variant);
    auto* dialog = new aurore::Dialog("Delete the save?", text);
    for (const std::string& button : buttons)
        dialog->addButton(button, [] {});
    dialog->open();
    h.settle();
    return dialog;
}

AURORE_TEST(dialog_fluent_shares_the_width_and_ends_with_cancel)
{
    Harness h;
    auto* dialog = ask(h, "fluent", { "Cancel", "Delete" });
    auto* card   = dialog->getView("aurore/dialog/applet");
    auto* cancel = dialog->getView("aurore/dialog/button1");
    auto* remove = dialog->getView("aurore/dialog/button2");
    AURORE_CHECK(card->getWidth() >= 320.0f && card->getWidth() <= 548.0f);
    AURORE_CHECK(near(remove->getX(), card->getX() + 25.0f));
    AURORE_CHECK(near(cancel->getX(), remove->getX() + remove->getWidth() + 8.0f));
    AURORE_CHECK(near(cancel->getWidth(), remove->getWidth()));
    AURORE_CHECK_EQ(cancel->getHeight(), 32.0f);
    // The focus stays on the first button added, and goes along the row
    AURORE_CHECK(h.focus() == cancel);
    h.tap(aurore::BUTTON_LEFT);
    AURORE_CHECK(h.focus() == remove);
    AURORE_CHECK(h.matchesReference("variants_dialog_fluent"));
    resetProfile();
}

AURORE_TEST(dialog_fluent_puts_a_button_alone_in_the_second_half)
{
    Harness h;
    auto* dialog = ask(h, "fluent", { "OK" }, "Done.");
    auto* card   = dialog->getView("aurore/dialog/applet");
    auto* ok     = dialog->getView("aurore/dialog/button1");
    AURORE_CHECK_EQ(card->getWidth(), 320.0f);
    AURORE_CHECK(near(ok->getX(), card->getX() + card->getWidth() / 2 + 4.0f));
    AURORE_CHECK(near(ok->getX() + ok->getWidth(), card->getX() + card->getWidth() - 25.0f));
    resetProfile();
}

AURORE_TEST(dialog_adwaita_stacks_the_buttons_that_do_not_fit)
{
    Harness h;
    auto* two    = ask(h, "adwaita", { "Cancel", "Delete" });
    auto* card   = two->getView("aurore/dialog/applet");
    auto* cancel = two->getView("aurore/dialog/button1");
    auto* remove = two->getView("aurore/dialog/button2");
    AURORE_CHECK(card->getWidth() >= 300.0f && card->getWidth() <= 372.0f);
    AURORE_CHECK_EQ(cancel->getY(), remove->getY());
    AURORE_CHECK(near(remove->getX(), cancel->getX() + cancel->getWidth() + 12.0f));
    AURORE_CHECK(h.matchesReference("variants_dialog_adwaita"));

    // One above another, the last answer on top and Cancel at the bottom
    auto* three = ask(h, "adwaita", { "Cancel", "Keep a copy", "Delete" });
    cancel      = three->getView("aurore/dialog/button1");
    auto* keep  = three->getView("aurore/dialog/button2");
    remove      = three->getView("aurore/dialog/button3");
    AURORE_CHECK(near(keep->getY(), remove->getY() + 56.0f));
    AURORE_CHECK(near(cancel->getY(), keep->getY() + 56.0f));
    AURORE_CHECK_EQ(cancel->getX(), remove->getX());
    AURORE_CHECK(h.focus() == cancel);
    h.tap(aurore::BUTTON_UP);
    AURORE_CHECK(h.focus() == keep);
    resetProfile();
}

AURORE_TEST(dialog_breeze_aligns_its_buttons_at_the_end)
{
    Harness h;
    auto* dialog = ask(h, "breeze", { "Cancel", "Delete" });
    auto* card   = dialog->getView("aurore/dialog/applet");
    auto* cancel = dialog->getView("aurore/dialog/button1");
    auto* remove = dialog->getView("aurore/dialog/button2");
    AURORE_CHECK_EQ(cancel->getWidth(), 84.0f);
    AURORE_CHECK(near(cancel->getX() + cancel->getWidth(), card->getX() + card->getWidth() - 9.0f));
    AURORE_CHECK(near(remove->getX() + remove->getWidth(), cancel->getX() - 6.0f));
    AURORE_CHECK(h.matchesReference("variants_dialog_breeze"));
    resetProfile();
}

AURORE_TEST(dialog_native_follows_its_text_and_keeps_wide_what_is_not_text)
{
    Harness h;
    useVariant("dialog", "fluent");
    auto* dialog = new aurore::Dialog("Short.");
    dialog->addButton("OK", [] {});
    dialog->open();
    h.settle();
    auto* card = dialog->getView("aurore/dialog/applet");
    AURORE_CHECK_EQ(card->getWidth(), 320.0f);
    dialog->setText("A much longer text, that asks for a good deal more than the narrowest card can hold on a single line of it.");
    h.settle();
    AURORE_CHECK_EQ(card->getWidth(), 548.0f);

    auto* own = new aurore::Dialog(new aurore::Box());
    own->open();
    h.settle();
    AURORE_CHECK_EQ(own->getView("aurore/dialog/applet")->getWidth(), 720.0f);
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
    for (const char* variant : { "ring", "ring-thin", "ring-double", "ring-inset", "ring-halo", "frame", "fill", "hover" })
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

// The default look, named: no variant and the variant that is the default (a toast's, under
// Cadran's sizes, is the foot of the screen) draw the same pictures (and are the "before" of the others)
AURORE_TEST(default_look_is_the_same_with_or_without_the_default_names)
{
    for (const char* named : { "", "core" })
    {
        Harness h;
        if (*named)
        {
            aurore::Application::registerProfile(std::string("schema = 1\ninherit = builtin:boreale\n[profile]\nid = t-core\n[components]\n")
                + "sidebar = list\ndialog = center\ntoast = bottom-center\nbutton = rect\nfocus = ring\n");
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

namespace
{

const char* const KITS[] = { "fluent", "appkit", "uikit", "material", "adwaita", "breeze" };

// The controls of one platform
void useKit(const std::string& kit)
{
    std::string slots;
    for (const char* slot : { "switch", "checkbox", "radio", "slider", "field", "progress", "segmented" })
        slots += std::string(slot) + " = " + kit + "\n";
    aurore::Application::registerProfile("schema = 1\ninherit = builtin:boreale\n[profile]\nid = t-kit-" + kit + "\n[components]\n" + slots);
    aurore::Application::forceProfile("t-kit-" + kit);
    aurore::Application::refreshProfile();
}

struct Controls
{
    aurore::Box* box           = new aurore::Box(aurore::Axis::COLUMN);
    aurore::BooleanCell* off   = new aurore::BooleanCell();
    aurore::BooleanCell* on    = new aurore::BooleanCell();
    aurore::BooleanCell* check = new aurore::BooleanCell();
    aurore::RadioCell* one     = new aurore::RadioCell();
    aurore::RadioCell* other   = new aurore::RadioCell();
    aurore::SliderCell* slider = new aurore::SliderCell();

    Controls()
    {
        off->init("Off", false, [](bool) {});
        on->init("On", true, [](bool) {});
        check->setControl(aurore::BooleanControl::CHECKBOX);
        check->init("Checked", true, [](bool) {});
        one->title->setText("Chosen");
        one->setSelected(true);
        other->title->setText("Not chosen");
        slider->init("Slider", 0.4f, [](float) {});
        box->setPadding(40);
        for (aurore::View* view : std::initializer_list<aurore::View*> { off, on, check, one, other, slider })
            box->addView(view);
    }
};

} // namespace

AURORE_TEST(controls_of_each_platform)
{
    for (const char* kit : KITS)
    {
        Harness h;
        useKit(kit);
        const aurore::ControlKit which = aurore::parseControlKit(kit);
        Controls c;
        h.push(new aurore::Activity(c.box));
        h.settle();
        AURORE_CHECK(c.off->getMark() && c.on->getMark() && c.check->getMark());
        AURORE_CHECK_EQ(c.on->getMark()->getWidth(), aurore::switchSpec(which).width);
        AURORE_CHECK(c.on->detail->getVisibility() == aurore::Visibility::GONE);
        // A check box comes first on its line, a switch last
        const bool leading = aurore::checkBoxSpec(which).leading;
        AURORE_CHECK((c.check->getMark()->getX() < c.check->title->getX()) == leading);
        AURORE_CHECK(c.on->getMark()->getX() > c.on->title->getX());
        AURORE_CHECK_EQ(c.slider->slider->getDefaultFocus()->getWidth(), aurore::sliderSpec(which).thumbWidth);
        AURORE_CHECK(h.matchesReference(std::string("variants_controls_") + kit));
        resetProfile();
    }
}

AURORE_TEST(control_marks_follow_their_cell)
{
    Harness h;
    useKit("fluent");
    Controls c;
    h.push(new aurore::Activity(c.box));
    h.settle();
    aurore::Application::giveFocus(c.off);
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(c.off->isOn() && c.off->getMark()->isOn());
    // Moving, then at rest
    aurore::test::Image moving = h.screenshot();
    h.settle();
    AURORE_CHECK(aurore::test::compareImages(h.screenshot(), moving).differingPixels > 0);
    // The words again on demand: they say the state the mark had
    c.off->setControl(aurore::BooleanControl::TEXT);
    AURORE_CHECK(!c.off->getMark());
    AURORE_CHECK(c.off->detail->getVisibility() == aurore::Visibility::VISIBLE);
    c.off->setControl(aurore::BooleanControl::CHECKBOX);
    AURORE_CHECK(c.off->getMark() && c.off->getMark()->isOn());
    resetProfile();
}

AURORE_TEST(control_marks_do_not_move_with_reduced_motion)
{
    Harness h;
    useKit("material");
    aurore::Application::setReduceMotion(true);
    Controls c;
    h.push(new aurore::Activity(c.box));
    h.settle();
    aurore::setHighlightAnimationStill(true);
    c.on->setOn(false);
    h.step(2);
    aurore::test::Image first = h.screenshot();
    h.step(30);
    AURORE_CHECK_EQ(aurore::test::compareImages(h.screenshot(), first).differingPixels, 0);
    aurore::Application::setReduceMotion(false);
    resetProfile();
}

AURORE_TEST(unknown_control_is_the_core_look)
{
    Harness h;
    useKit("later");
    Controls c;
    AURORE_CHECK(!c.on->getMark() && !c.check->getMark());
    AURORE_CHECK(c.on->detail->getVisibility() == aurore::Visibility::VISIBLE);
    AURORE_CHECK(c.other->checkbox->getVisibility() == aurore::Visibility::GONE);
    AURORE_CHECK(c.slider->slider->getKit() == aurore::ControlKit::NONE);
    h.push(new aurore::Activity(c.box));
    h.settle();
    resetProfile();
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}

namespace
{

// The field of a row and of the dialog, the bars, the spinner and the segments
struct Inputs
{
    aurore::Box* box                   = new aurore::Box(aurore::Axis::COLUMN);
    aurore::InputCell* field           = new aurore::InputCell();
    aurore::ProgressBar* bar           = new aurore::ProgressBar();
    aurore::ProgressBar* busy          = new aurore::ProgressBar();
    aurore::ProgressSpinner* spinner   = new aurore::ProgressSpinner();
    aurore::SegmentedControl* segments = new aurore::SegmentedControl();

    Inputs()
    {
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::STRETCH);
        field->init("Name", "Paper Kingdom");
        bar->setValue(0.4f);
        busy->setIndeterminate(true);
        spinner->setDimensions(48, 48);
        segments->setAlignSelf(aurore::AlignSelf::FLEX_START);
        segments->setSegments({ "Day", "Week", "Month" });
        for (aurore::View* view : std::initializer_list<aurore::View*> { bar, busy, spinner, segments })
            view->setMarginTop(30);
        for (aurore::View* view : std::initializer_list<aurore::View*> { field, bar, busy, spinner, segments })
            box->addView(view);
    }
};

} // namespace

AURORE_TEST(fields_progress_and_segments_of_each_platform)
{
    for (const char* kit : KITS)
    {
        Harness h;
        useKit(kit);
        const aurore::ControlKit which = aurore::parseControlKit(kit);
        Inputs c;
        h.push(new aurore::Activity(c.box));
        h.step(1);
        h.advance(400);
        AURORE_CHECK((c.field->getField() != nullptr) == aurore::fieldSpec(which).inRow);
        if (c.field->getField())
            AURORE_CHECK_EQ(c.field->getField()->getHeight(), aurore::fieldSpec(which).height);
        AURORE_CHECK_EQ(c.bar->getHeight(), aurore::progressBarSpec(which).height);
        AURORE_CHECK_EQ(c.segments->getHeight(), aurore::segmentedSpec(which).height);
        AURORE_CHECK(c.spinner->getControlKit() == which);
        AURORE_CHECK_EQ(c.field->getAccessibilityValue(), std::string("Paper Kingdom"));
        AURORE_CHECK(h.matchesReference(std::string("variants_inputs_") + kit));
        // What spins and what goes on keep moving
        aurore::test::Image before = h.screenshot();
        h.advance(230);
        AURORE_CHECK(aurore::test::compareImages(h.screenshot(), before).differingPixels > 0);
        resetProfile();
    }
}

AURORE_TEST(field_put_back_as_text)
{
    Harness h;
    Inputs plain;
    h.push(new aurore::Activity(plain.box));
    h.settle();
    AURORE_CHECK(!plain.field->getField());
    const aurore::Rect want = plain.field->detail->getFrame();

    useKit("adwaita");
    auto* cell = new aurore::InputCell();
    resetProfile();
    cell->init("Name", "Paper Kingdom");
    AURORE_CHECK(cell->getField() && cell->detail->getParent() == cell->getField());
    cell->setFieldShown(false);
    AURORE_CHECK(!cell->getField() && cell->detail->getParent() == cell);
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setPadding(40);
    box->addView(cell);
    h.push(new aurore::Activity(box));
    h.settle();
    AURORE_CHECK(cell->detail->getFrame() == want);
}

AURORE_TEST(segments_are_selected_by_the_user)
{
    for (const char* kit : { "", "uikit", "material" })
    {
        Harness h;
        if (*kit)
            useKit(kit);
        auto* control = new aurore::SegmentedControl();
        control->setSegments({ "Day", "Week", "Month" });
        std::vector<size_t> fired;
        control->getSelectedEvent()->subscribe([&fired](size_t index)
            { fired.push_back(index); });
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setPadding(40);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        box->addView(control);
        h.push(new aurore::Activity(box));
        h.settle();
        // The same width for each
        AURORE_CHECK_EQ(control->getSegment(0)->getWidth(), control->getSegment(2)->getWidth());

        // Moving the focus selects nothing, A does
        aurore::Application::giveFocus(control->getSegment(0));
        h.tap(aurore::BUTTON_NAV_RIGHT);
        AURORE_CHECK(aurore::Application::getCurrentFocus() == control->getSegment(1));
        AURORE_CHECK_EQ(control->getSelected(), 0);
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK_EQ(control->getSelected(), 1);
        AURORE_CHECK(fired == std::vector<size_t> { 1 });
        AURORE_CHECK(control->getSegment(1)->isAccessibilitySelected() && !control->getSegment(0)->isAccessibilitySelected());
        // Again: nothing new; by the app: no event; out of range: ignored
        h.tap(aurore::BUTTON_A);
        control->setSelected(2);
        control->setSelected(7);
        h.settle();
        AURORE_CHECK_EQ(control->getSelected(), 2);
        AURORE_CHECK(fired == std::vector<size_t> { 1 });
        AURORE_CHECK(control->getDefaultFocus() == control->getSegment(2));
        resetProfile();
    }
}

AURORE_TEST(progress_and_segments_in_xml)
{
    Harness h;
    auto* box = dynamic_cast<aurore::Box*>(aurore::View::createFromXMLString(
        "<aurore:Box axis=\"column\"><aurore:ProgressBar id=\"bar\" value=\"1.5\"/><aurore:ProgressBar id=\"busy\" indeterminate=\"true\"/>"
        "<aurore:SegmentedControl id=\"segments\" selected=\"1\"><aurore:Segment label=\"One\"/><aurore:Segment label=\"Two\"/></aurore:SegmentedControl></aurore:Box>"));
    h.push(new aurore::Activity(box));
    h.settle();
    auto* bar      = dynamic_cast<aurore::ProgressBar*>(box->getView("bar"));
    auto* busy     = dynamic_cast<aurore::ProgressBar*>(box->getView("busy"));
    auto* segments = dynamic_cast<aurore::SegmentedControl*>(box->getView("segments"));
    AURORE_CHECK(bar && bar->getValue() == 1.0f);
    AURORE_CHECK_EQ(bar->getAccessibilityValue(), aurore::accessibilityPercent(1));
    AURORE_CHECK(busy && busy->isIndeterminate() && busy->getAccessibilityValue().empty());
    AURORE_CHECK(segments && segments->getSegmentCount() == 2 && segments->getSelected() == 1);
}

AURORE_TEST(edited_text_is_selected_whole)
{
    for (const char* kit : { "", "fluent" })
    {
        Harness h;
        if (*kit)
            useKit(kit);
        auto* dialog = new aurore::EditTextDialog();
        auto* mark   = new aurore::Box(); // Cadran leaves it alone
        mark->setId("cadran_dialog");
        mark->setVisibility(aurore::Visibility::GONE);
        dialog->addView(mark);
        dialog->selectAll(); // nothing yet
        AURORE_CHECK(!dialog->isAllSelected());
        dialog->setText("Paper Kingdom");
        dialog->setCursor(std::to_underlying(aurore::CursorPosition::END));
        h.push(new aurore::Activity(dialog));
        h.settle();
        AURORE_CHECK((dialog->getField() != nullptr) == (*kit != 0));
        aurore::test::Image before = h.screenshot();
        dialog->selectAll();
        AURORE_CHECK(dialog->isAllSelected());
        h.step(1);
        AURORE_CHECK(aurore::test::compareImages(h.screenshot(), before).differingPixels > 500);
        // Taken once, by the key that replaces it
        AURORE_CHECK(dialog->takeSelection() && !dialog->takeSelection() && !dialog->isAllSelected());
        dialog->selectAll();
        dialog->setText("");
        AURORE_CHECK(!dialog->isAllSelected());
        resetProfile();
    }
}

AURORE_TEST(menu_corners_follow_the_profile)
{
    for (const auto& [profile, corner] : { std::pair { "windows", 8.0f }, { "android", 4.0f }, { "aurore", 16.0f } })
    {
        Harness h;
        aurore::Application::forceProfile(profile);
        aurore::Application::refreshProfile();
        AURORE_CHECK_EQ(aurore::Application::getStyle()["aurore/menu/corner_radius"], corner);
        resetProfile();
    }
}
