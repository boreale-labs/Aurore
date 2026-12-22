// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// How the interface answers by profile: the vibrations, the system's own
// sounds, the shape of the mouse pointer and the blink of the edit caret.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>
#include <aurore/views/edit_text_dialog.hpp>

#include <utility>
#include <vector>

using aurore::Application;
using aurore::Haptic;
using aurore::PointerShape;
using aurore::test::Harness;

namespace
{

void useProfile(const char* id)
{
    Application::setUserProfile(id);
    Application::refreshProfile();
}

const char* const CONTROLS = R"xml(
<aurore:Box width="auto" height="auto" axis="column" alignItems="stretch" padding="40" gap="20">
    <aurore:Button id="button" text="Button" width="200"/>
    <aurore:Button id="disabled" text="Disabled" width="200" state="disabled"/>
    <aurore:Label id="link" text="A link" pointer="hand"/>
    <aurore:Label id="plain" text="Plain"/>
    <aurore:BooleanCell id="cell"/>
    <aurore:Slider id="slider" width="600"/>
</aurore:Box>)xml";

void pushControls(Harness& h)
{
    h.push(new aurore::Activity(aurore::View::createFromXMLString(CONTROLS)));
    h.settle();
    dynamic_cast<aurore::BooleanCell*>(h.find("cell"))->init("Cell", false, [](bool) {});
    for (const char* id : { "button", "disabled" })
        h.find(id)->registerClickAction([](aurore::View*)
            { return true; });
    h.settle();
}

PointerShape over(Harness& h, const char* id)
{
    const aurore::Rect frame = h.find(id)->getFrame();
    h.mouseMove(frame.getMinX() + 4, frame.getMidY());
    h.step(2);
    // What the platform was told is what the application says
    AURORE_CHECK(h.platform()->getHeadlessInput()->pointerShape == Application::getPointerShape());
    return Application::getPointerShape();
}

aurore::EditTextDialog* openEditor(Harness& h)
{
    auto* dialog = new aurore::EditTextDialog();
    dialog->setText("Edited");
    h.push(new aurore::Activity(dialog));
    h.step(2);
    return dialog;
}

class CountingPlayer : public aurore::AudioPlayer
{
  public:
    int played = 0;
    bool load(enum aurore::Sound) override { return true; }
    bool play(enum aurore::Sound, float) override
    {
        ++played;
        return true;
    }
};

} // namespace

AURORE_TEST(the_neutral_and_switch_profiles_answer_as_before)
{
    for (const char* id : { "aurore", "switch" })
    {
        Harness h;
        useProfile(id);
        AURORE_CHECK(Application::getCaretBlink() == aurore::CaretBlink());
        AURORE_CHECK(Application::getPointerStyle() == aurore::PointerStyle::NONE);
        pushControls(h);
        AURORE_CHECK(over(h, "button") == PointerShape::ARROW);
        AURORE_CHECK(h.tapView(h.find("cell")));
        AURORE_CHECK(h.platform()->haptics.empty());
        openEditor(h);
        h.mouseMove(640, 130);
        h.step(2);
        AURORE_CHECK(Application::getPointerShape() == PointerShape::ARROW);
    }
}

AURORE_TEST(a_touch_is_felt_a_button_is_not)
{
    Harness h;
    useProfile("android");
    pushControls(h);
    auto& haptics = h.platform()->haptics;

    AURORE_CHECK(h.tapView(h.find("cell")));
    AURORE_CHECK(h.tapView(h.find("cell")));
    AURORE_CHECK((haptics == std::vector<Haptic> { Haptic::TOGGLE_ON, Haptic::TOGGLE_OFF }));

    haptics.clear();
    Application::giveFocus(h.find("cell"));
    h.tap(aurore::BUTTON_A); // back to the pad: this press only shows the focus again
    h.tap(aurore::BUTTON_A);
    AURORE_CHECK(dynamic_cast<aurore::BooleanCell*>(h.find("cell"))->isOn());
    AURORE_CHECK(haptics.empty());

    // The app's own
    AURORE_CHECK(Application::playHaptic(Haptic::CONFIRM));
    AURORE_CHECK((haptics == std::vector<Haptic> { Haptic::CONFIRM }));
}

AURORE_TEST(a_slider_is_felt_at_its_notches_and_its_end)
{
    Harness h;
    useProfile("ios");
    pushControls(h);
    auto* slider  = dynamic_cast<aurore::Slider*>(h.find("slider"));
    auto& haptics = h.platform()->haptics;
    auto drag     = [&](float from, float to)
    {
        haptics.clear();
        slider->setProgress(from);
        h.settle();
        const aurore::Rect frame = slider->getFrame();
        const float track        = frame.getWidth() - 38;
        h.swipe(frame.getMinX() + 19 + track * from, frame.getMidY(), frame.getMinX() + 19 + track * to, frame.getMidY());
        h.settle();
    };
    drag(0.3f, 0.6f);
    AURORE_CHECK(haptics.empty()); // continuous: nothing on the way
    drag(0.8f, 1.3f);
    AURORE_CHECK((haptics == std::vector<Haptic> { Haptic::LIMIT })); // once, though it is dragged on
    slider->setDiscreteStep(0.25f);
    drag(0.25f, 0.78f);
    AURORE_CHECK((haptics == std::vector<Haptic> { Haptic::SELECTION, Haptic::SELECTION }));
}

AURORE_TEST(the_haptic_hook_mutes)
{
    Harness h;
    useProfile("ios");
    auto token = aurore::hooks().on_haptic.subscribe([](Haptic haptic) -> std::optional<bool>
        { return haptic == Haptic::REJECT ? std::optional<bool>(false) : std::nullopt; });
    AURORE_CHECK(!Application::playHaptic(Haptic::REJECT));
    AURORE_CHECK(Application::playHaptic(Haptic::CONFIRM));
    AURORE_CHECK_EQ(h.platform()->haptics.size(), 1u);
}

AURORE_TEST(the_pointer_takes_the_shape_of_the_platform)
{
    Harness h;
    useProfile("windows");
    pushControls(h);
    AURORE_CHECK(over(h, "button") == PointerShape::ARROW); // a desktop keeps the arrow on a button
    AURORE_CHECK(over(h, "link") == PointerShape::HAND);
    AURORE_CHECK(over(h, "plain") == PointerShape::ARROW);

    useProfile("android");
    AURORE_CHECK(over(h, "button") == PointerShape::HAND);
    AURORE_CHECK(over(h, "disabled") == PointerShape::ARROW);
    AURORE_CHECK(over(h, "plain") == PointerShape::ARROW);
}

AURORE_TEST(an_edited_text_has_the_i_beam_until_it_closes)
{
    Harness h;
    useProfile("gnome");
    pushControls(h);
    const aurore::Rect frame = openEditor(h)->getView("aurore/dialog/label")->getFrame();
    h.mouseMove(frame.getMidX(), frame.getMidY());
    h.step(2);
    AURORE_CHECK(Application::getPointerShape() == PointerShape::IBEAM);
    Application::popActivity(aurore::TransitionAnimation::NONE);
    h.settle();
    // The mouse did not move: the shape goes with its view
    AURORE_CHECK(Application::getPointerShape() == PointerShape::ARROW);
    AURORE_CHECK(h.platform()->getHeadlessInput()->pointerShape == PointerShape::ARROW);
}

AURORE_TEST(the_caret_follows_the_profile_then_the_system)
{
    Harness h;
    useProfile("windows");
    AURORE_CHECK_EQ(Application::getCaretBlink().on, 530);
    AURORE_CHECK(!Application::getCaretBlink().fade);
    useProfile("gnome");
    AURORE_CHECK(Application::getCaretBlink().fade);
    AURORE_CHECK_EQ(Application::getCaretBlink().timeout, 10000);
    // No published value: the core's blink stands in
    useProfile("macos");
    AURORE_CHECK(Application::getCaretBlink() == aurore::CaretBlink());

    aurore::SystemAppearance appearance;
    appearance.caret = aurore::caretFromWindows(0xFFFFFFFFu);
    h.platform()->setSystemAppearance(appearance);
    useProfile("windows");
    AURORE_CHECK(!Application::getCaretBlink().movesAfter(0));
    // The neutral profile never asked
    useProfile("aurore");
    AURORE_CHECK(Application::getCaretBlink() == aurore::CaretBlink());

    AURORE_CHECK(Application::registerProfile("[profile]\nid = f_odd\n[behavior]\ncaret = soon\npointer = paw\n"));
    useProfile("f_odd");
    AURORE_CHECK(Application::getCaretBlink() == aurore::CaretBlink());
    AURORE_CHECK(Application::getPointerStyle() == aurore::PointerStyle::NONE);
}

AURORE_TEST(a_fading_caret_stays_in_its_place)
{
    // Drawn apart from the text while it fades: the same column of pixels as
    // the whole one, in one line and over several
    for (const char* text : { "Edited text", "A text long enough to be cut into several lines by the width of its box, which is what a wrapped label does with it, to the last word" })
    {
        Harness h;
        useProfile("gnome");
        auto* dialog = openEditor(h);
        dialog->setText(text);
        dialog->setCursor(std::to_underlying(aurore::CursorPosition::END));
        h.step(1);
        const auto whole = h.screenshot();
        h.advance(450); // half gone
        const auto half = h.screenshot();
        h.advance(300); // gone
        const auto gone = h.screenshot();

        int changed = 0, misplaced = 0;
        for (size_t i = 0; i + 3 < whole.rgba.size(); i += 4)
        {
            const int full = std::abs(whole.rgba[i] - gone.rgba[i]);
            const int part = std::abs(half.rgba[i] - gone.rgba[i]);
            changed += full > 8;
            // About half of the whole caret's ink, on its pixels only
            misplaced += std::abs(part * 2 - full) > full / 2 + 8;
        }
        AURORE_CHECK(changed > 10);
        AURORE_CHECK_EQ(misplaced, 0);
    }
}

AURORE_TEST(a_steady_caret_asks_for_no_frame)
{
    Harness h;
    useProfile("gnome");
    openEditor(h);
    h.advance(5000);
    AURORE_CHECK(!Application::isSettled()); // still blinking
    h.advance(8000);
    AURORE_CHECK(h.settle()); // GTK's stops after 10 s
}

AURORE_TEST(the_systems_sounds_wait_for_the_user)
{
    Harness h;
    CountingPlayer system;
    h.platform()->systemSounds = &system;
    useProfile("windows");
    auto* player = Application::getAudioPlayer();
    player->play(aurore::SOUND_CLICK_ERROR);
    AURORE_CHECK_EQ(system.played, 0);

    Application::setSystemSounds(true);
    AURORE_CHECK(Application::getSoundSource() == Application::SoundSource::SYSTEM);
    AURORE_CHECK(player->play(aurore::SOUND_CLICK_ERROR));
    AURORE_CHECK_EQ(system.played, 1);

    // An app's own player is kept, a profile's silence too
    CountingPlayer own;
    Application::setAudioPlayer(&own);
    player->play(aurore::SOUND_CLICK_ERROR);
    AURORE_CHECK_EQ(own.played, 1);
    AURORE_CHECK_EQ(system.played, 1);
    Application::setAudioPlayer(nullptr);
    AURORE_CHECK(Application::registerProfile("[profile]\nid = f_mute\n[providers]\nsounds = none\n"));
    useProfile("f_mute");
    AURORE_CHECK(!player->play(aurore::SOUND_CLICK_ERROR));

    useProfile("windows");
    Application::setSystemSounds(false);
    AURORE_CHECK(Application::getSoundSource() == Application::SoundSource::DEFAULT);
    player->play(aurore::SOUND_CLICK_ERROR);
    AURORE_CHECK_EQ(system.played, 1);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
