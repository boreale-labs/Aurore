// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// ui::hooks — what Cadran asks of the app above it (the main screen, the
// tabs, its identity, saving the preferences) without knowing it: the app
// fills this in once at start-up, before any screen opens. Each hook left
// empty does nothing (or answers nothing).
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>
#include <aurore.hpp>

#include <aurore/cadran/ui/cadran_frame.hpp>

namespace ui::hooks
{

/// A row of a list screen of Cadran's, as `screen_rows` sees it (and the
/// lines an app adds to the − menu: QuickLine).
struct ScreenRow
{
    std::string label; ///< "Seasonal decor · On": the setting and its value
    std::string icon; ///< a CadranIcon's name, as on the app's Preferences line
    /// A on the line: makes the change (or opens its picker), then calls
    /// `after` once it is made (the screen shown is read again).
    std::function<void(std::function<void()> after)> open;
    /// What names the row to `screen_rows`: Aurore's own have one ("language",
    /// "theme", "text_size", "density"), an app's choose theirs. Empty: none,
    /// the row can only be moved or kept.
    std::string id;
};

/// A line an app adds to the − menu (ui::quick_settings), after Aurore's.
using QuickLine = ScreenRow;

/// A part of the main screen's header an app can draw itself (header_painter).
enum class HeaderPart
{
    MARK, ///< the mark before the title (the logo: `mark` changes the drawing, not the part)
    LANGUAGE, ///< the language's code
    THEME, ///< the theme's sun, moon or half disc
    TEXT_SIZE ///< the "AA" of the text size
};

/// What ui::pick() and the pickers around it (pick_grid, pick_marked) were asked
/// to show, as picker_factory sees it.
struct PickRequest
{
    enum class Kind
    {
        LIST, ///< ui::pick: a list of values, one checked
        GRID, ///< ui::pick_grid: tiles
        MARKED ///< ui::pick_marked: several checked
    };
    Kind kind = Kind::LIST;
    /// Which picker, for Aurore's own: "language", "theme", "palette",
    /// "text_size", "rail", "density", "quick_settings". An app's picks name
    /// theirs through ui::PickOptions' `id`, or have none.
    std::string id;
    std::string title;
    std::vector<std::string> values;
    std::vector<std::string> details; ///< quieter, after each label; may be empty
    std::vector<std::string> icons; ///< a Cadran icon's name or a picture, per row; may be empty
    std::vector<bool> marks; ///< MARKED: the rows checked
    int selected = 0; ///< the row first selected (the checked one, in a LIST or GRID)
    bool checked = true; ///< LIST: whether the selected row is shown as the current value
    /// Run with the row's index to choose it, once the app's own list has closed.
    std::function<void(int)> on_pick;
};

/// What Cadran asks of the app, filled in once at start-up (get()). Each hook
/// left empty does nothing.
struct Hooks
{
    /// The main screen.
    std::function<bool(aurore::Activity* activity)> is_main; ///< `activity` is it
    std::function<void(aurore::Activity* main, int position, const std::string& row)> open_tab;
    std::function<void(aurore::Activity* main)> update_title;
    /// A new main screen, pushed, on tab `position`, the focus on `row`.
    std::function<void(int position, const std::string& row)> push_main;

    /// The tabs: re-read the one shown, the name of the screen shown and of
    /// the main screen's tab ("tab/about"), and whether a view is a tab.
    std::function<void()> refresh_shown;
    std::function<std::string()> shown_screen;
    std::function<std::string()> main_screen;
    std::function<bool(aurore::View* view)> is_tab;
    /// A tab (CadranTab) has come on screen, `screen` its name ("tab/about"):
    /// for an app's frame statistics. Unset: nothing.
    std::function<void(const std::string& screen)> tab_shown;
    /// Whether the app is in the foreground (a console's applet focus); a
    /// tab's timer refreshes only then. Unset: always.
    std::function<bool()> in_focus;

    /// The sidebar position of the tab whose screen name is `screen`, -1 when
    /// there is none; and the position to fall back on.
    std::function<int(const std::string& screen)> tab_position;
    std::function<int()> settings_tab;
    /// The rail's icons (cadran/view/cadran_icon), one per sidebar position,
    /// "" for a separator.
    std::function<std::vector<std::string>()> rail_icons;

    /// The app: its version and commit (the header's badge), whether it is a
    /// release, and whether it writes nothing for now (a read-only mode: the
    /// header's pill says so).
    std::function<std::string()> version;
    std::function<std::string()> commit;
    std::function<bool()> is_release;
    std::function<bool()> read_only;
    /// The app's logo, drawn in a `w` × `h` box at (0, 0) (CadranIcon "mark":
    /// the header's, the about screen's). Unset: Aurore's.
    std::function<void(NVGcontext* vg, float w, float h)> mark;
    /// A mode of the app the main screen's pill says over every screen: fills
    /// `mode` in and returns true while it lasts (parental controls paused,
    /// unlocked…). Unset or false: the screen's own words, or read-only.
    std::function<bool(cadran::PillMode& mode)> pill;
    /// The icons of the lines of the app's own screens that Cadran dresses
    /// (a DetailCell's id, a CadranIcon's name), besides Aurore's.
    std::function<std::vector<std::pair<const char*, const char*>>()> screen_icons;
    /// The title of the main screen's tab `screen` ("tab/about"), for the
    /// crumb of a screen opened from it. Unset: none.
    std::function<std::string(const std::string& screen)> tab_title;
    /// Whether `frame` (a screen's root view) is a screen of its own, not a
    /// step from the one under it: a child's screen, a lock screen. It gets
    /// no crumb and no version badge (cadran::is_standalone_screen). Unset:
    /// the screens holding a view with the id "cadran/standalone".
    std::function<bool(aurore::View* frame)> standalone_screen;
    /// Today, "2026-10-08", by the app's own clock (the console's user clock).
    /// Unset: the system's local date.
    std::function<std::string()> today;

    /// The folder of the themes the app comes with (docs/themes.md), in its
    /// resources, such as "@res/themes": listed by the theme picker right
    /// after Default, before Aurore's presets. Unset: none.
    std::function<std::string()> app_themes_dir;
    /// The folder of the user's own theme files (*.theme, docs/themes.md),
    /// listed by the theme picker after Aurore's presets: the app's, such as
    /// "sdmc:/config/<app>/themes". Unset: the presets only.
    std::function<std::string()> themes_dir;
    /// Whether the palette `info` (one of those above, or a preset) goes with
    /// the look in use: the theme picker leaves the others out, and its
    /// Palette line with them when only Default is left. The palette in use is
    /// listed whatever the answer. Default always is. Unset: every one.
    std::function<bool(const aurore::ThemeInfo& info)> palette_offered;

    /// Saves ui::prefs() (the language, theme, text size and effects chosen):
    /// false when it cannot be saved at all. Unset: the choice lasts until the
    /// app quits.
    std::function<bool()> save_prefs;
    /// More lines for the − menu (ui::quick_settings), after the language,
    /// theme, text size and density: an app's or its library's own settings
    /// of the look. Unset: those four only.
    std::function<std::vector<QuickLine>()> quick_lines;
    /// Send a report, offered by a failure's dialog. Unset: not offered.
    std::function<void()> send_report;

    /// The dialog around a content box: every dialog Cadran makes
    /// (ui::confirm, ui::dialog, ui::info, the steppers...) is built through it,
    /// so an app can answer its own aurore::Dialog subclass (another card,
    /// another open and close). The dialog takes `content` as aurore::Dialog's
    /// constructor does, and Cadran dresses and fills it as usual
    /// (cadran::style_dialog, the buttons). Unset, or a null answer: Aurore's
    /// aurore::Dialog. Main thread.
    std::function<aurore::Dialog*(aurore::Box* content)> dialog_factory;

    /// The header's drawing: asked each time the mark, the language, the theme
    /// or the text size is drawn, with the origin at the part's top-left and its
    /// size. Draw it and answer true to replace Cadran's (an app's own mark
    /// animation, another sun); false: Cadran draws it. Unset: one test of this
    /// function per part drawn. Render thread.
    std::function<bool(NVGcontext* vg, HeaderPart part, float width, float height)> header_painter;

    /// The rows of a list screen of Cadran's, asked after they are made and
    /// before they are shown: `screen` is its name ("quick_settings"). The app
    /// may add rows, remove them, change them or move them (by their `id`);
    /// what is left is shown. Called for each opening, on the main thread.
    /// ui::apply_screen_rows does the same for an app's own list. Unset: the
    /// rows as they are.
    std::function<void(const std::string& screen, std::vector<ScreenRow>& rows)> screen_rows;

    /// The pickers (ui::pick, pick_grid, pick_marked, so the language, theme,
    /// text size, rail, density and − menu ones too): asked first. Show your own
    /// list and answer true (call `request.on_pick(index)` when a row is chosen:
    /// the choice is saved and applied as usual), or answer false and Cadran
    /// shows its sheet. Unset: Cadran's sheet. Main thread.
    std::function<bool(const PickRequest& request)> picker_factory;

    /// A flag of the app's environment, for its tests (`name`: "STILL_FOCUS",
    /// "CADRAN_NOGLOW", "FOCUS_LOG", "CUT_TEXT", "DOCKED", "BATTERY"). Unset:
    /// the process environment's AURORE_<name> ("1", "true" or "yes"), in a
    /// build with AURORE_DEV_TOOLS (not a release one, by default), never on
    /// the console.
    std::function<bool(const char* name)> env_flag;
};

/// The one set, filled in at start-up.
Hooks& get();

/// Asks the app's header_painter to draw `part` (`width` × `height`, origin at
/// the part's top-left): true when it did, false when there is no painter, it
/// declined or it threw (Cadran then draws it; the first throw per part is an
/// error in the log, the next ones debug lines). Render thread.
bool paint_header(NVGcontext* vg, HeaderPart part, float width, float height);

} // namespace ui::hooks
