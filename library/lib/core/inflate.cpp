// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#include <aurore/core/inflate.hpp>

#include <algorithm>
#include <stdexcept>

// Deflate (RFC 1951) decoding by canonical Huffman codes, counted by length
// and decoded one bit at a time: small and slow-ish, which suits a catalog of
// a few hundred kilobytes read once at startup.

namespace aurore
{

namespace
{

    constexpr int MAX_BITS = 15;

    struct Huffman
    {
        uint16_t count[MAX_BITS + 1] = {}; // codes of each length
        uint16_t symbol[288]         = {}; // symbols by code order
    };

    struct Reader
    {
        const uint8_t* data;
        size_t size;
        size_t pos    = 0;
        uint32_t bits = 0;
        int bitCount  = 0;
        std::string* out;
        size_t maxBytes;

        uint32_t need(int n)
        {
            uint32_t value = bits;
            while (bitCount < n)
            {
                if (pos >= size)
                    throw std::runtime_error("truncated stream");
                value |= (uint32_t)data[pos++] << bitCount;
                bitCount += 8;
            }
            bits = value >> n;
            bitCount -= n;
            return value & ((1u << n) - 1);
        }

        void put(char c)
        {
            if (out->size() >= maxBytes)
                throw std::runtime_error("larger than the limit");
            out->push_back(c);
        }
    };

    // Builds the decoding table from the code lengths; false for an
    // over-subscribed set. An incomplete one is accepted only by the caller
    // (a single distance code is legal).
    int construct(Huffman* h, const uint16_t* lengths, int n)
    {
        for (int len = 0; len <= MAX_BITS; len++)
            h->count[len] = 0;
        for (int i = 0; i < n; i++)
            h->count[lengths[i]]++;
        if (h->count[0] == n)
            return 0; // no codes: complete
        int left = 1;
        for (int len = 1; len <= MAX_BITS; len++)
        {
            left <<= 1;
            left -= h->count[len];
            if (left < 0)
                return left; // over-subscribed
        }
        uint16_t offsets[MAX_BITS + 1];
        offsets[1] = 0;
        for (int len = 1; len < MAX_BITS; len++)
            offsets[len + 1] = offsets[len] + h->count[len];
        for (int i = 0; i < n; i++)
            if (lengths[i] != 0)
                h->symbol[offsets[lengths[i]]++] = (uint16_t)i;
        return left; // 0: complete, > 0: incomplete
    }

    int decode(Reader& r, const Huffman& h)
    {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= MAX_BITS; len++)
        {
            code |= (int)r.need(1);
            int count = h.count[len];
            if (code - count < first)
                return h.symbol[index + (code - first)];
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        throw std::runtime_error("invalid code");
    }

    const uint16_t LENGTH_BASE[29]  = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    const uint16_t LENGTH_EXTRA[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    const uint16_t DIST_BASE[30]    = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    const uint16_t DIST_EXTRA[30]   = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

    void codes(Reader& r, const Huffman& lit, const Huffman& dist)
    {
        for (;;)
        {
            int sym = decode(r, lit);
            if (sym < 256)
            {
                r.put((char)sym);
            }
            else if (sym == 256)
            {
                return;
            }
            else
            {
                sym -= 257;
                if (sym >= 29)
                    throw std::runtime_error("invalid length code");
                size_t len = LENGTH_BASE[sym] + r.need(LENGTH_EXTRA[sym]);
                int ds     = decode(r, dist);
                if (ds >= 30)
                    throw std::runtime_error("invalid distance code");
                size_t d = DIST_BASE[ds] + r.need(DIST_EXTRA[ds]);
                if (d > r.out->size())
                    throw std::runtime_error("distance too far back");
                for (size_t i = 0; i < len; i++)
                    r.put((*r.out)[r.out->size() - d]);
            }
        }
    }

    void storedBlock(Reader& r)
    {
        r.bits     = 0; // drop the rest of the byte
        r.bitCount = 0;
        if (r.pos + 4 > r.size)
            throw std::runtime_error("truncated stream");
        unsigned len  = r.data[r.pos] | (r.data[r.pos + 1] << 8);
        unsigned nlen = r.data[r.pos + 2] | (r.data[r.pos + 3] << 8);
        r.pos += 4;
        if (len != (~nlen & 0xFFFF))
            throw std::runtime_error("corrupt stored block");
        if (r.pos + len > r.size)
            throw std::runtime_error("truncated stream");
        if (r.out->size() + len > r.maxBytes)
            throw std::runtime_error("larger than the limit");
        r.out->append((const char*)r.data + r.pos, len);
        r.pos += len;
    }

    void fixedBlock(Reader& r)
    {
        static Huffman lit, dist;
        static bool built = false;
        if (!built)
        {
            uint16_t lengths[288];
            int i = 0;
            for (; i < 144; i++)
                lengths[i] = 8;
            for (; i < 256; i++)
                lengths[i] = 9;
            for (; i < 280; i++)
                lengths[i] = 7;
            for (; i < 288; i++)
                lengths[i] = 8;
            construct(&lit, lengths, 288);
            for (i = 0; i < 30; i++)
                lengths[i] = 5;
            construct(&dist, lengths, 30);
            built = true;
        }
        codes(r, lit, dist);
    }

    void dynamicBlock(Reader& r)
    {
        static const uint8_t ORDER[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
        int nlen                       = (int)r.need(5) + 257;
        int ndist                      = (int)r.need(5) + 1;
        int ncode                      = (int)r.need(4) + 4;
        if (nlen > 286 || ndist > 30)
            throw std::runtime_error("too many codes");

        uint16_t lengths[320] = {};
        for (int i = 0; i < ncode; i++)
            lengths[ORDER[i]] = (uint16_t)r.need(3);
        Huffman lencode;
        if (construct(&lencode, lengths, 19) != 0)
            throw std::runtime_error("incomplete code lengths code");

        int index         = 0;
        uint16_t all[320] = {};
        while (index < nlen + ndist)
        {
            int sym = decode(r, lencode);
            if (sym < 16)
            {
                all[index++] = (uint16_t)sym;
                continue;
            }
            uint16_t value = 0;
            int repeat;
            if (sym == 16)
            {
                if (index == 0)
                    throw std::runtime_error("repeat with no previous length");
                value  = all[index - 1];
                repeat = 3 + (int)r.need(2);
            }
            else if (sym == 17)
                repeat = 3 + (int)r.need(3);
            else
                repeat = 11 + (int)r.need(7);
            if (index + repeat > nlen + ndist)
                throw std::runtime_error("too many lengths");
            while (repeat--)
                all[index++] = value;
        }
        if (all[256] == 0)
            throw std::runtime_error("no end-of-block code");

        Huffman lit, dist;
        int err = construct(&lit, all, nlen);
        if (err != 0 && (err < 0 || nlen - lit.count[0] != 1))
            throw std::runtime_error("bad literal/length code");
        err = construct(&dist, all + nlen, ndist);
        if (err != 0 && (err < 0 || ndist - dist.count[0] != 1))
            throw std::runtime_error("bad distance code");
        codes(r, lit, dist);
    }

    uint32_t adler32(const std::string& s)
    {
        uint32_t a = 1, b = 0;
        size_t i = 0;
        while (i < s.size())
        {
            size_t n = std::min<size_t>(s.size() - i, 5552);
            for (size_t k = 0; k < n; k++)
            {
                a += (uint8_t)s[i + k];
                b += a;
            }
            a %= 65521;
            b %= 65521;
            i += n;
        }
        return (b << 16) | a;
    }

} // namespace

bool zlibDecompress(const uint8_t* data, size_t size, size_t maxBytes, std::string* out, std::string* error)
{
    out->clear();
    try
    {
        if (size < 6)
            throw std::runtime_error("truncated stream");
        if ((data[0] & 0x0F) != 8 || (data[0] >> 4) > 7 || ((data[0] << 8) | data[1]) % 31 != 0)
            throw std::runtime_error("not a zlib stream");
        if (data[1] & 0x20)
            throw std::runtime_error("preset dictionary");

        Reader r { data, size, 2, 0, 0, out, maxBytes };
        bool last;
        do
        {
            last     = r.need(1) != 0;
            int type = (int)r.need(2);
            if (type == 0)
                storedBlock(r);
            else if (type == 1)
                fixedBlock(r);
            else if (type == 2)
                dynamicBlock(r);
            else
                throw std::runtime_error("invalid block type");
        } while (!last);

        r.bits     = 0; // the checksum starts on a byte
        r.bitCount = 0;
        if (r.pos + 4 > size)
            throw std::runtime_error("truncated stream");
        uint32_t sum = ((uint32_t)data[r.pos] << 24) | ((uint32_t)data[r.pos + 1] << 16) | ((uint32_t)data[r.pos + 2] << 8) | data[r.pos + 3];
        if (sum != adler32(*out))
            throw std::runtime_error("checksum mismatch");
        return true;
    }
    catch (const std::exception& e)
    {
        out->clear();
        if (error)
            *error = e.what();
        return false;
    }
}

} // namespace aurore
