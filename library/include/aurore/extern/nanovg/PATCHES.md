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
