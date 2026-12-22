// SPDX-FileCopyrightText: 2019-2021 natinusala
// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-FileCopyrightText: 2019 p-sam
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <memory>
#include <aurore/core/bind.hpp>

#include <aurore/core/box.hpp>
#include <aurore/core/event.hpp>
#include <aurore/core/navigation.hpp>
#include <aurore/views/bottom_bar.hpp>
#include <aurore/views/control_mark.hpp>
#include <aurore/views/image.hpp>
#include <aurore/views/label.hpp>
#include <aurore/views/scrolling_frame.hpp>

namespace aurore
{

class Sidebar;

enum class HeaderStyle
{
    REGULAR,
    POPUP
};

// A Horizon settings-like frame, with header and footer (no sidebar)
class AppletFrame : public Box
{
  public:
    AppletFrame();
    AppletFrame(View* contentView);

    ~AppletFrame();

    void handleXMLElement(tinyxml2::XMLElement* element) override;

    void pushContentView(View* view);
    void popContentView(std::function<void(void)> cb = [] {});
    void popToRootContentView(std::function<void(void)> cb = [] {});

    void setTitle(std::string title);
    void setIcon(std::string path);

    void setHeaderVisibility(Visibility visibility);
    void setFooterVisibility(Visibility visibility);

    /// With a top screen to show it (the New 3DS's, aurore/core/top_screen.hpp),
    /// the header goes there: TopScreenHeader shows the frame's title, and
    /// the screen below gets the header's room. Only a regular header that
    /// shows the title alone moves: one with views added to it (tools, a
    /// hint view) stays, as does a popup's. True by default; false keeps it
    /// on the app's screen (XML: headerOnTopScreen).
    void setHeaderOnTopScreen(bool onTopScreen);

    void setHeaderStyle(HeaderStyle style);
    void updateAppletFrameItem();

    /**
     * The profile's `header = large-title` (iOS, docs/profiles.md): a bar
     * whose title is small and centred, and a large title under it, which
     * leaves with the page when the content is a list that scrolls from the
     * top. `header = adwaita` (GNOME) and `header = breeze` (KDE): the bar of
     * their toolkit, in two parts over a TabFrame with a pane (the frame's
     * title over the pane, the tab's over the page), with a way back when
     * there is a page or a screen under this one. A kit that dresses the
     * header itself (Cadran) goes back to the regular one here; the choice is
     * not undone.
     */
    void useRegularHeader();
    bool hasLargeTitle() const { return this->largeTitle != nullptr; }
    /// The bar of GNOME or KDE
    bool hasHeaderBar() const { return this->bar != nullptr; }

    void draw(NVGcontext* vg, float x, float y, float width, float height, Style style, FrameContext* ctx) override;

    View* getContentView()
    {
        return contentView;
    }

    Box* getHeader()
    {
        return header;
    }

    Box* getFooter()
    {
        return footer;
    }

    static View* create();

    void willAppear(bool resetState = false) override;

    /// Edge to edge: the frame keeps clear of the left and right of the safe
    /// area, its header of the top and its footer of the bottom (the content
    /// of either when hidden). Set, the frame keeps clear of what it is told
    /// instead, and its header and footer of nothing more.
    void setSafeArea(SafeAreaEdges edges) override;

    inline static bool HIDE_BOTTOM_BAR = false;

  private:
    AURORE_BIND(Box, header, "aurore/applet_frame/header");
    AURORE_BIND(BottomBar, footer, "aurore/applet_frame/footer");
    AURORE_BIND(Label, title, "aurore/applet_frame/title_label");
    AURORE_BIND(Image, icon, "aurore/applet_frame/title_icon");
    AURORE_BIND(Box, hintBox, "aurore/applet_frame/hint_box");

    HeaderStyle style = HeaderStyle::REGULAR;

    // The header's visibility as asked, and whether it is on the top screen
    // instead (applyHeaderVisibility())
    Visibility headerVisibility = Visibility::VISIBLE;
    bool headerOnTopScreen      = true;
    Event<bool>::Subscription topScreenSubscription;
    void applyHeaderVisibility();

    bool safeAreaManaged = true; // setSafeArea() not called

    // The large title and the list it leaves with, if any (it may be gone)
    class LargeTitle;
    LargeTitle* largeTitle    = nullptr;
    ScrollingFrame* titleList = nullptr;
    std::weak_ptr<void> titleListAlive;
    ControlTransition smallTitle; ///< how much the bar's own title shows
    void useLargeTitle();
    void updateLargeTitle();
    void setTitleList(ScrollingFrame* list);

    // GNOME's and KDE's bar: the title of the page beside a pane, and the way back
    class BackButton;
    const HeaderBarSpec* bar = nullptr;
    ControlKit barKit        = ControlKit::NONE;
    Label* pageTitle         = nullptr;
    BackButton* backButton   = nullptr;
    HeaderTitlePlace titlePlace { -1, -1 };
    void useHeaderBar(ControlKit kit);
    void updateHeaderBar(bool shown);
    void drawHeaderBar(NVGcontext* vg, FrameContext* ctx);
    void drawUndershoot(NVGcontext* vg, FrameContext* ctx);
    Sidebar* paneUnderBar();
    bool canGoBack();
    void goBack();

  protected:
    SafeAreaEdges appliedSafeArea(SafeAreaEdges reach) override;
    SafeAreaEdges childSafeAreaReach(View* child, SafeAreaEdges reach, SafeAreaEdges applied) override;

    std::vector<View*> contentViewStack;
    View* contentView = nullptr;

    /**
     * Sets the content view for that AppletFrame.
     * Will be placed between header and footer and expanded with grow factor
     * and width / height to AUTO.
     */
    void setContentView(View* view);
};

} // namespace aurore
