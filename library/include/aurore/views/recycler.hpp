// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <vector>
#include <aurore/core/application.hpp>
#include <aurore/core/bind.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/core/timer.hpp>
#include <aurore/core/type_ahead.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/header.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/rectangle.hpp>
#include <aurore/views/scrolling_frame.hpp>
#include <aurore/views/state_layer.hpp>

namespace aurore
{

/// A cell's place in a RecyclerFrame: its section and row (`item`: the row, or the
/// item's index for a grid).
struct IndexPath
{
    size_t section;
    int row;
    size_t item;

    IndexPath()
        : IndexPath(0, 0, 0)
    {
    }

    IndexPath(size_t section, size_t row, size_t item)
    {
        this->section = section;
        this->row     = row;
        this->item    = item;
    }

    IndexPath(size_t section, size_t row)
        : IndexPath(section, row, row)
    {
    }

    bool operator==(const IndexPath& other)
    {
        return section == other.section && row == other.row && item == other.item;
    }
};

/// A cell of a RecyclerFrame, reused as the list scrolls: subclass it, fill it in
/// RecyclerDataSource::cellForRow().
class RecyclerCell : public Box
{
  public:
    /// An empty cell.
    RecyclerCell();
    ~RecyclerCell();

    /**
     * Cell's position inside recycler frame
     */
    IndexPath getIndexPath() const { return indexPath; }

    /**
     * DO NOT USE! FOR INTERNAL USAGE ONLY!
     */
    void setIndexPath(IndexPath value);

    /**
     * A string used to identify a cell that is reusable.
     */
    std::string reuseIdentifier;

    /**
     * Prepares a reusable cell for reuse by the recycler frame's data source.
     */
    virtual void prepareForReuse() { }

    /// Makes an empty cell (registerCell's default).
    static RecyclerCell* create();

    void onFocusGained() override;
    void onFocusLost() override;
    void onTextScaleChanged() override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    /// Aurore's own row whatever the profile's `list` slot says: for a kit that
    /// dresses its rows itself (Cadran). Its height, its paddings and its lines
    /// are set again: call it before changing them.
    void setPlainRow();

    /// The platform's row it is drawn as, nullptr for Aurore's own
    const ListSpec* getRowSpec() const { return this->row; }

    /**
     * DO NOT USE! FOR INTERNAL USAGE ONLY! It is a line of a RecyclerFrame.
     */
    void setRecycled();

  protected:
    /// The row takes the form of the profile's `list` slot (docs/profiles.md,
    /// "Lists"), if it has one. DetailCell and RadioCell (and the cells made from
    /// them) do it once built; `radio`: it starts by a radio button.
    void dressAsRow(bool radio = false);

    /// The row has taken a form, or left it: getRowSpec()
    virtual void onRowForm() { }

    /// How far it is pressed, 0 to 1, for the platforms whose text then fades
    virtual void onRowPressed(float) { }

    /// What a platform's row shows of the hover, the press and the focus
    enum class RowState
    {
        SHOWN,
        HIDDEN, ///< nothing: a control on it does
        LIT, ///< as hovered: what it opened is still there
    };
    virtual RowState getRowState() { return RowState::SHOWN; }

    /// Another height for a row of the platform's: one with a value under its title
    void setRowHeight(float height);

    /// The height set grows with the text (Application::setTextScale), as a
    /// minimum height: a larger text keeps the cell's padding. DetailCell and
    /// RadioCell (and the cells made from them) do it for the height they
    /// have of their own: another one, set by the screen, stays as it is.
    void growWithText();

  private:
    void showSeparator(bool show);
    void applyRow();
    /// The row above (-1) or under (1) it on the same card
    RecyclerCell* joinedRow(int step);
    void drawJoinedRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawFluentRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);
    void drawMaterialRow(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);

    const ListSpec* row = nullptr;
    bool radio          = false;
    bool recycled       = false;
    ControlTransition wash; ///< a joined row's tint
    ControlTransition busy; ///< 0 to 1: the lines beside it go
    ControlTransition hover, press; ///< a row that has its own card
    ControlTransition corner; ///< the corners of a row that rounds them with its state
    std::unique_ptr<StateLayer> layer; ///< its hover and its ripple

    bool growsWithText = false;
    bool grown         = false;
    float grownFrom    = 0.0f; ///< the height growWithText() last read, in points (else 0)
    IndexPath indexPath;
    Event<InputType>::Subscription subscription;
};

/// A section's header in a RecyclerFrame: a title and a subtitle.
class RecyclerHeader
    : public RecyclerCell
{
  public:
    RecyclerHeader();

    /// The header's title.
    void setTitle(std::string text);
    /// The header's subtitle, on the right.
    void setSubtitle(std::string text);

    /// Makes an empty header.
    static RecyclerHeader* create();

  private:
    Header* header;
};

class RecyclerFrame;
/// What a RecyclerFrame shows: the app subclasses it and gives it with
/// RecyclerFrame::setDataSource().
class RecyclerDataSource
{
  public:
    /**
     * Asks the data source to return the number of sections in the recycler frame.
     */
    virtual int numberOfSections(RecyclerFrame* recycler) { return 1; }

    /**
     * Tells the data source to return the number of rows in a recycler frame.
     */
    virtual int numberOfRows(RecyclerFrame* recycler, int section) { return 0; }

    /**
     * Asks the data source for a cell to insert in a particular location of the recycler frame.
     */
    virtual RecyclerCell* cellForRow(RecyclerFrame* recycler, IndexPath index) { return nullptr; }

    /**
     * Asks the data source for a cell to display in the header of the specified section of the recycler frame.
     */
    virtual RecyclerCell* cellForHeader(RecyclerFrame* recycler, int section);

    /**
     * Asks the data source for the height to use for a row in a specified location.
     * Return -1 to use autoscaling.
     */
    virtual float heightForRow(RecyclerFrame* recycler, IndexPath index) { return -1; }

    /**
     * Asks the data source for the height to use for the header of a particular section.
     * Return -1 to use autoscaling.
     */
    virtual float heightForHeader(RecyclerFrame* recycler, int section);

    /**
     * Asks the data source for the title of the header of the specified section of the recycler frame.
     */
    virtual std::string titleForHeader(RecyclerFrame* recycler, int section) { return ""; }

    /**
     * Asks the data source for the text letters typed on a keyboard search the
     * row by, most often its title (docs/profiles.md, "Typing in a list").
     * Without it (every row's text empty) typing does nothing in the list.
     */
    virtual std::string textForRow(RecyclerFrame* recycler, IndexPath index) { return ""; }

    /**
     * Tells the data source a row is selected.
     */
    virtual void didSelectRowAt(RecyclerFrame* recycler, IndexPath index) { }

    virtual ~RecyclerDataSource() = default;
};

/// The box a RecyclerFrame lays its cells in, which asks it where the focus goes.
class RecyclerContentBox : public Box
{
  public:
    RecyclerContentBox(RecyclerFrame* recycler);
    View* getNextFocus(FocusDirection direction, View* currentView) override;

  private:
    RecyclerFrame* recycler;
};

/// A list that makes only the cells on screen, and reuses them as it
/// scrolls: a long list at the cost of a short one. Its rows come from a
/// RecyclerDataSource; its cells are registered by a reuse identifier
/// (registerCell) and taken back with dequeueReusableCell().
///
/// Letters typed on a keyboard go to the row that starts with them once the
/// data source has a RecyclerDataSource::textForRow().
class RecyclerFrame : public ScrollingFrame, public TypeAheadTarget
{
  public:
    /// An empty list; give it a data source and register its cells.
    RecyclerFrame();
    ~RecyclerFrame();

    /// The cell the focus goes to from `currentView` (cells off screen included).
    View* getNextCellFocus(FocusDirection direction, View* currentView);
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void onLayout() override;
    void onThemeChanged() override;
    void setPadding(float padding) override;
    void setPadding(float top, float right, float bottom, float left) override;
    void setPaddingTop(float top) override;
    void setPaddingRight(float right) override;
    void setPaddingBottom(float bottom) override;
    void setPaddingLeft(float left) override;

    /**
     * Set an object that acts as the data source of the recycler frame.
     *
     * deleteDataSource: set to false if source object deletion should NOT be
     * handled by the RecyclerFrame.
     */
    void setDataSource(RecyclerDataSource* source, bool deleteDataSource = true);

    /**
     * Get an object that acts as the data source of the recycler frame.
     */
    RecyclerDataSource* getDataSource() const;

    /**
     * Reloads the rows of the recycler frame.
     */
    void reloadData();

    /**
     * Registers a class for use in creating new recycler cells.
     */
    void registerCell(std::string identifier, std::function<RecyclerCell*(void)> allocation);

    /**
     * Returns a reusable recycler-frame cell object for the specified reuse identifier
     */
    RecyclerCell* dequeueReusableCell(std::string identifier);

    /**
     * Selects a row in the recycler frame identified by index path.
     */
    void selectRowAt(IndexPath indexPath, bool animated);

    /**
     * Used for initial recycler's frame calculation if rows autoscaling selected.
     * To provide more accurate height implement RecyclerDataSource::heightForRow().
     */
    float estimatedRowHeight = 44;

    /// The cell that takes the focus first.
    IndexPath getDefaultCellFocus()
    {
        return this->defaultCellFocus;
    }

    /// See getDefaultCellFocus().
    void setDefaultCellFocus(IndexPath indexPath)
    {
        this->defaultCellFocus = indexPath;
    }

    /// What was typed to search the list, empty when no search is under way
    std::string getTypedText();

    bool takesTyping() override;
    bool isTyping() override;
    bool erasesTyping() override;
    bool typed(const std::string& character) override;

    /// Makes a list for XML (`<aurore:RecyclerFrame>`).
    static View* create();

  private:
    RecyclerDataSource* dataSource = nullptr;
    bool deleteDataSource          = false;
    bool layouted                  = false;

    uint32_t visibleMin, visibleMax;

    IndexPath defaultCellFocus;

    float paddingTop    = 0;
    float paddingRight  = 0;
    float paddingBottom = 0;
    float paddingLeft   = 0;

    Box* contentBox;
    Rect renderedFrame;
    std::vector<Size> cacheFramesData;
    std::vector<IndexPath> cacheIndexPathData;
    std::vector<bool> cacheEstimated; ///< the heights that are only estimatedRowHeight, until the row is built
    std::map<std::string, std::vector<RecyclerCell*>*> queueMap;
    std::map<std::string, std::function<RecyclerCell*(void)>> allocationMap;

    bool checkSize();
    float oldWidth  = 0;
    float oldHeight = 0;

    void cacheCellFrames();
    void cellsRecyclingLoop();
    void jumpToVisibleRows(const Rect& visibleFrame);
    void queueReusableCell(RecyclerCell* cell);

    TypeAhead search;
    ActionIdentifier searchBack = ACTION_NONE; ///< B closes the field of the search
    std::unique_ptr<RepeatingTimer> searchEnd; ///< closes it when nothing more is typed
    RecyclerCell* keptAside = nullptr; ///< the cell that has the focus, during showRow()
    bool keepsFocused       = false; ///< showRow() is building the rows around one

    static TypeAheadSpec searchSpec();
    /// The places of the rows in the cached data, without the headers
    std::vector<size_t> searchedRows() const;
    TypeAhead::TextAt searchedText(const std::vector<size_t>& rows);
    /// Which of them has the focus, -1 for none
    int focusedRow(const std::vector<size_t>& rows) const;
    /// The row at this place of the cached data, scrolled to if it is not built, and what takes its focus
    View* showRow(size_t index);
    /// The rows not built yet are most likely as high as those that are: a far one is then where it is looked for
    void refineHeights();
    /// The cell kept aside can be used again once it lost the focus
    void releaseCell();
    void renewSearch();
    void endSearch();
    void drawSearch(NVGcontext* vg, float x, float y, float width, float height, FrameContext* ctx);

    void addCellAt(size_t index, size_t downSide);
    void removeCell(View* view);
};

} // namespace aurore
