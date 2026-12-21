// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// OnScreenKeyboard: the keyboard Aurore draws where the system's cannot be
// called (the PS5): typing with the pad, shift, the limit, submit and cancel.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/views/on_screen_keyboard.hpp>

#include <optional>
#include <string>

using aurore::test::Harness;

namespace
{
struct Result
{
    std::optional<std::string> submitted;
    bool cancelled = false;
};

aurore::OnScreenKeyboard* open(Harness& h, Result& r, std::string initial = "", int max = 12, bool number = false)
{
    // An app's own screen below: the first activity is never popped
    aurore::Application::pushActivity(new aurore::Activity(new aurore::Box()));
    h.step(30);
    auto* keyboard     = new aurore::OnScreenKeyboard(aurore::OskModel(std::move(initial), max, 0, number), "Name", "Enter a name");
    keyboard->onSubmit = [&r](const std::string& text)
    { r.submitted = text; };
    keyboard->onCancel = [&r]()
    { r.cancelled = true; };
    keyboard->open();
    h.step(30);
    return keyboard;
}
} // namespace

AURORE_TEST(osk_types_with_the_pad_and_submits)
{
    Harness h;
    Result r;
    open(h, r);
    // The first key is "1"; A types the key in focus, right moves along the row
    h.tap(aurore::BUTTON_A);
    h.tap(aurore::BUTTON_RIGHT);
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(h.hasText("12"));
    h.tap(aurore::BUTTON_Y); // a space
    h.tap(aurore::BUTTON_X); // takes it out
    h.tap(aurore::BUTTON_START);
    h.step(30);
    AURORE_CHECK(r.submitted.has_value());
    AURORE_CHECK(*r.submitted == "12");
    AURORE_CHECK(!r.cancelled);
}

AURORE_TEST(osk_cancel_gives_nothing)
{
    Harness h;
    Result r;
    open(h, r, "abc");
    h.tap(aurore::BUTTON_B);
    h.step(30);
    AURORE_CHECK(!r.submitted.has_value());
    AURORE_CHECK(r.cancelled);
}

AURORE_TEST(osk_shift_and_limit)
{
    Harness h;
    Result r;
    auto* keyboard = open(h, r, "", 2);
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::SHIFT, "shift", "" });
    h.step(3);
    AURORE_CHECK(h.hasText("Q"));
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "Q", "Q" });
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "w", "w" });
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "e", "e" }); // past the limit
    h.step(3);
    AURORE_CHECK(keyboard->getModel().text() == "Qw");
    AURORE_CHECK(h.hasText("2/2"));
}

AURORE_TEST(osk_tap_on_a_key_types_it)
{
    Harness h;
    Result r;
    auto* keyboard    = open(h, r);
    aurore::View* key = h.findText("5");
    AURORE_CHECK(key != nullptr);
    if (!key)
        return;
    AURORE_CHECK(h.tapView(key->getParent()));
    h.step(3);
    AURORE_CHECK(keyboard->getModel().text() == "5");
}

AURORE_TEST(osk_looks)
{
    Harness h;
    Result r;
    open(h, r, "Aurore");
    AURORE_CHECK(h.matchesReference("osk_text"));
}

AURORE_TEST(osk_number_pad)
{
    Harness h;
    Result r;
    auto* keyboard = open(h, r, "", 6, true);
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "-", "-" });
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "7", "7" });
    keyboard->press(aurore::OskKey { aurore::OskKeyKind::CHAR, "a", "a" }); // refused
    h.step(3);
    AURORE_CHECK(keyboard->getModel().text() == "-7");
    AURORE_CHECK(h.matchesReference("osk_number"));
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
