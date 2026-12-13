/*
 * Windows Firewall Base Library
 *
 * Copyright 2026 Wine contributors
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

#include <string.h>
#include <stdlib.h>

#include "fwbase_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(fwbase);

#define FW_HT_MAGIC 0x46574854 /* FWHT */

typedef struct fw_ht_node
{
    void *entry;
    struct fw_ht_node *next;
} FW_HT_NODE;

typedef struct fw_hashtable
{
    DWORD magic;
    DWORD bucket_count;
    DWORD count;
    DWORD (__stdcall *hash_fn)(const void *);
    int (__stdcall *cmp_fn)(const void *, const void *);
    FW_HT_NODE **buckets;
} FW_HASHTABLE;

typedef struct fw_array
{
    DWORD count;
    void *items;
} FW_ARRAY;

static CRITICAL_SECTION change_source_cs;
static CRITICAL_SECTION_DEBUG change_source_cs_debug =
{
    0, 0, &change_source_cs,
    { &change_source_cs_debug.ProcessLocksList, &change_source_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": change_source_cs") }
};
static CRITICAL_SECTION change_source_cs = { &change_source_cs_debug, -1, 0, 0, 0, 0 };

static HANDLE policy_change_event;
static HANDLE addr_change_event;

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);

    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            if (policy_change_event)
            {
                CloseHandle(policy_change_event);
                policy_change_event = NULL;
            }
            if (addr_change_event)
            {
                CloseHandle(addr_change_event);
                addr_change_event = NULL;
            }
        }
        break;
    }
    return TRUE;
}

/* =========================================================================
 * Memory management & overflow-safe arithmetic
 * ========================================================================= */

void * WINAPI FwBaseAlloc(SIZE_T size)
{
    if (!size)
        return NULL;
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

void * WINAPI FwAlloc(SIZE_T size)
{
    return FwBaseAlloc(size);
}

void WINAPI FwBaseFree(void *ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

void WINAPI FwFree(void *ptr)
{
    FwBaseFree(ptr);
}

HRESULT WINAPI FwSizeTAdd(SIZE_T a, SIZE_T b, SIZE_T *out)
{
    SIZE_T sum = a + b;

    if (out)
        *out = sum;
    if (sum < a)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    return S_OK;
}

HRESULT WINAPI FwSizeTMultiply(SIZE_T a, SIZE_T b, SIZE_T *out)
{
    SIZE_T prod = a * b;

    if (out)
        *out = prod;
    if (b && a > ((SIZE_T)-1) / b)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    return S_OK;
}

HRESULT WINAPI FwDWordMultiply(DWORD a, DWORD b, DWORD *out)
{
    DWORD prod = a * b;

    if (out)
        *out = prod;
    if (b && a > (~(DWORD)0) / b)
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    return S_OK;
}

void * WINAPI FwAllocArray(SIZE_T count, SIZE_T elem_size)
{
    SIZE_T total;

    if (FAILED(FwSizeTMultiply(count, elem_size, &total)))
        return NULL;
    return FwBaseAlloc(total);
}

HRESULT WINAPI FwBaseAllocCheckSize(SIZE_T count, SIZE_T elem_size, void **out)
{
    SIZE_T total;
    void *mem;

    if (!out)
        return E_INVALIDARG;
    *out = NULL;
    if (FAILED(FwSizeTMultiply(count, elem_size, &total)))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    if (!total)
        return S_OK;
    mem = FwBaseAlloc(total);
    if (!mem)
        return E_OUTOFMEMORY;
    *out = mem;
    return S_OK;
}

HRESULT WINAPI FwAllocCheckSize(SIZE_T count, SIZE_T elem_size, void **out)
{
    return FwBaseAllocCheckSize(count, elem_size, out);
}

HRESULT WINAPI FwInitMemoryMgr(void)
{
    TRACE("()\n");
    return S_OK;
}

void WINAPI FwShutdownMemoryMgr(void)
{
    TRACE("()\n");
}

void WINAPI FwEnableMemTracing(BOOL enable)
{
    TRACE("(%d)\n", enable);
}

void WINAPI FwSetMemLeakPolicy(DWORD policy)
{
    TRACE("(%lu)\n", policy);
}

void WINAPI FwVerifyNoHeapLeaks(void)
{
    TRACE("()\n");
}

/* =========================================================================
 * Error conversion, profile helpers, critical sections, handles, licensing
 * ========================================================================= */

BOOL WINAPI FwBoolIsEqual(BOOL a, BOOL b)
{
    return (!a && !b) || (a && b);
}

DWORD WINAPI FwHResultToWindowsError(HRESULT hr)
{
    if (SUCCEEDED(hr))
        return ERROR_SUCCESS;
    if (HRESULT_FACILITY(hr) == FACILITY_WIN32)
        return HRESULT_CODE(hr);
    return (DWORD)hr;
}

HRESULT WINAPI FwNtStatusToHResult(NTSTATUS status)
{
    DWORD err;

    if (status >= 0)
        return S_OK;
    err = RtlNtStatusToDosError(status);
    if (!err || err == ERROR_MR_MID_NOT_FOUND)
        return HRESULT_FROM_NT(status);
    return HRESULT_FROM_WIN32(err);
}

NTSTATUS WINAPI FwReportErrorAsNtStatus(const char *func, const char *file, NTSTATUS status)
{
    TRACE("(%s, %s, %#lx)\n", debugstr_a(func), debugstr_a(file), status);
    return status;
}

DWORD WINAPI FwReportErrorAsWinError(const char *func, const char *file, DWORD err)
{
    TRACE("(%s, %s, %lu)\n", debugstr_a(func), debugstr_a(file), err);
    return err;
}

HRESULT WINAPI FwReportReturnError(const char *func, HRESULT hr)
{
    TRACE("(%s, %#lx)\n", debugstr_a(func), hr);
    return hr;
}

DWORD WINAPI FwGetProfileIndexFromProfileType(DWORD profile_type)
{
    switch (profile_type)
    {
    case FW_PROFILE_TYPE_DOMAIN:
        return 0;
    case FW_PROFILE_TYPE_PRIVATE:
        return 1;
    case FW_PROFILE_TYPE_PUBLIC:
        return 2;
    case FW_PROFILE_TYPE_ALL:
        return 3;
    default:
        WARN("unknown profile type %#lx\n", profile_type);
        return 2;
    }
}

DWORD WINAPI FwGetProfileTypeFromProfileIndex(DWORD index)
{
    static const DWORD types[3] = { FW_PROFILE_TYPE_DOMAIN, FW_PROFILE_TYPE_PRIVATE, FW_PROFILE_TYPE_PUBLIC };

    if (index < 3)
        return types[index];
    WARN("invalid profile index %lu\n", index);
    return 0;
}

DWORD WINAPI FwGetStringId(DWORD code, DWORD flags, DWORD *out_id)
{
    FIXME("(%lu, %#lx, %p) stub\n", code, flags, out_id);
    if (out_id)
        *out_id = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI FwGetStringIdForStatusCode(DWORD status_code)
{
    FIXME("(%#lx) stub\n", status_code);
    return 0;
}

void WINAPI FwCloseHandle(HANDLE handle)
{
    if (handle && handle != INVALID_HANDLE_VALUE)
        CloseHandle(handle);
}

HRESULT WINAPI FwCriticalSectionCreate(FW_CRITICAL_SECTION *cs)
{
    if (!cs)
        return E_INVALIDARG;
    cs->initialized = FALSE;
    if (!InitializeCriticalSectionAndSpinCount(&cs->cs, 4000))
        return HRESULT_FROM_WIN32(GetLastError());
    cs->initialized = TRUE;
    return S_OK;
}

void WINAPI FwCriticalSectionDestroy(FW_CRITICAL_SECTION *cs)
{
    if (!cs || !cs->initialized)
        return;
    DeleteCriticalSection(&cs->cs);
    cs->initialized = FALSE;
}

void WINAPI FwCriticalSectionEnter(FW_CRITICAL_SECTION *cs)
{
    if (!cs || !cs->initialized)
        return;
    EnterCriticalSection(&cs->cs);
}

void WINAPI FwCriticalSectionLeave(FW_CRITICAL_SECTION *cs)
{
    if (!cs || !cs->initialized)
        return;
    LeaveCriticalSection(&cs->cs);
}

BOOL WINAPI FwLicensingIsIoT(void)
{
    return FALSE;
}

BOOL WINAPI FwLicensingIsNetIsolationOnly(void)
{
    return FALSE;
}

BOOL WINAPI FwLicensingIsVAILContainer(void)
{
    return FALSE;
}

BOOL WINAPI FwLicensingIsXbox(void)
{
    return FALSE;
}

HRESULT WINAPI FwCreateDirectory(const WCHAR *path)
{
    if (!path || !*path)
        return E_INVALIDARG;
    if (CreateDirectoryW(path, NULL))
        return S_OK;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
        return S_OK;
    return HRESULT_FROM_WIN32(GetLastError());
}

HRESULT WINAPI FwEnablePrivilege(DWORD privilege)
{
    FIXME("(%lu) stub\n", privilege);
    return S_OK;
}

HRESULT WINAPI FwReleasePrivilege(DWORD privilege)
{
    FIXME("(%lu) stub\n", privilege);
    return S_OK;
}

/* =========================================================================
 * Change sources & triggers
 * ========================================================================= */

HRESULT WINAPI FwAddrChangeSourceInitialize(void)
{
    EnterCriticalSection(&change_source_cs);
    if (!addr_change_event)
        addr_change_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    LeaveCriticalSection(&change_source_cs);
    return addr_change_event ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

void WINAPI FwAddrChangeSourceShutdown(void)
{
    EnterCriticalSection(&change_source_cs);
    if (addr_change_event)
    {
        CloseHandle(addr_change_event);
        addr_change_event = NULL;
    }
    LeaveCriticalSection(&change_source_cs);
}

void WINAPI FwAddrChangeSourceSignal(void)
{
    EnterCriticalSection(&change_source_cs);
    if (addr_change_event)
    {
        SetEvent(addr_change_event);
        ResetEvent(addr_change_event);
    }
    LeaveCriticalSection(&change_source_cs);
}

HRESULT WINAPI FwChangeSourceInitialize(void)
{
    EnterCriticalSection(&change_source_cs);
    if (!policy_change_event)
        policy_change_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    LeaveCriticalSection(&change_source_cs);
    return policy_change_event ? S_OK : HRESULT_FROM_WIN32(GetLastError());
}

void WINAPI FwChangeSourceShutdown(void)
{
    EnterCriticalSection(&change_source_cs);
    if (policy_change_event)
    {
        CloseHandle(policy_change_event);
        policy_change_event = NULL;
    }
    LeaveCriticalSection(&change_source_cs);
}

void WINAPI FwChangeSourceSignal(void)
{
    EnterCriticalSection(&change_source_cs);
    if (policy_change_event)
    {
        SetEvent(policy_change_event);
        ResetEvent(policy_change_event);
    }
    LeaveCriticalSection(&change_source_cs);
}

void WINAPI FwChangeSourceSignalStart(void)
{
    FwChangeSourceSignal();
}

HRESULT WINAPI FwChangeSinkCreate(DWORD source, void *callback, void **sink)
{
    HANDLE evt;

    TRACE("(%lu, %p, %p)\n", source, callback, sink);
    if (!sink)
        return E_INVALIDARG;
    evt = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!evt)
        return HRESULT_FROM_WIN32(GetLastError());
    *sink = evt;
    return S_OK;
}

void WINAPI FwChangeSinkDestroy(void *sink)
{
    TRACE("(%p)\n", sink);
    if (sink)
        CloseHandle((HANDLE)sink);
}

HANDLE WINAPI FwTriggerGetEventForSource(DWORD source)
{
    TRACE("(%lu)\n", source);
    if (source == 1)
    {
        FwAddrChangeSourceInitialize();
        return addr_change_event;
    }
    FwChangeSourceInitialize();
    return policy_change_event;
}

HRESULT WINAPI FwTriggerRearm(HANDLE trigger)
{
    TRACE("(%p)\n", trigger);
    if (!trigger)
        return E_INVALIDARG;
    ResetEvent(trigger);
    return S_OK;
}

HRESULT WINAPI FwTriggerRegisterWait(HANDLE trigger, void *callback, void *context)
{
    FIXME("(%p, %p, %p) stub\n", trigger, callback, context);
    if (!trigger)
        return E_INVALIDARG;
    return S_OK;
}

void WINAPI FwTriggerUnregisterWait(HANDLE wait_handle)
{
    FIXME("(%p) stub\n", wait_handle);
}

/* =========================================================================
 * Hashtable implementation
 * ========================================================================= */

static DWORD default_hash(const void *entry)
{
    ULONG_PTR v = (ULONG_PTR)entry;
    return (DWORD)(v ^ (v >> 16));
}

static int default_cmp(const void *a, const void *b)
{
    if (a == b)
        return 0;
    return (a < b) ? -1 : 1;
}

HRESULT WINAPI FwHashtableCreate(void **out_table)
{
    FW_HASHTABLE *ht;

    if (!out_table)
        return E_INVALIDARG;
    *out_table = NULL;
    ht = FwBaseAlloc(sizeof(*ht));
    if (!ht)
        return E_OUTOFMEMORY;
    ht->magic = FW_HT_MAGIC;
    ht->bucket_count = 32;
    ht->buckets = FwAllocArray(ht->bucket_count, sizeof(FW_HT_NODE *));
    if (!ht->buckets)
    {
        FwBaseFree(ht);
        return E_OUTOFMEMORY;
    }
    *out_table = ht;
    return S_OK;
}

void WINAPI FwHashtableEmpty(void *table, void (__stdcall *free_fn)(void *))
{
    FW_HASHTABLE *ht = table;
    DWORD i;

    if (!ht || ht->magic != FW_HT_MAGIC)
        return;
    for (i = 0; i < ht->bucket_count; i++)
    {
        FW_HT_NODE *node = ht->buckets[i];
        while (node)
        {
            FW_HT_NODE *next = node->next;
            if (free_fn && node->entry)
                free_fn(node->entry);
            FwBaseFree(node);
            node = next;
        }
        ht->buckets[i] = NULL;
    }
    ht->count = 0;
}

void WINAPI FwHashtableDestroy(void *table, void (__stdcall *free_fn)(void *))
{
    FW_HASHTABLE *ht = table;

    if (!ht || ht->magic != FW_HT_MAGIC)
        return;
    FwHashtableEmpty(ht, free_fn);
    FwBaseFree(ht->buckets);
    ht->magic = 0;
    FwBaseFree(ht);
}

BOOL WINAPI FwHashtableIsEmpty(void *table)
{
    FW_HASHTABLE *ht = table;
    if (!ht || ht->magic != FW_HT_MAGIC)
        return TRUE;
    return ht->count == 0;
}

HRESULT WINAPI FwHashtableInsert(void *table, void *entry)
{
    FW_HASHTABLE *ht = table;
    DWORD idx;
    FW_HT_NODE *node;

    if (!ht || ht->magic != FW_HT_MAGIC || !entry)
        return E_INVALIDARG;
    idx = (ht->hash_fn ? ht->hash_fn(entry) : default_hash(entry)) % ht->bucket_count;
    node = FwBaseAlloc(sizeof(*node));
    if (!node)
        return E_OUTOFMEMORY;
    node->entry = entry;
    node->next = ht->buckets[idx];
    ht->buckets[idx] = node;
    ht->count++;
    return S_OK;
}

HRESULT WINAPI FwHashtableFind(void *table, const void *key, void **out_entry)
{
    FW_HASHTABLE *ht = table;
    DWORD idx;
    FW_HT_NODE *node;

    if (out_entry)
        *out_entry = NULL;
    if (!ht || ht->magic != FW_HT_MAGIC || !key)
        return E_INVALIDARG;
    idx = (ht->hash_fn ? ht->hash_fn(key) : default_hash(key)) % ht->bucket_count;
    for (node = ht->buckets[idx]; node; node = node->next)
    {
        int cmp = ht->cmp_fn ? ht->cmp_fn(node->entry, key) : default_cmp(node->entry, key);
        if (!cmp)
        {
            if (out_entry)
                *out_entry = node->entry;
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

void * WINAPI FwHashtableRemove(void *table, const void *key)
{
    FW_HASHTABLE *ht = table;
    DWORD idx;
    FW_HT_NODE **pp;

    if (!ht || ht->magic != FW_HT_MAGIC || !key)
        return NULL;
    idx = (ht->hash_fn ? ht->hash_fn(key) : default_hash(key)) % ht->bucket_count;
    for (pp = &ht->buckets[idx]; *pp; pp = &(*pp)->next)
    {
        FW_HT_NODE *node = *pp;
        int cmp = ht->cmp_fn ? ht->cmp_fn(node->entry, key) : default_cmp(node->entry, key);
        if (!cmp)
        {
            void *entry = node->entry;
            *pp = node->next;
            FwBaseFree(node);
            ht->count--;
            return entry;
        }
    }
    return NULL;
}

void * WINAPI FwHashtableGetNext(void *table, DWORD *cursor)
{
    FW_HASHTABLE *ht = table;
    DWORD seen = 0, target, i;

    if (!ht || ht->magic != FW_HT_MAGIC || !cursor)
        return NULL;
    target = *cursor;
    for (i = 0; i < ht->bucket_count; i++)
    {
        FW_HT_NODE *node;
        for (node = ht->buckets[i]; node; node = node->next)
        {
            if (seen == target)
            {
                (*cursor)++;
                return node->entry;
            }
            seen++;
        }
    }
    return NULL;
}

HRESULT WINAPI FwRestructureHashtable(void *table)
{
    FW_HASHTABLE *ht = table;
    if (!ht || ht->magic != FW_HT_MAGIC)
        return E_INVALIDARG;
    return S_OK;
}

/* =========================================================================
 * Dynamic array helpers
 * ========================================================================= */

HRESULT WINAPI FwArrayAppend(SIZE_T elem_size, void (__stdcall *copy_fn)(const void *, void *),
                             FW_ARRAY *arr, const void *elem)
{
    BYTE *new_items;
    SIZE_T new_size;

    if (!arr || !elem || !elem_size)
        return E_INVALIDARG;
    if (FAILED(FwSizeTMultiply(arr->count + 1, elem_size, &new_size)))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    new_items = FwBaseAlloc(new_size);
    if (!new_items)
        return E_OUTOFMEMORY;
    if (arr->count && arr->items)
        memcpy(new_items, arr->items, arr->count * elem_size);
    if (copy_fn)
        copy_fn(elem, new_items + arr->count * elem_size);
    else
        memcpy(new_items + arr->count * elem_size, elem, elem_size);
    FwBaseFree(arr->items);
    arr->items = new_items;
    arr->count++;
    return S_OK;
}

HRESULT WINAPI FwArrayCat(SIZE_T elem_size, void (__stdcall *copy_fn)(const void *, void *),
                          void (__stdcall *destroy_fn)(void *), FW_ARRAY *dst,
                          const FW_ARRAY *src1, const FW_ARRAY *src2)
{
    FIXME("(%s, %p, %p, %p, %p, %p) stub\n", wine_dbgstr_longlong(elem_size),
          copy_fn, destroy_fn, dst, src1, src2);
    if (!dst)
        return E_INVALIDARG;
    dst->count = 0;
    dst->items = NULL;
    return S_OK;
}

HRESULT WINAPI FwArrayCopy(SIZE_T elem_size, void (__stdcall *copy_fn)(const void *, void *),
                           void (__stdcall *destroy_fn)(void *), const FW_ARRAY *src, FW_ARRAY *dst)
{
    SIZE_T total;
    DWORD i;

    if (!src || !dst || !elem_size)
        return E_INVALIDARG;
    dst->count = 0;
    dst->items = NULL;
    if (!src->count || !src->items)
        return S_OK;
    if (FAILED(FwSizeTMultiply(src->count, elem_size, &total)))
        return HRESULT_FROM_WIN32(ERROR_ARITHMETIC_OVERFLOW);
    dst->items = FwBaseAlloc(total);
    if (!dst->items)
        return E_OUTOFMEMORY;
    if (copy_fn)
    {
        for (i = 0; i < src->count; i++)
            copy_fn((const BYTE *)src->items + i * elem_size, (BYTE *)dst->items + i * elem_size);
    }
    else
    {
        memcpy(dst->items, src->items, total);
    }
    dst->count = src->count;
    return S_OK;
}

HRESULT WINAPI FwArrayCreateFromRegistry(HKEY key, const WCHAR *subkey, SIZE_T elem_size,
                                         void *decode_fn, void *destroy_fn, void *ctx, FW_ARRAY *out)
{
    FIXME("(%p, %s, %s, %p, %p, %p, %p) stub\n", key, debugstr_w(subkey),
          wine_dbgstr_longlong(elem_size), decode_fn, destroy_fn, ctx, out);
    if (!out)
        return E_INVALIDARG;
    out->count = 0;
    out->items = NULL;
    return S_OK;
}

void WINAPI FwArrayDestroy(SIZE_T elem_size, void (__stdcall *destroy_fn)(void *), FW_ARRAY *arr)
{
    DWORD i;

    if (!arr)
        return;
    if (arr->items)
    {
        if (destroy_fn && elem_size)
        {
            for (i = 0; i < arr->count; i++)
                destroy_fn((BYTE *)arr->items + i * elem_size);
        }
        FwBaseFree(arr->items);
        arr->items = NULL;
    }
    arr->count = 0;
}

HRESULT WINAPI FwArrayErase(SIZE_T elem_size, void (__stdcall *destroy_fn)(void *),
                            FW_ARRAY *arr, DWORD index)
{
    BYTE *base;

    if (!arr || !elem_size || index >= arr->count || !arr->items)
        return E_INVALIDARG;
    base = arr->items;
    if (destroy_fn)
        destroy_fn(base + index * elem_size);
    if (index + 1 < arr->count)
        memmove(base + index * elem_size, base + (index + 1) * elem_size,
                (arr->count - index - 1) * elem_size);
    arr->count--;
    return S_OK;
}

/* =========================================================================
 * Hash context helpers
 * ========================================================================= */

HRESULT WINAPI FwInitializeHashContext(void *ctx)
{
    TRACE("(%p)\n", ctx);
    if (!ctx)
        return E_INVALIDARG;
    *(DWORD *)ctx = 0x811c9dc5;
    return S_OK;
}

HRESULT WINAPI FwUpdateHash(void *ctx, const BYTE *data, DWORD len)
{
    DWORD h, i;

    if (!ctx || (len && !data))
        return E_INVALIDARG;
    h = *(DWORD *)ctx;
    for (i = 0; i < len; i++)
    {
        h ^= data[i];
        h *= 0x01000193;
    }
    *(DWORD *)ctx = h;
    return S_OK;
}

HRESULT WINAPI FwFinalHash(void *ctx)
{
    TRACE("(%p)\n", ctx);
    if (!ctx)
        return E_INVALIDARG;
    return S_OK;
}

/* =========================================================================
 * Security, SID, Token, Metadata, Path & RPC helpers
 * ========================================================================= */

HRESULT WINAPI FwSidCreate(DWORD auth, DWORD sub_auth_count, void **out_sid)
{
    FIXME("(%lu, %lu, %p) stub\n", auth, sub_auth_count, out_sid);
    if (out_sid)
        *out_sid = NULL;
    return E_NOTIMPL;
}

void WINAPI FwSidDestroy(void *sid)
{
    FwBaseFree(sid);
}

HRESULT WINAPI FwServiceSidCreateInPlace(const WCHAR *service_name, void *sid_buf)
{
    FIXME("(%s, %p) stub\n", debugstr_w(service_name), sid_buf);
    return E_NOTIMPL;
}

HRESULT WINAPI FwLookupAccountSid(PSID sid, WCHAR **name, WCHAR **domain)
{
    DWORD name_len = 0, dom_len = 0;
    SID_NAME_USE use;
    WCHAR *n, *d;

    if (name) *name = NULL;
    if (domain) *domain = NULL;
    if (!sid)
        return E_INVALIDARG;

    LookupAccountSidW(NULL, sid, NULL, &name_len, NULL, &dom_len, &use);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        return HRESULT_FROM_WIN32(GetLastError());

    n = FwBaseAlloc((name_len + 1) * sizeof(WCHAR));
    d = FwBaseAlloc((dom_len + 1) * sizeof(WCHAR));
    if (!n || !d)
    {
        FwBaseFree(n);
        FwBaseFree(d);
        return E_OUTOFMEMORY;
    }
    if (!LookupAccountSidW(NULL, sid, n, &name_len, d, &dom_len, &use))
    {
        DWORD err = GetLastError();
        FwBaseFree(n);
        FwBaseFree(d);
        return HRESULT_FROM_WIN32(err);
    }
    if (name) *name = n;
    else FwBaseFree(n);
    if (domain) *domain = d;
    else FwBaseFree(d);
    return S_OK;
}

HRESULT WINAPI FwGetTokenInformation(HANDLE token, TOKEN_INFORMATION_CLASS cls, void **out_info, DWORD *out_len)
{
    DWORD needed = 0;
    void *buf;

    if (out_info) *out_info = NULL;
    if (out_len) *out_len = 0;
    if (!out_info)
        return E_INVALIDARG;

    GetTokenInformation(token, cls, NULL, 0, &needed);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || !needed)
        return HRESULT_FROM_WIN32(GetLastError());

    buf = FwBaseAlloc(needed);
    if (!buf)
        return E_OUTOFMEMORY;
    if (!GetTokenInformation(token, cls, buf, needed, &needed))
    {
        DWORD err = GetLastError();
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(err);
    }
    *out_info = buf;
    if (out_len) *out_len = needed;
    return S_OK;
}

HRESULT WINAPI FwGetRpcCallersProcessImageName(void *rpc_handle, WCHAR **image_name)
{
    FIXME("(%p, %p) stub\n", rpc_handle, image_name);
    if (image_name)
        *image_name = NULL;
    return E_NOTIMPL;
}

HRESULT WINAPI FwGetRpcCallersProcessInfo(void *rpc_handle, void **info)
{
    FIXME("(%p, %p) stub\n", rpc_handle, info);
    if (info)
        *info = NULL;
    return E_NOTIMPL;
}

void WINAPI FwFreeRpcCallersProcessInfo(void *info)
{
    FwBaseFree(info);
}

void WINAPI FwFreeCertCriteria(void *criteria)
{
    FwBaseFree(criteria);
}

HRESULT WINAPI FwGetAppBlockList(void **list)
{
    FIXME("(%p) stub\n", list);
    if (list)
        *list = NULL;
    return S_OK;
}

HRESULT WINAPI FwMetaDataCopy(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst)
        *dst = NULL;
    return S_OK;
}

void WINAPI FwMetaDataFree(void *meta)
{
    FwBaseFree(meta);
}

HRESULT WINAPI FwMetaDataAddEnforcementState(void *meta, DWORD state)
{
    FIXME("(%p, %lu) stub\n", meta, state);
    return S_OK;
}

BOOL WINAPI FwMetaDataIsEnforcementStatePresent(const void *meta, DWORD state)
{
    FIXME("(%p, %lu) stub\n", meta, state);
    return FALSE;
}

HRESULT WINAPI FwMarshalledMetaDataCopy(const void *src, void **dst)
{
    FIXME("(%p, %p) stub\n", src, dst);
    if (dst)
        *dst = NULL;
    return S_OK;
}

HRESULT WINAPI FwMarshalledMetaDataInitialize(void *meta)
{
    TRACE("(%p)\n", meta);
    if (!meta)
        return E_INVALIDARG;
    return S_OK;
}

HRESULT WINAPI FwConstructRemoteMachineSPN(const WCHAR *machine, WCHAR **spn)
{
    if (spn)
        *spn = NULL;
    if (!machine || !spn)
        return E_INVALIDARG;
    return FwStringBuild(spn, L"host/", machine, NULL);
}

HRESULT WINAPI FwIsMachineLocalHost(const WCHAR *machine, BOOL *is_local)
{
    WCHAR comp[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp);

    if (!is_local)
        return E_INVALIDARG;
    if (!machine || !*machine || !wcscmp(machine, L".") ||
        !_wcsicmp(machine, L"localhost") || !wcscmp(machine, L"127.0.0.1") ||
        !wcscmp(machine, L"::1"))
    {
        *is_local = TRUE;
        return S_OK;
    }
    if (GetComputerNameW(comp, &len) && !_wcsicmp(machine, comp))
    {
        *is_local = TRUE;
        return S_OK;
    }
    *is_local = FALSE;
    return S_OK;
}

HRESULT WINAPI FwExpandEnvironmentStrings(const WCHAR *src, WCHAR **dst)
{
    DWORD needed;
    WCHAR *buf;

    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    needed = ExpandEnvironmentStringsW(src, NULL, 0);
    if (!needed)
        return HRESULT_FROM_WIN32(GetLastError());
    buf = FwBaseAlloc(needed * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (!ExpandEnvironmentStringsW(src, buf, needed))
    {
        DWORD err = GetLastError();
        FwBaseFree(buf);
        return HRESULT_FROM_WIN32(err);
    }
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwGetLongPathName(const WCHAR *src, WCHAR **dst, BOOL *not_found)
{
    DWORD needed;
    WCHAR *buf;

    if (not_found) *not_found = FALSE;
    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    needed = GetLongPathNameW(src, NULL, 0);
    if (!needed)
    {
        if (not_found) *not_found = TRUE;
        return FwStringCopy(src, dst);
    }
    buf = FwBaseAlloc((needed + 1) * sizeof(WCHAR));
    if (!buf)
        return E_OUTOFMEMORY;
    if (!GetLongPathNameW(src, buf, needed + 1))
    {
        FwBaseFree(buf);
        if (not_found) *not_found = TRUE;
        return FwStringCopy(src, dst);
    }
    *dst = buf;
    return S_OK;
}

HRESULT WINAPI FwGetExpandedCanonicalLongPathName(const WCHAR *src, WCHAR **dst, BOOL *not_found)
{
    WCHAR *expanded = NULL;
    HRESULT hr;

    if (not_found) *not_found = FALSE;
    if (!dst)
        return E_INVALIDARG;
    *dst = NULL;
    if (!src)
        return S_OK;
    hr = FwExpandEnvironmentStrings(src, &expanded);
    if (FAILED(hr))
        return hr;
    hr = FwGetLongPathName(expanded, dst, not_found);
    FwBaseFree(expanded);
    return hr;
}

HRESULT WINAPI FwGetSysPathName(const WCHAR *src, WCHAR **dst)
{
    return FwStringCopy(src, dst);
}

HRESULT WINAPI FwSubstituteDeviceName(const WCHAR *src, WCHAR **dst)
{
    return FwStringCopy(src, dst);
}
