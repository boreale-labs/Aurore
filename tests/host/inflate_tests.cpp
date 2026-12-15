// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for core/inflate.hpp: zlib streams made by Python's zlib at
// several levels (stored, fixed and dynamic blocks, a long run), then the ways
// a stream can be wrong.
#include "check.h"
#include "inflate_vectors.h"

#include <aurore/core/inflate.hpp>

#include <string>

using aurore::zlibDecompress;

#define VEC(name) name, sizeof(name)

static bool inflate(const uint8_t* d, size_t n, std::string* out, size_t max = 1 << 20, std::string* err = nullptr)
{
    return zlibDecompress(d, n, max, out, err);
}

static void test_vectors()
{
    std::string out;
    CHECK(inflate(VEC(Z_EMPTY), &out) && out.size() == N_EMPTY);
    CHECK(inflate(VEC(Z_SHORT), &out) && out == "hello hello hello");
    CHECK(inflate(VEC(Z_STORED), &out) && out == "stored block text, not compressed" && out.size() == N_STORED);
    CHECK(inflate(VEC(Z_DYNAMIC), &out) && out.size() == N_DYNAMIC);
    std::string best = out;
    CHECK(inflate(VEC(Z_DYNAMIC1), &out) && out == best); // another level, the same text
    CHECK(inflate(VEC(Z_RUN), &out) && out.size() == N_RUN && out.front() == 'a' && out.back() == 'a');
}

static void test_limit()
{
    std::string out;
    CHECK(!inflate(VEC(Z_RUN), &out, N_RUN - 1) && out.empty());
    CHECK(inflate(VEC(Z_RUN), &out, N_RUN));
    CHECK(!inflate(VEC(Z_STORED), &out, 10) && out.empty());
}

static void test_truncated_and_corrupt()
{
    std::string out, err;
    // Every cut of a stream fails and leaves nothing
    for (size_t n = 0; n < sizeof(Z_SHORT); n++)
        CHECK(!inflate(Z_SHORT, n, &out) && out.empty());
    for (size_t n = 0; n < sizeof(Z_DYNAMIC); n += 37)
        CHECK(!inflate(Z_DYNAMIC, n, &out) && out.empty());

    // Flipping one byte never succeeds with other text (it fails: the checksum or the codes)
    std::string good;
    CHECK(inflate(VEC(Z_DYNAMIC), &good));
    for (size_t i = 0; i < sizeof(Z_DYNAMIC); i += 11)
    {
        uint8_t copy[sizeof(Z_DYNAMIC)];
        for (size_t k = 0; k < sizeof(copy); k++)
            copy[k] = Z_DYNAMIC[k];
        copy[i] ^= 0x55;
        if (inflate(copy, sizeof(copy), &out))
            CHECK(out == good);
    }

    // Not a zlib stream, a preset dictionary
    const uint8_t json[] = { '{', '"', 'a', '"', ':', '"', 'b', '"', '}', ' ' };
    CHECK(!inflate(json, sizeof(json), &out, 1 << 20, &err) && !err.empty());
    const uint8_t dict[] = { 0x78, 0xBB, 0, 0, 0, 0, 3, 0, 0, 0, 0, 1 };
    CHECK(!inflate(dict, sizeof(dict), &out));
}

int main()
{
    test_vectors();
    test_limit();
    test_truncated_and_corrupt();
    return CHECK_DONE("inflate tests passed");
}
