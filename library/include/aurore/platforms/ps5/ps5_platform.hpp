// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The PS5, as a native title: ps5-opengl's EGL window and nanovg's GL3 renderer
// (ps5_video.hpp), the DualSense through scePad, the system's language through
// SystemService, the log in a buffered file. No SDL, no GLFW. It has never run
// on a console: the build is checked by compiling, in the CI (docs/platforms.md).

#pragma once

#include <cstdio>
#include <string>

#include <aurore/core/audio.hpp>
#include <aurore/core/font.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/ime.hpp>
#include <aurore/core/input.hpp>
#include <aurore/core/platform.hpp>
#include <aurore/platforms/desktop/desktop_font.hpp>
#include <aurore/platforms/ps5/ps5_video.hpp>

namespace aurore
{

/// The first DualSense of the console's initial user, as the Switch's pad:
/// Cross is A (confirm) and Circle is B (back), whichever way the system's
/// "enter button" is set (an app cannot read it), Triangle is X and Square is
/// Y, L1 and R1 the shoulders, L2 and R2 the triggers (digital and analogue),
/// Options is Start, the touchpad's click is Back
class Ps5InputManager : public InputManager
{
  public:
    Ps5InputManager();
    ~Ps5InputManager() override;

    short getControllersConnectedCount() override { return this->connected ? 1 : 0; }
    void updateUnifiedControllerState(ControllerState* state) override;
    void updateControllerState(ControllerState* state, int controller) override;
    bool getKeyboardKeyState(AuroreKeyboardScancode key) override { return false; }
    void updateTouchStates(std::vector<RawTouchState>* states) override { }
    void updateMouseStates(RawMouseState* state) override { }
    void sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor) override;

    /// A pad's button bits (ps5_sce.hpp) as Aurore's buttons, and its sticks and
    /// triggers: what updateControllerState() does with one record. Public for
    /// the tests, which have no console.
    static void fill(uint32_t buttons, uint8_t leftX, uint8_t leftY, uint8_t rightX, uint8_t rightY,
        uint8_t l2, uint8_t r2, ControllerState* state);

  private:
    int32_t handle = -1;
    bool connected = false;
};

/// No keyboard of the system's is known to be callable from a title: openFor*
/// open Aurore's own on-screen keyboard (views/on_screen_keyboard.hpp)
class Ps5ImeManager : public ImeManager
{
  public:
    bool openForText(std::function<void(std::string)> f, std::string headerText, std::string subText,
        int maxStringLength, std::string initialText, int kbdDisableBitmask) override;
    bool openForNumber(std::function<void(long)> f, std::string headerText, std::string subText,
        int maxStringLength, std::string initialText, std::string leftButton, std::string rightButton,
        int kbdDisableBitmask) override;
};

class Ps5Platform : public Platform
{
  public:
    Ps5Platform();
    ~Ps5Platform() override;

    void createWindow(std::string title, uint32_t width, uint32_t height, float windowXPos, float windowYPos) override;
    std::string getName() override { return "Ps5"; }

    bool mainLoopIteration() override;
    ThemeVariant getThemeVariant() override { return this->themeVariant; }
    void setThemeVariant(ThemeVariant theme) override { this->themeVariant = theme; }
    // The console has no light or dark of its own: the dark it starts in
    void followSystemTheme() override { this->themeVariant = ThemeVariant::DARK; }
    std::string getLocale() override { return this->locale; }

    /// The locale of a system language number (ps5_sce.hpp, SystemLanguage);
    /// the default one for a language Aurore has no catalogue for
    static std::string localeOfSystemLanguage(int32_t language);

    // A console on a TV: no battery, no Wi-Fi bars (the link's kind is not read), the
    // IP address the routing table picks for the Internet
    bool canShowBatteryLevel() override { return false; }
    bool canShowWirelessLevel() override { return false; }
    int getBatteryLevel() override { return 100; }
    bool isBatteryCharging() override { return false; }
    int getWirelessLevel() override { return 0; }
    bool hasEthernetConnection() override { return this->getIpAddress() != "-"; }
    std::string getIpAddress() override;
    std::string getDnsServer() override { return "-"; }
    void disableScreenDimming(bool disable, const std::string& reason, const std::string& app) override { }
    bool isScreenDimmingDisabled() override { return false; }
    void setBacklightBrightness(float brightness) override { }
    float getBacklightBrightness() override { return 1.0f; }
    bool canSetBacklightBrightness() override { return false; }
    bool isApplicationMode() override { return true; }
    void exitToHomeMode(bool value) override { }
    void forceEnableGamePlayRecording() override { }
    void openBrowser(std::string url) override { }

    AudioPlayer* getAudioPlayer() override { return &this->audioPlayer; }
    VideoContext* getVideoContext() override { return this->videoContext; }
    InputManager* getInputManager() override { return this->inputManager; }
    ImeManager* getImeManager() override { return &this->imeManager; }
    FontLoader* getFontLoader() override { return &this->fontLoader; }

    /// Where the log goes: a file the app's data folder keeps, written in
    /// blocks (an unbuffered stream costs 0.35 to 3 s a line on the console)
    /// and flushed once a second. False when it cannot be opened; the log
    /// stays where it was.
    static bool openLog(const std::string& directory, const std::string& name);

  private:
    ThemeVariant themeVariant = ThemeVariant::DARK;
    std::string locale        = LOCALE_DEFAULT;
    NullAudioPlayer audioPlayer;
    Ps5ImeManager imeManager;
    DesktopFontLoader fontLoader;
    Ps5VideoContext* videoContext = nullptr;
    Ps5InputManager* inputManager = nullptr;
    bool userServiceReady         = false;
};

} // namespace aurore
