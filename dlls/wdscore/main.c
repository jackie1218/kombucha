/*
 * Windows Deployment Services Core (wdscore.dll) - Core, Data & Collections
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

/* Kernel32 helper stub object backing g_Kernel32 */
static void *g_kernel32_vtable[8];
static void *g_kernel32_obj = g_kernel32_vtable;

/* Exported global data symbols */
void *g_Kernel32 = &g_kernel32_obj;
BOOL g_bEnableDiagnosticMode = TRUE;

static CRITICAL_SECTION g_wds_cs;
static BOOL g_wds_cs_init = FALSE;
static LONG g_wds_init_count = 0;
static WCHAR g_temp_dir[MAX_PATH];
static LANGID g_ui_language = 0;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        InitializeCriticalSection(&g_wds_cs);
        g_wds_cs_init = TRUE;
        wdscore_blackboard_init();
        wdscore_logging_init();
        wdscore_workqueue_init();
        break;
    case DLL_THREAD_DETACH:
        wdscore_logging_thread_detach();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
        {
            wdscore_workqueue_cleanup();
            wdscore_logging_cleanup();
            wdscore_blackboard_cleanup();
            if (g_wds_cs_init)
            {
                DeleteCriticalSection(&g_wds_cs);
                g_wds_cs_init = FALSE;
            }
        }
        break;
    }
    return TRUE;
}

/***********************************************************************
 *          CurrentIP (wdscore.@)
 */
PVOID WINAPI CurrentIP(void)
{
    return __builtin_return_address(0);
}

/***********************************************************************
 *          WdsGetPointer (wdscore.@)
 */
PVOID WINAPI WdsGetPointer(PVOID ptr)
{
    return ptr;
}

/***********************************************************************
 *          WdsSeqAlloc (wdscore.@)
 */
PVOID WINAPI WdsSeqAlloc(PVOID existing, SIZE_T size)
{
    if (!size)
        return NULL;

    if (!existing)
        return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);

    return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, existing, size);
}

/***********************************************************************
 *          WdsSeqFree (wdscore.@)
 */
void WINAPI WdsSeqFree(PVOID ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

/***********************************************************************
 *          WdsEnableDiagnosticMode (wdscore.@)
 */
void WINAPI WdsEnableDiagnosticMode(BOOL enable)
{
    TRACE("(%d)\n", enable);
    g_bEnableDiagnosticMode = enable;
}

/***********************************************************************
 *          WdsIsDiagnosticModeEnabled (wdscore.@)
 */
BOOL WINAPI WdsIsDiagnosticModeEnabled(void)
{
    return g_bEnableDiagnosticMode;
}

/***********************************************************************
 *          WdsInitialize (wdscore.@)
 */
HANDLE WINAPI WdsInitialize(LPCWSTR app_name, DWORD flags, LPCWSTR log_file,
                            LPCWSTR bb_file, DWORD log_flags, LPCWSTR temp_dir,
                            PVOID reserved)
{
    TRACE("(%s, %#lx, %s, %s, %#lx, %s, %p)\n",
          debugstr_w(app_name), (unsigned long)flags, debugstr_w(log_file),
          debugstr_w(bb_file), (unsigned long)log_flags, debugstr_w(temp_dir), reserved);

    EnterCriticalSection(&g_wds_cs);
    g_wds_init_count++;
    if (temp_dir && temp_dir[0])
        lstrcpynW(g_temp_dir, temp_dir, ARRAY_SIZE(g_temp_dir));
    else if (!g_temp_dir[0])
        GetTempPathW(ARRAY_SIZE(g_temp_dir), g_temp_dir);
    LeaveCriticalSection(&g_wds_cs);

    if (log_file && log_file[0])
        WdsSetupLogInit(NULL, log_flags, log_file);

    return (HANDLE)(ULONG_PTR)1;
}

/***********************************************************************
 *          WdsTerminate (wdscore.@)
 */
void WINAPI WdsTerminate(void)
{
    TRACE("()\n");

    EnterCriticalSection(&g_wds_cs);
    if (g_wds_init_count > 0)
        g_wds_init_count--;
    LeaveCriticalSection(&g_wds_cs);
}

/***********************************************************************
 *          WdsGetTempDir (wdscore.@)
 */
BOOL WINAPI WdsGetTempDir(LPWSTR buf, DWORD buf_chars, DWORD flags)
{
    WCHAR path[MAX_PATH];
    DWORD len;

    TRACE("(%p, %lu, %#lx)\n", buf, (unsigned long)buf_chars, (unsigned long)flags);

    if (!buf || !buf_chars)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    EnterCriticalSection(&g_wds_cs);
    if (g_temp_dir[0])
        lstrcpynW(path, g_temp_dir, ARRAY_SIZE(path));
    else
        GetTempPathW(ARRAY_SIZE(path), path);
    LeaveCriticalSection(&g_wds_cs);

    len = lstrlenW(path);
    if (len + 1 > buf_chars)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memcpy(buf, path, (len + 1) * sizeof(WCHAR));
    return TRUE;
}

/***********************************************************************
 *          WdsSetUILanguage (wdscore.@)
 */
BOOL WINAPI WdsSetUILanguage(LANGID lang_id)
{
    TRACE("(%u -> %u)\n", g_ui_language, lang_id);
    g_ui_language = lang_id;
    return TRUE;
}

/***********************************************************************
 *          WdsAddModule (wdscore.@)
 */
BOOL WINAPI WdsAddModule(LPCWSTR module_name, LPCWSTR module_path, PVOID init_proc, PVOID reserved)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_w(module_name), debugstr_w(module_path), init_proc, reserved);

    if (!module_name || !module_path || !init_proc || !reserved)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *          WdsDeleteEvent (wdscore.@)
 */
void WINAPI WdsDeleteEvent(PVOID event_ptr)
{
    TRACE("(%p)\n", event_ptr);
    WdsSeqFree(event_ptr);
}

/***********************************************************************
 *          WDS_DATA helpers
 */
BOOL WINAPI WdsInitializeDataBinary(WDS_DATA *data, const void *buf, DWORD size)
{
    BYTE *copy;

    TRACE("(%p, %p, %lu)\n", data, buf, (unsigned long)size);

    if (!data || !buf || !size)
        return FALSE;

    memset(data, 0, sizeof(*data));
    copy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!copy)
        return FALSE;

    memcpy(copy, buf, size);
    data->Type = WDS_DATA_TYPE_BINARY;
    data->Size = size;
    data->u.Binary = copy;
    return TRUE;
}

BOOL WINAPI WdsInitializeDataStringA(WDS_DATA *data, LPCSTR str)
{
    DWORD size;
    LPSTR copy;

    TRACE("(%p, %s)\n", data, debugstr_a(str));

    if (!data || !str)
        return FALSE;

    memset(data, 0, sizeof(*data));
    size = lstrlenA(str) + 1;
    copy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!copy)
        return FALSE;

    memcpy(copy, str, size);
    data->Type = WDS_DATA_TYPE_STRINGA;
    data->Size = size;
    data->u.StringA = copy;
    return TRUE;
}

BOOL WINAPI WdsInitializeDataStringW(WDS_DATA *data, LPCWSTR str)
{
    DWORD size;
    LPWSTR copy;

    TRACE("(%p, %s)\n", data, debugstr_w(str));

    if (!data || !str)
        return FALSE;

    memset(data, 0, sizeof(*data));
    size = (lstrlenW(str) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!copy)
        return FALSE;

    memcpy(copy, str, size);
    data->Type = WDS_DATA_TYPE_STRINGW;
    data->Size = size;
    data->u.StringW = copy;
    return TRUE;
}

void WINAPI WdsInitializeDataUInt32(WDS_DATA *data, DWORD val)
{
    TRACE("(%p, %lu)\n", data, (unsigned long)val);

    if (!data)
        return;

    memset(data, 0, sizeof(*data));
    data->Type = WDS_DATA_TYPE_UINT32;
    data->Size = sizeof(DWORD);
    data->u.UInt32 = val;
}

void WINAPI WdsInitializeDataUInt64(WDS_DATA *data, UINT64 val)
{
    TRACE("(%p, %s)\n", data, wine_dbgstr_longlong(val));

    if (!data)
        return;

    memset(data, 0, sizeof(*data));
    data->Type = WDS_DATA_TYPE_UINT64;
    data->Size = sizeof(UINT64);
    data->u.UInt64 = val;
}

void WINAPI WdsFreeData(WDS_DATA *data)
{
    TRACE("(%p)\n", data);

    if (!data)
        return;

    if (data->Type == WDS_DATA_TYPE_STRINGW ||
        data->Type == WDS_DATA_TYPE_BINARY ||
        data->Type == WDS_DATA_TYPE_STRINGA)
    {
        if (data->u.Ptr)
            HeapFree(GetProcessHeap(), 0, data->u.Ptr);
    }
    memset(data, 0, sizeof(*data));
}

BOOL WINAPI WdsDuplicateData(const WDS_DATA *src, WDS_DATA *dst)
{
    TRACE("(%p, %p)\n", src, dst);

    if (!src || !dst)
        return FALSE;

    memset(dst, 0, sizeof(*dst));
    switch (src->Type)
    {
    case WDS_DATA_TYPE_NONE:
        return TRUE;
    case WDS_DATA_TYPE_STRINGW:
        if (!src->u.StringW)
            return FALSE;
        return WdsInitializeDataStringW(dst, src->u.StringW);
    case WDS_DATA_TYPE_STRINGA:
        if (!src->u.StringA)
            return FALSE;
        return WdsInitializeDataStringA(dst, src->u.StringA);
    case WDS_DATA_TYPE_BINARY:
        if (!src->u.Binary || !src->Size)
            return FALSE;
        return WdsInitializeDataBinary(dst, src->u.Binary, src->Size);
    case WDS_DATA_TYPE_UINT32:
        WdsInitializeDataUInt32(dst, src->u.UInt32);
        return TRUE;
    case WDS_DATA_TYPE_UINT64:
        WdsInitializeDataUInt64(dst, src->u.UInt64);
        return TRUE;
    default:
        return FALSE;
    }
}

/***********************************************************************
 *          WDS Collection API
 */
typedef struct _WDS_COLLECTION_NODE
{
    struct _WDS_COLLECTION_NODE *next;
    LPWSTR name;
    WDS_DATA data;
} WDS_COLLECTION_NODE;

typedef struct _WDS_COLLECTION
{
    DWORD magic;
    DWORD count;
    WDS_COLLECTION_NODE *head;
    WDS_COLLECTION_NODE *tail;
} WDS_COLLECTION;

typedef struct _WDS_COLLECTION_ENUM
{
    WDS_COLLECTION_NODE *current;
    LPCWSTR name;
    WDS_DATA data;
} WDS_COLLECTION_ENUM;

#define WDS_COLLECTION_MAGIC 0x57445343 /* 'WDSC' */

PVOID WINAPI WdsAllocCollection(void)
{
    WDS_COLLECTION *col;

    TRACE("()\n");

    col = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*col));
    if (!col)
        return NULL;

    col->magic = WDS_COLLECTION_MAGIC;
    return col;
}

void WINAPI WdsFreeCollection(PVOID collection)
{
    WDS_COLLECTION *col = (WDS_COLLECTION *)collection;
    WDS_COLLECTION_NODE *node, *next;

    TRACE("(%p)\n", collection);

    if (!col || col->magic != WDS_COLLECTION_MAGIC)
        return;

    node = col->head;
    while (node)
    {
        next = node->next;
        if (node->name)
            HeapFree(GetProcessHeap(), 0, node->name);
        WdsFreeData(&node->data);
        HeapFree(GetProcessHeap(), 0, node);
        node = next;
    }

    col->magic = 0;
    HeapFree(GetProcessHeap(), 0, col);
}

BOOL WINAPI WdsCollectionAddValue(PVOID collection, LPCWSTR name, const WDS_DATA *data)
{
    WDS_COLLECTION *col = (WDS_COLLECTION *)collection;
    WDS_COLLECTION_NODE *node;

    TRACE("(%p, %s, %p)\n", collection, debugstr_w(name), data);

    if (!col || col->magic != WDS_COLLECTION_MAGIC || !data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    node = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*node));
    if (!node)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (name)
    {
        DWORD size = (lstrlenW(name) + 1) * sizeof(WCHAR);
        node->name = HeapAlloc(GetProcessHeap(), 0, size);
        if (!node->name)
        {
            HeapFree(GetProcessHeap(), 0, node);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        memcpy(node->name, name, size);
    }

    if (!WdsDuplicateData(data, &node->data))
    {
        HeapFree(GetProcessHeap(), 0, node->name);
        HeapFree(GetProcessHeap(), 0, node);
        return FALSE;
    }

    if (col->tail)
        col->tail->next = node;
    else
        col->head = node;
    col->tail = node;
    col->count++;
    return TRUE;
}

BOOL WINAPI WdsCollectionGetValue(PVOID collection, LPCWSTR name, WDS_DATA *out_data)
{
    WDS_COLLECTION *col = (WDS_COLLECTION *)collection;
    WDS_COLLECTION_NODE *node;

    TRACE("(%p, %s, %p)\n", collection, debugstr_w(name), out_data);

    if (!col || col->magic != WDS_COLLECTION_MAGIC || !out_data)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (node = col->head; node; node = node->next)
    {
        if ((!name && !node->name) || (name && node->name && !lstrcmpiW(name, node->name)))
            return WdsDuplicateData(&node->data, out_data);
    }

    SetLastError(ERROR_NOT_FOUND);
    return FALSE;
}

BOOL WINAPI WdsEnumFirstCollectionValue(PVOID collection, PVOID enum_ctx)
{
    WDS_COLLECTION *col = (WDS_COLLECTION *)collection;
    WDS_COLLECTION_ENUM *ctx = (WDS_COLLECTION_ENUM *)enum_ctx;

    TRACE("(%p, %p)\n", collection, enum_ctx);

    if (!col || col->magic != WDS_COLLECTION_MAGIC || !ctx || !col->head)
        return FALSE;

    ctx->current = col->head;
    ctx->name = col->head->name;
    ctx->data = col->head->data;
    return TRUE;
}

BOOL WINAPI WdsEnumNextCollectionValue(PVOID enum_ctx)
{
    WDS_COLLECTION_ENUM *ctx = (WDS_COLLECTION_ENUM *)enum_ctx;

    TRACE("(%p)\n", enum_ctx);

    if (!ctx || !ctx->current || !ctx->current->next)
        return FALSE;

    ctx->current = ctx->current->next;
    ctx->name = ctx->current->name;
    ctx->data = ctx->current->data;
    return TRUE;
}

BOOL WINAPI WdsPackCollection(PVOID collection, WDS_DATA *out_packed)
{
    WDS_COLLECTION *col = (WDS_COLLECTION *)collection;
    WDS_COLLECTION_NODE *node;
    DWORD total = sizeof(DWORD) * 2; /* magic + count */
    BYTE *buf, *p;
    BOOL ok;

    TRACE("(%p, %p)\n", collection, out_packed);

    if (!col || col->magic != WDS_COLLECTION_MAGIC || !out_packed)
        return FALSE;

    for (node = col->head; node; node = node->next)
    {
        DWORD name_bytes = node->name ? (lstrlenW(node->name) + 1) * sizeof(WCHAR) : 0;
        DWORD payload = 0;

        if (node->data.Type == WDS_DATA_TYPE_UINT32)
            payload = sizeof(DWORD);
        else if (node->data.Type == WDS_DATA_TYPE_UINT64)
            payload = sizeof(UINT64);
        else if (node->data.Type != WDS_DATA_TYPE_NONE)
            payload = node->data.Size;

        total += sizeof(DWORD) * 3 + name_bytes + payload;
    }

    buf = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total);
    if (!buf)
        return FALSE;

    p = buf;
    *(DWORD *)p = WDS_COLLECTION_MAGIC; p += sizeof(DWORD);
    *(DWORD *)p = col->count; p += sizeof(DWORD);

    for (node = col->head; node; node = node->next)
    {
        DWORD name_bytes = node->name ? (lstrlenW(node->name) + 1) * sizeof(WCHAR) : 0;
        DWORD payload = 0;

        if (node->data.Type == WDS_DATA_TYPE_UINT32)
            payload = sizeof(DWORD);
        else if (node->data.Type == WDS_DATA_TYPE_UINT64)
            payload = sizeof(UINT64);
        else if (node->data.Type != WDS_DATA_TYPE_NONE)
            payload = node->data.Size;

        *(DWORD *)p = node->data.Type; p += sizeof(DWORD);
        *(DWORD *)p = name_bytes; p += sizeof(DWORD);
        *(DWORD *)p = payload; p += sizeof(DWORD);

        if (name_bytes)
        {
            memcpy(p, node->name, name_bytes);
            p += name_bytes;
        }
        if (payload)
        {
            if (node->data.Type == WDS_DATA_TYPE_UINT32)
                memcpy(p, &node->data.u.UInt32, sizeof(DWORD));
            else if (node->data.Type == WDS_DATA_TYPE_UINT64)
                memcpy(p, &node->data.u.UInt64, sizeof(UINT64));
            else if (node->data.u.Ptr)
                memcpy(p, node->data.u.Ptr, payload);
            p += payload;
        }
    }

    ok = WdsInitializeDataBinary(out_packed, buf, total);
    HeapFree(GetProcessHeap(), 0, buf);
    return ok;
}

PVOID WINAPI WdsUnpackCollection(const WDS_DATA *packed)
{
    WDS_COLLECTION *col;
    const BYTE *p, *end;
    DWORD magic, count, i;

    TRACE("(%p)\n", packed);

    if (!packed || packed->Type != WDS_DATA_TYPE_BINARY ||
        !packed->u.Binary || packed->Size < sizeof(DWORD) * 2)
        return NULL;

    p = packed->u.Binary;
    end = p + packed->Size;
    magic = *(const DWORD *)p; p += sizeof(DWORD);
    count = *(const DWORD *)p; p += sizeof(DWORD);
    if (magic != WDS_COLLECTION_MAGIC)
        return NULL;

    col = WdsAllocCollection();
    if (!col)
        return NULL;

    for (i = 0; i < count; i++)
    {
        DWORD type, name_bytes, payload;
        LPCWSTR name = NULL;
        WDS_DATA item;
        BOOL ok = FALSE;

        if ((SIZE_T)(end - p) < sizeof(DWORD) * 3)
            break;

        type = *(const DWORD *)p; p += sizeof(DWORD);
        name_bytes = *(const DWORD *)p; p += sizeof(DWORD);
        payload = *(const DWORD *)p; p += sizeof(DWORD);

        if ((SIZE_T)(end - p) < name_bytes + payload)
            break;

        if (name_bytes >= sizeof(WCHAR))
            name = (LPCWSTR)p;
        p += name_bytes;

        memset(&item, 0, sizeof(item));
        switch (type)
        {
        case WDS_DATA_TYPE_STRINGW:
            ok = payload ? WdsInitializeDataStringW(&item, (LPCWSTR)p) : FALSE;
            break;
        case WDS_DATA_TYPE_STRINGA:
            ok = payload ? WdsInitializeDataStringA(&item, (LPCSTR)p) : FALSE;
            break;
        case WDS_DATA_TYPE_BINARY:
            ok = payload ? WdsInitializeDataBinary(&item, p, payload) : FALSE;
            break;
        case WDS_DATA_TYPE_UINT32:
            if (payload >= sizeof(DWORD))
            {
                DWORD v;
                memcpy(&v, p, sizeof(v));
                WdsInitializeDataUInt32(&item, v);
                ok = TRUE;
            }
            break;
        case WDS_DATA_TYPE_UINT64:
            if (payload >= sizeof(UINT64))
            {
                UINT64 v;
                memcpy(&v, p, sizeof(v));
                WdsInitializeDataUInt64(&item, v);
                ok = TRUE;
            }
            break;
        case WDS_DATA_TYPE_NONE:
            ok = TRUE;
            break;
        }
        p += payload;

        if (ok)
        {
            WdsCollectionAddValue(col, name, &item);
            WdsFreeData(&item);
        }
    }

    return col;
}
