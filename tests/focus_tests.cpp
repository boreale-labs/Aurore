// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// A box's "last focused view" (setLastFocusedView takes any descendant, not
// only a direct child) never outlives that view: the focus lookup on a box
// whose remembered view was removed or freed read freed memory (a crash with
// a misaligned program counter in ScrollingFrame::getDefaultFocus).

#include <aurore.hpp>
#include <aurore/test/harness.hpp>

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

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
