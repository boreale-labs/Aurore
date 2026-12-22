// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <memory>
#include <string>
#include <vector>

#include <aurore/core/box.hpp>
#include <aurore/core/event.hpp>
#include <aurore/core/type_ahead.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/state_layer.hpp>

namespace aurore
{

class ControlDropdown;
class ScrollingFrame;

/// Between a list and the control it was opened from, which may be gone before it
struct DropdownLink
{
    ControlDropdown* control = nullptr; ///< nullptr once it is gone
    bool open                = false;
    float content            = 1.0f; ///< the opacity of the value: WinUI's fades under the list
};

/**
 * The control that shows one choice of a drop-down list and opens it, drawn as a
 * platform's toolkit does (the `dropdown` slot of a profile, docs/profiles.md): a
 * box with an arrow, or the value and its arrow alone. A SelectorCell shows its
 * value in one. It takes no focus of its own: the cell it is in does.
 */
class ControlDropdown : public Box
{
  public:
    /// `kit` must have a list: dropdownSpec(kit)
    explicit ControlDropdown(ControlKit kit);
    ~ControlDropdown() override;

    /// The kit the profile names for its drop-down lists
    static ControlKit kitOf();

    ControlKit getKit() const { return this->kit; }
    const DropdownSpec& getSpec() const { return this->spec; }

    /// The value, moved there
    void setLabel(Label* label);
    /// The title of its row, moved over the value where the kit writes it there (`labelTop`)
    void setTitle(Label* title);
    /// Gives both back to whoever moves them next
    void releaseLabels();
    /// The view whose hover, press and focus it shows, the cell it is in
    void setOwner(View* owner);

    /// Opens its list over the screen. `chosen` is called with the line picked, and
    /// `dismissed` once the list is gone; neither when it is closed without a choice.
    void open(const std::string& title, const std::vector<std::string>& values, int selected, Event<int>::Callback chosen, Event<int>::Callback dismissed = nullptr);
    bool isOpen() const { return this->link->open; }

    /// What its list is placed from: the box, or the arrow alone
    Rect getAnchor();

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  protected:
    // The value, without the arrow's glyph
    std::string getDefaultAccessibilityLabel() override { return this->label ? this->label->getFullText() : ""; }

  private:
    ControlKit kit;
    const DropdownSpec& spec;
    Label* label    = nullptr;
    Label* title    = nullptr;
    Box* lines      = nullptr; ///< the title and the value under it
    View* arrow     = nullptr;
    bool arrowDrawn = false; ///< by draw(), for lack of the platform's icon
    View* owner     = nullptr;
    std::shared_ptr<DropdownLink> link;
    ControlTransition hover, press, line;
};

/// A line of a DropdownList
class DropdownItem : public Box
{
  public:
    DropdownItem(ControlKit kit, const std::string& text, float fontSize, bool chosen);

    Label* getLabel() const { return this->label; }
    /// Lit as the list's own current line (Breeze)
    void setCurrent(bool current) { this->current = current; }

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::CELL; }
    std::string getDefaultAccessibilityLabel() override { return this->label->getFullText(); }
    bool getDefaultAccessibilitySelected() override { return this->chosen; }

  private:
    ControlKit kit;
    const DropdownSpec& spec;
    Label* label;
    View* check     = nullptr;
    bool checkDrawn = false;
    bool chosen;
    bool current = false;
    bool inkOn   = false; ///< the label has the ink of what is on the accent
    ControlTransition pill;
    StateLayer layer; ///< Material's
};

/// The list a ControlDropdown opens: use ControlDropdown::open(). Letters typed on a
/// keyboard go to a line or, where the profile says `filter`, keep those that start with them
class DropdownList : public Box, public TypeAheadTarget
{
  public:
    DropdownList(ControlKit kit, const std::string& title, const std::vector<std::string>& values, float fontSize, int selected,
        std::shared_ptr<DropdownLink> link, Event<int>::Callback chosen, Event<int>::Callback dismissed);
    ~DropdownList() override;

    /// Where the list is in the window, its outline included
    const DropdownFit& getFit() const { return this->fit; }
    DropdownItem* getItem(int index) const { return this->items[index]; }

    /// What was typed to search it
    const std::string& getTypedText() const { return this->search.getText(); }

    bool takesTyping() override;
    bool isTyping() override;
    bool erasesTyping() override { return this->filtering; }
    bool ownsLetters() override { return true; }
    bool typed(const std::string& character) override;

    bool isTranslucent() override { return true; }
    View* getDefaultFocus() override;
    void show(std::function<void(void)> cb, bool animate, float animationDuration) override;
    void hide(std::function<void(void)> cb, bool animated, float animationDuration) override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

  protected:
    float getShowAnimationDuration(TransitionAnimation animation) override;
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::LIST; }
    std::string getDefaultAccessibilityLabel() override { return this->title; }

  private:
    ControlKit kit;
    const DropdownSpec& spec;
    std::string title;
    Rect anchor; ///< where the control was when it opened, or when the window last changed
    Size window;
    float widest = 0, itemHeight = 0; ///< of its lines
    std::shared_ptr<DropdownLink> link;
    Event<int>::Callback chosen, dismissed;
    DropdownFit fit {};
    ScrollingFrame* frame = nullptr;
    std::vector<DropdownItem*> items;
    int selected;
    int current; ///< the line that is lit, on Breeze: the last one focused or hovered
    View* lastFocus = nullptr;
    bool closing = false, moving = false;
    Animatable clock = 0.0f; ///< ms since it started to open or to close

    TypeAhead search;
    bool filtering = false; ///< the field of the search is over the lines

    void filter();
    void place();
    void run(float ms, std::function<void(bool)> then);
    void close(int index);
    void drawSurface(NVGcontext* vg, FrameContext* ctx);
    float grow(NVGcontext* vg, float ms);
};

} // namespace aurore
