#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""Makes tests/fonts/aurore_variable_test.ttf: a tiny variable font with a `wght`
axis (100 to 900, default 400) for the tests of the weight axes.

Its glyphs are boxes (nothing of any real font): "H" and "I" are a bar that gets
wider with the weight, so the advance and the ink both grow from 100 to 900.
A hiragana and a hangul are there too, for the tests of a script the text font
has not.
Needs fontTools:  python3 tools/gen/make_test_variable_font.py tests/fonts
"""
import sys
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib.tables.TupleVariation import TupleVariation
from fontTools.ttLib import TTFont

UPEM = 1000
ADV = {100: 400, 400: 600, 900: 1000}  # advance of a letter at each weight
INK = {100: 40, 400: 120, 900: 300}  # stem width at each weight


def box(width, ink):
    pen = TTGlyphPen(None)
    left = (width - ink) // 2
    pen.moveTo((left, 0))
    pen.lineTo((left, 700))
    pen.lineTo((left + ink, 700))
    pen.lineTo((left + ink, 0))
    pen.closePath()
    return pen.glyph()


def main(folder):
    letters = "HIilMmWw\u3042\uac00"
    names = [".notdef", "space"] + [f"uni{ord(c):04X}" for c in letters]
    fb = FontBuilder(UPEM, isTTF=True)
    fb.setupGlyphOrder(names)
    cmap = {32: "space"}
    for c in letters:
        cmap[ord(c)] = f"uni{ord(c):04X}"
    fb.setupCharacterMap(cmap)
    glyphs, metrics = {}, {}
    empty = TTGlyphPen(None).glyph()
    for name in names:
        if name == "space":
            glyphs[name], metrics[name] = empty, (300, 0)
        else:
            glyphs[name], metrics[name] = box(ADV[400], INK[400]), (ADV[400], (ADV[400] - INK[400]) // 2)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=880, descent=-120)
    fb.setupNameTable({"familyName": "Aurore Variable Test", "styleName": "Regular"})
    fb.setupOS2(sTypoAscender=880, sTypoDescender=-120, usWinAscent=880, usWinDescent=120)
    fb.setupPost()
    fb.setupFvar([("wght", 100, 400, 900, "Weight")], [])
    # Deltas from the default (400): at 100 the bar is thinner and the advance
    # shorter, at 900 both are larger
    variations = {}
    for name in names:
        if name in (".notdef", "space"):
            continue
        def coords(weight):
            dink = INK[weight] - INK[400]
            dadv = ADV[weight] - ADV[400]
            # four points of the box: left side -dink/2 + dadv/2, right side +dink/2 + dadv/2
            l = -dink // 2 + dadv // 2
            r = dink // 2 + dadv // 2
            pts = [(l, 0), (l, 0), (r, 0), (r, 0)]
            phantom = [(0, 0), (dadv, 0), (0, 0), (0, 0)]
            return pts + phantom
        variations[name] = [
            TupleVariation({"wght": (-1.0, -1.0, 0.0)}, coords(100)),
            TupleVariation({"wght": (0.0, 1.0, 1.0)}, coords(900)),
        ]
    fb.setupGvar(variations)
    fb.font["head"].created = fb.font["head"].modified = 0
    fb.font.recalcTimestamp = False
    fb.save(f"{folder}/aurore_variable_test.ttf")
    # Check the result reads back
    font = TTFont(f"{folder}/aurore_variable_test.ttf")
    assert "fvar" in font and "gvar" in font


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "tests/fonts")
