/*
 * System Resource Usage Monitor API (srumapi.dll)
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
#include "objbase.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(srumapi);

#define SRU_REALTIME_MAGIC 0x53525552 /* 'SRUR' */
#define SRU_RECORDSET_MAGIC 0x53525553 /* 'SRUS' */

struct sru_realtime_sub
{
    DWORD magic;
    GUID provider_id;
    void *callback;
    void *context;
};

struct sru_record_set
{
    DWORD magic;
    DWORD count;
    void *records;
};

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv)
{
    TRACE("(%s, %s, %p)\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (!ppv)
        return E_POINTER;
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    FIXME("() stub\n");
    return S_OK;
}

DWORD WINAPI SruCreateCheckpoint(const WCHAR *name, DWORD flags, void *reserved)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(name), flags, reserved);
    return ERROR_SUCCESS;
}

DWORD WINAPI SruCreateEnergyNotificationServer(void *param)
{
    FIXME("(%p) stub\n", param);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SruDeleteStatsByAppName(const WCHAR *app_name, DWORD flags, void *reserved)
{
    FIXME("(%s, %#lx, %p) stub\n", debugstr_w(app_name), flags, reserved);
    if (!app_name)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

void WINAPI SruFreeRecordSet(void *record_set)
{
    struct sru_record_set *set = record_set;

    TRACE("(%p)\n", record_set);
    if (!set)
        return;
    if (set->magic == SRU_RECORDSET_MAGIC)
    {
        set->magic = 0;
        HeapFree(GetProcessHeap(), 0, set);
    }
}

DWORD WINAPI SruQueryStats(const GUID *provider_id, const WCHAR *app_id, const WCHAR *user_sid,
        const SYSTEMTIME *start_time, void **record_set)
{
    FIXME("(%s, %s, %s, %p, %p) stub\n", debugstr_guid(provider_id), debugstr_w(app_id),
          debugstr_w(user_sid), start_time, record_set);
    if (!provider_id || !record_set)
        return ERROR_INVALID_PARAMETER;
    *record_set = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SruQueryStatsBySeqNumber(DWORD flags, const GUID *provider_id, const WCHAR *app_id,
        DWORD seq_number, void *reserved, void **record_set)
{
    FIXME("(%#lx, %s, %s, %lu, %p, %p) stub\n", flags, debugstr_guid(provider_id),
          debugstr_w(app_id), seq_number, reserved, record_set);
    if (!provider_id || !record_set)
        return ERROR_INVALID_PARAMETER;
    *record_set = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SruQueryStatsEx(DWORD flags, const GUID *provider_id, const WCHAR *app_id,
        const WCHAR *user_sid, const SYSTEMTIME *start_time, void **record_set)
{
    FIXME("(%#lx, %s, %s, %s, %p, %p) stub\n", flags, debugstr_guid(provider_id),
          debugstr_w(app_id), debugstr_w(user_sid), start_time, record_set);
    if (!provider_id || !record_set)
        return ERROR_INVALID_PARAMETER;
    *record_set = NULL;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SruRegisterRealTimeStats(DWORD flags, const GUID *provider_id, void *callback,
        void *context, DWORD interval, DWORD reserved, HANDLE *handle)
{
    struct sru_realtime_sub *sub;

    FIXME("(%#lx, %s, %p, %p, %lu, %#lx, %p) stub\n", flags, debugstr_guid(provider_id),
          callback, context, interval, reserved, handle);
    if (!provider_id || !callback || !handle)
        return ERROR_INVALID_PARAMETER;

    sub = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*sub));
    if (!sub)
        return ERROR_OUTOFMEMORY;

    sub->magic = SRU_REALTIME_MAGIC;
    sub->provider_id = *provider_id;
    sub->callback = callback;
    sub->context = context;
    *handle = sub;
    return ERROR_SUCCESS;
}

DWORD WINAPI SruRetrieveEnergyRecord(void *p1, void *p2, void *p3, void *p4, void *p5)
{
    FIXME("(%p, %p, %p, %p, %p) stub\n", p1, p2, p3, p4, p5);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI SruUnregisterRealTimeStats(HANDLE handle)
{
    struct sru_realtime_sub *sub = handle;

    TRACE("(%p)\n", handle);
    if (!sub || sub->magic != SRU_REALTIME_MAGIC)
        return ERROR_INVALID_PARAMETER;

    sub->magic = 0;
    HeapFree(GetProcessHeap(), 0, sub);
    return ERROR_SUCCESS;
}

DWORD WINAPI SruUpdateStats(const GUID *provider_id)
{
    FIXME("(%s) stub\n", debugstr_guid(provider_id));
    if (!provider_id)
        return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}
