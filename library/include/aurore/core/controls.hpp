// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <array>
#include <span>
#include <string_view>

/**
 * The measures of the switch, the check box, the radio button, the slider, the
 * text field, the progress bar and spinner, the segmented control, the dialog,
 * the rows of a list and the drop-down list of each platform, in logical pixels, as its own toolkit writes them
 * (docs/profiles.md, "Controls"). No window needed: the drawing is in
 * views/control_mark.hpp, and `ctest -R host_profile_reference` compares these
 * with the platforms' reference tables (tests/references/guides).
 */
namespace aurore
{

/// Whose controls: the value of the `switch`, `checkbox`, `radio`, `slider`,
/// `field`, `progress`, `segmented`, `dialog`, `list` and `dropdown` slots of a profile's `[components]`.
enum class ControlKit
{
    NONE, ///< no such slot, or an unknown value: Aurore's own look
    FLUENT, ///< "fluent": Windows (WinUI 3)
    APPKIT, ///< "appkit": macOS
    UIKIT, ///< "uikit": iOS
    MATERIAL, ///< "material": Android (Material 3)
    ADWAITA, ///< "adwaita": GNOME (libadwaita)
    BREEZE, ///< "breeze": KDE Plasma
};

/// The kit a profile names, NONE for anything else
ControlKit parseControlKit(std::string_view name);

/// A switch: its box, and its knob in each state. The knob's centre is
/// `travelStart` from the left when off, as much from the right when on.
struct SwitchSpec
{
    float width, height; ///< what it takes on its line
    float trackHeight; ///< the track, centred in the height
    float border; ///< the outline of the track when off, 0 for none
    float knobOff, knobOn; ///< the knob's height, off and on
    float knobAspect; ///< its width for that height (1: round)
    float knobHover; ///< its height under the mouse, 0 when it does not change
    float knobPressed, knobPressedWidth; ///< the same pressed, 0 when it does not change
    float travelStart;
    float fade; ///< ms the colours take to change: 0 at once, below 0 with the knob
};

/// A check box or a radio button
struct MarkSpec
{
    float size; ///< the box's side, or the circle's diameter
    float inset; ///< what is left around the drawing inside `size`
    float radius; ///< the box's corners (unused by a radio button)
    float border; ///< the outline when off, 0 for none
    float stroke; ///< the check's stroke (unused by a radio button)
    float dot; ///< the radio button's dot, across (unused by a check box)
    float dotHover, dotPressed; ///< the same under the mouse and pressed
    float gap; ///< between the mark and its text
    bool leading; ///< before its text, rather than at the end of the line
    bool onlyWhenOn; ///< nothing is drawn when off
};

/// A slider: the track, and the thumb that runs on it
struct SliderSpec
{
    float height; ///< the slider's
    float track, trackRadius; ///< the track's height and corners
    float thumbWidth, thumbHeight;
    float thumbPressedWidth; ///< the drawn width while it is held
    float gap; ///< left free on each side of the thumb
    float innerCorner; ///< the track's corners beside the gap
    float dot, dotHover, dotPressed; ///< the dot inside the thumb, 0 for none
    float stop; ///< the dot at the end of the track, 0 for none
};

/// A text field, and the caret and the selection of the text edited in it
struct FieldSpec
{
    float height; ///< with one line of text
    float padding; ///< between its sides and the text
    float radius, radiusBottom; ///< its upper and lower corners
    float border; ///< the outline at rest (Material's: the line under it), 0 for none
    float focusBorder; ///< what shows that it is edited: a line under it, an outline or a ring
    float caretWidth;
    float selection; ///< the opacity of the accent behind the selected text
    bool inRow; ///< a settings row shows its value in a field, rather than as plain text
};

/// A progress bar
struct ProgressBarSpec
{
    float height; ///< the bar's
    float radius;
    float track, trackRadius; ///< what is left to do, centred in the height
    float gap; ///< left free between the two
    float stop; ///< the dot at the end of the track, 0 for none
    float cycle; ///< ms the bar of an unknown length takes to loop
};

/// A spinner: what turns while the time left is unknown
struct SpinnerSpec
{
    float size; ///< its own size, the one its stroke is given for
    float stroke;
    int spokes; ///< spokes that light up in turn, 0 for an arc
    float cycle; ///< ms it takes to loop
};

/// A segmented control: one of several, side by side
struct SegmentedSpec
{
    float height;
    float inset; ///< around the segments, inside the track
    float radius; ///< the track's corners
    float selectedRadius; ///< the corners of the selected segment's mark
    float border; ///< the outline, 0 for none
    float padding; ///< on each side of a segment's text
    float gap; ///< between two segments
    float divider; ///< the height of the line between two segments, 0 for none
    float pillWidth, pillHeight; ///< the mark under the selected segment, 0 when it is filled
    bool slides; ///< the mark goes from one segment to the other
};

/// A line of text: `line` is the height it takes, its letters in the middle
struct TextSpec
{
    float size, line;
    int weight;
};

/// A dialog: a title, a text and up to three buttons on a card
struct DialogSpec
{
    float minWidth, maxWidth; ///< the card's, its outline included
    float minHeight; ///< 0 for none
    float radius, border;
    float paddingTop, paddingSides, paddingBottom; ///< around the title and the text, from the outline
    float titleGap; ///< between the two
    TextSpec title, text, button;
    float buttonHeight, buttonMinWidth, buttonPadding, buttonRadius;
    float buttonGap;
    float commandsTop, commandsSides, commandsBottom; ///< around the buttons, from the outline
    bool centred; ///< the title and the text, else from the left
    bool stretched; ///< the buttons share the width, else they are as wide as their text, at the end
    bool halfAlone; ///< a button alone takes the second half, not the whole width
    bool stacks; ///< buttons that do not fit side by side go one above another, the first at the bottom
    bool cancelLast; ///< Cancel is after what it cancels, else before
    bool layered; ///< the title and the text on a layer of their own, a line above the buttons
    bool quietText = false; ///< the text in the secondary ink
};

/// A row of settings and the card it is on: Windows' SettingsCard, GNOME's boxed
/// list, KDE's FormCard, or no card at all, Android's ListItem. The heights are a row's
/// own: a line between two, and an outline around a joined card, come in addition.
struct ListSpec
{
    float rowHeight;
    float radioHeight; ///< a row that starts by a radio button
    float padding; ///< from the row's sides to what is on it
    float radius; ///< the card's corners
    float border; ///< its outline: inside a card alone, around a joined one
    bool joined; ///< the rows that follow each other share a card, else each has its own
    float gap; ///< between two rows: the line of a joined card, else what is left free
    float separatorInset; ///< that line, from the card's sides
    float markGap; ///< after a mark that starts a row, 0: the mark's own gap
    float arrow, arrowGap; ///< the mark of a row that opens something, and before it
    float headerTop, headerBottom, headerInset; ///< around the title of a group
    TextSpec header;
    float hover, pressed, focus; ///< the text's colour over the row, as a share; 0: a colour of its own, or a ring
    float fade; ///< ms these take to change
    float valueHeight  = 0; ///< a row whose value is written under its title, 0: always at its end
    TextSpec title     = { 0, 0, 0 }; ///< that title
    TextSpec value     = { 0, 0, 0 }; ///< that value
    float radiusHover  = 0; ///< the corners under the pointer, 0 for a row that keeps its own
    float radiusActive = 0; ///< the same pressed, or with the focus
    float radioInset   = 0; ///< free on both sides of a radio button that starts a row
    bool accentHeader  = false; ///< the title of a group in the accent
    bool quietArrow    = false; ///< the mark of a row that opens something in the secondary ink
};

/// A drop-down list: the control that shows the choice, and the list it opens
struct DropdownSpec
{
    float boxHeight; ///< the control's, 0: the value and the arrow are on the row itself
    float boxMinWidth; ///< unused when it is as wide as its row
    float boxRadius, boxPadding; ///< its corners, and before the value
    float arrow, arrowInset, arrowGap; ///< the arrow's side, after it and before it
    float rowHeight, labelGap, boxBottom; ///< the title above the control: the row's height, between the two and under it. 0: beside it
    float boxLeft, boxRight; ///< then, what the control leaves at its row's sides
    float labelTop, labelSize, labelLine; ///< the title in the control, over the value: where its line starts. 0: it is not there
    float valueLine; ///< then, the value's line, right under it

    float minWidth, maxHeight; ///< the list's, its outline included; 0: as high as the window
    float radius, border;
    float top, bottom; ///< before the first line and after the last, from the edge
    float itemMargin; ///< from the list's sides to a line's
    float itemHeight, touchHeight; ///< a line's, and under a finger
    float itemGap, itemRadius, itemPadding;
    float check, checkGap; ///< the mark of the chosen line, after its text; 0 for none
    float pill, pillWidth, pillPressed; ///< the one at its left, its height pressed as a share
    float offset, side; ///< from the control: under it, and from its left edge
    float tail; ///< the point of a list centred on the arrow, 0 for none
    bool covers; ///< the chosen line opens over the control, else the list is under it
    bool wide; ///< exactly as wide as the control
    float away; ///< what it leaves at the top and the bottom of the window; then the room on the side it opens limits it
    float open, close; ///< ms
};

/// A notification in the app: Windows' InfoBar, as its Community Toolkit shows one for a
/// while, or KDE's passive notification. Its height is what is in it.
struct ToastSpec
{
    float maxWidth, maxShare; ///< the widest, its outline included, and as a share of the window
    float minHeight; ///< inside the outline
    float radius, border;
    float margin; ///< from the window's edges
    float gap; ///< between two, when several show
    int count; ///< how many show at once: the next waits (1), or the oldest leaves
    float paddingTop, paddingBottom, paddingLeft, paddingRight; ///< around the text, or a text and a button that are not side by side
    TextSpec text;
    float icon, iconGap; ///< the mark before the text and after it, `paddingLeft` before; 0: only what the app gives
    float buttonHeight, buttonMinWidth, buttonPadding, buttonRadius;
    float buttonGap; ///< between the text and its button
    float buttonTop; ///< beside the text, from the top; 0: in the middle
    float buttonUnder; ///< from the text to a button that does not fit beside it; 0: it always does
    float close, closeMargin, closeCross; ///< the button that closes it, around it, and the side of its cross; 0: none
    float travel; ///< how far it comes from, and how far under the last one it goes; 0: it does not move
};

/// A chip: a small button that filters or sets something, its words beside an icon or not
struct ChipSpec
{
    float height, radius, border;
    float padding; ///< at both sides of the words, the outline included
    float iconPadding, icon, iconGap; ///< before an icon, its side, and from it to the words
    TextSpec text;
};

/// A badge: a state in a word or two, and a count
struct BadgeSpec
{
    float height, border; ///< its ends are round
    float padding, iconPadding, iconGap; ///< as a chip's
    TextSpec text;
    float count, countPadding; ///< a count's height, which is its least width too, and at both sides of the number
    TextSpec countText;
    float docked, dockedPadding; ///< a count on the corner of an icon
    TextSpec dockedText;
};

/// The specs of a kit; ControlKit::NONE has none and must not be asked for.
const SwitchSpec& switchSpec(ControlKit kit);
const MarkSpec& checkBoxSpec(ControlKit kit);
const MarkSpec& radioSpec(ControlKit kit);
const SliderSpec& sliderSpec(ControlKit kit);
const FieldSpec& fieldSpec(ControlKit kit);
const ProgressBarSpec& progressBarSpec(ControlKit kit);
const SpinnerSpec& spinnerSpec(ControlKit kit);
const SegmentedSpec& segmentedSpec(ControlKit kit);

/// The dialog of a kit; nullptr for one whose dialog is not drawn its own way
/// (macOS and iOS have the `sheet` variants).
const DialogSpec* dialogSpec(ControlKit kit);

/// The rows of a kit; nullptr for one whose rows are not drawn its own way.
/// `recycled`: those of a long list (a RecyclerFrame), which Windows draws
/// without a card.
const ListSpec* listSpec(ControlKit kit, bool recycled = false);

/// The drop-down list of a kit; nullptr for one whose list is not drawn its own way.
const DropdownSpec* dropdownSpec(ControlKit kit);

/// The notification of a kit; nullptr for one whose notification is not drawn its own way
/// (GNOME and Android have the `bottom-pill` and `snackbar` variants).
const ToastSpec* toastSpec(ControlKit kit);

/// The chips and the badges of a kit; nullptr for one whose own are not drawn (they
/// go with the `button` slot of a profile: Cadran draws them, docs/cadran.md).
const ChipSpec* chipSpec(ControlKit kit);
const BadgeSpec* badgeSpec(ControlKit kit);

/// The corner of a card that stands on its own; 0 for a kit whose own is not drawn
float cardRadius(ControlKit kit);

/// How a notification fits what is in it
struct ToastFit
{
    float width; ///< its own, the outline included
    float text; ///< the text's, on one line when it is as wide as it asked
    bool under; ///< its button under the text
};

/// For a text `text` wide on one line, a button `button` wide with its paddings (0 for none) and
/// `leading` before the text, what follows it included, in a window `window` wide
ToastFit fitToast(const ToastSpec& spec, float text, float button, float leading, float window);

/// What a drop-down list is placed from, in the window's coordinates
struct DropdownRoom
{
    float x, y, width, height; ///< the control (with a tail, its arrow)
    float windowWidth, windowHeight;
};

/// Where the list goes
struct DropdownFit
{
    float x, y, width, height; ///< without its tail
    float scroll; ///< how far its lines start scrolled
    bool above; ///< over the control, for lack of room under it
};

/// The list of `count` lines `itemHeight` high, the widest `item` wide with its
/// paddings, that opens on line `selected`.
DropdownFit placeDropdown(const DropdownSpec& spec, const DropdownRoom& room, float item, int count, int selected, float itemHeight);

/// The part of WinUI's list that shows, `ms` after it starts to open or to close:
/// a share of its height, cut from the middle of the control. `away` is how far that
/// is from the list's own middle, as a share too.
float dropdownReveal(float ms, bool opening, float away);

/// How a dialog fits what is in it
struct DialogFit
{
    float width; ///< the card's
    bool stacked; ///< its buttons one above another
};

/// The card for a text `content` wide on one line and a title `title` wide
/// (0 for none), without their paddings, and buttons as wide as `buttons`, their
/// paddings included. `width` above 0 is a card whose width is already known:
/// only the buttons are placed.
DialogFit fitDialog(const DialogSpec& spec, float content, float title, std::span<const float> buttons, float width = 0);

/// Where the centre of a switch's knob is, from its left edge: `on` from 0 to
/// 1 (a spring goes past), `width` the knob's at that moment. A knob that
/// grows when pressed keeps the side it rests against.
float switchKnobCentre(const SwitchSpec& spec, float on, float width);

/// A piece of a progress bar, from 0 to 1 of its width; empty when `to` <= `from`
struct ProgressRun
{
    float from, to;
};

/// What is lit of a bar of an unknown length, `phase` from 0 to 1 of its loop.
/// Breeze's is lit from one end to the other, by stripes that move
/// (PROGRESS_STRIPE).
std::array<ProgressRun, 2> progressRuns(ControlKit kit, float phase);

/// The length of one stripe of Breeze's bar: it moves by two in a loop
inline constexpr float PROGRESS_STRIPE = 14;

/// The arc of a spinner, clockwise from the top, in radians
struct SpinnerArc
{
    float start, sweep;
};

/// The arc `phase` (0 to 1) into the loop, for a kit with no spokes. Breeze
/// turns an icon: the arc is that icon's, and only its start moves.
SpinnerArc spinnerArc(ControlKit kit, float phase);

/// Android's ripple (RippleDrawable, RippleAnimationSession and RippleShader):
/// its progress comes to RIPPLE_HELD while pressed, then goes on to 1
inline constexpr float RIPPLE_HELD     = 0.5f;
inline constexpr float RIPPLE_ENTER_MS = 450;
inline constexpr float RIPPLE_EXIT_MS  = 375;

/// The ripple at a moment: full up to `inner` from its centre, gone at `outer`
struct RippleSpot
{
    float centred; ///< where the centre is, from the touch (0) to the middle (1)
    float inner, outer;
    float opacity; ///< of the colour's own
};

/// The ripple of a control of this size at `progress`, from 0 to 1
RippleSpot rippleAt(float progress, float width, float height);

} // namespace aurore
