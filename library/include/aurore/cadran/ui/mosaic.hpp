// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// cadran::mosaic — the pieces of the `mosaique` profile (docs/profiles.md): a
// landscape behind the whole screen, a stage that opens on it, panes of glass
// around, the uneven grid that holds them, a shortcut under them, tabs on L and
// R, a column of choices with their counts, a sheet at the side of the screen. They take the colours,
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

/// The screens Cadran dresses have make_backdrop()'s light behind them: under this
/// profile, and under `horizon` (cadran/ui/horizon.hpp).
bool has_backdrop();

/// The font of the look an app may bring, none is built in: a semi-bold of the text's
/// font for the names and the states ("cadran/strong"). Without it they are in the text's
/// own semi-bold where it has one (Aurore's font has a single weight).
/// Loads it (a AURORE_ASSET() path, or a file's), the text's fonts behind it for the
/// letters it has not. Once the window is there, before the first screen.
[[nodiscard]] bool load_strong_face(const std::string& path);
/// Whether it was loaded.
bool has_strong_face();

/// The light behind a screen, an absolute view to add first in a frame: the
/// accent from the top left corner, a violet from the bottom right one. The
/// screens Cadran dresses have it already when has_backdrop(). Drawn as
/// cadran::make_glow() is: not with the lighter effects, nor without the glow.
aurore::View* make_backdrop();

/// The sky, the mountains and the water behind a main screen: an absolute view to add
/// first, as large as the screen. Its pictures are the app's, placed on a screen of
/// 1280 x 720 whatever the window's; until they are there, or without any, a sky in the
/// theme's colours. What is under the last of them is the theme's background: a picture
/// that stops before the bottom ends in it.
class Landscape : public aurore::Box
{
  public:
    Landscape();

    /// Adds an empty picture over the ones before it, at (x, y): fill it with
    /// setImageFromRGBA() and the like. Gone with clear_pictures().
    aurore::Image* add_picture(float x, float y, float width, float height);
    void clear_pictures();
    void removeView(aurore::View* view, bool free = true) override;
    void clearViews(bool free = true) override;

    /// `y` px down a screen of 720, in this window: where the landscape has it, for what
    /// an app lays out over it.
    static float down(float y);
    /// The shore of a lake, `y` px down a screen of 720 (negative: none, as at first): a
    /// strip of land there; and without any picture hills over it, so that what is drawn
    /// on the shore still stands on something.
    void set_shore(float y);
    /// `picture`, one of these pictures, over the lake: under the shore the same texture
    /// upside down, `strength` of it, fading into the background. nullptr: none.
    void reflect(aurore::Image* picture, float strength = 0.6f);
    /// What is written on the sky reads on any picture: a veil of the background over the
    /// left of it, `strength` at the edge, gone `width` of the screen further, and others
    /// along the top and under the shore. 0: none, as at first.
    void set_veil(float strength, float width = 0.52f);

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    void draw_veil(NVGcontext* vg, float x, float y, float width, float height, aurore::Theme theme);
    void draw_hills(NVGcontext* vg, float x, float width, float shore, aurore::Theme theme);
    void draw_shore(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style, aurore::FrameContext* ctx);

    std::vector<aurore::Image*> pictures;
    aurore::Image* mirrored = nullptr; ///< one of them
    float mirror            = 0; ///< how much of it
    float shore             = -1;
    float veil              = 0;
    float veiled            = 0; ///< how far across
};

/// What a state says about itself.
enum class Tone
{
    QUIET, ///< a fact
    ACCENT, ///< in order
    WARN, ///< something to see to
    DANGER, ///< something wrong
};

/// The ink of a tone, a key of the theme.
const char* ink_of(Tone tone);

/// A state in words, a dot before it when it is more than a fact.
class State : public aurore::Box
{
  public:
    explicit State(float size = 19);
    /// "" hides it.
    void set(const std::string& text, Tone tone = Tone::QUIET);
    const std::string& text() const { return this->words; }

  private:
    std::string words;
    aurore::View* dot    = nullptr;
    aurore::Label* label = nullptr;
};

/// A tile: a pane of glass over the landscape, an icon, its title and its state.
/// The icon is over the words, or beside them where the tile is low.
/// A focusable cell: give it a click action. What it says when it takes the
/// focus is the texts in it.
class Tile : public aurore::Box
{
  public:
    explicit Tile(const std::string& title, const std::string& icon = "", bool low = false);

    void set_title(const std::string& title);
    void set_state(const std::string& text, Tone tone = Tone::QUIET) { this->state->set(text, tone); }

    void frame(aurore::FrameContext* ctx) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    aurore::Label* title = nullptr;
    State* state         = nullptr;
};

/// The tile the screen is about, open on the landscape: its title, an arc over the
/// ground with a large figure and a note under it, and at the foot what A does.
/// The arc stands in the middle of the stage, its ends on the ground.
/// Focusable as a Tile is.
class Stage : public aurore::Box
{
  public:
    /// `ground`: how far under its top the ground of the landscape is; `radius`: the arc's.
    explicit Stage(const std::string& title, float ground = 308, float radius = 232);

    /// "40 min": the figures large, the words after them half as much. "" takes it away.
    void set_figure(const std::string& figure);
    /// Under the figure; on two lines at most when there is none.
    void set_note(const std::string& note);
    /// On a button at the foot. "" takes it away.
    void set_offer(const std::string& text, const std::string& icon = "");
    /// How much of the arc is behind, 0 to 1, a light at its end; negative: no arc.
    void set_arc(float part, Tone tone = Tone::ACCENT);

    void frame(aurore::FrameContext* ctx) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    void draw_arc(NVGcontext* vg, float cx, float ground, aurore::FrameContext* ctx);

    aurore::Label* title = nullptr;
    CadranDigits* figure = nullptr;
    aurore::Label* note  = nullptr;
    aurore::Box* foot    = nullptr;
    float ground, radius;
    float part = -1;
    Tone tone  = Tone::ACCENT;
};

/// Rows of tiles of uneven widths, and stacks of them in a row. The focus goes to the
/// nearest tile that way, whatever the row or the stack it is in; several presses in a
/// row up and down, or left and right, keep to the middle of the tile left, so going
/// down then up comes back to it.
class Grid : public aurore::Box
{
  public:
    explicit Grid(float gap = 16);

    /// A row, under the ones before: `height` px, or a share of what is left (0).
    void add_row(float height = 0);
    /// At the end of the last row: `share` of its width against the others', or its
    /// own width (0: a shortcut).
    void add(aurore::View* view, float share = 1);
    /// The same, one above the other, each as high as the next.
    void add_stack(const std::vector<aurore::View*>& views, float share = 1);

    aurore::View* getNextFocus(aurore::FocusDirection direction, aurore::View* current) override;

  private:
    aurore::Box* make_part(aurore::Axis axis);

    float gap;
    aurore::View* reached = nullptr; ///< where the last press went (compared, never read)
    bool upright          = false; ///< that press was up or down
    float middle          = 0; ///< the middle those presses keep to
};

/// A small entry under the tiles: an icon, its name, and what there is to say
/// about it in amber ("to set"; "" for nothing), `height` px high. Focusable: give it
/// a click action.
aurore::Box* shortcut(const std::string& icon, const std::string& text, const std::string& state = "", float height = 44);

/// Tabs on one line between the L and R keys, a line in the accent under the
/// one shown, or that one on a pill. They take no focus: L and R go from one to the next wherever the
/// focus is in the view given to bind(), and a touch on one shows it.
class Tabs : public aurore::Box
{
  public:
    /// What says which one is shown.
    enum class Mark
    {
        LINE, ///< a line in the accent under it
        PILL, ///< a pill in the text's ink behind it, its name in the background's
    };

    explicit Tabs(const std::vector<std::string>& names, int selected = 0, Mark mark = Mark::LINE);

    /// L and R, for as long as the focus is in `screen` (a parent of these tabs).
    void bind(aurore::View* screen);
    /// Shows the tab `index`, and calls on_change when it is another one.
    void select(int index);
    /// L (-1) or R (+1), by the pad or by a touch on the key: the tab beside the
    /// one shown. Past an end nothing changes, unless `wraps`.
    void step(int by);
    int selected() const { return this->current; }
    void set_name(int index, const std::string& name);

    /// Called with the tab shown, after a press or select().
    std::function<void(int)> on_change;

    /// R on the last tab shows the first, L on the first the last.
    bool wraps = false;

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
        aurore::FrameContext* ctx) override;

  private:
    const char* ink(bool shown) const;
    void draw_mark(NVGcontext* vg, float y, float height, aurore::FrameContext* ctx);

    Mark mark;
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
    using aurore::Box::show;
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
