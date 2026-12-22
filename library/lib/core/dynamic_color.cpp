// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/dynamic_color.hpp>

#include <aurore/core/system_appearance.hpp>

#include <algorithm>
#include <cmath>

namespace aurore
{

namespace
{
    constexpr double PI = 3.14159265358979323846;

    // D65 white, the viewing conditions of Material's HCT: 50 L* background,
    // average surround, no discounting, adapting luminance 200/pi * Y(50 L*)/100
    constexpr double WHITE[3] = { 95.047, 100.0, 108.883 };

    constexpr double SRGB_TO_XYZ[3][3] = {
        { 0.41233895, 0.35762064, 0.18051042 },
        { 0.2126, 0.7152, 0.0722 },
        { 0.01932141, 0.11916382, 0.95034478 },
    };
    constexpr double XYZ_TO_SRGB[3][3] = {
        { 3.2413774792388685, -1.5376652402851851, -0.49885366846268053 },
        { -0.9691452513005321, 1.8758853451067872, 0.04156585616912061 },
        { 0.05562093689691305, -0.20395524564742123, 1.0571799111220335 },
    };
    constexpr double XYZ_TO_CAM16[3][3] = {
        { 0.401288, 0.650173, -0.051461 },
        { -0.250268, 1.204414, 0.045854 },
        { -0.002079, 0.048952, 0.953127 },
    };
    constexpr double CAM16_TO_XYZ[3][3] = {
        { 1.8620678, -1.0112547, 0.14918678 },
        { 0.38752654, 0.62144744, -0.00897398 },
        { -0.0158415, -0.03412294, 1.0499644 },
    };

    double yFromLstar(double l)
    {
        const double e = 216.0 / 24389.0, k = 24389.0 / 27.0;
        double ft  = (l + 16.0) / 116.0;
        double ft3 = ft * ft * ft;
        return 100.0 * (ft3 > e ? ft3 : (116.0 * ft - 16.0) / k);
    }

    double lstarFromY(double y)
    {
        const double e = 216.0 / 24389.0, k = 24389.0 / 27.0;
        double yn = y / 100.0;
        return yn <= e ? k * yn : 116.0 * std::cbrt(yn) - 16.0;
    }

    double linearize(double v) // 0-1 -> 0-100
    {
        return (v <= 0.040449936 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4)) * 100.0;
    }

    double delinearize(double v) // 0-100 -> 0-1
    {
        v /= 100.0;
        return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
    }

    uint32_t packLinear(const double lin[3])
    {
        auto byte = [](double v)
        { return (uint32_t)std::clamp((int)std::lround(delinearize(v) * 255.0), 0, 255); };
        return (byte(lin[0]) << 16) | (byte(lin[1]) << 8) | byte(lin[2]);
    }

    struct Viewing
    {
        double n, aw, nbb, ncb, c, nc, fl, z;
        double rgbD[3];
    };

    const Viewing& viewing()
    {
        static const Viewing v = []
        {
            Viewing v {};
            double la = 200.0 / PI * yFromLstar(50.0) / 100.0;
            v.n       = yFromLstar(50.0) / WHITE[1];
            double rgbW[3];
            for (int i = 0; i < 3; i++)
                rgbW[i] = XYZ_TO_CAM16[i][0] * WHITE[0] + XYZ_TO_CAM16[i][1] * WHITE[1] + XYZ_TO_CAM16[i][2] * WHITE[2];
            double f = 0.8 + 2.0 / 10.0; // average surround
            v.c      = 0.59 + (0.69 - 0.59) * std::clamp((f - 0.9) * 10.0, 0.0, 1.0);
            v.nc     = f;
            double d = std::clamp(f * (1.0 - (1.0 / 3.6) * std::exp((-la - 42.0) / 92.0)), 0.0, 1.0);
            for (int i = 0; i < 3; i++)
                v.rgbD[i] = d * (WHITE[1] / rgbW[i]) + 1.0 - d;
            double k  = 1.0 / (5.0 * la + 1.0);
            double k4 = k * k * k * k;
            v.fl      = k4 * la + 0.1 * (1.0 - k4) * (1.0 - k4) * std::cbrt(5.0 * la);
            v.nbb = v.ncb = 0.725 / std::pow(v.n, 0.2);
            double a[3];
            for (int i = 0; i < 3; i++)
            {
                double adapted = std::pow(v.fl * v.rgbD[i] * rgbW[i] / 100.0, 0.42);
                a[i]           = 400.0 * adapted / (adapted + 27.13);
            }
            v.aw = (40.0 * a[0] + 20.0 * a[1] + a[2]) / 20.0 * v.nbb;
            v.z  = 1.48 + std::sqrt(v.n);
            return v;
        }();
        return v;
    }

    // CAM16 hue and chroma of an sRGB colour
    void cam16(uint32_t rgb, double& hue, double& chroma)
    {
        const Viewing& vc = viewing();
        double lin[3]     = { linearize(((rgb >> 16) & 0xFF) / 255.0), linearize(((rgb >> 8) & 0xFF) / 255.0), linearize((rgb & 0xFF) / 255.0) };
        double xyz[3];
        for (int i = 0; i < 3; i++)
            xyz[i] = SRGB_TO_XYZ[i][0] * lin[0] + SRGB_TO_XYZ[i][1] * lin[1] + SRGB_TO_XYZ[i][2] * lin[2];
        double a[3];
        for (int i = 0; i < 3; i++)
        {
            double c       = XYZ_TO_CAM16[i][0] * xyz[0] + XYZ_TO_CAM16[i][1] * xyz[1] + XYZ_TO_CAM16[i][2] * xyz[2];
            double adapted = std::pow(vc.fl * std::fabs(vc.rgbD[i] * c) / 100.0, 0.42);
            a[i]           = (c < 0 ? -1.0 : 1.0) * 400.0 * adapted / (adapted + 27.13);
        }
        double ca = (11.0 * a[0] + -12.0 * a[1] + a[2]) / 11.0;
        double cb = (a[0] + a[1] - 2.0 * a[2]) / 9.0;
        double u  = (20.0 * a[0] + 20.0 * a[1] + 21.0 * a[2]) / 20.0;
        double p2 = (40.0 * a[0] + 20.0 * a[1] + a[2]) / 20.0;
        hue       = std::atan2(cb, ca) * 180.0 / PI;
        if (hue < 0)
            hue += 360.0;
        double j        = 100.0 * std::pow(p2 * vc.nbb / vc.aw, vc.c * vc.z);
        double huePrime = hue < 20.14 ? hue + 360.0 : hue;
        double eHue     = 0.25 * (std::cos(huePrime * PI / 180.0 + 2.0) + 3.8);
        double p1       = 50000.0 / 13.0 * eHue * vc.nc * vc.ncb;
        double t        = p1 * std::hypot(ca, cb) / (u + 0.305);
        double alpha    = std::pow(t, 0.9) * std::pow(1.64 - std::pow(0.29, vc.n), 0.73);
        chroma          = alpha * std::sqrt(j / 100.0);
    }

    // CAM16 (J, C, h) to linear sRGB (0-100 per channel, unclamped)
    void fromCam16(double j, double c, double h, double lin[3])
    {
        const Viewing& vc = viewing();
        double alpha      = (c == 0 || j == 0) ? 0 : c / std::sqrt(j / 100.0);
        double t          = std::pow(alpha / std::pow(1.64 - std::pow(0.29, vc.n), 0.73), 1.0 / 0.9);
        double hRad       = h * PI / 180.0;
        double eHue       = 0.25 * (std::cos(hRad + 2.0) + 3.8);
        double ac         = vc.aw * std::pow(j / 100.0, 1.0 / (vc.c * vc.z));
        double p1         = 50000.0 / 13.0 * eHue * vc.nc * vc.ncb;
        double p2         = ac / vc.nbb;
        double hSin = std::sin(hRad), hCos = std::cos(hRad);
        double gamma = 23.0 * (p2 + 0.305) * t / (23.0 * p1 + 11.0 * t * hCos + 108.0 * t * hSin);
        double a = gamma * hCos, b = gamma * hSin;
        double adapted[3] = { (460.0 * p2 + 451.0 * a + 288.0 * b) / 1403.0, (460.0 * p2 - 891.0 * a - 261.0 * b) / 1403.0,
            (460.0 * p2 - 220.0 * a - 6300.0 * b) / 1403.0 };
        double rgbF[3];
        for (int i = 0; i < 3; i++)
        {
            double base = std::max(0.0, 27.13 * std::fabs(adapted[i]) / (400.0 - std::fabs(adapted[i])));
            double c2   = (adapted[i] < 0 ? -1.0 : 1.0) * 100.0 / vc.fl * std::pow(base, 1.0 / 0.42);
            rgbF[i]     = c2 / vc.rgbD[i];
        }
        double xyz[3];
        for (int i = 0; i < 3; i++)
            xyz[i] = CAM16_TO_XYZ[i][0] * rgbF[0] + CAM16_TO_XYZ[i][1] * rgbF[1] + CAM16_TO_XYZ[i][2] * rgbF[2];
        for (int i = 0; i < 3; i++)
            lin[i] = XYZ_TO_SRGB[i][0] * xyz[0] + XYZ_TO_SRGB[i][1] * xyz[1] + XYZ_TO_SRGB[i][2] * xyz[2];
    }

    // The colour of this chroma at this tone, or nothing when it is out of gamut
    std::optional<uint32_t> solve(double hue, double chroma, double tone)
    {
        double y = yFromLstar(tone);
        double j = std::sqrt(y) * 11.0;
        for (int i = 0; i < 20; i++)
        {
            double lin[3];
            fromCam16(j, chroma, hue, lin);
            double fnj = 0.2126 * lin[0] + 0.7152 * lin[1] + 0.0722 * lin[2];
            if (std::fabs(fnj - y) < 0.002)
            {
                // Only the converged colour has to be inside the gamut (a little
                // slack at the edge: the clamp absorbs it)
                for (double v : lin)
                    if (!(v >= -1.0 && v <= 101.0))
                        return std::nullopt;
                return packLinear(lin);
            }
            if (fnj <= 0)
                return std::nullopt;
            j -= (fnj - y) * j / (2.0 * fnj);
        }
        return std::nullopt;
    }

    uint32_t gray(double tone)
    {
        double lin[3] = { yFromLstar(tone), yFromLstar(tone), yFromLstar(tone) };
        return packLinear(lin);
    }
}

Hct hctFromRgb(uint32_t rgb)
{
    Hct hct;
    cam16(rgb, hct.hue, hct.chroma);
    double y = 0.2126 * linearize(((rgb >> 16) & 0xFF) / 255.0) + 0.7152 * linearize(((rgb >> 8) & 0xFF) / 255.0)
        + 0.0722 * linearize((rgb & 0xFF) / 255.0);
    hct.tone = lstarFromY(y);
    return hct;
}

uint32_t rgbFromHct(double hue, double chroma, double tone)
{
    hue = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0);
    if (chroma < 0.0001 || tone < 0.0001 || tone > 99.9999)
        return gray(std::clamp(tone, 0.0, 100.0));
    tone = std::clamp(tone, 0.0, 100.0);
    if (auto exact = solve(hue, chroma, tone))
        return *exact;
    // Out of gamut: the most chroma that fits, at this hue and tone
    double low = 0.0, high = chroma;
    uint32_t best = gray(tone);
    for (int i = 0; i < 24; i++)
    {
        double mid = (low + high) / 2.0;
        if (auto fit = solve(hue, mid, tone))
        {
            best = *fit;
            low  = mid;
        }
        else
            high = mid;
    }
    return best;
}

CorePalette::CorePalette(uint32_t seed)
    : accent1(0, 0)
    , accent2(0, 0)
    , neutral1(0, 0)
    , neutral2(0, 0)
{
    Hct hct        = hctFromRgb(seed);
    this->accent1  = TonalPalette(hct.hue, std::max(48.0, hct.chroma));
    this->accent2  = TonalPalette(hct.hue, 16.0);
    this->neutral1 = TonalPalette(hct.hue, 4.0);
    this->neutral2 = TonalPalette(hct.hue, 8.0);
}

DynamicScheme dynamicScheme(const CorePalette& p, bool dark)
{
    DynamicScheme s;
    s.primary              = p.accent1.tone(dark ? 80 : 40);
    s.onPrimary            = p.accent1.tone(dark ? 20 : 100);
    s.primaryContainer     = p.accent1.tone(dark ? 30 : 90);
    s.onPrimaryContainer   = p.accent1.tone(dark ? 90 : 10);
    s.secondary            = p.accent2.tone(dark ? 80 : 40);
    s.onSecondary          = p.accent2.tone(dark ? 20 : 100);
    s.secondaryContainer   = p.accent2.tone(dark ? 30 : 90);
    s.onSecondaryContainer = p.accent2.tone(dark ? 90 : 10);
    s.background           = p.neutral1.tone(dark ? 6 : 98);
    s.surface              = p.neutral1.tone(dark ? 12 : 94);
    s.surfaceHighest       = p.neutral1.tone(dark ? 22 : 90);
    s.onSurface            = p.neutral1.tone(dark ? 90 : 10);
    s.onSurfaceVariant     = p.neutral2.tone(dark ? 80 : 30);
    s.outline              = p.neutral2.tone(dark ? 60 : 50);
    s.outlineVariant       = p.neutral2.tone(dark ? 30 : 80);
    s.inverseSurface       = p.neutral1.tone(dark ? 90 : 20);
    s.inverseOnSurface     = p.neutral1.tone(dark ? 20 : 95);
    s.inversePrimary       = p.accent1.tone(dark ? 40 : 80);
    s.error                = baselineScheme(dark).error;
    s.errorContainer       = baselineScheme(dark).errorContainer;
    return s;
}

const DynamicScheme& baselineScheme(bool dark)
{
    static const DynamicScheme light {
        .primary              = 0x6750A4,
        .onPrimary            = 0xFFFFFF,
        .primaryContainer     = 0xEADDFF,
        .onPrimaryContainer   = 0x21005D,
        .secondary            = 0x625B71,
        .onSecondary          = 0xFFFFFF,
        .secondaryContainer   = 0xE8DEF8,
        .onSecondaryContainer = 0x1D192B,
        .background           = 0xFEF7FF,
        .surface              = 0xF3EDF7,
        .surfaceHighest       = 0xE6E0E9,
        .onSurface            = 0x1D1B20,
        .onSurfaceVariant     = 0x49454F,
        .outline              = 0x79747E,
        .outlineVariant       = 0xCAC4D0,
        .inverseSurface       = 0x322F35,
        .inverseOnSurface     = 0xF5EFF7,
        .inversePrimary       = 0xD0BCFF,
        .error                = 0xB3261E,
        .errorContainer       = 0xF9DEDC,
    };
    static const DynamicScheme night {
        .primary              = 0xD0BCFF,
        .onPrimary            = 0x381E72,
        .primaryContainer     = 0x4F378B,
        .onPrimaryContainer   = 0xEADDFF,
        .secondary            = 0xCCC2DC,
        .onSecondary          = 0x332D41,
        .secondaryContainer   = 0x4A4458,
        .onSecondaryContainer = 0xE8DEF8,
        .background           = 0x141218,
        .surface              = 0x211F26,
        .surfaceHighest       = 0x36343B,
        .onSurface            = 0xE6E0E9,
        .onSurfaceVariant     = 0xCAC4D0,
        .outline              = 0x938F99,
        .outlineVariant       = 0x49454F,
        .inverseSurface       = 0xE6E0E9,
        .inverseOnSurface     = 0x322F35,
        .inversePrimary       = 0x6750A4,
        .error                = 0xF2B8B5,
        .errorContainer       = 0x8C1D18,
    };
    return dark ? night : light;
}

std::string schemeThemeText(const DynamicScheme& s, bool dark)
{
    // `ink` at an opacity, as the format writes it, or flat on `under`
    const auto alpha = [](uint32_t ink, double opacity)
    {
        static constexpr char HEX[] = "0123456789abcdef";
        const auto byte             = (uint32_t)std::lround(opacity * 255);
        return colorText(ink) + HEX[byte >> 4] + HEX[byte & 15];
    };
    const auto flat = [](uint32_t ink, uint32_t under, double opacity)
    {
        uint32_t out = 0;
        for (int shift : { 16, 8, 0 })
            out |= (uint32_t)std::lround(((ink >> shift) & 0xFF) * opacity + ((under >> shift) & 0xFF) * (1 - opacity)) << shift;
        return colorText(out);
    };
    const std::string quiet = colorText(s.onSurfaceVariant), line = colorText(s.outlineVariant), off = flat(s.onSurface, s.background, 0.38);
    const std::pair<const char*, std::string> keys[] = {
        { "accent", colorText(s.primary) },
        { "background", colorText(s.background) },
        { "surface", colorText(s.surface) },
        { "text", colorText(s.onSurface) },
        { "danger", colorText(s.error) },
        { "cadran/surf2", colorText(s.surfaceHighest) },
        { "aurore/sidebar/background", colorText(s.surface) },
        { "aurore/text_secondary", quiet },
        { "aurore/header/subtitle", quiet },
        { "aurore/list/listItem_value_color", quiet },
        { "cadran/text2", quiet },
        { "cadran/text3", quiet },
        { "aurore/text_disabled", off },
        { "cadran/text_off", off },
        { "aurore/sidebar/separator", line },
        { "aurore/applet_frame/separator", line },
        { "aurore/header/border", line },
        { "cadran/line", line },
        { "aurore/button/default_enabled_background", colorText(s.secondaryContainer) },
        { "aurore/button/default_enabled_text", colorText(s.onSecondaryContainer) },
        { "aurore/button/default_disabled_background", alpha(s.onSurface, 0.12) },
        { "aurore/button/default_disabled_text", alpha(s.onSurface, 0.38) },
        { "aurore/button/primary_enabled_text", colorText(s.onPrimary) },
        { "cadran/navy", colorText(s.onPrimary) },
        { "aurore/button/primary_disabled_background", alpha(s.onSurface, 0.1) },
        { "aurore/button/primary_disabled_text", alpha(s.onSurfaceVariant, 0.38) },
        { "aurore/button/highlight_enabled_text", colorText(s.primary) },
        { "aurore/button/highlight_disabled_text", alpha(s.onSurfaceVariant, 0.38) },
        { "aurore/button/enabled_border_color", line },
        { "aurore/button/disabled_border_color", alpha(s.outlineVariant, 0.1) },
        { "aurore/backdrop", "#00000052" },
        { "aurore/highlight/color1", colorText(s.secondary) },
        { "aurore/highlight/color2", colorText(s.secondary) },
        { "aurore/highlight/inner", colorText(s.onSecondary) },
        { "cadran/hl1", colorText(s.secondary) },
        { "cadran/hl2", colorText(s.secondary) },
        { "cadran/coral", colorText(s.error) },
        { "cadran/coral_soft", colorText(s.errorContainer) },
        { "aurore/notification/background", colorText(s.inverseSurface) },
        { "aurore/notification/text", colorText(s.inverseOnSurface) },
        { "aurore/notification/action", colorText(s.inversePrimary) },
        { "cadran/rail_active", colorText(s.secondaryContainer) },
        { "cadran/glow", "#00000000" },
        { "cadran/bar", colorText(s.outline) },
        { "cadran/bar_today", quiet },
        { "aurore/dialog/border", "#00000000" },
    };
    std::string text = dark ? "[dark]\n" : "[light]\n";
    for (const auto& [key, value] : keys)
        text += std::string(key) + " = " + value + "\n";
    return text;
}

std::string dynamicThemeText(uint32_t seed)
{
    const CorePalette palette(seed);
    return "schema = 1\nname = Dynamic colour\n" + schemeThemeText(dynamicScheme(palette, false), false)
        + schemeThemeText(dynamicScheme(palette, true), true);
}

uint32_t standaloneAccent(uint32_t rgb, bool dark)
{
    double c[3];
    for (int i = 0; i < 3; i++)
    {
        const double v = ((rgb >> (16 - 8 * i)) & 0xff) / 255.0;
        c[i]           = v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    }
    // OKLab (Björn Ottosson), there and back
    const double l = std::cbrt(0.4122214708 * c[0] + 0.5363325363 * c[1] + 0.0514459929 * c[2]);
    const double m = std::cbrt(0.2119034982 * c[0] + 0.6806995451 * c[1] + 0.1073969566 * c[2]);
    const double s = std::cbrt(0.0883024619 * c[0] + 0.2817188376 * c[1] + 0.6299787005 * c[2]);
    double L       = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    const double a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const double b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    L              = dark ? std::max(L, 0.85) : std::min(L, 0.5);

    const double l3 = std::pow(L + 0.3963377774 * a + 0.2158037573 * b, 3);
    const double m3 = std::pow(L - 0.1055613458 * a - 0.0638541728 * b, 3);
    const double s3 = std::pow(L - 0.0894841775 * a - 1.2914855480 * b, 3);
    const double out[3] { 4.0767416621 * l3 - 3.3077115913 * m3 + 0.2309699292 * s3,
        -1.2684380046 * l3 + 2.6097574011 * m3 - 0.3413193965 * s3,
        -0.0041960863 * l3 - 0.7034186147 * m3 + 1.7076147010 * s3 };
    uint32_t result = 0;
    for (const double linear : out)
    {
        const double v = std::clamp(linear, 0.0, 1.0);
        result         = result << 8 | (uint32_t)std::lround(255 * (v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055));
    }
    return result;
}

std::optional<AccentShades> accentShadesFromWindows(const uint8_t* bytes, size_t size)
{
    if (bytes == nullptr || size != 32)
        return std::nullopt;
    AccentShades shades;
    for (size_t i = 0; i < 7; i++)
    {
        const uint8_t* c = bytes + i * 4;
        if (c[3] == 0)
            return std::nullopt;
        shades.colors[i] = ((uint32_t)c[0] << 16) | ((uint32_t)c[1] << 8) | c[2];
    }
    return shades;
}

} // namespace aurore
