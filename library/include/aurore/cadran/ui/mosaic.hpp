// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// cadran::mosaic — the pieces of the `mosaique` profile (docs/profiles.md): a
// large tile with a picture that runs out of its frame, the uneven grid that
// holds them, a shortcut under them, tabs on L and R, a column of choices with
// their counts, a sheet at the side of the screen. They take the colours,
// the corners and the focus of the profile in use, whichever it is: an app
// asks wanted() to know whether its main screen should be made of them.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <aurore.hpp>

class CadranDigits;
class CadranIcon;

namespace cadran::mosaic
{
/// The profile in use has its main screen in tiles (`[components] home = mosaic`).
bool wanted();

/// The fonts of the look an app may bring, none is built in: large figures and
/// the app's name in PIXEL, small counts and captions in MONO, names and
/// states in STRONG, a semi-bold of the text's font. Without them the figures
/// are in the display face, the counts in the text's, and the names in its own
/// semi-bold where it has one (Aurore's font has a single weight).
enum class Face
{
    PIXEL,
    MONO,
    STRONG,
};
/// Loads one (a AURORE_ASSET() path, or a file's), the text's fonts behind it for
/// the letters it has not. Once the window is there, before the first screen.
[[nodiscard]] bool load_face(Face face, const std::string& path);
/// Whether it was loaded.
bool has_face(Face face);

/// The light behind a screen, an absolute view to add first in a frame: the
/// accent from the top left corner, a violet from the bottom right one. The
/// screens Cadran dresses have it already when wanted(). Drawn as
/// cadran::make_glow() is: not with the lighter effects, nor without the glow.
aurore::View* make_backdrop();

/// What a pill is filled with, its text in the ink that reads on it.
enum class Tone
{
    ACCENT, ///< a state
    QUIET, ///< a fact
    WHITE, ///< what A does, on a filled tile
    WARN, ///< something to see to
    DANGER, ///< something wrong
};

/// A filled pill, `icon` (a CadranIcon's name, "" for none) before its text.
aurore::Box* pill(const std::string& text, Tone tone = Tone::QUIET, const std::string& icon = "");

/// Where a picture stands in its tile.
struct Placement
{
    float height; ///< the picture's; its width follows
    float right  = 0; ///< from the tile's right edge; negative: it runs out, and is cut there
    float bottom = 0; ///< from the bottom edge, the same
    float angle  = 0; ///< turned about its middle, in degrees, clockwise
    float radius = 0; ///< its corners (a cover's)
};

/// A picture of a tile: any of aurore::Image's setImage*() fills it.
class Picture : public aurore::Image
{
  public:
    explicit Picture(Placement placement);
    void innerSetImage(int texture) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    Placement place;
};

/// A tile: its title in capitals, a large figure and a note when it has some,
/// a pill at its bottom, and pictures at its right, cut by its frame.
/// A focusable cell: give it a click action. What it says when it takes the
/// focus is the texts in it.
class Tile : public aurore::Box
{
  public:
    explicit Tile(const std::string& title);

    void set_title(const std::string& title);
    /// "40 min": the figures large, the words after them half as much. `size` is the
    /// font's; "" takes it away.
    void set_figure(const std::string& figure, float size = 84);
    /// A line under the title, or under the figure. "" takes it away.
    void set_note(const std::string& note);
    /// The pill at the bottom left. "" takes it away.
    void set_pill(const std::string& text, Tone tone = Tone::ACCENT, const std::string& icon = "");
    /// Filled with the accent: the tile that says the most, one or two on a screen.
    void set_filled(bool filled);
    bool is_filled() const { return this->filled; }

    /// Adds an empty picture, over the ones before it: fill it with setImageFromRes()
    /// and the like. The tile's, gone with it or with clear_pictures().
    Picture* add_picture(Placement placement);
    void clear_pictures();

    void frame(aurore::FrameContext* ctx) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    void show_inks();

    aurore::Label* title = nullptr;
    CadranDigits* figure = nullptr;
    aurore::Label* note  = nullptr;
    aurore::Box* foot    = nullptr; ///< holds the pill
    std::vector<Picture*> pictures;
    bool filled = false;
};

/// Rows of tiles of uneven widths. Up and down go to the tile above or below
/// the middle of the one left, and several presses in a row keep to that middle,
/// so going down then up comes back to the same tile.
class Grid : public aurore::Box
{
  public:
    explicit Grid(float gap = 16);

    /// A row, under the ones before: `height` px, or a share of what is left (0).
    void add_row(float height = 0);
    /// At the end of the last row: `share` of its width against the others', or its
    /// own width (0: a shortcut).
    void add(aurore::View* view, float share = 1);

    aurore::View* getNextFocus(aurore::FocusDirection direction, aurore::View* current) override;

  private:
    float gap;
    aurore::View* reached = nullptr; ///< where up or down went last (compared, never read)
    float middle          = 0; ///< the middle those presses keep to
};

/// A small entry under the tiles: an icon, its name, and what there is to say
/// about it in amber ("to set"; "" for nothing). Focusable: give it a click action.
aurore::Box* shortcut(const std::string& icon, const std::string& text, const std::string& state = "");

/// Tabs on one line between the L and R keys, a line in the accent under the
/// one shown. They take no focus: L and R go from one to the next wherever the
/// focus is in the view given to bind(), and a touch on one shows it.
class Tabs : public aurore::Box
{
  public:
    explicit Tabs(const std::vector<std::string>& names, int selected = 0);

    /// L and R, for as long as the focus is in `screen` (a parent of these tabs).
    void bind(aurore::View* screen);
    /// Shows the tab `index`, and calls on_change when it is another one.
    void select(int index);
    int selected() const { return this->current; }
    void set_name(int index, const std::string& name);

    /// Called with the tab shown, after a press or select().
    std::function<void(int)> on_change;

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    std::vector<aurore::Label*> labels;
    aurore::Label* keys[2] = { nullptr, nullptr };
    int current            = 0;
    int left               = 0; ///< the tab the line comes from
    aurore::Time since     = 0;
    std::shared_ptr<Tabs*> self; ///< emptied with it: the screen's actions may last longer
};

/// Choices in a column at the left of a screen, one chosen, each with a count or
/// a value at its end, in named groups. A chooses.
class Column : public aurore::Box
{
  public:
    /// What stands before a name.
    enum class Lead
    {
        NONE,
        ICON, ///< `mark` is a CadranIcon's name; its square is in the accent when chosen
        INITIAL, ///< `mark` is a letter on a disc (an account)
        RADIO, ///< a ring, filled when chosen
    };

    Column();
    /// A group's name, over the entries added after it.
    void add_group(const std::string& name);
    /// An entry; returns its index, from 0, the groups' names left out.
    int add(const std::string& name, const std::string& count = "", Lead lead = Lead::NONE, const std::string& mark = "");
    void set_count(int index, const std::string& count);
    /// Marks `index` as chosen, without calling on_choose. One entry is chosen at
    /// a time in each group (a list of accounts over a list of periods).
    void choose(int index);
    bool is_chosen(int index) const;
    aurore::View* entry(int index) const;

    /// Called with the entry A was pressed on, once it is marked.
    std::function<void(int)> on_choose;

  private:
    struct Entry
    {
        std::string name;
        aurore::Box* row     = nullptr;
        aurore::Box* square  = nullptr;
        CadranIcon* icon     = nullptr;
        aurore::View* radio  = nullptr;
        aurore::Label* count = nullptr;
        Lead lead            = Lead::NONE;
        int group            = 0;
        bool chosen          = false;
    };
    void show(Entry& entry);
    std::vector<Entry> entries;
    int group = 0;
};

/// A name on one of the look's pieces: in STRONG, else at `weight` in the text's font.
void make_strong(aurore::Label* label, int weight = 600);

/// The ring of a choice, filled when it is the one (`size` px across).
aurore::View* radio_mark(bool chosen, float size = 28);
void set_radio_mark(aurore::View* mark, bool chosen);

/// Opens a sheet at the right of the screen, over it: a title, a text under it
/// ("" for none), then `content` (the sheet's from then on), which scrolls when
/// it is taller. B, or a touch beside it, closes it (ui::close_sheet() too).
/// `focus`: the view of `content` that takes the focus, its own first by default.
/// ui::pick() opens one under a profile whose `picker` is `side`.
void open_side_sheet(const std::string& title, const std::string& text, aurore::View* content, aurore::View* focus = nullptr);
} // namespace cadran::mosaic
