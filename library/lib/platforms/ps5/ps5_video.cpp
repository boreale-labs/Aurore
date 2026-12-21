// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <glad/gl.h>
#include <nanovg.h>

// NANOVG_GL3, with NVG_PS5 (two-level mips for plain textures, set by the
// library's CMake for this platform)
#define NANOVG_GL3_IMPLEMENTATION
#include <nanovg_gl.h>

#include <aurore/core/application.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/platforms/driver/gl_loader.hpp>
#include <aurore/platforms/driver/gl_read_pixels.hpp>
#include <aurore/platforms/ps5/ps5_video.hpp>

namespace aurore
{

namespace
{
    const char* eglErrorName(EGLint error)
    {
        switch (error)
        {
            case EGL_SUCCESS:
                return "EGL_SUCCESS";
            case EGL_NOT_INITIALIZED:
                return "EGL_NOT_INITIALIZED";
            case EGL_BAD_ACCESS:
                return "EGL_BAD_ACCESS";
            case EGL_BAD_ALLOC:
                return "EGL_BAD_ALLOC";
            case EGL_BAD_ATTRIBUTE:
                return "EGL_BAD_ATTRIBUTE";
            case EGL_BAD_CONFIG:
                return "EGL_BAD_CONFIG";
            case EGL_BAD_CONTEXT:
                return "EGL_BAD_CONTEXT";
            case EGL_BAD_DISPLAY:
                return "EGL_BAD_DISPLAY";
            case EGL_BAD_MATCH:
                return "EGL_BAD_MATCH";
            case EGL_BAD_NATIVE_WINDOW:
                return "EGL_BAD_NATIVE_WINDOW";
            case EGL_BAD_PARAMETER:
                return "EGL_BAD_PARAMETER";
            case EGL_BAD_SURFACE:
                return "EGL_BAD_SURFACE";
            default:
                return "an unknown EGL error";
        }
    }

    // Logs the failed EGL call and its error, and returns false
    bool eglFailed(const char* what)
    {
        EGLint error = eglGetError();
        Logger::error("ps5: {} failed: {} ({:#x})", what, eglErrorName(error), static_cast<unsigned>(error));
        return false;
    }
} // namespace

Ps5VideoContext::Ps5VideoContext()
{
    if (!this->createContext())
    {
        this->destroyContext();
        return;
    }

    // nanovg's GL3 renderer: stencil strokes and antialiasing, as on the
    // desktop (the Switch's GL path has the same flags)
    this->nvgContext = nvgCreateGL3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
    if (!this->nvgContext)
    {
        Logger::error("ps5: nanovg could not be created");
        this->destroyContext();
        return;
    }

    Ps5VideoContext::setSwapInterval(VideoContext::swapInterval);
    glViewport(0, 0, this->width, this->height);
    Application::setWindowSize(this->width, this->height);
    Logger::info("ps5: {}x{} window surface", this->width, this->height);
}

bool Ps5VideoContext::createContext()
{
    // The display ps5-opengl gives (1080p at 60 Hz until the app asks for
    // another mode, which has to come before eglInitialize)
    this->display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (this->display == EGL_NO_DISPLAY)
        return eglFailed("eglGetDisplay");

    EGLint major = 0, minor = 0;
    if (!eglInitialize(this->display, &major, &minor))
        return eglFailed("eglInitialize");
    Logger::info("ps5: EGL {}.{}", major, minor);

    // Desktop OpenGL: ps5-opengl is a Mesa OpenGL 4.6 Core, not an ES driver
    if (!eglBindAPI(EGL_OPENGL_API))
        return eglFailed("eglBindAPI");

    // 8 bits a channel and a stencil, which nanovg's strokes and fills use
    const EGLint configAttributes[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE
    };
    EGLConfig config   = nullptr;
    EGLint configCount = 0;
    if (!eglChooseConfig(this->display, configAttributes, &config, 1, &configCount) || configCount < 1)
        return eglFailed("eglChooseConfig");

    // The console's screen is the window: no native window to give
    this->surface = eglCreateWindowSurface(this->display, config, 0, nullptr);
    if (this->surface == EGL_NO_SURFACE)
        return eglFailed("eglCreateWindowSurface");

    const EGLint contextAttributes[] = {
        EGL_CONTEXT_MAJOR_VERSION, 4,
        EGL_CONTEXT_MINOR_VERSION, 6,
        EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
        EGL_NONE
    };
    this->context = eglCreateContext(this->display, config, EGL_NO_CONTEXT, contextAttributes);
    if (this->context == EGL_NO_CONTEXT)
        return eglFailed("eglCreateContext (OpenGL 4.6 Core)");

    if (!eglMakeCurrent(this->display, this->surface, this->surface, this->context))
        return eglFailed("eglMakeCurrent");

    EGLint w = 0, h = 0;
    eglQuerySurface(this->display, this->surface, EGL_WIDTH, &w);
    eglQuerySurface(this->display, this->surface, EGL_HEIGHT, &h);
    this->width  = w > 0 ? w : 1920;
    this->height = h > 0 ? h : 1080;

    if (!loadGL(reinterpret_cast<GLADloadfunc>(eglGetProcAddress), "ps5"))
        return false;
    Logger::info("ps5: GL Vendor: {}", reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    Logger::info("ps5: GL Renderer: {}", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    Logger::info("ps5: GL Version: {}", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    return true;
}

void Ps5VideoContext::destroyContext()
{
    if (this->display == EGL_NO_DISPLAY)
        return;
    eglMakeCurrent(this->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (this->context != EGL_NO_CONTEXT)
        eglDestroyContext(this->display, this->context);
    if (this->surface != EGL_NO_SURFACE)
        eglDestroySurface(this->display, this->surface);
    eglTerminate(this->display);
    this->context = EGL_NO_CONTEXT;
    this->surface = EGL_NO_SURFACE;
    this->display = EGL_NO_DISPLAY;
}

Ps5VideoContext::~Ps5VideoContext()
{
    if (this->nvgContext)
        nvgDeleteGL3(this->nvgContext);
    this->nvgContext = nullptr;
    this->destroyContext();
}

void Ps5VideoContext::clear(NVGcolor color)
{
    glClearColor(color.r, color.g, color.b, color.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void Ps5VideoContext::endFrame()
{
    if (!eglSwapBuffers(this->display, this->surface))
        eglFailed("eglSwapBuffers");
}

void Ps5VideoContext::resetState()
{
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
}

void Ps5VideoContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
    if (this->display != EGL_NO_DISPLAY && !eglSwapInterval(this->display, interval))
        Logger::warning("ps5: eglSwapInterval({}) refused ({})", interval, eglErrorName(eglGetError()));
}

bool Ps5VideoContext::readPixels(std::vector<unsigned char>* rgba, int* width, int* height)
{
    *width  = this->width;
    *height = this->height;
    return glReadPixelsTopDown(*width, *height, rgba);
}

} // namespace aurore
