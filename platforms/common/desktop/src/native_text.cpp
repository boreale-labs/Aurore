// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/platforms/desktop/native_text.hpp>
#include <aurore/platforms/desktop/pair_kerning.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <utility>

#if defined(_WIN32) && !defined(__WINRT__)
#define AURORE_TEXT_DIRECTWRITE
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
//
#include <dwrite_3.h>
#include <map>
#elif defined(__linux__) && !defined(ANDROID) && defined(AURORE_USE_FREETYPE)
#define AURORE_TEXT_FREETYPE
#include <dlfcn.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H
#endif

namespace aurore::native_text
{

bool wanted(const std::vector<std::string>& choices)
{
    // An id of a later version is passed over
    for (auto& id : choices)
    {
        if (id == "system")
            return true;
        if (id == "aurore")
            return false;
    }
    return false;
}

Settings withGnome(Settings settings, std::string_view rendering, std::string_view hinting, std::string_view antialiasing)
{
    if (rendering == "automatic")
    {
        settings.hinting   = Hinting::SLIGHT;
        settings.antialias = true;
        return settings;
    }
    if (hinting == "none")
        settings.hinting = Hinting::NONE;
    else if (hinting == "slight")
        settings.hinting = Hinting::SLIGHT;
    else if (hinting == "medium")
        settings.hinting = Hinting::MEDIUM;
    else if (hinting == "full")
        settings.hinting = Hinting::FULL;
    if (antialiasing == "none")
        settings.antialias = false;
    else if (antialiasing == "grayscale" || antialiasing == "rgba")
        settings.antialias = true;
    return settings;
}

float directWriteCoverage(float coverage, float contrast, float tone)
{
    // The formulas and the constants of a 1.8 gamma are those Microsoft publishes
    // for apps that blend DirectWrite's glyphs themselves (Windows Terminal, MIT:
    // src/renderer/atlas/dwrite_helpers.hlsl)
    const float k = contrast * std::clamp(4.0f * (0.75f - tone), 0.0f, 1.0f);
    const float a = coverage * (k + 1.0f) / (coverage * k + 1.0f);
    const float g = (0.148054421f * tone - 0.894594550f) * a + (1.47590804f * tone - 0.324668258f);
    return std::clamp(a + a * (1.0f - a) * g, 0.0f, 1.0f);
}

#if defined(AURORE_TEXT_DIRECTWRITE)

namespace
{
    // A COM pointer: released when it goes
    template <typename T>
    class Com
    {
      public:
        Com() = default;
        ~Com() { this->reset(); }
        Com(const Com&)            = delete;
        Com& operator=(const Com&) = delete;
        Com(Com&& other) noexcept
            : pointer(std::exchange(other.pointer, nullptr))
        {
        }
        Com& operator=(Com&& other) noexcept
        {
            std::swap(this->pointer, other.pointer);
            return *this;
        }

        void reset()
        {
            if (this->pointer)
                std::exchange(this->pointer, nullptr)->Release();
        }
        T* get() const { return this->pointer; }
        T* operator->() const { return this->pointer; }
        explicit operator bool() const { return this->pointer != nullptr; }
        T** out()
        {
            this->reset();
            return &this->pointer;
        }
        // The same object as another interface; empty when it has not that one
        template <typename U>
        Com<U> as() const
        {
            Com<U> other;
            if (this->pointer)
                this->pointer->QueryInterface(__uuidof(U), reinterpret_cast<void**>(other.out()));
            return other;
        }

      private:
        T* pointer = nullptr;
    };

    // Says to DirectWrite that the font's bytes stay where they are: without an
    // owner it copies them (20 MB for a Chinese font)
    class BytesOwner final : public IUnknown
    {
      public:
        virtual ~BytesOwner() = default;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override
        {
            *out = IsEqualGUID(id, __uuidof(IUnknown)) ? this : nullptr;
            return *out ? S_OK : E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
    };

    // What every font shares, made once and kept until the program ends
    struct System
    {
        Com<IDWriteFactory5> factory; // Windows 10 1703: fonts read from memory
        Com<IDWriteFactory6> variable; // 1803: the axes of a variable font
        Com<IDWriteInMemoryFontFileLoader> loader;
        Com<IDWriteRenderingParams> params;
        float contrast = 1.0f;
        std::string error;

        System()
        {
            HMODULE library = LoadLibraryW(L"dwrite.dll");
            using Create    = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
            auto create     = library ? reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(library, "DWriteCreateFactory"))) : nullptr;
            Com<IUnknown> made;
            if (!create || FAILED(create(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), made.out())))
            {
                this->error = "DirectWrite is not there";
                return;
            }
            this->variable = made.as<IDWriteFactory6>();
            auto found     = made.as<IDWriteFactory5>();
            if (!found || FAILED(found->CreateInMemoryFontFileLoader(this->loader.out()))
                || FAILED(found->RegisterFontFileLoader(this->loader.get())))
            {
                this->error = "DirectWrite is older than Windows 10 1703";
                return;
            }
            if (SUCCEEDED(found->CreateRenderingParams(this->params.out())))
                if (auto grayscale = this->params.as<IDWriteRenderingParams1>())
                    this->contrast = std::clamp(grayscale->GetGrayscaleEnhancedContrast(), 0.0f, 10.0f);
            this->factory = std::move(found);
        }
    };

    System& systemText()
    {
        // Never destroyed: at exit the DLL may be gone before it
        static System* system = new System();
        return *system;
    }

    constexpr int TONES = 8;

    struct Rasterizer
    {
        Com<IDWriteFontFile> file;
        std::map<int, Com<IDWriteFontFace3>> faces; // by optical size, in tenths of a pixel; 0 without that axis
        std::vector<DWRITE_FONT_AXIS_VALUE> axes; // what each face sets
        float opticalMin = 0, opticalMax = 0; // the range of the `opsz` axis
        float contrast = 1.0f;
        int index      = 0;
        std::function<float()> scale;
        std::vector<BYTE> pixels;
        PairKerning kerning;

        IDWriteFontFace3* face(float size)
        {
            // An optical size is the size the text is designed at, whatever the screen's scale
            int key = 0;
            if (this->opticalMax > this->opticalMin)
            {
                float design = size;
                if (float ratio = this->scale ? this->scale() : 1.0f; ratio > 0)
                    design /= ratio;
                key = (int)std::lround(std::clamp(design, this->opticalMin, this->opticalMax) * 10);
            }
            if (auto found = this->faces.find(key); found != this->faces.end())
                return found->second.get();

            Com<IDWriteFontFace3> made;
            auto values = this->axes;
            if (key > 0)
                values.push_back({ DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE, key / 10.0f });
            if (!values.empty())
            {
                Com<IDWriteFontFaceReference1> reference;
                Com<IDWriteFontFace5> varied;
                if (SUCCEEDED(systemText().variable->CreateFontFaceReference(this->file.get(), (UINT32)this->index,
                        DWRITE_FONT_SIMULATIONS_NONE, values.data(), (UINT32)values.size(), reference.out()))
                    && SUCCEEDED(reference->CreateFontFace(varied.out())))
                    made = varied.as<IDWriteFontFace3>();
            }
            else
            {
                BOOL supported                = FALSE;
                UINT32 count                  = 0;
                DWRITE_FONT_FILE_TYPE type    = DWRITE_FONT_FILE_TYPE_UNKNOWN;
                DWRITE_FONT_FACE_TYPE variety = DWRITE_FONT_FACE_TYPE_UNKNOWN;
                IDWriteFontFile* files[]      = { this->file.get() };
                Com<IDWriteFontFace> plain;
                if (SUCCEEDED(this->file->Analyze(&supported, &type, &variety, &count)) && supported && (UINT32)this->index < count
                    && SUCCEEDED(systemText().factory->CreateFontFace(variety, 1, files, (UINT32)this->index, DWRITE_FONT_SIMULATIONS_NONE, plain.out())))
                    made = plain.as<IDWriteFontFace3>();
            }
            return this->faces.emplace(key, std::move(made)).first->second.get();
        }

        // The axes of the font: `weight` on `wght`, and the range of `opsz`
        void readAxes(int weight)
        {
            if (!systemText().variable)
                return;
            Com<IDWriteFontResource> resource;
            if (FAILED(systemText().variable->CreateFontResource(this->file.get(), (UINT32)this->index, resource.out())))
                return;
            std::vector<DWRITE_FONT_AXIS_RANGE> ranges(resource->GetFontAxisCount());
            if (ranges.empty() || FAILED(resource->GetFontAxisRanges(ranges.data(), (UINT32)ranges.size())))
                return;
            for (auto& range : ranges)
            {
                if (range.maxValue <= range.minValue)
                    continue;
                if (range.axisTag == DWRITE_FONT_AXIS_TAG_WEIGHT)
                    this->axes.push_back({ range.axisTag, std::clamp((float)weight, range.minValue, range.maxValue) });
                else if (range.axisTag == DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE)
                {
                    this->opticalMin = range.minValue;
                    this->opticalMax = range.maxValue;
                }
            }
        }

        // The glyph `shift` pixel to the right, as the system would draw it in gray
        bool analyse(int glyph, float size, float shift, Com<IDWriteGlyphRunAnalysis>* out)
        {
            IDWriteFontFace3* face = this->face(size);
            if (!face)
                return false;
            DWRITE_RENDERING_MODE1 mode = DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC;
            DWRITE_GRID_FIT_MODE fit    = DWRITE_GRID_FIT_MODE_DEFAULT;
            if (FAILED(face->GetRecommendedRenderingMode(size, 96, 96, nullptr, FALSE, DWRITE_OUTLINE_THRESHOLD_ANTIALIASED,
                    DWRITE_MEASURING_MODE_NATURAL, systemText().params.get(), &mode, &fit))
                || mode == DWRITE_RENDERING_MODE1_DEFAULT || mode == DWRITE_RENDERING_MODE1_OUTLINE)
                mode = DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC;

            const UINT16 index   = (UINT16)glyph;
            const FLOAT advance  = 0;
            DWRITE_GLYPH_RUN run = {};
            run.fontFace         = face;
            run.fontEmSize       = size;
            run.glyphCount       = 1;
            run.glyphIndices     = &index;
            run.glyphAdvances    = &advance;
            return SUCCEEDED(systemText().factory->CreateGlyphRunAnalysis(&run, nullptr, mode, DWRITE_MEASURING_MODE_NATURAL, fit,
                DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, shift, 0, out->out()));
        }
    };

    // Grayscale text is read from the texture DirectWrite calls aliased
    constexpr DWRITE_TEXTURE_TYPE GRAY = DWRITE_TEXTURE_ALIASED_1x1;

    int measure(void* user, int glyph, float size, float shift, int* x0, int* y0, int* x1, int* y1, float* advance)
    {
        auto* self = static_cast<Rasterizer*>(user);
        Com<IDWriteGlyphRunAnalysis> analysis;
        RECT box = {};
        if (!self->analyse(glyph, size, shift, &analysis) || FAILED(analysis->GetAlphaTextureBounds(GRAY, &box)))
            return 0;
        DWRITE_FONT_METRICS font     = {};
        DWRITE_GLYPH_METRICS metrics = {};
        const UINT16 index           = (UINT16)glyph;
        IDWriteFontFace* face        = self->face(size);
        face->GetMetrics(&font);
        if (font.designUnitsPerEm == 0 || FAILED(face->GetDesignGlyphMetrics(&index, 1, &metrics, FALSE)))
            return 0;
        *x0      = (int)box.left;
        *y0      = (int)box.top;
        *x1      = (int)box.right;
        *y1      = (int)box.bottom;
        *advance = (float)metrics.advanceWidth * size / (float)font.designUnitsPerEm;
        return 1;
    }

    int render(void* user, int glyph, float size, float shift, float tone, unsigned char* output, int width, int height, int stride)
    {
        auto* self = static_cast<Rasterizer*>(user);
        Com<IDWriteGlyphRunAnalysis> analysis;
        RECT box = {};
        if (!self->analyse(glyph, size, shift, &analysis) || FAILED(analysis->GetAlphaTextureBounds(GRAY, &box)))
            return 0;
        if (box.right - box.left != width || box.bottom - box.top != height)
            return 0;
        self->pixels.resize((size_t)width * (size_t)height);
        if (FAILED(analysis->CreateAlphaTexture(GRAY, &box, self->pixels.data(), (UINT32)self->pixels.size())))
            return 0;
        unsigned char blended[256];
        for (int i = 0; i < 256; i++)
            blended[i] = (unsigned char)std::lround(directWriteCoverage((float)i / 255.0f, self->contrast, tone) * 255.0f);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                output[y * stride + x] = blended[self->pixels[(size_t)(y * width + x)]];
        return 1;
    }

    float kern(void* user, int left, int right, float size)
    {
        return static_cast<Rasterizer*>(user)->kerning(left, right) * size;
    }

    void destroy(void* user)
    {
        delete static_cast<Rasterizer*>(user);
    }
} // namespace

const char* name()
{
    return "DirectWrite";
}

Settings systemSettings()
{
    return {};
}

std::optional<NVGfontRasterizer> create(const Font& font, std::string* why)
{
    auto fail = [why](std::string reason)
    {
        if (why)
            *why = std::move(reason);
        return std::nullopt;
    };
    static BytesOwner owner;
    System& system = systemText();
    if (!system.factory)
        return fail(system.error);

    auto self      = std::make_unique<Rasterizer>();
    self->index    = font.face;
    self->scale    = font.scale;
    self->contrast = system.contrast;
    self->kerning  = PairKerning(font.data, font.size, font.face);
    if (!font.data || font.size > UINT32_MAX
        || FAILED(system.loader->CreateInMemoryFontFileReference(system.factory.get(), font.data, (UINT32)font.size, &owner, self->file.out())))
        return fail("DirectWrite cannot read the font's bytes");
    self->readAxes(font.weight);
    if (!self->face(14 * (font.scale ? font.scale() : 1.0f)))
        return fail("DirectWrite cannot open the font");

    // DirectWrite puts its glyphs at quarters of a pixel
    const auto kerning = self->kerning.empty() ? nullptr : kern;
    return NVGfontRasterizer { self.release(), 4, 0, TONES, measure, render, kerning, destroy };
}

#elif defined(AURORE_TEXT_FREETYPE)

namespace
{
    struct Library
    {
        FT_Library handle = nullptr;
        Library()
        {
            if (FT_Init_FreeType(&this->handle) != 0)
                this->handle = nullptr;
        }
        ~Library()
        {
            if (this->handle)
                FT_Done_FreeType(this->handle);
        }
    };

    struct Rasterizer
    {
        std::shared_ptr<Library> library; // shared by the fonts, gone with the last
        FT_Face face = nullptr;
        Settings settings;
        FT_F26Dot6 size = 0;
        std::vector<unsigned char> bits; // a line of text without gray
        PairKerning kerning;

        ~Rasterizer()
        {
            if (this->face)
                FT_Done_Face(this->face);
        }

        // Between pixels when the hinting leaves widths alone, as GTK and Qt do
        bool fractional() const { return this->settings.hinting == Hinting::NONE || this->settings.hinting == Hinting::SLIGHT; }

        // The flags cairo, GTK's text and Qt give FreeType for these settings
        FT_Int32 flags() const
        {
            FT_Int32 flags = FT_LOAD_NO_BITMAP;
            if (this->settings.hinting == Hinting::NONE)
                return flags | FT_LOAD_NO_HINTING;
            if (this->settings.autohint)
                flags |= FT_LOAD_FORCE_AUTOHINT;
            if (!this->settings.antialias)
                return flags | FT_LOAD_TARGET_MONO;
            return flags | (this->settings.hinting == Hinting::SLIGHT ? FT_LOAD_TARGET_LIGHT : FT_LOAD_TARGET_NORMAL);
        }

        // Loads the glyph's outline, `shift` pixel to the right, and says the pixels it covers
        bool load(int glyph, float pixels, float shift, FT_BBox* box)
        {
            const FT_F26Dot6 wanted = std::lround(pixels * 64.0f);
            if (wanted != this->size)
            {
                if (FT_Set_Char_Size(this->face, 0, wanted, 72, 72) != 0)
                    return false;
                this->size = wanted;
            }
            if (FT_Load_Glyph(this->face, (FT_UInt)glyph, this->flags()) != 0 || this->face->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
                return false;
            FT_Outline* outline = &this->face->glyph->outline;
            FT_Outline_Translate(outline, std::lround(shift * 64.0f), 0);
            FT_Outline_Get_CBox(outline, box);
            box->xMin = box->xMin >> 6;
            box->yMin = box->yMin >> 6;
            box->xMax = (box->xMax + 63) >> 6;
            box->yMax = (box->yMax + 63) >> 6;
            return true;
        }
    };

    int measure(void* user, int glyph, float size, float shift, int* x0, int* y0, int* x1, int* y1, float* advance)
    {
        auto* self  = static_cast<Rasterizer*>(user);
        FT_BBox box = {};
        if (!self->load(glyph, size, shift, &box))
            return 0;
        *x0      = (int)box.xMin;
        *y0      = (int)-box.yMax;
        *x1      = (int)box.xMax;
        *y1      = (int)-box.yMin;
        *advance = self->fractional() ? (float)self->face->glyph->linearHoriAdvance / 65536.0f : (float)self->face->glyph->advance.x / 64.0f;
        if (self->settings.likeQt) // it counts in 1/64 of a pixel
            *advance = std::floor(*advance * 64.0f) / 64.0f;
        return 1;
    }

    int render(void* user, int glyph, float size, float shift, float, unsigned char* output, int width, int height, int stride)
    {
        auto* self  = static_cast<Rasterizer*>(user);
        FT_BBox box = {};
        if (!self->load(glyph, size, shift, &box) || box.xMax - box.xMin != width || box.yMax - box.yMin != height)
            return 0;
        FT_Outline* outline = &self->face->glyph->outline;
        FT_Outline_Translate(outline, -box.xMin * 64, -box.yMin * 64);
        FT_Bitmap bitmap = {};
        bitmap.width     = (unsigned)width;
        bitmap.rows      = (unsigned)height;
        if (self->settings.antialias)
        {
            bitmap.buffer     = output;
            bitmap.pitch      = stride;
            bitmap.pixel_mode = FT_PIXEL_MODE_GRAY;
            bitmap.num_grays  = 256;
            return FT_Outline_Get_Bitmap(self->library->handle, outline, &bitmap) == 0;
        }
        bitmap.pitch      = (width + 7) / 8;
        bitmap.pixel_mode = FT_PIXEL_MODE_MONO;
        self->bits.assign((size_t)bitmap.pitch * (size_t)height, 0);
        bitmap.buffer = self->bits.data();
        if (FT_Outline_Get_Bitmap(self->library->handle, outline, &bitmap) != 0)
            return 0;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++)
                output[y * stride + x] = (self->bits[(size_t)(y * bitmap.pitch + x / 8)] & (0x80 >> (x % 8))) ? 255 : 0;
        return 1;
    }

    float kern(void* user, int left, int right, float size)
    {
        auto* self         = static_cast<Rasterizer*>(user);
        const float pixels = self->kerning(left, right) * size;
        return self->settings.likeQt ? std::round(pixels * 64.0f) / 64.0f : pixels;
    }

    void destroy(void* user)
    {
        delete static_cast<Rasterizer*>(user);
    }

    void setWeight(FT_Library library, FT_Face face, int weight)
    {
        FT_MM_Var* axes = nullptr;
        if (!FT_HAS_MULTIPLE_MASTERS(face) || FT_Get_MM_Var(face, &axes) != 0)
            return;
        std::vector<FT_Fixed> values(axes->num_axis);
        bool found = false;
        if (FT_Get_Var_Design_Coordinates(face, axes->num_axis, values.data()) == 0)
        {
            for (FT_UInt i = 0; i < axes->num_axis; i++)
            {
                const FT_Var_Axis& axis = axes->axis[i];
                if (axis.tag != FT_MAKE_TAG('w', 'g', 'h', 't'))
                    continue;
                values[i] = std::clamp((FT_Fixed)weight * 65536, axis.minimum, axis.maximum);
                found     = true;
            }
        }
        if (found)
            FT_Set_Var_Design_Coordinates(face, axes->num_axis, values.data());
        FT_Done_MM_Var(library, axes);
    }
} // namespace

const char* name()
{
    return "FreeType";
}

Settings systemSettings()
{
    Settings settings;
    // Opened when there, as desktop_font.cpp does for the fonts
    static void* library = dlopen("libfontconfig.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!library)
        return settings;

    using Parse      = void* (*)(const unsigned char*);
    using Substitute = int (*)(void*, void*, int);
    using Defaults   = void (*)(void*);
    using Match      = void* (*)(void*, void*, int*);
    using GetInteger = int (*)(void*, const char*, int, int*);
    using Destroy    = void (*)(void*);
    auto parse       = (Parse)dlsym(library, "FcNameParse");
    auto substitute  = (Substitute)dlsym(library, "FcConfigSubstitute");
    auto defaults    = (Defaults)dlsym(library, "FcDefaultSubstitute");
    auto match       = (Match)dlsym(library, "FcFontMatch");
    auto getInteger  = (GetInteger)dlsym(library, "FcPatternGetInteger");
    auto getBool     = (GetInteger)dlsym(library, "FcPatternGetBool");
    auto destroy     = (Destroy)dlsym(library, "FcPatternDestroy");
    if (!parse || !substitute || !defaults || !match || !getInteger || !getBool || !destroy)
        return settings;

    void* pattern = parse((const unsigned char*)"sans-serif");
    if (!pattern)
        return settings;
    substitute(nullptr, pattern, 0); // FcMatchPattern
    defaults(pattern);
    int result = 0;
    void* font = match(nullptr, pattern, &result);
    destroy(pattern);
    if (!font)
        return settings;

    int value = 0;
    if (getBool(font, "antialias", 0, &value) == 0)
        settings.antialias = value != 0;
    if (getBool(font, "autohint", 0, &value) == 0)
        settings.autohint = value != 0;
    if (getInteger(font, "hintstyle", 0, &value) == 0)
        settings.hinting = value <= 0 ? Hinting::NONE : value == 1 ? Hinting::SLIGHT
            : value == 2                                           ? Hinting::MEDIUM
                                                                   : Hinting::FULL;
    if (getBool(font, "hinting", 0, &value) == 0 && !value)
        settings.hinting = Hinting::NONE;
    destroy(font);
    return settings;
}

std::optional<NVGfontRasterizer> create(const Font& font, std::string* why)
{
    auto fail = [why](std::string reason)
    {
        if (why)
            *why = std::move(reason);
        return std::nullopt;
    };
    static std::weak_ptr<Library> shared;
    auto library = shared.lock();
    if (!library)
        shared = library = std::make_shared<Library>();
    if (!library->handle)
        return fail("FreeType could not start");

    auto self      = std::make_unique<Rasterizer>();
    self->library  = library;
    self->settings = font.settings;
    if (!font.data || FT_New_Memory_Face(library->handle, font.data, (FT_Long)font.size, font.face, &self->face) != 0)
        return fail("FreeType cannot open the font");
    if (!FT_IS_SCALABLE(self->face))
        return fail("a font of bitmaps");
    setWeight(library->handle, self->face, font.weight);
    self->kerning = PairKerning(font.data, font.size, font.face);

    const int subpixel = self->fractional() ? 4 : 1, before = self->settings.likeQt;
    const auto kerning = self->kerning.empty() ? nullptr : kern;
    return NVGfontRasterizer { self.release(), subpixel, before, 1, measure, render, kerning, destroy };
}

#else

const char* name()
{
    return nullptr;
}

Settings systemSettings()
{
    return {};
}

std::optional<NVGfontRasterizer> create(const Font&, std::string* why)
{
    if (why)
        *why = "this build has no system rasterizer";
    return std::nullopt;
}

#endif

} // namespace aurore::native_text
