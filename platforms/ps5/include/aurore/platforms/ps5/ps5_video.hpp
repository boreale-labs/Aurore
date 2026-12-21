// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The PS5's video context: an EGL window surface of ps5-opengl (OpenGL 4.6
// Core, Mesa on the console's GPU, 1080p by default) and nanovg's GL3 renderer,
// with no window library in between (docs/platforms.md).

#pragma once

#include <EGL/egl.h>

#include <aurore/core/video.hpp>

namespace aurore
{

class Ps5VideoContext : public VideoContext
{
  public:
    Ps5VideoContext();
    ~Ps5VideoContext() override;

    void clear(NVGcolor color) override;
    void beginFrame() override { }
    void endFrame() override;
    void resetState() override;
    double getScaleFactor() override { return 1.0; }
    NVGcontext* getNVGContext() override { return this->nvgContext; }
    void setSwapInterval(int interval) override;
    bool readPixels(std::vector<unsigned char>* rgba, int* width, int* height) override;

    /// False when EGL or nanovg could not start (the reason is in the log)
    bool isReady() const { return this->nvgContext != nullptr; }

  private:
    bool createContext();
    void destroyContext();

    EGLDisplay display     = EGL_NO_DISPLAY;
    EGLSurface surface     = EGL_NO_SURFACE;
    EGLContext context     = EGL_NO_CONTEXT;
    NVGcontext* nvgContext = nullptr;
    int width              = 0;
    int height             = 0;
};

} // namespace aurore
