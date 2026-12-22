// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// The test harness' platform: no window, no display. OpenGL draws into an
// offscreen framebuffer of a context made with EGL without any surface
// (Mesa's surfaceless platform: no X server needed), or of a hidden GLFW
// window where EGL is missing (macOS, Windows) or AURORE_HEADLESS_GLFW=1.
// Inputs come from the harness only; battery, network, clipboard, browser
// and keyboard are stand-ins, so screens look the same on every machine.

#include <aurore/platforms/desktop/desktop_platform.hpp>

#include <atomic>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace aurore
{

class HeadlessVideoContext : public VideoContext
{
  public:
    HeadlessVideoContext(int width, int height);
    ~HeadlessVideoContext() override;

    NVGcontext* getNVGContext() override { return nvgContext; }
    void clear(NVGcolor color) override;
    void beginFrame() override;
    void endFrame() override;
    void setSwapInterval(int interval) override { }
    void resetState() override;
    double getScaleFactor() override { return 1.0; }
    bool readPixels(std::vector<unsigned char>* rgba, int* width, int* height) override;

    /// A system that has these materials (none by default). What is left empty
    /// is painted with the plain colour Windows falls back to when it draws
    /// no transparency, so a capture shows the layers.
    void setAvailableMaterials(std::vector<WindowMaterial> materials) { availableMaterials = std::move(materials); }
    bool setWindowMaterial(WindowMaterial material, bool dark) override;
    WindowMaterial getWindowMaterial() const { return windowMaterial; }
    bool isWindowMaterialDark() const { return materialDark; }

    // A new framebuffer size (the window resized)
    void resize(int width, int height);

    bool isValid() const { return nvgContext != nullptr; }

  private:
    bool createContext();
    void createFramebuffer();
    void destroyFramebuffer();

    std::vector<WindowMaterial> availableMaterials;
    WindowMaterial windowMaterial = WindowMaterial::NONE;
    bool materialDark             = false;

    int width, height;
    NVGcontext* nvgContext = nullptr;
    unsigned framebuffer = 0, colorBuffer = 0, depthStencilBuffer = 0;
    void* eglDisplay = nullptr;
    void* eglContext = nullptr;
    void* glfwWindow = nullptr;
    void* sdlWindow  = nullptr;
    void* sdlContext = nullptr;
};

class HeadlessInputManager : public InputManager
{
  public:
    short getControllersConnectedCount() override { return 1; }
    void updateUnifiedControllerState(ControllerState* state) override;
    void updateControllerState(ControllerState* state, int controller) override;
    bool getKeyboardKeyState(AuroreKeyboardScancode key) override;
    void updateTouchStates(std::vector<RawTouchState>* states) override;
    void updateMouseStates(RawMouseState* state) override;
    void sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor) override { }

    void setPointerShape(PointerShape shape) override { pointerShape = shape; }
    /// The shape the pointer was last given
    PointerShape pointerShape = PointerShape::ARROW;

    void setButton(ControllerButton button, bool pressed);
    void setAxis(ControllerAxis axis, float value);
    void setKey(AuroreKeyboardScancode key, bool pressed);
    void setTouch(int fingerId, bool pressed, Point position);
    void setMouse(Point position, bool leftButton);
    void scroll(Point offset);

  private:
    bool buttons[_BUTTON_MAX] = {};
    float axes[_AXES_MAX]     = {};
    std::set<AuroreKeyboardScancode> keys;
    std::vector<RawTouchState> touches;
    RawMouseState mouse;
    ButtonLatch leftLatch;
};

// Answers the keyboard with the text the harness was given, at once
class HeadlessImeManager : public ImeManager
{
  public:
    bool openForText(std::function<void(std::string)> f, std::string headerText = "",
        std::string subText = "", int maxStringLength = 32, std::string initialText = "",
        int kbdDisableBitmask = KeyboardKeyDisableBitmask::KEYBOARD_DISABLE_NONE) override;
    bool openForNumber(std::function<void(long)> f, std::string headerText = "",
        std::string subText = "", int maxStringLength = 18, std::string initialText = "",
        std::string leftButton = "", std::string rightButton = "",
        int kbdDisableBitmask = KeyboardKeyDisableBitmask::KEYBOARD_DISABLE_NONE) override;

    // The next keyboard opened gets `text` (once); none: it is cancelled
    std::optional<std::string> nextText;
    // The header of the last keyboard opened
    std::string lastHeader;
};

class HeadlessPlatform : public DesktopPlatform
{
  public:
    HeadlessPlatform(int width, int height, std::string locale, ThemeVariant theme);
    ~HeadlessPlatform() override;

    std::string getName() override { return "Headless"; }
    void createWindow(std::string title, uint32_t width, uint32_t height, float windowXPos, float windowYPos) override;
    void setWindowSize(uint32_t width, uint32_t height) override;
    bool mainLoopIteration() override { return !closeRequested; }

    AudioPlayer* getAudioPlayer() override { return &audioPlayer; }
    VideoContext* getVideoContext() override { return videoContext; }
    InputManager* getInputManager() override { return &inputManager; }
    ImeManager* getImeManager() override { return &headlessImeManager; }

    /// What the system says about its look: nothing until a test gives it
    SystemAppearance getSystemAppearance() override { return systemAppearance; }
    void setSystemAppearance(SystemAppearance appearance) { systemAppearance = appearance; }

    /// The user's icon theme: none, so that a drawing does not follow the machine
    std::string getSystemIconTheme(const std::string&) override { return ""; }

    /// The system's variant changes, as SDL3 tells it
    void setSystemTheme(ThemeVariant theme) { this->systemThemeChanged(theme); }

    /// The sounds and the vibrations the system was asked for, never played
    AudioPlayer* getSystemSoundPlayer() override { return systemSounds; }
    AudioPlayer* systemSounds = nullptr;
    bool playHaptic(Haptic haptic) override
    {
        haptics.push_back(haptic);
        return true;
    }
    std::vector<Haptic> haptics;

    bool canShowBatteryLevel() override { return showStatus; }
    bool canShowWirelessLevel() override { return showStatus; }
    int getBatteryLevel() override { return batteryLevel; }
    bool isBatteryCharging() override { return false; }
    bool hasWirelessConnection() override { return false; }
    int getWirelessLevel() override { return 0; }
    bool hasEthernetConnection() override { return true; }
    std::string getIpAddress() override { return "127.0.0.1"; }
    std::string getDnsServer() override { return "127.0.0.1"; }
    void disableScreenDimming(bool disable, const std::string& reason, const std::string& app) override { screenDimmingOff = disable; }
    bool isScreenDimmingDisabled() override { return screenDimmingOff; }
    void setPanelPower(bool on) override { panelOn = on; }
    bool canSetPanelPower() override { return true; }
    void setCpuBoost(bool on) override
    {
        cpuBoostOn = on;
        cpuBoostChanges++;
    }
    void openBrowser(std::string url) override { openedUrls.push_back(url); }
    void pasteToClipboard(const std::string& text) override { clipboard = text; }
    std::string pasteFromClipboard() override { return clipboard; }
    Insets getSafeAreaInsets() override { return safeAreaInsets; }

    HeadlessInputManager* getHeadlessInput() { return &inputManager; }
    HeadlessImeManager* getHeadlessIme() { return &headlessImeManager; }
    HeadlessVideoContext* getHeadlessVideo() { return videoContext; }

    // Ends the main loop on its next iteration
    void requestClose() { closeRequested = true; }

    // Whether the panel is on (Application::setScreenRest turns it off)
    std::atomic<bool> panelOn { true };
    std::atomic<bool> cpuBoostOn { false };
    std::atomic<int> cpuBoostChanges { 0 }; // how many times the platform was told

    // The links openBrowser() was asked to open
    std::vector<std::string> openedUrls;

    // The battery and Wi-Fi widgets shown (the widgets made after it is set)
    bool showStatus = false;
    // What getBatteryLevel() says (read on the task thread)
    std::atomic<int> batteryLevel { 100 };
    // What getSafeAreaInsets() says: a phone's notch (Harness::setSafeArea)
    Insets safeAreaInsets;

  private:
    int width, height;
    SystemAppearance systemAppearance;
    NullAudioPlayer audioPlayer;
    HeadlessVideoContext* videoContext = nullptr;
    HeadlessInputManager inputManager;
    HeadlessImeManager headlessImeManager;
    std::string clipboard;
    bool screenDimmingOff = false;
    bool closeRequested   = false;
};

} // namespace aurore
