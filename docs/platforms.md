# Platforms

How to build Aurore's demo, and an app on Aurore, for each platform. The configure and build commands are those the CI runs (`.github/workflows/ci-*.yml`, one file per family, where the toolchains are pinned; `site.yml` for a browser, with the web tools' versions in `tools/versions.env`); its artifacts are the demo built for each platform. Getting the toolchains themselves is each SDK's business: the links say where.

An app builds the same way as the demo: its `CMakeLists.txt` includes `library/aurore/library/cmake/commonOption.cmake` and `toolchain.cmake` before `project()`, then `add_subdirectory(library/aurore/library)` and links `Aurore::aurore` (see the [README](../README.md#use-it-in-your-project) and [`examples/template/`](../examples/template/README.md)). The platform is chosen with `-DAURORE_PLATFORM=…`, and the packaging (an `.nro`, a `.vpk`, a `.pkg`, an app bundle) is the app's own: the demo's `CMakeLists.txt` has each one, to copy. [porting.md](porting.md) has what an app's code should mind on each.

| Platform | `AURORE_PLATFORM` | Window and input (`AURORE_WINDOW`) | Drawing (`AURORE_GRAPHICS`) | Resources |
| --- | --- | --- | --- | --- |
| Linux, macOS, Windows | `DESKTOP` | SDL3 (default), GLFW or SDL2 | OpenGL 3.2; or `GL2`, `GLES2`, `GLES3`; SDL_GPU, a prototype: Direct3D 12, Metal or Vulkan (`SDLGPU`) | files next to the program, or built in (`AURORE_LIBROMFS`) |
| Nintendo Switch | `SWITCH` | GLFW (default) or SDL2 | deko3d (`DEKO3D`) or OpenGL 4.3 | romfs, in the `.nro` |
| Nintendo Switch 2 (beta) | `SWITCH2` | GLFW or SDL2, as the Switch | drako3d (`DEKO3D`) | romfs, in the `.nro` |
| PS Vita | `PSV` | SDL2, or the system's | GXM (`GXM`) or OpenGL ES 2 | in the `.vpk` |
| PS4 | `PS4` | SDL2 | OpenGL ES 2 | in the `.pkg` |
| New 3DS, New 3DS XL, New 2DS XL (demo and test card) | `3DS` | libctru's | citro3d | `romfs:/` |
| Android | `ANDROID` | SDL3 (default) or SDL2 | OpenGL ES 2 (or `GLES3`) | built in (libromfs, forced) |
| iOS, tvOS | `IOS`, `TVOS` | SDL3 (default) or SDL2 | OpenGL ES 3 (or `GLES2`) | built in (libromfs, forced) |
| LG webOS TV | `WEBOS` | SDL2 | OpenGL ES 2 (or `GLES3`) | built in (libromfs, forced) |
| Browser | Emscripten (`emcmake`) | SDL3 (default) or SDL2 | OpenGL ES 3 (WebGL 2) | packaged with the page |

Every build needs CMake 3.20 or later (3.24 on macOS, iOS and tvOS with SDL2 or SDL3 built from the submodule) and a C++23 compiler, for Aurore and for the projects that link it. Clone with the submodules (`git clone --recursive`, or `git submodule update --init --recursive`).

SDL3 is the window and input everywhere it runs: the desktop, a browser, Android, iOS and tvOS. It is the submodule `library/lib/extern/SDL3` (3.4.22), the system's with `USE_SYSTEM_SDL3=ON` (`find_package(SDL3)`), a download with `AURORE_FETCH_DEPS`, Emscripten's port in a browser. On the desktop it gives what GLFW gave: the app's ID for the taskbar (`Application::setAppId`), the window's icon (`icon/icon.png`), a saved position kept only while it is on a screen, the app's controller mappings (`gamepad/gamecontrollerdb.txt`), the battery on every system SDL reads it on (`SDL_GetPowerInfo`, Linux's too; iOS keeps its own reading), and the system's light or dark theme on every system, Linux's desktop portal too, followed while the app runs until it picks one (`Platform::setThemeVariant`; `Platform::followSystemTheme` goes back to it) or `AURORE_THEME` gives it. Windows and X11 size windows in pixels: a first window, before any size is saved, is opened at the main screen's density (1280x720 is 2560x1440 at 200 %), and a window keeps its size in points when the density changes under it (moved to another screen on Windows, `Xft.dpi` changed on X11), each time within the screen's free area. Under SDL3 as under SDL2, a controller's face buttons are read by their label: A is the button marked A, on a Nintendo controller as on an Xbox one (SDL3 itself numbers them by place). An app's code that means either SDL tests `__SDL__`, defined under both; `__SDL2__` or `__SDL3__` for one only.

SDL2 stays for the consoles, which have no SDL3: devkitPro has none for the Switch, nor PacBrew for the PS4, and the Vita's OpenGL ES build would need an SDL3 built with PVR_PSP2 in its Docker image (`AURORE_WINDOW=SDL3` stops the configuration there). Elsewhere it is an option, `-DAURORE_WINDOW=SDL2` (`-PauroreSdl=2` on Android). SDL2 is the submodule `library/lib/extern/SDL` (2.32.10) on the desktop, Android, iOS and tvOS, and on the Vita without `USE_SYSTEM_SDL2`. Elsewhere it is the toolchain's: devkitPro's `switch-sdl2` on the Switch, PacBrew's SDL 2.0.18 on the PS4, Emscripten's port in a browser, and the SDL in the Docker image of the Vita's OpenGL ES build (2.32.10 with `platforms/psv/scripts/sdl2/ime.patch`). Aurore's SDL code builds with all of them.

## Linux

On Debian or Ubuntu:

```sh
sudo apt install build-essential cmake ninja-build git libdbus-1-dev libxkbcommon-dev \
  libwayland-dev wayland-protocols xorg-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=DESKTOP -DAURORE_LIBROMFS=ON
cmake --build build
./build/aurore_demo
```

`-DAURORE_WINDOW=GLFW` builds with GLFW instead of SDL3, `-DAURORE_WINDOW=SDL2` with SDL2; `-DAURORE_GRAPHICS=GL2`, `-DAURORE_GRAPHICS=GLES2` or `-DAURORE_GRAPHICS=GLES3` another OpenGL. Without `AURORE_LIBROMFS`, the `resources/` folder is copied next to the program at each build. The presets do the same in fewer words: `cmake --preset desktop-sdl3` (or `desktop-glfw`, `desktop-sdl` for SDL2), then `cmake --build --preset desktop-sdl3`.

The tests need EGL and Mesa as well (`libegl-dev libegl1 libegl-mesa0 libgl1-mesa-dri`), then `-DAURORE_BUILD_TESTS=ON` and `ctest --test-dir build` ([testing.md](testing.md)).

## macOS

With Xcode's command-line tools and CMake (Homebrew's, for instance):

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=DESKTOP -DBUNDLE_MACOS_APP=ON
make -C build -j$(sysctl -n hw.ncpu)
open build/aurore_demo.app
```

The build is for Apple silicon and runs from macOS 27, which needs Xcode 27; `-DCMAKE_OSX_DEPLOYMENT_TARGET` and `-DCMAKE_OSX_ARCHITECTURES` change both, down to what the C++23 code compiles for. `-DBUNDLE_MACOS_APP=ON` makes an `.app` with the resources inside; without it, a plain program with `resources/` next to it. `-DAURORE_WINDOW=GLFW` builds with GLFW, `-DAURORE_WINDOW=SDL2` with SDL2.

## Windows

With [MSYS2](https://www.msys2.org/), in its *UCRT64* shell, which the CI uses:

```sh
pacman -S --needed git mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-cc
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=DESKTOP \
  -DAURORE_WIN32_TERMINAL=OFF -DAURORE_LIBROMFS=ON -DZLIB_USE_STATIC_LIBS=ON
cmake --build build
./build/aurore_demo.exe
```

`-DAURORE_GRAPHICS=SDLGPU` draws with Direct3D 12 instead of OpenGL ([below](#sdl_gpu-on-the-desktop-prototype); Direct3D 11 is gone). `-DAURORE_WIN32_TERMINAL=OFF` makes a program without a console window (`ON` keeps one, for the logs). The demo links the C and C++ runtimes statically (`-static` in its `CMakeLists.txt`): it runs without MSYS2's DLLs. `library/cmake/MinGWCross.cmake` is a toolchain file for building it from Linux with MinGW-w64 (not built by CI).

## Nintendo Switch

With [devkitPro](https://devkitpro.org/wiki/Getting_Started): the `switch-dev` group, and for the OpenGL build `switch-glfw`, `switch-mesa` and `switch-glm` (or `switch-sdl2` with `-DAURORE_WINDOW=SDL2`). The CI uses the `devkitpro/devkita64` image (devkitA64 r29.2, GCC 15.2). Its `switch (gcc 16)` job builds the demo with devkitA64 r31 (GCC 16.2), which devkitPro published as packages but not yet as an image: [`platforms/switch/scripts/Dockerfile`](../platforms/switch/scripts/Dockerfile) installs them over the pinned image (`docker build -t aurore-devkita64-r30 platforms/switch/scripts`). Not required until a build has run on a console.

```sh
export DEVKITPRO=/opt/devkitpro
cmake -B build_switch -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=SWITCH -DAURORE_GRAPHICS=DEKO3D
make -C build_switch aurore_demo.nro -j$(nproc)
```

`build_switch/aurore_demo.nro` goes to `/switch/` on the SD card, or straight to a console with `nxlink -s build_switch/aurore_demo.nro` (its logs come back to the terminal). Without `-DAURORE_GRAPHICS=DEKO3D`, the OpenGL driver. The presets `switch-deko3d` and `switch-gl` do the same. The `.nro` target of the demo's `CMakeLists.txt` shows how the resources go into its romfs, and why the text and button fonts are left out of it: the system's shared fonts take their place ([fonts.md](fonts.md)).

`-DAURORE_DEKO3D_DEBUG=ON` links deko3d's debug library (`libdeko3dd`) instead: every call is checked, and when the console would abort with `2359-xxxx` (a deko3d error), the reason goes to stderr and onto the screen first; a queue in error state also says why (a GPU page fault and its address, a method error, a timeout). An app that has no terminal sends stderr to a file (`freopen`). For a diagnostic build only: it is slower.

With the deko3d driver, nanovg's shaders are built into the library from `library/lib/extern/nanovg/shaders/deko3d/prebuilt/`: `uam` does not always give the same bytes for the same GLSL, so an app built twice from one commit would not be byte for byte the same. Each `.dksh` there is kept with the hash of the `.glsl` it came from; the build uses it while they match, and compiles with `uam` (with a warning) when they do not. After changing a shader, `python3 tools/dksh.py --update` with devkitPro's `uam` compiles them again, and `python3 tools/dksh.py` (run by CI) checks them.

**Services that do not start**: `userAppInit` (`switch_wrapper.c`) starts romfs, `pl`, `setsys`, `set`, `psm`, `nifm` and `lbl`, and records each one that answers with an error in `aurore::ServiceFailures` instead of ignoring it. On the first frame, `Application::showServiceFailures()` shows one dialog with each service and the error code the console shows for it (`2168-0001`, from `ServiceFailures::codeText`), then logs each failure at `Error`. When none is needed the dialog offers **Continue** and **Exit** (the app goes on with what it has: no battery level, the light theme); romfs and `pl` (the system font) are needed, and then **Exit** is the only button. A firmware newer than the library knows, or a Switch 2, is where this shows up first. An app adds a line of help for a known result with `ServiceFailures::setHintProvider` (a table of results, like boreale-kit's error hints), and one that handles a failure itself reads `ServiceFailures::list()` before the first frame and `clear()`s what it handled. The dialog's four texts are in `resources/i18n/<language>/hints.json` (`service_failed`, `service_failed_critical`, `service_failed_optional`, `continue`). The same code runs on any platform that calls `ServiceFailures::report`.

## Nintendo Switch 2 (beta)

The Switch's code, built for the Switch 2 with the homebrew toolchain of [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) (libounce, a fork of libnx, on top of devkitPro) and drawn with [drako3d](https://github.com/ouncebrew/drako3d), which is deko3d's API on the Switch 2's GPU: the renderer is the Switch's, rebuilt, and an app's code is the same as on a Switch (`PLATFORM_SWITCH` is on too; `PLATFORM_SWITCH2` and `__SWITCH2__` tell them apart).

**Beta** means this: the demo **builds** for the Switch 2 (checked on 2026-11-30 in a container with ounce-devkit, drako3d 0.5.0 and uam2 built from source: a 6 MB `.nro` linked to drako3d and libounce, its three shaders compiled by `uam2`), but **it has never been run on a Switch 2**. The CI's `switch2 (drako3d)` job builds it on every change (compile only, not required, like the other betas; on a pull request when it touches `switch2/` or the Switch code, always on main and at night) and keeps the `.nro`, checking that its shaders came from `uam2`. Expect to fix the first run on a console. It needs a Switch 2 running kaiHEN, which is its own project and not endorsed here, and the tools below are one small team's work in progress (drako3d 0.5.0 is "wip"). What is known to differ, and handled: the system clock's tick rate (31.25 MHz), movement that depends on time (a held button moving a slider or a list, the speed of a flick) measured in real time with `Application::getFrameTime()` instead of the averaged FPS, so uneven frames do not change it (not run on a console either), the touch screen's coordinates (always 1280x720), the shaders (Ampere's, compiled by `uam2`, never the prebuilt Maxwell ones). The Joy-Con 2's mouse mode is available but off by default (`SwitchInputManager::setJoyConMouseEnabled(true)`, through libounce's `PadPointer`; untested on a console). What is not handled yet: the C button (it goes through a raw `hid:sys` command that libounce does not wrap, and what it returns is unknown until a console can be used) and a 4K output when docked.

```sh
export DEVKITPRO=/opt/devkitpro
. $DEVKITPRO/switch2vars.sh
aarch64-none-elf-cmake -B build_switch2 -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=SWITCH2 -DAURORE_GRAPHICS=DEKO3D
cmake --build build_switch2 --target aurore_demo.nro -j$(nproc)
```

The CI does all of the following in one image, [`platforms/switch2/scripts/Dockerfile`](../platforms/switch2/scripts/Dockerfile) (`docker build -t ounce-devkit-drako3d platforms/switch2/scripts`): devkitPro's `devkita64`, ounce-devkit's packages, then drakotools, drako3d 0.5.1, libkaihen from kaiHEN 1.0.0 (patched so that a plugin built with it also starts under a newer HEN, which hands it one more handle) and uam2 at pinned commits. The `toolchain-images` workflow publishes it (and the Switch GCC 16 image) to GitHub's container registry whenever a recipe changes on `main`, tagged by the hash of the recipe: the CI pulls it instead of syncing with pkg.devkitpro.org, which answers 403 to CI runners, and builds it only when there is none; the other repositories that build for the Switch 2 pin it by digest; `switch2-upstream` (weekly) opens an issue when drakotools, drako3d or uam2 moved past their pins. By hand, what to install first: ounce-devkit's own packages (`libounce`, `ouncevk`, `libkaihen`, from its pacman repository, or its Docker image) are **not enough**: drako3d and uam2 are not in that repository (as of 2026-11-30) and are built from their sources.

- [drakotools](https://github.com/ouncebrew/drakotools) (`drakodef` and `drakomme`, meson, bison and flex) on the `PATH`, then drako3d: `make` and `make install` in a checkout, with `DEVKITPRO` set. It installs into `$DEVKITPRO/libounce`.
- [uam2](https://github.com/ouncebrew/uam2), a host tool: meson 1.7 or later, ninja, Rust (a current `rustc`, `bindgen` and `cbindgen`: Debian 12's are too old), Python with mako, SPIRV-Tools and the other libraries its README lists; `meson setup build && ninja -C build` fetches Mesa 26.3.0 and gives `build/source/uam2`, to copy to `$DEVKITPRO/tools/bin` (where the build looks for it). The first build compiles Mesa's shader compiler and takes a few minutes.

`AURORE_GRAPHICS=DEKO3D` is required: drako3d is the only renderer tried on a Switch 2, and a Maxwell `.dksh` must never be loaded on it. The preset `switch2-drako3d` does the same. `-DAURORE_DEKO3D_DEBUG=ON` links `libdrako3dd`. In a Docker build, the container does not trust the session's proxy: copy its CA into the image (`/opt/devkitpro/pacman/etc/ssl/certs/cacert.pem` for devkitPro's pacman) and build with `--network host`.

## PS Vita

With the [VitaSDK](https://vitasdk.org/) (`VITASDK` set in the environment). The CI builds in its Docker images:

```sh
# GXM, the Vita's own graphics API
docker run --rm -v $(pwd):/src/ vitasdk/vitasdk sh -c \
  "cd /src && cmake -B build -DAURORE_PLATFORM=PSV -DCMAKE_BUILD_TYPE=Release -DAURORE_GRAPHICS=GXM && cmake --build build"

# OpenGL ES 2 through SDL2 and PVR_PSP2, in an image built from platforms/psv/scripts/
docker build -t aurore-vita-gles2 platforms/psv/scripts
docker run --rm -v $(pwd):/src/ aurore-vita-gles2 \
  "cmake -B build -G Ninja -DAURORE_PLATFORM=PSV -DUSE_SYSTEM_SDL2=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build"
```

The result is `build/aurore_demo.vpk`, installed with VitaShell. The OpenGL ES build packs what is in `platforms/psv/module/` (empty in the repository: the image copies the PVR_PSP2 `.suprx` modules there, `platforms/psv/scripts/Dockerfile` shows where they come from); `-DAURORE_VITA_SHARK=ON` (GXM) compiles the shaders at run time with SceShaccCg. `platforms/psv/sce_sys/` holds the LiveArea's pictures. `-DAURORE_SIMPLE_HIGHLIGHT=ON` draws a plainer focus highlight, lighter for the Vita. Linking `Aurore::aurore` keeps 16 KiB between the text and data segments (`--defsym=__sce_headroom=0x4000`, read by VitaSDK 2026.08's linker script): `vita-elf-create` writes the module's SCE data there, and fails ("segment 1 overlaps") when the text ends just before the 64 KiB boundary the data starts at.

## PS4

With the [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) toolchain (`OPENORBIS` set), as [PacBrew](https://github.com/PacBrew/ps4-openorbis) packages it, with its `add_self` and packaging (Linux only). PacBrew's clang and libc++ are LLVM 12's: the image built from `platforms/ps4/scripts/Dockerfile` replaces them with LLVM 23's clang and the runtimes built from its sources (libc++, libc++abi, libunwind, compiler-rt's builtins), with `libcxx-ps4.patch` for OpenOrbis' musl, so the PS4 has C++23 and its library:

```sh
docker build -t aurore-ps4 platforms/ps4/scripts
docker run --rm -v $(pwd):/src/ aurore-ps4 \
  "cmake -B build -DAURORE_PLATFORM=PS4 -DCMAKE_BUILD_TYPE=Release && make -C build -j$(nproc)"
```

The result is `build/*.pkg`; the demo's `CMakeLists.txt` copies `platforms/ps4/` (the package's `sce_sys`) and the resources into `build/ps4/`, read at `/app0/` once installed. `-DAURORE_LIBJBC=ON` asks for root access (an app that needs it).

## PS5 (compiled only, never run)

`AURORE_PLATFORM=PS5` builds Aurore for a console that runs unsigned code. It has never run on a console: nobody here has one, and the CI only compiles it (the `ps5` job builds the `aurore` library and the demo). Sony offers no public SDK, and the image holds no firmware, key, exploit or game.

The platform (`platforms/ps5`) follows the 3DS model: its own window, input and loop, no SDL or GLFW.

- **Video**: EGL and OpenGL 4.6 Core through [ps5-opengl](https://github.com/Marice/ps5-opengl) (Mesa), with nanovg's GL3 backend. 1920x1080 by default. Point `PS5_OPENGL_PREFIX` at the SDK's `sdk/` folder to link it; without it the library still compiles and the demo is left out of `all`. nanovg textures get two mip levels (`NVG_PS5`, see `extern/nanovg/PATCHES.md`): with a single level an update costs about 41 ms on the console.
- **Input**: `scePad` (the ABI is declared in `ps5_sce.hpp`, the SDK has no header). Cross is A, Circle B, Triangle X, Square Y, L1/R1 LB/RB, L2/R2 LT/RT, Options START, the touchpad BACK. Rumble is supported.
- **Language** comes from the system's language setting; no battery or Wi-Fi information; the theme is dark.
- **Log**: a 64 KiB buffered file flushed once a second, because an unbuffered line costs 0.35 to 3 s on the console. Quitting goes through `sceSystemServiceLoadExec`, as a plain `exit()` raises SIGSYS.
- **Keyboard**: no system keyboard is known to be callable from a title, so text and number input open Aurore's own `OnScreenKeyboard` (`views/on_screen_keyboard.hpp`): letters, shift, symbols and a number pad, the length limit and the key mask (`KeyboardKeyDisableBitmask`) honoured. The D-pad moves between keys, A types, X deletes, Y types a space, LB is shift, RB the symbols, Options submits, B cancels; touches work too. Its logic (`OskModel`, `core/osk_model.hpp`) has no window and is tested on the host. The text is Latin: no IME for other scripts yet.
- **Not there yet**: sound (a null player).
- Resources are read from `/app0/assets/`.

### The SDL3 and SDL_GPU prototype

A second way to draw on the console, beside the EGL one, for when SDL_GPU leaves its own prototype stage on the desktop: `-DAURORE_PLATFORM=PS5 -DAURORE_WINDOW=SDL3 -DAURORE_GRAPHICS=SDLGPU` (the two go together; neither alone is accepted). Its gain would be one Vulkan path shared with the desktop (SDL_GPU, the same nanovg driver) instead of OpenGL 4.6 on Mesa; its cost is a heavier driver (RADV) and an SDL that has to be patched. It has never run on a console either, and nothing says it draws: the CI only compiles the library.

- **SDL3** is the `library/lib/extern/SDL3` submodule, copied into the build folder and patched there by [SDL-PS5](https://github.com/tibelchior/SDL-PS5) (BSD-2-Clause, pinned in `platforms/ps5/cmake/sdl-ps5.env`, fetched by CMake, its `patches/sdl3.py` run with `python3 -I`; it imports nothing but `argparse`, `pathlib` and `sys`). The patch turns SDL's dummy video driver into one that hands SDL_GPU the console's Vulkan, accepts RADV (conformance version 0) and lets the virtual joystick build without HIDAPI. `platforms/ps5/cmake/sdl-ps5.cmake` builds SDL static with what the console lacks switched off.
- **Glue**: the kit's `glue/sdl_vulkan.cpp` (Vulkan loader, `VK_KHR_display` surface, the display mode, the launch splash dismissed after the first frame, frame pacing in the log) and `glue/sdl_io.cpp` (scePad mirrored into an SDL virtual gamepad, sound, leaving through the system) are compiled into the library with the hook prefix `aurore`: SDL declares the hooks weak, which a static library would never pull in.
- **Platform**: the SDL platform and the SDL_GPU driver as on the desktop (`SDLPlatform`, `SDLGPUContext`), plus `platforms/ps5/src/sdl/ps5_sdl.cpp`: the dummy drivers by hint (a `setenv` is ignored), the virtual gamepad, full screen at the display's mode, and leaving through `sceSystemServiceLoadExec` before the destructors run (tearing Vulkan down faults inside RADV). The pad is the SDL gamepad: Cross is A, Circle B.
- **Link**: the console's Vulkan (PS5_Vulkan's RADV, static, `vk_icdGetInstanceProcAddr`) is not in the image. Give the libraries as `-DPS5_VULKAN_LIBRARIES="…"` to link a program (what that project ships has not been looked at); without them the library compiles and the demo is left out of `all`.
- **Not there yet** compared with the EGL platform: the on-screen keyboard (the SDL platform's IME has no window to type in), the system's language (SDL reads none: the fallback is used), the buffered log, rumble and the touchpad, and the 120 Hz and 4K modes (`SDLPS5_OUTPUT_HEIGHT` is the glue's switch for 1440 or 2160 lines). Shaders are nanovg's SPIR-V.
- **Decision**: the EGL platform stays the default. This one becomes a candidate when SDL_GPU is a default on the desktop and a console shows it drawing; until then it is not mentioned on the sites.

The toolchain:


The image (`platforms/ps5/scripts/Dockerfile`, published as `ghcr.io/boreale-labs/aurore-ps5` by `toolchain-images.yml`) holds, all pinned in `platforms/ps5/scripts/toolchain.env`:

- LLVM's clang and lld (23.1.8, digests checked), and the runtimes (libc++, libc++abi, libunwind) built from the same release with exceptions, RTTI and threads: C++23 and its library, `<print>` and `<expected>` included. The SDK's own `libcxx.sh` builds LLVM 18.1.8, which is C++20; `libcxx-ps5.patch` is the one line libc++ needs (the PS5's libc has no `copy_file_range`).
- [ps5-payload-dev/sdk](https://github.com/ps5-payload-dev/sdk) (GPL-3.0+, a commit): the sysroot, the stubs of the console's libraries and the `prospero-*` wrappers, built from source.
- [drakmor/ps5-native-app-boilerplate](https://github.com/drakmor/ps5-native-app-boilerplate) (GPL-3.0+, a commit): `ps5-native-tool`, which converts the program LLVM links into the console's format and wraps it in a development FSELF, and the clean-room `libc.prx`, written from scratch (no Sony file) and rebuilt twice to the digest the boilerplate records.

```sh
docker build -t aurore-ps5 platforms/ps5/scripts      # or: docker pull ghcr.io/boreale-labs/aurore-ps5
docker run --rm -v $(pwd):/src/ aurore-ps5 \
  "cmake -S platforms/ps5/demo -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
     -DCMAKE_TOOLCHAIN_FILE=/src/ps5/cmake/toolchain.cmake && cmake --build build"
```

The result is the title folder `build/title/PPSA99999/` (`eboot.bin`, `sce_sys/`, `sce_module/libc.prx`), which a loader that mounts a folder as a title (ShadowMountPlus) takes. `platforms/ps5/cmake/ps5-title.cmake` gives `ps5_title(<target> TITLE_ID <PPSAnnnnn> SCE_SYS <dir> [ASSETS <dir>])`, which a platform's demo and an app use the same way. `platforms/ps5/cmake/toolchain.cmake` links with lld alone (the boilerplate's linker script, no `crt`), against the static runtimes, the SDK's stubs and, last, its `libc.a`, which only supplies what the console's libc lacks (the locale functions libc++ calls, emulated thread-locals).

What this does not prove: the converter accepts the program, but whether the console starts it, and whether `libc.prx` carries every function a C++23 program calls, is not known. The boilerplate was tried on firmware 6.02 and 12.70 with a C++20 program without exceptions or the full libc++; ours has both. The next lot (the platform: EGL, nanovg's OpenGL 3 drawing, the controller) is what a console will answer.

Both pinned commits and LLVM are watched by `tools/check/check_upstream.py`. To raise a pin, change `platforms/ps5/scripts/toolchain.env` (for LLVM, the two digests of the release's binary and source archives) and let the `ps5` job build it. The image carries GPL-3.0 parts, so what it builds is GPL-3.0, as Cadran already is; Aurore stays Apache 2.0.

## New 3DS, New 3DS XL, New 2DS XL

The library and a test card, drawn by citro3d on the bottom screen (the touch screen): the library lays screens out with the small screen preset (480x360 units on the 320x240 screen), and nanovg's citro3d renderer (`nanovg_citro3d.h`) draws them. The buttons are the Switch's, in the same places (A on the right, B at the bottom, L and R, ZL and ZR as LT and RT, SELECT and START as − and +); the D-pad, the Circle Pad and the C-stick move the focus, the Circle Pad is the left stick and the C-stick the right one; the bottom screen's touches are read, one finger. Text is typed on the system's keyboard (swkbd: the text one, its password mode, the number pad), which takes both screens until it closes. The Wi-Fi's strength (0 to 3 bars) and the IP address are the system's (ac, soc). The library's two threads (async tasks, image decoding) run on the New models' third core, the app's own, else on the app's core at a lower priority. No sound: Aurore has none of its own (the Switch plays the system's), and none is played. The New models only: the New 3DS, the New 3DS XL and the New 2DS XL, which share the CPU (804 MHz, the L2 cache), the memory (256 MB) and the screens' resolutions; the New 2DS XL has no stereoscopic 3D, which Aurore does not use, and is the console of reference. The platform reads the model (`CtrPlatform::getName()`, in the log and on the test card); the original 3DS, 3DS XL and 2DS run, at a third of the speed, and are not aimed at: the log says so. With [devkitPro](https://devkitpro.org/wiki/Getting_Started): the `3ds-dev` group. The CI uses the `devkitpro/devkitarm` image.

```sh
cmake -B build_3ds -DCMAKE_BUILD_TYPE=Release -DAURORE_PLATFORM=3DS
cmake --build build_3ds -j$(nproc)
```

The results are `build_3ds/aurore_demo.3dsx`, the demo, and `build_3ds/ctr/aurore_3ds_smoke.3dsx`, the test card of `platforms/ctr/`. The demo is the desktop's, split between the two screens (below); HOME leaves it. The test card is an XML layout (boxes, labels) and a view drawing each kind of paint and fill the renderer handles (a colour with a stroke, linear, radial and box gradients, a nonzero fill with a hole, an image, a scissor, text), three buttons to move the focus between and click, and a line showing what Aurore reads (the buttons held, the sticks, the touch), with the library's resources in its romfs; its top screen is the activity's top screen view: the console's model, the sizes and the last button clicked; START quits. The log goes to the terminal of `3dslink -s` when it started the app, else to `/3ds/aurore.log` on the SD card (the top screen is the app's). Either goes to `/3ds/` on the SD card, or to the console with `3dslink`. `AURORE_WINDOW` and `AURORE_GRAPHICS` stop the configuration: the window is libctru's and the renderer citro3d.

The two screens are the app's, as in the homebrews made for the console: the bottom one (the touch screen) to act, the top one (400x240) to look. The activity's content is on the bottom one; what the top one shows is the activity's too, its top screen view (`Activity::setTopScreenView()`, `aurore/core/top_screen.hpp`): the item chosen, its details. A view can give one too (`View::setTopScreenView()`), shown while it or a view inside it has the focus: a list at the bottom, the item chosen at the top (a cell's preview, or the list's own view it updates as the focus moves). The one nearest to the focus wins, then the activity's. Either is laid out at the top screen's size in the app's units (600x360 with the small screen preset: a text is as big on both screens) and drawn there only, no focus nor touch goes to it. With none, the screen shows `TopScreenHeader`: the activity's title (its AppletFrame's), the battery, the Wi-Fi and the time. The AppletFrame's header goes up there with it, giving its room to the screen below, when it shows the title alone: one with views added to it (tools, a hint view, Cadran's pill) stays below, as does a popup's, and `AppletFrame::setHeaderOnTopScreen(false)` (XML `headerOnTopScreen="false"`) keeps any below. The hints stay on the screen below, with the controls. The demo splits itself so: the tab shown, on the night with the aurora, at the top (the Welcome tab's night, name and pitch go up there, its two buttons stay below), and in the Library the game focused, its cover and details (`examples/demo/src/view/top_screens.cpp`). On the console a frame is drawn only when something changed (`Application::setRedrawOnDemand(true)` by default there): its CPU is short for a full redraw at 60 frames a second. The platform says the screen is there (`TopScreen::setSize()`) and draws it after the app, on its own render target (`VideoContext::beginTopScreen()`); the demo's simulated New 3DS draws it in the window with `TopScreen::draw()`. Elsewhere `TopScreen::isAvailable()` is false and a top screen view is never drawn.

The renderer has no fragment shader to work with (the PICA200 has none): the paint's coordinates are computed per vertex by its vertex shader (`library/lib/extern/nanovg/shaders/citro3d/nanovg_citro3d.v.pica`, assembled by picasso and built into the library), colours are the texture combiners' constants, a linear gradient reads a shared ramp texture, and radial and box gradients read a small alpha texture of their distance field, kept in a cache. Nonzero fills go through the stencil in two passes, the scissor is the hardware's. The edges are antialiased as nanovg's GL shader does it, the coverage per pixel read from a texture instead (`nanovg_citro3d_aa.h`: 1024 places across an edge, 64 stroke widths) and multiplied in a third combiner; `tests/demo_tests.cpp` (`citro3d_coverage`) checks it against nanovg's formula. Text has its own, the glyph atlas'. Textures are padded to powers of two, at most 1024 (a larger image is scaled down).

## Android

The Gradle project in [`platforms/android/`](../platforms/android/), on SDL3's Android port, or SDL2's with `-PauroreSdl=2`:

```sh
./tools/build/build_libromfs_generator.sh
cd platforms/android && ./gradlew assembleDebug        # or: ./gradlew assembleDebug -PauroreSdl=2
```

The APK is in `platforms/android/app/build/outputs/apk/debug/`. The page in `platforms/android/` has the SDK and NDK it needs, and how to turn it into an app of your own.

The window is fullscreen; the system bars, the display cutout and the rounded corners are the [safe area](safe-areas.md), read through `PlatformUtils.getSafeAreaInsets` (an app's own copy of `platforms/android/` keeps that method).

**Controllers**: a controller paired with the phone over Bluetooth (an Xbox, DualSense or Switch Pro controller, an 8BitDo…) or plugged in over USB reaches SDL through Android's input, with no permission. The two Bluetooth permissions left commented out in `AndroidManifest.xml` are for one thing only: SDL's own driver for the Steam Controller over Bluetooth LE (HIDAPI), which runs when the app sets `SDL_HINT_JOYSTICK_HIDAPI_STEAM`. An app that wants it uncomments them, and from Android 12 also asks the user for `BLUETOOTH_CONNECT` ("Nearby devices") at run time, which SDL does not do.

## iOS and tvOS

On macOS with Xcode:

```sh
./tools/build/build_libromfs_generator.sh
cmake -B build -G Xcode -DAURORE_PLATFORM=IOS -DPLATFORM=OS64 -DDEPLOYMENT_TARGET=27.0
cmake --build build
```

With Xcode 27, for iOS 27 (`DEPLOYMENT_TARGET`; Xcode 27 goes down to iOS 15). The app is `build/Debug-iphoneos/aurore_demo.app`; the CI zips it unsigned. `-DIOS_CODE_SIGN_IDENTITY="Apple Development: …"` signs it, `-DIOS_GUI_IDENTIFIER=com.example.app` sets its bundle identifier (`PACKAGE_NAME` by default). `-DAURORE_WINDOW=SDL2` builds on SDL2. `library/cmake/ios.toolchain.cmake` takes the usual options of ios-cmake: `-DPLATFORM=SIMULATORARM64` builds for the simulator. `-DAURORE_PLATFORM=TVOS` builds for the Apple TV (not built by CI). The demo's `ios_bundle()` call (in its `CMakeLists.txt`) gives the app its storyboard, icons and `Info.plist` (`platforms/ios/`).

The notch, the rounded corners and the home indicator (on tvOS, the TV's safe area) are the [safe area](safe-areas.md), from `UIWindow.safeAreaInsets`.

## LG webOS TV

A webOS TV is a 32-bit ARM Linux with SDL2 and OpenGL ES 2, and LG offers no public native SDK: this builds with webosbrew's unofficial one, [`native-toolchain`](https://github.com/webosbrew/native-toolchain) (the Buildroot SDK of [`openlgtv/buildroot-nc4`](https://github.com/openlgtv/buildroot-nc4): GCC 16, so C++23, and the TV's SDL2, EGL and GLESv2 in its sysroot). Extract the Linux archive, run its `relocate-sdk.sh`, and point `WEBOS_SDK` at the folder. The platform is the desktop's code (SDL2, OpenGL ES 2, as on the PS4 and Android) under that toolchain; the resources are built in (libromfs, forced), and the program carries its own libstdc++ (the TV's is the firmware's, older than the compiler's):

```sh
export WEBOS_SDK=/path/to/arm-webos-linux-gnueabi_sdk-buildroot
./tools/build/build_libromfs_generator.sh
cmake -B build -DAURORE_PLATFORM=WEBOS -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

`build/webos/com.aurore.demo/` is the app (`appinfo.json` of type `native`, its icons, the program); when `ares-package` is installed (`npm i -g @webos-tools/cli`) the build packages it into an `.ipk` too. There is no Content Store for native apps: put the TV in Developer Mode and install with `ares-install`, or with [dev-manager-desktop](https://github.com/webosbrew/dev-manager-desktop); a TV with the Homebrew Channel runs it as root. `AURORE_WINDOW=SDL3` stops the configuration (no SDL3 in the SDK). The CI compiles it (`webos`); **nothing has run on a TV yet**.

What is set from reading the SDL-webOS source and a webOS launcher that is a web app (not tried on a TV): the window is full screen; the program asks for the Back key (`SDL_WEBOS_ACCESS_POLICY_KEYS_BACK`, or the system opens the launcher strip) and it is the pad's B (A when the keys are swapped), as Escape is. With a TV in Developer Mode, `ares-setup-device` needs the key from the Developer Mode app's Key Server (`http://<tv>:9991/webos_rsa`, with the passphrase it shows), then `ares-install` and `ares-launch` run the `.ipk` (SSH `prisoner@<tv>:9922`). To check on a TV: the colour keys (SDL scancodes 486 to 489, not mapped), the long Back (`SDL_WEBOS_ACCESS_POLICY_KEYS_EXIT`), the Magic Remote's pointer, and the surface SDL gives: LG hands an app 1280×720 on a Full HD TV and 1920×1080 on a 4K one.

## In a browser

Aurore runs on its SDL platform under [Emscripten](https://emscripten.org/), SDL3 or SDL2 (`emcmake cmake -DAURORE_WINDOW=SDL2`): the window stays at 1280×720 (the page scales the canvas), and `aurore_web_button(button, down)`, exported to the page, presses a controller button, for an on-screen pad or keys SDL does not map. The demo builds for it under `emcmake cmake` and runs on the website, [aurore.boreale.dev/demo/](https://aurore.boreale.dev/demo/?utm_source=github&utm_medium=docs) ([web/README.md](https://github.com/boreale-labs/Aurore/blob/main/platforms/web/README.md) says how); [PlayGuard's web simulator](https://github.com/boreale-labs/playguard/blob/main/web/README.md) is an app's complete example. In short, under `emcmake cmake`:

- set `AURORE_PLATFORM=DESKTOP`, `AURORE_WINDOW=SDL3`, `AURORE_GRAPHICS=GLES3` and `USE_SYSTEM_SDL3` before including `commonOption.cmake`, and compile with `-pthread -sUSE_SDL=3 -sUSE_ZLIB=1 -fexceptions`, SDL3 coming from Emscripten's ports (a `SDL3Config.cmake` that makes an empty `SDL3::SDL3`); for SDL2, `AURORE_WINDOW=SDL2`, `USE_SYSTEM_SDL2`, `-sUSE_SDL=2` and a `SDL2Config.cmake` that finds nothing to link (`web/cmake/` has both);
- package the resources into the page's file system (`--preload-file`) and set `AURORE_RESOURCES_ROOT` to where they land;
- run the loop with `emscripten_set_main_loop`, one `mainLoop()` per frame, since a browser needs its thread back between frames;
- start the threads with the page (`-sPTHREAD_POOL_SIZE`), which then needs the cross-origin isolation headers;
- a browser has no system font: give Chinese, Japanese and Korean a font of their own (`font/cjk.otf`, [fonts.md](fonts.md)).

## Simulated platforms

The demo shows on the desktop how it looks on a console: its screen at the console's proportions, laid out with the console's preset, the console drawn around it.

```sh
./aurore_demo --simulate 3ds      # or AURORE_SIMULATE=3ds
```

| `--simulate` | Screen | Preset | Edge antialiasing |
|---|---|---|---|
| `switch` | 1280x720 | standard | yes |
| `vita` | 960x544 | standard | yes (the console smooths with 4x MSAA instead) |
| `ps4` | 1920x1080 | standard | yes |
| `3ds` | 320x240, the top screen above it | small screen (480x360 units, dense) | yes (`nanovg_citro3d_aa.h`) |
| `phone` | 1600x720 | standard | yes |

The Home tab shows the consoles (*On every screen*, `demo::simulation::drawPreview`) and the Developers tab lists them (*Simulated platform*): choosing one while the demo runs shows it there, the screens made again for it. The consoles are Boréale's, drawn as on its sites (PlayGuard's `site.css`, `.device` and its `DEVICE_GRIPS`, the reference): a body in the night's blues with a glow of aurora under it, dark controls, the sticks' caps ringed in teal; plain shapes, without a maker's logo, name or colours. The touches and the mouse are read on the screen only, and the window is sized for the console; the New 3DS's top screen is the app's (`aurore::TopScreen`, below), drawn as the console's second target draws it. The screen is drawn at the window's resolution, not the console's pixels.

An app does the same with `aurore::ScreenFrame` (`aurore/core/screen_frame.hpp`) and `Application::setScreenFrame()`: the frame says where the screen goes in the window and draws itself around it, the app is laid out and drawn in the screen, and its input read there. `tests/unit/demo_tests.cpp` (`simulated_consoles`) checks each console against its picture in `tests/references/`.

## SDL_GPU on the desktop (prototype)

`-DAURORE_GRAPHICS=SDLGPU` draws with SDL3's GPU API instead of OpenGL: Direct3D 12 on Windows, Metal on macOS, Vulkan on Linux (and on Windows with `SDL_GPU_DRIVER=vulkan`). It needs the SDL3 window (the default). nanovg's renderer for it is `nanovg_sdlgpu.h`, a port of the OpenGL 3 one with the same shaders and passes; `driver/sdlgpu.cpp` draws each frame into a texture of the window's size, then onto the window, and reads it back for the screenshots. Its shaders are compiled ahead into `nvg_shader/sdlgpu/sdlgpu_shaders.h`, so that building Aurore needs no shader compiler: SPIR-V by glslang, then MSL and DXIL by [SDL_shadercross](https://github.com/libsdl-org/SDL_shadercross), SDL's own translator (`tools/build/build_shadercross.sh` builds it at pinned versions, `tools/gen/make_sdlgpu_shaders.py` writes the header, and CI checks it is up to date). Not there yet: mobile, and the test harness, which stays on OpenGL. `SDL_GPU_DRIVER` (`direct3d12`, `vulkan`, `metal`) picks the driver, `AURORE_GPU_DEBUG=1` turns its validation on. CI runs the demo on Mesa's software Vulkan (lavapipe) and on Windows' software Direct3D 12 (WARP), and builds it on macOS.

## Options for every platform

| Option | Effect |
| --- | --- |
| `AURORE_LIBROMFS` | Builds the resources into the program (`tools/build/build_libromfs_generator.sh` first when cross-compiling) |
| `AURORE_FREETYPE`, `AURORE_FRIBIDI` | FreeType for the glyphs, FriBidi for right-to-left text ([fonts.md](fonts.md)) |
| `AURORE_INSPECTOR` | The inspector on from the start ([inspector.md](inspector.md)) |
| `AURORE_DEV_TOOLS` | `AUTO` (default), `ON` or `OFF`: the debugging aids read from the environment, left out of `Release` and `MinSizeRel` builds by default ([environment.md](environment.md)) |
| `AURORE_BUILD_TESTS` | The test harness, desktop only ([testing.md](testing.md)); with the demo, its tests (they need `AURORE_LIBROMFS`) |
| `AURORE_BUILD_FUZZERS` | With the demo's tests and clang: the libFuzzer targets of `tests/fuzz` ([testing.md](testing.md)) |
| `AURORE_UNITY_BUILD` | A unity build (faster from scratch) |
| `AURORE_SIMPLE_HIGHLIGHT` | A focus highlight without its animation |
| `AURORE_STD_THREAD`, `AURORE_BOOST_FILESYSTEM` | `std::thread` instead of pthreads; Boost's filesystem for a toolchain without `std::filesystem` |
| `AURORE_INSTALL` | Desktop: installs the library for `find_package(Aurore)` |

`library/cmake/commonOption.cmake` lists them all with their defaults. Only the `AURORE_` options are read; `commonOption.cmake` then sets the plain variables `PLATFORM_DESKTOP`, `USE_GLFW`, `USE_DEKO3D`, `USE_LIBROMFS`… from them, for an app's own tests (`if (PLATFORM_SWITCH)`).
