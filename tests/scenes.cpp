// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// aurore-scenes: the reference scenes of the pixel bench (docs/reference-bench.md),
// drawn offscreen, without a window, on a clock that is driven by hand.
//
//   aurore-scenes --list
//   aurore-scenes [--profile <id>] [--theme dark|light] [--scale 1|2] [--accent rrggbb]
//                 [--window WxH] [--system-fonts] [-o folder] [scene...]
//   aurore-scenes --film <scene> [--profile <id>] [--theme ...] [--scale ...]
//                 [--frames N] [--step-ms 16.667] [-o folder]
//
// A still: `<folder>/<profile>/<theme>-<scale>x/<scene>.png` and `<scene>.json`
// (`schema` 1: the frame of each view of the scene that has an id, in logical
// pixels, for the T0 level of tools/refcompare). A film: `<scene>.film/NNNN.png`
// and `trace.json` (`schema` 1): at each step of the clock, the frame, the alpha
// and the scale of the tracked views, to compare animation curves with the
// system's own (tools/refcompare curves).
//
// The scenes are the same on every profile: the profile (`--profile`) and the
// theme change how they look, nothing else. The window is 800x480 logical
// pixels; `--scale 2` draws it on 1600x960 (a 200 % screen). `--window 402x700`
// takes another size, a phone's held upright (the bars at the bottom).

#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/cadran/view/tab_badge.hpp>
#include <aurore/cadran/view/tool_chip.hpp>
#include <aurore/core/icon_provider.hpp>
#include <aurore/core/icon_theme.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>
#include <aurore/views/theme_icon.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

using aurore::test::Harness;

namespace
{

// The dialog of the scene being drawn: it lives on a layer above the activity,
// so Harness::find() does not reach it (nullptr outside a dialog scene)
aurore::Dialog* sceneDialog = nullptr;

// A list longer than the page, for the scrolling scenes
std::string scrollBody()
{
    static const char* titles[] = { "Aurora Drift", "Paper Kingdom", "Night Courier", "Moss and Stone", "Tiny Harbour", "Copper Line",
        "The Quiet Orbit", "Lantern Road", "Salt and Sails", "Cloud Orchard" };
    std::string rows;
    for (int i = 0; i < 24; i++)
        rows += "<aurore:DetailCell id=\"row_" + std::to_string(i) + "\" title=\"" + titles[i % 10] + (i < 10 ? "" : (i < 20 ? " II" : " III")) + "\"/>";
    return "<aurore:ScrollingFrame id=\"list\" width=\"auto\" height=\"auto\" grow=\"1\" backgroundColor=\"@theme/aurore/background\">"
           "<aurore:Box id=\"rows\" width=\"auto\" height=\"auto\" axis=\"column\" paddingLeft=\"32\" paddingRight=\"32\">"
        + rows + "</aurore:Box></aurore:ScrollingFrame>";
}

// Where the scenes' list starts, and a finger or the wheel on it
void scrollTo(Harness& h, float offset)
{
    if (auto* list = dynamic_cast<aurore::ScrollingFrame*>(h.find("list")))
        list->setContentOffsetY(offset, false);
    h.step(1);
}

void dragList(Harness& h, float from, float to, int steps)
{
    h.touchDown(400, from);
    h.step(1);
    for (int i = 1; i <= steps; i++)
    {
        h.touchMove(400, from + (to - from) * i / steps);
        h.step(1);
    }
}

// A view of the scene by its id: the activity's, else the open dialog's
aurore::View* findSceneView(Harness& h, const std::string& id)
{
    if (aurore::View* view = h.find(id))
        return view;
    // The page under the one on top, during a transition
    for (aurore::Activity* activity : aurore::Application::getActivitiesStack())
    {
        if (aurore::View* view = activity->getView(id))
            return view;
        // Only while it is on the stack: once closed, the dialog is destroyed
        if (sceneDialog && activity->getContentView() == sceneDialog)
            return sceneDialog->getView(id);
    }
    return nullptr;
}

// The line of the `text` scene
constexpr const char* TEXT_LINE = "Quiet harbour, 1984: Wavy Type";

struct Scene
{
    std::string name;
    std::string xml; // the content, a column on the page's background
    std::vector<std::string> ids; // views whose frame is written (T0) and traced (film)
    std::function<void(Harness&)> setup; // after the first frame (cells initialised, a state set)
    std::function<void(Harness&)> trigger; // film only: starts the motion; the film steps from here
    bool moving = false; // a still taken as `setup` leaves it, without waiting for it to settle
};

constexpr int BASE_WIDTH  = 800;
constexpr int BASE_HEIGHT = 480; // --window changes both

void focus(Harness& h, const char* id)
{
    if (aurore::View* view = h.find(id))
        aurore::Application::giveFocus(view);
    h.settle();
}

std::string page(const std::string& body)
{
    return "<aurore:Box width=\"auto\" height=\"auto\" axis=\"column\" alignItems=\"stretch\" padding=\"32\" gap=\"16\" "
           "backgroundColor=\"@theme/aurore/background\">"
        + body + "</aurore:Box>";
}

std::string button(const char* id, const char* text, const char* style, bool disabled = false)
{
    std::string xml = "<aurore:Button id=\"";
    xml += id;
    xml += "\" text=\"";
    xml += text;
    xml += "\" style=\"";
    xml += style;
    xml += "\" width=\"180\"";
    if (disabled)
        xml += " state=\"disabled\"";
    return xml + "/>";
}

std::string buttonsRow()
{
    return "<aurore:Box axis=\"row\" gap=\"16\" height=\"auto\" width=\"auto\">" + button("default", "Default", "default") + button("primary", "Primary", "primary") + button("bordered", "Bordered", "bordered") + button("off", "Disabled", "default", true) + "</aurore:Box>";
}

// A page that can be told from another: a title and rows of its own
std::string namedPage(const std::string& id, const std::string& title)
{
    std::string rows;
    for (int i = 1; i <= 4; i++)
        rows += "<aurore:DetailCell title=\"" + title + ", row " + std::to_string(i) + "\"/>";
    return "<aurore:Box id=\"" + id + "\" width=\"auto\" height=\"auto\" axis=\"column\" alignItems=\"stretch\" padding=\"32\" gap=\"8\" "
                                      "backgroundColor=\"@theme/aurore/background\"><aurore:Header title=\""
        + title + "\"/>" + rows + "</aurore:Box>";
}

std::string cellsBody()
{
    return "<aurore:BooleanCell id=\"switch_off\"/><aurore:BooleanCell id=\"switch_on\"/>"
           "<aurore:SelectorCell id=\"selector\"/><aurore:SliderCell id=\"slider\"/>"
           "<aurore:InputCell id=\"field\"/><aurore:DetailCell title=\"Detail\" id=\"detail\"/>";
}

// Settings in two groups, the rows of each following each other: what the
// platforms put on a card
std::string settingsBody()
{
    return "<aurore:Box width=\"auto\" height=\"auto\" axis=\"column\" alignItems=\"stretch\" padding=\"0\" paddingLeft=\"32\" paddingRight=\"32\" "
           "backgroundColor=\"@theme/aurore/background\">"
           "<aurore:Header id=\"group_1\" title=\"Display\"/>"
           "<aurore:BooleanCell id=\"night\"/><aurore:DetailCell id=\"storage\" title=\"Storage\" opens=\"true\"/><aurore:DetailCell id=\"language\" title=\"Language\"/>"
           "<aurore:Header id=\"group_2\" title=\"Sound\"/>"
           "<aurore:DetailCell id=\"output\" title=\"Output\" opens=\"true\"/><aurore:RadioCell id=\"mono\" title=\"Mono\"/></aurore:Box>";
}

void setupSettings(Harness& h)
{
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("night")))
        c->init("Night light", true, [](bool) {});
    if (auto* c = dynamic_cast<aurore::DetailCell*>(h.find("storage")))
        c->setDetailText("12 GB");
    if (auto* c = dynamic_cast<aurore::DetailCell*>(h.find("language")))
        c->setDetailText("English");
    if (auto* c = dynamic_cast<aurore::RadioCell*>(h.find("mono")))
        c->setSelected(true);
    h.settle();
}

// The mark a cell draws in the profile's own way takes an id of its own: its frame is T0's
void nameMark(Harness& h, const std::string& cell)
{
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find(cell)); c && c->getMark())
        c->getMark()->setId(cell + "_mark");
}

void setupCells(Harness& h)
{
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("switch_off")))
        c->init("Switch off", false, [](bool) {});
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("switch_on")))
        c->init("Switch on", true, [](bool) {});
    if (auto* c = dynamic_cast<aurore::SelectorCell*>(h.find("selector")))
        c->init("Selector", { "First", "Second", "Third" }, 1, [](int) {});
    if (auto* c = dynamic_cast<aurore::SliderCell*>(h.find("slider")))
        c->init("Slider", 0.4f, [](float) {});
    if (auto* c = dynamic_cast<aurore::InputCell*>(h.find("field")))
        c->init("Field", "Text", [](std::string) {}, "Placeholder");
    if (auto* c = dynamic_cast<aurore::DetailCell*>(h.find("detail")))
        c->setDetailText("Value");
    nameMark(h, "switch_off");
    nameMark(h, "switch_on");
    h.settle();
}

// The controls that are on or off, both ways: check boxes and radio buttons
std::string marksBody()
{
    return "<aurore:BooleanCell id=\"check_off\" control=\"checkbox\"/><aurore:BooleanCell id=\"check_on\" control=\"checkbox\"/>"
           "<aurore:RadioCell id=\"radio_off\" title=\"Radio off\"/><aurore:RadioCell id=\"radio_on\" title=\"Radio on\"/>";
}

void setupMarks(Harness& h)
{
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("check_off")))
        c->init("Check box off", false, [](bool) {});
    if (auto* c = dynamic_cast<aurore::BooleanCell*>(h.find("check_on")))
        c->init("Check box on", true, [](bool) {});
    if (auto* c = dynamic_cast<aurore::RadioCell*>(h.find("radio_on")))
        c->setSelected(true);
    nameMark(h, "check_off");
    nameMark(h, "check_on");
    h.settle();
}

// The app's own navigation, as the profile draws it: five tabs with an icon,
// each a page of its own
std::string tabsBody()
{
    static const char* const tabs[][2] = { { "Home", "home" }, { "Library", "star" }, { "Shared", "person" }, { "Saved", "folder" }, { "Search", "search" } };
    std::string xml                    = "<aurore:TabFrame id=\"tabs\" width=\"auto\" height=\"auto\" grow=\"1\" backgroundColor=\"@theme/aurore/background\">";
    for (const auto& [label, icon] : tabs)
        xml += std::string("<aurore:Tab label=\"") + label + "\" icon=\"" + icon + "\"><aurore:Box axis=\"column\" padding=\"24\"><aurore:Label text=\"" + label + "\"/></aurore:Box></aurore:Tab>";
    return xml + "</aurore:TabFrame>";
}

// The items take ids of their own: their frames are T0's
void setupTabs(Harness& h, int selected)
{
    auto* sidebar = dynamic_cast<aurore::Sidebar*>(h.find("aurore/tab_frame/sidebar"));
    if (!sidebar)
        return;
    for (int i = 0; i < 5; i++)
        if (aurore::SidebarItem* item = sidebar->getItem(i))
            item->setId("tab_" + std::to_string(i));
    // By a finger: no focus is shown
    const aurore::Rect at = sidebar->getItem(selected)->getFrame();
    h.touchDown(at.getMidX(), at.getMidY());
    h.step(2);
    h.touchUp();
    h.settle();
}

// A screen with a title over a list: iOS's large title leaves with it
std::string titledBody()
{
    static const char* titles[] = { "Aurora Drift", "Paper Kingdom", "Night Courier", "Moss and Stone", "Tiny Harbour", "Copper Line" };
    std::string rows;
    for (int i = 0; i < 24; i++)
        rows += std::string("<aurore:DetailCell title=\"") + titles[i % 6] + "\"/>";
    // Cadran leaves a frame that has its mark alone: this is the library's own header
    return "<aurore:AppletFrame id=\"frame\" footerHidden=\"true\" backgroundColor=\"@theme/aurore/background\">"
           "<aurore:ScrollingFrame id=\"list\" title=\"Library\" width=\"auto\" height=\"auto\">"
           "<aurore:Box id=\"rows\" axis=\"column\" width=\"auto\" height=\"auto\" paddingLeft=\"16\" paddingRight=\"16\">"
        + rows + "<aurore:Box id=\"cadran_mark\" visibility=\"gone\"/></aurore:Box></aurore:ScrollingFrame></aurore:AppletFrame>";
}

// The same header over the app's navigation
std::string titledTabsBody()
{
    // In a box: Cadran dresses the frames that are the root of a screen
    return "<aurore:Box width=\"100%\" height=\"100%\">"
           "<aurore:AppletFrame id=\"frame\" grow=\"1\" height=\"100%\" footerHidden=\"true\" backgroundColor=\"@theme/aurore/background\">"
           "<aurore:Box title=\"Aurore\" width=\"auto\" height=\"auto\" axis=\"row\">"
        + tabsBody() + "</aurore:Box></aurore:AppletFrame></aurore:Box>";
}

// The profile's icon theme, when this machine has it
void useSystemIcons()
{
    auto wanted = aurore::Application::getProfile().providers.find("icons");
    if (wanted != aurore::Application::getProfile().providers.end())
        for (const std::string& id : wanted->second)
            if (aurore::icon_theme::available(aurore::icon_theme::searchDirs(), id))
            {
                aurore::icon_provider::setActive(id, aurore::FONT_MATERIAL_ICONS);
                break;
            }
}

// The icons the core knows by name, as a button or a menu draws them: one block
// per size. The profile's icon theme is read from the system when it is there
// (Linux), so this scene and `spinner-icon`, unlike the others, follow the machine.
void setupIcons(Harness& h)
{
    useSystemIcons();

    for (float size : { 16.0f, 24.0f, 32.0f })
    {
        auto* block = dynamic_cast<aurore::Box*>(h.find("icons" + std::to_string((int)size)));
        if (!block)
            continue;
        aurore::Box* row = nullptr;
        int count        = 0;
        for (const std::string& name : aurore::icon_provider::names())
        {
            if (count++ % 17 == 0)
            {
                row = new aurore::Box(aurore::Axis::ROW);
                row->setHeight(size + 8);
                block->addView(row);
            }
            aurore::Label* icon = aurore::makeIconLabel(name, size);
            icon->setDimensions(size, size);
            icon->setMarginRight(8);
            row->addView(icon);
        }
    }
    h.settle();
    aurore::icon_provider::setActive("material", aurore::FONT_MATERIAL_ICONS);
}

// What Cadran draws itself, as the desktops do under their profile: its buttons, its
// chips, its badges, its counts and its cards
void setupCadranControls(Harness& h)
{
    namespace kit  = cadran::kit;
    const auto row = [&h](const char* id)
    {
        auto* box = dynamic_cast<aurore::Box*>(h.find(id));
        box->setAxis(aurore::Axis::ROW);
        box->setAlignItems(aurore::AlignItems::CENTER);
        box->setGap(12);
        return box;
    };
    aurore::Box* buttons = row("buttons");
    for (const auto& [text, emphasis] : { std::pair { "Primary", cadran::Emphasis::PRIMARY }, { "Plain", cadran::Emphasis::NONE }, { "Delete", cadran::Emphasis::DANGER }, { "Off", cadran::Emphasis::NONE } })
    {
        auto* button = new aurore::IconButton();
        button->setText(text);
        button->setId(std::string("button_") + text);
        cadran::style_button(button, emphasis);
        if (std::string(text) == "Off")
            button->setState(aurore::ButtonState::DISABLED);
        buttons->addView(button);
    }
    for (const char* text : { "Download", "" })
    {
        auto* button = new aurore::IconButton();
        button->setIconSize(16);
        button->setText(text);
        cadran::style_button(button);
        button->setIconView(kit::icon(*text ? "download" : "settings", 16, "cadran/text"));
        buttons->addView(button);
    }

    aurore::Box* chips = row("chips");
    for (const char* text : { "15 min", "1 h", "2 h 30" })
        chips->addView(kit::chip(text));
    chips->getChildren()[0]->setId("chip");
    for (const bool on : { false, true })
    {
        auto* chip = new ToolChip("list", "Sort");
        chip->setId(on ? "tool_on" : "tool");
        chip->set_value(on ? "Size" : "Name");
        chip->set_active(on);
        chip->setMargins(0, 0, 0, 0);
        chips->addView(chip);
    }

    aurore::Box* pills = row("pills");
    for (const auto& [text, key] : { std::pair { "12 days in a row", "cadran/teal" }, { "3 updates", "cadran/amber" }, { "Broken", "cadran/coral" }, { "Information", "cadran/text3" } })
        pills->addView(kit::pill(text, key));
    for (const int count : { 3, 12 })
    {
        auto* badge = new TabBadge();
        badge->set_count(count);
        pills->addView(badge);
    }

    aurore::Box* cards = row("cards");
    for (int i = 0; i < 2; i++)
    {
        aurore::Box* card = kit::card(i == 1, false);
        card->setWidth(200);
        card->setHeight(80);
        card->addView(kit::label(i ? "A card to choose" : "A card", kit::TEXT_META));
        cards->addView(card);
    }
    h.advance(600); // the counts pop in
}

std::vector<Scene> scenes()
{
    std::vector<Scene> list;

    // Buttons, one scene by state: rest, keyboard or pad focus, mouse over, pressed
    list.push_back({ "button-rest", page(buttonsRow()), { "default", "primary", "bordered", "off" }, nullptr, nullptr });
    list.push_back({ "button-focus", page(buttonsRow()), { "default", "primary", "bordered", "off" },
        [](Harness& h)
        { focus(h, "default"); }, nullptr });
    list.push_back({ "button-hover", page(buttonsRow()), { "default", "primary", "bordered", "off" },
        [](Harness& h)
        {
            aurore::Rect f = h.find("default")->getFrame();
            h.mouseMove(f.getMidX(), f.getMidY());
            h.settle();
        },
        nullptr });
    list.push_back({ "button-pressed", page(buttonsRow()), { "default", "primary", "bordered", "off" },
        [](Harness& h)
        {
            focus(h, "default");
            h.press(aurore::BUTTON_A);
            h.advance(400);
        },
        [](Harness& h)
        { h.release(aurore::BUTTON_A); } });

    // Settings controls: switch (off, on), selector, slider, field, detail
    list.push_back({ "cells-rest", page(cellsBody()), { "switch_off", "switch_on", "switch_off_mark", "switch_on_mark", "selector", "slider", "field", "detail" },
        setupCells, nullptr });
    list.push_back({ "cells-focus", page(cellsBody()), { "switch_off", "switch_on", "switch_off_mark", "switch_on_mark", "selector", "slider", "field", "detail" },
        [](Harness& h)
        {
            setupCells(h);
            focus(h, "switch_off");
        },
        nullptr });
    // The switch's own motion: toggled by A
    list.push_back({ "switch-toggle", page(cellsBody()), { "switch_off", "switch_on", "switch_off_mark" },
        [](Harness& h)
        {
            setupCells(h);
            focus(h, "switch_off");
        },
        [](Harness& h)
        { h.press(aurore::BUTTON_A); } });

    // Check boxes and radio buttons, off and on, and their motion
    const std::vector<std::string> marks = { "check_off", "check_on", "check_off_mark", "check_on_mark", "radio_off", "radio_on" };
    list.push_back({ "marks-rest", page(marksBody()), marks, setupMarks, nullptr });
    list.push_back({ "check-toggle", page(marksBody()), marks,
        [](Harness& h)
        {
            setupMarks(h);
            focus(h, "check_off");
        },
        [](Harness& h)
        { h.press(aurore::BUTTON_A); } });
    list.push_back({ "radio-select", page(marksBody()), marks, setupMarks,
        [](Harness& h)
        {
            if (auto* c = dynamic_cast<aurore::RadioCell*>(h.find("radio_off")))
                c->setSelected(true);
            if (auto* c = dynamic_cast<aurore::RadioCell*>(h.find("radio_on")))
                c->setSelected(false);
        } });
    // The slider held by the pad
    list.push_back({ "slider-held", page(cellsBody()), { "slider" },
        [](Harness& h)
        {
            setupCells(h);
            focus(h, "slider");
        },
        [](Harness& h)
        { h.press(aurore::BUTTON_NAV_RIGHT); } });

    // What spins while something loads
    list.push_back({ "spinner", page("<aurore:ProgressSpinner id=\"spinner\" width=\"48\" height=\"48\"/>"), { "spinner" }, nullptr,
        [](Harness& h)
        { h.advance(400); } });
    // The same with the icon theme of the machine, which KDE's turns
    list.push_back({ "spinner-icon", page("<aurore:Box id=\"spinner_icon_box\" width=\"200\" height=\"100\" gap=\"24\"/>"), { "spinner_36", "spinner_72" }, [](Harness& h)
        {
            useSystemIcons();
            auto* box = dynamic_cast<aurore::Box*>(h.find("spinner_icon_box"));
            for (int size : { 36, 72 })
            {
                auto* spinner = new aurore::ProgressSpinner();
                spinner->setId("spinner_" + std::to_string(size));
                spinner->setDimensions(size, size);
                box->addView(spinner);
            }
            h.settle();
            aurore::icon_provider::setActive("material", aurore::FONT_MATERIAL_ICONS); },
        [](Harness& h)
        { h.advance(400); } });

    // How far a task is, known or not, and one of several choices
    const std::vector<std::string> bars = { "bar_40", "bar_busy", "segments", "segments_wide" };
    const std::string progressBody      = "<aurore:ProgressBar id=\"bar_40\" width=\"400\" value=\"0.4\" marginBottom=\"30\"/>"
                                          "<aurore:ProgressBar id=\"bar_busy\" width=\"400\" indeterminate=\"true\" marginBottom=\"40\"/>"
                                          "<aurore:SegmentedControl id=\"segments\" alignSelf=\"flexStart\" marginBottom=\"40\"><aurore:Segment label=\"Day\"/><aurore:Segment label=\"Week\"/><aurore:Segment label=\"Month\"/></aurore:SegmentedControl>"
                                          "<aurore:SegmentedControl id=\"segments_wide\" width=\"400\" selected=\"1\"><aurore:Segment label=\"All\"/><aurore:Segment label=\"Installed\"/><aurore:Segment label=\"Updates\"/></aurore:SegmentedControl>";
    list.push_back({ "progress", page(progressBody), bars, [](Harness& h)
        { h.advance(500); }, nullptr });
    list.push_back({ "segment-select", page(progressBody), bars, nullptr, [](Harness& h)
        {
            if (auto* c = dynamic_cast<aurore::SegmentedControl*>(h.find("segments")))
                c->setSelected(2);
        } });

    // Cadran's own pieces: at rest, chips under the mouse and held
    const std::string cadranBody               = page("<aurore:Box id=\"buttons\"/><aurore:Box id=\"chips\"/><aurore:Box id=\"pills\"/><aurore:Box id=\"cards\"/>");
    const std::vector<std::string> cadranViews = { "button_Primary", "button_Plain", "button_Delete", "chip", "tool", "tool_on" };
    list.push_back({ "cadran-controls", cadranBody, cadranViews, setupCadranControls, nullptr });
    for (const char* id : { "chip", "tool_on", "button_Delete" })
        for (const bool held : { false, true })
            list.push_back({ std::string("cadran-") + (held ? "pressed-" : "hover-") + id, cadranBody, { id }, [id, held](Harness& h)
                {
                    h.touchUp(); // the last scene's
                    setupCadranControls(h);
                    aurore::View* view = h.find(id);
                    if (view->getGestureRecognizers().empty()) // a chip's is the app's
                        view->addGestureRecognizer(new aurore::TapGestureRecognizer(view));
                    view->registerClickAction([](aurore::View*)
                        { return true; });
                    const aurore::Rect at = view->getFrame();
                    if (held)
                        h.touchDown(at.getMidX(), at.getMidY());
                    else
                        h.mouseMove(at.getMidX(), at.getMidY());
                    h.advance(300);
                },
                nullptr, held });

    // A text being edited, and the same selected
    for (bool selected : { false, true })
        list.push_back({ selected ? "field-selected" : "field-edit", page(""), {}, [selected](Harness& h)
            {
                auto* dialog = new aurore::EditTextDialog();
                dialog->setHeaderText("Name");
                dialog->setText("Edited text");
                // Cadran leaves a dialog that has its mark alone: this is the library's own
                auto* mark = new aurore::Box();
                mark->setId("cadran_dialog");
                mark->setVisibility(aurore::Visibility::GONE);
                dialog->addView(mark);
                aurore::Application::pushActivity(new aurore::Activity(dialog), aurore::TransitionAnimation::NONE);
                h.settle();
                dialog->setCursor(std::to_underlying(aurore::CursorPosition::END));
                if (selected)
                    dialog->selectAll();
                h.step(1);
            },
            nullptr });

    // A text being edited: its caret blinks, and fades where the platform's does
    list.push_back({ "caret", page(""), {}, nullptr, [](Harness& h)
        {
            auto* dialog = new aurore::EditTextDialog();
            dialog->setHeaderText("Name");
            dialog->setText("Edited text");
            dialog->setCursor(std::to_underlying(aurore::CursorPosition::END));
            aurore::Application::pushActivity(new aurore::Activity(dialog), aurore::TransitionAnimation::NONE);
            h.step(1);
        } });

    // Rows of settings on the platform's card, and their states
    const std::vector<std::string> settingsIds = { "group_1", "night", "storage", "language", "group_2", "output", "mono" };
    const auto over                            = [](const char* id, bool held)
    {
        return [id, held](Harness& h)
        {
            setupSettings(h);
            const aurore::Rect at = h.find(id)->getFrame();
            if (held)
                h.touchDown(at.getMidX(), at.getMidY());
            else
                h.mouseMove(at.getMidX(), at.getMidY());
            h.advance(300);
        };
    };
    list.push_back({ "settings-rest", settingsBody(), settingsIds, [](Harness& h)
        {
            setupSettings(h);
            h.mouseMove(796, 476);
            h.settle();
        },
        nullptr });
    list.push_back({ "settings-focus", settingsBody(), settingsIds, [](Harness& h)
        {
            setupSettings(h);
            h.tap(aurore::BUTTON_DOWN); // the pad's, not a pointer
            aurore::Application::giveFocus(h.find("storage"));
            h.settle();
        },
        nullptr });
    list.push_back({ "settings-hover", settingsBody(), settingsIds, over("storage", false), nullptr });
    list.push_back({ "settings-pressed", settingsBody(), settingsIds, over("storage", true), nullptr, true });

    // The app's navigation, and going from one tab to another
    const std::vector<std::string> tabIds = { "tabs", "aurore/tab_frame/sidebar", "tab_0", "tab_1", "tab_2", "tab_3", "tab_4" };
    list.push_back({ "tabs", tabsBody(), tabIds, [](Harness& h)
        { setupTabs(h, 0); }, nullptr });
    list.push_back({ "tabs-hover", tabsBody(), tabIds, [](Harness& h)
        {
            setupTabs(h, 1);
            const aurore::Rect at = h.find("tab_2")->getFrame();
            h.mouseMove(at.getMidX(), at.getMidY());
            h.settle();
        },
        nullptr });
    // The same with Windows' folded pane open; the other platforms have no such button
    list.push_back({ "tabs-open", tabsBody(), tabIds, [](Harness& h)
        {
            setupTabs(h, 1);
            if (aurore::View* button = h.find("aurore/sidebar/pane_button"))
            {
                const aurore::Rect at = button->getFrame();
                h.touchDown(at.getMidX(), at.getMidY());
                h.step(2);
                h.touchUp();
                h.settle();
            }
        },
        nullptr });
    list.push_back({ "tab-select", tabsBody(), tabIds, [](Harness& h)
        { setupTabs(h, 0); },
        [](Harness& h)
        {
            if (auto* sidebar = dynamic_cast<aurore::Sidebar*>(h.find("aurore/tab_frame/sidebar")))
                aurore::Application::giveFocus(sidebar->getItem(2));
        } });
    // A screen's title over its list, at rest and under way
    const std::vector<std::string> titleIds = { "aurore/applet_frame/header", "aurore/applet_frame/large_title", "aurore/applet_frame/title_label", "list", "rows" };
    list.push_back({ "header-title", titledBody(), titleIds, [](Harness&) {}, nullptr });
    list.push_back({ "header-title-scrolled", titledBody(), titleIds, [](Harness& h)
        {
            scrollTo(h, 180);
            h.advance(1200);
        },
        nullptr });

    // Over the app's navigation, and over a page there is a way back from
    const std::vector<std::string> barIds = { "aurore/applet_frame/header", "aurore/applet_frame/title_label", "aurore/applet_frame/page_title", "aurore/applet_frame/back", "aurore/tab_frame/sidebar" };
    list.push_back({ "header-tabs", titledTabsBody(), barIds, [](Harness& h)
        { setupTabs(h, 1); }, nullptr });
    // The same behind another window
    list.push_back({ "header-tabs-inactive", titledTabsBody(), barIds, [](Harness& h)
        {
            setupTabs(h, 1);
            aurore::Application::getWindowFocusChangedEvent()->fire(false);
            h.settle();
        },
        nullptr });
    list.push_back({ "header-back", titledBody(), barIds, [](Harness& h)
        {
            auto* frame = dynamic_cast<aurore::AppletFrame*>(h.find("frame"));
            if (!frame)
                return;
            auto* page                        = new aurore::Box(aurore::Axis::COLUMN);
            page->getAppletFrameItem()->title = "Details";
            frame->pushContentView(page);
            h.settle();
        },
        nullptr });

    // A list with a selection, a header above it
    list.push_back({ "list-selection",
        page("<aurore:Header title=\"Header\" subtitle=\"Subtitle\" id=\"header\"/>" + cellsBody()),
        { "header", "switch_off", "selector", "detail" },
        [](Harness& h)
        {
            setupCells(h);
            focus(h, "selector");
        },
        nullptr });

    // A list that scrolls by one entry, and a choice list that opens
    std::string longList;
    for (int n = 1; n <= 14; n++)
        longList += "<aurore:DetailCell title=\"Entry " + std::to_string(n) + "\" id=\"entry" + std::to_string(n) + "\"/>";
    list.push_back({ "list-scroll",
        page("<aurore:ScrollingFrame scrollingBehavior=\"centered\" width=\"auto\" height=\"416\"><aurore:Box width=\"auto\" height=\"auto\" axis=\"column\">" + longList + "</aurore:Box></aurore:ScrollingFrame>"),
        { "entry6", "entry7" },
        [](Harness& h)
        { focus(h, "entry7"); },
        [](Harness& h)
        { h.press(aurore::BUTTON_NAV_DOWN); h.step(1); h.release(aurore::BUTTON_NAV_DOWN); } });
    list.push_back({ "dropdown-open", page(cellsBody()), {},
        [](Harness& h)
        {
            setupCells(h);
            focus(h, "selector");
        },
        [](Harness& h)
        { h.press(aurore::BUTTON_A); h.step(1); h.release(aurore::BUTTON_A); } });

    // The icons, at the sizes of a list, a button and a header
    // Text at the sizes of the desktops' type scales, for tools/refcompare/text_gap.py
    // (with --system-fonts: the system's font, drawn by its rasterizer)
    std::vector<std::string> lines;
    std::string text;
    for (int size : { 12, 13, 14, 15, 16, 20, 28 })
    {
        lines.push_back("text" + std::to_string(size));
        text += "<aurore:Label id=\"" + lines.back() + "\" fontSize=\"" + std::to_string(size) + "\" singleLine=\"true\" text=\"" + TEXT_LINE + "\"/>";
    }
    list.push_back({ "text", page(text), lines, nullptr, nullptr });
    list.push_back({ "icons",
        page("<aurore:Box id=\"icons16\" axis=\"column\" width=\"auto\" height=\"auto\"/>"
             "<aurore:Box id=\"icons24\" axis=\"column\" width=\"auto\" height=\"auto\"/>"
             "<aurore:Box id=\"icons32\" axis=\"column\" width=\"auto\" height=\"auto\"/>"),
        { "icons16", "icons24", "icons32" }, setupIcons, nullptr });

    // What is lifted over the page: a menu and a toast, over colours (what a
    // translucent surface lets through)
    std::string tiles = "<aurore:Box width=\"auto\" height=\"auto\" axis=\"row\" gap=\"16\">";
    for (const char* color : { "#c2410c", "#0f766e", "#4338ca", "#a16207" })
        tiles += std::string("<aurore:Box width=\"140\" height=\"180\" cornerRadius=\"8\" backgroundColor=\"") + color + "\"/>";
    tiles += "</aurore:Box>";
    const std::string covers = page(button("more", "Options", "default") + tiles + tiles);
    list.push_back({ "menu", covers, {}, [](Harness& h)
        {
            auto* menu = new aurore::ContextMenu(h.find("more"));
            menu->addItem("Open", [] {});
            menu->addItem("Add to a list", [] {});
            menu->addSeparator();
            menu->addItem("Remove", [] {});
            menu->open();
            h.settle();
        },
        nullptr });
    list.push_back({ "toast", covers, {}, [](Harness& h)
        {
            aurore::Application::notify("Two games were added to the list.");
            h.advance(600);
        },
        nullptr, true });

    // With its button, and with a text of several lines
    list.push_back({ "toast-action", covers, {}, [](Harness& h)
        {
            aurore::Application::notify("Moved to the trash", { "Undo", [] {} });
            h.advance(600);
        },
        nullptr, true });
    list.push_back({ "toast-long", covers, {}, [](Harness& h)
        {
            aurore::Application::notify("The backup could not be sent to the server, it is kept on the card and will be sent again as soon as the network is back");
            h.advance(600);
        },
        nullptr, true });

    // A dialog, and its opening and closing
    auto openDialog = [](Harness& h)
    {
        auto* dialog = new aurore::Dialog("Dialog text, on two short lines for the measure.");
        dialog->addButton("Cancel", []() {});
        dialog->addButton("OK", []() {});
        dialog->open();
        sceneDialog = dialog;
    };
    // The frames of the dialog's box and buttons (T0), by the ids of its layout
    const std::vector<std::string> dialogIds = { "aurore/dialog/container", "aurore/dialog/button1", "aurore/dialog/button2" };
    list.push_back({ "dialog", page(buttonsRow()), dialogIds, [openDialog](Harness& h)
        {
            openDialog(h);
            h.settle();
        },
        nullptr });
    list.push_back({ "dialog-open", page(buttonsRow()), dialogIds, nullptr, openDialog });

    // A question with its title, on two buttons then on three, and a card of a
    // text alone: how a platform's own dialog fits what is in it
    auto openAsk = [](const std::string& title, const std::string& text, std::vector<std::string> buttons)
    {
        return [title, text, buttons](Harness& h)
        {
            auto* dialog = new aurore::Dialog(title, text);
            for (const std::string& button : buttons)
                dialog->addButton(button, []() {});
            dialog->open();
            sceneDialog = dialog;
            h.settle();
        };
    };
    const std::vector<std::string> askIds = { "aurore/dialog/applet", "aurore/dialog/title", "aurore/dialog/button1", "aurore/dialog/button2", "aurore/dialog/button3" };
    const std::string gone                = "It will be removed from this console. This cannot be undone.";
    list.push_back({ "dialog-confirm", page(buttonsRow()), askIds, openAsk("Delete the save?", gone, { "Cancel", "Delete" }), nullptr });
    list.push_back({ "dialog-three", page(buttonsRow()), askIds, openAsk("Delete the save?", gone, { "Cancel", "Keep a copy", "Delete" }), nullptr });
    list.push_back({ "dialog-notice", page(buttonsRow()), askIds, openAsk("Save copied", "The copy is on the card.", { "OK" }), nullptr });

    // The same dialog, closed by its button
    list.push_back({ "dialog-close", page(buttonsRow()), dialogIds,
        [openDialog](Harness& h)
        {
            openDialog(h);
            h.settle();
        },
        [](Harness& h)
        { h.press(aurore::BUTTON_B); } });

    // A page over another, and back: "page" is the one below, "next" the one on top
    auto pushPage = [](Harness&)
    { aurore::Application::pushActivity(new aurore::Activity(aurore::View::createFromXMLString(namedPage("next", "Next page")))); };
    list.push_back({ "page-push", namedPage("page", "First page"), { "page", "next" }, nullptr, pushPage });
    list.push_back({ "page-pop", namedPage("page", "First page"), { "page", "next" },
        [pushPage](Harness& h)
        {
            pushPage(h);
            h.settle();
        },
        [](Harness&)
        { aurore::Application::popActivity(); } });

    // A toast coming and going
    list.push_back({ "toast-show", page(buttonsRow()), {}, nullptr, [](Harness&)
        { aurore::Application::notify("Toast message"); } });

    // Scrolling: the bar while the list moves, under the pointer, an edge pulled
    // by a finger; then a fling, an edge let go and a notch of the wheel. The
    // view traced is the content: its place is the offset
    const std::vector<std::string> scrollIds = { "list", "rows" };
    list.push_back({ "scroll-bar", scrollBody(), scrollIds, [](Harness& h)
        {
            h.mouseMove(300, 200);
            scrollTo(h, 300);
            h.advance(200);
        },
        nullptr, true });
    list.push_back({ "scroll-bar-hover", scrollBody(), scrollIds, [](Harness& h)
        {
            scrollTo(h, 300);
            h.mouseMove(793, 200);
            h.advance(1200);
        },
        nullptr, true });
    list.push_back({ "scroll-pull", scrollBody(), scrollIds, [](Harness& h)
        { dragList(h, 100, 340, 12); }, nullptr, true });
    list.push_back({ "scroll-fling", scrollBody(), scrollIds, nullptr, [](Harness& h)
        {
            dragList(h, 400, 300, 5);
            h.touchUp();
        } });
    list.push_back({ "scroll-bounce", scrollBody(), scrollIds, nullptr, [](Harness& h)
        {
            dragList(h, 100, 340, 12);
            h.touchUp();
        } });
    list.push_back({ "scroll-wheel", scrollBody(), scrollIds, nullptr, [](Harness& h)
        {
            h.mouseMove(300, 200);
            h.platform()->getHeadlessInput()->scroll(aurore::Point(0, -30)); // one notch down
        } });

    return list;
}

int usage(const char* program)
{
    std::fprintf(stderr,
        "usage: %s [--list] [--profile <id>] [--theme dark|light] [--scale 1|2] [--accent rrggbb] [--window WxH] [--frames N] "
        "[--step-ms ms] [--film] [--system-fonts] [-o folder] [scene...]\n",
        program);
    return 2;
}

std::string jsonNumber(double v)
{
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    return buf;
}

std::string viewJson(aurore::View* view)
{
    aurore::Rect f = view->getFrame();
    return "{\"x\":" + jsonNumber(f.getMinX()) + ",\"y\":" + jsonNumber(f.getMinY()) + ",\"w\":" + jsonNumber(f.getWidth()) + ",\"h\":" + jsonNumber(f.getHeight()) + ",\"alpha\":" + jsonNumber(view->getAlpha()) + ",\"scale\":" + jsonNumber(view->getScaleX()) + "}";
}

void writeText(const std::string& path, const std::string& text)
{
    std::ofstream out(path, std::ios::binary);
    out << text;
}

} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::string profile = "aurore", theme = "dark", output = "scenes";
    int scale = 1, frames = 30, windowWidth = BASE_WIDTH, windowHeight = BASE_HEIGHT;
    double stepMs = 1000.0 / 60.0;
    bool list = false, film = false, systemFonts = false;
    long accent = -1;
    std::vector<std::string> only;
    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];
        auto next       = [&]()
        { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (arg == "--profile")
            profile = next();
        else if (arg == "--theme")
            theme = next();
        else if (arg == "--scale")
            scale = std::atoi(next().c_str());
        else if (arg == "--window")
        {
            if (std::sscanf(next().c_str(), "%dx%d", &windowWidth, &windowHeight) != 2 || windowWidth < 200 || windowHeight < 200)
                return usage(argv[0]);
        }
        else if (arg == "--accent")
            accent = std::strtol(next().c_str(), nullptr, 16);
        else if (arg == "--frames")
            frames = std::atoi(next().c_str());
        else if (arg == "--step-ms")
            stepMs = std::atof(next().c_str());
        else if (arg == "--system-fonts")
            systemFonts = true;
        else if (arg == "--film")
            film = true;
        else if (arg == "-o")
            output = next();
        else if (arg == "--list")
            list = true;
        else if (arg == "-h" || arg == "--help" || arg[0] == '-')
            return usage(argv[0]);
        else
            only.push_back(arg);
    }
    if ((theme != "dark" && theme != "light") || (scale != 1 && scale != 2) || frames < 1 || stepMs <= 0)
        return usage(argv[0]);

    std::vector<Scene> all = scenes();
    if (list)
    {
        for (const Scene& scene : all)
            std::printf("%s%s\n", scene.name.c_str(), scene.trigger ? "  (film)" : "");
        return 0;
    }
    aurore::Logger::setLogLevel(aurore::LogLevel::LOG_ERROR);

    // The scenes are laid out on the design size of an 800x480 window, so a
    // frame in the `.json` is in pixels of the picture (x scale), not of the
    // default 1280x720 design (a button of 180 would be drawn 112 wide)
    const std::string design = std::to_string(windowWidth) + "x" + std::to_string(windowHeight);
#ifdef _WIN32
    _putenv_s("AURORE_DESIGN_SIZE", design.c_str());
#else
    setenv("AURORE_DESIGN_SIZE", design.c_str(), 1);
#endif

    static ui::Prefs prefs;
    prefs.theme    = theme;
    prefs.language = "en-US";
    ui::use_prefs(prefs);

    aurore::test::Options options;
    options.width   = windowWidth * scale;
    options.height  = windowHeight * scale;
    options.locale  = "en-US";
    options.theme   = theme == "light" ? aurore::ThemeVariant::LIGHT : aurore::ThemeVariant::DARK;
    options.frameMs = stepMs;
    if (systemFonts)
    {
        // The machine's fonts and text settings, which a profile reads when the fonts load
        options.systemFonts = true;
#ifdef _WIN32
        _putenv_s("AURORE_PROFILE", profile.c_str());
#else
        setenv("AURORE_PROFILE", profile.c_str(), 1);
#endif
    }
    Harness h(options);

    // The profile, and the accent fixed (the system's own would move with the machine)
    aurore::SystemAppearance appearance;
    if (accent >= 0)
        appearance.accent = (uint32_t)accent;
    h.platform()->setSystemAppearance(appearance);
    aurore::Application::forceProfile(profile);
    aurore::Application::refreshProfile();
    if (aurore::Application::getProfileId() != profile)
    {
        std::fprintf(stderr, "%s: no such profile\n", profile.c_str());
        return 1;
    }

    char variant[32];
    std::snprintf(variant, sizeof(variant), "%s-%dx", theme.c_str(), scale);
    std::string folder = output + "/" + profile + "/" + variant;
    std::filesystem::create_directories(folder);

    // A blank activity stays at the bottom: the stack is never emptied, a scene
    // is pushed over it and popped before the next
    h.push(new aurore::Activity(aurore::View::createFromXMLString("<aurore:Box width=\"auto\" height=\"auto\"/>")));
    int written = 0;
    for (const Scene& scene : all)
    {
        bool wanted = only.empty();
        for (const std::string& name : only)
            wanted = wanted || scene.name == name;
        if (!wanted || (film && !scene.trigger))
            continue;
        if (!film && !scene.setup && scene.trigger && only.empty())
            continue; // a film's own scene (the start of a motion): not a still
        while (aurore::Application::getActivitiesStack().size() > 1)
        {
            aurore::Application::popActivity(aurore::TransitionAnimation::NONE);
            h.settle();
        }
        sceneDialog        = nullptr; // the last scene's dialog is gone with its layer
        aurore::View* view = aurore::View::createFromXMLString(scene.xml);
        if (!view)
        {
            std::fprintf(stderr, "%s: the layout could not be read\n", scene.name.c_str());
            return 1;
        }
        h.push(new aurore::Activity(view));
        h.settle();
        if (scene.setup)
            scene.setup(h);
        if (!scene.moving && !h.settle())
            std::printf("%s: still moving after 5 s\n", scene.name.c_str());

        if (!film)
        {
            std::string path = folder + "/" + scene.name + ".png";
            if (!h.screenshot().savePng(path))
            {
                std::fprintf(stderr, "%s: not written\n", path.c_str());
                return 1;
            }
            std::string json = "{\"schema\":1,\"scene\":\"" + scene.name + "\",\"profile\":\"" + profile + "\",\"theme\":\"" + theme + "\",\"scale\":" + std::to_string(scale) + ",\"views\":{";
            bool first       = true;
            for (const std::string& id : scene.ids)
                if (aurore::View* v = findSceneView(h, id))
                {
                    json += (first ? "" : ",") + ("\"" + id + "\":") + viewJson(v);
                    first = false;
                }
            writeText(folder + "/" + scene.name + ".json", json + "}}\n");
            std::printf("%s\n", path.c_str());
            written++;
            continue;
        }

        // A film: the clock steps by hand from the trigger, one picture a step
        std::string filmDir = folder + "/" + scene.name + ".film";
        std::filesystem::create_directories(filmDir);
        scene.trigger(h);
        std::string trace = "{\"schema\":1,\"scene\":\"" + scene.name + "\",\"profile\":\"" + profile + "\",\"theme\":\"" + theme + "\",\"scale\":" + std::to_string(scale) + ",\"step_ms\":" + jsonNumber(stepMs) + ",\"frames\":[";
        for (int n = 0; n < frames; n++)
        {
            h.step(1);
            char name[32];
            std::snprintf(name, sizeof(name), "%04d.png", n);
            if (!h.screenshot().savePng(filmDir + "/" + name))
            {
                std::fprintf(stderr, "%s: not written\n", name);
                return 1;
            }
            trace += std::string(n ? "," : "") + "{\"n\":" + std::to_string(n) + ",\"t_ms\":" + jsonNumber((n + 1) * stepMs) + ",\"views\":{";
            bool first = true;
            for (const std::string& id : scene.ids)
                if (aurore::View* v = findSceneView(h, id))
                {
                    trace += (first ? "" : ",") + ("\"" + id + "\":") + viewJson(v);
                    first = false;
                }
            trace += "}}";
        }
        writeText(filmDir + "/trace.json", trace + "]}\n");
        std::printf("%s (%d frames)\n", filmDir.c_str(), frames);
        written++;
    }
    std::printf("%d scene(s) written to %s\n", written, folder.c_str());
    std::fflush(stdout);
    std::_Exit(written ? 0 : 1);
}
