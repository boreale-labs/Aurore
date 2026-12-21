# Local patches to the vendored nanovg sources

The renderer headers come from the boreale-labs/nanovg fork; `fontstash.h`,
`stb_image.h` and `stb_truetype.h` are the copies it carries.

## Allocation sizes (2026-12-19)

CodeQL (`cpp/integer-multiplication-cast-to-long`) flagged sizes computed in
`int` or `unsigned int` and converted to `size_t` afterwards. The first factor
is now cast to `size_t` before the multiplication, in: `fontstash.h` (texture
and cache buffers, atlas resize), `stb_image.h` (16-bit conversion, filter
copy), `stb_truetype.h` (bitmap and pack buffers), `nanovg_dk.h` and
`nanovg_gxm.h` (uniform buffers, texture copies), `nanovg_gxm_utils.h`
(framebuffer clear). Same results for sizes that fitted; no wrap-around for
those that did not. The nanovg fork fixed the same lines (nanovg#10);
re-apply here when the headers are updated from it.

## `nanovg_gl.h`: two-level mips (PS5), from nanovg#12 (2026-12-21)

Not an upstream change; the fork's patch, applied here. With `NANOVG_GL_TWO_MIPS` (implied
by `NVG_PS5`, GL3 and GLES3 only), a texture created without `NVG_IMAGE_GENERATE_MIPMAPS`
gets immutable two-level storage (`glTexStorage2D`, `GL_TEXTURE_MAX_LEVEL` 0) instead of a
single `glTexImage2D` level, then level 0 is uploaded with `glTexSubImage2D`. On the PS5 a
single-level texture costs about 41 ms per update (block layout, pixel-by-pixel CPU
conversion); two levels cost about 0.4 ms. Sampling stays on level 0, so the picture is the
same. Off by default: the library defines `NVG_PS5` for `AURORE_PLATFORM=PS5` only. Not
tested on a PS5 (no console).

## Font atlas survives a refused texture, from nanovg#14 (2026-12-21)

Not an upstream change; the fork's patch, applied here. When the backend could not create the
next font texture, nanovg went on with an image id of 0. Now `nvg__allocTextAtlas` returns at
once if the texture is refused, and `fonsResetAtlas` and `fonsExpandAtlas` allocate first and
tell the renderer last, so any failure leaves the atlas as it was: glyphs that do not fit are
dropped for the frame and the atlas grows again once memory is back. The fork's host test
(`ci/texture_fail_test.c`, a recording backend that refuses textures) passes against these
copies. The vendored `nanovg.c` and `fontstash.h` are older than the fork's (no merging of
draw calls), so the hunks were applied by hand, not by copying the files.

## `fontstash.h`, `nanovg.h`: variable font axes (2026-12-21)

`fonsFontAxis` / `fonsSetFontVariation` and `nvgFontAxis` / `nvgSetFontVariation` read and set an
OpenType variation axis (`wght`, `opsz`) of a loaded face through FreeType's
`FT_Set_Var_Design_Coordinates`; without `FONS_USE_FREETYPE` they return 0 and change nothing.
Aurore loads one face per weight from the same bytes and sets `wght` before the first glyph is drawn.
To send upstream with the other fontstash changes.
