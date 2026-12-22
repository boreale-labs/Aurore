#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 JigSawFr
# SPDX-License-Identifier: Apache-2.0
"""Writes library/lib/core/type_ahead_fold.hpp: the letters of the Latin, Greek and
Cyrillic blocks without their accents and in lower case, from Python's Unicode data.

    python3 tools/gen/make_type_ahead_fold.py
"""

import pathlib
import unicodedata

BLOCKS = [(0x00C0, 0x024F), (0x0370, 0x052F), (0x1E00, 0x1FFF)]
# Letters Unicode does not decompose, folded as the systems' collation does
ALONE = {"ø": "o", "đ": "d", "ł": "l", "ħ": "h", "ŧ": "t", "ı": "i", "ð": "d", "ŀ": "l", "ς": "σ"}


def fold(code):
    text = unicodedata.normalize("NFKD", unicodedata.normalize("NFKD", chr(code)).casefold())
    text = "".join(ALONE.get(c, c) for c in text if not unicodedata.combining(c)).strip()
    # Several letters (ß, æ, ĳ...) are in type_ahead.cpp; unassigned ones stay themselves
    return ord(text) if len(text) == 1 else code


out = """// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

// Written by tools/gen/make_type_ahead_fold.py: do not edit.
// Each letter of these blocks without its accents, in lower case.

// clang-format off
namespace aurore::type_ahead
{

struct FoldBlock
{
    char32_t first, last;
    const char16_t* to;
};

"""
for first, last in BLOCKS:
    out += f"inline constexpr char16_t FOLD_{first:04X}[] = {{\n"
    codes = [f"0x{fold(c):04x}" for c in range(first, last + 1)]
    for i in range(0, len(codes), 16):
        out += "    " + ", ".join(codes[i : i + 16]) + ",\n"
    out += "};\n\n"
out += "inline constexpr FoldBlock FOLD_BLOCKS[] = {\n"
for first, last in BLOCKS:
    out += f"    {{ 0x{first:04X}, 0x{last:04X}, FOLD_{first:04X} }},\n"
out += "};\n\n} // namespace aurore::type_ahead\n// clang-format on\n"
path = pathlib.Path(__file__).resolve().parents[2] / "library/lib/core/type_ahead_fold.hpp"
path.write_text(out, encoding="utf-8")
