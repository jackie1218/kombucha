/*
 * Device Management Run Time Library (devrtl.dll)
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

#include <stdarg.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(devrtl);

static DWORD tls_log_token_index = TLS_OUT_OF_INDEXES;
static LONG next_log_section_id = 1;

struct ndx_table
{
    DWORD magic;
    DWORD flags;
};

#define NDX_TABLE_MAGIC 0x4e445854

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, void *reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        tls_log_token_index = TlsAlloc();
        break;
    case DLL_THREAD_DETACH:
        if (tls_log_token_index != TLS_OUT_OF_INDEXES)
        {
            DWORD64 *slot = TlsGetValue(tls_log_token_index);
            if (slot)
            {
                HeapFree(GetProcessHeap(), 0, slot);
                TlsSetValue(tls_log_token_index, NULL);
            }
        }
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved && tls_log_token_index != TLS_OUT_OF_INDEXES)
        {
            DWORD64 *slot = TlsGetValue(tls_log_token_index);
            if (slot)
                HeapFree(GetProcessHeap(), 0, slot);
            TlsFree(tls_log_token_index);
            tls_log_token_index = TLS_OUT_OF_INDEXES;
        }
        break;
    }
    return TRUE;
}

/***********************************************************************
 *      DevRtlGetThreadLogToken (devrtl.@)
 */
DWORD64 WINAPI DevRtlGetThreadLogToken(void)
{
    DWORD64 *slot;

    if (tls_log_token_index == TLS_OUT_OF_INDEXES)
        return 0;

    slot = TlsGetValue(tls_log_token_index);
    return slot ? *slot : 0;
}

/***********************************************************************
 *      DevRtlSetThreadLogToken (devrtl.@)
 */
void WINAPI DevRtlSetThreadLogToken(DWORD64 log_token)
{
    DWORD64 *slot;

    TRACE("(%#I64x)\n", log_token);

    if (tls_log_token_index == TLS_OUT_OF_INDEXES)
        return;

    slot = TlsGetValue(tls_log_token_index);
    if (!slot)
    {
        slot = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*slot));
        if (!slot)
            return;
        TlsSetValue(tls_log_token_index, slot);
    }
    *slot = log_token;
}

/***********************************************************************
 *      DevRtlCreateTextLogSectionW (devrtl.@)
 */
BOOL WINAPI DevRtlCreateTextLogSectionW(LPCWSTR section_name, DWORD log_level,
                                        DWORD flags, DWORD64 *log_token)
{
    TRACE("(%s, %#lx, %#lx, %p)\n", debugstr_w(section_name), log_level, flags, log_token);

    if (!log_token)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *log_token = (DWORD64)(ULONG)InterlockedIncrement(&next_log_section_id);
    return TRUE;
}

/***********************************************************************
 *      DevRtlCreateTextLogSectionA (devrtl.@)
 */
BOOL WINAPI DevRtlCreateTextLogSectionA(LPCSTR section_name, DWORD log_level,
                                        DWORD flags, DWORD64 *log_token)
{
    TRACE("(%s, %#lx, %#lx, %p)\n", debugstr_a(section_name), log_level, flags, log_token);

    if (!log_token)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *log_token = (DWORD64)(ULONG)InterlockedIncrement(&next_log_section_id);
    return TRUE;
}

/***********************************************************************
 *      DevRtlCloseTextLogSection (devrtl.@)
 */
BOOL WINAPI DevRtlCloseTextLogSection(DWORD64 log_token, DWORD status)
{
    TRACE("(%#I64x, %#lx)\n", log_token, status);
    return TRUE;
}

/***********************************************************************
 *      DevRtlWriteTextLog (devrtl.@)
 */
void WINAPIV DevRtlWriteTextLog(DWORD64 log_token, DWORD category, DWORD flags,
                                LPCSTR format, ...)
{
    TRACE("(%#I64x, %#lx, %#lx, %s, ...)\n", log_token, category, flags, debugstr_a(format));
}

/***********************************************************************
 *      DevRtlWriteTextLogError (devrtl.@)
 */
void WINAPIV DevRtlWriteTextLogError(DWORD64 log_token, DWORD category, DWORD flags,
                                     DWORD error, LPCSTR format, ...)
{
    TRACE("(%#I64x, %#lx, %#lx, %#lx, %s, ...)\n", log_token, category, flags, error, debugstr_a(format));
}

/***********************************************************************
 *      NdxTableOpen (devrtl.@)
 */
DWORD WINAPI NdxTableOpen(LPCWSTR name, DWORD access, DWORD flags, void **table)
{
    struct ndx_table *ctx;

    FIXME("(%s, %#lx, %#lx, %p) stub\n", debugstr_w(name), access, flags, table);

    if (!table)
        return ERROR_INVALID_PARAMETER;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return ERROR_OUTOFMEMORY;

    ctx->magic = NDX_TABLE_MAGIC;
    ctx->flags = flags;
    *table = ctx;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      NdxTableClose (devrtl.@)
 */
DWORD WINAPI NdxTableClose(void *table, DWORD flags)
{
    struct ndx_table *ctx = table;

    TRACE("(%p, %#lx)\n", table, flags);

    if (!ctx || ctx->magic != NDX_TABLE_MAGIC)
        return ERROR_INVALID_HANDLE;

    ctx->magic = 0;
    HeapFree(GetProcessHeap(), 0, ctx);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      NdxTableAddObject (devrtl.@)
 */
DWORD WINAPI NdxTableAddObject(void *table, DWORD type, const void *name, void **obj)
{
    FIXME("(%p, %lu, %p, %p) stub\n", table, type, name, obj);
    if (!table || !obj)
        return ERROR_INVALID_PARAMETER;
    *obj = NULL;
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableAddObjectToList (devrtl.@)
 */
DWORD WINAPI NdxTableAddObjectToList(void *list, void *obj, void *reserved)
{
    FIXME("(%p, %p, %p) stub\n", list, obj, reserved);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableFirstObject (devrtl.@)
 */
DWORD WINAPI NdxTableFirstObject(void *table, DWORD type, void **obj)
{
    FIXME("(%p, %lu, %p) stub\n", table, type, obj);
    if (!table || !obj)
        return ERROR_INVALID_PARAMETER;
    *obj = NULL;
    return ERROR_NO_MORE_ITEMS;
}

/***********************************************************************
 *      NdxTableFirstObjectInList (devrtl.@)
 */
DWORD WINAPI NdxTableFirstObjectInList(void *list, void *reserved, void **obj)
{
    FIXME("(%p, %p, %p) stub\n", list, reserved, obj);
    if (!obj)
        return ERROR_INVALID_PARAMETER;
    *obj = NULL;
    return ERROR_NO_MORE_ITEMS;
}

/***********************************************************************
 *      NdxTableGetObjectName (devrtl.@)
 */
DWORD WINAPI NdxTableGetObjectName(void *obj, WCHAR *buf, DWORD buf_len, DWORD *req_len)
{
    FIXME("(%p, %p, %lu, %p) stub\n", obj, buf, buf_len, req_len);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableGetObjectType (devrtl.@)
 */
DWORD WINAPI NdxTableGetObjectType(void *obj, DWORD *type)
{
    FIXME("(%p, %p) stub\n", obj, type);
    if (!obj || !type)
        return ERROR_INVALID_PARAMETER;
    *type = 0;
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableGetObjectTypeCount (devrtl.@)
 */
DWORD WINAPI NdxTableGetObjectTypeCount(void *table, DWORD *count)
{
    FIXME("(%p, %p) stub\n", table, count);
    if (!table || !count)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      NdxTableGetObjectTypeName (devrtl.@)
 */
DWORD WINAPI NdxTableGetObjectTypeName(void *table, DWORD type, WCHAR *buf,
                                       DWORD buf_len, DWORD *req_len)
{
    FIXME("(%p, %lu, %p, %lu, %p) stub\n", table, type, buf, buf_len, req_len);
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableGetPropertyTypeClass (devrtl.@)
 */
DWORD WINAPI NdxTableGetPropertyTypeClass(void *table, DWORD obj_type,
                                          DWORD prop_type, DWORD *prop_class)
{
    FIXME("(%p, %lu, %lu, %p) stub\n", table, obj_type, prop_type, prop_class);
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableGetPropertyTypeCount (devrtl.@)
 */
DWORD WINAPI NdxTableGetPropertyTypeCount(void *table, DWORD obj_type, DWORD *count)
{
    FIXME("(%p, %lu, %p) stub\n", table, obj_type, count);
    if (!table || !count)
        return ERROR_INVALID_PARAMETER;
    *count = 0;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *      NdxTableGetPropertyTypeName (devrtl.@)
 */
DWORD WINAPI NdxTableGetPropertyTypeName(void *table, DWORD obj_type, DWORD prop_type,
                                         WCHAR *buf, DWORD buf_len, DWORD *req_len)
{
    FIXME("(%p, %lu, %lu, %p, %lu, %p) stub\n", table, obj_type, prop_type, buf, buf_len, req_len);
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableGetPropertyValue (devrtl.@)
 */
DWORD WINAPI NdxTableGetPropertyValue(void *obj, DWORD prop_type, void *buf,
                                      DWORD *buf_len, DWORD *value_type)
{
    FIXME("(%p, %lu, %p, %p, %p) stub\n", obj, prop_type, buf, buf_len, value_type);
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableNextObject (devrtl.@)
 */
void *WINAPI NdxTableNextObject(void *obj)
{
    FIXME("(%p) stub\n", obj);
    return NULL;
}

/***********************************************************************
 *      NdxTableObjectFromName (devrtl.@)
 */
DWORD WINAPI NdxTableObjectFromName(void *table, DWORD type, LPCWSTR name, void **obj)
{
    FIXME("(%p, %lu, %s, %p) stub\n", table, type, debugstr_w(name), obj);
    if (!obj)
        return ERROR_INVALID_PARAMETER;
    *obj = NULL;
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableObjectFromPointer (devrtl.@)
 */
DWORD WINAPI NdxTableObjectFromPointer(void *table, DWORD type, void *ptr)
{
    FIXME("(%p, %lu, %p) stub\n", table, type, ptr);
    return ERROR_NOT_FOUND;
}

/***********************************************************************
 *      NdxTableRemoveObject (devrtl.@)
 */
DWORD WINAPI NdxTableRemoveObject(void *obj)
{
    FIXME("(%p) stub\n", obj);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableRemoveObjectFromList (devrtl.@)
 */
DWORD WINAPI NdxTableRemoveObjectFromList(void *list, void *obj, void *reserved)
{
    FIXME("(%p, %p, %p) stub\n", list, obj, reserved);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableSetObjectPointer (devrtl.@)
 */
DWORD WINAPI NdxTableSetObjectPointer(void *obj, void *ptr, void *reserved)
{
    FIXME("(%p, %p, %p) stub\n", obj, ptr, reserved);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableSetPropertyValue (devrtl.@)
 */
DWORD WINAPI NdxTableSetPropertyValue(void *obj, DWORD prop_type, const void *value, DWORD len)
{
    FIXME("(%p, %lu, %p, %lu) stub\n", obj, prop_type, value, len);
    return ERROR_NOT_SUPPORTED;
}

/***********************************************************************
 *      NdxTableSetTypeDefinition (devrtl.@)
 */
DWORD WINAPI NdxTableSetTypeDefinition(void *table, DWORD type, const void *def, DWORD flags)
{
    FIXME("(%p, %lu, %p, %#lx) stub\n", table, type, def, flags);
    return ERROR_SUCCESS;
}
