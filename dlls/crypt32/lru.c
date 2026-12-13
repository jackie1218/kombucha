/*
 * Clean-room Crypt32 LRU Cache implementation
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "wincrypt.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(crypt);

typedef void *HLRUCACHE;
typedef void *HLRUENTRY;

typedef DWORD (WINAPI *PFN_HASH_TO_INDEX)(PCRYPT_DATA_BLOB pIdentifier);
typedef void (WINAPI *PFN_ON_REMOVAL)(void *pvData, void *pvRemovalContext);
typedef BOOL (WINAPI *PFN_WALK_ENTRIES)(void *pvParameter, HLRUENTRY hEntry);

typedef struct _LRU_CACHE_CONFIG
{
    DWORD dwFlags;
    DWORD cBuckets;
    PFN_HASH_TO_INDEX pfnHash;
    PFN_ON_REMOVAL pfnOnRemoval;
    DWORD MaxEntries;
} LRU_CACHE_CONFIG, *PLRU_CACHE_CONFIG;

#define LRU_CACHE_NO_SERIALIZE  0x00000001
#define LRU_CACHE_NO_COPY_IDENTIFIER 0x00000002

struct lru_cache;

struct lru_entry
{
    LONG ref;
    struct lru_cache *cache;
    CRYPT_DATA_BLOB id;
    void *data;
    BOOL inserted;
    BOOL owns_id;
    struct list list_entry;
};

struct lru_cache
{
    DWORD flags;
    DWORD max_entries;
    DWORD count;
    DWORD lru_disabled;
    PFN_ON_REMOVAL on_removal;
    CRITICAL_SECTION cs;
    struct list entries;
};

static inline void lru_lock(struct lru_cache *cache)
{
    if (!(cache->flags & LRU_CACHE_NO_SERIALIZE))
        EnterCriticalSection(&cache->cs);
}

static inline void lru_unlock(struct lru_cache *cache)
{
    if (!(cache->flags & LRU_CACHE_NO_SERIALIZE))
        LeaveCriticalSection(&cache->cs);
}

static BOOL lru_id_equal(const CRYPT_DATA_BLOB *a, const CRYPT_DATA_BLOB *b)
{
    if (!a || !b || a->cbData != b->cbData)
        return FALSE;
    if (!a->cbData)
        return TRUE;
    if (!a->pbData || !b->pbData)
        return FALSE;
    return !memcmp(a->pbData, b->pbData, a->cbData);
}

static void lru_entry_destroy(struct lru_entry *entry)
{
    if (entry->owns_id)
        CryptMemFree(entry->id.pbData);
    CryptMemFree(entry);
}

static void lru_evict_if_needed(struct lru_cache *cache, void *removal_ctx)
{
    struct list *tail;
    struct lru_entry *victim;

    if (cache->lru_disabled || !cache->max_entries)
        return;

    while (cache->count > cache->max_entries && (tail = list_tail(&cache->entries)))
    {
        victim = LIST_ENTRY(tail, struct lru_entry, list_entry);
        list_remove(&victim->list_entry);
        victim->inserted = FALSE;
        cache->count--;
        if (cache->on_removal)
            cache->on_removal(victim->data, removal_ctx);
        if (InterlockedDecrement(&victim->ref) == 0)
            lru_entry_destroy(victim);
    }
}

BOOL WINAPI I_CryptCreateLruCache(PLRU_CACHE_CONFIG config, HLRUCACHE *out)
{
    struct lru_cache *cache;

    TRACE("(%p, %p)\n", config, out);

    if (!config || !out)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    cache = CryptMemAlloc(sizeof(*cache));
    if (!cache)
    {
        *out = NULL;
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    memset(cache, 0, sizeof(*cache));
    cache->flags = config->dwFlags;
    cache->max_entries = config->MaxEntries;
    cache->on_removal = config->pfnOnRemoval;
    InitializeCriticalSection(&cache->cs);
    list_init(&cache->entries);

    *out = cache;
    return TRUE;
}

BOOL WINAPI I_CryptCreateLruEntry(HLRUCACHE hCache, PCRYPT_DATA_BLOB id, void *data, HLRUENTRY *out)
{
    struct lru_cache *cache = hCache;
    struct lru_entry *entry;

    TRACE("(%p, %p, %p, %p)\n", hCache, id, data, out);

    if (!cache || !id || !out)
    {
        if (out) *out = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    entry = CryptMemAlloc(sizeof(*entry));
    if (!entry)
    {
        *out = NULL;
        SetLastError(ERROR_OUTOFMEMORY);
        return FALSE;
    }

    memset(entry, 0, sizeof(*entry));
    entry->ref = 1;
    entry->cache = cache;
    entry->data = data;
    entry->id.cbData = id->cbData;

    if (id->cbData && id->pbData)
    {
        if (cache->flags & LRU_CACHE_NO_COPY_IDENTIFIER)
        {
            entry->id.pbData = id->pbData;
            entry->owns_id = FALSE;
        }
        else
        {
            entry->id.pbData = CryptMemAlloc(id->cbData);
            if (!entry->id.pbData)
            {
                CryptMemFree(entry);
                *out = NULL;
                SetLastError(ERROR_OUTOFMEMORY);
                return FALSE;
            }
            memcpy(entry->id.pbData, id->pbData, id->cbData);
            entry->owns_id = TRUE;
        }
    }

    *out = entry;
    return TRUE;
}

void WINAPI I_CryptAddRefLruEntry(HLRUENTRY hEntry)
{
    struct lru_entry *entry = hEntry;

    TRACE("(%p)\n", hEntry);
    if (entry)
        InterlockedIncrement(&entry->ref);
}

void WINAPI I_CryptReleaseLruEntry(HLRUENTRY hEntry)
{
    struct lru_entry *entry = hEntry;

    TRACE("(%p)\n", hEntry);
    if (entry && InterlockedDecrement(&entry->ref) == 0)
        lru_entry_destroy(entry);
}

void *WINAPI I_CryptGetLruEntryData(HLRUENTRY hEntry)
{
    struct lru_entry *entry = hEntry;

    TRACE("(%p)\n", hEntry);
    return entry ? entry->data : NULL;
}

PCRYPT_DATA_BLOB WINAPI I_CryptGetLruEntryIdentifier(HLRUENTRY hEntry)
{
    struct lru_entry *entry = hEntry;

    TRACE("(%p)\n", hEntry);
    return entry ? &entry->id : NULL;
}

void WINAPI I_CryptInsertLruEntry(HLRUENTRY hEntry, void *removal_ctx)
{
    struct lru_entry *entry = hEntry;
    struct lru_cache *cache;

    TRACE("(%p, %p)\n", hEntry, removal_ctx);
    if (!entry || !entry->cache)
        return;

    cache = entry->cache;
    lru_lock(cache);
    if (!entry->inserted)
    {
        InterlockedIncrement(&entry->ref);
        list_add_head(&cache->entries, &entry->list_entry);
        entry->inserted = TRUE;
        cache->count++;
        lru_evict_if_needed(cache, removal_ctx);
    }
    lru_unlock(cache);
}

void WINAPI I_CryptRemoveLruEntry(HLRUENTRY hEntry, DWORD flags, void *removal_ctx)
{
    struct lru_entry *entry = hEntry;
    struct lru_cache *cache;
    BOOL call_removal = FALSE;

    TRACE("(%p, %#lx, %p)\n", hEntry, flags, removal_ctx);
    if (!entry || !entry->cache)
        return;

    cache = entry->cache;
    lru_lock(cache);
    if (entry->inserted)
    {
        list_remove(&entry->list_entry);
        entry->inserted = FALSE;
        cache->count--;
        call_removal = TRUE;
    }
    lru_unlock(cache);

    if (call_removal)
    {
        if (cache->on_removal)
            cache->on_removal(entry->data, removal_ctx);
        if (InterlockedDecrement(&entry->ref) == 0)
            lru_entry_destroy(entry);
    }
}

void WINAPI I_CryptTouchLruEntry(HLRUENTRY hEntry, DWORD flags)
{
    struct lru_entry *entry = hEntry;
    struct lru_cache *cache;

    TRACE("(%p, %#lx)\n", hEntry, flags);
    if (!entry || !entry->cache)
        return;

    cache = entry->cache;
    lru_lock(cache);
    if (entry->inserted)
    {
        list_remove(&entry->list_entry);
        list_add_head(&cache->entries, &entry->list_entry);
    }
    lru_unlock(cache);
}

HLRUENTRY WINAPI I_CryptFindLruEntry(PCRYPT_DATA_BLOB id, HLRUCACHE hCache)
{
    struct lru_cache *cache = hCache;
    struct lru_entry *entry, *found = NULL;

    TRACE("(%p, %p)\n", id, hCache);
    if (!cache || !id)
        return NULL;

    lru_lock(cache);
    LIST_FOR_EACH_ENTRY(entry, &cache->entries, struct lru_entry, list_entry)
    {
        if (lru_id_equal(&entry->id, id))
        {
            InterlockedIncrement(&entry->ref);
            found = entry;
            break;
        }
    }
    lru_unlock(cache);
    return found;
}

void *WINAPI I_CryptFindLruEntryData(PCRYPT_DATA_BLOB id, HLRUENTRY *out_entry, HLRUCACHE hCache)
{
    struct lru_entry *entry;

    TRACE("(%p, %p, %p)\n", id, out_entry, hCache);

    entry = I_CryptFindLruEntry(id, hCache);
    if (out_entry)
        *out_entry = entry;
    if (!entry)
        return NULL;
    return entry->data;
}

HLRUENTRY WINAPI I_CryptEnumMatchingLruEntries(HLRUENTRY prev_entry)
{
    struct lru_entry *prev = prev_entry;
    struct lru_cache *cache;
    struct list *cursor;
    struct lru_entry *found = NULL;

    TRACE("(%p)\n", prev_entry);
    if (!prev || !prev->cache)
        return NULL;

    cache = prev->cache;
    lru_lock(cache);
    if (prev->inserted)
    {
        cursor = list_next(&cache->entries, &prev->list_entry);
        while (cursor)
        {
            struct lru_entry *cur = LIST_ENTRY(cursor, struct lru_entry, list_entry);
            if (lru_id_equal(&cur->id, &prev->id))
            {
                InterlockedIncrement(&cur->ref);
                found = cur;
                break;
            }
            cursor = list_next(&cache->entries, cursor);
        }
    }
    lru_unlock(cache);

    I_CryptReleaseLruEntry(prev);
    return found;
}

void WINAPI I_CryptDisableLruOfEntries(HLRUCACHE hCache)
{
    struct lru_cache *cache = hCache;

    TRACE("(%p)\n", hCache);
    if (!cache)
        return;

    lru_lock(cache);
    cache->lru_disabled++;
    lru_unlock(cache);
}

void WINAPI I_CryptEnableLruOfEntries(HLRUCACHE hCache, void *removal_ctx)
{
    struct lru_cache *cache = hCache;

    TRACE("(%p, %p)\n", hCache, removal_ctx);
    if (!cache)
        return;

    lru_lock(cache);
    if (cache->lru_disabled > 0)
        cache->lru_disabled--;
    if (!cache->lru_disabled)
        lru_evict_if_needed(cache, removal_ctx);
    lru_unlock(cache);
}

void WINAPI I_CryptWalkAllLruCacheEntries(HLRUCACHE hCache, PFN_WALK_ENTRIES callback, void *param)
{
    struct lru_cache *cache = hCache;
    struct lru_entry *entry, *next;

    TRACE("(%p, %p, %p)\n", hCache, callback, param);
    if (!cache || !callback)
        return;

    lru_lock(cache);
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &cache->entries, struct lru_entry, list_entry)
    {
        if (!callback(param, entry))
            break;
    }
    lru_unlock(cache);
}

void WINAPI I_CryptFlushLruCache(HLRUCACHE hCache, DWORD flags, void *removal_ctx)
{
    struct lru_cache *cache = hCache;
    struct lru_entry *entry, *next;

    TRACE("(%p, %#lx, %p)\n", hCache, flags, removal_ctx);
    if (!cache)
        return;

    lru_lock(cache);
    LIST_FOR_EACH_ENTRY_SAFE(entry, next, &cache->entries, struct lru_entry, list_entry)
    {
        list_remove(&entry->list_entry);
        entry->inserted = FALSE;
        cache->count--;
        if (cache->on_removal)
            cache->on_removal(entry->data, removal_ctx);
        if (InterlockedDecrement(&entry->ref) == 0)
            lru_entry_destroy(entry);
    }
    lru_unlock(cache);
}

void WINAPI I_CryptFreeLruCache(HLRUCACHE hCache, DWORD flags, void *removal_ctx)
{
    struct lru_cache *cache = hCache;

    TRACE("(%p, %#lx, %p)\n", hCache, flags, removal_ctx);
    if (!cache)
        return;

    I_CryptFlushLruCache(cache, flags, removal_ctx);
    DeleteCriticalSection(&cache->cs);
    CryptMemFree(cache);
}
