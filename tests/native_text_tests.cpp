// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Text drawn by the system's rasterizer (platforms/desktop/native_text.hpp),
// without a window: what DirectWrite (Windows) or FreeType with the user's
// settings (Linux, AURORE_FREETYPE) answers for the glyphs nanovg asks.
// CI runs it on Windows and in the `fonts` variant; a build with no system
// rasterizer checks that it says so.
//
//   aurore_native_text_tests font.ttf variable.ttf [the system's fonts...]

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include <aurore/platforms/desktop/native_text.hpp>
#include <aurore/platforms/desktop/pair_kerning.hpp>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>

namespace native_text = aurore::native_text;

namespace
{

int failures = 0;

#define CHECK(condition)                                                      \
    do                                                                        \
    {                                                                         \
        if (!(condition))                                                     \
        {                                                                     \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); \
            failures++;                                                       \
        }                                                                     \
    } while (0)

std::vector<unsigned char> read(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

struct Glyph
{
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    float advance = 0;
    std::vector<unsigned char> pixels;

    long ink() const
    {
        long sum = 0;
        for (unsigned char p : this->pixels)
            sum += p;
        return sum;
    }
};

struct Rasterizer
{
    NVGfontRasterizer raster = {};
    stbtt_fontinfo info      = {};
    bool ok                  = false;

    Rasterizer(const std::vector<unsigned char>& bytes, int weight = 400, native_text::Settings settings = {}, float scale = 1)
    {
        std::string why;
        auto made = native_text::create({ bytes.data(), bytes.size(), 0, weight, settings, [scale]
                                            { return scale; } },
            &why);
        if (!made)
            std::fprintf(stderr, "no rasterizer: %s\n", why.c_str());
        else
            this->raster = *made;
        this->ok = made.has_value() && stbtt_InitFont(&this->info, bytes.data(), 0);
    }
    ~Rasterizer()
    {
        if (this->raster.destroy)
            this->raster.destroy(this->raster.userPtr);
    }

    Glyph draw(int character, float size, float shift = 0, float tone = 0)
    {
        Glyph g;
        const int index = stbtt_FindGlyphIndex(&this->info, character);
        CHECK(this->raster.measure(this->raster.userPtr, index, size, shift, &g.x0, &g.y0, &g.x1, &g.y1, &g.advance) == 1);
        const int w = g.x1 - g.x0, h = g.y1 - g.y0;
        g.pixels.assign((size_t)(w * h), 0);
        if (w > 0 && h > 0)
            CHECK(this->raster.render(this->raster.userPtr, index, size, shift, tone, g.pixels.data(), w, h, w) == 1);
        return g;
    }
};

void testLists()
{
    CHECK(!native_text::wanted({}));
    CHECK(native_text::wanted({ "system", "aurore" }));
    CHECK(!native_text::wanted({ "aurore", "system" }));
    CHECK(native_text::wanted({ "later", "system" }));

    using native_text::Hinting;
    native_text::Settings settings;
    CHECK(native_text::withGnome(settings, "", "", "") == settings);
    CHECK(native_text::withGnome(settings, "later", "later", "later") == settings);
    CHECK(native_text::withGnome(settings, "manual", "full", "none") == (native_text::Settings { false, Hinting::FULL, false }));
    CHECK(native_text::withGnome({ false, Hinting::FULL, false }, "automatic", "full", "none") == settings);
    CHECK(native_text::withGnome(settings, "", "none", "rgba") == (native_text::Settings { true, Hinting::NONE, false }));
}

void testCoverage()
{
    for (float tone : { 0.0f, 0.5f, 1.0f })
    {
        CHECK(native_text::directWriteCoverage(0, 1, tone) == 0.0f);
        CHECK(std::fabs(native_text::directWriteCoverage(1, 1, tone) - 1.0f) < 1e-6f);
        for (int i = 1; i <= 255; i++) // never darker for less coverage
            CHECK(native_text::directWriteCoverage((float)i / 255, 1, tone) >= native_text::directWriteCoverage((float)(i - 1) / 255, 1, tone));
    }
    // The gamma: light text covers more than dark, whose contrast makes up for part of it
    CHECK(native_text::directWriteCoverage(0.5f, 1, 0) < native_text::directWriteCoverage(0.5f, 1, 1));
    // Contrast is for dark text; the user may have none
    CHECK(native_text::directWriteCoverage(0.5f, 1, 0) > native_text::directWriteCoverage(0.5f, 0, 0));
    CHECK(native_text::directWriteCoverage(0.5f, 1, 1) == native_text::directWriteCoverage(0.5f, 0, 1));
}

void testKerning(const std::vector<unsigned char>& bytes, const std::vector<unsigned char>& without)
{
    // The pairs of the font Aurore ships, as HarfBuzz has them (2048 units per em)
    stbtt_fontinfo info = {};
    CHECK(stbtt_InitFont(&info, bytes.data(), 0));
    const native_text::PairKerning kerning(bytes.data(), bytes.size(), 0);
    CHECK(!kerning.empty());
    auto units = [&](int left, int right)
    { return (int)std::lround(kerning(stbtt_FindGlyphIndex(&info, left), stbtt_FindGlyphIndex(&info, right)) * 2048); };
    struct Pair
    {
        int left, right, units;
    };
    for (auto& [left, right, expected] : { Pair { 'A', 'V', -140 }, Pair { 'T', 'o', -160 }, Pair { '1', '1', 0 }, Pair { 'A', 'T', -174 }, Pair { 'P', ',', -81 }, Pair { 'W', 'a', -104 }, Pair { 'T', 'y', -128 }, Pair { 'r', ',', -128 }, Pair { 'H', 'H', 0 }, Pair { 'L', 'T', -197 } })
    {
        if (units(left, right) != expected)
            std::fprintf(stderr, "%c%c: %d, not %d\n", left, right, units(left, right), expected);
        CHECK(units(left, right) == expected);
    }
    CHECK(kerning(0, 5) == 0 && kerning(5, 0) == 0 && kerning(-1, 70000) == 0);

    CHECK(native_text::PairKerning(without.data(), without.size(), 0).empty());
    CHECK(native_text::PairKerning(nullptr, 0, 0).empty());

    // Cut or damaged, it reads nothing outside the bytes (the sanitizers' build)
    float sum = 0;
    for (size_t i = 0; i < 100; i++)
    {
        std::vector<unsigned char> damaged = bytes;
        if (i % 2 == 0)
            damaged.resize(bytes.size() * i / 100);
        else
            for (size_t j = 0; j < 300; j++)
                damaged[(i * 7919 + j * 104729) % damaged.size()] ^= (unsigned char)(i * 31 + j * 17 + 1);
        damaged.shrink_to_fit();
        const native_text::PairKerning broken(damaged.data(), damaged.size(), 0);
        for (int left = 1; left < 200; left += 7)
            sum += broken(left, left * 3);
    }
    CHECK(std::isfinite(sum));
}

void testGlyphs(const std::vector<unsigned char>& bytes)
{
    Rasterizer font(bytes);
    CHECK(font.ok);
    if (!font.ok)
        return;
    CHECK(font.raster.subpixel == 4);

    // An H: its box is the font's, to the pixel, and it has ink
    Glyph h = font.draw('H', 40);
    int x0, y0, x1, y1;
    const float scale = stbtt_ScaleForMappingEmToPixels(&font.info, 40);
    stbtt_GetCodepointBitmapBox(&font.info, 'H', scale, scale, &x0, &y0, &x1, &y1);
    std::printf("H at 40: %d %d %d %d, stb %d %d %d %d, advance %.3f, ink %ld\n", h.x0, h.y0, h.x1, h.y1, x0, y0, x1, y1, h.advance, h.ink());
    CHECK(std::abs(h.x0 - x0) <= 1 && std::abs(h.y0 - y0) <= 1 && std::abs(h.x1 - x1) <= 1 && std::abs(h.y1 - y1) <= 1);
    CHECK(h.ink() > 0);
    int advance, bearing;
    stbtt_GetCodepointHMetrics(&font.info, 'H', &advance, &bearing);
    CHECK(std::fabs(h.advance - (float)advance * scale) < 0.02f);

    // Half a pixel to the right: another picture, as much ink within the edges
    Glyph shifted = font.draw('H', 40, 0.5f);
    CHECK(shifted.advance == h.advance);
    CHECK(shifted.pixels != h.pixels);

    // Its kerning, in pixels
    CHECK(font.raster.kern != nullptr);
    if (font.raster.kern)
        CHECK(font.raster.kern(font.raster.userPtr, stbtt_FindGlyphIndex(&font.info, 'A'), stbtt_FindGlyphIndex(&font.info, 'V'), 40) < -1);

    // The same glyph twice: the same bytes
    CHECK(font.draw('H', 40).pixels == h.pixels);

    // A space: no box, an advance
    Glyph space = font.draw(' ', 40);
    CHECK(space.pixels.empty() && space.advance > 0);

    if (font.raster.tones > 1)
        CHECK(font.draw('e', 14, 0, 0).ink() < font.draw('e', 14, 0, 1).ink()); // the gamma gives light text more coverage
    else
        CHECK(font.draw('e', 14, 0, 0).ink() == font.draw('e', 14, 0, 1).ink());
}

void testWeights(const std::vector<unsigned char>& bytes)
{
    // Bars of 400, 600 and 1000 units at weights 100, 400 and 900 (tests/fonts)
    Rasterizer light(bytes, 100), regular(bytes, 400), heavy(bytes, 900), beyond(bytes, 5000);
    CHECK(light.ok && regular.ok && heavy.ok && beyond.ok);
    if (!light.ok || !regular.ok || !heavy.ok || !beyond.ok)
        return;
    std::printf("weights: %.2f %.2f %.2f\n", light.draw('H', 100).advance, regular.draw('H', 100).advance, heavy.draw('H', 100).advance);
    CHECK(std::fabs(light.draw('H', 100).advance - 40) < 0.1f);
    CHECK(std::fabs(regular.draw('H', 100).advance - 60) < 0.1f);
    CHECK(std::fabs(heavy.draw('H', 100).advance - 100) < 0.1f);
    CHECK(beyond.draw('H', 100).advance == heavy.draw('H', 100).advance);
}

// A font of the machine: its text has ink at every size, and its widths for the log. The
// small text of a font with an optical size axis is wider for its size than the large one.
void testSystemFont(const char* path)
{
    const std::vector<unsigned char> bytes = read(path);
    if (bytes.empty())
    {
        std::printf("%s: not on this machine\n", path);
        return;
    }
    Rasterizer font(bytes);
    CHECK(font.ok);
    if (!font.ok)
        return;
    std::printf("%s, widths in ems:", path);
    for (float size : { 8.0f, 12.0f, 14.0f, 20.0f, 28.0f, 40.0f, 68.0f })
    {
        float width = 0;
        for (const char* c = "harbour"; *c; c++)
        {
            const Glyph glyph = font.draw(*c, size);
            CHECK(glyph.ink() > 0);
            width += glyph.advance;
        }
        std::printf(" %.0f px %.4f", size, width / size);
    }
    std::printf("\n");
}

void testSettings(const std::vector<unsigned char>& bytes)
{
    if (std::strcmp(native_text::name(), "FreeType") != 0)
        return; // DirectWrite reads the user's settings itself
    using native_text::Hinting;
    Rasterizer none(bytes, 400, { true, Hinting::NONE, false });
    Rasterizer full(bytes, 400, { true, Hinting::FULL, false });
    Rasterizer mono(bytes, 400, { false, Hinting::FULL, false });
    CHECK(none.ok && full.ok && mono.ok);
    CHECK(none.raster.subpixel == 4 && full.raster.subpixel == 1);
    CHECK(full.draw('e', 13).advance == std::round(full.draw('e', 13).advance)); // on whole pixels
    for (unsigned char p : mono.draw('e', 13).pixels)
        CHECK(p == 0 || p == 255);
}

} // namespace

int main(int argc, char** argv)
{
    testLists();
    testCoverage();
    if (argc < 3)
        return 2;
    testKerning(read(argv[1]), read(argv[2]));
    std::string why;
    if (!native_text::name())
    {
        const unsigned char byte = 0;
        CHECK(!native_text::create({ &byte, 1 }, &why) && !why.empty());
        std::printf("no system rasterizer in this build\n");
        return failures != 0;
    }
    std::printf("%s\n", native_text::name());
    const std::vector<unsigned char> junk(256, 7);
    CHECK(!native_text::create({ junk.data(), junk.size() }, &why) && !why.empty());

    testGlyphs(read(argv[1]));
    testWeights(read(argv[2]));
    testSettings(read(argv[1]));
    for (int i = 3; i < argc; i++)
        testSystemFont(argv[i]);
    if (failures == 0)
        std::printf("OK\n");
    return failures != 0;
}
