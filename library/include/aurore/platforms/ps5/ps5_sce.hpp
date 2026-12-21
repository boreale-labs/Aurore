// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// The few calls of the console's own libraries that the PS5 platform makes, as
// the stubs of ps5-payload-dev's SDK export them (libScePad, libSceUserService,
// libSceSystemService). The SDK has no header for them: these are the
// declarations OpenOrbis publishes for the PS4's libraries of the same names,
// whose shapes the PS5's keep (scePad's data is the same record with room
// after it). Nothing here was run on a console.

#include <cstdint>

namespace aurore::ps5
{

// OrbisPadButton, as OpenOrbis' orbis/_types/pad.h gives them
enum PadButton : uint32_t
{
    PAD_BUTTON_L3       = 0x00000002,
    PAD_BUTTON_R3       = 0x00000004,
    PAD_BUTTON_OPTIONS  = 0x00000008,
    PAD_BUTTON_UP       = 0x00000010,
    PAD_BUTTON_RIGHT    = 0x00000020,
    PAD_BUTTON_DOWN     = 0x00000040,
    PAD_BUTTON_LEFT     = 0x00000080,
    PAD_BUTTON_L2       = 0x00000100,
    PAD_BUTTON_R2       = 0x00000200,
    PAD_BUTTON_L1       = 0x00000400,
    PAD_BUTTON_R1       = 0x00000800,
    PAD_BUTTON_TRIANGLE = 0x00001000,
    PAD_BUTTON_CIRCLE   = 0x00002000,
    PAD_BUTTON_CROSS    = 0x00004000,
    PAD_BUTTON_SQUARE   = 0x00008000,
    PAD_BUTTON_TOUCHPAD = 0x00100000,
};

constexpr int32_t PAD_PORT_TYPE_STANDARD = 0;
constexpr int32_t PAD_DATA_MAX           = 0x40;

// The first fields of the pad's record (OrbisPadData). The system writes a
// record that may be longer than this one: read it into PadRecord (below),
// which has room, and look at the fields through this view
struct PadData
{
    uint32_t buttons {};
    uint8_t leftStickX {}, leftStickY {};
    uint8_t rightStickX {}, rightStickY {};
    uint8_t analogL2 {}, analogR2 {};
    uint16_t padding {};
    float orientation[4] {};
    float acceleration[3] {};
    float angularVelocity[3] {};
    uint8_t touchFingers {};
    uint8_t touchPad1[3] {};
    uint32_t touchPad2 {};
    struct Touch
    {
        uint16_t x {}, y {};
        uint8_t finger {};
        uint8_t pad[3] {};
    } touch[2] {};
    uint8_t connected {};
    uint64_t timestamp {};
};

// A buffer the system can write a whole record into, whatever its length
struct alignas(16) PadRecord
{
    unsigned char bytes[512] {};
};

// OrbisPadVibeParam
struct PadVibeParam
{
    uint8_t largeMotor {};
    uint8_t smallMotor {};
};

constexpr int32_t SYSTEM_SERVICE_PARAM_ID_LANG = 1;

// SystemService's language numbers (ORBIS_SYSTEM_PARAM_LANG_*)
enum SystemLanguage : int32_t
{
    LANG_JAPANESE      = 0,
    LANG_ENGLISH_US    = 1,
    LANG_FRENCH        = 2,
    LANG_SPANISH       = 3,
    LANG_GERMAN        = 4,
    LANG_ITALIAN       = 5,
    LANG_DUTCH         = 6,
    LANG_PORTUGUESE_PT = 7,
    LANG_RUSSIAN       = 8,
    LANG_KOREAN        = 9,
    LANG_CHINESE_T     = 10,
    LANG_CHINESE_S     = 11,
    LANG_PORTUGUESE_BR = 17,
    LANG_ENGLISH_GB    = 18,
    LANG_SPANISH_LA    = 20,
    LANG_FRENCH_CA     = 22,
};

} // namespace aurore::ps5

extern "C"
{
    int32_t scePadInit(void);
    int32_t scePadOpen(int32_t userId, int32_t type, int32_t index, void* param);
    int32_t scePadClose(int32_t handle);
    int32_t scePadReadState(int32_t handle, void* data);
    int32_t scePadSetVibration(int32_t handle, const aurore::ps5::PadVibeParam* param);

    int32_t sceUserServiceInitialize(const void* params);
    int32_t sceUserServiceGetInitialUser(int32_t* userId);
    int32_t sceUserServiceTerminate(void);

    int32_t sceSystemServiceParamGetInt(int32_t paramId, int32_t* value);
    int32_t sceSystemServiceLoadExec(const char* path, const char* const argv[]);
}
