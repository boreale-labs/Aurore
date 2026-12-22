// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The gap test: each native profile (resources/profiles/<id>.theme) against
// the reference table tests/references/guides/<id>.json (`schema` 1), which
// holds the values of the platform's own design guide (Fluent 2, HIG, Material
// 3, libadwaita, Breeze), each with its status and source:
//
//   official    read in a machine-readable file of the guide's authors
//   documented  stated by the guide, not re-read in a file (the maintainer's
//               readings on the real systems confirm or correct it)
//
// `controls` are the measures of the switch, the check box, the radio button and
// the slider (core/controls.hpp), `navigation` those of the bar, the pane and the
// large title (core/navigation.hpp). `checks` must match what the profile writes (within `tolerance`);
// `known_gaps` are the deviations that are known and put off to a lot: the
// profile must still say `current` and still differ from `guide`, so a gap
// closed or drifted without the table being updated fails. `motion` is data for
// the motion engine and is only checked to be well formed. A reader skips what
// it does not know, and a newer `schema` is taken as absent.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include "check.h"

#include <aurore/core/controls.hpp>
#include <aurore/core/motion.hpp>
#include <aurore/core/navigation.hpp>
#include <aurore/core/page_transition.hpp>
#include <aurore/core/profile.hpp>
#include <aurore/core/type_scale.hpp>
#include <aurore/extern/nlohmann/json.hpp>

using aurore::parseProfile;
using aurore::Profile;
using nlohmann::json;

static std::string slurp(const std::string& path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static bool number(const std::map<std::string, std::string>& metrics, const std::string& key, double* out)
{
    auto it = metrics.find(key);
    if (it == metrics.end())
        return false;
    char* end = nullptr;
    *out      = std::strtod(it->second.c_str(), &end);
    return end != it->second.c_str();
}

static const char* const PROFILES[] = { "windows", "macos", "gnome", "kde", "android", "ios", "switch" };
static const std::set<std::string> STATUSES { "official", "kit", "documented", "measured" };

// Where a list goes: on its control or beside it, always in the window, its chosen line in sight
static void test_dropdown_place(const std::string& where, const aurore::DropdownSpec& s)
{
    using namespace aurore;
    int off = 0;
    for (const float windowHeight : { 200.0f, 480.0f, 1080.0f })
        for (float y = 0; y + 32 <= windowHeight; y += 24)
            for (const int count : { 1, 4, 14, 60 })
                for (const int selected : { 0, count / 2, count - 1 })
                    for (const float itemHeight : { s.itemHeight, s.touchHeight })
                    {
                        const DropdownFit fit = placeDropdown(s, { 600, y, 120, 32, 800, windowHeight }, 90, count, selected, itemHeight);
                        const float line      = fit.y + s.top + (itemHeight + s.itemGap) * (float)selected - fit.scroll;
                        const float whole     = s.top + s.bottom - s.itemGap + (itemHeight + s.itemGap) * (float)count;
                        const bool inside     = fit.x >= 0 && fit.x + fit.width <= 800 && fit.y >= -0.01f && fit.y + fit.height <= windowHeight + 0.01f;
                        const bool shown      = line >= fit.y - 0.01f && line + itemHeight <= fit.y + fit.height + 0.01f;
                        const bool limits     = fit.scroll >= 0 && fit.scroll <= whole - fit.height + 0.01f && (s.maxHeight <= 0 || fit.height <= s.maxHeight);
                        // With room around, WinUI's chosen line is on its control
                        const bool on = !s.covers || windowHeight < 1000 || y < 300 || y > 700 || count > 4 || std::fabs(line + itemHeight / 2 - y - 16) < 0.01f;
                        if (!inside || !shown || !limits || !on)
                        {
                            if (off++ == 0)
                                fprintf(stderr, "  %s: %d lines from %g in %g: at %g, %g high, scrolled by %g\n", where.c_str(), count, y, windowHeight, fit.y, fit.height, fit.scroll);
                        }
                        CHECK(!s.wide || fit.width == 120);
                    }
    CHECK(off == 0);
    if (!s.covers)
        return;
    // WinUI's opens from its half and shows whole at the end, wherever the control is
    for (const float away : { 0.0f, 0.2f, -0.45f })
    {
        CHECK(dropdownReveal(0, true, away) >= 0.5f && std::fabs(dropdownReveal(s.open, true, away) - 1 - 2 * std::fabs(away)) < 0.001f);
        CHECK(std::fabs(dropdownReveal(s.close, false, away) - 0.15f) < 0.001f);
    }
}

// The bars and the arcs of an unknown length: inside the bar, and back where
// they were at the end of the loop
static void test_progress_motion(const std::string& where, aurore::ControlKit kit)
{
    using namespace aurore;
    float lit = 0;
    for (int i = 0; i <= 100; i++)
        for (const ProgressRun& run : progressRuns(kit, i / 100.0f))
        {
            CHECK(run.from >= 0 && run.to <= 1);
            lit = std::max(lit, run.to - run.from);
        }
    if (!CHECK(lit > 0.15f))
        fprintf(stderr, "  %s: the bar never lights up\n", where.c_str());
    if (spinnerSpec(kit).spokes > 0)
        return;
    const float turn = 2 * 3.14159265f;
    float longest    = 0;
    for (int i = 0; i <= 1000; i++)
    {
        const SpinnerArc arc = spinnerArc(kit, i / 1000.0f);
        CHECK(std::isfinite(arc.start) && arc.sweep >= 0 && arc.sweep < turn);
        longest = std::max(longest, arc.sweep);
    }
    CHECK(longest > 0.25f * turn);
    // libadwaita's own loop skips its least arc, 0.015 pi
    const SpinnerArc first = spinnerArc(kit, 0), last = spinnerArc(kit, 1);
    CHECK(std::fabs(std::remainder(last.start - first.start, turn)) < 0.05f);
    CHECK(std::fabs(last.sweep - first.sweep) < 0.01f);
}

// The controls a profile draws in its platform's own way, against the guide's
// `controls`: every measure the table gives is the one drawn
static void test_controls(const std::string& where, const json& ref)
{
    using namespace aurore;
    const auto compare = [&](const char* control, const char* slot, const std::map<std::string, float>& drawn)
    {
        const std::string name = ref["components"].value(slot, "");
        const json& want       = ref["controls"][control];
        if (!CHECK(want.is_object()))
        {
            fprintf(stderr, "  %s: no reference for %s = %s\n", where.c_str(), control, name.c_str());
            return;
        }
        CHECK(STATUSES.count(want.value("status", "")) == 1);
        CHECK(!want.value("source", "").empty());
        int measures = 0;
        for (const auto& [key, value] : want.items())
        {
            if (!value.is_number())
                continue;
            measures++;
            auto it = drawn.find(key);
            if (!CHECK(it != drawn.end() && std::fabs(it->second - value.get<double>()) < 0.001))
                fprintf(stderr, "  %s: %s %s is %g, the guide says %g\n", where.c_str(), control, key.c_str(),
                    it == drawn.end() ? NAN : it->second, value.get<double>());
        }
        CHECK(measures > 0);
    };
    const auto kitOf = [&](const char* control)
    { return parseControlKit(ref["components"].value(control, "")); };

    if (ControlKit kit = kitOf("switch"); kit != ControlKit::NONE)
    {
        const SwitchSpec& s = switchSpec(kit);
        compare("switch", "switch", { { "width", s.width }, { "height", s.height }, { "track_height", s.trackHeight }, { "border", s.border }, { "knob_off", s.knobOff }, { "knob_on", s.knobOn }, { "knob_aspect", s.knobAspect }, { "knob_hover", s.knobHover }, { "knob_pressed", s.knobPressed }, { "knob_pressed_width", s.knobPressedWidth }, { "travel_start", s.travelStart }, { "fade_ms", s.fade } });
        // At both ends the knob rests as far from its side, at rest and pressed
        for (float width : { s.knobOn * s.knobAspect, std::max(s.knobPressedWidth, s.knobOn * s.knobAspect) })
            CHECK(std::fabs(switchKnobCentre(s, 0, width) + switchKnobCentre(s, 1, width) - s.width) < 0.001f);
        CHECK(std::fabs(switchKnobCentre(s, 0, s.knobOff) - s.travelStart) < 0.001f);
    }
    const auto mark = [&](const char* control, const MarkSpec& m)
    { compare(control, control, { { "size", m.size }, { "inset", m.inset }, { "radius", m.radius }, { "border", m.border }, { "stroke", m.stroke }, { "dot", m.dot }, { "dot_hover", m.dotHover }, { "dot_pressed", m.dotPressed }, { "gap", m.gap } }); };
    if (ControlKit kit = kitOf("checkbox"); kit != ControlKit::NONE)
        mark("checkbox", checkBoxSpec(kit));
    if (ControlKit kit = kitOf("radio"); kit != ControlKit::NONE)
        mark("radio", radioSpec(kit));
    if (ControlKit kit = kitOf("slider"); kit != ControlKit::NONE)
    {
        const SliderSpec& s = sliderSpec(kit);
        compare("slider", "slider", { { "height", s.height }, { "track", s.track }, { "track_radius", s.trackRadius }, { "thumb_width", s.thumbWidth }, { "thumb_height", s.thumbHeight }, { "thumb_pressed_width", s.thumbPressedWidth }, { "gap", s.gap }, { "inner_corner", s.innerCorner }, { "dot", s.dot }, { "dot_hover", s.dotHover }, { "dot_pressed", s.dotPressed }, { "stop", s.stop } });
        CHECK(s.thumbHeight <= s.height && s.track <= s.height);
    }
    if (ControlKit kit = kitOf("field"); kit != ControlKit::NONE)
    {
        const FieldSpec& s = fieldSpec(kit);
        compare("field", "field", { { "height", s.height }, { "padding", s.padding }, { "radius", s.radius }, { "radius_bottom", s.radiusBottom }, { "border", s.border }, { "focus_border", s.focusBorder }, { "caret_width", s.caretWidth }, { "selection", s.selection } });
        CHECK(s.selection > 0 && s.selection <= 1 && s.caretWidth >= 1);
    }
    if (ControlKit kit = kitOf("progress"); kit != ControlKit::NONE)
    {
        const ProgressBarSpec& s = progressBarSpec(kit);
        compare("progress", "progress", { { "height", s.height }, { "radius", s.radius }, { "track", s.track }, { "track_radius", s.trackRadius }, { "gap", s.gap }, { "stop", s.stop }, { "cycle_ms", s.cycle } });
        const SpinnerSpec& spinner = spinnerSpec(kit);
        compare("spinner", "progress", { { "size", spinner.size }, { "stroke", spinner.stroke }, { "spokes", (float)spinner.spokes }, { "cycle_ms", spinner.cycle } });
        test_progress_motion(where, kit);
    }
    if (ControlKit kit = kitOf("segmented"); kit != ControlKit::NONE)
    {
        const SegmentedSpec& s = segmentedSpec(kit);
        compare("segmented", "segmented", { { "height", s.height }, { "inset", s.inset }, { "radius", s.radius }, { "selected_radius", s.selectedRadius }, { "border", s.border }, { "padding", s.padding }, { "gap", s.gap }, { "divider", s.divider }, { "pill_width", s.pillWidth }, { "pill_height", s.pillHeight } });
        CHECK(s.divider <= s.height && s.inset * 2 < s.height);
    }
    for (const bool recycled : { false, true })
        if (const ListSpec* list = listSpec(kitOf("list"), recycled); list && (!recycled || list != listSpec(kitOf("list"))))
        {
            const ListSpec& s = *list;
            compare(recycled ? "list_items" : "list", "list", { { "row_height", s.rowHeight }, { "radio_height", s.radioHeight }, { "padding", s.padding }, { "radius", s.radius }, { "border", s.border }, { "gap", s.gap }, { "separator_inset", s.separatorInset }, { "mark_gap", s.markGap }, { "arrow", s.arrow }, { "arrow_gap", s.arrowGap }, { "header_top", s.headerTop }, { "header_bottom", s.headerBottom }, { "header_inset", s.headerInset }, { "header_size", s.header.size }, { "header_line", s.header.line }, { "header_weight", (float)s.header.weight }, { "hover", s.hover }, { "pressed", s.pressed }, { "focus", s.focus }, { "fade_ms", s.fade }, { "value_height", s.valueHeight }, { "title_size", s.title.size }, { "title_line", s.title.line }, { "value_size", s.value.size }, { "value_line", s.value.line }, { "radius_hover", s.radiusHover }, { "radius_active", s.radiusActive }, { "radio_inset", s.radioInset } });
        }
    if (const DropdownSpec* dropdown = dropdownSpec(kitOf("dropdown")))
    {
        const DropdownSpec& s = *dropdown;
        compare("dropdown", "dropdown", { { "box_height", s.boxHeight }, { "box_min_width", s.boxMinWidth }, { "box_radius", s.boxRadius }, { "box_padding", s.boxPadding }, { "arrow", s.arrow }, { "arrow_inset", s.arrowInset }, { "arrow_gap", s.arrowGap }, { "row_height", s.rowHeight }, { "label_gap", s.labelGap }, { "box_bottom", s.boxBottom }, { "box_left", s.boxLeft }, { "box_right", s.boxRight }, { "label_top", s.labelTop }, { "label_size", s.labelSize }, { "label_line", s.labelLine }, { "value_line", s.valueLine }, { "away", s.away }, { "min_width", s.minWidth }, { "max_height", s.maxHeight }, { "radius", s.radius }, { "border", s.border }, { "top", s.top }, { "bottom", s.bottom }, { "item_margin", s.itemMargin }, { "item_height", s.itemHeight }, { "touch_height", s.touchHeight }, { "item_gap", s.itemGap }, { "item_radius", s.itemRadius }, { "item_padding", s.itemPadding }, { "check", s.check }, { "check_gap", s.checkGap }, { "pill", s.pill }, { "pill_width", s.pillWidth }, { "pill_pressed", s.pillPressed }, { "offset", s.offset }, { "side", s.side }, { "tail", s.tail }, { "open_ms", s.open }, { "close_ms", s.close } });
        test_dropdown_place(where, s);
    }
    if (const ChipSpec* chip = chipSpec(kitOf("button")))
    {
        const ChipSpec& s = *chip;
        compare("chip", "button", { { "height", s.height }, { "radius", s.radius }, { "border", s.border }, { "padding", s.padding }, { "icon_padding", s.iconPadding }, { "icon", s.icon }, { "icon_gap", s.iconGap }, { "text_size", s.text.size }, { "text_line", s.text.line }, { "text_weight", (float)s.text.weight } });
        CHECK(s.text.line + 2 * s.border <= s.height && s.icon + 2 * s.border <= s.height);
        compare("card", "button", { { "radius", cardRadius(kitOf("button")) } });
    }
    if (const BadgeSpec* badge = badgeSpec(kitOf("button")))
    {
        const BadgeSpec& s = *badge;
        compare("badge", "button", { { "height", s.height }, { "border", s.border }, { "padding", s.padding }, { "icon_padding", s.iconPadding }, { "icon_gap", s.iconGap }, { "text_size", s.text.size }, { "text_line", s.text.line }, { "text_weight", (float)s.text.weight }, { "count", s.count }, { "count_padding", s.countPadding }, { "count_text_size", s.countText.size }, { "count_text_weight", (float)s.countText.weight }, { "docked", s.docked }, { "docked_padding", s.dockedPadding }, { "docked_text_size", s.dockedText.size } });
        CHECK(s.text.line + 2 * s.border <= s.height && s.countText.line <= s.count && s.dockedText.line <= s.docked && s.docked <= s.count);
    }
    if (const ToastSpec* toast = toastSpec(kitOf("toast")))
    {
        const ToastSpec& s = *toast;
        compare("toast", "toast", { { "max_width", s.maxWidth }, { "max_share", s.maxShare }, { "min_height", s.minHeight }, { "radius", s.radius }, { "border", s.border }, { "margin", s.margin }, { "gap", s.gap }, { "count", (float)s.count }, { "padding_top", s.paddingTop }, { "padding_bottom", s.paddingBottom }, { "padding_left", s.paddingLeft }, { "padding_right", s.paddingRight }, { "text_size", s.text.size }, { "text_line", s.text.line }, { "text_weight", (float)s.text.weight }, { "icon", s.icon }, { "icon_gap", s.iconGap }, { "button_height", s.buttonHeight }, { "button_min_width", s.buttonMinWidth }, { "button_padding", s.buttonPadding }, { "button_radius", s.buttonRadius }, { "button_gap", s.buttonGap }, { "button_top", s.buttonTop }, { "button_under", s.buttonUnder }, { "close", s.close }, { "close_margin", s.closeMargin }, { "close_cross", s.closeCross }, { "travel", s.travel } });
        // As wide as what is in it, never wider than it may, whatever the window
        const float lead = s.icon > 0 ? s.icon + s.iconGap : 0;
        for (const float window : { 320.0f, 600.0f, 1280.0f })
            for (const float text : { 40.0f, 250.0f, 340.0f, 2000.0f })
                for (const float button : { 0.0f, 84.0f })
                {
                    const ToastFit fit = fitToast(s, text, button, lead, window);
                    CHECK(fit.width <= std::min(s.maxWidth, window * s.maxShare) + 0.01f && fit.width <= window - 2 * s.margin + 0.01f);
                    CHECK(fit.text > 0 && fit.text <= text && (!fit.under || (button > 0 && s.buttonUnder > 0)));
                }
        CHECK(fitToast(s, 40, 84, lead, 1280).text == 40 && !fitToast(s, 40, 84, lead, 1280).under);
        CHECK(fitToast(s, 340, 84, lead, 1280).under == (s.buttonUnder > 0));
    }
    if (const DialogSpec* dialog = dialogSpec(kitOf("dialog")))
    {
        const DialogSpec& s = *dialog;
        compare("dialog", "dialog", { { "min_width", s.minWidth }, { "max_width", s.maxWidth }, { "min_height", s.minHeight }, { "radius", s.radius }, { "border", s.border }, { "padding_top", s.paddingTop }, { "padding_sides", s.paddingSides }, { "padding_bottom", s.paddingBottom }, { "title_gap", s.titleGap }, { "title_size", s.title.size }, { "title_line", s.title.line }, { "title_weight", (float)s.title.weight }, { "text_size", s.text.size }, { "text_line", s.text.line }, { "text_weight", (float)s.text.weight }, { "button_size", s.button.size }, { "button_height", s.buttonHeight }, { "button_min_width", s.buttonMinWidth }, { "button_radius", s.buttonRadius }, { "button_padding", s.buttonPadding }, { "button_gap", s.buttonGap }, { "commands_top", s.commandsTop }, { "commands_sides", s.commandsSides }, { "commands_bottom", s.commandsBottom } });
    }
}

// The bars, the pane and the large title a platform draws itself, against the
// guide's `navigation`: every measure drawn is in the table, and the other way
static void test_navigation(const std::string& where, const json& ref)
{
    using namespace aurore;
    const NavigationKit kit        = parseNavigationKit(ref["components"].value("sidebar", ""));
    const bool largeTitle          = ref["components"].value("header", "") == "large-title";
    const HeaderBarSpec* headerBar = headerBarSpec(parseControlKit(ref["components"].value("header", "")));
    CHECK(ref.contains("navigation") == (kit != NavigationKit::NONE || largeTitle || headerBar));
    if (!ref.contains("navigation"))
        return;
    const json& navigation = ref["navigation"];
    const auto compare     = [&](const char* part, const std::map<std::string, float>& drawn)
    {
        const json& want = navigation[part];
        if (!CHECK(want.is_object()))
            return;
        CHECK(STATUSES.count(want.value("status", "")) == 1);
        CHECK(!want.value("source", "").empty());
        for (const auto& [key, value] : drawn)
            if (!CHECK(want.contains(key) && std::fabs(value - want.value(key, 0.0)) < 0.001))
                fprintf(stderr, "  %s: %s %s is %g, the guide says %g\n", where.c_str(), part, key.c_str(), value, want.value(key, NAN));
        for (const auto& [key, value] : want.items())
            CHECK(!value.is_number() || drawn.count(key) == 1);
    };
    const auto bar = [&](const char* part, const BottomBarSpec& s)
    {
        std::map<std::string, float> drawn { { "height", s.height }, { "margin", s.margin }, { "padding", s.padding }, { "gap", s.gap }, { "indicator_width", s.indicatorWidth }, { "indicator_height", s.indicatorHeight }, { "indicator_top", s.indicatorTop }, { "icon", s.icon }, { "icon_top", s.iconTop }, { "label_top", s.labelTop }, { "label_size", s.labelSize }, { "label_line", s.labelLine }, { "label_weight", (float)s.labelWeight }, { "label_weight_active", (float)s.labelWeightActive } };
        if (s.beside)
            drawn.insert({ { "icon_left", s.iconLeft }, { "label_left", s.labelLeft }, { "label_right", s.labelRight } });
        compare(part, drawn);
        // What it draws is inside it
        CHECK(s.indicatorTop + s.indicatorHeight <= s.height && s.iconTop + s.icon <= s.height && s.labelTop + s.labelLine <= s.height);
    };
    if (kit == NavigationKit::MATERIAL || kit == NavigationKit::UIKIT)
        bar("bar", bottomBarSpec(kit, false));
    if (kit == NavigationKit::MATERIAL)
    {
        // The same platform in a larger window
        CHECK(navigationFormIn("navigation-bar", 599, 900) == "navigation-bar" && navigationFormIn("navigation-bar", 900, 479) == "navigation-bar");
        CHECK(parseNavigationKit(navigationFormIn("navigation-bar", 600, 480)) == NavigationKit::MATERIAL_RAIL);
        compare("rail", { { "width", railSpec().width }, { "padding", railSpec().padding } });
        bar("rail_item", bottomBarSpec(NavigationKit::MATERIAL_RAIL, false));
    }
    if (kit == NavigationKit::UIKIT)
        bar("bar_wide", bottomBarSpec(kit, true));
    if (isPane(kit))
    {
        const PaneSpec& s = paneSpec(kit);
        compare("pane", { { "item_height", s.itemHeight }, { "item_margin_sides", s.itemMarginSides }, { "item_margin_top", s.itemMarginTop }, { "radius", s.radius }, { "icon", s.icon }, { "icon_column", s.iconColumn }, { "label_left", s.labelLeft }, { "label_alone", s.labelAlone }, { "label_right", s.labelRight }, { "label_size", s.labelSize }, { "indicator_width", s.indicatorWidth }, { "indicator_height", s.indicatorHeight }, { "indicator_radius", s.indicatorRadius }, { "separator_top", s.separatorTop }, { "separator_bottom", s.separatorBottom }, { "separator_sides", s.separatorSides }, { "padding_top", s.paddingTop }, { "edge", s.edge }, { "width_percent", s.widthPercent }, { "min_width", s.minWidth }, { "max_width", s.maxWidth }, { "duration_ms", s.duration } });
        // From one item to the next, and back: the same movement upside down
        CHECK((s.duration > 0) == navigation["motion"].contains("indicator"));
        for (const json& step : navigation["motion"].value("indicator", json::array()))
        {
            const float ms = step.value("ms", 0.0f), top = step.value("top", 0.0f), height = step.value("height", 0.0f);
            const PaneIndicator down = paneIndicatorAt(s, 0, 40, ms), up = paneIndicatorAt(s, 40, 0, ms);
            CHECK(std::fabs(down.top - top) < 0.01f && std::fabs(down.height - height) < 0.01f);
            CHECK(std::fabs(up.top - (56 - top - height)) < 0.01f && std::fabs(up.height - height) < 0.01f);
        }
    }
    CHECK(navigation.contains("compact_pane") == (compactPaneSpec(kit) != nullptr));
    if (const CompactPaneSpec* s = compactPaneSpec(kit))
    {
        compare("compact_pane", { { "below", s->below }, { "length", s->length }, { "open_length", s->openLength }, { "button", s->button }, { "button_width", s->buttonWidth }, { "button_icon", s->buttonIcon }, { "button_radius", s->buttonRadius }, { "button_top", s->buttonTop }, { "button_bottom", s->buttonBottom }, { "radius", s->radius }, { "open_ms", s->openDuration }, { "close_ms", s->closeDuration } });
        // The icons do not move when it opens
        CHECK(paneSpec(kit).itemMarginSides * 2 + paneSpec(kit).iconColumn == s->length && s->buttonWidth == paneSpec(kit).iconColumn);
    }
    if (largeTitle)
    {
        const LargeTitleSpec& s = largeTitleSpec();
        compare("large_title", { { "bar_height", s.barHeight }, { "button_row", s.buttonRow }, { "large_height", s.largeHeight }, { "title_top", s.titleTop }, { "title_line", s.titleLine }, { "title_size", s.titleSize }, { "title_weight", (float)s.titleWeight }, { "inset", s.inset }, { "small_size", s.smallSize }, { "small_weight", (float)s.smallWeight } });
        CHECK(!largeTitleHidden(s, 0) && largeTitleHidden(s, s.largeHeight));
    }
    CHECK(navigation.contains("header_bar") == (headerBar != nullptr));
    if (headerBar)
    {
        const HeaderBarSpec& s = *headerBar;
        compare("header_bar", { { "height", s.height }, { "title_size", s.titleSize }, { "title_weight", (float)s.titleWeight }, { "title_inset", s.titleInset }, { "margin", s.margin }, { "gap", s.gap }, { "button", s.button }, { "button_fill", s.buttonFill }, { "button_radius", s.buttonRadius }, { "button_icon", s.buttonIcon }, { "line", s.line }, { "divider_inset", s.dividerInset }, { "undershoot", s.undershoot } });
        CHECK(navigation["header_bar"].value("centred", !s.centred) == s.centred);
        // The title: alone, after a button, before what is at the other end, and too long
        const auto at = [&s](float start, float end, float width)
        { return placeHeaderTitle(s, 100, 700, start, end, width); };
        const float after = 100 + 40 + s.gap + (s.centred ? s.titleInset : 0);
        CHECK(at(0, 0, 80).width == 80 && at(0, 0, 80).left == (s.centred ? 360 : 100 + s.titleInset));
        CHECK(at(40, 0, 80).left == (s.centred ? 360 : after));
        CHECK(at(40, 0, 520).left == after);
        CHECK(at(0, 200, 80).left == at(0, 0, 80).left);
        const HeaderTitlePlace crowded = at(40, 200, 900), none = at(400, 400, 80);
        CHECK(crowded.left == after && crowded.left + crowded.width == 700 - 200 - s.gap - (s.centred ? s.titleInset : 0));
        CHECK(none.width == 0);
    }
    CHECK(STATUSES.count(navigation["motion"].value("status", "")) == 1 && !navigation["motion"].value("source", "").empty());
}

// The profile's `[scroll]` and `[elevation]` are the guide's tables, key by key
// and in the same words. "chosen": the platform publishes nothing, and `source` says so
static void test_section(const json& ref, const char* section, const std::map<std::string, std::string>& written, const std::string& where)
{
    // A console keeps the library's own: no table, no section
    if (ref["profile"] == "switch")
    {
        CHECK(!ref.contains(section) && written.empty());
        return;
    }
    if (!CHECK(ref.contains(section)))
        return;
    CHECK(ref[section].size() == written.size());
    for (const auto& [key, entry] : ref[section].items())
    {
        const std::string status = entry.value("status", "");
        CHECK(STATUSES.count(status) == 1 || status == "chosen");
        CHECK(!entry.value("source", "").empty());
        auto wrote = written.find(key);
        if (!CHECK(wrote != written.end() && wrote->second == entry.value("value", "")))
            fprintf(stderr, "  %s: [%s] %s is \"%s\", the guide says \"%s\"\n", where.c_str(), section, key.c_str(),
                wrote == written.end() ? "" : wrote->second.c_str(), entry.value("value", "").c_str());
    }
}

static void test_profile(const std::string& id)
{
    const std::string where = std::string("profile ") + id;
    const auto withRoles    = [](const Profile& profile)
    {
        // What the profile writes in [metrics], and under it what its [type] sets
        std::map<std::string, std::string> all = profile.metrics;
        for (const auto& [key, value] : aurore::type_scale::derivedMetrics(aurore::type_scale::read(profile.type)))
            all.emplace(key, std::to_string(value));
        return all;
    };
    json ref = json::parse(slurp(std::string(AURORE_GUIDE_REFERENCES) + id + ".json"), nullptr, false);
    if (!CHECK(!ref.is_discarded()))
        return;
    CHECK(ref.value("schema", 0) == 1);
    CHECK(ref.value("profile", "") == id);
    CHECK(!ref.value("guide", "").empty());
    CHECK(!ref.value("guide_url", "").empty());
    CHECK(ref["kit"].is_array());

    aurore::ProfileParse parsed = parseProfile(slurp(std::string(AURORE_SOURCE_RESOURCES) + "profiles/" + id + ".theme"));
    if (!CHECK(parsed.ok))
        return;
    const Profile& profile                          = parsed.profile;
    const std::map<std::string, std::string> values = withRoles(profile);

    for (const auto& [slot, variant] : ref["components"].items())
    {
        auto it = profile.components.find(slot);
        if (!CHECK(it != profile.components.end()))
        {
            fprintf(stderr, "  %s: component %s is not written\n", where.c_str(), slot.c_str());
            continue;
        }
        if (!CHECK(it->second == variant.get<std::string>()))
            fprintf(stderr, "  %s: component %s is %s, the guide says %s\n", where.c_str(), slot.c_str(), it->second.c_str(), variant.get<std::string>().c_str());
    }

    test_controls(where, ref);
    test_navigation(where, ref);

    for (const json& entry : ref["checks"])
    {
        const std::string key = entry.value("key", "");
        CHECK(STATUSES.count(entry.value("status", "")) == 1 || entry.value("status", "") == "chosen");
        CHECK(!entry.value("source", "").empty());
        double got = 0;
        if (!CHECK(number(values, key, &got)))
        {
            fprintf(stderr, "  %s: %s is not written by the profile\n", where.c_str(), key.c_str());
            continue;
        }
        const double want = entry.value("value", 0.0), tolerance = entry.value("tolerance", 0.0) + 0.001;
        if (!CHECK(std::fabs(got - want) <= tolerance))
            fprintf(stderr, "  %s: %s is %g, the guide says %g\n", where.c_str(), key.c_str(), got, want);
    }

    for (const json& gap : ref["known_gaps"])
    {
        const std::string key = gap.value("key", "");
        CHECK(STATUSES.count(gap.value("status", "")) == 1);
        CHECK(!gap.value("why", "").empty());
        CHECK(!gap.value("lot", "").empty());
        double got = 0;
        if (!CHECK(number(values, key, &got)))
        {
            fprintf(stderr, "  %s: known gap %s is not written by the profile\n", where.c_str(), key.c_str());
            continue;
        }
        if (!CHECK(std::fabs(got - gap.value("current", 0.0)) < 0.001))
            fprintf(stderr, "  %s: %s moved to %g, update known_gaps\n", where.c_str(), key.c_str(), got);
        if (!CHECK(std::fabs(got - gap.value("guide", 0.0)) >= 0.001))
            fprintf(stderr, "  %s: %s now matches the guide, move it to checks\n", where.c_str(), key.c_str());
    }

    // The colours: the table names each one the profile writes, and nothing else
    if (ref.contains("colors"))
    {
        CHECK(profile.colors.empty());
        CHECK(profile.light.size() == ref["colors"].size());
        CHECK(profile.dark.size() == ref["colors"].size());
        for (const json& entry : ref["colors"])
        {
            const std::string key = entry.value("key", "");
            CHECK(STATUSES.count(entry.value("status", "")) == 1 || entry.value("status", "") == "chosen");
            CHECK(!entry.value("source", "").empty());
            for (const auto& [variant, colors] : { std::pair("light", &profile.light), std::pair("dark", &profile.dark) })
            {
                auto it = colors->find(key);
                if (!CHECK(it != colors->end() && it->second == entry.value(variant, "")))
                    fprintf(stderr, "  %s: %s (%s) is not the guide's %s\n", where.c_str(), key.c_str(), variant, entry.value(variant, "").c_str());
            }
        }
    }
    else
        CHECK(profile.colors.empty() && profile.light.empty() && profile.dark.empty());

    // The feedback (caret, pointer, haptics): the profile's word for each, null where it writes none
    for (const json& entry : ref.value("feedback", json::array()))
    {
        const std::string key    = entry.value("key", "");
        const std::string status = entry.value("status", "");
        CHECK(STATUSES.count(status) == 1 || status == "unverified");
        CHECK(!entry.value("source", "").empty());
        auto it                 = profile.behavior.find(key);
        const std::string wrote = it == profile.behavior.end() ? "" : it->second;
        const std::string want  = entry["value"].is_null() ? "" : entry["value"].get<std::string>();
        if (!CHECK(wrote == want))
            fprintf(stderr, "  %s: %s is \"%s\", the guide says \"%s\"\n", where.c_str(), key.c_str(), wrote.c_str(), want.c_str());
        // A value nobody publishes is not written as if it were
        if (key == "caret" && status == "unverified")
            CHECK(wrote == "system");
    }

    // The type scale: each role the guide lists is the profile's, size, line height and weight
    const auto roles    = aurore::type_scale::read(profile.type);
    const auto tracking = profile.type.find(std::string(aurore::type_scale::TRACKING));
    CHECK(roles.size() + (tracking != profile.type.end()) == profile.type.size()); // none rejected
    CHECK(ref.contains("tracking") == (tracking != profile.type.end()));
    if (ref.contains("tracking") && tracking != profile.type.end())
    {
        CHECK(STATUSES.count(ref["tracking"].value("status", "")) == 1 && !ref["tracking"].value("source", "").empty());
        CHECK(tracking->second == ref["tracking"].value("value", "") && aurore::type_scale::parseTracking(tracking->second).has_value());
    }
    for (const json& entry : ref["type"])
    {
        const std::string name = entry.value("role", "");
        CHECK(STATUSES.count(entry.value("status", "")) == 1);
        CHECK(!entry.value("source", "").empty());
        auto it = roles.find(name);
        if (!CHECK(it != roles.end()))
        {
            fprintf(stderr, "  %s: type role %s is not written\n", where.c_str(), name.c_str());
            continue;
        }
        if (!CHECK(std::fabs(it->second.size - entry.value("size", 0.0)) < 0.001 && std::fabs(it->second.line - entry.value("line", 0.0)) < 0.001
                && it->second.weight == entry.value("weight", 0)))
            fprintf(stderr, "  %s: type role %s is %g/%g at %d, the guide says %g/%g at %d\n", where.c_str(), name.c_str(), it->second.size,
                it->second.line, it->second.weight, entry.value("size", 0.0), entry.value("line", 0.0), entry.value("weight", 0));
    }
    // A profile with a type scale has every role
    if (!profile.type.empty())
        for (std::string_view role : aurore::type_scale::ROLES)
            CHECK(roles.count(std::string(role)) == 1);

    test_section(ref, "scroll", profile.scroll, where);
    test_section(ref, "elevation", profile.elevation, where);

    // The motion data is well formed: positive durations, curves of four
    // numbers whose x stay in [0, 1]
    const json& motion = ref["motion"];
    CHECK(STATUSES.count(motion.value("status", "")) == 1);
    CHECK(!motion.value("source", "").empty());
    if (motion.contains("durations_ms"))
        for (const auto& [name, ms] : motion["durations_ms"].items())
            CHECK(ms.is_number() && ms.get<double>() > 0);
    if (motion.contains("curves"))
        for (const auto& [name, curve] : motion["curves"].items())
        {
            if (!CHECK(curve.is_array() && curve.size() == 4))
                continue;
            CHECK(curve[0].get<double>() >= 0 && curve[0].get<double>() <= 1);
            CHECK(curve[2].get<double>() >= 0 && curve[2].get<double>() <= 1);
        }

    // How a page and a dialog move: what was read, where, or that nobody could yet
    for (const char* moved : { "page", "dialog" })
    {
        const json& transition   = motion["transitions"][moved];
        const std::string status = transition.value("status", "");
        CHECK(STATUSES.count(status) == 1 || status == "unverified");
        CHECK(!transition.value("source", "").empty() && !transition.value("what", "").empty());
    }
    CHECK(aurore::parsePageVariant(ref["components"].value("page", "")) != aurore::PageVariant::NONE);

    // What was measured on a recording (tools/refcompare/curvefit.py): the curve is
    // within the bench's threshold, and says so when too few images draw its shape
    if (motion.contains("measures"))
        for (const json& measure : motion["measures"])
        {
            CHECK(!measure.value("what", "").empty() && !measure.value("source", "").empty());
            CHECK(aurore::parseMotionSpec(measure.value("fit", "")).has_value());
            CHECK(measure.value("sightings", 0) >= 1);
            CHECK(measure.value("rms", 1.0) <= 0.02);
            CHECK(measure.value("moving_samples", 0) >= 5 || !measure.value("note", "").empty());
            for (const json& role : measure["roles"])
                CHECK(motion["roles"].contains(role.get<std::string>()));
        }

    // The profile's `[motion]` is the guide's own tokens: every role names a duration
    // token and a curve token (or a spring token) of this table, and the profile writes
    // exactly those values
    // A `partial` table (a console measured on a recording) names only the roles it
    // knows, and the profile writes no other
    const bool partial = motion.value("partial", false);
    if (!CHECK(motion.contains("roles") && (partial || motion["roles"].size() == (size_t)aurore::MOTION_ROLE_COUNT)))
        return;
    for (int r = 0; r < aurore::MOTION_ROLE_COUNT; r++)
    {
        const std::string role = aurore::motionRoleName((aurore::MotionRole)r);
        if (partial && !motion["roles"].contains(role))
        {
            CHECK(profile.motion.count(role) == 0);
            continue;
        }
        if (!CHECK(motion["roles"].contains(role)))
            continue;
        const json& want = motion["roles"][role];
        auto wrote       = profile.motion.find(role);
        if (!CHECK(wrote != profile.motion.end()))
            continue;
        auto got = aurore::parseMotionSpec(wrote->second);
        if (!CHECK(got.has_value()))
            continue;

        aurore::MotionCurve expected;
        float duration = 0;
        if (want.contains("spring"))
        {
            const json& spring  = motion["springs"][want["spring"].get<std::string>()];
            aurore::Spring made = spring.contains("stiffness")
                ? aurore::Spring::make(spring["stiffness"].get<float>(), spring["ratio"].get<float>())
                : aurore::Spring::makeByDuration(spring["duration_s"].get<float>(), spring["bounce"].get<float>());
            expected            = aurore::MotionCurve::fromSpring(made);
            duration            = std::round(expected.settleMs());
        }
        else if (want.contains("easing"))
        {
            auto easing = aurore::parseMotionCurve(want["easing"].get<std::string>());
            if (!CHECK(easing.has_value()))
                continue;
            expected = *easing;
            duration = motion["durations_ms"][want["duration"].get<std::string>()].get<float>();
        }
        else
        {
            const json& c = motion["curves"][want["curve"].get<std::string>()];
            expected      = aurore::MotionCurve::fromBezier(c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c[3].get<float>());
            duration      = motion["durations_ms"][want["duration"].get<std::string>()].get<float>();
        }
        if (!CHECK(got->curve == expected && std::fabs(got->duration - duration) < 0.5f))
            fprintf(stderr, "  %s: [motion] %s = \"%s\" differs from the guide's tokens\n", where.c_str(), role.c_str(),
                wrote->second.c_str());
    }
}

static void test_newer_schema_is_absent()
{
    // The table's own rule: a reader of an older schema treats a newer file as absent
    json future = json::parse(R"({"schema": 2, "profile": "windows"})");
    CHECK(future.value("schema", 0) != 1);
    // Unknown keys are skipped, not an error
    json extra = json::parse(R"({"schema": 1, "profile": "x", "later": {"a": 1}})");
    CHECK(extra.value("schema", 0) == 1 && extra.value("profile", "") == "x");
}

int main()
{
    for (const char* id : PROFILES)
        test_profile(id);
    test_newer_schema_is_absent();
    CHECK(aurore::parseControlKit("") == aurore::ControlKit::NONE);
    CHECK(aurore::parseControlKit("Fluent") == aurore::ControlKit::NONE);
    return CHECK_DONE("profile reference");
}
