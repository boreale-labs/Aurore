// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Where the sounds come from by profile (`[providers] sounds`): the system's,
// an optional pack, or none; the first available choice wins.

#include <aurore.hpp>
#include <aurore/test/harness.hpp>
#include <aurore/test/headless_platform.hpp>

using aurore::Application;
using aurore::test::Harness;
using Source = aurore::Application::SoundSource;

namespace
{

// Counts what it is asked to play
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

const char* SYSTEM = "[profile]\nid = snd_system\n[providers]\nsounds = system\n";
const char* NONE   = "[profile]\nid = snd_none\n[providers]\nsounds = none\n";
const char* PACK   = "[profile]\nid = snd_pack\n[providers]\nsounds = pack, none\n";
const char* ODD    = "[profile]\nid = snd_odd\n[providers]\nsounds = gunshot, none\n";
const char* PLAIN  = "[profile]\nid = snd_plain\n";

void useProfile(const char* id)
{
    Application::setUserProfile(id);
    Application::refreshProfile();
}

} // namespace

AURORE_TEST(no_sounds_key_changes_nothing)
{
    Harness h;
    CountingPlayer player;
    Application::setAudioPlayer(&player);
    AURORE_CHECK(Application::registerProfile(PLAIN));
    useProfile("snd_plain");
    AURORE_CHECK(Application::getSoundSource() == Source::DEFAULT);
    AURORE_CHECK(Application::getAudioPlayer()->play(aurore::SOUND_CLICK));
    AURORE_CHECK(player.played == 1);
    Application::setAudioPlayer(nullptr);
}

AURORE_TEST(none_is_silent)
{
    Harness h;
    CountingPlayer player;
    Application::setAudioPlayer(&player);
    AURORE_CHECK(Application::registerProfile(NONE));
    useProfile("snd_none");
    AURORE_CHECK(Application::getSoundSource() == Source::NONE);
    AURORE_CHECK(!Application::getAudioPlayer()->play(aurore::SOUND_CLICK));
    AURORE_CHECK(player.played == 0);

    // Another profile: the sounds are back
    AURORE_CHECK(Application::registerProfile(PLAIN));
    useProfile("snd_plain");
    AURORE_CHECK(Application::getAudioPlayer()->play(aurore::SOUND_CLICK));
    AURORE_CHECK(player.played == 1);
    Application::setAudioPlayer(nullptr);
}

AURORE_TEST(system_needs_a_system_player)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(SYSTEM));
    // The headless platform has no system sounds and the app set no player: silence
    useProfile("snd_system");
    AURORE_CHECK(Application::getSoundSource() == Source::NONE);

    // An app's player counts as the system's
    CountingPlayer player;
    Application::setAudioPlayer(&player);
    Application::refreshProfile();
    AURORE_CHECK(Application::getSoundSource() == Source::SYSTEM);
    AURORE_CHECK(Application::getAudioPlayer()->play(aurore::SOUND_CLICK));
    AURORE_CHECK(player.played == 1);
    Application::setAudioPlayer(nullptr);
}

AURORE_TEST(pack_plays_when_set_and_falls_back_to_none)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(PACK));
    useProfile("snd_pack");
    AURORE_CHECK(Application::getSoundSource() == Source::NONE);

    CountingPlayer pack, app;
    Application::setAudioPlayer(&app);
    Application::setSoundPack(&pack);
    Application::refreshProfile();
    AURORE_CHECK(Application::getSoundSource() == Source::PACK);
    AURORE_CHECK(Application::getAudioPlayer()->play(aurore::SOUND_CLICK));
    AURORE_CHECK(pack.played == 1 && app.played == 0);

    Application::setSoundPack(nullptr);
    Application::setAudioPlayer(nullptr);
    Application::refreshProfile();
    AURORE_CHECK(Application::getSoundSource() == Source::NONE);
}

AURORE_TEST(unknown_choice_is_skipped)
{
    Harness h;
    AURORE_CHECK(Application::registerProfile(ODD));
    useProfile("snd_odd");
    AURORE_CHECK(Application::getSoundSource() == Source::NONE);
}

int main(int argc, char** argv)
{
    return aurore::test::runTests(argc, argv);
}
