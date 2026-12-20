// SPDX-FileCopyrightText: 2022 xfangfang
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <functional>
#include <list>
#include <stdexcept>
#include <unordered_map>

#include "aurore/core/hooks.hpp"
#include "aurore/core/logger.hpp"
#include "aurore/core/singleton.hpp"

namespace aurore
{

template <typename K, typename T>
struct CacheNode
{
    K key;
    T value;

    /// Cache entries marked as dirty will be refreshed when fetching the cache next time
    bool dirty = false;

    /// Reference count, 1 for each cache hit
    size_t count = 1;

    /// What the entry weighs (bytes), for a budget in bytes
    size_t bytes = 0;

    CacheNode(K k, T v)
        : key(k)
        , value(v)
    {
    }
};

/**
 * LRU cache
 * If the reference count is not 0, the cache will never expire.
 * Cache items with a reference count of 0 are cached according to LRU rules
 */
template <typename K, typename T>
class LRUCache
{
  public:
    typedef typename std::list<CacheNode<K, T>>::iterator CacheIter;
#define DIRTY "_$dirty$"
    inline static size_t DEFAULT_CAPACITY      = 400;
    inline static bool ALWAYS_CACHE_LOCAL_FILE = true;

    LRUCache(size_t c, T defaultValue)
        : capacity(c)
        , defaultValue(defaultValue)
    {
        if (c < 1)
            throw std::logic_error("Cache capacity cannot less than 1.");
    }

    T get(K key)
    {
        if (!isCacheHit(key))
        {
            // Cache not hit
            return defaultValue;
        }

        // Cache hit
        cacheList.splice(cacheList.begin(), cacheList, cacheMap[key]);
        cacheMap[key]                  = cacheList.begin();
        valueMap[cacheMap[key]->value] = cacheList.begin();
        cacheMap[key]->count++;
        return cacheMap[key]->value;
    }

    void set(K key, T value)
    {
        if (isCacheHit(key))
        {
            throw std::logic_error("Can not cache the same key twice.");
        }

        // Check capacity limits
        // (room for the one about to be added: a full cache frees one entry)
        if (cacheList.size() >= capacity)
        {
            deleteCache(cacheList.size() - capacity + 1);
        }
        // Add new cache
        cacheList.push_front(CacheNode<K, T>(key, value));
        if (sizeOf)
        {
            cacheList.front().bytes = sizeOf(value);
            totalBytes += cacheList.front().bytes;
        }

        // Update the values of two maps
        cacheMap[key]                  = cacheList.begin();
        valueMap[cacheMap[key]->value] = cacheList.begin();

        trimToBudget();
    }

    /**
     * A budget in bytes, on top of the capacity in entries (0: none). Over
     * it, the least recently used entries nothing holds are freed. sizeOf
     * says what an entry weighs.
     */
    void setMemoryBudget(size_t bytes, std::function<size_t(T)> sizeOf)
    {
        if (sizeOf && !this->sizeOf)
            for (auto& i : cacheList)
            {
                i.bytes = sizeOf(i.value);
                totalBytes += i.bytes;
            }
        this->budget = bytes;
        this->sizeOf = sizeOf;
        trimToBudget();
    }

    /**
     * Weighs the entries (`sizeOf` given) or stops weighing them (empty),
     * without changing the budget: getTotalBytes() counts what is kept.
     * Weighing an entry costs a call to sizeOf as it is added: off by default.
     */
    void measure(std::function<size_t(T)> sizeOf)
    {
        totalBytes = 0;
        for (auto& i : cacheList)
        {
            i.bytes = sizeOf ? sizeOf(i.value) : 0;
            totalBytes += i.bytes;
        }
        this->sizeOf = sizeOf;
        trimToBudget();
    }

    size_t getTotalBytes() const { return totalBytes; }
    size_t getSize() const { return cacheList.size(); }

    /**
     * Asked (with the key and what the entry weighs) before an entry nothing
     * holds is freed to keep to the capacity or the budget: true keeps it.
     * None (the default) frees them all, least recently used first.
     */
    void setKeepPolicy(std::function<bool(const K&, size_t)> policy) { keep = std::move(policy); }

    /**
     * It is not really to remove a cache, but to reduce the counter of the corresponding cache by 1
     */
    void remove(T value)
    {
        if (!isExisted(value))
        {
            return;
        }
        // Released more than taken: kept at zero (an unsigned count wrapped
        // to its maximum and the entry could never be freed)
        if (valueMap[value]->count > 0)
            valueMap[value]->count--;
        // Nothing holds it any more: freed now if over the budget
        if (valueMap[value]->count == 0)
            trimToBudget();
    }

    /**
     * Update a cache value
     */
    void update(T old_val, T new_val)
    {
        if (!isExisted(old_val))
        {
            return;
        }
        valueMap[old_val]->value = new_val;
        valueMap[new_val]        = valueMap[old_val];
        valueMap.erase(old_val);
        if (sizeOf)
        {
            auto& node = *valueMap[new_val];
            totalBytes -= node.bytes;
            node.bytes = sizeOf(new_val);
            totalBytes += node.bytes;
        }
    }

    void setCapacity(int c)
    {
        if (c < 1)
            throw std::logic_error("Cache capacity cannot less than 1.");
        this->capacity = c;
        if (cacheList.size() > capacity)
        {
            deleteCache(cacheList.size() - capacity);
        }
    }

    /**
     * A dirty cache is not able to be hit
     * @param value
     */
    void markDirty(T value)
    {
        if (!isExisted(value))
        {
            return;
        }

        auto item = valueMap[value];
        if (item->dirty)
            return;

        // modify existing Key.
        cacheMap.erase(item->key);
        item->key += DIRTY;
        item->dirty = true;
    }

    void markAllDirty()
    {
        for (auto& i : cacheList)
        {
            if (i.dirty)
                continue;
            cacheMap.erase(i.key);
            i.key += DIRTY;
            i.dirty = true;
        }
    }

    /**
     * Delete all cache entries whose reference count has dropped to zero.
     * Call this after releasing images to promptly free GPU memory.
     */
    void trimUnused()
    {
        auto vg = aurore::Application::getNVGContext();
        for (auto i = cacheList.begin(); i != cacheList.end();)
        {
            if (i->count <= 0)
            {
                nvgDeleteImage(vg, i->value);
                cacheMap.erase(i->key);
                valueMap.erase(i->value);
                totalBytes -= i->bytes;
                i = cacheList.erase(i);
            }
            else
            {
                ++i;
            }
        }
    }

    std::list<CacheNode<K, T>>& getCacheList() { return cacheList; }

    void debug()
    {
        printf("===== cache size: %zu =====\n", cacheList.size());
        for (auto& i : cacheList)
        {
            printf("count: %zu, dirty: %d, value: %zu, key: %s\n", i.count,
                i.dirty, i.value, i.key.c_str());
        }
    }

  private:
    size_t capacity   = 1;
    size_t budget     = 0;
    size_t totalBytes = 0;
    std::function<size_t(T)> sizeOf;
    std::function<bool(const K&, size_t)> keep;
    T defaultValue;

    /// Frees the least recently used entries nothing holds while over the
    /// budget (never the one just added, at the front)
    void trimToBudget()
    {
        if (budget == 0 || totalBytes <= budget || cacheList.size() < 2)
            return;
        auto vg = aurore::Application::getNVGContext();
        auto i  = cacheList.end();
        while (totalBytes > budget && i != std::next(cacheList.begin()))
        {
            --i;
            if (i->count <= 0 && !(keep && keep(i->key, i->bytes)))
            {
                nvgDeleteImage(vg, i->value);
                cacheMap.erase(i->key);
                valueMap.erase(i->value);
                totalBytes -= i->bytes;
                i = cacheList.erase(i);
            }
        }
    }
    std::list<CacheNode<K, T>> cacheList;
    std::unordered_map<K, CacheIter> cacheMap;
    std::unordered_map<T, CacheIter> valueMap;

    /**
     * Delete N caches from back to front
     * 1. Delete only the cache with reference count 0
     * 2. If the deletion is successful, 0 is returned; otherwise,
     * the returned number represents the quantity that has not been deleted
     */
    size_t deleteCache(size_t num)
    {
        // todo: The current data structure will increase the complexity of each
        //  new cache from O(1) to O(N) after the cache is full.
        if (num <= 0)
            return 0;
        // From the least recently used. (A reverse iterator erased through
        // its base was invalidated, and the next entry was skipped.)
        auto vg = aurore::Application::getNVGContext();
        auto i  = cacheList.end();
        while (num > 0 && i != cacheList.begin())
        {
            --i;
            if (i->count <= 0 && !(keep && keep(i->key, i->bytes)))
            {
                num--;
                nvgDeleteImage(vg, i->value);
                cacheMap.erase(i->key);
                valueMap.erase(i->value);
                totalBytes -= i->bytes;
                i = cacheList.erase(i);
            }
        }
        return num;
    }

    bool isExisted(K key) { return cacheMap.contains(key); }

    bool isExisted(T val) { return valueMap.contains(val); }

    bool isCacheHit(K key)
    {
        if (isExisted(key))
            return !cacheMap[key]->dirty;
        return false;
    }
};

class TextureCache : public Singleton<TextureCache>
{
  public:
    TextureCache()
    {
        aurore::Application::getWindowSizeChangedEvent()->subscribe(
            [this]()
            { this->cache.markAllDirty(); });

        aurore::Application::getExitEvent()->subscribe([this]()
            { this->clean(); });

        // The cache_evict hook may keep an entry (the logo of the home screen)
        cache.setKeepPolicy([](const std::string& key, size_t bytes)
            {
                auto& hook = aurore::hooks().cache_evict;
                if (!hook.active())
                    return false;
                std::optional<bool> answer = hook.decide(aurore::CacheEntryInfo { key, bytes });
                const bool kept            = answer && !*answer;
                if (kept)
                    aurore::Logger::verbose("cache: {} kept by a cache_evict subscriber", key);
                return kept; });
    }

    /**
     * Keeps at most `entries` textures (200 by default, 1 or more); the
     * least recently used that nothing shows go first, except those that the
     * cache_evict hook keeps.
     */
    void setCapacity(int entries)
    {
        aurore::Logger::debug("cache: textures capacity set to {} entries ({} kept now)", entries, cache.getSize());
        cache.setCapacity(entries);
    }

    int getCache(const std::string& key) { return cache.get(key); }

    /**
     * Add cache
     */
    void addCache(const std::string& key, size_t texture)
    {
        if (texture <= 0)
            return;
        cache.set(key, texture);
    }

    /**
     * Subtract the matching texture cache counter by 1,
     * and delete the cache if the counter returns to zero.
     */
    void removeCache(size_t texture)
    {
        if (texture <= 0)
            return;
        cache.remove(texture);
    }

    void markDirty(size_t texture)
    {
        if (texture <= 0)
            return;
        cache.markDirty(texture);
    }

    /**
     * update texture id
     */
    void updateCache(size_t old_tex, size_t new_tex)
    {
        if (old_tex <= 0 || new_tex <= 0)
            return;
        cache.update(old_tex, new_tex);
    }

    /**
     * At most `bytes` of textures nothing shows are kept (0: no limit, the
     * default); the least recently used go first. A texture weighs its
     * width × height × 4.
     */
    void setMemoryBudget(size_t bytes)
    {
        aurore::Logger::debug("cache: textures memory budget set to {} bytes", bytes);
        cache.setMemoryBudget(bytes, [](size_t texture) -> size_t
            {
                int w = 0, h = 0;
                nvgImageSize(aurore::Application::getNVGContext(), (int)texture, &w, &h);
                return (size_t)w * (size_t)h * 4; });
    }

    /**
     * Counts the bytes of the textures kept (getTotalBytes: 0 until then, or
     * once turned off), for the developer tools; the budget is left as set.
     */
    void measure(bool on)
    {
        if (!on)
        {
            cache.measure(nullptr);
            return;
        }
        cache.measure([](size_t texture) -> size_t
            {
                int w = 0, h = 0;
                nvgImageSize(aurore::Application::getNVGContext(), (int)texture, &w, &h);
                return (size_t)w * (size_t)h * 4; });
    }

    size_t getTotalBytes() const { return cache.getTotalBytes(); }
    size_t getSize() const { return cache.getSize(); }

    void clean()
    {
        auto vg = aurore::Application::getNVGContext();
        for (auto& i : cache.getCacheList())
        {
            nvgDeleteImage(vg, i.value);
        }
    }

    /**
     * Free GPU memory for all textures whose reference count has reached zero.
     * Safe to call at any time; in-use textures (count > 0) are left untouched.
     */
    void trimUnused() { cache.trimUnused(); }

    void debug() { cache.debug(); }

    LRUCache<std::string, size_t> cache = LRUCache<std::string, size_t>(200, 0);
};

}