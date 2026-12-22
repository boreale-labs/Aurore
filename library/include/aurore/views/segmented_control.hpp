// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <string>
#include <vector>

#include <aurore/core/box.hpp>
#include <aurore/core/event.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/state_layer.hpp>

namespace aurore
{

class SegmentedControl;

/// A segment of a SegmentedControl: it takes the focus, A or a click selects it
class Segment : public Box
{
  public:
    Segment(SegmentedControl* control, const std::string& text);

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    const std::string& getText() const { return this->text; }

  protected:
    AccessibilityRole getDefaultAccessibilityRole() override { return AccessibilityRole::TAB; }
    std::string getDefaultAccessibilityLabel() override { return this->text; }
    bool getDefaultAccessibilitySelected() override;

  private:
    friend class SegmentedControl;

    SegmentedControl* control;
    std::string text;
    Label* label;
    ControlTransition on; ///< 0 to 1 as it is selected
    ControlTransition hover, press;
    StateLayer layer; ///< Material's: its hover and its ripple

    float naturalWidth(); ///< its text's and what goes around it
    void ink(NVGcolor color);
};

/**
 * One of several choices, side by side, all in sight: a view of a screen, an
 * order, a period. Two to five short words; more go in a SelectorCell. Drawn
 * as the platform's own on a native profile (the `segmented` slot,
 * docs/profiles.md): WinUI's selector bar, Material's segmented buttons,
 * libadwaita's toggle group...
 *
 *     <aurore:SegmentedControl selected="1">
 *         <aurore:Segment label="@i18n/app/day"/>
 *         <aurore:Segment label="@i18n/app/week"/>
 *     </aurore:SegmentedControl>
 *
 * Left and right go from one segment to the other, A selects. It takes the
 * width of its segments, or shares the one it is given between them.
 */
class SegmentedControl : public Box
{
  public:
    SegmentedControl();

    void setSegments(const std::vector<std::string>& texts);
    void addSegment(const std::string& text);
    size_t getSegmentCount() const { return this->segments.size(); }
    Segment* getSegment(size_t index) { return index < this->segments.size() ? this->segments[index] : nullptr; }

    /// Selects a segment, without firing the event. Out of range: ignored.
    void setSelected(size_t index, bool animated = true);
    size_t getSelected() const { return this->selected; }

    /// Fired when the user selects another segment, with its index
    Event<size_t>* getSelectedEvent() { return &this->selectedEvent; }

    ControlKit getKit() const { return this->kit; }

    View* getDefaultFocus() override;
    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;
    void handleXMLElement(tinyxml2::XMLElement* element) override;

    static View* create();

  private:
    friend class Segment;

    ControlKit kit;
    std::vector<Segment*> segments;
    size_t selected = 0;
    ControlTransition mark; ///< the index of the segment its mark is on, on its way to the selected one
    Event<size_t> selectedEvent;

    const SegmentedSpec& spec() const;
    void share(); ///< the same width for every segment
    void select(Segment* segment); ///< by the user
};

} // namespace aurore
