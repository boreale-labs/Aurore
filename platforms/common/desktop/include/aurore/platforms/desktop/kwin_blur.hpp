// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// A Linux desktop, not Android nor a TV: the only place KWin is
#if defined(__linux__) && !defined(ANDROID) && !defined(__ANDROID__) && !defined(__WEBOS__)
#define AURORE_KWIN_BLUR

#include <memory>

namespace aurore
{

/// The window as its system names it: an X11 one or a Wayland one, the other left empty.
struct LinuxWindow
{
    void* x11Display        = nullptr; ///< Display*
    unsigned long x11Window = 0; ///< Window
    void* waylandDisplay    = nullptr; ///< wl_display*
    void* waylandSurface    = nullptr; ///< wl_surface*
};

/**
 * Asks the compositor to blur what is behind the whole window: KWin's
 * `_KDE_NET_WM_BLUR_BEHIND_REGION` on X11; on Wayland the
 * `ext-background-effect-v1` protocol (any compositor that has it), else KWin's
 * own `org_kde_kwin_blur`. libX11 and libwayland-client are opened at run time.
 *
 * The blur shows where the window's alpha is below 1 (premultiplied), so the
 * window must be made with a transparent framebuffer. One per window; destroy it
 * before the window.
 */
class KwinBlur
{
  public:
    KwinBlur();
    ~KwinBlur();
    KwinBlur(const KwinBlur&)            = delete;
    KwinBlur& operator=(const KwinBlur&) = delete;

    /// False, and nothing changed, when the compositor blurs nothing now (another desktop, the
    /// effect turned off). On Wayland it takes effect with the next frame.
    bool set(const LinuxWindow& window, bool wanted);

  private:
    struct Wayland;
    std::unique_ptr<Wayland> wayland;
};

} // namespace aurore

#endif
