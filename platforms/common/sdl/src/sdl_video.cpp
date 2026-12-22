// SPDX-FileCopyrightText: 2021 natinusala
// SPDX-License-Identifier: Apache-2.0

#include <algorithm>
#include <cmath>
#include <cstring>

#include <aurore/core/application.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/thread.hpp>
#include <aurore/platforms/sdl/sdl_video.hpp>

#include "sdl_compat.hpp"
#if defined(__SDL3__) && (defined(__linux__) || defined(_WIN32)) && !defined(ANDROID)
// The window's icon, as GLFW gives it on Linux and Windows
#include <nanovg.h>
#ifdef USE_LIBROMFS
#include <romfs/romfs.hpp>
#else
#include <aurore/core/unistd_compat.hpp>
#endif
#define AURORE_SDL_WINDOW_ICON
#endif
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros break std::min/std::max
#endif
#include <windows.h>
#include <aurore/platforms/desktop/win32_material.hpp>
#ifndef __SDL3__
#include <SDL2/SDL_syswm.h>
#endif
#endif
#ifdef AURORE_USE_OPENGL
#ifdef __PSV__
#include <GLES2/gl2.h>
extern "C"
{
#include <gpu_es4/psp2_pvr_hint.h>
#include <psp2/kernel/modulemgr.h>
}
#define NANOVG_GLES2_IMPLEMENTATION
#elif defined(PS4)
#include <orbis/Pigletv2VSH.h>
#define NANOVG_GLES2_IMPLEMENTATION
#else
#include <glad/gl.h>
#include <aurore/platforms/driver/gl_loader.hpp>
#ifdef USE_GLES2
#define NANOVG_GLES2_IMPLEMENTATION
#elif USE_GLES3
#define NANOVG_GLES3_IMPLEMENTATION
#elif USE_GL2
#define NANOVG_GL2_IMPLEMENTATION
#else
#define NANOVG_GL3_IMPLEMENTATION
#endif
#endif
#include <nanovg_gl.h>
#include <aurore/platforms/driver/gl_read_pixels.hpp>
#elif defined(AURORE_USE_SDLGPU)
#include <aurore/platforms/driver/sdlgpu.hpp>
static std::unique_ptr<aurore::SDLGPUContext> SDLGPU_CONTEXT;
#endif

namespace aurore
{

static double scaleFactor = 1.0;

#ifdef __SDL3__
// A window at x, y, w, h lies whole on one of the screens: a position saved
// on a screen since unplugged is not reused
static bool sdlOnADisplay(int x, int y, int w, int h)
{
    int count               = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&count);
    bool inside             = false;
    for (int i = 0; i < count && !inside; i++)
    {
        SDL_Rect bounds;
        if (SDL_GetDisplayBounds(displays[i], &bounds))
            inside = x >= bounds.x && y >= bounds.y && x + w <= bounds.x + bounds.w && y + h <= bounds.y + bounds.h;
    }
    SDL_free(displays);
    return inside;
}

#if !defined(ANDROID) && !defined(IOS) && !defined(__EMSCRIPTEN__)
// SDL3 sizes windows in pixels on Windows and X11, in points on macOS and
// Wayland, which follow the screen's density themselves
static bool sdlSizesInPixels()
{
    const char* driver = SDL_GetCurrentVideoDriver();
    return driver && (strcmp(driver, "windows") == 0 || strcmp(driver, "x11") == 0);
}

// A first window (no size saved yet) at the main screen's density where
// windows are sized in pixels: the app's size is the one it has at 100 %,
// as macOS and Wayland show it. Kept within the screen's free area.
static void sdlScaleFirstWindow(uint32_t& width, uint32_t& height)
{
    if (!sdlSizesInPixels())
        return;
    SDL_DisplayID display = SDL_GetPrimaryDisplay();
    float scale           = SDL_GetDisplayContentScale(display);
    if (scale <= 1.0f)
        return;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(display, &usable) && usable.w > 0 && usable.h > 0)
        scale = (std::min)(scale, (std::min)(usable.w * 0.9f / width, usable.h * 0.9f / height));
    if (scale <= 1.0f)
        return;
    Logger::info("sdl: first window at the screen's density, x{}", scale);
    width  = (uint32_t)std::lround(width * scale);
    height = (uint32_t)std::lround(height * scale);
}
#endif
#endif

#ifdef AURORE_SDL_WINDOW_ICON
// icon/icon.png from the resources, when the app has one
static void sdlSetWindowIcon(SDL_Window* window)
{
    int width = 0, height = 0;
    unsigned char* pixels = nullptr;
#ifdef USE_LIBROMFS
    try
    {
        auto& icon = romfs::get("icon/icon.png");
        pixels     = nvgDecodeImageMem((const unsigned char*)icon.data(), (int)icon.size(), &width, &height);
    }
    catch (...)
    {
    }
#else
    const char* iconPath = AURORE_ASSET("icon/icon.png");
    if (access(iconPath, F_OK) != -1)
        pixels = nvgDecodeImage(iconPath, &width, &height);
#endif
    if (!pixels)
        return;
    SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels, width * 4);
    if (surface)
    {
        SDL_SetWindowIcon(window, surface);
        SDL_DestroySurface(surface);
    }
    nvgFreeImageData(pixels);
}
#endif

// The size of the window's framebuffer, in pixels
static void sdlDrawableSize(SDL_Window* window, int* width, int* height)
{
#ifdef __SDL3__
    SDL_GetWindowSizeInPixels(window, width, height);
#else
    SDL_GL_GetDrawableSize(window, width, height);
#endif
}

static void sdlWindowFramebufferSizeCallback(SDL_Window* window, int width, int height)
{
    if (!width || !height)
        return;

    int fWidth, fHeight;
#ifdef AURORE_USE_OPENGL
    sdlDrawableSize(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
#if defined(ANDROID)
    // On Android, doing this is to ensure that glViewport is called from the main thread
    aurore::sync([fWidth, fHeight]()
        { glViewport(0, 0, fWidth, fHeight); });
#else
    glViewport(0, 0, fWidth, fHeight);
#endif
#elif defined(AURORE_USE_SDLGPU)
    sdlDrawableSize(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    if (SDLGPU_CONTEXT)
        SDLGPU_CONTEXT->resize(fWidth, fHeight);
#endif

    Application::onWindowResized(fWidth, fHeight);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::sizeW = width;
        VideoContext::sizeH = height;
    }
}

static void sdlWindowPositionCallback(SDL_Window* window, int windowXPos, int windowYPos)
{
    Application::onWindowReposition(windowXPos, windowYPos);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::posX = (float)windowXPos;
        VideoContext::posY = (float)windowYPos;
    }
}

static SDLFilterResult sdlWindowEventWatcher(void* data, SDL_Event* event)
{
#ifdef __SDL3__
    // Each window event is an event of its own. The framebuffer's size can
    // change without the window's (moved to a screen of another density).
    if (event->type == SDL_EVENT_WINDOW_RESIZED || event->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
    {
        SDL_Window* win = SDL_GetWindowFromID(event->window.windowID);
        if (win == (SDL_Window*)data)
        {
            int width, height;
            SDL_GetWindowSize(win, &width, &height);
            sdlWindowFramebufferSizeCallback(win, width, height);
        }
    }
    else if (event->type == SDL_EVENT_WINDOW_MOVED)
    {
        SDL_Window* win = SDL_GetWindowFromID(event->window.windowID);
        if (win == (SDL_Window*)data)
            sdlWindowPositionCallback(win, event->window.data1, event->window.data2);
    }
    return true;
#else
    if (event->type == SDL_WINDOWEVENT)
    {
        SDL_Window* win = SDL_GetWindowFromID(event->window.windowID);
        switch (event->window.event)
        {
            case SDL_WINDOWEVENT_RESIZED:
                if (win == (SDL_Window*)data)
                {
                    sdlWindowFramebufferSizeCallback(win,
                        event->window.data1,
                        event->window.data2);
                }
                break;
            case SDL_WINDOWEVENT_MOVED:
                if (win == (SDL_Window*)data)
                {
                    sdlWindowPositionCallback(win,
                        event->window.data1,
                        event->window.data2);
                }
                break;
        }
    }
    return 0;
#endif
}

SDLVideoContext::SDLVideoContext(std::string windowTitle, uint32_t windowWidth, uint32_t windowHeight, float windowXPos, float windowYPos)
{
#ifdef __PSV__
#define MAX_PATH 256
    /// Huge thanks to SonicMastr for his kindness help and contribution in psv homebrew.

    windowWidth  = 960;
    windowHeight = 544;

    /* Disable Back Touchpad to prevent "misclicks" */
    SDL_setenv("VITA_DISABLE_TOUCH_BACK", "1", 1);

    /* We need to use some custom hints */
    SDL_setenv("VITA_PVR_SKIP_INIT", "yeet", 1);

    PVRSRV_PSP2_APPHINT hint;
    char target_path[MAX_PATH];
    const char* default_path = "app0:module";

    /* Load Modules */
    sceKernelLoadStartModule("vs0:sys/external/libfios2.suprx", 0, NULL, 0, NULL, NULL);
    sceKernelLoadStartModule("vs0:sys/external/libc.suprx", 0, NULL, 0, NULL, NULL);
    snprintf(target_path, MAX_PATH, "%s/%s", default_path, "libgpu_es4_ext.suprx");
    sceKernelLoadStartModule(target_path, 0, NULL, 0, NULL, NULL);
    snprintf(target_path, MAX_PATH, "%s/%s", default_path, "libIMGEGL.suprx");
    sceKernelLoadStartModule(target_path, 0, NULL, 0, NULL, NULL);

    /* Set PVR Hints */
    PVRSRVInitializeAppHint(&hint);
    snprintf(hint.szGLES1, MAX_PATH, "%s/%s", default_path, "libGLESv1_CM.suprx");
    snprintf(hint.szGLES2, MAX_PATH, "%s/%s", default_path, "libGLESv2.suprx");
    snprintf(hint.szWindowSystem, MAX_PATH, "%s/%s", default_path, "libpvrPSP2_WSEGL.suprx");

    hint.ui32SwTexOpCleanupDelay = 32000; // Set to 32 milliseconds to prevent a pool of unfreed memory
    PVRSRVCreateVirtualAppHint(&hint);
#endif

#if defined(_WIN32) && !defined(__SDL3__)
    // SDL3 is aware of each screen's density by itself
    if (!SDL_GetHint(SDL_HINT_WINDOWS_DPI_AWARENESS))
    {
        SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    }
    if (!SDL_GetHint(SDL_HINT_WINDOWS_DPI_SCALING))
    {
        SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING, "1");
    }
#endif

#ifdef __SDL3__
    // Desktop environments match the window to the app's .desktop file by
    // this ID (Wayland's app_id, X11's WM_CLASS), as GLFW's hints did
    const std::string& appId = Application::getAppId();
    if (!appId.empty())
        SDL_SetHint(SDL_HINT_APP_ID, appId.c_str());
#endif

    if (!AURORE_SDL_OK(SDL_Init(SDL_INIT_VIDEO)))
    {
        Logger::error("sdl: failed to initialize");
        return;
    }

    // Create window. SDL3's windows are shown unless hidden, and drawn at
    // the screen's density when asked for.
#ifdef __SDL3__
    using WindowFlags                          = SDL_WindowFlags;
    const WindowFlags shownFlag                = 0;
    [[maybe_unused]] const WindowFlags highDpi = SDL_WINDOW_HIGH_PIXEL_DENSITY;
    const WindowFlags fullscreen               = SDL_WINDOW_FULLSCREEN;
#else
    using WindowFlags                          = Uint32;
    const WindowFlags shownFlag                = SDL_WINDOW_SHOWN;
    [[maybe_unused]] const WindowFlags highDpi = SDL_WINDOW_ALLOW_HIGHDPI;
#ifdef __WINRT__
    const WindowFlags fullscreen = SDL_WINDOW_FULLSCREEN;
#else
    const WindowFlags fullscreen = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
#endif
#ifdef __EMSCRIPTEN__
    // In a browser the page scales the canvas with CSS: the window keeps the
    // console's 1280x720, which a resizable one would follow the page out of.
    WindowFlags windowFlags = shownFlag;
#else
    WindowFlags windowFlags = SDL_WINDOW_RESIZABLE | shownFlag | highDpi;
#endif
#ifdef AURORE_USE_OPENGL
#ifdef __SWITCH__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#elif defined(__PSV__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif defined(USE_GLES2)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif defined(USE_GLES3)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif defined(USE_GL2)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 5);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 6);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 5);
#if defined(AURORE_KWIN_BLUR) && defined(__SDL3__)
    // The same for KWin's blur: a window is made with that alpha or never has it
    const bool transparent = Application::wantsWindowMaterial(WindowMaterial::BLUR);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, transparent ? 8 : 0);
    if (transparent)
    {
        windowFlags |= SDL_WINDOW_TRANSPARENT;
        // SDL asks KWin on X11 to stop compositing while the window is there, as for a game
        SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    }
#elif defined(_WIN32)
    // The window material shows where the alpha is below 1 (setWindowMaterial)
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
#else
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
#endif
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
#endif
#if defined(USE_EGL) && defined(__SDL3__)
    SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "1");
#elif defined(USE_EGL)
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
#endif
    windowFlags |= SDL_WINDOW_OPENGL;
#endif
    if (VideoContext::FULLSCREEN)
    {
        // Under SDL3, full screen on the desktop's mode unless a mode is set
        windowFlags |= fullscreen;
    }
#if defined(__SDL3__) && !defined(ANDROID) && !defined(IOS) && !defined(__EMSCRIPTEN__)
    if (VideoContext::sizeW == 0 || VideoContext::sizeH == 0)
        sdlScaleFirstWindow(windowWidth, windowHeight);
#endif
#ifdef __SDL3__
    // SDL3 leaves the system's input method to show its own window
    // (SDL_HINT_IME_IMPLEMENTED_UI unset), as this hint did
    SDL_PropertiesID windowProps = SDL_CreateProperties();
    SDL_SetStringProperty(windowProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, windowTitle.c_str());
    SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, windowWidth);
    SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, windowHeight);
    SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, windowFlags);
    // A saved position, if the window still fits on a screen there (on any
    // screen: one left of the main one has negative coordinates)
    bool placed = !std::isnan(windowXPos) && !std::isnan(windowYPos)
        && sdlOnADisplay((int)windowXPos, (int)windowYPos, (int)windowWidth, (int)windowHeight);
    SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_X_NUMBER,
        placed ? (Sint64)windowXPos : SDL_WINDOWPOS_UNDEFINED);
    SDL_SetNumberProperty(windowProps, SDL_PROP_WINDOW_CREATE_Y_NUMBER,
        placed ? (Sint64)windowYPos : SDL_WINDOWPOS_UNDEFINED);
    this->window = SDL_CreateWindowWithProperties(windowProps);
    SDL_DestroyProperties(windowProps);
#else
    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");

    if (std::isnan(windowXPos) || std::isnan(windowYPos))
    {
        this->window = SDL_CreateWindow(windowTitle.c_str(),
            SDL_WINDOWPOS_UNDEFINED,
            SDL_WINDOWPOS_UNDEFINED,
            windowWidth,
            windowHeight,
            windowFlags);
    }
    else
    {
        this->window = SDL_CreateWindow(windowTitle.c_str(),
            windowXPos > 0 ? windowXPos : SDL_WINDOWPOS_UNDEFINED,
            windowYPos > 0 ? windowYPos : SDL_WINDOWPOS_UNDEFINED,
            windowWidth,
            windowHeight,
            windowFlags);
    }
#endif

    if (!this->window)
    {
        fatal("sdl: failed to create window");
    }
#ifdef AURORE_SDL_WINDOW_ICON
    sdlSetWindowIcon(this->window);
#endif
#if defined(__SDL3__) && !defined(ANDROID) && !defined(IOS) && !defined(__EMSCRIPTEN__)
    this->displayScale = SDL_GetWindowDisplayScale(this->window);
#endif
#if defined(__SDL3__) && defined(__EMSCRIPTEN__)
    // SDL3 sizes the window like the canvas when the page sizes it with CSS:
    // back to the console's size, which the page then scales
    SDL_SetWindowSize(this->window, (int)windowWidth, (int)windowHeight);
#endif
#ifdef AURORE_USE_OPENGL
    // Configure window
    SDL_GLContext context = SDL_GL_CreateContext(window);
    SDL_GL_MakeCurrent(window, context);
#endif
    SDL_AddEventWatch(sdlWindowEventWatcher, window);
#ifdef AURORE_USE_OPENGL
#if !defined(__PSV__) && !defined(PS4)
    if (!loadGL((GLADloadfunc)SDL_GL_GetProcAddress, "sdl"))
        fatal("sdl: the OpenGL context cannot be used (see the log)");
#endif

    Logger::info("sdl: GL Vendor: {}", (const char*)glGetString(GL_VENDOR));
    Logger::info("sdl: GL Renderer: {}", (const char*)glGetString(GL_RENDERER));
    Logger::info("sdl: GL Version: {}", (const char*)glGetString(GL_VERSION));

    // Initialize nanovg
#ifdef __PSV__
    this->nvgContext = nvgCreateGLES2(0);
#elif PS4
    // Same as GLES2, but with pre-compiled shaders, so the flags must be "NVG_STENCIL_STROKES | NVG_ANTIALIAS" now
    this->nvgContext = nvgCreateGLES2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif USE_GLES2
    this->nvgContext = nvgCreateGLES2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif USE_GLES3
    this->nvgContext = nvgCreateGLES3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif USE_GL2
    this->nvgContext = nvgCreateGL2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#else
    this->nvgContext = nvgCreateGL3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#endif
#elif defined(AURORE_USE_SDLGPU)
    SDLGPU_CONTEXT   = std::make_unique<SDLGPUContext>(this->window);
    this->nvgContext = SDLGPU_CONTEXT->getNVGContext();
#endif
    if (!this->nvgContext)
    {
        aurore::fatal("sdl: unable to init nanovg");
    }

    setSwapInterval(VideoContext::swapInterval);

    // Setup window state
    int width, height;
    SDL_GetWindowSize(window, &width, &height);

    int fWidth, fHeight;
#ifdef AURORE_USE_OPENGL
    sdlDrawableSize(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    Application::setWindowSize(fWidth, fHeight);
    glViewport(0, 0, fWidth, fHeight);
#elif defined(AURORE_USE_SDLGPU)
    sdlDrawableSize(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    Application::setWindowSize(fWidth, fHeight);
    SDLGPU_CONTEXT->resize(fWidth, fHeight);
#endif

    int xPos, yPos;
    SDL_GetWindowPosition(window, &xPos, &yPos);
    Application::setWindowPosition(xPos, yPos);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::sizeW = width;
        VideoContext::sizeH = height;
        VideoContext::posX  = (float)xPos;
        VideoContext::posY  = (float)yPos;
    }
}

void SDLVideoContext::beginFrame()
{
#if defined(AURORE_USE_SDLGPU)
    SDLGPU_CONTEXT->beginFrame();
#endif
}

void SDLVideoContext::endFrame()
{
#ifdef AURORE_USE_OPENGL
    SDL_GL_SwapWindow(this->window);
#elif defined(AURORE_USE_SDLGPU)
    SDLGPU_CONTEXT->endFrame();
#endif
}

void SDLVideoContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
#ifdef AURORE_USE_OPENGL
    SDL_GL_SetSwapInterval(interval);
#elif defined(AURORE_USE_SDLGPU)
    SDLGPU_CONTEXT->setSwapInterval(interval);
#endif
}

void SDLVideoContext::clear(NVGcolor color)
{
#ifdef AURORE_USE_OPENGL
    glClearColor(
        color.r,
        color.g,
        color.b,
        color.a);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
#elif defined(AURORE_USE_SDLGPU)
    SDLGPU_CONTEXT->clear(color);
#endif
}

void SDLVideoContext::resetState()
{
#ifdef AURORE_USE_OPENGL
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
#endif
}

bool SDLVideoContext::setWindowMaterial(WindowMaterial material, bool dark)
{
    // Not with SDL_GPU: its Direct3D 12 swapchain has no alpha
#if defined(_WIN32) && !defined(__WINRT__) && defined(AURORE_USE_OPENGL)
    if (!this->window)
        return false;
#ifdef __SDL3__
    void* handle = SDL_GetPointerProperty(SDL_GetWindowProperties(this->window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
#else
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    void* handle = SDL_GetWindowWMInfo(this->window, &info) ? info.info.win.window : nullptr;
#endif
    return setWin32WindowMaterial(handle, material, dark);
#elif defined(AURORE_KWIN_BLUR) && defined(__SDL3__) && defined(AURORE_USE_OPENGL)
    if (!this->window || (material != WindowMaterial::NONE && material != WindowMaterial::BLUR))
        return false;
    const bool wanted = material == WindowMaterial::BLUR;
    if (wanted && !(SDL_GetWindowFlags(this->window) & SDL_WINDOW_TRANSPARENT))
    {
        Logger::debug("Window material: this window was made without alpha, blur is for the next start");
        return false;
    }
    const SDL_PropertiesID properties = SDL_GetWindowProperties(this->window);
    LinuxWindow handles;
    handles.x11Display     = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
    handles.x11Window      = (unsigned long)SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    handles.waylandDisplay = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
    handles.waylandSurface = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
    if (!this->blur)
        this->blur = std::make_unique<KwinBlur>();
    return this->blur->set(handles, wanted);
#else
    return false;
#endif
}

double SDLVideoContext::getScaleFactor()
{
    return scaleFactor;
}

bool SDLVideoContext::readPixels(std::vector<unsigned char>* rgba, int* width, int* height)
{
#ifdef AURORE_USE_OPENGL
    *width  = (int)Application::framebufferWidth;
    *height = (int)Application::framebufferHeight;
    return glReadPixelsTopDown(*width, *height, rgba);
#elif defined(AURORE_USE_SDLGPU)
    // Top row first already
    return SDLGPU_CONTEXT->readPixels(rgba, width, height);
#else
    return false;
#endif
}

SDLVideoContext::~SDLVideoContext()
{
    try
    {
        if (this->nvgContext)
        {
#ifdef AURORE_USE_OPENGL
#ifdef USE_GLES2
            nvgDeleteGLES2(this->nvgContext);
#elif USE_GLES3
            nvgDeleteGLES3(this->nvgContext);
#elif USE_GL2
            nvgDeleteGL2(this->nvgContext);
#else
            nvgDeleteGL3(this->nvgContext);
#endif
#endif
        }
#ifdef AURORE_USE_SDLGPU
        // nanovg's renderer with it
        SDLGPU_CONTEXT = nullptr;
#endif
    }
    catch (...)
    {
        Logger::error("Cannot delete nvg Context");
    }
#if defined(AURORE_KWIN_BLUR) && defined(__SDL3__)
    this->blur.reset(); // before the window and its connection
#endif
    SDL_DestroyWindow(this->window);
    SDL_Quit();
}

NVGcontext* SDLVideoContext::getNVGContext()
{
    return this->nvgContext;
}

SDL_Window* SDLVideoContext::getSDLWindow()
{
    return this->window;
}

void SDLVideoContext::displayScaleChanged()
{
#if defined(__SDL3__) && !defined(ANDROID) && !defined(IOS) && !defined(__EMSCRIPTEN__)
    // Moved to a screen of another density (Windows), or the density
    // changed (X11's Xft.dpi): where windows are sized in pixels, the same
    // size in points, kept within that screen's free area. Not when it fills
    // the screen, which the system sizes.
    float previous     = this->displayScale;
    float scale        = SDL_GetWindowDisplayScale(this->window);
    this->displayScale = scale;
    if (previous <= 0.0f || scale <= 0.0f || scale == previous || !sdlSizesInPixels())
        return;
    if (SDL_GetWindowFlags(this->window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED))
        return;
    int width = 0, height = 0;
    SDL_GetWindowSize(this->window, &width, &height);
    float ratio = scale / previous;
    SDL_Rect usable;
    bool bounded = SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(this->window), &usable) && usable.w > 0
        && usable.h > 0;
    if (bounded && ratio > 1.0f)
        ratio = (std::max)(1.0f, (std::min)(ratio, (std::min)(usable.w * 0.9f / width, usable.h * 0.9f / height)));
    Logger::info("sdl: the screen's density went from x{} to x{}", previous, scale);
    width  = (int)std::lround(width * ratio);
    height = (int)std::lround(height * ratio);
    SDL_SetWindowSize(this->window, width, height);
    // Grown past the screen's edge: back inside it
    int x = 0, y = 0;
    if (bounded && SDL_GetWindowPosition(this->window, &x, &y))
    {
        int inX = (std::max)(usable.x, (std::min)(x, usable.x + usable.w - width));
        int inY = (std::max)(usable.y, (std::min)(y, usable.y + usable.h - height));
        if (inX != x || inY != y)
            SDL_SetWindowPosition(this->window, inX, inY);
    }
#endif
}

void SDLVideoContext::fullScreen(bool fs)
{
#ifdef __SDL3__
    // On the desktop's mode: no mode was set with SDL_SetWindowFullscreenMode
    SDL_SetWindowFullscreen(this->window, fs);
#else
#ifdef __WINRT__
    // win32 会很模糊，而且点击事件貌似也错位了，只给 winrt 使用。
    static unsigned int flag = SDL_WINDOW_FULLSCREEN;
#else
    static unsigned int flag = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    SDL_SetWindowFullscreen(this->window, fs ? flag : 0);
#endif
}

} // namespace aurore
