// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The rows of a list and the titles of their groups as Windows, GNOME, KDE and
// Android draw them (docs/profiles.md, "Lists"). Their measures are checked against the
// guides by host_profile_reference; here, what a window makes of them: which
// rows share a card, a long list, the way out for a kit, one picture of each.

#include <cmath>
#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/cadran.hpp>
#include <aurore/core/controls.hpp>
#include <aurore/test/harness.hpp>

using aurore::test::Harness;

namespace
{

struct Profile
{
    explicit Profile(const std::string& id)
    {
        aurore::Application::forceProfile(id);
        aurore::Application::refreshProfile();
    }
    ~Profile()
    {
        aurore::Application::forceProfile("");
        aurore::Application::refreshProfile();
    }
};

/// The slot alone, over the core's own look
struct Slot : Profile
{
    explicit Slot(const std::string& list)
        : Profile(made(list))
    {
    }
    static std::string made(const std::string& list)
    {
        const std::string id = "t-list-" + (list.empty() ? "none" : list);
        aurore::Application::registerProfile("schema = 1\ninherit = builtin:boreale\n[profile]\nid = " + id + "\n[components]\nfocus = ring-thin\n" + (list.empty() ? "" : "list = " + list + "\n"));
        return id;
    }
};

aurore::DetailCell* makeRow(const std::string& title, const std::string& detail = "", bool opens = false)
{
    auto* cell = new aurore::DetailCell();
    cell->setText(title);
    cell->setDetailText(detail);
    cell->setOpens(opens);
    return cell;
}

struct Page
{
    aurore::Box* box           = new aurore::Box(aurore::Axis::COLUMN);
    aurore::Header* first      = new aurore::Header();
    aurore::BooleanCell* night = new aurore::BooleanCell();
    aurore::DetailCell* store  = makeRow("Storage", "12 GB", true);
    aurore::DetailCell* words  = makeRow("Language", "English");
    aurore::Header* second     = new aurore::Header();
    aurore::DetailCell* output = makeRow("Output", "", true);
    aurore::RadioCell* mono    = new aurore::RadioCell();

    Page()
    {
        box->setPadding(20, 40, 20, 40);
        first->setTitle("Display");
        second->setTitle("Sound");
        night->init("Night light", true, [](bool) {});
        mono->title->setText("Mono");
        mono->setSelected(true);
        for (aurore::View* view : std::initializer_list<aurore::View*> { first, night, store, words, second, output, mono })
            box->addView(view);
    }
};

bool near(float a, float b)
{
    if (std::fabs(a - b) <= 0.51f)
        return true;
    std::fprintf(stderr, "  %g, %g was wanted\n", a, b);
    return false;
}

class Lines : public aurore::RecyclerDataSource
{
  public:
    int numberOfSections(aurore::RecyclerFrame*) override { return 2; }
    int numberOfRows(aurore::RecyclerFrame*, int section) override { return section == 0 ? 3 : 40; }
    std::string titleForHeader(aurore::RecyclerFrame*, int section) override { return section == 0 ? "First" : "Second"; }
    aurore::RecyclerCell* cellForRow(aurore::RecyclerFrame* recycler, aurore::IndexPath index) override
    {
        auto* cell = (aurore::DetailCell*)recycler->dequeueReusableCell("line");
        cell->setText("Line " + std::to_string(index.row + 1));
        return cell;
    }
    void didSelectRowAt(aurore::RecyclerFrame*, aurore::IndexPath index) override { this->chosen = index.row; }
    int chosen = -1;
};

} // namespace

AURORE_TEST(rows_of_each_desktop)
{
    for (const char* profile : { "windows", "gnome", "kde", "android" })
    {
        Harness h;
        Profile use(profile);
        Page p;
        h.push(new aurore::Activity(p.box));
        h.settle();
        const aurore::ListSpec* spec = p.store->getRowSpec();
        AURORE_CHECK(spec != nullptr);
        if (!spec)
            continue;
        AURORE_CHECK(near(p.night->getHeight(), spec->rowHeight) && near(p.mono->getHeight(), spec->radioHeight));
        AURORE_CHECK(near(p.store->getY() - p.night->getY(), spec->rowHeight + spec->gap));
        AURORE_CHECK(near(p.store->title->getX() - p.store->getX(), spec->padding));
        AURORE_CHECK(near(p.first->getHeight(), spec->headerTop + spec->header.line + spec->headerBottom));
        AURORE_CHECK(p.store->getOpens() && !p.words->getOpens());
        h.tap(aurore::BUTTON_LEFT); // the first key after the mouse only shows the focus
        aurore::Application::giveFocus(p.night);
        h.tap(aurore::BUTTON_DOWN);
        h.settle();
        AURORE_CHECK(h.focus() == p.store);
        AURORE_CHECK(h.matchesReference(std::string("native_list_") + profile));

        // The mouse over one
        h.mouseMove(p.words->getFrame().getMidX(), p.words->getFrame().getMidY());
        h.advance(300);
        AURORE_CHECK(h.matchesReference(std::string("native_list_") + profile + "_hover"));
    }
}

AURORE_TEST(a_row_that_goes_leaves_its_card_whole)
{
    Harness h;
    Slot slot("adwaita");
    Page p;
    h.push(new aurore::Activity(p.box));
    p.words->setVisibility(aurore::Visibility::GONE);
    h.settle();
    const aurore::test::Image hidden = h.screenshot();
    p.box->removeView(p.words);
    h.settle();
    AURORE_CHECK_EQ(aurore::test::compareImages(h.screenshot(), hidden).differingPixels, 0);
}

AURORE_TEST(a_long_list_scrolls_on_its_card)
{
    for (const char* kit : { "fluent", "adwaita", "breeze", "material" })
    {
        Harness h;
        Slot slot(kit);
        auto* list = new aurore::RecyclerFrame();
        auto* data = new Lines();
        list->setPadding(20, 40, 20, 40);
        list->registerCell("line", []
            { return new aurore::DetailCell(); });
        list->setDataSource(data);
        h.push(new aurore::Activity(list));
        h.settle();
        AURORE_CHECK(h.matchesReference(std::string("native_list_long_") + kit));
        const aurore::ListSpec& spec = *aurore::listSpec(aurore::parseControlKit(kit), true);
        auto* cell                   = dynamic_cast<aurore::RecyclerCell*>(h.focus());
        AURORE_CHECK(cell != nullptr);
        if (!cell)
            continue;
        AURORE_CHECK(near(cell->getHeight(), spec.rowHeight + (spec.joined ? spec.gap : 0)));
        for (int i = 0; i < 14; i++)
            h.tap(aurore::BUTTON_DOWN);
        h.settle();
        h.tap(aurore::BUTTON_A);
        AURORE_CHECK_EQ(data->chosen, 11); // past the three of the first section
        AURORE_CHECK(h.matchesReference(std::string("native_list_long_") + kit + "_scrolled"));
    }
}

AURORE_TEST(a_kit_that_dresses_its_rows_gets_the_plain_ones)
{
    aurore::test::Image plain, cadran;
    for (const char* kit : { "", "fluent", "adwaita", "breeze", "material" })
    {
        Slot slot(kit);
        {
            Harness h;
            Page p;
            for (aurore::RecyclerCell* cell : std::initializer_list<aurore::RecyclerCell*> { p.night, p.store, p.words, p.output, p.mono })
                cell->setPlainRow();
            p.first->setPlain();
            p.second->setPlain();
            AURORE_CHECK(p.store->getRowSpec() == nullptr && p.store->getOpens());
            h.push(new aurore::Activity(p.box));
            h.settle();
            const aurore::test::Image image = h.screenshot();
            if (plain.width == 0)
                plain = image;
            AURORE_CHECK_EQ(aurore::test::compareImages(image, plain).differingPixels, 0);
        }
        {
            Harness h;
            Page p;
            cadran::List::section(p.first);
            cadran::List::section(p.second);
            for (aurore::DetailCell* cell : std::initializer_list<aurore::DetailCell*> { p.night, p.store, p.words, p.output })
                cadran::List::row(cell, "list", true);
            p.box->removeView(p.mono);
            h.push(new aurore::Activity(p.box));
            h.settle();
            const aurore::test::Image image = h.screenshot();
            if (cadran.width == 0)
                cadran = image;
            AURORE_CHECK_EQ(aurore::test::compareImages(image, cadran).differingPixels, 0);
        }
    }
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
