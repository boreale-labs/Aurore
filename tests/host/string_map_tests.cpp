// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

// Host tests for aurore/core/string_map.hpp: a table keyed by strings is
// searched with a string_view, a string or a C string, and a key past the
// small-string size (the style and theme keys, "aurore/…") allocates nothing
// to be looked up.
#include <atomic>
#include <cstdlib>
#include <new>
#include <string>
#include <string_view>
#include "check.h"

#include <aurore/core/string_map.hpp>

static std::atomic<unsigned> allocations { 0 };

void* operator new(std::size_t size)
{
    allocations.fetch_add(1, std::memory_order_relaxed);
    if (void* p = std::malloc(size ? size : 1))
        return p;
    throw std::bad_alloc();
}

void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

static void test_lookup_by_any_string_type()
{
    aurore::StringMap<float> map;
    map["aurore/highlight/stroke_width"] = 4.0f;
    map["short"]                         = 1.0f;

    CHECK(map.find(std::string_view("aurore/highlight/stroke_width"))->second == 4.0f);
    CHECK(map.find(std::string("short"))->second == 1.0f);
    CHECK(map.find("short")->second == 1.0f);
    CHECK(map.contains(std::string_view("short")));
    CHECK(!map.contains(std::string_view("shor")));
    // A view onto part of a longer text is the key it spells, not the text
    const std::string text = "short, and more";
    CHECK(map.contains(std::string_view(text).substr(0, 5)));
}

static void test_lookup_allocates_nothing()
{
    aurore::StringMap<float> map;
    map["aurore/highlight/stroke_width"] = 4.0f;
    const char* key                      = "aurore/highlight/stroke_width";
    const unsigned before                = allocations.load();
    bool found                           = true;
    for (int i = 0; i < 1000; i++)
        found = found && map.find(std::string_view(key)) != map.end();
    CHECK(found);
    CHECK(allocations.load() == before);
}

int main()
{
    test_lookup_by_any_string_type();
    test_lookup_allocates_nothing();
    return CHECK_DONE("string map tests passed");
}
