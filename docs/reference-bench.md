# The pixel bench

The native profiles (`windows`, `macos`, `ios`, `android`, `gnome`, `kde`, the consoles) aim at the look of their system, measured, not guessed. The bench is how it is measured. It has three parts: reference **scenes** drawn by Aurore, **references** (pictures and measures of the system's own controls), and **`tools/refcompare`**, which compares them with thresholds.

What it can prove depends on the category: geometry and flat colours can be exact, animation curves to one frame, antialiased edges only bounded, text by its box. Areas the system draws itself (window frame, Mica, vibrancy, Liquid Glass) are masked. Nothing is called identical beyond the categories checked. The profiles themselves are in [profiles](profiles.md).

## The scenes: `aurore-scenes`

```sh
cmake -B build -G Ninja -DAURORE_PLATFORM=DESKTOP -DAURORE_WINDOW=GLFW -DAURORE_LIBROMFS=ON -DAURORE_BUILD_TESTS=ON
cmake --build build --target aurore-scenes
build/tests/aurore-scenes --list
build/tests/aurore-scenes --profile windows --theme light --scale 2 --accent 0078d4 -o shots
build/tests/aurore-scenes --film dialog-open --profile macos --frames 30 -o shots
```

The scenes are the same on every profile: buttons in their states (rest, focus, mouse over, pressed, disabled), the settings cells (switch off and on, selector, slider, field, detail), the check boxes and radio buttons off and on, the same controls moving (`switch-toggle`, `check-toggle`, `radio-select`, `slider-held`), a header and a list with a selection, two groups of settings with their titles (`settings-rest`, `settings-focus`, `settings-hover`, `settings-pressed`), a list that scrolls by one entry, a choice list that opens, a dialog (and its opening and closing), a question on two and three buttons and a notice (`dialog-confirm`, `dialog-three`, `dialog-notice`), a page pushed over another and popped, a toast (`toast-action` with its button, `toast-long` on several lines), a text being edited (its caret; `field-edit` and `field-selected` in the platform's field), progress bars (`progress`), a segmented control whose mark moves (`segment-select`), one sentence at seven sizes (`text`), a long list scrolling (its bar at rest and under the pointer, an edge pulled, and the films of a fling, a bounce and a notch of the wheel), the app's navigation with five tabs (`tabs`, one under the pointer, `tabs-hover`, and going from one to another, `tab-select`), a title over a list at rest and scrolled (`header-title`, `header-title-scrolled`), a header bar over the navigation, in front and behind another window (`header-tabs`, `header-tabs-inactive`), the icons at 16, 24 and 32 (`icons`: with `spinner-icon`, the one that reads the machine, for the desktop's icon theme). Only the profile (`--profile`), the theme (`--theme`), the scale (`--scale 1|2`, a window of 800x480 logical pixels drawn on 800x480 or 1600x960) and the accent (`--accent rrggbb`, else none) change how they look. `--window 402x700` draws them in a window of another size: a phone's, for the bars at the bottom.

A still is `<out>/<profile>/<theme>-<scale>x/<scene>.png` with a `<scene>.json` beside it (`schema` 1): the frame of each view with an id, in logical pixels of the 800x480 window (the scenes run on that design size, `AURORE_DESIGN_SIZE=800x480`, so a frame times `--scale` is a pixel of the picture), which `refcompare` reads for its T0 level. The switch or check box a cell draws in the profile's own way is there under the cell's id and `_mark` (`switch_on_mark`), so its place is known to the pixel. The dialog's box and buttons are there too, under the ids of its layout (`aurore/dialog/container`, `aurore/dialog/button1`, `aurore/dialog/button2`). A film (`--film`, the scenes marked `(film)` in `--list`) is `<scene>.film/NNNN.png` and a `trace.json` (`schema` 1) with the frame, alpha and scale of the tracked views at each step.

The clock is driven by hand: each frame is `--step-ms` of simulated time (1/60 s by default), nothing waits, and two draws are the same byte for byte (the `aurore_scenes_determinism` test draws twice and compares). On Linux the drawing is Mesa's software renderer (llvmpipe), like the other references of [testing](testing.md); a reference taken on another renderer is compared with the margins of its grade, not for equality.

## The references

They hold the interface of a system, so they live in a **private** repository, never in this one. This repository keeps only what is derived from them: the tables in `tests/references/guides/`, the thresholds, the curves. A reference is any of:

| `source.kind` | What | Best grade |
|---|---|---|
| `capture` | a screenshot or recording we took on the real system or console, with its version, scale and the path through the app that reaches the view | A |
| `kit` | measures read in a vendor's design kit or guide (not pixels) | B |
| `web` | a picture of an official app or of a vendor's guide found online, with its address and date | C |

Where the vendor's own apps are the reference (Settings, Files, the store, the system menus), a scene stands for one of their views, and the entry says how to reach it. The vendor's guides and kits come first (the order of trust is in `tests/references/guides/*.json`: `official`, `kit`, `documented`, `measured`); a capture settles a difference between them, and the difference is noted.

### The manifest (`manifest.json`, `schema` 1)

```json
{
  "schema": 1,
  "references": [{
    "id": "windows-button",
    "platform": "windows", "scene": "button-rest", "theme": "light", "scale": 2,
    "file": "images/windows/button.png", "sha256": "…",
    "source": {"kind": "capture", "app": "Settings", "path": "System > About", "retrieved": "2026-12-21"},
    "capture": {"width": 1600, "height": 960, "dpr": 2, "lossy": false},
    "os_version": "Windows 11 24H2",
    "pairs": [{"name": "default button", "view": "default", "ref_rect": [40, 40, 360, 64], "level": "T1"}],
    "notes": ""
  }]
}
```

`pairs` are the regions compared: `ref_rect` in the reference's pixels, `view` the id of the scene's view (or `shot_rect`, in logical pixels), `level` one of T0 to T4. A reference without a pair is listed in the report and compared with nothing: that is what "indicative only" means. A reader skips what it does not know and takes a newer `schema` as absent.

### The capture protocol

For a capture we take ourselves: the system's light and dark themes, a fixed accent, the scale 100 % and 200 % (a phone or tablet: its own dpr), the window or screen at a size noted, the cursor out of the way, animations at their default speed. One view per picture, cropped on a margin of the control only if the crop is noted in `capture.crop`. Recordings: 60 images a second (120 where the screen does), the first image before the trigger. Lossless PNG; a lossy file is graded C at best. A console is captured with its capture card where the console's own capture key does not cover the screen; there is none yet, so consoles rest on web references and measures until one exists.

## `tools/refcompare`

```sh
python3 -I tools/refcompare/refcompare.py selftest
python3 -I tools/refcompare/refcompare.py validate manifest.json
python3 -I tools/refcompare/refcompare.py report manifest.json > report.md
python3 -I tools/refcompare/refcompare.py compare manifest.json shots
python3 -I tools/refcompare/refcompare.py curve shots/windows/dark-1x/dialog-open.film reference-curve.json
python3 -I tools/refcompare/refcompare.py same shots_a shots_b
```

It needs numpy and Pillow (`selftest` is skipped without numpy). It runs where the references are, never in the public CI; the CI runs `selftest` and the determinism test.

`thresholds.json` (`schema` 1) holds the thresholds by level, and the margin of each grade:

| Level | What is compared | Threshold |
|---|---|---|
| T0 | rectangles and baselines | 0 px (1 px on radii) |
| T1 | flat colours | mean ΔE2000 ≤ 1 |
| T2 | edges and shapes outside text | SSIM ≥ 0.98, edge ≤ 1 px |
| T3 | text: its box and baseline | ±1 px; pixels not compared |
| T4 | what the system draws (frame, material) | masked |

A reference graded below A is judged with a looser margin (B ×1.5, C ×2.5); D never fails a build, it is counted. The `report` command gives each reference its grade and says why it is not better: a lossy copy, an unknown scale, a system version not recorded, no region marked.

Curves: a film's progress (0 to 1, from how far each image is from the first, relative to the last) is compared with a reference curve `{"schema": 1, "duration_ms": N, "progress": [0, …, 1]}` (samples evenly spaced): the duration to one frame and the RMS error of the curve ≤ 2 %. Published curves (WinUI, Material, libadwaita, Breeze) come from their sources; a recording checks them, and for Apple it is the source.

### How far the text is from GTK's and Qt's

T3 judges text by its box, as its pixels depend on the machine. `text_gap.py` looks at those pixels, on one machine: GTK 4 or Qt 6 draws the lines of the `text` scene with the same font and settings, and each line's width and coverage are compared. It needs PyGObject and pycairo, or PyQt6, and a build with `-DAURORE_FREETYPE=ON`.

```sh
aurore-scenes --system-fonts --profile gnome --theme light -o shots text
python3 -I tools/refcompare/text_gap.py shots/gnome/light-1x --toolkit gtk --out gap.png
```

`--system-fonts` lets the scenes use the machine's text font and the system's rasterizer (see [fonts](fonts.md)); without it they keep the app's fonts and are the same everywhere.

### Curves from a recording

`curvefit.py` reads a movement in a screen recording and finds the curve that `[motion]` can write (numpy and ffmpeg):

```sh
python3 -I tools/refcompare/curvefit.py find menu.mp4 --start 10 --end 40
python3 -I tools/refcompare/curvefit.py measure menu.mp4 --start 12.1 --end 12.6 --roi 60,60,1300,200 -o open1.json
python3 -I tools/refcompare/curvefit.py measure menu.mp4 --start 20.4 --end 21.2 --track x --travel 1280 -o push1.json
python3 -I tools/refcompare/curvefit.py fit open1.json open2.json
```

1. `find` lists the moments when the picture moves.
2. `measure` turns one of them into progress samples, from the first and last images of the range: `mix` (the default) for a fade, `x`, `y` or `size` for something that slides or grows. `--roi` keeps one element, `--travel` gives the distance when it starts outside the picture. The times are the recording's own.
3. `fit` adjusts a Bezier, a damped spring and the closest named easing, and prints each as `[motion]` text with its duration (and its uncertainty), its RMS error and its largest one. Several sightings of the same movement are fitted together: one shape, each with its own start between two images, which is what gives a precision finer than one image.

A fit is kept when its RMS error is at most `curves.max_rms_error` (2 %) and at least `curves.min_moving_samples` images (5) were taken while it moved. Under that, only the length is known. `selftest` finds known curves again from 30 and 60 images a second, with noise; it runs in the tests.

The recording stays out of this repository, like every reference. What goes in is the entry in the guide's `measures`: the source (its address), the element, the number of sightings, the images, the errors. Prefer a direct capture at 60 images a second; a filmed screen, or a recording whose rate differs from the interface's, is not usable.
