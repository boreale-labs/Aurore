// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/window_material.hpp>

#if defined(_WIN32) && !defined(__WINRT__)

namespace aurore
{

/**
 * Asks the Desktop Window Manager for `material` behind the whole window
 * (`hwnd`, an HWND), or gives the window its opaque background back
 * (WindowMaterial::NONE). `dark` picks the material's dark or light tint and
 * the title bar's. Only documented calls. False, and nothing changed, before
 * Windows 11 22H2 (build 22621) and with a contrast theme.
 *
 * The window must then be drawn with premultiplied alpha, 0 where the
 * material shows: an OpenGL one is composited that way.
 */
bool setWin32WindowMaterial(void* hwnd, WindowMaterial material, bool dark);

} // namespace aurore

#endif
