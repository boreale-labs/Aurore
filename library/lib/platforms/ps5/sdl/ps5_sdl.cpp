// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <SDL3/SDL.h>

#include <aurore/core/logger.hpp>
#include <aurore/platforms/ps5/ps5_sdl.hpp>

// SDL-PS5's glue (sdl_io.cpp), built into the library with the hooks' prefix
// (ps5/cmake/sdl-ps5.cmake)
extern "C"
{
    void sdlps5_input_start(void);
    void sdlps5_quit(int code);
}

namespace aurore::ps5sdl
{

void prepare()
{
    // The console has no window system and no sound server: SDL's dummy drivers
    // are the ones the patch fills in (Vulkan surface, display mode, audio blocks)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    // What a first run on a console should tell: SDL's own warnings and the
    // reason SDL_GPU refuses or takes the GPU (the glue prints the rest to stderr)
    if (!SDL_GetHint(SDL_HINT_LOGGING))
        SDL_SetHint(SDL_HINT_LOGGING, "*=info,gpu=debug,video=debug");
    Logger::info("ps5: SDL3 with the dummy video and audio drivers (SDL-PS5)");
}

void start()
{
    sdlps5_input_start();
}

[[noreturn]] void quit(int code)
{
    Logger::info("ps5: leaving through the system ({})", code);
    sdlps5_quit(code);
    // sdlps5_quit does not return (it ends with _exit)
    __builtin_unreachable();
}

} // namespace aurore::ps5sdl
