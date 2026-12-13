/*
 * Windows Deployment Services Core (wdscore.dll) - Blackboard Store
 *
 * Copyright 2026 Kombucha Contributors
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

#include "wdscore_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wdscore);

#define BB_HANDLE_BASE 0x64
#define BB_MAX_SLOTS   64

typedef struct _BB_ENTRY
{
    struct _BB_ENTRY *next;
    LPWSTR key;
    LPWSTR val_name;
    WDS_DATA data;
    BOOL locked;
} BB_ENTRY;

typedef struct _BB_STORE
{
    BOOL in_use;
    DWORD flags;
    LPWSTR name;
    BB_ENTRY *entries;
} BB_STORE;

typedef struct _BB_ENUM_CTX
{
    DWORD magic;
    HANDLE bb;
    LPWSTR key_filter;
    LPWSTR val_filter;
    BB_ENTRY **snapshot;
    DWORD count;
    DWORD index;
} BB_ENUM_CTX;

#define BB_ENUM_MAGIC 0x4242454e /* 'BBEN' */

static CRITICAL_SECTION g_bb_cs;
static BOOL g_bb_init = FALSE;
static BB_STORE g_bb_slots[BB_MAX_SLOTS];

void wdscore_blackboard_init(void)
{
    if (!g_bb_init)
    {
        InitializeCriticalSection(&g_bb_cs);
        memset(g_bb_slots, 0, sizeof(g_bb_slots));
        g_bb_init = TRUE;
    }
}

static void free_bb_store(BB_STORE *bb)
{
    BB_ENTRY *e, *next;

    for (e = bb->entries; e; e = next)
    {
        next = e->next;
        HeapFree(GetProcessHeap(), 0, e->key);
        HeapFree(GetProcessHeap(), 0, e->val_name);
        WdsFreeData(&e->data);
        HeapFree(GetProcessHeap(), 0, e);
    }
    HeapFree(GetProcessHeap(), 0, bb->name);
    memset(bb, 0, sizeof(*bb));
}

void wdscore_blackboard_cleanup(void)
{
    int i;

    if (!g_bb_init)
        return;

    EnterCriticalSection(&g_bb_cs);
    for (i = 0; i < BB_MAX_SLOTS; i++)
    {
        if (g_bb_slots[i].in_use)
            free_bb_store(&g_bb_slots[i]);
    }
    LeaveCriticalSection(&g_bb_cs);
    DeleteCriticalSection(&g_bb_cs);
    g_bb_init = FALSE;
}

static BB_STORE *lookup_bb_locked(HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle;

    if (idx < BB_HANDLE_BASE || idx >= BB_HANDLE_BASE + BB_MAX_SLOTS)
        return NULL;

    idx -= BB_HANDLE_BASE;
    if (!g_bb_slots[idx].in_use)
        return NULL;

    return &g_bb_slots[idx];
}

static LPWSTR dup_wstr(LPCWSTR s)
{
    DWORD bytes;
    LPWSTR copy;

    if (!s)
        return NULL;
    bytes = (lstrlenW(s) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (copy)
        memcpy(copy, s, bytes);
    return copy;
}

static BB_ENTRY *find_entry_locked(BB_STORE *bb, LPCWSTR key, LPCWSTR val_name)
{
    BB_ENTRY *e;

    for (e = bb->entries; e; e = e->next)
    {
        if (!lstrcmpiW(e->key, key) && !lstrcmpiW(e->val_name, val_name))
            return e;
    }
    return NULL;
}

/***********************************************************************
 *          WdsCreateBlackboard (wdscore.@)
 */
HANDLE WINAPI WdsCreateBlackboard(DWORD flags, LPCWSTR name, PVOID reserved)
{
    int i;
    HANDLE ret = NULL;

    TRACE("(%#lx, %s, %p)\n", (unsigned long)flags, debugstr_w(name), reserved);

    if (!name || !name[0])
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    wdscore_blackboard_init();

    EnterCriticalSection(&g_bb_cs);
    for (i = 0; i < BB_MAX_SLOTS; i++)
    {
        if (!g_bb_slots[i].in_use)
        {
            g_bb_slots[i].in_use = TRUE;
            g_bb_slots[i].flags = flags;
            g_bb_slots[i].name = dup_wstr(name);
            g_bb_slots[i].entries = NULL;
            ret = (HANDLE)(ULONG_PTR)(BB_HANDLE_BASE + i);
            break;
        }
    }
    LeaveCriticalSection(&g_bb_cs);

    if (!ret)
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return ret;
}

/***********************************************************************
 *          WdsDestroyBlackboard (wdscore.@)
 */
BOOL WINAPI WdsDestroyBlackboard(HANDLE handle)
{
    BB_STORE *bb;

    TRACE("(%p)\n", handle);

    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    free_bb_store(bb);
    LeaveCriticalSection(&g_bb_cs);
    return TRUE;
}

/***********************************************************************
 *          WdsValidBlackboard (wdscore.@)
 */
BOOL WINAPI WdsValidBlackboard(HANDLE handle)
{
    BOOL valid = FALSE;

    TRACE("(%p)\n", handle);

    if (!g_bb_init)
        return FALSE;

    EnterCriticalSection(&g_bb_cs);
    valid = (lookup_bb_locked(handle) != NULL);
    LeaveCriticalSection(&g_bb_cs);
    return valid;
}

/***********************************************************************
 *          WdsSetBlackboardValue (wdscore.@)
 */
BOOL WINAPI WdsSetBlackboardValue(HANDLE handle, LPCWSTR key, LPCWSTR val_name, const WDS_DATA *data)
{
    BB_STORE *bb;
    BB_ENTRY *e;
    WDS_DATA copy;

    TRACE("(%p, %s, %s, %p)\n", handle, debugstr_w(key), debugstr_w(val_name), data);

    if (!key || !val_name || !data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    if (!WdsDuplicateData(data, &copy))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        WdsFreeData(&copy);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    e = find_entry_locked(bb, key, val_name);
    if (e)
    {
        if (e->locked)
        {
            LeaveCriticalSection(&g_bb_cs);
            WdsFreeData(&copy);
            SetLastError(ERROR_ACCESS_DENIED);
            return FALSE;
        }
        WdsFreeData(&e->data);
        e->data = copy;
    }
    else
    {
        e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*e));
        if (!e)
        {
            LeaveCriticalSection(&g_bb_cs);
            WdsFreeData(&copy);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        e->key = dup_wstr(key);
        e->val_name = dup_wstr(val_name);
        e->data = copy;
        e->next = bb->entries;
        bb->entries = e;
    }
    LeaveCriticalSection(&g_bb_cs);
    return TRUE;
}

/***********************************************************************
 *          WdsGetBlackboardValue (wdscore.@)
 */
BOOL WINAPI WdsGetBlackboardValue(HANDLE handle, LPCWSTR key, LPCWSTR val_name, WDS_DATA *out_data)
{
    BB_STORE *bb;
    BB_ENTRY *e;
    BOOL ok = FALSE;

    TRACE("(%p, %s, %s, %p)\n", handle, debugstr_w(key), debugstr_w(val_name), out_data);

    if (!key || !val_name || !out_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    e = find_entry_locked(bb, key, val_name);
    if (e)
        ok = WdsDuplicateData(&e->data, out_data);
    LeaveCriticalSection(&g_bb_cs);

    if (!e)
        SetLastError(ERROR_NOT_FOUND);
    return ok;
}

/***********************************************************************
 *          WdsDeleteBlackboardValue (wdscore.@)
 */
BOOL WINAPI WdsDeleteBlackboardValue(HANDLE handle, LPCWSTR key, LPCWSTR val_name)
{
    BB_STORE *bb;
    BB_ENTRY **pp, *e;

    TRACE("(%p, %s, %s)\n", handle, debugstr_w(key), debugstr_w(val_name));

    if (!key || !val_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    for (pp = &bb->entries; *pp; pp = &(*pp)->next)
    {
        e = *pp;
        if (!lstrcmpiW(e->key, key) && !lstrcmpiW(e->val_name, val_name))
        {
            if (e->locked)
            {
                LeaveCriticalSection(&g_bb_cs);
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }
            *pp = e->next;
            HeapFree(GetProcessHeap(), 0, e->key);
            HeapFree(GetProcessHeap(), 0, e->val_name);
            WdsFreeData(&e->data);
            HeapFree(GetProcessHeap(), 0, e);
            LeaveCriticalSection(&g_bb_cs);
            return TRUE;
        }
    }

    LeaveCriticalSection(&g_bb_cs);
    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

/***********************************************************************
 *          WdsLockBlackboardValue (wdscore.@)
 */
BOOL WINAPI WdsLockBlackboardValue(HANDLE handle, LPCWSTR key, LPCWSTR val_name, BOOL lock)
{
    BB_STORE *bb;
    BB_ENTRY *e;

    TRACE("(%p, %s, %s, %d)\n", handle, debugstr_w(key), debugstr_w(val_name), lock);

    if (!key || !val_name)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    e = find_entry_locked(bb, key, val_name);
    if (!e)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_NOT_FOUND);
        return FALSE;
    }

    e->locked = lock ? TRUE : FALSE;
    LeaveCriticalSection(&g_bb_cs);
    return TRUE;
}

/***********************************************************************
 *          WdsGetBlackboardStringW (wdscore.@)
 */
BOOL WINAPI WdsGetBlackboardStringW(HANDLE handle, LPCWSTR key, LPCWSTR val_name,
                                    LPWSTR buf, DWORD buf_chars)
{
    WDS_DATA data;
    DWORD len;

    TRACE("(%p, %s, %s, %p, %lu)\n", handle, debugstr_w(key), debugstr_w(val_name),
          buf, (unsigned long)buf_chars);

    if (!buf || !buf_chars)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!WdsGetBlackboardValue(handle, key, val_name, &data))
        return FALSE;

    if (data.Type == WDS_DATA_TYPE_STRINGW && data.u.StringW)
    {
        len = lstrlenW(data.u.StringW);
        if (len + 1 > buf_chars)
        {
            WdsFreeData(&data);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        memcpy(buf, data.u.StringW, (len + 1) * sizeof(WCHAR));
        WdsFreeData(&data);
        return TRUE;
    }

    WdsFreeData(&data);
    SetLastError(ERROR_INVALID_DATATYPE);
    return FALSE;
}

/***********************************************************************
 *          WdsGetBlackboardStringA (wdscore.@)
 */
BOOL WINAPI WdsGetBlackboardStringA(HANDLE handle, LPCWSTR key, LPCWSTR val_name,
                                    LPSTR buf, DWORD buf_chars)
{
    WDS_DATA data;
    int needed;

    TRACE("(%p, %s, %s, %p, %lu)\n", handle, debugstr_w(key), debugstr_w(val_name),
          buf, (unsigned long)buf_chars);

    if (!buf || !buf_chars)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!WdsGetBlackboardValue(handle, key, val_name, &data))
        return FALSE;

    if (data.Type == WDS_DATA_TYPE_STRINGA && data.u.StringA)
    {
        DWORD len = lstrlenA(data.u.StringA);
        if (len + 1 > buf_chars)
        {
            WdsFreeData(&data);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        memcpy(buf, data.u.StringA, len + 1);
        WdsFreeData(&data);
        return TRUE;
    }
    if (data.Type == WDS_DATA_TYPE_STRINGW && data.u.StringW)
    {
        needed = WideCharToMultiByte(CP_ACP, 0, data.u.StringW, -1, NULL, 0, NULL, NULL);
        if (needed <= 0 || (DWORD)needed > buf_chars)
        {
            WdsFreeData(&data);
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        WideCharToMultiByte(CP_ACP, 0, data.u.StringW, -1, buf, buf_chars, NULL, NULL);
        WdsFreeData(&data);
        return TRUE;
    }

    WdsFreeData(&data);
    SetLastError(ERROR_INVALID_DATATYPE);
    return FALSE;
}

/***********************************************************************
 *          WdsGetBlackboardBinaryData (wdscore.@)
 */
BOOL WINAPI WdsGetBlackboardBinaryData(HANDLE handle, LPCWSTR key, LPCWSTR val_name,
                                       BYTE **out_buf, DWORD *out_size, PVOID reserved)
{
    WDS_DATA data;
    BYTE *copy;

    TRACE("(%p, %s, %s, %p, %p, %p)\n", handle, debugstr_w(key), debugstr_w(val_name),
          out_buf, out_size, reserved);

    if (!out_buf || !out_size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *out_buf = NULL;
    *out_size = 0;

    if (!WdsGetBlackboardValue(handle, key, val_name, &data))
        return FALSE;

    if (data.Type != WDS_DATA_TYPE_BINARY || !data.u.Binary)
    {
        WdsFreeData(&data);
        SetLastError(ERROR_INVALID_DATATYPE);
        return FALSE;
    }

    copy = HeapAlloc(GetProcessHeap(), 0, data.Size);
    if (!copy)
    {
        WdsFreeData(&data);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    memcpy(copy, data.u.Binary, data.Size);
    *out_buf = copy;
    *out_size = data.Size;
    WdsFreeData(&data);
    return TRUE;
}

/***********************************************************************
 *          WdsGetBlackboardUintPtr (wdscore.@)
 */
BOOL WINAPI WdsGetBlackboardUintPtr(HANDLE handle, LPCWSTR key, LPCWSTR val_name, UINT_PTR *out_val)
{
    WDS_DATA data;

    TRACE("(%p, %s, %s, %p)\n", handle, debugstr_w(key), debugstr_w(val_name), out_val);

    if (!out_val)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!WdsGetBlackboardValue(handle, key, val_name, &data))
        return FALSE;

    if (data.Type == WDS_DATA_TYPE_UINT32)
    {
        *out_val = (UINT_PTR)data.u.UInt32;
        WdsFreeData(&data);
        return TRUE;
    }
    if (data.Type == WDS_DATA_TYPE_UINT64)
    {
        *out_val = (UINT_PTR)data.u.UInt64;
        WdsFreeData(&data);
        return TRUE;
    }

    WdsFreeData(&data);
    SetLastError(ERROR_INVALID_DATATYPE);
    return FALSE;
}

/***********************************************************************
 *          WdsCopyBlackboardItemsEx (wdscore.@)
 */
BOOL WINAPI WdsCopyBlackboardItemsEx(HANDLE src_handle, HANDLE dst_handle,
                                     LPCWSTR key_prefix, LPCWSTR dst_prefix,
                                     DWORD flags, PVOID reserved)
{
    BB_STORE *src_bb, *dst_bb;
    BB_ENTRY *e;

    TRACE("(%p, %p, %s, %s, %#lx, %p)\n", src_handle, dst_handle,
          debugstr_w(key_prefix), debugstr_w(dst_prefix), (unsigned long)flags, reserved);

    if (!src_handle || !dst_handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return FALSE;
    }

    EnterCriticalSection(&g_bb_cs);
    src_bb = lookup_bb_locked(src_handle);
    dst_bb = lookup_bb_locked(dst_handle);
    if (!src_bb || !dst_bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    for (e = src_bb->entries; e; e = e->next)
    {
        if (!key_prefix || !key_prefix[0] || !lstrcmpiW(e->key, key_prefix))
        {
            LPCWSTR target_key = (dst_prefix && dst_prefix[0]) ? dst_prefix : e->key;
            BB_ENTRY *dst_e = find_entry_locked(dst_bb, target_key, e->val_name);
            WDS_DATA copy;

            if (!WdsDuplicateData(&e->data, &copy))
                continue;

            if (dst_e)
            {
                if (!dst_e->locked)
                {
                    WdsFreeData(&dst_e->data);
                    dst_e->data = copy;
                }
                else
                {
                    WdsFreeData(&copy);
                }
            }
            else
            {
                dst_e = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*dst_e));
                if (dst_e)
                {
                    dst_e->key = dup_wstr(target_key);
                    dst_e->val_name = dup_wstr(e->val_name);
                    dst_e->data = copy;
                    dst_e->next = dst_bb->entries;
                    dst_bb->entries = dst_e;
                }
                else
                {
                    WdsFreeData(&copy);
                }
            }
        }
    }
    LeaveCriticalSection(&g_bb_cs);
    return TRUE;
}

/***********************************************************************
 *          WdsCopyBlackboardItems (wdscore.@)
 */
BOOL WINAPI WdsCopyBlackboardItems(HANDLE src_handle, HANDLE dst_handle,
                                   LPCWSTR key_prefix, LPCWSTR dst_prefix)
{
    return WdsCopyBlackboardItemsEx(src_handle, dst_handle, key_prefix, dst_prefix, 0, NULL);
}

/***********************************************************************
 *          WdsEnumFirstBlackboardItem (wdscore.@)
 */
HANDLE WINAPI WdsEnumFirstBlackboardItem(HANDLE handle, LPCWSTR key_filter, LPCWSTR val_filter,
                                         WDS_DATA *out_data, PVOID out_info)
{
    BB_STORE *bb;
    BB_ENTRY *e;
    BB_ENUM_CTX *ctx;
    DWORD count = 0, i = 0;

    TRACE("(%p, %s, %s, %p, %p)\n", handle, debugstr_w(key_filter), debugstr_w(val_filter),
          out_data, out_info);

    if (!g_bb_init)
    {
        SetLastError(ERROR_NOT_READY);
        return NULL;
    }

    EnterCriticalSection(&g_bb_cs);
    bb = lookup_bb_locked(handle);
    if (!bb)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_INVALID_HANDLE);
        return NULL;
    }

    for (e = bb->entries; e; e = e->next)
    {
        if ((!key_filter || !key_filter[0] || !lstrcmpiW(e->key, key_filter)) &&
            (!val_filter || !val_filter[0] || !lstrcmpiW(e->val_name, val_filter)))
            count++;
    }

    if (!count)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_NO_MORE_ITEMS);
        return NULL;
    }

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
    {
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    ctx->snapshot = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, count * sizeof(BB_ENTRY *));
    if (!ctx->snapshot)
    {
        HeapFree(GetProcessHeap(), 0, ctx);
        LeaveCriticalSection(&g_bb_cs);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    for (e = bb->entries; e && i < count; e = e->next)
    {
        if ((!key_filter || !key_filter[0] || !lstrcmpiW(e->key, key_filter)) &&
            (!val_filter || !val_filter[0] || !lstrcmpiW(e->val_name, val_filter)))
        {
            BB_ENTRY *snap = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*snap));
            if (snap)
            {
                snap->key = dup_wstr(e->key);
                snap->val_name = dup_wstr(e->val_name);
                WdsDuplicateData(&e->data, &snap->data);
                ctx->snapshot[i++] = snap;
            }
        }
    }
    LeaveCriticalSection(&g_bb_cs);

    ctx->magic = BB_ENUM_MAGIC;
    ctx->bb = handle;
    ctx->count = i;
    ctx->index = 0;

    if (ctx->count > 0 && out_data)
        WdsDuplicateData(&ctx->snapshot[0]->data, out_data);
    ctx->index = 1;
    return ctx;
}

/***********************************************************************
 *          WdsEnumNextBlackboardItem (wdscore.@)
 */
BOOL WINAPI WdsEnumNextBlackboardItem(HANDLE enum_handle)
{
    BB_ENUM_CTX *ctx = (BB_ENUM_CTX *)enum_handle;

    TRACE("(%p)\n", enum_handle);

    if (!ctx || ctx->magic != BB_ENUM_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (ctx->index >= ctx->count)
    {
        SetLastError(ERROR_NO_MORE_ITEMS);
        return FALSE;
    }

    ctx->index++;
    return TRUE;
}

/***********************************************************************
 *          WdsAbortBlackboardItemEnum (wdscore.@)
 */
BOOL WINAPI WdsAbortBlackboardItemEnum(HANDLE enum_handle)
{
    BB_ENUM_CTX *ctx = (BB_ENUM_CTX *)enum_handle;
    DWORD i;

    TRACE("(%p)\n", enum_handle);

    if (!ctx || ctx->magic != BB_ENUM_MAGIC)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    for (i = 0; i < ctx->count; i++)
    {
        if (ctx->snapshot[i])
        {
            HeapFree(GetProcessHeap(), 0, ctx->snapshot[i]->key);
            HeapFree(GetProcessHeap(), 0, ctx->snapshot[i]->val_name);
            WdsFreeData(&ctx->snapshot[i]->data);
            HeapFree(GetProcessHeap(), 0, ctx->snapshot[i]);
        }
    }
    HeapFree(GetProcessHeap(), 0, ctx->snapshot);
    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return TRUE;
}
