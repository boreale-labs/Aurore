// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace aurore
{

/**
 * Decompresses a zlib stream (RFC 1950: a two-byte header, deflate blocks,
 * the Adler-32 of the output), the format of `zlib.compress()` and
 * `compress2()`. Used for the translation catalogs shipped as `<name>.json.z`.
 *
 * The output goes to `out` (cleared first) and stops at `maxBytes`: a stream
 * that would be larger fails. False, with the reason in `error` when it is
 * not null, for a stream that is truncated, corrupt, uses a preset
 * dictionary, fails its checksum or is larger than `maxBytes`; `out` is then
 * empty. No dependency: the platforms differ on which compression library
 * they link.
 */
bool zlibDecompress(const uint8_t* data, size_t size, size_t maxBytes, std::string* out, std::string* error = nullptr);

} // namespace aurore
