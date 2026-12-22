// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The drop-down lists of Windows, GNOME and KDE (docs/profiles.md, "Drop-down
// lists"). Their measures are checked against the guides, and where the list goes
// without a window, by host_profile_reference; here, what a cell makes of them: the
// control, its list with a pad, a mouse and a finger, how it moves, a long one, the
// way out for a kit, one picture of each.

#include <cmath>
#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

struct Profile
{
    explicit Profile(const std::string& id, bool dark = false)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
        aurore::Application::getPlatform()->setThemeVariant(dark ? aurore::ThemeVariant::DARK : aurore::ThemeVariant::LIGHT);
    }
    ~Profile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

const std::vector<std::string> LANGUAGES = { "English", "Français", "Deutsch", "Español" };

std::vector<std::string> longList()
{
    std::vector<std::string> out;
    for (int i = 1; i <= 40; i++)
        out.push_back("Choice " + std::to_string(i));
    return out;
}

/// The page the toolkits' own renders were made of, three rows in a window of 800x480,
/// at the same place in the corner of this one
const aurore::Rect PICTURE(0, 0, 800, 480);

struct Page
{
    aurore::Box* box               = new aurore::Box(aurore::Axis::COLUMN);
    aurore::Header* title          = new aurore::Header();
    aurore::BooleanCell* night     = new aurore::BooleanCell();
    aurore::SelectorCell* language = new aurore::SelectorCell();
    aurore::DetailCell* storage    = new aurore::DetailCell();
    std::vector<int> chosen, dismissed;

    explicit Page(bool narrow, std::vector<std::string> values = LANGUAGES, int selected = 1, float top = 20)
    {
        // KDE's forms are 540 wide with their outline
        box->setPadding(top, narrow ? 611 : 520, 20, narrow ? 131 : 40);
        title->setTitle("Display");
        night->init("Night light", true, [](bool) {});
        language->init(
            "Language", std::move(values), selected, [this](int i)
            { chosen.push_back(i); },
            [this](int i)
            { dismissed.push_back(i); });
        storage->setText("Storage");
        for (aurore::View* view : std::initializer_list<aurore::View*> { title, night, language, storage })
            box->addView(view);
    }
};

aurore::DropdownList* listOf(Harness& h)
{
    return dynamic_cast<aurore::DropdownList*>(h.top()->getContentView());
}

bool near(float a, float b)
{
    if (std::fabs(a - b) <= 0.51f)
        return true;
    std::fprintf(stderr, "  %g, %g was wanted\n", a, b);
    return false;
}

void hover(Harness& h, aurore::View* view)
{
    h.mouseMove(view->getFrame().getMidX(), view->getFrame().getMidY());
    h.advance(300);
}

} // namespace

AURORE_TEST(drop_down_of_each_desktop)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
        for (const bool dark : { false, true })
        {
            Harness h;
            Profile use(profile, dark);
            const bool kde         = std::string(profile) == "kde";
            const std::string name = std::string("native_dropdown_") + profile + (dark ? "_dark" : "");
            Page p(kde);
            h.push(new aurore::Activity(p.box));
            h.mouseMove(5, 5);
            h.settle();
            aurore::ControlDropdown* control = p.language->getDropdown();
            AURORE_CHECK(control != nullptr);
            if (!control)
                continue;
            const aurore::DropdownSpec& spec = control->getSpec();
            if (spec.boxHeight > 0)
                AURORE_CHECK(near(control->getHeight(), spec.boxHeight));
            AURORE_CHECK(near(p.language->getHeight(), spec.rowHeight > 0 ? spec.rowHeight : p.language->getRowSpec()->rowHeight));
            AURORE_CHECK(h.matchesReference(name, PICTURE));

            hover(h, p.language);
            AURORE_CHECK(h.matchesReference(name + "_hover", PICTURE));

            h.mouseClick(p.language->getFrame().getMidX(), p.language->getFrame().getMidY());
            h.mouseMove(5, 700);
            h.settle();
            aurore::DropdownList* list = listOf(h);
            AURORE_CHECK(list != nullptr && control->isOpen());
            if (!list)
                continue;
            AURORE_CHECK(near(list->getItem(1)->getY() - list->getItem(0)->getY(), spec.itemHeight + spec.itemGap));
            AURORE_CHECK(near(list->getItem(0)->getX() - list->getFit().x, spec.itemMargin) && near(list->getItem(0)->getY() - list->getFit().y, spec.top));
            AURORE_CHECK(near(list->getFit().height, spec.top + spec.bottom + 4 * spec.itemHeight + 3 * spec.itemGap));
            if (spec.covers)
                AURORE_CHECK(near(list->getItem(1)->getFrame().getMidY(), control->getFrame().getMidY()));
            const float width = list->getFit().width, left = list->getFit().x;
            AURORE_CHECK(h.matchesReference(name + "_open", PICTURE));

            hover(h, list->getItem(2));
            AURORE_CHECK(h.matchesReference(name + "_item", PICTURE));
            h.mouseClick(list->getItem(2)->getFrame().getMidX(), list->getItem(2)->getFrame().getMidY());
            h.settle();
            AURORE_CHECK(listOf(h) == nullptr && !control->isOpen());
            AURORE_CHECK(p.chosen == std::vector<int> { 2 } && p.dismissed == std::vector<int> { 2 });
            AURORE_CHECK_EQ(p.language->detail->getFullText(), std::string("Deutsch"));
            if (spec.wide)
                AURORE_CHECK(near(width, control->getWidth()) && near(left, control->getX()));
        }
}

AURORE_TEST(drop_down_with_a_pad)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p(false);
        h.push(new aurore::Activity(p.box));
        h.settle();
        aurore::Application::giveFocus(p.language);
        h.tap(aurore::BUTTON_A);
        h.settle();
        aurore::DropdownList* list = listOf(h);
        AURORE_CHECK(list != nullptr);
        if (!list)
            continue;
        AURORE_CHECK(h.focus() == list->getItem(1)); // the choice
        h.tap(aurore::BUTTON_DOWN);
        AURORE_CHECK(h.focus() == list->getItem(2));
        AURORE_CHECK_EQ(list->getItem(1)->isAccessibilitySelected(), true);
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("native_dropdown_") + profile + "_pad", PICTURE));

        // B leaves the choice as it was, the focus comes back
        h.tap(aurore::BUTTON_B);
        h.settle();
        AURORE_CHECK(listOf(h) == nullptr && h.focus() == p.language && p.chosen.empty() && p.dismissed.empty());
        h.tap(aurore::BUTTON_A);
        h.settle();
        h.tap(aurore::BUTTON_UP);
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK(listOf(h) == nullptr && p.chosen == std::vector<int> { 0 });
        AURORE_CHECK_EQ(p.language->getSelection(), 0);
    }
}

// A finger's lines are higher on Windows; a touch outside closes
AURORE_TEST(drop_down_under_a_finger)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p(false);
        h.push(new aurore::Activity(p.box));
        h.settle();
        h.tapView(p.language);
        h.settle();
        aurore::DropdownList* list = listOf(h);
        AURORE_CHECK(list != nullptr);
        if (!list)
            continue;
        AURORE_CHECK(near(list->getItem(0)->getHeight(), p.language->getDropdown()->getSpec().touchHeight));
        h.touchDown(5, 700);
        h.step(2);
        h.touchUp();
        h.settle();
        AURORE_CHECK(listOf(h) == nullptr && p.chosen.empty());
    }
}

AURORE_TEST(long_drop_down_scrolls)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p(std::string(profile) == "kde", longList(), 24);
        h.push(new aurore::Activity(p.box));
        h.settle();
        aurore::Application::giveFocus(p.language);
        h.tap(aurore::BUTTON_A);
        h.settle();
        aurore::DropdownList* list = listOf(h);
        AURORE_CHECK(list != nullptr);
        if (!list)
            continue;
        const aurore::DropdownFit& fit = list->getFit();
        AURORE_CHECK(fit.y >= 0 && fit.y + fit.height <= 720 && fit.scroll > 0);
        AURORE_CHECK(h.focus() == list->getItem(24));
        AURORE_CHECK(h.focus()->getY() >= fit.y && h.focus()->getFrame().getMaxY() <= fit.y + fit.height);
        AURORE_CHECK(h.matchesReference(std::string("native_dropdown_") + profile + "_long", aurore::Rect(0, 0, 800, 720)));
        for (int i = 0; i < 12; i++)
            h.tap(aurore::BUTTON_DOWN);
        h.settle();
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK(p.chosen.size() == 1 && p.chosen[0] > 24);
    }
}

// Near the bottom of the window the list goes over the control; the window changes
AURORE_TEST(drop_down_keeps_in_the_window)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p(false, LANGUAGES, 1, 500);
        h.push(new aurore::Activity(p.box));
        h.settle();
        aurore::Application::giveFocus(p.language);
        h.tap(aurore::BUTTON_A);
        h.settle();
        aurore::DropdownList* list = listOf(h);
        AURORE_CHECK(list != nullptr);
        if (!list)
            continue;
        AURORE_CHECK(list->getFit().above == (std::string(profile) != "windows"));
        AURORE_CHECK(h.matchesReference(std::string("native_dropdown_") + profile + "_above", aurore::Rect(0, 240, 800, 480)));
        p.box->setPaddingTop(20);
        h.resize(1280, 1000);
        h.settle();
        AURORE_CHECK(!list->getFit().above && listOf(h) == list);
    }
}

// SplitOpen, SplitClose and Breeze's fade; GNOME's is there at once, as all are when
// the motion is reduced
AURORE_TEST(drop_down_moves_as_its_desktop)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
        for (const bool reduced : { false, true })
        {
            Harness h;
            Profile use(profile);
            aurore::Application::setReduceMotion(reduced);
            const std::string name = std::string("native_dropdown_") + profile;
            Page p(std::string(profile) == "kde");
            h.push(new aurore::Activity(p.box));
            h.settle();
            h.tap(aurore::BUTTON_LEFT); // the first key only shows the focus
            aurore::Application::giveFocus(p.language);
            h.advance(1000); // the ring glides to the row
            const aurore::test::Image closed = h.screenshot();
            const float open = p.language->getDropdown()->getSpec().open, close = p.language->getDropdown()->getSpec().close;
            h.press(aurore::BUTTON_A);
            h.step(1);
            h.release(aurore::BUTTON_A);
            h.advance(30);
            const aurore::test::Image opening = h.screenshot();
            if (!reduced && open > 0)
                AURORE_CHECK(h.matchesReference(name + "_opening", PICTURE));
            h.settle();
            const aurore::test::Image opened = h.screenshot();
            // On its lines but the lit one: the row under it still fades from its press
            const aurore::Rect line = listOf(h)->getItem(3)->getFrame();
            const auto lineOf       = [&line](const aurore::test::Image& image)
            { return image.crop((int)line.getMinX(), (int)line.getMinY(), (int)line.getWidth(), (int)line.getHeight()); };
            AURORE_CHECK((aurore::test::compareImages(lineOf(opening), lineOf(opened), 8).differingPixels > 0) == (!reduced && open > 0));
            h.press(aurore::BUTTON_B);
            h.step(1);
            h.release(aurore::BUTTON_B);
            h.advance(close > 100 ? 100 : 30);
            if (!reduced && close > 0)
                AURORE_CHECK(h.matchesReference(name + "_closing", PICTURE));
            h.settle();
            AURORE_CHECK_EQ(aurore::test::compareImages(h.screenshot(), closed, 2).differingPixels, 0);
            aurore::Application::setReduceMotion(false);
        }
}

// A row a kit dresses, and a profile without the slot, keep Aurore's panel
AURORE_TEST(plain_rows_keep_the_panel)
{
    for (const char* profile : { "", "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p(false);
        p.language->setPlainRow();
        AURORE_CHECK(p.language->getDropdown() == nullptr);
        AURORE_CHECK(p.language->detail->getParent() == p.language);
        h.push(new aurore::Activity(p.box));
        h.settle();
        aurore::Application::giveFocus(p.language);
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK(dynamic_cast<aurore::Dropdown*>(h.top()->getContentView()) != nullptr);
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
