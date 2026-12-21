// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/platforms/ps5/ps5_platform.hpp>
#include <aurore/platforms/ps5/ps5_sce.hpp>
#include <aurore/views/on_screen_keyboard.hpp>

namespace aurore
{

namespace
{
    // The log's stream, flushed from the main loop
    std::FILE* logFile = nullptr;

    // The keys of the pad (ps5_sce.hpp) for each of Aurore's buttons: the
    // Switch's layout, so A is at the bottom (Cross) and B on the right
    // (Circle). The directions are the D-pad; the sticks are the navigation's.
    struct ButtonMap
    {
        ControllerButton button;
        uint32_t mask;
    };

    constexpr ButtonMap PAD_BUTTONS[] = {
        { BUTTON_LB, ps5::PAD_BUTTON_L1 },
        { BUTTON_LT, ps5::PAD_BUTTON_L2 },
        { BUTTON_LSB, ps5::PAD_BUTTON_L3 },
        { BUTTON_UP, ps5::PAD_BUTTON_UP },
        { BUTTON_RIGHT, ps5::PAD_BUTTON_RIGHT },
        { BUTTON_DOWN, ps5::PAD_BUTTON_DOWN },
        { BUTTON_LEFT, ps5::PAD_BUTTON_LEFT },
        { BUTTON_BACK, ps5::PAD_BUTTON_TOUCHPAD },
        { BUTTON_START, ps5::PAD_BUTTON_OPTIONS },
        { BUTTON_RSB, ps5::PAD_BUTTON_R3 },
        { BUTTON_Y, ps5::PAD_BUTTON_SQUARE },
        { BUTTON_B, ps5::PAD_BUTTON_CIRCLE },
        { BUTTON_A, ps5::PAD_BUTTON_CROSS },
        { BUTTON_X, ps5::PAD_BUTTON_TRIANGLE },
        { BUTTON_RB, ps5::PAD_BUTTON_R1 },
        { BUTTON_RT, ps5::PAD_BUTTON_R2 },
        { BUTTON_NAV_UP, ps5::PAD_BUTTON_UP },
        { BUTTON_NAV_RIGHT, ps5::PAD_BUTTON_RIGHT },
        { BUTTON_NAV_DOWN, ps5::PAD_BUTTON_DOWN },
        { BUTTON_NAV_LEFT, ps5::PAD_BUTTON_LEFT },
    };

    // A stick's byte (0 to 255, 128 at rest) as -1 to 1
    float stickAxis(uint8_t value)
    {
        return std::clamp((static_cast<float>(value) - 128.0f) / 127.0f, -1.0f, 1.0f);
    }
} // namespace

// The input

Ps5InputManager::Ps5InputManager()
{
    if (int32_t rc = scePadInit(); rc < 0)
    {
        Logger::error("ps5: scePadInit failed ({:#x})", static_cast<uint32_t>(rc));
        return;
    }
    int32_t user = 0;
    if (int32_t rc = sceUserServiceGetInitialUser(&user); rc < 0)
    {
        Logger::error("ps5: no initial user ({:#x}), no controller", static_cast<uint32_t>(rc));
        return;
    }
    this->handle = scePadOpen(user, ps5::PAD_PORT_TYPE_STANDARD, 0, nullptr);
    if (this->handle < 0)
    {
        Logger::error("ps5: scePadOpen failed ({:#x})", static_cast<uint32_t>(this->handle));
        return;
    }
    Logger::info("ps5: controller opened (handle {})", this->handle);
}

Ps5InputManager::~Ps5InputManager()
{
    if (this->handle >= 0)
        scePadClose(this->handle);
}

void Ps5InputManager::fill(uint32_t buttons, uint8_t leftX, uint8_t leftY, uint8_t rightX, uint8_t rightY,
    uint8_t l2, uint8_t r2, ControllerState* state)
{
    for (const ButtonMap& entry : PAD_BUTTONS)
        state->buttons[entry.button] = (buttons & entry.mask) != 0;
    state->buttons[BUTTON_GUIDE] = false;
    state->axes[LEFT_X]          = stickAxis(leftX);
    state->axes[LEFT_Y]          = stickAxis(leftY);
    state->axes[RIGHT_X]         = stickAxis(rightX);
    state->axes[RIGHT_Y]         = stickAxis(rightY);
    state->axes[LEFT_Z]          = static_cast<float>(l2) / 255.0f;
    state->axes[RIGHT_Z]         = static_cast<float>(r2) / 255.0f;
}

void Ps5InputManager::updateUnifiedControllerState(ControllerState* state)
{
    this->updateControllerState(state, 0);
}

void Ps5InputManager::updateControllerState(ControllerState* state, int controller)
{
    ps5::PadRecord record {};
    this->connected = false;
    if (controller == 0 && this->handle >= 0 && scePadReadState(this->handle, record.bytes) >= 0)
    {
        ps5::PadData data;
        std::memcpy(&data, record.bytes, sizeof(data));
        this->connected = data.connected != 0;
        if (this->connected)
        {
            fill(data.buttons, data.leftStickX, data.leftStickY, data.rightStickX, data.rightStickY, data.analogL2,
                data.analogR2, state);
            return;
        }
    }
    // No pad: nothing pressed, the sticks at rest
    fill(0, 128, 128, 128, 128, 0, 0, state);
}

void Ps5InputManager::sendRumble(unsigned short controller, unsigned short lowFreqMotor, unsigned short highFreqMotor)
{
    if (controller != 0 || this->handle < 0)
        return;
    // The large motor is the low frequency one; 16 bits to the pad's 8
    ps5::PadVibeParam param { static_cast<uint8_t>(lowFreqMotor >> 8), static_cast<uint8_t>(highFreqMotor >> 8) };
    scePadSetVibration(this->handle, &param);
}

// The keyboard

bool Ps5ImeManager::openForText(std::function<void(std::string)> f, std::string headerText, std::string subText,
    int maxStringLength, std::string initialText, int kbdDisableBitmask)
{
    // No keyboard of the system's is callable from a title: Aurore's own
    auto* keyboard     = new OnScreenKeyboard(OskModel(std::move(initialText), maxStringLength, kbdDisableBitmask, false),
            std::move(headerText), std::move(subText));
    keyboard->onSubmit = [f = std::move(f)](const std::string& text)
    { f(text); };
    keyboard->open();
    return true;
}

bool Ps5ImeManager::openForNumber(std::function<void(long)> f, std::string headerText, std::string subText,
    int maxStringLength, std::string initialText, std::string leftButton, std::string rightButton,
    int kbdDisableBitmask)
{
    auto* keyboard = new OnScreenKeyboard(OskModel(std::move(initialText), maxStringLength, kbdDisableBitmask, true),
        std::move(headerText), std::move(subText));
    // A number the text does not spell (empty, "-") is a cancel
    keyboard->onSubmit = [f = std::move(f)](const std::string& text)
    {
        OskModel parsed(text, 0, 0, true);
        long value = 0;
        if (parsed.number(&value))
            f(value);
    };
    keyboard->open();
    return true;
}

// The platform

std::string Ps5Platform::localeOfSystemLanguage(int32_t language)
{
    switch (language)
    {
        case ps5::LANG_JAPANESE:
            return LOCALE_JA;
        case ps5::LANG_FRENCH:
            return LOCALE_FR;
        case ps5::LANG_FRENCH_CA:
            return LOCALE_FR_CA;
        case ps5::LANG_SPANISH:
            return LOCALE_ES;
        case ps5::LANG_SPANISH_LA:
            return LOCALE_ES_419;
        case ps5::LANG_GERMAN:
            return LOCALE_DE;
        case ps5::LANG_ITALIAN:
            return LOCALE_IT;
        case ps5::LANG_DUTCH:
            return LOCALE_NL;
        case ps5::LANG_PORTUGUESE_PT:
            return LOCALE_PT;
        case ps5::LANG_PORTUGUESE_BR:
            return LOCALE_PT_BR;
        case ps5::LANG_RUSSIAN:
            return LOCALE_RU;
        case ps5::LANG_KOREAN:
            return LOCALE_Ko;
        case ps5::LANG_CHINESE_T:
            return LOCALE_ZH_HANT;
        case ps5::LANG_CHINESE_S:
            return LOCALE_ZH_HANS;
        case ps5::LANG_ENGLISH_GB:
            return LOCALE_EN_GB;
        default:
            return LOCALE_DEFAULT;
    }
}

bool Ps5Platform::openLog(const std::string& directory, const std::string& name)
{
    // The folder, one level (the app's data folder is there already or its
    // parent is)
    if (::mkdir(directory.c_str(), 0755) != 0 && errno != EEXIST)
        return false;
    const std::string path = directory + "/" + name;
    std::FILE* file        = std::fopen(path.c_str(), "w");
    if (!file)
        return false;
    // Blocks of 64 KiB, flushed by mainLoopIteration()
    std::setvbuf(file, nullptr, _IOFBF, 64 * 1024);
    if (logFile)
        std::fclose(logFile);
    logFile = file;
    Logger::setLogOutput(file);
    // The data folder is small: past this only warnings and errors
    Logger::setLogFileLimit(8 * 1024 * 1024);
    return true;
}

Ps5Platform::Ps5Platform()
{
    // The system's user, which the pad is opened for
    int32_t rc = sceUserServiceInitialize(nullptr);
    // 0x80960003: already initialised (by the system's start-up code)
    this->userServiceReady = rc >= 0;
    if (!this->userServiceReady)
        Logger::warning("ps5: sceUserServiceInitialize returned {:#x}", static_cast<uint32_t>(rc));

    // The language
    if (Platform::APP_LOCALE_DEFAULT == LOCALE_AUTO || Platform::APP_LOCALE_DEFAULT.empty())
    {
        int32_t language = ps5::LANG_ENGLISH_US;
        if (sceSystemServiceParamGetInt(ps5::SYSTEM_SERVICE_PARAM_ID_LANG, &language) < 0)
            Logger::warning("ps5: the system's language cannot be read, {} it is", LOCALE_DEFAULT);
        this->locale = localeOfSystemLanguage(language);
        Logger::info("ps5: system language {} gives locale {}", language, this->locale);
    }
    else
    {
        this->locale = Platform::APP_LOCALE_DEFAULT;
    }

    // The console has no system font a title can read: the fonts are the
    // library's and the app's
    DesktopFontLoader::useSystemFonts = false;

    // A direct exit() ends in a SIGSYS: the system's own exit path closes the title
    std::atexit([]()
        {
            if (logFile)
                std::fflush(logFile);
            sceSystemServiceLoadExec("exit", nullptr); });
}

Ps5Platform::~Ps5Platform()
{
    delete this->inputManager;
    delete this->videoContext;
    if (this->userServiceReady)
        sceUserServiceTerminate();
    if (logFile)
        std::fflush(logFile);
}

void Ps5Platform::createWindow(std::string title, uint32_t width, uint32_t height, float windowXPos, float windowYPos)
{
    // The window is the console's output: the size asked for is not used
    this->videoContext = new Ps5VideoContext();
    if (!this->videoContext->isReady())
        Logger::error("ps5: no video output");
    this->inputManager = new Ps5InputManager();
}

bool Ps5Platform::mainLoopIteration()
{
    // The log's block, once a second
    using clock                        = std::chrono::steady_clock;
    static clock::time_point lastFlush = clock::now();
    if (logFile && clock::now() - lastFlush >= std::chrono::seconds(1))
    {
        std::fflush(logFile);
        lastFlush = clock::now();
    }
    return true;
}

std::string Ps5Platform::getIpAddress()
{
    // The address the routing table picks to reach the Internet, as a UDP
    // socket connected to a documentation address (RFC 5737) shows it:
    // nothing is sent
    int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0)
        return "-";
    sockaddr_in remote {};
    remote.sin_family = AF_INET;
    remote.sin_port   = htons(9);
    inet_pton(AF_INET, "192.0.2.1", &remote.sin_addr);
    std::string result = "-";
    if (::connect(fd, reinterpret_cast<sockaddr*>(&remote), sizeof(remote)) == 0)
    {
        sockaddr_in local {};
        socklen_t length = sizeof(local);
        char text[INET_ADDRSTRLEN] {};
        if (::getsockname(fd, reinterpret_cast<sockaddr*>(&local), &length) == 0
            && inet_ntop(AF_INET, &local.sin_addr, text, sizeof(text)) && local.sin_addr.s_addr != 0)
            result = text;
    }
    ::close(fd);
    return result;
}

} // namespace aurore
