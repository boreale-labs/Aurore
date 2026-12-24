#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
#
# Makes library/lib/cadran/view/emoji_space.hpp: a font of one blank glyph,
# ADVANCE wide, at a code point of a private plane that no other font has.
# EmojiLabel writes it where a picture goes, so that a label measures, wraps
# and cuts the text around the emoji by itself. The metrics are those of the
# Switch's fonts, as make_fonts.py's. Needs fontTools. The output is the same
# on every run.
#
#     python3 tools/gen/make_emoji_space.py

import io
import pathlib

from fontTools.fontBuilder import FontBuilder
from fontTools.ttLib.tables._g_l_y_f import Glyph

CODE_POINT = 0x10F0F0
ADVANCE = 1200  # for 1000 units per em
OUTPUT = pathlib.Path(__file__).resolve().parents[2] / "library" / "lib" / "cadran" / "view" / "emoji_space.hpp"

TEXT = """\
// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: GPL-3.0-or-later

// Made by tools/gen/make_emoji_space.py, not by hand: a font of one blank
// glyph, the room of an emoji's picture in a text.
#pragma once

namespace emoji_space
{{

/// The blank glyph (U+{point:X}), as UTF-8.
inline constexpr char GLYPH[] = "{utf8}";

/// Its advance, in ems.
inline constexpr float ADVANCE = {advance}f;

// clang-format off
inline constexpr unsigned char FONT[] = {{
{rows}
}};
// clang-format on

}} // namespace emoji_space
"""


def main():
    font = FontBuilder(1000, isTTF=True)
    names = [".notdef", "space"]
    font.setupGlyphOrder(names)
    font.setupCharacterMap({CODE_POINT: "space"})
    font.setupGlyf({name: Glyph() for name in names})
    font.setupHorizontalMetrics({name: (ADVANCE, 0) for name in names})
    font.setupHorizontalHeader(ascent=880, descent=-120)
    font.setupNameTable({"familyName": "Aurore Emoji Space", "styleName": "Regular"})
    font.setupOS2(sTypoAscender=880, sTypoDescender=-120, usWinAscent=880, usWinDescent=120)
    font.setupPost(keepGlyphNames=False)
    font.font["head"].created = font.font["head"].modified = 0
    font.font.recalcTimestamp = False
    out = io.BytesIO()
    font.font.save(out)
    data = out.getvalue()
    rows = "\n".join("    " + " ".join(f"0x{b:02x}," for b in data[i:i + 16]) for i in range(0, len(data), 16))
    utf8 = "".join(f"\\x{b:02X}" for b in chr(CODE_POINT).encode())
    OUTPUT.write_text(TEXT.format(point=CODE_POINT, utf8=utf8, advance=ADVANCE / 1000, rows=rows))
    print(f"{OUTPUT.name}: {len(data)} bytes")


if __name__ == "__main__":
    main()
