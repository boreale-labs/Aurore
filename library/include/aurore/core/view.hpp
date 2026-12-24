// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <nanovg.h>
#include <stdio.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include <aurore/core/actions.hpp>
#include <aurore/core/animation.hpp>
#include <aurore/core/elevation.hpp>
#include <aurore/core/event.hpp>
#include <aurore/core/feedback.hpp>
#include <aurore/core/frame_context.hpp>
#include <aurore/core/geometry.hpp>
#include <aurore/core/gesture.hpp>
#include <aurore/core/safe_area.hpp>
#include <aurore/core/util.hpp>
#include <aurore/core/view_style.hpp>
#ifdef USE_LIBROMFS
#include <romfs/romfs.hpp>
#endif

/// Registers an "enum" XML attribute, which is just a string attribute with a map string -> enum inside
/// When using this macro please use the same (wonky) formatting as what you see in Box.cpp or View.cpp
/// otherwise clang-format will screw it up
#define AURORE_REGISTER_ENUM_XML_ATTRIBUTE(name, enumType, method, ...) \
    this->registerStringXMLAttribute(name, [this](std::string value) {                   \
        std::unordered_map<std::string, enumType> enumMap = __VA_ARGS__;                 \
        if (enumMap.contains(value))                                                    \
            method(enumMap[value]);                                                      \
        else                                                                             \
            aurore::View::fatalXML("Illegal value \"" + value + "\" for XML attribute \"" + name + "\"; expected " + aurore::View::listXMLValues(enumMap)); })

/// Shortcut to register an A key action (generic click) on a view given its id, that calls any function or method
/// To be used in activities or derivates of Box (internally uses the getView() method)
/// The function or method must return a boolean (true if the action was consumed, false otherwise) and take a single aurore::View*
/// parameter (useful to know what was clicked if you use the same listener for multiple views)
#define AURORE_REGISTER_CLICK_BY_ID(id, method) \
    this->getView(id)->registerClickAction([this](aurore::View* view) { return method(view); })

// Avoid conflicts with macro definitions in windows.h
#undef RGB
#undef TRANSPARENT
#undef RELATIVE
#undef ABSOLUTE

namespace tinyxml2
{
class XMLDocument;
class XMLElement;
}
struct YGNode;
struct YGConfig;

namespace aurore
{

const NVGcolor TRANSPARENT = nvgRGBA(0, 0, 0, 0);

/// For the XML errors (View::fatalXML): the file or resource a document was
/// read from, and the element being read while this lives
void nameXMLDocument(const tinyxml2::XMLDocument* document, const std::string& name);
/// While it lives, the XML element being read (named in View::fatalXML's errors).
struct ReadingXMLElement
{
    explicit ReadingXMLElement(const tinyxml2::XMLElement* element);
    ~ReadingXMLElement();
    ReadingXMLElement(const ReadingXMLElement&)            = delete;
    ReadingXMLElement& operator=(const ReadingXMLElement&) = delete;

  private:
    const tinyxml2::XMLElement* previous;
};

/// Focus direction when navigating
enum class FocusDirection
{
    UP,
    DOWN,
    LEFT,
    RIGHT
};

/// View background
enum class ViewBackground
{
    NONE,
    SIDEBAR,
    BACKDROP,
    SHAPE_COLOR,
    VERTICAL_LINEAR,
    HORIZONTAL_LINEAR,
};

enum class AlignSelf
{
    AUTO,
    FLEX_START,
    CENTER,
    FLEX_END,
    STRETCH,
    BASELINE,
    SPACE_BETWEEN,
    SPACE_AROUND,
};

/// View visibility
enum class Visibility
{
    VISIBLE, ///< the view is visible
    INVISIBLE, ///< the view is invisible but still takes some space
    GONE, ///< the view is invisible and doesn't take any space
};

/// Position attribute behavior
enum class PositionType
{
    RELATIVE, ///< position attributes offset the view from the base layout
    ABSOLUTE, ///< position attributes set the absolute coordinates of the view
    STATIC, ///< position attributes are ignored, and absolute children are placed against an ancestor that is not static
};

/// What the width and height of a view measure
enum class BoxSizing
{
    BORDER_BOX, ///< the whole view, padding and border included
    CONTENT_BOX, ///< the content only, padding and border are added to it
};

/// The animation to play when
/// pushing / popping an activity or
/// showing / hiding a view.
enum class TransitionAnimation
{
    FADE, ///< the old activity fades away and the new one fades in
    SLIDE_LEFT, ///< the old activity slides out to the left and the new one slides in from the right
    SLIDE_RIGHT, ///< inverted SLIDE_LEFT
    NONE,
    LINEAR,
};

/// A View shape's shadow type
enum class ShadowType
{
    NONE, ///< do not draw any shadow around the shape
    GENERIC, ///< generic all-purpose shadow
    CUSTOM, ///< customized shadow (use the provided methods to tweak it)
};

struct AppletFrameItem
{
    std::string title;
    std::string iconPath;

    void setIconFromRes(std::string name)
    {
#ifdef USE_LIBROMFS
        iconPath = "@res/" + name;
#else
        iconPath = std::string(AURORE_RESOURCES) + name;
#endif
    }

    void setIconFromFile(std::string path)
    {
        iconPath = path;
    }

    void setHintView(View* hintView);
    View* getHintView() { return hintView; }

    ~AppletFrameItem();

  private:
    View* hintView = nullptr;
};

extern const NVGcolor transparent;

class View;
class Box;
class AppletFrame;
class Subscription;
class Activity;

typedef Event<View*> GenericEvent;
typedef Event<> VoidEvent;

typedef std::function<void(void)> AutoAttributeHandler;
typedef std::function<void(int)> IntAttributeHandler;
typedef std::function<void(float)> FloatAttributeHandler;
typedef std::function<void(std::string)> StringAttributeHandler;
typedef std::function<void(NVGcolor)> ColorAttributeHandler;
typedef std::function<void(bool)> BoolAttributeHandler;
typedef std::function<void(std::string)> FilePathAttributeHandler;

/**
 * Some YG values are NAN if not set, wrecking our
 * calculations if we use them as they are
 */
float ntz(float value);

/// Superclass of all the other views.
///
/// The lifecycle of a view is:
///   new -> [willAppear -> willDisappear] -> delete
///
/// The app does the new; the library takes care of the rest.
///
/// willAppear and willDisappear can be called zero or multiple times
/// before deletion (in case of a TabLayout for instance)
class View
{
  private:
    ViewBackground background = ViewBackground::NONE;

    void drawBackground(NVGcontext* vg, FrameContext* ctx, Style style, Rect frame);
    void drawShadow(NVGcontext* vg, FrameContext* ctx, Style style, Rect frame);
    void drawThemeUnderlay(FrameContext* ctx, const Rect& frame);
    void drawThemeBackdrop(FrameContext* ctx, const Rect& frame);
    void drawBorder(NVGcontext* vg, FrameContext* ctx, Style style, Rect frame);
    void drawHighlight(NVGcontext* vg, Theme theme, float alpha, Style style, bool background);
    void drawClickAnimation(NVGcontext* vg, FrameContext* ctx, Rect frame);
    void drawWireframe(FrameContext* ctx, Rect frame);
    void drawLine(FrameContext* ctx, Rect frame);

    Animatable highlightAlpha   = 0.0f;
    float highlightPadding      = 0.0f;
    float highlightCornerRadius = 0.0f;
    std::array<bool, 4> highlightSquare {}; ///< the ring's corners that are not rounded

    Animatable clickAlpha = 0.0f; ///< animated between 0 and 1

    bool highlightShaking = false;
    Time highlightShakeStart;
    FocusDirection highlightShakeDirection;
    float highlightShakeAmplitude;

    bool fadeIn          = false; ///< is the fade in animation running?
    bool inFadeAnimation = false; ///< is any fade animation running?

    Theme* themeOverride = nullptr;
    std::unique_ptr<StyleOverride> styleOverride;

    bool hidden    = false;
    bool focusable = false;

    enum Sound focusSound = SOUND_FOCUS_CHANGE;

    bool hideHighlightBackground = false;
    bool hideHighlightBorder     = false;
    bool hideHighlight           = false;
    bool hideClickAnimation      = false;

    bool detached = false;
    Point detachedOrigin;

    Point translation;

    bool wireframeEnabled = false;
    bool clipsToBounds    = false;
    std::optional<PointerShape> pointerShape;
    float scaleX = 1.0f;
    float scaleY = 1.0f;

    void applyScale(NVGcontext* vg, const Rect& frame);
    // The scale of the views above this one: the focus ring is drawn on its own
    void applyParentsScale(NVGcontext* vg);

    std::vector<std::shared_ptr<Action>> actions;
    std::vector<GestureRecognizer*> gestureRecognizers;

    /**
     * Parent user data, typically the index of the view
     * in the internal layout structure
     */
    void* parentUserdata = nullptr;

    bool culled = true; ///< will be culled by the parent Box, if any

    float aspectRatio = 0;

    std::unordered_map<std::string, AutoAttributeHandler> autoAttributes;
    std::unordered_map<std::string, FloatAttributeHandler> percentageAttributes;
    std::unordered_map<std::string, FloatAttributeHandler> floatAttributes;
    std::unordered_map<std::string, StringAttributeHandler> stringAttributes;
    std::unordered_map<std::string, ColorAttributeHandler> colorAttributes;
    std::unordered_map<std::string, BoolAttributeHandler> boolAttributes;
    std::unordered_map<std::string, FilePathAttributeHandler> filePathAttributes;

    std::set<std::string> knownAttributes;

  protected:
    /// The XML attributes common to every view, one table for the process
    /// (a handler takes the view): a view's own tables hold only what its
    /// class registers. Looked up after the view's own, which win.
    struct CommonAttributes;
    static const CommonAttributes& commonAttributes();
    /// From a class's constructor: its own table in the common one's place,
    /// which holds the common ones too (lib/core/view_attributes.hpp).
    void shareAttributes(const CommonAttributes& table) { this->sharedAttributes = &table; }

  private:
    const CommonAttributes* sharedAttributes = nullptr;
    bool hasAutoAttribute(const std::string& name) const;
    bool hasPercentageAttribute(const std::string& name) const;
    bool hasFloatAttribute(const std::string& name) const;
    bool hasStringAttribute(const std::string& name) const;
    bool hasColorAttribute(const std::string& name) const;
    bool hasBoolAttribute(const std::string& name) const;
    bool hasFilePathAttribute(const std::string& name) const;
    void callAutoAttribute(const std::string& name);
    void callPercentageAttribute(const std::string& name, float value);
    void callFloatAttribute(const std::string& name, float value);
    void callStringAttribute(const std::string& name, std::string value);
    void callColorAttribute(const std::string& name, NVGcolor value);
    void callBoolAttribute(const std::string& name, bool value);
    void callFilePathAttribute(const std::string& name, std::string value);
    void printXMLAttributeErrorMessage(tinyxml2::XMLElement* element, std::string name, std::string value);

    unsigned maximumAllowedXMLElements = UINT_MAX;

    NVGcolor lineColor = TRANSPARENT;
    float lineTop      = 0;
    float lineRight    = 0;
    float lineBottom   = 0;
    float lineLeft     = 0;

    Visibility visibility = Visibility::VISIBLE;

    NVGcolor backgroundColor = TRANSPARENT;

    /// Background gradient colors for vertical linear style
    NVGcolor backgroundStartColor = TRANSPARENT;
    NVGcolor backgroundEndColor   = nvgRGBA(0, 0, 0, 200);
    /// Background corner radii for vertical linear style: top-left, top-right, bottom-right, bottom-left
    std::vector<float> backgroundRadius { 0.0f, 0.0f, 0.0f, 0.0f };

    NVGcolor borderColor             = TRANSPARENT;
    float borderThickness            = 0.0f;
    bool borderInside                = false;
    float cornerRadius               = 0.0f;
    std::array<float, 4> cornerRadii = { 0.0f, 0.0f, 0.0f, 0.0f }; // TL, TR, BR, BL
    ShadowType shadowType            = ShadowType::NONE;
    bool showShadow                  = true;
    ThemeArea themeArea              = ThemeArea::NONE;
    ElevationRole elevation          = ElevationRole::NONE;

    std::unordered_map<FocusDirection, std::string> customFocusById;
    std::unordered_map<FocusDirection, View*> customFocusByPtr;

    AppletFrameItem appletFrameItem;
    View* topScreenView = nullptr;

    int ptrLockCounter = 0;

  protected:
    /// How much of the focus ring is there, 0 to 1 (a spring may go over): for a view that draws its own
    float getHighlightAlpha() { return this->highlightAlpha.getValue(); }

    Animatable collapseState = 1.0f;

    bool focused = false;

    Activity* parentActivity = nullptr;
    Box* parent              = nullptr;

    GenericEvent focusEvent;
    GenericEvent focusLostEvent;

    YGNode* ygNode;

    std::string id = "";

    /// Helper functions to apply this view's alpha to a color
    NVGcolor a(NVGcolor color);
    NVGpaint a(NVGpaint paint);

    NVGcolor RGB(unsigned r, unsigned g, unsigned b)
    {
        return this->a(nvgRGB(r, g, b));
    }

    NVGcolor RGBA(unsigned r, unsigned g, unsigned b, unsigned a)
    {
        return this->a(nvgRGBA(r, g, b, a));
    }

    NVGcolor RGBf(float r, float g, float b)
    {
        return this->a(nvgRGBf(r, g, b));
    }

    NVGcolor RGBAf(float r, float g, float b, float a)
    {
        return this->a(nvgRGBAf(r, g, b, a));
    }

    NVGcolor shadowColor(NVGcolor color, float opacity);

    /**
     * Should the hint alpha be animated when
     * pushing the view?
     */
    virtual bool animateHint()
    {
        return false;
    }

  public:
    /**
     * Whether the highlight's border glides from the view that had the focus
     * to the next one (140 ms), rather than jumping. On by default; never
     * from one activity to another (a dialog opening, a page pushed).
     */
    static void setHighlightGlide(bool glide);

    /**
     * Draws the view (its background, content and highlight) scaled around
     * its centre, without laying anything out again: a pressed or focused
     * view grown or shrunk a little. Touch hit-testing keeps the unscaled
     * frame. XML: scale="1.05".
     */
    void setScale(float scale);
    void setScaleX(float scale);
    void setScaleY(float scale);
    float getScaleX() const { return scaleX; }
    float getScaleY() const { return scaleY; }

    /// A size or position left to the layout (`auto` in XML).
    static constexpr float AUTO = NAN;

    /// A folder whose xml/ files replace the built-in ones of the same name
    /// in createFromXMLResource(); one that cannot be read is logged, and the
    /// built-in one used.
    inline static std::string CUSTOM_RESOURCES_PATH;

    View();
    virtual ~View();

    /// How the view's background is drawn: none, the sidebar's, the backdrop, a plain colour or a gradient.
    void setBackground(ViewBackground background);

    /**
     * Sets a linear gradient background for the view, from start to end:
     * top to bottom (VERTICAL_LINEAR) or left to right (HORIZONTAL_LINEAR).
     */
    void setBackgroundLinearGradient(NVGcolor start, NVGcolor end, ViewBackground direction = ViewBackground::VERTICAL_LINEAR);

    /// Shakes the focus highlight towards `direction`: there is nothing to go to there.
    void shakeHighlight(FocusDirection direction);

    /// The view's position and size on the screen, after layout (getX(), getY(), getWidth(), getHeight()).
    Rect getFrame();
    /// The position on the screen, in layout units: the parents' positions and translations added.
    float getX();
    float getY();

    /// The position and size in the parent, as laid out by Yoga.
    Rect getLocalFrame();
    float getLocalX();
    float getLocalY();

    /// The size as laid out by Yoga; the height without the collapse when `includeCollapse` is false.
    float getWidth();
    float getHeight(bool includeCollapse = true);

    /**
     * Triggers a layout of the whole view tree. Must be called
     * after a yoga node property is changed.
     *
     * Only methods that change yoga nodes properties should
     * call this method.
     */
    virtual void invalidate();

    /**
     * Lays out now the trees that invalidate() only noted. invalidate() does
     * not lay the tree out at once: any number of changes in a frame cost one
     * layout, made here before the first read of a position or a size (every
     * getter of View does it) or before the frame is drawn. Code that reads
     * Yoga's results directly (getYGNode()) calls it first.
     */
    static void flushLayout();

    /**
     * Lays out the tree this view is the root of, if its layout is pending
     * and it has no parent yet: called when it is put in another tree.
     */
    void layoutBeforeJoining();

    /**
     * Called when a layout pass ends on that view.
     */
    virtual void onLayout() {};

    /**
     * Returns the view with the corresponding id in the view or its children,
     * or nullptr if it hasn't been found.
     *
     * Research is done recursively by traversing the tree starting from this view.
     * This view's parents are not traversed.
     */
    virtual View* getView(const std::string& id);

    // -----------------------------------------------------------
    // Flex layout properties
    // -----------------------------------------------------------

    /**
     * Sets the preferred width of the view. Use aurore::View::AUTO
     * to have the layout automatically resize the view.
     *
     * If set to anything else than AUTO, the view is guaranteed
     * to never shrink below the given width.
     */
    void setWidth(float width);

    /**
     * Sets the preferred height of the view. Use aurore::View::AUTO
     * to have the layout automatically resize the view.
     *
     * If set to anything else than AUTO, the view is guaranteed
     * to never shrink below the given height.
     */
    void setHeight(float height);

    /**
     * Sets the preferred width and height of the view. Use aurore::View::AUTO
     * to have the layout automatically resize the view.
     *
     * If set to anything else than AUTO, the view is guaranteed
     * to never shrink below the given height.
     */
    void setSize(Size size);

    /**
     * Shortcut to setWidth + setHeight.
     *
     * Only does one layout pass instead of two when using the two methods separately.
     */
    void setDimensions(float width, float height);

    /**
     * Sets the preferred width of the view in percentage of
     * the parent view width. Between 0.0f and 100.0f.
     */
    void setWidthPercentage(float percentage);

    /**
     * Sets the preferred height of the view in percentage of
     * the parent view height. Between 0.0f and 100.0f.
     */
    void setHeightPercentage(float percentage);

    /**
     * Sets the minimum width of the view, in pixels.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be less than the given min width.
     *
     * Use View::AUTO to disable the min width constraint.
     */
    void setMinWidth(float minWidth);

    /**
     * Sets the minimum height of the view, in pixels.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be less than the given max height.
     *
     * Use View::AUTO to disable the min height constraint.
     */
    void setMinHeight(float minHeight);

    /**
     * Sets the minimum width of the view, in parent width percentage.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be less than the given max width.
     *
     * Use View::AUTO to disable the min width constraint.
     */
    void setMinWidthPercentage(float percentage);

    /**
     * Sets the minimum height of the view, in parent height percentage.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be less than the given max height.
     *
     * Use View::AUTO to disable the min height constraint.
     */
    void setMinHeightPercentage(float percentage);

    /**
     * Sets the maximum width of the view, in pixels.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be larger than the given max width.
     *
     * Use View::AUTO to disable the max width constraint.
     */
    void setMaxWidth(float maxWidth);

    /**
     * Sets the maximum height of the view, in pixels.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be larger than the given max height.
     *
     * Use View::AUTO to disable the max height constraint.
     */
    void setMaxHeight(float maxHeight);

    /**
     * Sets the maximum width of the view, in parent width percentage.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be larger than the given max width.
     *
     * Use View::AUTO to disable the max width constraint.
     */
    void setMaxWidthPercentage(float percentage);

    /**
     * Sets the maximum height of the view, in parent height percentage.
     *
     * This constraint is stronger than the grow factor: the view
     * is guaranteed to never be larger than the given max height.
     *
     * Use View::AUTO to disable the max height constraint.
     */
    void setMaxHeightPercentage(float percentage);

    /**
     * Sets the grow factor of the view, aka the percentage
     * of remaining space to give this view, in the containing box axis.
     * Opposite of shrink.
     * Default is 0.0f;
     */
    void setGrow(float grow);

    /**
     * Sets the shrink factor of the view, aka the percentage of space
     * the view is allowed to shrink for if there is not enough space for everyone
     * in the contaning box axis. Opposite of grow.
     * Default is 1.0f;
     */
    void setShrink(float shrink);

    /**
     * Sets the margin of the view, aka the space that separates
     * this view and the surrounding ones in all 4 directions.
     *
     * Use aurore::View::AUTO to have the layout automatically select the
     * margin.
     *
     * Only works with views that have parents - top level views that are pushed
     * on the stack don't have parents.
     *
     * Only does one layout pass instead of four when using the four methods separately.
     */
    void setMargins(float top, float right, float bottom, float left);

    /**
     * Sets the top margin of the view, aka the space that separates
     * this view and the surrounding ones.
     *
     * Only works with views that have parents - top level views that are pushed
     * on the stack don't have parents.
     *
     * Use aurore::View::AUTO to have the layout automatically select the
     * margin.
     */
    void setMarginTop(float top);

    /**
     * Sets the right margin of the view, aka the space that separates
     * this view and the surrounding ones.
     *
     * Only works with views that have parents - top level views that are pushed
     * on the stack don't have parents.
     *
     * Use aurore::View::AUTO to have the layout automatically select the
     * margin.
     */
    void setMarginRight(float right);

    float getMarginRight();
    float getMarginLeft();

    /**
     * Sets the bottom margin of the view, aka the space that separates
     * this view and the surrounding ones.
     *
     * Only works with views that have parents - top level views that are pushed
     * on the stack don't have parents.
     *
     * Use aurore::View::AUTO to have the layout automatically select the
     * margin.
     */
    void setMarginBottom(float right);

    /**
     * Sets the right margin of the view, aka the space that separates
     * this view and the surrounding ones.
     *
     * Only works with views that have parents - top level views that are pushed
     * on the stack don't have parents.
     *
     * Use aurore::View::AUTO to have the layout automatically select the
     * margin.
     */
    void setMarginLeft(float left);

    /**
     * Sets the visibility of the view.
     */
    void setVisibility(Visibility visibility);

    /**
     * Gets the visibility of the view.
     */
    Visibility getVisibility();

    /**
     * Sets the top position of the view, in pixels.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     *
     * If relative, it will simply offset the view by the given amount.
     *
     * If absolute, it will behave like the "display: absolute;" CSS property
     * and move the view freely in its parent. Use 0 to snap to the parent top edge.
     * Absolute positioning ignores padding.
     *
     * Use View::AUTO to disable (not the same as 0).
     */
    void setPositionTop(float pos);

    /**
     * Sets the right position of the view, in pixels.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     *
     * If relative, it will simply offset the view by the given amount.
     *
     * If absolute, it will behave like the "display: absolute;" CSS property
     * and move the view freely in its parent. Use 0 to snap to the parent right edge.
     * Absolute positioning ignores padding.
     *
     * Use View::AUTO to disable (not the same as 0).
     */
    void setPositionRight(float pos);

    /**
     * Sets the bottom position of the view, in pixels.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     *
     * If relative, it will simply offset the view by the given amount.
     *
     * If absolute, it will behave like the "display: absolute;" CSS property
     * and move the view freely in its parent. Use 0 to snap to the parent bottom edge.
     * Absolute positioning ignores padding.
     *
     * Use View::AUTO to disable (not the same as 0).
     */
    void setPositionBottom(float pos);

    /**
     * Sets the left position of the view, in pixels.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     *
     * If relative, it will simply offset the view by the given amount.
     *
     * If absolute, it will behave like the "display: absolute;" CSS property
     * and move the view freely in its parent. Use 0 to snap to the parent left edge.
     * Absolute positioning ignores padding.
     *
     * Use View::AUTO to disable (not the same as 0).
     */
    void setPositionLeft(float pos);

    /**
     * Sets the top position of the view, in percents.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     */
    void setPositionTopPercentage(float percentage);

    /**
     * Sets the right position of the view, in percents.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     */
    void setPositionRightPercentage(float percentage);

    /**
     * Sets the bottom position of the view, in percentage.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     */
    void setPositionBottomPercentage(float percentage);

    /**
     * Sets the left position of the view, in percents.
     *
     * The behavior of this attribute changes depending on the
     * position type of the view.
     */
    void setPositionLeftPercentage(float percentage);

    /**
     * Sets the "position type" of the view, aka the behavior
     * of the 4 position attributes.
     *
     * Default is RELATIVE.
     */
    void setPositionType(PositionType type);

    /**
     * Sets the id of the view.
     */
    void setId(std::string id);

    /**
     * The view's id (setId, or the XML's id attribute), "" for none.
     */
    const std::string& getId() const
    {
        return this->id;
    }

    /**
     * Overrides align items of the parent box.
     *
     * Default is AUTO.
     */
    void setAlignSelf(AlignSelf align);

    /**
     * Sets what the width and height of the view measure.
     *
     * Default is BORDER_BOX.
     */
    void setBoxSizing(BoxSizing sizing);

    // -----------------------------------------------------------
    // Styling and view shape properties
    // -----------------------------------------------------------

    /**
     * Sets the line color for the view. To be used with setLineTop(),
     * setLineRight()...
     *
     * The "line" is separate from the shape "border".
     */
    inline void setLineColor(NVGcolor color)
    {
        if (this->transitionStyle("lineColor", StyleValue::of(color)))
            return;
        this->lineColor = color;
    }

    /**
     * Sets the top line thickness. Use setLineColor()
     * to change the line color.
     *
     * The "line" is separate from the shape "border".
     */
    inline void setLineTop(float thickness)
    {
        this->lineTop = thickness;
    }

    /**
     * Sets the right line thickness. Use setLineColor()
     * to change the line color.
     *
     * The "line" is separate from the shape "border".
     */
    inline void setLineRight(float thickness)
    {
        this->lineRight = thickness;
    }

    /**
     * Sets the bottom line thickness. Use setLineColor()
     * to change the line color.
     *
     * The "line" is separate from the shape "border".
     */
    inline void setLineBottom(float thickness)
    {
        this->lineBottom = thickness;
    }

    /**
     * Sets the left line thickness. Use setLineColor()
     * to change the line color.
     *
     * The "line" is separate from the shape "border".
     */
    inline void setLineLeft(float thickness)
    {
        this->lineLeft = thickness;
    }

    /**
     * Sets the view shape background color.
     */
    inline void setBackgroundColor(NVGcolor color)
    {
        if (this->transitionStyle("backgroundColor", StyleValue::of(color)))
            return;
        this->backgroundColor = color;
        this->setBackground(ViewBackground::SHAPE_COLOR);
    }

    /**
     * Sets the view shape border color.
     */
    inline void setBorderColor(NVGcolor color)
    {
        if (this->transitionStyle("borderColor", StyleValue::of(color)))
            return;
        this->borderColor = color;
    }

    ViewBackground getBackground() const { return this->background; }
    NVGcolor getBackgroundColor() const { return this->backgroundColor; }
    NVGcolor getBorderColor() const { return this->borderColor; }

    /**
     * Sets the view shape border thickness.
     */
    inline void setBorderThickness(float thickness)
    {
        if (this->transitionStyle("borderThickness", StyleValue::of(thickness)))
            return;
        this->borderThickness = thickness;
    }

    inline float getBorderThickness()
    {
        return this->borderThickness;
    }

    /**
     * Draws the border inside the view's edge, as desktop toolkits do, in place of
     * astride it (the default): a line of 1 is then one sharp line of pixels.
     */
    void setBorderInside(bool inside) { this->borderInside = inside; }
    bool isBorderInside() const { return this->borderInside; }

    /**
     * Sets the view shape corner radius (uniform).
     * 0 means no rounded corners.
     */
    inline void setCornerRadius(float radius)
    {
        if (this->transitionStyle("cornerRadius", StyleValue::of(radius)))
            return;
        this->cornerRadius   = radius;
        this->cornerRadii[0] = radius;
        this->cornerRadii[1] = radius;
        this->cornerRadii[2] = radius;
        this->cornerRadii[3] = radius;
    }

    /**
     * Sets the view shape corner radii individually.
     * Order: top-left, top-right, bottom-right, bottom-left.
     */
    inline void setCornerRadius(float topLeft, float topRight, float bottomRight, float bottomLeft)
    {
        this->cornerRadii[0] = topLeft;
        this->cornerRadii[1] = topRight;
        this->cornerRadii[2] = bottomRight;
        this->cornerRadii[3] = bottomLeft;
        this->cornerRadius   = (topLeft == topRight && topRight == bottomRight && bottomRight == bottomLeft) ? topLeft : 0.0f;
    }

    inline float getCornerRadius()
    {
        return this->cornerRadius;
    }

    /**
     * The area of the theme's decorations this view is (docs/themes.md,
     * Decorations): HEADER, SIDEBAR or DIALOG. Its picture (backdrop.header,
     * .sidebar, .dialog) is drawn over the view's background, under its
     * content, in its corners. A DIALOG in a translucent colour over a
     * theme's background image has that image drawn under it first, dimmed
     * by aurore/backdrop, so that it does not show the screen behind it. A
     * HEADER is drawn across the whole width of its parent (an AppletFrame),
     * when that parent is a screen's (not in a dialog). NONE by default; the
     * core's header, sidebar, dialogs and dropdowns are set.
     */
    void setThemeArea(ThemeArea area) { this->themeArea = area; }
    ThemeArea getThemeArea() const { return this->themeArea; }

    /**
     * What this view is lifted as: a profile with an `[elevation]` for that
     * role gives it its platform's shadows, tone and material, in place of
     * the shadow type (docs/profiles.md, "Elevation"). Without one, nothing
     * changes. Its background must be a plain colour.
     */
    void setElevation(ElevationRole role) { this->elevation = role; }
    ElevationRole getElevation() const { return this->elevation; }

    /**
     * Sets the view shape shadow type.
     * Default is NONE.
     */
    inline void setShadowType(ShadowType type)
    {
        this->shadowType = type;
    }

    /**
     * Sets the shadow visibility.
     */
    inline void setShadowVisibility(bool visible)
    {
        this->showShadow = visible;
    }

    /**
     * If set to true, the highlight background will be hidden for this view
     * (the white rectangle that goes behind the view, replacing the usual background shape).
     */
    inline void setHideHighlightBackground(bool hide)
    {
        this->hideHighlightBackground = hide;
    }

    /**
     * If set to true, the highlight border will be hidden for this view.
     */
    inline void setHideHighlightBorder(bool hide)
    {
        this->hideHighlightBorder = hide;
    }

    /**
     * If set to true, the highlight will be hidden for this view.
     */
    inline void setHideHighlight(bool hide)
    {
        this->hideHighlight = hide;
    }

    /// No click animation when the view is clicked.
    inline void setHideClickAnimation(bool hide)
    {
        this->hideClickAnimation = hide;
    }

    /**
     * Sets the highlight padding of the view, aka the space between the
     * highlight rectangle and the view. The highlight rect is enlarged, the view is untouched.
     */
    inline void setHighlightPadding(float padding)
    {
        this->highlightPadding = padding;
    }

    /**
     * Sets the highlight rectangle corner radius.
     */
    inline void setHighlightCornerRadius(float radius)
    {
        this->highlightCornerRadius = radius;
    }

    /**
     * The corners a thin ring (the `ring-*` and `frame` focuses) follows
     * without rounding them: top left, top right, bottom right, bottom left.
     * For a view that is a part of a rounded one, a row in a card.
     */
    inline void setHighlightSquareCorners(const std::array<bool, 4>& square)
    {
        this->highlightSquare = square;
    }

    // -----------------------------------------------------------

    /**
     * Returns the "nearest" view with the corresponding id, or nullptr if none has
     * been found. "Nearest" means the closest in the vicinity
     * of this view. The siblings are searched as well as its children.
     *
     * Research is done by traversing the tree upwards, starting from this view.
     * The current algorithm is very inefficient.
     */
    virtual View* getNearestView(const std::string& id);

    /**
     * Creates a view from the given XML file content.
     *
     * The method handleXMLElement() is executed for each child node in the XML.
     *
     * Uses the internal lookup table to instantiate the views.
     * Use registerXMLView() to add your own views to the table so that
     * you can use them in your own XML files.
     */
    static View* createFromXMLString(std::string_view xml);

    /**
     * Creates a view from the given XML element (node and attributes).
     *
     * Elements nest at most 64 levels deep, the files aurore:View includes
     * counted (a file including itself is an error, not a stack overflow).
     *
     * The method handleXMLElement() is executed for each child node in the XML.
     *
     * Uses the internal lookup table to instantiate the views.
     * Use registerXMLView() to add your own views to the table so that
     * you can use them in your own XML files.
     */
    static View* createFromXMLElement(tinyxml2::XMLElement* element);

    /**
     * Creates a view from the given XML file path.
     *
     * The method handleXMLElement() is executed for each child node in the XML.
     *
     * Uses the internal lookup table to instantiate the views.
     * Use registerXMLView() to add your own views to the table so that
     * you can use them in your own XML files.
     */
    static View* createFromXMLFile(std::string path);

    /**
     * Creates a view from the given XML resource file name.
     *
     * The method handleXMLElement() is executed for each child node in the XML.
     *
     * Uses the internal lookup table to instantiate the views.
     * Use registerXMLView() to add your own views to the table so that
     * you can use them in your own XML files.
     */
    static View* createFromXMLResource(std::string name);

    /**
     * Handles a child XML element.
     *
     * You can redefine this method to handle child XML like
     * as you want in your own views.
     *
     * If left unimplemented, will throw an exception because raw
     * views cannot handle child XML elements (Boxes can).
     */
    virtual void handleXMLElement(tinyxml2::XMLElement* element);

    /**
     * Applies the attributes of the given XML element to the view.
     *
     * You can add your own attributes to by calling registerXMLAttribute()
     * in the view constructor.
     */
    virtual void applyXMLAttributes(tinyxml2::XMLElement* element);

    /**
     * Applies the given attribute to the view.
     *
     * You can add your own attributes to by calling registerXMLAttribute()
     * in the view constructor.
     */
    virtual bool applyXMLAttribute(const std::string& name, const std::string& value);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has the value "auto".
     */
    void registerAutoXMLAttribute(std::string name, AutoAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has a percentage value (an integer with "%" suffix).
     * The given float value is guaranteed to be between 0.0f and 1.0f.
     */
    void registerPercentageXMLAttribute(std::string name, FloatAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has an integer, float, `@style` or "px" value.
     */
    void registerFloatXMLAttribute(std::string name, FloatAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has a string or `@i18n` value.
     *
     * If you use string as a type, you can only have one handler for the attribute.
     */
    void registerStringXMLAttribute(std::string name, StringAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has a color value ("#XXXXXX" or "#XXXXXXXX")
     * or a `@theme` value.
     */
    void registerColorXMLAttribute(std::string name, ColorAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has a boolean value ("true" or "false").
     */
    void registerBoolXMLAttribute(std::string name, BoolAttributeHandler handler);

    /**
     * Register a new XML attribute with the given name and handler
     * method. You can have multiple attributes registered with the same
     * name but different types / handlers, except if the type is string.
     *
     * The method will be called if the attribute has a file path value ("@res/" or raw path).
     */
    void registerFilePathXMLAttribute(std::string name, FilePathAttributeHandler handler);

    /**
     * Get the XML document for the XML file, creating a new one if none is cached.
     */
    static std::shared_ptr<tinyxml2::XMLDocument> getXMLCache(std::string_view path);

    /**
     * Drops the cached document of an XML file, which is then read again
     * (hot reload). The document stays in memory: views made from it may
     * still point into it.
     */
    static void forgetXMLCache(const std::string& path);

    /**
     * Returns if the given XML attribute name is valid for that view.
     */
    bool isXMLAttributeValid(std::string attributeName);

    /**
     * Describes the document's parse error for a fatal message: where it comes
     * from (the path, or the resource being loaded), the line and tinyxml2's
     * own text.
     */
    static std::string describeXMLError(tinyxml2::XMLDocument* document, const std::string& source = "");

    /**
     * The XML resource being loaded, named in the parse errors of a document
     * given as a string.
     */
    static std::string currentXMLResource;

    /**
     * Where an element is: "file:line" (the path or the resource it was
     * loaded from), "line N" for an XML string.
     */
    static std::string describeXMLLocation(const tinyxml2::XMLElement* element);

    /**
     * fatal() for an XML error, the message prefixed with where the element
     * being read is ("file:line: <tag>: ").
     */
    [[noreturn]] static void fatalXML(const std::string& message);

    /**
     * The known name closest to `name` (a typo's), or "" when none is close.
     */
    static std::string closestXMLName(const std::string& name, const std::vector<std::string>& known);

    /// An enumeration's values, sorted, for an error message
    template <typename T>
    static std::string listXMLValues(const std::unordered_map<std::string, T>& values)
    {
        std::vector<std::string> names;
        for (const auto& entry : values)
            names.push_back(entry.first);
        std::sort(names.begin(), names.end());
        std::string list;
        for (const std::string& name : names)
            list += (list.empty() ? "" : ", ") + name;
        return list;
    }

    /**
     * Sets the maximum number of allowed children XML elements
     * when using a view of that class in an XML file.
     */
    void setMaximumAllowedXMLElements(unsigned max);

    unsigned getMaximumAllowedXMLElements();

    /**
     * If set to true, will force the view to be translucent.
     */
    void setInFadeAnimation(bool translucent);

    /**
     * Sets the view to be focusable.
     *
     * Required to be able to use actions that need
     * focus on that view (such as an A press).
     */
    inline void setFocusable(bool focusable)
    {
        this->focusable = focusable;
    }

    /// Whether the view takes the focus: focusable, and visible.
    bool isFocusable();

    /**
     * Removes view from it's parent
     */
    void removeFromSuperView(bool free = true);

    /**
     * Sets the sound to play when this view gets focused.
     */
    inline void setFocusSound(enum Sound sound)
    {
        this->focusSound = sound;
    }

    virtual enum Sound getFocusSound();

    /**
     * Sets the detached flag to true.
     * This action is irreversible.
     *
     * A detached view will, as the name suggests, not be
     * attached to their parent Yoga node. That means that invalidation
     * and layout need to be taken care of manually by the parent.
     *
     * detach() must be called before adding the view to the parent.
     */
    void detach();

    /// See detach().
    bool isDetached();

    /**
     * Sets the position of the view, if detached.
     */
    void setDetachedPosition(float x, float y);

    /**
     * Sets the position X of the view, if detached.
     */
    void setDetachedPositionX(float x);

    /**
     * Sets the position Y of the view, if detached.
     */
    void setDetachedPositionY(float y);

    /**
     * Gets detached position of the view.
     */
    Point getDetachedPosition() const
    {
        return detachedOrigin;
    }

    /// The box this view is in (Box::addView sets it; `parentUserdata` is the box's own).
    void setParent(Box* parent, void* parentUserdata = nullptr);
    Box* getParent();
    bool hasParent();

    void* getParentUserData();

    typedef std::vector<std::shared_ptr<Action>>::iterator ActionIterator;

    template <class ButtonType>
    ActionIterator getAction(ButtonType button);

    /// The action registered under `identifier`, or getActions().end().
    ActionIterator getAction(ActionIdentifier identifier);

    /**
     * Registers an action with the given parameters. The listener will be fired when the user presses
     * the key when the view is focused.
     *
     * The listener should return true if the action was consumed, false otherwise.
     * The sound will only be played if the listener returned true.
     *
     * A hidden action will not show up in the bottom-right hints.
     *
     * Returns the identifier for the action, so it can be unregistered later on. Returns ACTION_NONE if the
     * action was not registered.
     */
    template <class ButtonType, class ActionType>
    ActionIdentifier registerAction(const std::string& hintText, ButtonType button, const ActionListener& actionListener, bool hidden = false, bool allowRepeating = false, enum Sound sound = SOUND_NONE);

    /// The same, on a controller button.
    ActionIdentifier registerAction(const std::string& hintText, ControllerButton button, const ActionListener& actionListener, bool hidden = false, bool allowRepeating = false, enum Sound sound = SOUND_NONE);

    /// An action on a keyboard key (a combination with modifiers): no hint, no sound.
    ActionIdentifier registerAction(AuroreKeyCombination key, const ActionListener& actionListener, bool allowRepeating = false);

    void func(AuroreKeyCombination key);

    /**
     * Unregisters an action with the given identifier.
     */
    void unregisterAction(ActionIdentifier identifier);

    /**
     * Shortcut to register a generic "A OK" click action.
     */
    void registerClickAction(const ActionListener& actionListener);

    /// Changes the hint of the action on `button`.
    void updateActionHint(enum ControllerButton button, const std::string& hintText);
    /// Turns the action on `button` on or off (an action off runs nothing and shows no hint).
    void setActionAvailable(enum ControllerButton button, bool available);
    /// The same for every action of the view.
    void setActionsAvailable(bool available) const;

    /**
     * Shows or hides the hint of the action on `button` (the action still
     * works), as registerAction's `hidden` but while the view lives.
     */
    void setActionHidden(enum ControllerButton button, bool hidden);

    void resetClickAnimation();
    /// Plays the click animation (the flash over the view).
    void playClickAnimation(bool reverse = false, bool animateBack = true, bool force = false);

    /// The view's class name ("Label", "Box"…).
    std::string getClassString() const;

    /// The class name and the id, for logs: `Label (id="title")`.
    std::string describe() const;

    /// The view's Yoga node.
    YGNode* getYGNode();

    /// The actions registered on the view.
    const std::vector<std::shared_ptr<Action>>& getActions();

    /**
     * Get the vector of all gesture recognizers attached to that view.
     */
    const std::vector<GestureRecognizer*>& getGestureRecognizers();

    /**
     * Interrupt every recognizer on this view.
     * If onlyIfUnsureState == true, only recognizers with
     * current state UNSURE will be interupted
     */
    void interruptGestures(bool onlyIfUnsureState);

    /**
     * Add new gesture recognizer on this view.
     */
    void addGestureRecognizer(GestureRecognizer* recognizer);

    /**
     * Removes a recognizer added with addGestureRecognizer and deletes it
     * (false if the view did not have it). Not from one of its own
     * callbacks: the gesture being handled still uses it.
     */
    bool removeGestureRecognizer(GestureRecognizer* recognizer);

    /**
     * Called each frame when touch is registered.
     *
     * @returns sound to play invoked by touch recognizers.
     */
    Sound gestureRecognizerRequest(TouchState touch, MouseState mouse, View* firstResponder);

    /**
     * Called each frame
     * Do not override it to draw your view,
     * override draw() instead
     */
    virtual void frame(FrameContext* ctx);

    /**
     * Called each frame
     */
    void frameHighlight(FrameContext* ctx);

    /**
     * Called by frame() to draw the view onscreen.
     * Views should not draw outside of their bounds (they
     * may be clipped if they do so).
     */
    virtual void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) = 0;

    /**
     * Called when the view will appear
     * on screen, before or after layout().
     *
     * Can be called if the view has
     * already appeared, so be careful.
     */
    virtual void willAppear(bool resetState = false)
    {
        // Nothing to do
    }

    /**
     * Called when the view will disappear
     * from the screen.
     *
     * Can be called if the view has
     * already disappeared, so be careful.
     */
    virtual void willDisappear(bool resetState = false)
    {
        // Nothing to do
    }

    /**
     * Called when the show() animation (fade in)
     * ends
     */
    virtual void onShowAnimationEnd() {};

    /**
     * Shows the view with a fade in animation.
     */
    virtual void show(std::function<void(void)> cb);

    /**
     * Shows the view with a fade in animation, or no animation at all.
     */
    virtual void show(std::function<void(void)> cb, bool animate, float animationDuration);

    /**
     * Returns the duration of the view show / hide animation.
     */
    virtual float getShowAnimationDuration(TransitionAnimation animation);

    /**
     * Hides the view in a collapse animation
     */
    void collapse(bool animated = true);

    /// Whether collapse() hid the view.
    bool isCollapsed();

    /// The view's opacity, 0 to 1 (a transition when its style has one).
    void setAlpha(float alpha);

    /**
     * Shows the view in a expand animation (opposite
     * of collapse)
     */
    void expand(bool animated = true);

    /**
     * Hides the view with a fade out animation.
     */
    virtual void hide(std::function<void(void)> cb);

    /**
     * Hides the view with a fade out animation, or no animation at all.
     */
    virtual void hide(std::function<void(void)> cb, bool animate, float animationDuration);

    /// Whether hide() hid the view.
    bool isHidden();

    /**
     * Is this view translucent?
     *
     * If you override it please return
     * <value> || View::isTranslucent()
     * to keep the fadeIn transition
     */
    virtual bool isTranslucent();

    /// Whether the view has the focus.
    bool isFocused();

    /**
     * Returns the default view to focus when focusing this view
     * Typically the view itself or one of its children.
     *
     * Returning nullptr means that the view is not focusable
     * (and neither are its children)
     *
     * By default, a view is focusable if the flag is set to true with setFocusable()
     * and if the view is visible.
     *
     * When pressing a key, the flow is :
     *    1. starting from the currently focused view's parent, traverse the tree upwards and
     *       repeatedly call getNextFocus() on every view until we find a next view to focus or meet the end of the tree
     *    2. if a view is found, getNextFocus() will internally call getDefaultFocus() for the selected child
     *    3. give focus to the result, if it exists
     */
    virtual View* getDefaultFocus();

    /**
     * Returns the view to focus with the corresponding screen coordinates in the view or its children,
     * or nullptr if it hasn't been found.
     *
     * Research is done recursively by traversing the tree starting from this view.
     * This view's parents are not traversed.
     */
    virtual View* hitTest(Point point);

    /**
     * Returns the next view to focus given the requested direction
     * and the currently focused view (as parent user data)
     *
     * Returning nullptr means that there is no next view to focus
     * in that direction - getNextFocus will then be called on our
     * parent if any
     */
    virtual View* getNextFocus(FocusDirection direction, View* currentView);

    /**
     * Sets a custom navigation route from this view to the target one.
     */
    void setCustomNavigationRoute(FocusDirection direction, View* target);

    /**
     * Sets a custom navigation route from this view to the target one, by ID.
     * The final target view will be the "nearest" with the given ID.
     *
     * Resolution of the ID to View is made when the navigation event occurs, not when the
     * route is registered.
     */
    void setCustomNavigationRoute(FocusDirection direction, std::string targetId);

    bool hasCustomNavigationRouteByPtr(FocusDirection direction);
    bool hasCustomNavigationRouteById(FocusDirection direction);

    View* getCustomNavigationRoutePtr(FocusDirection direction);
    std::string getCustomNavigationRouteId(FocusDirection direction);

    /**
     * Fired when focus is gained.
     */
    virtual void onFocusGained();

    /**
     * Fired when focus is lost.
     */
    virtual void onFocusLost();

    /**
     * Fired when focus is gained on this view's parent, or the parent of the parent...
     */
    virtual void onParentFocusGained(View* focusedView);

    /**
     * Fired when focus is lost on one of this view's parents. Works similarly to
     * onParentFocusGained().
     */
    virtual void onParentFocusLost(View* focusedView);

    /**
     * Fired when the window size changes, after updating
     * layout.
     */
    virtual void onWindowSizeChanged()
    {
        // Nothing by default
    }

    /**
     * Takes the window's safe area on the edges in `reach` that the view
     * keeps clear of, and gives the views in it theirs (Box::setSafeArea).
     * Nothing for a view without children.
     */
    virtual void applySafeArea(SafeAreaEdges reach) { }

    /// Fired with the view when it gains the focus.
    GenericEvent* getFocusEvent();
    /// Fired with the view when it loses the focus.
    GenericEvent* getFocusLostEvent();

    Animatable alpha = 1.0f;

    /// The opacity drawn: the view's alpha times its parents'.
    virtual float getAlpha(bool child = false);

    float getClickAlpha() { return this->clickAlpha; }

    /**
     * Forces this view and its children to use
     * the specified theme.
     */
    void overrideTheme(Theme* newTheme);

    /**
     * Draws this view and its children with these metrics over the app's
     * (`style["aurore/button/corner_radius"]`…): the same card with another
     * radius, a list with thicker lines, a dialog with its own padding. Only
     * what a view reads from the `style` it draws with changes, at once, as
     * the theme's `[metrics]` do; what a view reads when it is made (paddings,
     * sizes) is not, build it again. An empty map takes the override off.
     * Overrides of nested views add up, the inner one winning. Render thread
     * and main thread alike: set it from the main thread.
     */
    void setStyleOverride(const std::unordered_map<std::string, float>& metrics);
    /// Whether this view has an override of its own (not one it inherits).
    bool hasStyleOverride() const { return this->styleOverride != nullptr; }

    /**
     * Enables / disable culling for that view.
     *
     * To disable culling for all child views
     * of a Box use setCullingEnabled on the box.
     */
    void setCulled(bool culled)
    {
        this->culled = culled;
    }

    bool isCulled()
    {
        return this->culled;
    }

    /// The width over the height, kept by the layout (values <= 0 are ignored).
    void setAspectRatio(float value);

    float getAspectRatio();

    /**
     * Sets the background corner radii of the view. Only for vertical linear style.
     */
    void setBackgroundCornerRadii(float topLeft, float topRight, float bottomRight, float bottomLeft)
    {
        this->backgroundRadius = { topLeft, topRight, bottomRight, bottomLeft };
    }

    /**
     * Sets the Y translation of this view.
     *
     * Translation is applied after the layout phase. Use relative position
     * and setPosition methods if possible instead.
     */
    void setTranslationY(float translateY);

    /**
     * Sets the X translation of this view.
     *
     * Translation is applied after the layout phase. Use relative position
     * and setPosition methods if possible instead.
     */
    void setTranslationX(float translateX);

    /**
     * Wireframe mode allows you to see the view size and margins (and
     * padding if applicable) directly in your app.
     *
     * Useful to diagnose views misplacements or display bugs.
     */
    void setWireframeEnabled(bool wireframe);

    bool isWireframeEnabled();

    /**
     * Resolves the value of the given XML attribute string.
     * Applies i18n if the value is an "@i18n/" string, returns the
     * string as it is otherwise.
     */
    static std::string getStringXMLAttributeValue(std::string value);

    /**
     * Resolves the value of the given XML attribute file path.
     * Returns the full path of the resource if it starts with "@res/", returns the
     * path as it is otherwise. A resource path with ".." is refused: "".
     */
    static std::string getFilePathXMLAttributeValue(std::string value);

    AppletFrameItem* getAppletFrameItem()
    {
        return &this->appletFrameItem;
    }

    void updateAppletFrameItem();

    /// What the top screen shows while this view, or one inside it, has the
    /// focus (the New 3DS's, aurore/core/top_screen.hpp): a list's preview
    /// of the item chosen, its details. The view owns it, and frees the one
    /// it replaces. The nearest to the focus wins, then the activity's
    /// (Activity::setTopScreenView()), then TopScreenHeader.
    void setTopScreenView(View* view);
    View* getTopScreenView() { return this->topScreenView; }

    /**
     * The shape the mouse pointer takes over this view and its children
     * (XML `pointer="arrow | hand | ibeam"`): a hand on a link, an I-beam on a
     * text that can be edited. Nothing (the default) leaves it to the parent, then to
     * the profile (`[behavior] pointer`, docs/profiles.md). Seen where there is a mouse.
     */
    void setPointerShape(std::optional<PointerShape> shape) { this->pointerShape = shape; }
    std::optional<PointerShape> getPointerShape() const { return this->pointerShape; }

    /// Whether the children are clipped to the view's frame when drawn.
    bool getClipsToBounds() const
    {
        return clipsToBounds;
    }

    void setClipsToBounds(bool value)
    {
        clipsToBounds = value;
    }

    /// The AppletFrame the view is in, or nullptr.
    virtual AppletFrame* getAppletFrame();

    /// Pushes `view` as the content of the view's AppletFrame (a page inside the frame).
    void present(View* view);
    /// Pops the AppletFrame's content back to the one before, then runs `cb`.
    virtual void dismiss(std::function<void(void)> cb = [] {});

    /**
     * A token that expires when this view is deleted. A task that comes back
     * to the view from another thread captures it by value and checks it on
     * the UI thread, before it touches the view:
     *
     *   aurore::async([this, alive = aliveToken()] {
     *       auto result = work(); // not `this`: the view may be gone
     *       aurore::sync([this, alive, result] {
     *           if (alive.expired())
     *               return;
     *           ...
     *       });
     *   });
     *
     * Checked on another thread it only says the view was alive then.
     */
    std::weak_ptr<void> aliveToken();
    /// Keeps the view from being deleted by the deletion pool while a pointer to it
    /// is in use (counted: one ptrUnlock() per ptrLock()).
    void ptrLock();
    void ptrUnlock();
    /// Whether a ptrLock() holds the view.
    bool isPtrLocked();
    /// Deletes the view at the end of the frame (Application::addToFreeQueue).
    void freeView();

    /// The activity the view is in, through its parents; nullptr when none.
    Activity* getParentActivity();
    void setParentActivity(Activity* activity);

    // -----------------------------------------------------------
    // State styles, transitions, bindings, accessibility
    // (docs/styles.md). Nothing is kept for a view that uses none.
    // -----------------------------------------------------------

    /**
     * While `state` is on, the style property `property` takes `value`
     * (as XML writes it: "#rrggbb", "rgba(…)", "@theme/…", "4", "@style/…"),
     * and goes back to what it was when no state styles it any more.
     * XML: focus:backgroundColor="@theme/aurore/accent", pressed:scale="0.96",
     * disabled:alpha="0.4", hover:borderColor="#ffffff". A "@theme/" value is
     * read when the state comes on, so it follows the theme. Returns false
     * for a property the view does not have.
     */
    bool setStateStyle(StyleState state, const std::string& property, const std::string& value);

    /**
     * Turns a style state on or off. FOCUS, PRESSED and HOVER follow the
     * focus, the click animation and the mouse by themselves; DISABLED is the
     * app's (a Button sets it from its ButtonState).
     */
    void setStyleState(StyleState state, bool on);
    bool hasStyleState(StyleState state);
    /**
     * Follows the mouse and the press (hasStyleState(HOVER) and (PRESSED))
     * without any state style: for a view that draws them itself.
     */
    void setTracksPointer(bool tracks);

    /**
     * Animates the changes of style properties instead of applying them at
     * once, the state styles' as well as the setters' (setBackgroundColor…):
     * "backgroundColor 150ms ease-out, scale 120ms" or "all 200ms". The
     * easing is linear, ease, ease-in, ease-out, ease-in-out, or one of
     * tweeny's (quadraticOut, backOut…). Skipped while the app asks for
     * reduced motion (Application::getReduceMotion). An empty spec removes
     * them. XML: transition="…". Returns false (and changes nothing) for a
     * spec it cannot read.
     */
    bool setTransition(const std::string& spec);

    /**
     * The style properties the states and transitions work on, by name:
     * backgroundColor, borderColor, lineColor (colours), borderThickness,
     * cornerRadius, alpha, scale (numbers); a Label adds textColor, a
     * Rectangle color, a Button textColor. Only properties that are drawn,
     * never laid out. A subclass adds its own by overriding both and calling
     * the base for the others.
     */
    virtual bool getStyleProperty(const std::string& name, StyleValue* value);
    virtual bool setStyleProperty(const std::string& name, const StyleValue& value);

    /**
     * Keeps `subscription` (an Observable's) as long as the view lives:
     * what binds a view to an Observable ends with the view.
     */
    void keepSubscription(Subscription&& subscription);

    /**
     * Binds a property of the view to an observable of the data models
     * (Application::registerModel, Activity::registerModel):
     * "text: profile.name, visible: profile.online". Properties: text (a
     * string, int or float observable; views that have a text: Label,
     * Button, cells), visible (bool: VISIBLE or GONE), and every style
     * property (float or NVGcolor). Returns false for a spec it cannot read;
     * a model not registered yet is looked up again when the view joins an
     * activity. XML: bind="…".
     */
    bool bind(const std::string& spec);

    /**
     * Sets the view's text, for bind="text: …"; false when it has none.
     */
    virtual bool setBoundText(const std::string& text) { return false; }

    /**
     * What the view is and what it says, for the focus announcer
     * (Application::setFocusAnnouncer). By default a Label says its text, a
     * Button and the cells their title, a focusable Box the texts shown in
     * it. XML: accessibilityRole="button", accessibilityLabel="@i18n/…".
     */
    void setAccessibilityRole(AccessibilityRole role);
    /// See setAccessibilityRole().
    AccessibilityRole getAccessibilityRole();
    void setAccessibilityLabel(const std::string& label);
    std::string getAccessibilityLabel();

    /**
     * What the view is set to, said after its role: a cell's detail, "on"
     * or "off" for a BooleanCell, "40%" for a slider. XML:
     * accessibilityValue="…".
     */
    void setAccessibilityValue(const std::string& value);
    std::string getAccessibilityValue();

    /**
     * The chosen one of its kind (a picker's current row, a checked radio
     * cell): "selected" is said after its value.
     */
    void setAccessibilitySelected(bool selected);
    bool isAccessibilitySelected();

    /**
     * Where the view is among the rows it belongs to, from 1, said as
     * "3 of 10": a recycler's cell its row in its section, a cell, a
     * button or a tab among the focusable views of its parent. False when
     * that says nothing (a view alone, a label).
     */
    virtual bool getAccessibilityPosition(int* index, int* count);

    /**
     * What is announced when the view takes the focus: its label, then its
     * role, its value and state in the app's language and its place
     * ("Wi-Fi, switch, on, 2 of 5"; "Save, button, disabled").
     */
    virtual std::string getAccessibilityDescription();

    /**
     * The texts shown in the view, for a label made of them: its own label
     * for a view with no children, else the labels of the views under it
     * (a focusable one left out: it speaks for itself), joined by ", ".
     * Nothing for a hidden view.
     */
    std::string getAccessibilityText();

    /**
     * Says the view's value and state again (Application::announce) when it
     * has the focus and the user pressed or touched something in the last
     * 2 s (not a value changing on its own): called by the views whose value
     * changes in place (a toggle flipped, a slider moved, a detail changed).
     */
    void announceAccessibilityValue();

    /**
     * Resolves the bindings left pending in this view and its children
     * against `activity`'s models (its own activity's when nullptr), then
     * the application's. Called when a tree joins an activity.
     */
    void resolveBindings(Activity* activity = nullptr);

    /**
     * Called on every view of the screens when the text scale changes
     * (Application::setTextScale): a view that measures text marks itself
     * dirty here.
     */
    virtual void onTextScaleChanged() { }

    /**
     * Draws the style property `property` (backgroundColor, textColor…, see
     * getStyleProperty) in the theme colour `key` ("aurore/text"), now and
     * again each time the theme changes (a theme file, the light or dark
     * variant). XML does it for every "@theme/…" colour. A colour the app
     * sets on the property afterwards (setTextColor…) replaces the key.
     * An empty key only forgets the property's key (the colour stays).
     * Returns false for a property the view does not have or an unknown key.
     */
    bool setThemeColor(const std::string& property, const std::string& key);

    /**
     * The key setThemeColor gave `property`, "" when it has none.
     */
    std::string getThemeColor(const std::string& property);

    /**
     * Called on every view of the screens when the theme changes
     * (Application::getThemeChangedEvent): the colours given by key
     * (setThemeColor) take their new values, the state styles read their
     * "@theme/" values again. A view that keeps other colours of its own
     * looks them up again here, then calls the base. A Box goes on to its
     * children.
     */
    virtual void onThemeChanged();

  protected:
    /**
     * The view's own role and label when the app gave none.
     */
    virtual AccessibilityRole getDefaultAccessibilityRole() { return AccessibilityRole::NONE; }
    virtual std::string getDefaultAccessibilityLabel() { return ""; }
    virtual std::string getDefaultAccessibilityValue() { return ""; }
    virtual bool getDefaultAccessibilitySelected() { return false; }

    /**
     * Called by a style property's setter before it changes the value:
     * true when a transition takes the change over (the setter then returns
     * without changing anything). Cheap for a view with no transition.
     */
    bool transitionStyle(const char* name, const StyleValue& to)
    {
        return this->extras && this->startTransition(name, to);
    }

  private:
    friend class Application;
    friend class PageTransition;
    std::shared_ptr<void> alive; ///< see aliveToken()
    struct Extras;
    struct ExtrasDeleter
    {
        void operator()(Extras* extras) const;
    };
    std::unique_ptr<Extras, ExtrasDeleter> extras;
    Extras& getExtras();
    /// The focus, the click animation and the mouse: recorded only for a
    /// view that has state styles (or extras already).
    void noteStyleState(StyleState state, bool on);
    void notePress(bool pressed, bool releaseLater);
    void applyPendingStyles();
    bool hasStateStyle(StyleState state);
    bool startTransition(const char* name, const StyleValue& to);
    void updateStateStyles();
    bool bindOne(const std::string& property, const std::string& path, Activity* activity);
    static bool parseStyleValue(const std::string& text, StyleValue::Type type, StyleValue* value);
    static unsigned pendingBindings;

    /// setThemeColor's: the property, its key, and the colour set last (to
    /// tell the app's own changes from ours)
    struct ThemeColor
    {
        std::string property;
        std::string key;
        NVGcolor applied;
    };
    std::unique_ptr<std::vector<ThemeColor>> themeColors;
};

} // namespace aurore
