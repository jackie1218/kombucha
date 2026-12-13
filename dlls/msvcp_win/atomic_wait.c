/*
 * Clean-room atomic wait and tzdb helpers for msvcp_win.dll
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

#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winnls.h"
#include "wine/debug.h"
#include "wine/list.h"

WINE_DEFAULT_DEBUG_CHANNEL(msvcp);

#define ATOMIC_TABLE_SIZE 256
#define ATOMIC_TABLE_MASK (ATOMIC_TABLE_SIZE - 1)

static SRWLOCK atomic_mutex_table[ATOMIC_TABLE_SIZE];

struct wait_bucket
{
    SRWLOCK lock;
    struct list waiters;
};

struct wait_entry
{
    struct list entry;
    const void *addr;
    CONDITION_VARIABLE cv;
    BOOL notified;
};

static struct wait_bucket wait_table[ATOMIC_TABLE_SIZE];

static inline unsigned int hash_ptr(const void *ptr)
{
    uintptr_t v = (uintptr_t)ptr;
    v >>= 3;
    v ^= v >> 8;
    v ^= v >> 16;
    return (unsigned int)(v & ATOMIC_TABLE_MASK);
}

static inline struct wait_bucket *get_wait_bucket(const void *addr)
{
    struct wait_bucket *bucket = &wait_table[hash_ptr(addr)];

    AcquireSRWLockExclusive(&bucket->lock);
    if (!bucket->waiters.next)
        list_init(&bucket->waiters);
    return bucket;
}

SRWLOCK * __stdcall __std_atomic_get_mutex(const void *key)
{
    TRACE("(%p)\n", key);
    return &atomic_mutex_table[hash_ptr(key)];
}

int __stdcall __std_atomic_has_cmpxchg16b(void)
{
#ifdef _WIN64
    return IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128) ? 1 : 0;
#else
    return 0;
#endif
}

unsigned char __stdcall __std_atomic_compare_exchange_128(volatile LONG64 *dst,
        LONG64 exchange_high, LONG64 exchange_low, LONG64 *comparand)
{
    SRWLOCK *lock;
    unsigned char result;

    TRACE("(%p %s %s %p)\n", dst, wine_dbgstr_longlong(exchange_high),
            wine_dbgstr_longlong(exchange_low), comparand);

#ifdef _WIN64
    if (IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128))
        return InterlockedCompareExchange128(dst, exchange_high, exchange_low, comparand);
#endif

    lock = __std_atomic_get_mutex((const void *)dst);
    AcquireSRWLockExclusive(lock);
    if (dst[0] == comparand[0] && dst[1] == comparand[1])
    {
        dst[0] = exchange_low;
        dst[1] = exchange_high;
        result = 1;
    }
    else
    {
        comparand[0] = dst[0];
        comparand[1] = dst[1];
        result = 0;
    }
    ReleaseSRWLockExclusive(lock);
    return result;
}

void __stdcall __std_atomic_set_api_level(DWORD level)
{
    TRACE("(%lu)\n", level);
}

ULONGLONG __stdcall __std_atomic_wait_get_deadline(ULONGLONG timeout)
{
    ULONGLONG now, deadline;

    TRACE("(%s)\n", wine_dbgstr_longlong(timeout));

    if (timeout == ~(ULONGLONG)0)
        return ~(ULONGLONG)0;

    now = GetTickCount64();
    deadline = now + timeout;
    if (deadline < now || deadline == ~(ULONGLONG)0)
        return ~(ULONGLONG)0 - 1;
    return deadline;
}

DWORD __stdcall __std_atomic_wait_get_remaining_timeout(ULONGLONG deadline)
{
    ULONGLONG now, rem;

    TRACE("(%s)\n", wine_dbgstr_longlong(deadline));

    if (deadline == ~(ULONGLONG)0)
        return INFINITE;

    now = GetTickCount64();
    if (now >= deadline)
        return 0;

    rem = deadline - now;
    return rem >= INFINITE ? (INFINITE - 1) : (DWORD)rem;
}

typedef BOOL (__stdcall *atomic_wait_callback_t)(const void *, void *, size_t, void *);

int __stdcall __std_atomic_wait_indirect(const void *storage, void *comparand,
        size_t size, void *param, atomic_wait_callback_t callback, DWORD timeout)
{
    struct wait_bucket *bucket;
    struct wait_entry entry;
    BOOL woke;

    TRACE("(%p %p %Iu %p %p %lu)\n", storage, comparand, size, param, callback, timeout);

    bucket = get_wait_bucket(storage);
    if (!callback(storage, comparand, size, param))
    {
        ReleaseSRWLockExclusive(&bucket->lock);
        return 1;
    }

    entry.addr = storage;
    entry.notified = FALSE;
    InitializeConditionVariable(&entry.cv);
    list_add_tail(&bucket->waiters, &entry.entry);

    woke = SleepConditionVariableSRW(&entry.cv, &bucket->lock, timeout, 0);
    if (!woke && !entry.notified)
        SetLastError(ERROR_TIMEOUT);

    list_remove(&entry.entry);
    ReleaseSRWLockExclusive(&bucket->lock);
    return (woke || entry.notified) ? 1 : 0;
}

void __stdcall __std_atomic_notify_one_indirect(const void *addr)
{
    struct wait_bucket *bucket;
    struct wait_entry *entry;

    TRACE("(%p)\n", addr);

    bucket = get_wait_bucket(addr);
    LIST_FOR_EACH_ENTRY(entry, &bucket->waiters, struct wait_entry, entry)
    {
        if (entry->addr == addr && !entry->notified)
        {
            entry->notified = TRUE;
            WakeConditionVariable(&entry->cv);
            break;
        }
    }
    ReleaseSRWLockExclusive(&bucket->lock);
}

void __stdcall __std_atomic_notify_all_indirect(const void *addr)
{
    struct wait_bucket *bucket;
    struct wait_entry *entry;

    TRACE("(%p)\n", addr);

    bucket = get_wait_bucket(addr);
    LIST_FOR_EACH_ENTRY(entry, &bucket->waiters, struct wait_entry, entry)
    {
        if (entry->addr == addr)
        {
            entry->notified = TRUE;
            WakeConditionVariable(&entry->cv);
        }
    }
    ReleaseSRWLockExclusive(&bucket->lock);
}

enum tzdb_error
{
    TZDB_ERROR_SUCCESS,
    TZDB_ERROR_WIN,
    TZDB_ERROR_ICU,
};

struct tzdb_sys_info
{
    enum tzdb_error error;
    int64_t begin;
    int64_t end;
    int32_t offset;
    int32_t save;
    char *abbrev;
};

static char *wide_to_utf8_dup(const WCHAR *src)
{
    int len;
    char *dst;

    if (!src)
        return NULL;

    len = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);
    if (len <= 0)
        return NULL;

    dst = malloc(len);
    if (dst)
        WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, len, NULL, NULL);
    return dst;
}

struct tzdb_sys_info * __stdcall __std_tzdb_get_sys_info(const char *tz,
        size_t tz_len, int64_t sys_seconds)
{
    DYNAMIC_TIME_ZONE_INFORMATION tzd;
    struct tzdb_sys_info *info;
    BOOL matched = FALSE;
    DWORD idx = 0;

    TRACE("(%.*s %s)\n", (int)tz_len, tz ? tz : "", wine_dbgstr_longlong(sys_seconds));

    info = calloc(1, sizeof(*info));
    if (!info)
        return NULL;

    info->begin = INT64_MIN;
    info->end = INT64_MAX;

    if (tz && ((tz_len == 3 && !memcmp(tz, "UTC", 3)) ||
               (tz_len == 7 && !memcmp(tz, "Etc/UTC", 7)) ||
               (tz_len == 3 && !memcmp(tz, "GMT", 3))))
    {
        info->offset = 0;
        info->save = 0;
        info->abbrev = malloc(4);
        if (info->abbrev)
            memcpy(info->abbrev, "UTC", 4);
        return info;
    }

    if (tz && tz_len > 0)
    {
        typedef DWORD (WINAPI *pEnumDynamicTimeZoneInformation_t)(DWORD, PDYNAMIC_TIME_ZONE_INFORMATION);
        pEnumDynamicTimeZoneInformation_t pEnumDynTz = (pEnumDynamicTimeZoneInformation_t)GetProcAddress(
                GetModuleHandleW(L"kernelbase.dll"), "EnumDynamicTimeZoneInformation");
        WCHAR tz_w[128];
        int wlen = MultiByteToWideChar(CP_UTF8, 0, tz, (int)tz_len, tz_w, ARRAY_SIZE(tz_w) - 1);
        if (wlen > 0 && pEnumDynTz)
        {
            tz_w[wlen] = 0;
            while (!pEnumDynTz(idx++, &tzd))
            {
                if (!wcscmp(tzd.TimeZoneKeyName, tz_w) || !wcscmp(tzd.StandardName, tz_w))
                {
                    matched = TRUE;
                    break;
                }
            }
        }
    }

    if (!matched && GetDynamicTimeZoneInformation(&tzd) == TIME_ZONE_ID_INVALID)
    {
        info->error = TZDB_ERROR_WIN;
        return info;
    }

    info->offset = -(int32_t)(tzd.Bias * 60);
    info->save = 0;
    info->abbrev = wide_to_utf8_dup(tzd.StandardName);
    return info;
}

void __stdcall __std_tzdb_delete_sys_info(struct tzdb_sys_info *info)
{
    TRACE("(%p)\n", info);
    if (!info)
        return;
    free(info->abbrev);
    free(info);
}
