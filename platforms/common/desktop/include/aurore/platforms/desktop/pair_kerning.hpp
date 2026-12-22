// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace aurore
{

namespace native_text
{
    /**
     * The kerning of a font's GPOS table, where recent fonts keep it: FreeType reads
     * only the older `kern` table, while the systems' text engines apply this one.
     * Pairs of the `kern` feature, whatever the script (a pair of Latin letters is in
     * the Latin lookups alone), at the font's default axes. No other positioning
     * (marks, contexts). The bytes are read in place and may be damaged.
     */
    class PairKerning
    {
      public:
        PairKerning() = default;
        /// `data` must outlive it; `face` in a collection
        PairKerning(const unsigned char* data, size_t size, int face);

        /// The font has none in GPOS: its `kern` table, if any, is what counts
        bool empty() const { return this->lookups.empty(); }

        /// What to add between two glyphs, in ems
        float operator()(int left, int right) const;

      private:
        // One way of pairing glyphs, at an offset of the GPOS table
        using Lookup = std::vector<size_t>;

        std::span<const unsigned char> gpos;
        std::vector<Lookup> lookups;
        float unitsPerEm = 1000;
    };
} // namespace native_text

} // namespace aurore
