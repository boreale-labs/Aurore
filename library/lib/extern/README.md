# Bundled components

Code from elsewhere that Aurore builds with. The sources are here; the
headers are in [`library/include/aurore/extern`](../../include/aurore/extern),
where apps include them as `<aurore/extern/…>`. Versions and copyrights are in
[`THIRD_PARTY_NOTICES.md`](../../../resources/THIRD_PARTY_NOTICES.md), which
ships with every app.

**Submodules** are never changed here: change the fork (or upstream), then move
the pin.

| Folder | Origin | Licence | Changes from upstream |
|---|---|---|---|
| [`SDL`](SDL) | [libsdl-org/SDL](https://github.com/libsdl-org/SDL), the SDL 2 releases | zlib | none |
| [`SDL3`](SDL3) | [libsdl-org/SDL](https://github.com/libsdl-org/SDL), the SDL 3 releases | zlib | none |
| [`glfw`](glfw) | fork [boreale-labs/glfw](https://github.com/boreale-labs/glfw), branch `aurore`, of [glfw/glfw](https://github.com/glfw/glfw) | zlib | the fork's commits |
| [`libromfs`](libromfs) | fork [boreale-labs/libromfs](https://github.com/boreale-labs/libromfs), branch `aurore`, of WerWolv's libromfs | MIT | the fork's commits |
| [`nanovg`](nanovg) | fork [boreale-labs/nanovg](https://github.com/boreale-labs/nanovg), branch `aurore`, of [memononen/nanovg](https://github.com/memononen/nanovg); with fontstash, the renderers and their shaders, and stb in its own submodule, `extern/stb`: fork [boreale-labs/stb](https://github.com/boreale-labs/stb), branch `aurore`, of [nothings/stb](https://github.com/nothings/stb) | zlib; stb: MIT or public domain | the fork's commits |

**Copies** are files of this repository. Keep them as upstream has them; a
change that cannot be avoided is listed in the last column or in the document
it links.

| Folder | Origin | Licence | Changes from upstream |
|---|---|---|---|
| [`glad`](glad), [headers](../../include/aurore/extern/glad), [`KHR`](../../include/aurore/extern/KHR) | generated with [glad](https://github.com/Dav1dde/glad) by [`tools/gen/make_glad.sh`](../../../tools/gen/make_glad.sh) | (WTFPL or CC0-1.0) and Apache 2.0; `KHR`: MIT | none: run the script again, never edit |
| [`libretro-common`](libretro-common), [headers](../../include/aurore/extern/libretro-common) | [libretro/libretro-common](https://github.com/libretro/libretro-common) | MIT | [`PATCHES.md`](libretro-common/PATCHES.md) |
| [`qrcodegen`](qrcodegen), [header](../../include/aurore/extern/qrcodegen) | [nayuki/QR-Code-generator](https://github.com/nayuki/QR-Code-generator) | MIT | [`README.md`](qrcodegen/README.md) |
| [`tinyxml2`](tinyxml2), [header](../../include/aurore/extern/tinyxml2) | [leethomason/tinyxml2](https://github.com/leethomason/tinyxml2) | zlib | `tinyxml2.cpp`: `defined(PS4)` added to the `#elif` of the systems that use `fseeko` and `ftello` |
| [`tweeny`](tweeny) | [mobius3/tweeny](https://github.com/mobius3/tweeny) | MIT | none |
| [`yoga`](yoga) | [facebook/yoga](https://github.com/facebook/yoga) | MIT | [`PATCHES.md`](yoga/PATCHES.md) |
| [`generator`](../../include/aurore/extern/generator) (header only) | [lewissbaker/generator](https://github.com/lewissbaker/generator), P2168's reference implementation | Boost 1.0 | in `aurore::compat` instead of `std`, marked `Aurore:` in the file |
| [`nanosvg`](../../include/aurore/extern/nanosvg) (header only) | [memononen/nanosvg](https://github.com/memononen/nanosvg), the parser | zlib | none |
| [`nlohmann`](../../include/aurore/extern/nlohmann) (header only) | [nlohmann/json](https://github.com/nlohmann/json), the single header | MIT | none |
| [`nontype_functional`](../../include/aurore/extern/nontype_functional) (header only) | [zhihaoy/nontype_functional](https://github.com/zhihaoy/nontype_functional), `move_only_function` only | BSD 2-clause | none |

## Adding or updating one

1. Copy the release's files, or move the submodule's pin. Apply the changes
   above again, and drop those upstream has taken.
2. Update its row here, its entry in `THIRD_PARTY_NOTICES.md` and, for a new
   component, its licence in [`REUSE.toml`](../../../REUSE.toml).
3. For tinyxml2, GLFW, SDL and SDL3, give the same version to
   `AURORE_FETCH_DEPS` in [`library/CMakeLists.txt`](../../CMakeLists.txt).
4. Run `python3 tools/check/check_notices.py`,
   `python3 tools/check/check_extern_versions.py` and `reuse lint`: CI does too.

The `upstream` workflow compares SDL, SDL3, GLFW, glad, Yoga, TinyXML-2, JSON
for Modern C++ and Tweeny with their latest releases every Monday
([`check_upstream.py`](../../../tools/check/check_upstream.py)). The others
have to be looked at by hand.
