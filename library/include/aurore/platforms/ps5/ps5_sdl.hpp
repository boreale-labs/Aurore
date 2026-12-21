// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// The PS5 as an SDL3 title (AURORE_PLATFORM=PS5, AURORE_WINDOW=SDL3,
// AURORE_GRAPHICS=SDLGPU), the prototype beside the EGL one: SDL's dummy video
// driver, patched by SDL-PS5 so SDL_GPU draws on the console's Vulkan. What
// the SDL platform cannot know about the console is here (lib/platforms/ps5/sdl).
// It has never run on a console: the build is checked by compiling, in the CI
// (docs/platforms.md).

#pragma once

namespace aurore::ps5sdl
{

/// Before SDL starts: the dummy video and audio drivers, which the patched SDL
/// makes useful (hints: SDL keeps its own copy of the environment, a setenv is
/// ignored).
void prepare();

/// After SDL's events are up: the virtual gamepad that scePad feeds, and its thread.
void start();

/// Leaves through the system, after the app saved. Does not return. Tearing
/// Vulkan down in destructors faults inside RADV, so the platform calls this
/// before they run.
[[noreturn]] void quit(int code);

} // namespace aurore::ps5sdl
