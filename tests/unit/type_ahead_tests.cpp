// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Letters typed on a keyboard in a list and in an open drop-down list, on each
// profile (docs/profiles.md, "Typing in a list"). What a rule finds is tested without
// a window by host_type_ahead; here, where the focus goes, the keys that are buttons
// too, the fields, and what is left alone.

#include <string>
#include <vector>
#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/views/edit_text_dialog.hpp>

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

const std::vector<std::string> GAMES = { "Amber Road", "Anvil & Oath", "Brass Harbor", "Bravo Kart", "Cinder Vale", "Écho Lake", "Emberfall", "Lantern Bay", "Moss & Stone", "Moonlit Rally", "Xenia" };

/// The games in two sections, then as many plain lines as asked, then the last game
class Games : public aurore::RecyclerDataSource
{
  public:
    explicit Games(int plain = 0, bool texts = true)
        : plain(plain)
        , texts(texts)
    {
    }

    std::string name(aurore::IndexPath index) const
    {
        if (index.section == 0)
            return GAMES[index.row];
        return index.row < this->plain ? "Line " + std::to_string(index.row + 1) : "Zephyr Run";
    }

    int numberOfSections(aurore::RecyclerFrame*) override { return 2; }
    int numberOfRows(aurore::RecyclerFrame*, int section) override { return section == 0 ? (int)GAMES.size() : this->plain + 1; }
    std::string titleForHeader(aurore::RecyclerFrame*, int section) override { return section == 0 ? "Games" : "Others"; }
    float heightForRow(aurore::RecyclerFrame*, aurore::IndexPath) override { return -1; }
    aurore::RecyclerCell* cellForRow(aurore::RecyclerFrame* recycler, aurore::IndexPath index) override
    {
        this->built++;
        auto* cell = (aurore::DetailCell*)recycler->dequeueReusableCell("line");
        cell->setText(this->name(index));
        return cell;
    }
    std::string textForRow(aurore::RecyclerFrame*, aurore::IndexPath index) override { return this->texts ? this->name(index) : ""; }

    int built = 0;

  private:
    int plain;
    bool texts;
};

struct Page
{
    aurore::Box* box            = new aurore::Box(aurore::Axis::COLUMN);
    aurore::RecyclerFrame* list = new aurore::RecyclerFrame();
    Games* games;
    int pressed = 0; ///< how often X was

    explicit Page(Harness& h, int plain = 0, bool texts = true)
        : games(new Games(plain, texts))
    {
        this->box->setPadding(20, 40, 20, 40);
        this->list->setGrow(1);
        this->list->registerCell("line", []()
            { return new aurore::DetailCell(); });
        this->list->setDataSource(this->games);
        this->box->addView(this->list);
        h.push(new aurore::Activity(this->box));
        h.settle();
        h.tap(aurore::BUTTON_DOWN); // the focus on the second row
        h.settle();
    }

    void takeX()
    {
        this->box->registerAction("Options", aurore::BUTTON_X, [this](aurore::View*)
            {
            this->pressed++;
            return true; });
    }
};

/// Where no picture is taken: fewer and smaller frames, for the seconds that pass
aurore::test::Options quick()
{
    aurore::test::Options options;
    options.width   = 640;
    options.height  = 360;
    options.frameMs = 25;
    return options;
}

/// Time that passes with nothing to draw
void wait(Harness& h, double ms)
{
    aurore::Application::setRedrawOnDemand(true);
    h.advance(ms);
    aurore::Application::setRedrawOnDemand(false);
}

/// A button or a key, without waiting until all is still: the field of a search closes with time
void tap(Harness& h, aurore::ControllerButton button)
{
    h.press(button);
    h.step();
    h.release(button);
    wait(h, 100);
}

void backspace(Harness& h)
{
    h.pressKey(aurore::AURORE_KBD_KEY_BACKSPACE);
    h.step();
    h.releaseKey(aurore::AURORE_KBD_KEY_BACKSPACE);
    wait(h, 100);
}

/// The title of the row that has the focus
std::string focused(Harness& h)
{
    auto* cell = dynamic_cast<aurore::DetailCell*>(h.focus());
    return cell ? cell->title->getFullText() : "";
}

bool isOn(Harness& h, const std::string& title)
{
    wait(h, 350); // the scroll; not until all is still: a search's field has a timer
    const bool ok = focused(h) == title && h.focus()->isFocused();
    if (!ok)
        std::fprintf(stderr, "  on \"%s\", \"%s\" was wanted\n", focused(h).c_str(), title.c_str());
    // In sight too
    const float y = h.focus()->getFrame().getMidY();
    return ok && y > 0 && y < aurore::Application::contentHeight;
}

struct Choice
{
    aurore::Box* box           = new aurore::Box(aurore::Axis::COLUMN);
    aurore::SelectorCell* cell = new aurore::SelectorCell();
    std::vector<int> chosen;

    explicit Choice(Harness& h, int selected = 0)
    {
        this->box->setPadding(40, 440, 20, 300);
        this->cell->init(
            "Language", { "Dansk", "Deutsch", "English", "Español", "Français", "Eesti", "Xhosa" }, selected, [this](int i)
            { this->chosen.push_back(i); },
            [](int) {});
        this->box->addView(this->cell);
        h.push(new aurore::Activity(this->box));
        h.settle();
        h.tap(aurore::BUTTON_LEFT);
        h.tap(aurore::BUTTON_A);
        h.settle();
    }
};

aurore::DropdownList* listOf(Harness& h)
{
    return dynamic_cast<aurore::DropdownList*>(h.top()->getContentView());
}

int lineOf(Harness& h, int count = 7)
{
    wait(h, 350);
    aurore::DropdownList* list = listOf(h);
    for (int i = 0; list && i < count; i++)
        if (list->getItem(i) == h.focus())
            return i;
    return -1;
}

} // namespace

AURORE_TEST(list_goes_to_the_row_typed)
{
    // A search from the row the focus is on (Windows, KDE), or from the top (GNOME)
    for (const char* profile : { "windows", "kde", "gnome", "macos", "web", "aurore" })
    {
        Harness h(quick());
        Profile use(profile);
        Page p(h);
        AURORE_CHECK(isOn(h, "Anvil & Oath"));
        h.typeText("br");
        AURORE_CHECK(isOn(h, "Brass Harbor"));
        wait(h, 5200);
        h.typeText("brav");
        AURORE_CHECK(isOn(h, "Bravo Kart"));
        wait(h, 5200);
        h.typeText("E"); // without its accent nor its case
        AURORE_CHECK(isOn(h, "Écho Lake"));
        wait(h, 5200);
        h.typeText("q");
        AURORE_CHECK(isOn(h, "Écho Lake"));
        wait(h, 5200);
        h.typeText("é");
        AURORE_CHECK(isOn(h, std::string(profile) == "gnome" ? "Écho Lake" : "Emberfall"));
    }
}

AURORE_TEST(list_same_letter_again)
{
    const auto after = [](const char* profile, const std::string& letters)
    {
        Harness h(quick());
        Profile use(profile);
        Page p(h);
        h.typeText(letters);
        return focused(h);
    };
    AURORE_CHECK(after("windows", "b") == "Brass Harbor" && after("windows", "bb") == "Bravo Kart" && after("windows", "bbb") == "Brass Harbor");
    AURORE_CHECK(after("kde", "bb") == "Brass Harbor"); // Qt looks for "bb"
    AURORE_CHECK(after("gnome", "bb") == "Brass Harbor");
}

AURORE_TEST(list_time_of_each)
{
    // The pause after which a letter starts another search
    const auto apart = [](const char* profile, double gap)
    {
        Harness h(quick());
        Profile use(profile);
        Page p(h);
        for (const char* letter : { "m", "o", "o" })
        {
            h.typeText(letter);
            wait(h, gap - 60);
        }
        return focused(h);
    };
    AURORE_CHECK(apart("windows", 900) == "Moonlit Rally" && apart("windows", 1100) == "Moss & Stone");
    AURORE_CHECK(apart("kde", 300) == "Moonlit Rally" && apart("kde", 500) == "Moss & Stone");
    AURORE_CHECK(apart("gnome", 4500) == "Moonlit Rally" && apart("gnome", 5200) == "Moss & Stone");
}

AURORE_TEST(list_far_row)
{
    // A row not built, thousands further: the rows between are not either
    for (const char* profile : { "windows", "gnome", "kde" })
    {
        Harness h(quick());
        Profile use(profile);
        Page p(h, 5000);
        const int before = p.games->built;
        h.typeText("z");
        AURORE_CHECK(isOn(h, "Zephyr Run"));
        AURORE_CHECK(p.games->built - before < 100);
        wait(h, 5200);
        h.typeText("line 25");
        AURORE_CHECK(isOn(h, "Line 25"));
        wait(h, 5200);
        h.typeText("a");
        AURORE_CHECK(isOn(h, "Amber Road"));
        // The arrows go on from there
        wait(h, 5200);
        h.tap(aurore::BUTTON_DOWN);
        AURORE_CHECK(isOn(h, "Anvil & Oath"));
    }
}

AURORE_TEST(list_keys_that_are_buttons)
{
    Harness h(quick());
    Profile use("windows");
    Page p(h);
    // Nothing is on X here: the letter
    h.typeText("x");
    AURORE_CHECK(isOn(h, "Xenia"));
    wait(h, 1100);
    h.typeText("moonl"); // M and L are buttons too
    AURORE_CHECK(isOn(h, "Moonlit Rally"));
    wait(h, 1100);

    p.takeX();
    h.typeText("x");
    AURORE_CHECK(p.pressed == 1 && isOn(h, "Moonlit Rally"));
    // Held, it stays the button
    h.pressKey(aurore::AURORE_KBD_KEY_X);
    h.step();
    h.typeText("a");
    h.releaseKey(aurore::AURORE_KBD_KEY_X);
    h.step();
    AURORE_CHECK(p.pressed == 2 && isOn(h, "Amber Road"));
    // In the middle of a search, it is a letter
    h.typeText("x");
    AURORE_CHECK(p.pressed == 2);

    // Backspace leaves the screen, as ever
    int left = 0;
    p.box->registerAction("Back", aurore::BUTTON_B, [&left](aurore::View*)
        {
        left++;
        return true; });
    wait(h, 1100);
    h.typeText("b");
    h.tapKey(aurore::AURORE_KBD_KEY_BACKSPACE);
    AURORE_CHECK(left == 1 && isOn(h, "Brass Harbor"));
}

AURORE_TEST(list_field_of_gnome)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        Profile use("gnome", dark);
        Page p(h, 40);
        int left = 0;
        p.box->registerAction("Back", aurore::BUTTON_B, [&left](aurore::View*)
            {
            left++;
            return true; });
        const std::string name = dark ? "type_ahead_gnome_dark" : "type_ahead_gnome";
        h.typeText("br");
        AURORE_CHECK(isOn(h, "Brass Harbor") && p.list->getTypedText() == "br");
        AURORE_CHECK(h.matchesReference(name));
        if (dark)
            continue;

        // Up and Down go to the others found
        tap(h, aurore::BUTTON_DOWN);
        AURORE_CHECK(isOn(h, "Bravo Kart"));
        tap(h, aurore::BUTTON_DOWN);
        AURORE_CHECK(isOn(h, "Bravo Kart"));
        tap(h, aurore::BUTTON_UP);
        AURORE_CHECK(isOn(h, "Brass Harbor"));

        // Backspace takes a letter back, Escape closes the field, then leaves
        h.typeText("avo");
        AURORE_CHECK(isOn(h, "Bravo Kart"));
        for (int i = 0; i < 3; i++)
            backspace(h);
        AURORE_CHECK(p.list->getTypedText() == "br" && isOn(h, "Brass Harbor") && left == 0);
        tap(h, aurore::BUTTON_B);
        AURORE_CHECK(p.list->getTypedText().empty() && left == 0);
        tap(h, aurore::BUTTON_B);
        AURORE_CHECK(left == 1);
        h.typeText("a");
        backspace(h);
        AURORE_CHECK(p.list->getTypedText().empty() && left == 1);

        // It goes by itself after 5 s, and the arrows are the arrows again
        h.typeText("br");
        wait(h, 4500);
        AURORE_CHECK(p.list->getTypedText() == "br");
        wait(h, 600);
        AURORE_CHECK(p.list->getTypedText().empty());
        tap(h, aurore::BUTTON_UP);
        AURORE_CHECK(isOn(h, "Anvil & Oath"));
    }
}

AURORE_TEST(list_left_alone)
{
    // The consoles and the phones
    for (const char* profile : { "switch", "vita", "ps4", "3ds", "android", "ios" })
    {
        Harness h(quick());
        Profile use(profile);
        Page p(h);
        h.typeText("br");
        AURORE_CHECK(isOn(h, "Anvil & Oath"));
        AURORE_CHECK(aurore::Application::getTypeAhead(true).mode == aurore::TypeAheadSpec::Mode::NONE);
    }
    Harness h(quick());
    Profile use("windows");
    // An app that gives no text for its rows
    {
        Page p(h, 0, false);
        h.typeText("br");
        AURORE_CHECK(isOn(h, "Anvil & Oath"));
    }
    // A text field over the list has the letters
    Page p(h);
    aurore::EditTextDialog* dialog = new aurore::EditTextDialog();
    aurore::Application::pushActivity(new aurore::Activity(dialog));
    h.settle();
    h.typeText("br");
    aurore::Application::popActivity();
    h.settle();
    AURORE_CHECK(isOn(h, "Anvil & Oath"));
    // A letter the app watches is the app's
    int watched = 0;
    p.box->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_C), [&watched](aurore::View*)
        {
        watched++;
        return true; });
    h.typeText("c");
    AURORE_CHECK(watched == 1 && isOn(h, "Anvil & Oath"));
}

AURORE_TEST(drop_down_of_windows)
{
    Harness h(quick());
    Profile use("windows");
    Choice c(h);
    AURORE_CHECK(listOf(h) != nullptr && lineOf(h) == 0);
    h.typeText("d");
    AURORE_CHECK(lineOf(h) == 1);
    wait(h, 1100);
    h.typeText("es");
    AURORE_CHECK(lineOf(h) == 3);
    wait(h, 1100);
    h.typeText("ee"); // a text, not twice a letter
    AURORE_CHECK(lineOf(h) == 5);
    wait(h, 1100);
    h.typeText("x"); // the letters are the list's
    AURORE_CHECK(lineOf(h) == 6 && c.chosen.empty());
    h.tap(aurore::BUTTON_A);
    h.settle();
    AURORE_CHECK(c.chosen == std::vector<int> { 6 } && !listOf(h));
}

AURORE_TEST(drop_down_of_kde)
{
    Harness h(quick());
    Profile use("kde");
    Choice c(h);
    h.typeText("e");
    AURORE_CHECK(lineOf(h) == 2);
    h.typeText("e");
    AURORE_CHECK(lineOf(h) == 3);
    h.typeText("f"); // each letter alone
    AURORE_CHECK(lineOf(h) == 4);
    h.typeText("ed");
    AURORE_CHECK(lineOf(h) == 0); // round the end
    h.tap(aurore::BUTTON_B);
    h.settle();
    AURORE_CHECK(c.chosen.empty() && !listOf(h));
}

AURORE_TEST(drop_down_of_gnome)
{
    for (const bool dark : { false, true })
    {
        Harness h;
        Profile use("gnome", dark);
        Choice c(h, 1);
        aurore::DropdownList* list = listOf(h);
        AURORE_CHECK(list != nullptr);
        if (!list)
            return;
        const std::string name = dark ? "type_ahead_gnome_dropdown_dark" : "type_ahead_gnome_dropdown";
        const float whole      = list->getFit().height;
        h.typeText("e");
        AURORE_CHECK(lineOf(h) == 2);
        int shown = 0;
        for (int i = 0; i < 7; i++)
            shown += list->getItem(i)->getVisibility() == aurore::Visibility::VISIBLE;
        AURORE_CHECK(shown == 3 && list->getFit().height < whole);
        AURORE_CHECK(h.matchesReference(name));
        if (dark)
            continue;
        h.tap(aurore::BUTTON_DOWN);
        AURORE_CHECK(lineOf(h) == 3);

        // Nothing starts with it: nothing can be chosen
        h.typeText("q");
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK(c.chosen.empty() && listOf(h) == list);
        h.tapKey(aurore::AURORE_KBD_KEY_BACKSPACE);
        AURORE_CHECK(lineOf(h) == 2 && list->getTypedText() == "e");

        // Escape empties the search, then closes the list
        h.tap(aurore::BUTTON_B);
        AURORE_CHECK(listOf(h) == list && lineOf(h) == 1 && list->getFit().height == whole);
        h.typeText("fr");
        h.tap(aurore::BUTTON_A);
        h.settle();
        AURORE_CHECK(c.chosen == std::vector<int> { 4 } && !listOf(h));
    }
}

AURORE_TEST(drop_down_panel)
{
    // Aurore's own, over the bottom of the screen
    Harness h(quick());
    Profile use("aurore");
    Choice c(h);
    AURORE_CHECK(!listOf(h));
    h.typeText("fr");
    h.settle();
    h.tap(aurore::BUTTON_A);
    h.settle();
    AURORE_CHECK(c.chosen == std::vector<int> { 4 });
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
