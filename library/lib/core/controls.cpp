// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/controls.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>

#include <aurore/core/curve.hpp>

namespace aurore
{

namespace
{
    // In the order of ControlKit, NONE left out. Where each value was read is
    // in tests/references/guides/<profile>.json, under "controls".

    constexpr SwitchSpec SWITCHES[] = {
        { .width = 40, .height = 20, .trackHeight = 20, .border = 1, .knobOff = 12, .knobOn = 12, .knobAspect = 1, .knobHover = 14, .knobPressed = 14, .knobPressedWidth = 17, .travelStart = 10, .fade = 83 },
        { .width = 38, .height = 22, .trackHeight = 22, .border = 0, .knobOff = 20, .knobOn = 20, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 11, .fade = -1 },
        { .width = 64, .height = 28, .trackHeight = 28, .border = 0, .knobOff = 24, .knobOn = 24, .knobAspect = 39.0f / 24.0f, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 21.5f, .fade = -1 },
        { .width = 52, .height = 32, .trackHeight = 32, .border = 2, .knobOff = 16, .knobOn = 24, .knobAspect = 1, .knobHover = 0, .knobPressed = 28, .knobPressedWidth = 28, .travelStart = 16, .fade = 0 },
        { .width = 46, .height = 26, .trackHeight = 26, .border = 0, .knobOff = 20, .knobOn = 20, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 13, .fade = 200 },
        { .width = 36, .height = 18, .trackHeight = 12, .border = 1, .knobOff = 18, .knobOn = 18, .knobAspect = 1, .knobHover = 0, .knobPressed = 0, .knobPressedWidth = 0, .travelStart = 9, .fade = -1 },
    };

    constexpr MarkSpec CHECK_BOXES[] = {
        { .size = 20, .inset = 0, .radius = 4, .border = 1, .stroke = 1.25f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = true, .onlyWhenOn = false },
        { .size = 16, .inset = 0, .radius = 5, .border = 0, .stroke = 1.7f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 6, .leading = true, .onlyWhenOn = false },
        { .size = 22, .inset = 0, .radius = 0, .border = 0, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = false, .onlyWhenOn = true },
        { .size = 18, .inset = 0, .radius = 2, .border = 2, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 16, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 0, .radius = 6, .border = 2, .stroke = 2.5f, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 12, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 2, .radius = 4, .border = 1, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 4, .leading = true, .onlyWhenOn = false },
    };

    constexpr MarkSpec RADIOS[] = {
        { .size = 20, .inset = 0, .radius = 0, .border = 1, .stroke = 0, .dot = 12, .dotHover = 14, .dotPressed = 10, .gap = 8, .leading = true, .onlyWhenOn = false },
        { .size = 16, .inset = 0, .radius = 0, .border = 0, .stroke = 0, .dot = 5, .dotHover = 5, .dotPressed = 5, .gap = 6, .leading = true, .onlyWhenOn = false },
        // iOS has no radio button: one of several is a check mark at the end of its line
        { .size = 22, .inset = 0, .radius = 0, .border = 0, .stroke = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .gap = 8, .leading = false, .onlyWhenOn = true },
        { .size = 20, .inset = 0, .radius = 0, .border = 2, .stroke = 0, .dot = 12, .dotHover = 12, .dotPressed = 12, .gap = 16, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 0, .radius = 0, .border = 2, .stroke = 0, .dot = 8, .dotHover = 8, .dotPressed = 8, .gap = 12, .leading = true, .onlyWhenOn = false },
        { .size = 20, .inset = 2, .radius = 0, .border = 1, .stroke = 0, .dot = 6, .dotHover = 6, .dotPressed = 6, .gap = 4, .leading = true, .onlyWhenOn = false },
    };

    constexpr SliderSpec SLIDERS[] = {
        { .height = 32, .track = 4, .trackRadius = 2, .thumbWidth = 22, .thumbHeight = 22, .thumbPressedWidth = 22, .gap = 0, .innerCorner = 0, .dot = 10.32f, .dotHover = 14, .dotPressed = 8.52f, .stop = 0 },
        { .height = 24, .track = 6, .trackRadius = 3, .thumbWidth = 24, .thumbHeight = 20, .thumbPressedWidth = 24, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 28, .track = 6, .trackRadius = 3, .thumbWidth = 39, .thumbHeight = 24, .thumbPressedWidth = 39, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 44, .track = 16, .trackRadius = 8, .thumbWidth = 4, .thumbHeight = 44, .thumbPressedWidth = 2, .gap = 6, .innerCorner = 2, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 4 },
        { .height = 24, .track = 6, .trackRadius = 3, .thumbWidth = 24, .thumbHeight = 18, .thumbPressedWidth = 24, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
        { .height = 20, .track = 6, .trackRadius = 3, .thumbWidth = 18, .thumbHeight = 18, .thumbPressedWidth = 18, .gap = 0, .innerCorner = 0, .dot = 0, .dotHover = 0, .dotPressed = 0, .stop = 0 },
    };

    constexpr FieldSpec FIELDS[] = {
        { .height = 32, .padding = 10, .radius = 4, .radiusBottom = 4, .border = 1, .focusBorder = 2, .caretWidth = 1, .selection = 1, .inRow = true },
        // A form of macOS or iOS writes the value on the row itself, with no box
        { .height = 21, .padding = 4, .radius = 0, .radiusBottom = 0, .border = 0.5f, .focusBorder = 3, .caretWidth = 2, .selection = 0.3f, .inRow = false },
        { .height = 34, .padding = 7, .radius = 6, .radiusBottom = 6, .border = 0.5f, .focusBorder = 0, .caretWidth = 2, .selection = 0.2f, .inRow = false },
        { .height = 56, .padding = 16, .radius = 4, .radiusBottom = 0, .border = 1, .focusBorder = 2, .caretWidth = 2, .selection = 0.4f, .inRow = false },
        { .height = 34, .padding = 9, .radius = 9, .radiusBottom = 9, .border = 0, .focusBorder = 2, .caretWidth = 1, .selection = 0.3f, .inRow = true },
        { .height = 32, .padding = 6, .radius = 5, .radiusBottom = 5, .border = 1, .focusBorder = 1, .caretWidth = 1, .selection = 1, .inRow = true },
    };

    constexpr ProgressBarSpec PROGRESS_BARS[] = {
        { .height = 3, .radius = 1.5f, .track = 1, .trackRadius = 0.5f, .gap = 0, .stop = 0, .cycle = 2000 },
        { .height = 6, .radius = 3, .track = 6, .trackRadius = 3, .gap = 0, .stop = 0, .cycle = 1500 },
        { .height = 6, .radius = 3, .track = 6, .trackRadius = 3, .gap = 0, .stop = 0, .cycle = 1500 },
        { .height = 4, .radius = 2, .track = 4, .trackRadius = 2, .gap = 4, .stop = 4, .cycle = 1750 },
        { .height = 8, .radius = 4, .track = 8, .trackRadius = 4, .gap = 0, .stop = 0, .cycle = 2000 },
        { .height = 6, .radius = 3, .track = 6, .trackRadius = 3, .gap = 0, .stop = 0, .cycle = 800 },
    };

    constexpr SpinnerSpec SPINNERS[] = {
        { .size = 32, .stroke = 4, .spokes = 0, .cycle = 2000 },
        { .size = 16, .stroke = 2, .spokes = 8, .cycle = 1000 },
        { .size = 16, .stroke = 2, .spokes = 8, .cycle = 1000 },
        { .size = 40, .stroke = 4, .spokes = 0, .cycle = 6000 },
        // 53 turns of 1200 ms: when the turn and the arc's own loop (2.65 pi) meet again
        { .size = 64, .stroke = 8, .spokes = 0, .cycle = 63600 },
        { .size = 36, .stroke = 3, .spokes = 0, .cycle = 2000 },
    };

    constexpr SegmentedSpec SEGMENTED[] = {
        { .height = 40, .inset = 0, .radius = 4, .selectedRadius = 1.5f, .border = 0, .padding = 12, .gap = 0, .divider = 0, .pillWidth = 16, .pillHeight = 3, .slides = false },
        { .height = 22, .inset = 0, .radius = 5, .selectedRadius = 0, .border = 0.5f, .padding = 12, .gap = 0, .divider = 14, .pillWidth = 0, .pillHeight = 0, .slides = false },
        { .height = 32, .inset = 3, .radius = 16, .selectedRadius = 13, .border = 0, .padding = 12, .gap = 0, .divider = 13, .pillWidth = 0, .pillHeight = 0, .slides = true },
        { .height = 40, .inset = 0, .radius = 20, .selectedRadius = 0, .border = 1, .padding = 12, .gap = 0, .divider = 40, .pillWidth = 0, .pillHeight = 0, .slides = false },
        { .height = 34, .inset = 3, .radius = 9, .selectedRadius = 6, .border = 0, .padding = 8, .gap = 3, .divider = 22, .pillWidth = 0, .pillHeight = 0, .slides = false },
        { .height = 36, .inset = 0, .radius = 5, .selectedRadius = 5, .border = 1, .padding = 8, .gap = 4, .divider = 0, .pillWidth = 0, .pillHeight = 0, .slides = true },
    };

    // Not every kit has one: these are found by name (dialogSpec)
    constexpr DialogSpec FLUENT_DIALOG = {
        .minWidth       = 320,
        .maxWidth       = 548,
        .minHeight      = 184,
        .radius         = 8,
        .border         = 1,
        .paddingTop     = 24,
        .paddingSides   = 24,
        .paddingBottom  = 24,
        .titleGap       = 12,
        .title          = { 20, 27, 600 },
        .text           = { 14, 19, 400 },
        .button         = { 14, 19, 400 },
        .buttonHeight   = 32,
        .buttonMinWidth = 0,
        .buttonPadding  = 12,
        .buttonRadius   = 4,
        .buttonGap      = 8,
        .commandsTop    = 24,
        .commandsSides  = 24,
        .commandsBottom = 24,
        .centred        = false,
        .stretched      = true,
        .halfAlone      = true,
        .stacks         = false,
        .cancelLast     = true,
        .layered        = true,
    };
    // 11 pt is 14.67 px, and .title-2 136 % of it. The outline is drawn inside the 32 and the 24
    constexpr DialogSpec ADWAITA_DIALOG = {
        .minWidth       = 300,
        .maxWidth       = 372,
        .minHeight      = 0,
        .radius         = 18,
        .border         = 1,
        .paddingTop     = 31,
        .paddingSides   = 23,
        .paddingBottom  = 9,
        .titleGap       = 10,
        .title          = { 19.95f, 25, 800 },
        .text           = { 14.667f, 21, 400 },
        .button         = { 14.667f, 24, 700 },
        .buttonHeight   = 44,
        .buttonMinWidth = 100,
        .buttonPadding  = 20,
        .buttonRadius   = 12,
        .buttonGap      = 12,
        .commandsTop    = 12,
        .commandsSides  = 23,
        .commandsBottom = 23,
        .centred        = true,
        .stretched      = true,
        .halfAlone      = false,
        .stacks         = true,
        .cancelLast     = false,
        .layered        = false,
    };

    // The outline is inside Kirigami's 8, above and below. Its widest is chosen: a
    // PromptDialog goes as far as the window does
    constexpr DialogSpec BREEZE_DIALOG = {
        .minWidth       = 0,
        .maxWidth       = 540,
        .minHeight      = 0,
        .radius         = 5,
        .border         = 1,
        .paddingTop     = 7,
        .paddingSides   = 8,
        .paddingBottom  = 0,
        .titleGap       = 0,
        .title          = { 18, 25, 400 },
        .text           = { 13, 18, 400 },
        .button         = { 13, 18, 400 },
        .buttonHeight   = 34,
        .buttonMinWidth = 84,
        .buttonPadding  = 7,
        .buttonRadius   = 5,
        .buttonGap      = 6,
        .commandsTop    = 8,
        .commandsSides  = 8,
        .commandsBottom = 7,
        .centred        = false,
        .stretched      = false,
        .halfAlone      = false,
        .stacks         = false,
        .cancelLast     = true,
        .layered        = false,
    };

    // InfoBar.xaml and its resources, at the bottom right as in the sample of the toolkit's
    // StackedNotificationsBehavior, which shows one at a time
    constexpr ToastSpec FLUENT_TOAST = {
        .maxWidth       = 480,
        .maxShare       = 1,
        .minHeight      = 48,
        .radius         = 4,
        .border         = 1,
        .margin         = 24,
        .gap            = 0,
        .count          = 1,
        .paddingTop     = 14,
        .paddingBottom  = 18,
        .paddingLeft    = 16,
        .paddingRight   = 16,
        .text           = { 14, 19, 400 },
        .icon           = 16,
        .iconGap        = 14,
        .buttonHeight   = 32,
        .buttonMinWidth = 0,
        .buttonPadding  = 12,
        .buttonRadius   = 4,
        .buttonGap      = 16,
        .buttonTop      = 8,
        .buttonUnder    = 12,
        .close          = 38,
        .closeMargin    = 5,
        .closeCross     = 11,
        .travel         = 0,
    };

    // WinUI has no chip: its Button and its ToggleButton (ButtonPadding 11 and the outline),
    // the icon 8 before the words as in its gallery
    constexpr ChipSpec FLUENT_CHIP = {
        .height      = 32,
        .radius      = 4,
        .border      = 1,
        .padding     = 12,
        .iconPadding = 12,
        .icon        = 16,
        .iconGap     = 8,
        .text        = { 14, 20, 400 },
    };

    // libadwaita has none either: button.text-button, .image-text-button with an icon
    constexpr ChipSpec ADWAITA_CHIP = {
        .height      = 34,
        .radius      = 9,
        .border      = 0,
        .padding     = 17,
        .iconPadding = 9,
        .icon        = 16,
        .iconGap     = 6,
        .text        = { 15, 20, 700 },
    };

    // Kirigami's Chip
    constexpr ChipSpec BREEZE_CHIP = {
        .height      = 28,
        .radius      = 5,
        .border      = 1,
        .padding     = 8,
        .iconPadding = 4,
        .icon        = 16,
        .iconGap     = 4,
        .text        = { 13, 18, 400 },
    };

    // Fluent 2's Badge (medium), and WinUI's InfoBadge for a count
    constexpr BadgeSpec FLUENT_BADGE = {
        .height        = 20,
        .border        = 1,
        .padding       = 6,
        .iconPadding   = 4,
        .iconGap       = 4,
        .text          = { 12, 16, 600 },
        .count         = 16,
        .countPadding  = 4,
        .countText     = { 11, 15, 400 },
        .docked        = 16,
        .dockedPadding = 4,
        .dockedText    = { 11, 15, 400 },
    };

    // libadwaita's counts: `view-switcher-sidebar .indicator` in a side bar, `indicatorbin.badge` on
    // an icon. It has no word in a badge: the same shape around .caption-heading
    constexpr BadgeSpec ADWAITA_BADGE = {
        .height        = 24,
        .border        = 0,
        .padding       = 10,
        .iconPadding   = 8,
        .iconGap       = 6,
        .text          = { 12, 16, 700 },
        .count         = 20,
        .countPadding  = 6,
        .countText     = { 12.5f, 17, 700 },
        .docked        = 13,
        .dockedPadding = 4,
        .dockedText    = { 9, 12, 700 },
    };

    // Kirigami's Badge. On an icon it would cover it whole: smaller there, in the same proportions
    constexpr BadgeSpec BREEZE_BADGE = {
        .height        = 23,
        .border        = 1,
        .padding       = 8,
        .iconPadding   = 8,
        .iconGap       = 4,
        .text          = { 10.6667f, 15, 700 },
        .count         = 23,
        .countPadding  = 4,
        .countText     = { 10.6667f, 15, 700 },
        .docked        = 18,
        .dockedPadding = 3,
        .dockedText    = { 9, 12, 700 },
    };

    // PassiveNotificationsManager.qml, a grid unit being 18
    constexpr ToastSpec BREEZE_TOAST = {
        .maxWidth       = 450,
        .maxShare       = 1 / 1.5f,
        .minHeight      = 0,
        .radius         = 5,
        .border         = 0,
        .margin         = 8,
        .gap            = 4,
        .count          = 3,
        .paddingTop     = 8,
        .paddingBottom  = 8,
        .paddingLeft    = 8,
        .paddingRight   = 8,
        .text           = { 13, 18, 400 },
        .icon           = 0,
        .iconGap        = 6,
        .buttonHeight   = 34,
        .buttonMinWidth = 84,
        .buttonPadding  = 7,
        .buttonRadius   = 5,
        .buttonGap      = 6,
        .buttonTop      = 0,
        .buttonUnder    = 0,
        .close          = 0,
        .closeMargin    = 0,
        .closeCross     = 0,
        .travel         = 54,
    };

    // A text button keeps 48 for the finger: 4 more above and under its 40, and
    // nothing between two that are one above another
    constexpr DialogSpec MATERIAL_DIALOG = {
        .minWidth       = 280,
        .maxWidth       = 560,
        .minHeight      = 0,
        .radius         = 28,
        .border         = 0,
        .paddingTop     = 24,
        .paddingSides   = 24,
        .paddingBottom  = 0,
        .titleGap       = 16,
        .title          = { 24, 32, 400 },
        .text           = { 14, 20, 400 },
        .button         = { 14, 20, 500 },
        .buttonHeight   = 40,
        .buttonMinWidth = 58,
        .buttonPadding  = 12,
        .buttonRadius   = 20,
        .buttonGap      = 8,
        .commandsTop    = 28,
        .commandsSides  = 24,
        .commandsBottom = 28,
        .centred        = false,
        .stretched      = false,
        .halfAlone      = false,
        .stacks         = true,
        .cancelLast     = false,
        .layered        = false,
        .quietText      = true,
    };

    // SettingsCard, 4 apart
    constexpr ListSpec FLUENT_LIST = {
        .rowHeight = 68, .radioHeight = 68, .padding = 17, .radius = 4, .border = 1, .joined = false, .gap = 4, .separatorInset = 0, .markGap = 0, .arrow = 13, .arrowGap = 14, .headerTop = 30, .headerBottom = 10, .headerInset = 1, .header = { 14, 20, 600 }, .hover = 0, .pressed = 0, .focus = 0, .fade = 83
    };
    // ListViewItem
    constexpr ListSpec FLUENT_ITEMS = {
        .rowHeight = 40, .radioHeight = 40, .padding = 12, .radius = 4, .border = 0, .joined = false, .gap = 0, .separatorInset = 0, .markGap = 0, .arrow = 13, .arrowGap = 14, .headerTop = 30, .headerBottom = 10, .headerInset = 1, .header = { 14, 20, 600 }, .hover = 0, .pressed = 0, .focus = 0, .fade = 0
    };
    constexpr ListSpec ADWAITA_LIST = {
        .rowHeight = 54, .radioHeight = 54, .padding = 14, .radius = 12, .border = 0, .joined = true, .gap = 1, .separatorInset = 0, .markGap = 0, .arrow = 16, .arrowGap = 6, .headerTop = 30, .headerBottom = 14, .headerInset = 0, .header = { 15, 20, 700 }, .hover = 0.03f, .pressed = 0.08f, .focus = 0, .fade = 200
    };
    // The outline is around the rows here: 1 of the 4 and of the 4 under the title is its own
    constexpr ListSpec BREEZE_LIST = {
        .rowHeight = 42, .radioHeight = 47, .padding = 12, .radius = 5, .border = 1, .joined = true, .gap = 1, .separatorInset = 8, .markGap = 8, .arrow = 12, .arrowGap = 4, .headerTop = 13, .headerBottom = 5, .headerInset = 3, .header = { 13, 18, 600 }, .hover = 0.07f, .pressed = 0.2f, .focus = 0.1f, .fade = 100
    };

    // WinUI's ComboBox, 120 wide at least in a SettingsCard
    constexpr DropdownSpec FLUENT_DROPDOWN = {
        .boxHeight   = 32,
        .boxMinWidth = 120,
        .boxRadius   = 4,
        .boxPadding  = 12,
        .arrow       = 12,
        .arrowInset  = 14,
        .arrowGap    = 12,
        .rowHeight   = 0,
        .labelGap    = 0,
        .boxBottom   = 0,
        .boxLeft     = 0,
        .boxRight    = 0,
        .labelTop    = 0,
        .labelSize   = 0,
        .labelLine   = 0,
        .valueLine   = 0,
        .minWidth    = 80,
        .maxHeight   = 504,
        .radius      = 8,
        .border      = 1,
        .top         = 7,
        .bottom      = 7,
        .itemMargin  = 6,
        .itemHeight  = 32,
        .touchHeight = 44,
        .itemGap     = 4,
        .itemRadius  = 3,
        .itemPadding = 11,
        .check       = 0,
        .checkGap    = 0,
        .pill        = 16,
        .pillWidth   = 3,
        .pillPressed = 0.625f,
        .offset      = 0,
        .side        = 0,
        .tail        = 0,
        .covers      = true,
        .wide        = false,
        .away        = 0,
        .open        = 250,
        .close       = 167,
    };
    // AdwComboRow: a popover whose point is under the arrow
    constexpr DropdownSpec ADWAITA_DROPDOWN = {
        .boxHeight   = 0,
        .boxMinWidth = 0,
        .boxRadius   = 0,
        .boxPadding  = 0,
        .arrow       = 16,
        .arrowInset  = 0,
        .arrowGap    = 6,
        .rowHeight   = 0,
        .labelGap    = 0,
        .boxBottom   = 0,
        .boxLeft     = 0,
        .boxRight    = 0,
        .labelTop    = 0,
        .labelSize   = 0,
        .labelLine   = 0,
        .valueLine   = 0,
        .minWidth    = 120,
        .maxHeight   = 400,
        .radius      = 15,
        .border      = 0,
        .top         = 6,
        .bottom      = 6,
        .itemMargin  = 6,
        .itemHeight  = 37,
        .touchHeight = 37,
        .itemGap     = 0,
        .itemRadius  = 9,
        .itemPadding = 12,
        .check       = 16,
        .checkGap    = 6,
        .pill        = 0,
        .pillWidth   = 0,
        .pillPressed = 0,
        .offset      = 0,
        .side        = 0,
        .tail        = 12,
        .covers      = false,
        .wide        = false,
        .away        = 0,
        .open        = 0,
        .close       = 0,
    };
    // FormComboBoxDelegate: the title over the control
    constexpr DropdownSpec BREEZE_DROPDOWN = {
        .boxHeight   = 30,
        .boxMinWidth = 0,
        .boxRadius   = 5,
        .boxPadding  = 6,
        .arrow       = 12,
        .arrowInset  = 5,
        .arrowGap    = 4,
        .rowHeight   = 78,
        .labelGap    = 7,
        .boxBottom   = 13,
        .boxLeft     = 1,
        .boxRight    = 5,
        .labelTop    = 0,
        .labelSize   = 0,
        .labelLine   = 0,
        .valueLine   = 0,
        .minWidth    = 313,
        .maxHeight   = 0,
        .radius      = 5,
        .border      = 1,
        .top         = 4,
        .bottom      = 5,
        .itemMargin  = 4,
        .itemHeight  = 30,
        .touchHeight = 30,
        .itemGap     = 0,
        .itemRadius  = 5,
        .itemPadding = 13,
        .check       = 0,
        .checkGap    = 0,
        .pill        = 0,
        .pillWidth   = 0,
        .pillPressed = 0,
        .offset      = 1,
        .side        = -1,
        .tail        = 0,
        .covers      = false,
        .wide        = false,
        .away        = 0,
        .open        = 100,
        .close       = 100,
    };
    // ExposedDropdownMenuBox around a TextField, and its ExposedDropdownMenu
    constexpr DropdownSpec MATERIAL_DROPDOWN = {
        .boxHeight   = 56,
        .boxMinWidth = 0,
        .boxRadius   = 4,
        .boxPadding  = 16,
        .arrow       = 24,
        .arrowInset  = 12,
        .arrowGap    = 12,
        .rowHeight   = 72,
        .labelGap    = 0,
        .boxBottom   = 8,
        .boxLeft     = 0,
        .boxRight    = 0,
        .labelTop    = 8,
        .labelSize   = 12,
        .labelLine   = 16,
        .valueLine   = 24,
        .minWidth    = 0,
        .maxHeight   = 0,
        .radius      = 4,
        .border      = 0,
        .top         = 8,
        .bottom      = 8,
        .itemMargin  = 0,
        .itemHeight  = 48,
        .touchHeight = 48,
        .itemGap     = 0,
        .itemRadius  = 0,
        .itemPadding = 16,
        .check       = 0,
        .checkGap    = 0,
        .pill        = 0,
        .pillWidth   = 0,
        .pillPressed = 0,
        .offset      = 0,
        .side        = 0,
        .tail        = 0,
        .covers      = false,
        .wide        = true,
        .away        = 48,
        .open        = 156,
        .close       = 156,
    };

    // ListItem, with its value under its title; the title of a group is SettingsLib's
    constexpr ListSpec MATERIAL_LIST = {
        .rowHeight = 56, .radioHeight = 56, .padding = 16, .radius = 4, .border = 0, .joined = false, .gap = 0, .separatorInset = 0, .markGap = 12, .arrow = 24, .arrowGap = 12, .headerTop = 20, .headerBottom = 8, .headerInset = 16, .header = { 12, 16, 500 }, .hover = 0, .pressed = 0, .focus = 0, .fade = 0, .valueHeight = 72, .title = { 16, 24, 400 }, .value = { 14, 20, 400 }, .radiusHover = 12, .radiusActive = 16, .radioInset = 2, .accentHeader = true, .quietArrow = true
    };

    constexpr std::string_view KITS[] = { "fluent", "appkit", "uikit", "material", "adwaita", "breeze" };

    static_assert(std::size(SWITCHES) == std::size(KITS) && std::size(CHECK_BOXES) == std::size(KITS)
        && std::size(RADIOS) == std::size(KITS) && std::size(SLIDERS) == std::size(KITS)
        && std::size(FIELDS) == std::size(KITS) && std::size(PROGRESS_BARS) == std::size(KITS)
        && std::size(SPINNERS) == std::size(KITS) && std::size(SEGMENTED) == std::size(KITS));

    // How far `ms` is between two times, from 0 to 1, along a curve
    float controlPart(float ms, float from, float to, const MotionCurve& curve)
    {
        return curve.at(std::clamp((ms - from) / (to - from), 0.0f, 1.0f));
    }

    float controlMix(float from, float to, float t) { return from + (to - from) * t; }

    float controlSine(float t) { return (1 - std::cos(std::numbers::pi_v<float> * std::clamp(t, 0.0f, 1.0f))) / 2; }

    size_t controlKitIndex(ControlKit kit)
    {
        return kit == ControlKit::NONE ? 0 : (size_t)kit - 1;
    }
}

ControlKit parseControlKit(std::string_view name)
{
    for (size_t i = 0; i < std::size(KITS); i++)
        if (KITS[i] == name)
            return (ControlKit)(i + 1);
    return ControlKit::NONE;
}

const SwitchSpec& switchSpec(ControlKit kit) { return SWITCHES[controlKitIndex(kit)]; }
const MarkSpec& checkBoxSpec(ControlKit kit) { return CHECK_BOXES[controlKitIndex(kit)]; }
const MarkSpec& radioSpec(ControlKit kit) { return RADIOS[controlKitIndex(kit)]; }
const SliderSpec& sliderSpec(ControlKit kit) { return SLIDERS[controlKitIndex(kit)]; }
const FieldSpec& fieldSpec(ControlKit kit) { return FIELDS[controlKitIndex(kit)]; }
const ProgressBarSpec& progressBarSpec(ControlKit kit) { return PROGRESS_BARS[controlKitIndex(kit)]; }
const SpinnerSpec& spinnerSpec(ControlKit kit) { return SPINNERS[controlKitIndex(kit)]; }
const SegmentedSpec& segmentedSpec(ControlKit kit) { return SEGMENTED[controlKitIndex(kit)]; }

const DialogSpec* dialogSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return &FLUENT_DIALOG;
        case ControlKit::ADWAITA:
            return &ADWAITA_DIALOG;
        case ControlKit::BREEZE:
            return &BREEZE_DIALOG;
        case ControlKit::MATERIAL:
            return &MATERIAL_DIALOG;
        default:
            return nullptr;
    }
}

const ChipSpec* chipSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return &FLUENT_CHIP;
        case ControlKit::ADWAITA:
            return &ADWAITA_CHIP;
        case ControlKit::BREEZE:
            return &BREEZE_CHIP;
        default:
            return nullptr;
    }
}

const BadgeSpec* badgeSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return &FLUENT_BADGE;
        case ControlKit::ADWAITA:
            return &ADWAITA_BADGE;
        case ControlKit::BREEZE:
            return &BREEZE_BADGE;
        default:
            return nullptr;
    }
}

float cardRadius(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return 8; // OverlayCornerRadius
        case ControlKit::ADWAITA:
            return 12; // $card_radius
        case ControlKit::BREEZE:
            return 5; // Kirigami.Units.cornerRadius
        default:
            return 0;
    }
}

const ToastSpec* toastSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return &FLUENT_TOAST;
        case ControlKit::BREEZE:
            return &BREEZE_TOAST;
        default:
            return nullptr;
    }
}

ToastFit fitToast(const ToastSpec& spec, float text, float button, float leading, float window)
{
    const float close  = spec.close > 0 ? spec.close + 2 * spec.closeMargin : 0;
    const float around = 2 * spec.border + spec.paddingLeft + leading + spec.paddingRight + close;
    const float room   = std::max(std::min({ spec.maxWidth, window * spec.maxShare, window - 2 * spec.margin }) - around, 0.0f);
    const float beside = button > 0 ? button + spec.buttonGap : 0;
    ToastFit fit {};
    fit.under = button > 0 && spec.buttonUnder > 0 && text + beside > room;
    fit.text  = std::min(text, std::max(fit.under ? room : room - beside, 0.0f));
    fit.width = around + (fit.under ? std::max(fit.text, std::min(button, room)) : fit.text + beside);
    return fit;
}

const ListSpec* listSpec(ControlKit kit, bool recycled)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return recycled ? &FLUENT_ITEMS : &FLUENT_LIST;
        case ControlKit::ADWAITA:
            return &ADWAITA_LIST;
        case ControlKit::BREEZE:
            return &BREEZE_LIST;
        case ControlKit::MATERIAL:
            return &MATERIAL_LIST;
        default:
            return nullptr;
    }
}

const DropdownSpec* dropdownSpec(ControlKit kit)
{
    switch (kit)
    {
        case ControlKit::FLUENT:
            return &FLUENT_DROPDOWN;
        case ControlKit::ADWAITA:
            return &ADWAITA_DROPDOWN;
        case ControlKit::BREEZE:
            return &BREEZE_DROPDOWN;
        case ControlKit::MATERIAL:
            return &MATERIAL_DROPDOWN;
        default:
            return nullptr;
    }
}

DropdownFit placeDropdown(const DropdownSpec& spec, const DropdownRoom& room, float item, int count, int selected, float itemHeight)
{
    const float pitch  = itemHeight + spec.itemGap;
    const float around = spec.top + spec.bottom - spec.itemGap;
    const float whole  = around + pitch * (float)std::max(count, 0);
    selected           = std::clamp(selected, 0, std::max(count - 1, 0));

    DropdownFit fit {};
    fit.width  = spec.wide ? room.width : std::max({ spec.minWidth, spec.covers ? room.width : 0.0f, std::ceil(item) + spec.itemMargin * 2 });
    fit.width  = std::min(fit.width, room.windowWidth);
    fit.height = std::min({ whole, room.windowHeight, spec.maxHeight > 0 ? spec.maxHeight : whole });
    fit.x      = spec.tail > 0 ? room.x + room.width / 2 - fit.width / 2 : room.x + spec.side;
    fit.x      = std::clamp(fit.x, 0.0f, room.windowWidth - fit.width);

    if (spec.covers)
    {
        // CComboBox::GetNonPannablePopupLayout: whole lines only, 15 at most, the
        // chosen one over the control, then as many as fit above and under it
        const float middle = room.y + room.height / 2;
        const int most     = std::max(1, std::min({ count, 15, (int)((fit.height - around) / pitch + 0.001f) }));
        const float upper  = std::max(middle - spec.maxHeight / 2, 0.0f);
        const float lower  = std::min(middle + spec.maxHeight / 2, room.windowHeight);
        const auto linesIn = [&](float space)
        { return std::max(0, (int)std::floor((space - itemHeight / 2) / pitch)); };
        int above       = std::min({ selected, 7, most - 1, linesIn(middle - upper - spec.top) });
        const int under = std::min({ count - 1 - selected, most - 1 - above, linesIn(lower - middle - spec.bottom) });
        above           = std::min(selected, most - 1 - under);
        fit.height      = around + pitch * (float)most;
        fit.scroll      = pitch * (float)std::min(selected - above, count - most);
        fit.y           = middle - itemHeight / 2 - spec.top - pitch * (float)selected + fit.scroll;
        fit.y           = std::clamp(fit.y, 0.0f, std::max(0.0f, room.windowHeight - fit.height));
        return fit;
    }

    const float away  = spec.offset + spec.tail;
    const float under = room.windowHeight - spec.away - (room.y + room.height + away), over = room.y - away - spec.away;
    const bool beside = spec.tail > 0 || spec.away > 0; // never over the control: what does not fit scrolls
    fit.above         = fit.height > under && (fit.height <= over || (beside && over > under));
    if (beside)
        fit.height = std::min(fit.height, std::max(fit.above ? over : under, around + pitch));
    fit.y = fit.above ? room.y - away - fit.height : room.y + room.height + away;
    fit.y = std::clamp(fit.y, 0.0f, room.windowHeight - fit.height);

    // The chosen line in sight
    const float end = spec.top + pitch * (float)(selected + 1) - spec.itemGap + spec.bottom;
    fit.scroll      = std::clamp(end - fit.height, 0.0f, std::max(0.0f, whole - fit.height));
    return fit;
}

float dropdownReveal(float ms, bool opening, float away)
{
    static const MotionCurve curve = MotionCurve::fromBezier(0, 0, 0, 1);
    away                           = std::fabs(away);
    const float full               = (0.5f + away) * 2;
    if (!opening)
        return controlMix(full, 0.15f, controlPart(ms, 0, FLUENT_DROPDOWN.close, curve));
    // Far from the middle, half of the height would show less than a half of the list
    const float from = away > 0.25f ? 0.5f + 2 * (away - 0.25f) : 0.5f;
    return controlMix(from, full, controlPart(ms, 0, FLUENT_DROPDOWN.open, curve));
}

DialogFit fitDialog(const DialogSpec& spec, float content, float title, std::span<const float> buttons, float width)
{
    const float sides = 2 * (spec.commandsSides + spec.border), text = 2 * (spec.paddingSides + spec.border);
    float widest = 0, sum = 0;
    for (float button : buttons)
    {
        button = std::max(button, spec.buttonMinWidth);
        widest = std::max(widest, button);
        sum += button;
    }
    const float count = (float)buttons.size();
    if (spec.stretched) // all as wide as the widest
        sum = widest * count;
    const float wide = sum + spec.buttonGap * std::max(0.0f, count - 1) + sides;
    if (title > 0)
        title += text;

    if (width <= 0)
    {
        float most = spec.maxWidth;
        // Too wide for the narrowest card: the buttons go one above another,
        // unless the title makes room for them (AdwAlertDialog, measure_child).
        // Buttons that share no width only do past the widest card (AlertDialogFlowRow)
        if (spec.stacks && spec.stretched && count > 1 && wide > spec.minWidth)
            most = std::min(most, std::min(wide, std::max(title, std::max(widest + sides, spec.minWidth))));
        const float natural = std::max({ content + text, title, buttons.empty() ? 0.0f : wide });
        width               = std::ceil(std::clamp(natural, spec.minWidth, std::max(spec.minWidth, most)));
    }
    return { width, spec.stacks && count > 1 && wide > width };
}

float switchKnobCentre(const SwitchSpec& spec, float on, float width)
{
    // Wider than tall (Fluent, pressed): it grows towards the middle
    float inset = 0;
    if (spec.knobPressedWidth > spec.knobPressed)
        inset = std::max(0.0f, width - spec.knobPressed) / 2;
    float from = spec.travelStart + inset, to = spec.width - spec.travelStart - inset;
    return from + (to - from) * on;
}

std::array<ProgressRun, 2> progressRuns(ControlKit kit, float phase)
{
    const float ms = std::clamp(phase, 0.0f, 1.0f) * progressBarSpec(kit).cycle;
    auto run       = [](float from, float to)
    { return ProgressRun { std::clamp(from, 0.0f, 1.0f), std::clamp(to, 0.0f, 1.0f) }; };
    switch (kit)
    {
        case ControlKit::FLUENT:
        {
            // Two bars, 40 and 60 % of the width, that cross one after the other
            static const MotionCurve curve = MotionCurve::fromBezier(0.4f, 0, 0.6f, 1);
            const float first              = controlMix(-1.0f, 3.0f, controlPart(ms, 0, 1500, curve)) * 0.4f;
            const float second             = controlMix(-1.5f, 1.66f, controlPart(ms, 750, 2000, curve)) * 0.6f;
            return { run(first, first + 0.4f), run(second, second + 0.6f) };
        }
        case ControlKit::MATERIAL:
        {
            static const MotionCurve curve = MotionCurve::fromBezier(0.3f, 0, 0.8f, 0.15f);
            return { run(controlPart(ms, 250, 1250, curve), controlPart(ms, 0, 1000, curve)),
                run(controlPart(ms, 900, 1750, curve), controlPart(ms, 650, 1500, curve)) };
        }
        case ControlKit::ADWAITA:
        {
            // A fifth of the bar, there and back
            const float there = 1 - std::fabs(2 * phase - 1);
            return { run(there * 0.8f, there * 0.8f + 0.2f), run(0, 0) };
        }
        case ControlKit::BREEZE:
            return { run(0, 1), run(0, 0) };
        default:
        {
            // The light that crosses it, a third of the bar behind its front
            const float front = controlMix(0, 4.0f / 3, phase);
            return { run(front - 1.0f / 3, front), run(0, 0) };
        }
    }
}

SpinnerArc spinnerArc(ControlKit kit, float phase)
{
    constexpr float PI = std::numbers::pi_v<float>;
    const float t      = std::clamp(phase, 0.0f, 1.0f);
    const float ms     = t * spinnerSpec(kit).cycle;
    switch (kit)
    {
        case ControlKit::FLUENT:
        {
            // From nothing to half a turn and back, over 450 then 630 degrees
            const float half = t < 0.5f ? t * 2 : t * 2 - 1;
            return { t < 0.5f ? 2.5f * PI * half : controlMix(2.5f * PI, 6 * PI, half), PI * (t < 0.5f ? half : 1 - half) };
        }
        case ControlKit::MATERIAL:
        {
            static const MotionCurve turn = MotionCurve::fromBezier(0.05f, 0.7f, 0.1f, 1);
            static const MotionCurve grow = MotionCurve::fromBezier(0.2f, 0, 0, 1);
            const float quarter           = std::min(3.0f, std::floor(ms / 1500));
            const float extra             = (quarter + controlPart(ms, quarter * 1500, quarter * 1500 + 300, turn)) * PI / 2;
            const float part              = ms < 3000 ? controlMix(0.1f, 0.87f, controlPart(ms, 0, 3000, grow)) : controlMix(0.87f, 0.1f, (ms - 3000) / 3000);
            return { 6 * PI * t + extra, part * 2 * PI };
        }
        case ControlKit::ADWAITA:
        {
            // The front of the arc runs over 1.1 pi, its tail follows over
            // 1.35 pi, 0.7 pi before the front is there; both rest 0.9 pi.
            constexpr float LEAST = 0.015f * PI, MOST = 0.9f * PI;
            constexpr float EXTEND = 1.1f * PI, CONTRACT = 1.35f * PI, OVERLAP = 0.7f * PI, LOOP = 2.65f * PI;
            const float turned = ms / 1200 * 2 * PI;
            const float angle  = std::fmod(turned, LOOP);
            const float front  = controlSine(angle / EXTEND);
            const float tail   = controlSine((angle - EXTEND + OVERLAP) / CONTRACT);
            const float start  = turned + 0.35f * PI + (MOST - LEAST) * tail - angle * MOST / LOOP;
            return { std::fmod(start + PI / 2, 2 * PI), LEAST + (MOST - LEAST) * (front - tail) };
        }
        default:
            return { 2 * PI * t, 1.5f * PI };
    }
}

RippleSpot rippleAt(float progress, float width, float height)
{
    const float p      = std::clamp(progress, 0.0f, 1.0f);
    const float radius = std::hypot(width / 2, height / 2) * 2.3f * p; // RippleShader.setRadius
    // softCircle() of the shader, blurred by its radius; in over 0.13, out from 0.4
    const float in = std::min(p / 0.13f, 1.0f), out = std::clamp((p - 0.4f) / 0.6f, 0.0f, 1.0f);
    return { std::min(p * 2, 1.0f), radius * 0.5f, radius * 1.5f, std::min(in, 1.0f - out) };
}

} // namespace aurore
