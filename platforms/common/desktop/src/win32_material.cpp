// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/platforms/desktop/win32_material.hpp>

#if defined(_WIN32) && !defined(__WINRT__)

#include <aurore/core/logger.hpp>

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// After windows.h
#include <dwmapi.h>
#include <uxtheme.h>

namespace aurore
{

namespace
{
    // Not in every toolchain's dwmapi.h
    constexpr DWORD ATTRIBUTE_DARK_MODE     = 20; // DWMWA_USE_IMMERSIVE_DARK_MODE
    constexpr DWORD ATTRIBUTE_BACKDROP_TYPE = 38; // DWMWA_SYSTEMBACKDROP_TYPE

    // Opened at run time: the app starts where a call is missing
    struct Dwm
    {
        decltype(&DwmSetWindowAttribute) setAttribute         = nullptr;
        decltype(&DwmExtendFrameIntoClientArea) extendFrame   = nullptr;
        decltype(&DwmEnableBlurBehindWindow) enableBlurBehind = nullptr;

        Dwm()
        {
            HMODULE module = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!module)
                return;
            setAttribute     = reinterpret_cast<decltype(setAttribute)>(reinterpret_cast<void*>(GetProcAddress(module, "DwmSetWindowAttribute")));
            extendFrame      = reinterpret_cast<decltype(extendFrame)>(reinterpret_cast<void*>(GetProcAddress(module, "DwmExtendFrameIntoClientArea")));
            enableBlurBehind = reinterpret_cast<decltype(enableBlurBehind)>(reinterpret_cast<void*>(GetProcAddress(module, "DwmEnableBlurBehindWindow")));
        }

        bool usable() const { return setAttribute && extendFrame && enableBlurBehind; }
    };

    bool contrastTheme()
    {
        HIGHCONTRASTW contrast {};
        contrast.cbSize = sizeof contrast;
        return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON);
    }

    // The window's alpha counts from here on: an empty region asks for no
    // blur, only for the alpha (what GLFW and SDL do for a transparent window)
    void setAlphaUsed(const Dwm& dwm, HWND window, bool used)
    {
        DWM_BLURBEHIND blur {};
        blur.dwFlags   = DWM_BB_ENABLE | DWM_BB_BLURREGION;
        blur.fEnable   = used;
        HRGN region    = used ? CreateRectRgn(0, 0, -1, -1) : nullptr;
        blur.hRgnBlur  = region;
        HRESULT result = dwm.enableBlurBehind(window, &blur);
        if (FAILED(result))
            Logger::debug("Window material: DwmEnableBlurBehindWindow failed ({:#x})", (unsigned long)result);
        if (region)
            DeleteObject(region);
    }
}

bool setWin32WindowMaterial(void* hwnd, WindowMaterial material, bool dark)
{
    static const Dwm dwm;
    HWND window = static_cast<HWND>(hwnd);
    if (!window || !dwm.usable())
        return false;
    const bool wanted = material != WindowMaterial::NONE;
    if (wanted && contrastTheme())
    {
        Logger::debug("Window material: a contrast theme is in use, none asked for");
        return false;
    }

    const int type = dwmBackdropType(material);
    HRESULT result = dwm.setAttribute(window, ATTRIBUTE_BACKDROP_TYPE, &type, sizeof type);
    if (FAILED(result))
    {
        // An attribute this Windows does not know (before build 22621)
        Logger::debug("Window material: {} refused by the system ({:#x})", toString(material), (unsigned long)result);
        return false;
    }
    if (wanted)
    {
        const BOOL darkMode = dark;
        dwm.setAttribute(window, ATTRIBUTE_DARK_MODE, &darkMode, sizeof darkMode);
    }

    // The frame's sheet over the whole window: the material is drawn in it
    const MARGINS margins = wanted ? MARGINS { -1, -1, -1, -1 } : MARGINS { 0, 0, 0, 0 };
    result                = dwm.extendFrame(window, &margins);
    if (FAILED(result))
        Logger::debug("Window material: DwmExtendFrameIntoClientArea failed ({:#x})", (unsigned long)result);
    if (wanted && FAILED(result))
    {
        const int none = dwmBackdropType(WindowMaterial::NONE);
        dwm.setAttribute(window, ATTRIBUTE_BACKDROP_TYPE, &none, sizeof none);
        return false;
    }
    setAlphaUsed(dwm, window, wanted);
    return true;
}

} // namespace aurore

#endif
