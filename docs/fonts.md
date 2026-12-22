# Fonts

Labels are drawn with nanovg's fontstash: a font for the text, and fallback fonts it looks a character up in when the text font has none (one level deep, in the order they were added).

A line is 1 em tall whatever the font, times the label's `lineHeight`, and the font's own height (its ascent and descent) is centred on it, as GTK, Qt and a browser do: a label is laid out the same with every font, and its text sits where the system would put it.

## On the Switch

The system's shared fonts, mapped by `pl`: the standard one (Latin, Japanese), Simplified and Traditional Chinese, Korean, and the button symbols (`NintendoExt`). Nothing is bundled but the Material icons (`resources/material`), Cadran's Sora and the bold behind it (below). An app's build may leave out the desktop fonts below from its romfs (`font/aurore_text.ttf`, `font/aurore_buttons.ttf`), as the demo and the template do.

## Everywhere else

The `DesktopFontLoader` (desktop, Android, iOS, PS4, PS Vita, the web) loads, in this order:

| Font name | From | |
|---|---|---|
| `FONT_REGULAR` | the app's `font/font.ttf` (`FontLoader::USER_FONT_PATH`), else `font/aurore_text.ttf` | Inter 4.001, regular (SIL OFL 1.1): Latin, Greek, Cyrillic, their symbols |
| `FONT_SWITCH_ICONS` | the app's `font/icon.ttf` (`USER_ICON_PATH`), else `font/aurore_buttons.ttf` | PromptFont 1.15.0's buttons (SIL OFL 1.1) at the Switch's code points |
| `FONT_JAPANESE`, `FONT_CHINESE_SIMPLIFIED`, `FONT_CHINESE_TRADITIONAL`, `FONT_KOREAN_REGULAR` | the app's `font/cjk.ttc` (or `.ttf`, `.otf`), else the system's | see below |
| `FONT_EMOJI` | `USER_EMOJI_PATH`; with FreeType, the system's colour emoji font when it is empty | |
| `FONT_MATERIAL_ICONS` | `resources/material` | Material Icons (Apache 2.0) |

The buttons come before the other fallbacks: their code points are in the private use area, where a system font may have something else.

### The buttons

`aurore_buttons.ttf` has the glyphs at the code points of the Switch's shared font, so that a string written for the console, `aurore::Hint::getKeyIcon()` or `" OK"`, draws the same button everywhere:

| Code point | Button | Code point | Button |
|---|---|---|---|
| U+E0E0 | A | U+E0EF | + |
| U+E0E1 | B | U+E0F0 | − |
| U+E0E2 | X | U+E0F3 | power |
| U+E0E3 | Y | U+E0F4 | HOME |
| U+E0E4 | L | U+E0F5 | capture |
| U+E0E5 | R | U+E100 | stick |
| U+E0E6 | ZL | U+E101, U+E102 | left, right stick |
| U+E0E7 | ZR | U+E103 | stick pressed |
| U+E0E8, U+E0E9 | SL, SR | U+E104, U+E105 | left, right stick pressed |
| U+E0EA | the four buttons | U+E130 | brightness |
| U+E0EB | D-pad up | U+E13C | volume |
| U+E0EC | D-pad down | U+E150 | ! |
| U+E0ED | D-pad left | U+E152 | ? |
| U+E0EE | D-pad right | U+E153 | i |

The other glyph sets of the hints ([profiles.md](profiles.md), `[behavior] glyphs`) sit in the same font at the Switch's code point plus an offset: PlayStation +0x200 (U+E2E0 is ✕), Xbox +0x400 (U+E4E0 is A), keyboard +0x600 (U+E6E0 is Enter). Only the buttons that differ are there (`SET_BUTTONS`); the others use the Switch's. `glyphFor()` (`aurore/core/glyphs.hpp`) and `SET_OFFSETS` agree on the offsets.

The table is `BUTTONS` in `tools/gen/make_fonts.py`, which makes the fonts from Inter's and PromptFont's releases:

```sh
python3 tools/gen/make_fonts.py Inter[opsz,wght].ttf promptfont.ttf resources/font
```

They have the vertical metrics of the Switch's fonts (ascender 0.88 em, descender 0.12 em): fontstash places the baseline from them, so a line sits where it does on the console. A code point not in the table falls through to the next fonts (the Material icons have some of the same code points): add it there, from PromptFont's glyphs, and make the font again.

### Chinese, Japanese and Korean

The text font has no han, kana or hangul, and a font that has them weighs megabytes: none is bundled. An app that ships one puts it in its resources as `font/cjk.ttc` (or `.ttf`, `.otf`): it is used for the four languages. Otherwise each language gets the system's font for it (`DesktopFontLoader::findSystemFont()`):

| System | Where |
|---|---|
| Linux | fontconfig's choice for `sans-serif:lang=ja` (`ko`, `zh-cn`, `zh-tw`), when it has the language's characters. fontconfig is opened at run time (`libfontconfig.so.1`): without it, Noto Sans CJK where distributions install it |
| macOS, iOS | CoreText: Hiragino Sans, Apple SD Gothic Neo, PingFang SC, PingFang TC |
| Windows | `Fonts\` of the system folder: Yu Gothic, Meiryo; Malgun Gothic; Microsoft YaHei; Microsoft JhengHei |
| Android | `/system/fonts/NotoSansCJK-Regular.ttc`, or Droid Sans Fallback |
| PS4, PS Vita, the web | none: the app's `font/cjk` only |

The face of a font collection (`.ttc`) is the language's own (Noto Sans CJK KR for Korean), and a file is read once whatever the number of languages it serves. The fallbacks are looked up in the order of the locale's language first (`Application::getLocale()` at start), then Japanese, Simplified Chinese, Traditional Chinese and Korean: a character the four share is drawn as the locale writes it.

On Linux, `fonts-noto-cjk` (Debian, Ubuntu), `noto-fonts-cjk` (Arch) or `google-noto-sans-cjk-fonts` (Fedora) gives the four; `fonts-wqy-microhei` is a lighter one.

## The text font of a profile

A [profile](profiles.md) can ask the system for its text font: `[providers] font = segoe-ui-variable, segoe-ui, inter`, in order of preference (`font_provider::expand`, `aurore/core/font_provider.hpp`). The ids:

| Id | Font |
|---|---|
| `system-ui` | the platform's own interface font: Segoe UI Variable then Segoe UI on Windows, SF through CoreText on macOS and iOS, fontconfig's `sans-serif` on Linux, Roboto on Android |
| `segoe-ui-variable`, `segoe-ui` | `SegUIVar.ttf`, `segoeui.ttf` in the system's `Fonts\` |
| `sans-serif` | fontconfig's choice with no language (Cantarell, Adwaita Sans, Noto Sans...) |
| `roboto` | `/system/fonts/Roboto-Regular.ttf` |
| `inter` | the bundled font: the list stops there |

The first one found becomes `FONT_REGULAR`, with Inter behind it for the characters it lacks. Nothing is found, or the list is empty (the neutral profile's): Inter, as before. An id this version does not know is skipped with a warning. The app's own `font/font.ttf` wins over any profile, and the test harness reads no system font, so its pictures do not change.

## Weights

A label has a weight, 100 to 900 (`Label::setFontWeight()`, XML `fontWeight="600"`, or the one of a [type role](profiles.md#the-type-scale)); 400 is the font as loaded. `Application::getFontForWeight(font, weight)` gives the face the label draws with, the first of:

1. **A static face the platform registered** for that weight (`Application::loadFontWeight()`). The desktop loader does it for the system fonts that have a file per weight: Segoe UI (`segoeuil`, `seguisb`, `segoeuib`, `seguibl`), Roboto on Android (`Roboto-Medium`, `-Bold`...), fontconfig's pick for `sans-serif:weight=...` on Linux.
2. **A variable font's `wght` axis** set to the weight (Segoe UI Variable, SF, Roboto's variable file, a Linux system font that is variable): one more face made from the same bytes at the first request, with the fallbacks of the font. The axis is clamped to its range (a font from 300 to 700 asked for 900 gives 700), the other axes stay at their default. **Needs FreeType** (`-DAURORE_FREETYPE=ON`): stb_truetype cannot vary a font.
3. **The nearest static face**, as CSS picks one: a font with a regular and a bold draws 600 and 800 in bold, not in regular; 500 stays regular; a light text takes the lighter faces first.
4. **The font as it is.** A font with one weight (the bundled Inter, the console's shared fonts, a build without FreeType) is drawn at that weight whatever the label asks: nothing is smeared to look bolder.

The loader says at Info level what each system font has. `tests/unit/font_weight_tests.cpp` covers them with `tests/fonts/aurore_variable_test.ttf`, a font of boxes made by `tools/gen/make_test_variable_font.py` (nothing of a real font), whose bars widen with the weight; the axes part runs in CI's `fonts` variant (FreeType).

**What the face lacks is as bold as the rest.** The fallbacks of a font follow it at the same weight where they have one (the axis or a static face), so a bold title in Japanese is not half bold. The bold of the system's Chinese, Japanese and Korean fonts is looked for at the first bold text, not at start (`FontLoader::loadWeight()`): fontconfig's pick on Linux, `YuGothB`, `malgunbd`, `msyhbd`, `msjhbd` on Windows, Hiragino Sans W6, Apple SD Gothic Neo Bold and PingFang Semibold on macOS. It takes as much memory as the regular, about 20 MB for Noto Sans CJK, which has the four languages. When the text font itself has no bold, its fallbacks stay regular too.

**Cadran's titles** (`cadran::kit::display()`) are in Sora Bold, which only has Latin. `font/aurore_text_bold.ttf` (Inter's bold, 92 KB, made by `make_fonts.py`) draws the accented letters, the Greek, the Cyrillic and the curly quotes it lacks, on the Switch too. A title in Chinese, Japanese or Korean takes the system's bold; where there is none, as with the console's shared fonts, the whole title is drawn in the text font, in one weight.

macOS and iOS have no static faces to register: SF is a variable font there, so its axis serves. Not verified on a Windows 11, macOS or Android machine: the profiles check it on captures (the maintainer's readings).

## The text drawn by the system (`rasterizer`)

The same font does not look the same everywhere: each system has its own way of filling a letter's pixels, of correcting its edges for the text's colour and of placing glyphs between pixels. A profile that lists `[providers] rasterizer = system, aurore` (`windows`, `gnome` and `kde` do) has its text drawn by the system's own rasterizer, through nanovg's `nvgSetFontRasterizer()`. The glyph atlas, the fallback fonts, the layout and the blending stay Aurore's.

| Platform | Drawn by | With which settings |
|---|---|---|
| Windows 10 1703 and later | DirectWrite, in gray | the user's contrast and DirectWrite's gamma, by the luminance of the text (contrast for dark text, more coverage for light text), the `wght` axis of a variable font without needing FreeType, and its `opsz` axis at the size of the text |
| Linux, `-DAURORE_FREETYPE=ON` | FreeType | fontconfig's `antialias`, `hinting`, `hintstyle` and `autohint` for `sans-serif`; under `gnome`, GNOME's `font-rendering`, `font-hinting` and `font-antialiasing` first |
| elsewhere | Aurore's rasterizer | CoreText (macOS, iOS) is not written yet; a Linux build without FreeType keeps stb_truetype |

- **Between pixels.** Glyphs are drawn at the nearest quarter of a pixel (under `kde`, the one before, as Qt does) and their widths are not rounded. With medium or full hinting (Linux) they stay on whole pixels.
- **Kerning** comes from the font's GPOS table (`native_text::PairKerning`), as in the systems' text engines: FreeType alone reads only the older `kern` table. Contextual forms and ligatures are not applied.
- **Text fonts only**: the regular face, its weights and the Chinese, Japanese and Korean fonts. Icons and button glyphs keep Aurore's rasterizer.
- **Gray only.** Coloured subpixels (ClearType, `rgba`) are not reproduced: the text is drawn over moving, transparent and scaled layers, where they show as fringes.
- **What is left.** With a TrueType font (Noto Sans), `text_gap.py` finds the text of `kde` equal to Qt 6's to the rounding of a colour, and that of `gnome` equal to GTK 4's at most sizes, a few letters a quarter of a pixel apart at the others. With an OpenType font (`.otf`) Qt also thickens the strokes, which is not reproduced, and the systems raise a colon between digits when the font has that form. GTK before 4.16 rounds widths to whole pixels, which is not reproduced either.
- A font the system refuses keeps Aurore's rasterizer, with a warning. The loader says at Info level how many fonts are drawn by the system and with which settings.

`tests/native_text_tests.cpp` covers it without a window; `tools/refcompare/text_gap.py` measures what is left between Aurore's text and GTK's or Qt's (see [the reference bench](reference-bench.md)).

## In tests

The test harness reads no system font unless `Options::systemFonts` is set: its pictures are the same on every machine, with the app's fonts only (`DesktopFontLoader::useSystemFonts`).

## Licences

`resources/THIRD_PARTY_NOTICES.md` lists every font and its licence; `resources/font/OFL-*.txt` are the fonts' licences. `tools/check/check_notices.py`, run by CI, fails on a font without an entry, or one that names a console maker.
