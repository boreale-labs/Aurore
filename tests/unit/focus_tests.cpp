// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// A box's "last focused view" (setLastFocusedView takes any descendant, not
// only a direct child) never outlives that view: the focus lookup on a box
// whose remembered view was removed or freed read freed memory (a crash with
// a misaligned program counter in ScrollingFrame::getDefaultFocus).

#include <aurore.hpp>
#include <aurore/test/harness.hpp>

#include <vector>

using aurore::test::Harness;

AURORE_TEST(last_focused_forgotten_when_a_descendant_is_freed)
{
    Harness harness;
    auto* root  = new aurore::Box();
    auto* inner = new aurore::Box();
    auto* leaf  = new aurore::Box();
    root->addView(inner);
    inner->addView(leaf);
    root->setLastFocusedView(leaf);

    // Removed from its own parent, not from the box that remembers it
    inner->removeView(leaf, true);
    AURORE_CHECK(root->getLastFocusedView() == nullptr);
    harness.step(2); // the view is freed
    root->getDefaultFocus(); // must not touch the freed view
    delete root;
}

AURORE_TEST(last_focused_forgotten_when_its_branch_is_removed)
{
    Harness harness;
    auto* root  = new aurore::Box();
    auto* inner = new aurore::Box();
    auto* leaf  = new aurore::Box();
    root->addView(inner);
    inner->addView(leaf);
    root->setLastFocusedView(leaf);

    root->removeView(inner, true); // the leaf goes with its branch
    AURORE_CHECK(root->getLastFocusedView() == nullptr);
    harness.step(2);
    root->getDefaultFocus();
    delete root;
}

AURORE_TEST(last_focused_kept_while_alive)
{
    Harness harness;
    auto* root  = new aurore::Box();
    auto* inner = new aurore::Box();
    auto* leaf  = new aurore::Box();
    auto* other = new aurore::Box();
    root->addView(inner);
    inner->addView(leaf);
    inner->addView(other);
    root->setLastFocusedView(leaf);

    inner->removeView(other, true);
    AURORE_CHECK(root->getLastFocusedView() == leaf);
    delete root;
}

AURORE_TEST(last_focused_inside_a_hidden_box_is_not_focused)
{
    Harness harness;
    auto* root  = new aurore::Box();
    auto* inner = new aurore::Box();
    auto* leaf  = new aurore::Box();
    leaf->setFocusable(true);
    root->addView(inner);
    inner->addView(leaf);
    root->setLastFocusedView(leaf);
    AURORE_CHECK(root->getDefaultFocus() == leaf);

    inner->setVisibility(aurore::Visibility::GONE);
    AURORE_CHECK(root->getDefaultFocus() != leaf);
    delete root;
}

namespace
{

// A screen of two buttons far apart, the first one focused
struct FocusScreen
{
    aurore::Button* first  = new aurore::Button();
    aurore::Button* second = new aurore::Button();

    explicit FocusScreen(Harness& h)
    {
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setAlignItems(aurore::AlignItems::FLEX_START);
        box->setPadding(40);
        first->setText("First");
        second->setText("Second");
        second->setMarginTop(300);
        box->addView(first);
        box->addView(second);
        h.push(new aurore::Activity(box));
        h.settle();
    }
};

// The pictures of the 400 ms after `act`, the highlight's glide allowed or
// not: the same ones twice when nothing glides
template <typename Act>
bool glides(const Act& act)
{
    std::vector<aurore::test::Image> shots[2];
    for (const bool glide : { false, true })
    {
        Harness h;
        aurore::View::setHighlightGlide(glide);
        FocusScreen screen(h);
        act(h, screen);
        for (int i = 0; i < 12; i++)
        {
            h.step(2);
            shots[glide].push_back(h.screenshot());
        }
        aurore::View::setHighlightGlide(true);
    }
    for (size_t i = 0; i < shots[0].size(); i++)
        if (aurore::test::compareImages(shots[1][i], shots[0][i]).differingPixels > 0)
            return true;
    return false;
}

aurore::Dialog* openDialog()
{
    auto* dialog = new aurore::Dialog("A question");
    dialog->addButton("OK", []() {});
    dialog->open();
    return dialog;
}

} // namespace

AURORE_TEST(highlight_glides_within_a_screen)
{
    AURORE_CHECK(glides([](Harness&, FocusScreen& screen)
        { aurore::Application::giveFocus(screen.second); }));
}

// It crossed the dialog coming in, from the button of the screen below
AURORE_TEST(highlight_does_not_glide_into_a_dialog)
{
    AURORE_CHECK(!glides([](Harness&, FocusScreen&)
        { openDialog(); }));
}

AURORE_TEST(highlight_does_not_glide_out_of_a_closed_dialog)
{
    AURORE_CHECK(!glides([](Harness& h, FocusScreen&)
        {
            aurore::Dialog* dialog = openDialog();
            h.settle();
            dialog->close(); }));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
