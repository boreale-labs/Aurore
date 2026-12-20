// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace aurore
{

/// Hashes a string, a string_view or a C string alike, so a table keyed by
/// `std::string` can be searched with a `string_view` without building a
/// `std::string` (one allocation per search past the small-string size).
struct StringHash
{
    using is_transparent = void;
    std::size_t operator()(std::string_view text) const noexcept { return std::hash<std::string_view> {}(text); }
};

/// An unordered_map keyed by strings that `find`, `contains` and `count` take
/// as a `string_view`.
template <typename T>
using StringMap = std::unordered_map<std::string, T, StringHash, std::equal_to<>>;

} // namespace aurore
