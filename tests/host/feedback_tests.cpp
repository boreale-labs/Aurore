// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The caret's blink (its curve, the profile's text, each system's setting),
// the pointer's names and the system's own sounds.

#include <aurore/core/feedback.hpp>

#include <cmath>
#include <vector>

#include "check.h"

using namespace aurore;

static bool near(float a, float b)
{
    return std::fabs(a - b) < 0.001f;
}

static void test_core_blink()
{
    // As the label always drew it: half of 1000 units of 1024 us each, for ever
    const CaretBlink core;
    for (int64_t t : { int64_t(0), int64_t(511999), int64_t(512000), int64_t(1023999), int64_t(1024000), int64_t(987654321) })
        CHECK(core.alphaAt(t) == (((t >> 10) % 1000) < 500 ? 1.0f : 0.0f));
    CHECK(core.movesAfter(int64_t(86400) * 1000000));
}

static void test_fade()
{
    // GTK's compute_blink: shown, fading out, hidden, fading in, a quarter each; still after 10 s
    const CaretBlink gtk = *parseCaretBlink("1200 fade 10000");
    CHECK(gtk.fade && gtk.on == 600 && gtk.off == 600 && gtk.timeout == 10000);
    CHECK(near(gtk.alphaAt(299000), 1.0f));
    CHECK(near(gtk.alphaAt(450000), 0.5f));
    CHECK(near(gtk.alphaAt(600000), 0.0f));
    CHECK(near(gtk.alphaAt(899000), 0.0f));
    CHECK(near(gtk.alphaAt(1050000), 0.5f));
    CHECK(near(gtk.alphaAt(1200000), 1.0f));
    CHECK(gtk.movesAfter(9999999) && !gtk.movesAfter(10000000));
    CHECK(gtk.alphaAt(10000000 + 600000) == 1.0f);
}

static void test_parse()
{
    CHECK(parseCaretBlink("1060")->on == 530 && parseCaretBlink("1060")->off == 530);
    CHECK(parseCaretBlink(" 1000  5000 ")->timeout == 5000);
    CHECK(!parseCaretBlink("steady")->movesAfter(0));
    CHECK(parseCaretBlink("steady")->alphaAt(700000) == 1.0f);
    for (const char* bad : { "", " ", "system", "fast", "0", "-5", "1", "99999999999", "1000 fade fade", "1000 0", "1000 5000 7", "steady 5", "1e3" })
        if (!CHECK(!parseCaretBlink(bad)))
            fprintf(stderr, "  \"%s\" was read\n", bad);
    CHECK(parsePointerStyle("system") == PointerStyle::SYSTEM && parsePointerStyle("hand") == PointerStyle::HAND);
    CHECK(!parsePointerStyle("") && !parsePointerStyle("arrow"));
}

static void test_systems()
{
    CHECK(*caretFromWindows(530)->on == 530 && *caretFromWindows(530)->off == 530);
    CHECK(*caretFromWindows(0xFFFFFFFFu)->blinks == false);
    CHECK(!caretFromWindows(0) && !caretFromWindows(4000000000u));

    CHECK(!caretFromMac(std::nullopt, std::nullopt));
    CHECK(*caretFromMac(700.0, std::nullopt)->on == 700 && !caretFromMac(700.0, std::nullopt)->off);
    CHECK(!caretFromMac(0.0, -3.0) && !caretFromMac(std::nan(""), std::nullopt));

    const SystemCaret gnome = *caretFromGnome(true, 800, 5);
    CHECK(*gnome.on == 400 && *gnome.off == 400 && *gnome.timeout == 5000 && *gnome.blinks);
    CHECK(*caretFromGnome(false, 1200, 10)->blinks == false);
    CHECK(*caretFromGnome(true, 1200, 2147483647)->timeout == 0); // no overflow: never stops
    CHECK(!caretFromGnome(true, 7, std::nullopt)->on); // out of the schema's range
    CHECK(!caretFromGnome(std::nullopt, std::nullopt, std::nullopt));

    CHECK(*caretFromKdeglobals("[General]\nCursorBlinkRate=300\n[KDE]\r\nCursorBlinkRate=1500\r\n")->on == 750);
    CHECK(*caretFromKdeglobals("[KDE]\nCursorBlinkRate=50")->on == 100); // Plasma's least
    CHECK(*caretFromKdeglobals("[KDE]\nCursorBlinkRate=0\n")->blinks == false);
    CHECK(!caretFromKdeglobals("[KDE]\nCursorBlinkRate=fast\n") && !caretFromKdeglobals("[KDE]\n") && !caretFromKdeglobals(""));

    // The user's setting over the profile's, its fade kept
    const CaretBlink gtk    = *parseCaretBlink("1200 fade 10000");
    const CaretBlink slower = caretWithSystem(gtk, *caretFromGnome(true, 2000, std::nullopt));
    CHECK(slower.on == 1000 && slower.off == 1000 && slower.fade && slower.timeout == 10000);
    CHECK(!caretWithSystem(gtk, *caretFromGnome(false, 1200, 10)).movesAfter(0));
    CHECK(caretWithSystem(gtk, SystemCaret()) == gtk);
}

static void test_sounds()
{
    for (const char* desktop : { "windows", "macos", "gnome", "kde" })
    {
        CHECK(systemSoundFor(desktop, SOUND_CLICK_ERROR) == SystemSound::ALERT);
        CHECK(systemSoundFor(desktop, SOUND_FOCUS_ERROR) == SystemSound::ALERT);
        CHECK(systemSoundFor(desktop, SOUND_CLICK) == SystemSound::NONE);
        CHECK(systemSoundFor(desktop, SOUND_FOCUS_CHANGE) == SystemSound::NONE);
    }
    CHECK(systemSoundFor("android", SOUND_CLICK) == SystemSound::CLICK);
    CHECK(systemSoundFor("android", SOUND_FOCUS_CHANGE) == SystemSound::NAVIGATION);
    CHECK(systemSoundFor("android", SOUND_CLICK_ERROR) == SystemSound::NONE);
    CHECK(systemSoundFor("ios", SOUND_CLICK_ERROR) == SystemSound::NONE);

    int64_t now = 0;
    std::vector<SystemSound> asked;
    SystemSoundPlayer player(
        "windows", [&](SystemSound sound)
        { asked.push_back(sound); return true; },
        [&]
        { return now; });
    CHECK(player.load(SOUND_CLICK_ERROR) && !player.load(SOUND_CLICK));
    CHECK(!player.play(SOUND_CLICK));
    // Refused at every frame for two seconds: one alert, not 120
    for (int frame = 0; frame < 120; frame++, now += 16667)
        player.play(SOUND_CLICK_ERROR);
    CHECK(asked.size() == 1);
    now += SystemSoundPlayer::ALERT_GAP;
    CHECK(player.play(SOUND_FOCUS_ERROR));
    CHECK(asked.size() == 2);
}

int main()
{
    test_core_blink();
    test_fade();
    test_parse();
    test_systems();
    test_sounds();
    return CHECK_DONE("feedback");
}
