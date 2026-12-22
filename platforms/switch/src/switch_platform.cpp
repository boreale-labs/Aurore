// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <switch.h>

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/platforms/switch/switch_platform.hpp>

#include <format>

extern "C" u32 __nx_applet_exit_mode;

namespace aurore
{

static AppletHookCookie applet_hook_cookie;
static void on_applet_hook(AppletHookType hook, void* arg)
{
    SwitchPlatform* platform = (SwitchPlatform*)arg;
    switch (hook)
    {
        case AppletHookType_OnExitRequest:
            aurore::Logger::info("AppletHookType_OnExitRequest");
            aurore::Application::quit();
            break;
        case AppletHookType_OnFocusState:
            switch (appletGetFocusState())
            {
                case AppletFocusState_InFocus:
                    aurore::Logger::info("AppletFocusState_InFocus");
                    aurore::Application::getWindowFocusChangedEvent()->fire(true);
                    break;
                case AppletFocusState_OutOfFocus:
                case AppletFocusState_Background:
                    aurore::Logger::info("AppletFocusState_OutOfFocus");
                    aurore::Application::getWindowFocusChangedEvent()->fire(false);
                    break;
                default:
                    break;
            }
            break;
#ifdef AURORE_USE_DEKO3D
        case AppletHookType_OnOperationMode:
            ((SwitchVideoContext*)platform->getVideoContext())->appletCallback(hook);
            break;
#endif
        default:
            break;
    }
}

SwitchPlatform::SwitchPlatform()
{
    // Cache theme variant before video context init
    // The background color is created once in the "static" command list
    // executed every frame, so we need to know the background color
    // to add the clear command to that list.
    // setsys may not have started (ServiceFailures says so on the first frame): the light theme then
    ColorSetId colorSetId = ColorSetId_Light;
    Result themeRc        = setsysGetColorSetId(&colorSetId);
    if (R_FAILED(themeRc))
    {
        Logger::warning("switch: unable to get the system theme (error {:#x}), using the light one", themeRc);
        colorSetId = ColorSetId_Light;
    }

    appletSetWirelessPriorityMode(AppletWirelessPriorityMode_OptimizedForWlan);

    if (colorSetId == ColorSetId_Dark)
        this->themeVariant = ThemeVariant::DARK;
    else
        this->themeVariant = ThemeVariant::LIGHT;
    this->systemThemeVariant = this->themeVariant;

    Logger::info("switch system theme: {}", colorSetId ? "Dark" : "Light");

    // Get locale
    if (Platform::APP_LOCALE_DEFAULT == LOCALE_AUTO)
    {
        uint64_t languageCode = 0;
        Result rc             = setGetSystemLanguage(&languageCode);
        if (R_SUCCEEDED(rc))
        {
            char* languageName = (char*)&languageCode;
            this->locale       = std::string(languageName);
        }
        else
        {
            Logger::error("switch: unable to get system language (error {:#x}), using the default one: {}", rc, LOCALE_DEFAULT);
            this->locale = LOCALE_DEFAULT;
        }
    }
    else
    {
        this->locale = Platform::APP_LOCALE_DEFAULT;
    }

    // Init platform impls
    this->audioPlayer = new NullAudioPlayer();
    this->fontLoader  = new SwitchFontLoader();
    this->imeManager  = new SwitchImeManager();

    appletHook(&applet_hook_cookie, on_applet_hook, this);
    appletSetFocusHandlingMode(AppletFocusHandlingMode_NoSuspend);
}

void SwitchPlatform::createWindow(std::string windowTitle, uint32_t windowWidth, uint32_t windowHeight, float windowXPos, float windowYPos)
{
#ifdef AURORE_USE_DEKO3D
    this->videoContext = new SwitchVideoContext();
#elif defined(__SDL2__)
    this->videoContext = new SDLVideoContext(windowTitle, windowWidth, windowHeight, 0, 0);
#else
    this->videoContext = new GLFWVideoContext(windowTitle, windowWidth, windowHeight);
#endif

    // Reinitialise controllers with settings from Aurore, not by GLFW or SDL
    this->inputManager = new SwitchInputManager();
}

bool SwitchPlatform::canShowBatteryLevel()
{
    return true;
}

int SwitchPlatform::getBatteryLevel()
{
    u32 charge;
    psmGetBatteryChargePercentage(&charge);
    return (int)charge;
}

bool SwitchPlatform::isBatteryCharging()
{
    PsmChargerType type;
    psmGetChargerType(&type);
    return type == PsmChargerType_EnoughPower || type == PsmChargerType_LowPower;
}

bool SwitchPlatform::hasWirelessConnection()
{
    bool res = false;
    nifmIsWirelessCommunicationEnabled(&res);
    return res;
}

bool SwitchPlatform::hasEthernetConnection()
{
    bool res = false;
    nifmIsEthernetCommunicationEnabled(&res);
    return res;
}

int SwitchPlatform::getWirelessLevel()
{
    NifmInternetConnectionType type;
    u32 wifiSignal;
    NifmInternetConnectionStatus status;
    nifmGetInternetConnectionStatus(&type, &wifiSignal, &status);
    return wifiSignal;
}

void SwitchPlatform::disableScreenDimming(bool disable, const std::string& reason, const std::string& app)
{
    appletSetMediaPlaybackState(disable);
}

bool SwitchPlatform::isScreenDimmingDisabled()
{
    Logger::error("Not support isScreenDimmingDisabled()");
    return false;
}

void SwitchPlatform::setBacklightBrightness(float brightness)
{
    if (brightness < 0)
        brightness = 0.0f;
    if (brightness > 1)
        brightness = 1.0f;
    lblSetCurrentBrightnessSetting(brightness);
}

float SwitchPlatform::getBacklightBrightness()
{
    float brightness = 0.0f;
    lblGetCurrentBrightnessSetting(&brightness);
    return brightness;
}

bool SwitchPlatform::canSetBacklightBrightness()
{
    return true;
}

void SwitchPlatform::setCpuBoost(bool on)
{
    // Called with the counter's lock held (Application::acquireCpuBoost): one call at a time
    static Result lastFailure = 0;
    const Result rc           = appletSetCpuBoostMode(on ? ApmCpuBoostMode_FastLoad : ApmCpuBoostMode_Normal);
    // The same refusal at every job (a system before 7.0.0) is said once
    if (R_FAILED(rc) && rc != lastFailure)
        Logger::warning("cpu: boost {} refused by the system: 0x{:X}", on ? "on" : "off", rc);
    lastFailure = R_FAILED(rc) ? rc : 0;
}

void SwitchPlatform::setPanelPower(bool on)
{
    // lbl is started with the platform (switch_wrapper.c); the fade is the system's own
    if (on)
        lblSwitchBacklightOn(0);
    else
        lblSwitchBacklightOff(500ull * 1000 * 1000);
}

bool SwitchPlatform::canSetPanelPower()
{
    return true;
}

std::string SwitchPlatform::getIpAddress()
{
    u32 ip;
    nifmGetCurrentIpAddress(&ip);
    return std::format("{}.{}.{}.{}", ip & 0xff, (ip & 0xff00) >> 8, (ip & 0xff0000) >> 16, (ip & 0xff000000) >> 24);
}

std::string SwitchPlatform::getDnsServer()
{
    u32 ip, mask, gateway, dns1, dns2;
    nifmGetCurrentIpConfigInfo(&ip, &mask, &gateway, &dns1, &dns2);
    std::string dns1_str = std::format("{}.{}.{}.{}", dns1 & 0xff, (dns1 & 0xff00) >> 8, (dns1 & 0xff0000) >> 16, (dns1 & 0xff000000) >> 24);
    std::string dns2_str = std::format("{}.{}.{}.{}", dns2 & 0xff, (dns2 & 0xff00) >> 8, (dns2 & 0xff0000) >> 16, (dns2 & 0xff000000) >> 24);
    return dns1_str + "\n" + dns2_str;
}

bool SwitchPlatform::isApplicationMode()
{
    AppletType at = appletGetAppletType();
    return at == AppletType_Application || at == AppletType_SystemApplication;
}

void SwitchPlatform::exitToHomeMode(bool value)
{
    __nx_applet_exit_mode = value;
}

void SwitchPlatform::forceEnableGamePlayRecording()
{
    appletInitializeGamePlayRecording();
}

void SwitchPlatform::openBrowser(std::string url)
{
    if (!isBrowserUrl(url))
    {
        Logger::warning("open url: refused, not an http(s) link");
        return;
    }
    WebCommonConfig config;

    Result rc = webPageCreate(&config, url.c_str());
    if (R_SUCCEEDED(rc))
    {
        // The pages the applet may go on to: http and https only
        rc = webConfigSetWhitelist(&config, "^https?://");
        if (R_SUCCEEDED(rc))
        {
            rc = webConfigShow(&config, NULL);
        }
    }
    if (R_FAILED(rc))
        Logger::error("open url: web applet failed: 0x{:X}", rc);
}

std::string SwitchPlatform::getNativeProfile()
{
    return "switch";
}

std::string SwitchPlatform::getName()
{
    return "Switch";
}

bool SwitchPlatform::mainLoopIteration()
{
    return appletMainLoop();
}

VideoContext* SwitchPlatform::getVideoContext()
{
    return this->videoContext;
}

std::string SwitchPlatform::getLocale()
{
    return this->locale;
}

AudioPlayer* SwitchPlatform::getAudioPlayer()
{
    return this->audioPlayer;
}

InputManager* SwitchPlatform::getInputManager()
{
    return this->inputManager;
}

FontLoader* SwitchPlatform::getFontLoader()
{
    return this->fontLoader;
}

ImeManager* SwitchPlatform::getImeManager()
{
    return this->imeManager;
}

ThemeVariant SwitchPlatform::getThemeVariant()
{
    return this->themeVariant;
}

void SwitchPlatform::setThemeVariant(ThemeVariant theme)
{
    this->themeVariant = theme;
#ifdef AURORE_USE_DEKO3D
    this->videoContext->recordStaticCommands();
#endif
}

void SwitchPlatform::followSystemTheme()
{
    this->setThemeVariant(this->systemThemeVariant);
}

SwitchPlatform::~SwitchPlatform()
{
    appletUnhook(&applet_hook_cookie);

    delete this->audioPlayer;
    delete this->inputManager;
    delete this->videoContext;
    delete this->imeManager;
}

} // namespace aurore
