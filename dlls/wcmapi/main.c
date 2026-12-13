/*
 * Windows Connection Manager (WCM) API
 *
 * Copyright 2026 Wine Contributors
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
#include "guiddef.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wcmapi);

#define WCM_HANDLE_MAGIC 0x57434d48u
#define WCM_MAX_HANDLES  64

struct wcm_client_handle
{
    DWORD magic;
    DWORD version;
};

struct wcm_empty_list
{
    DWORD dwNumberOfItems;
};

static CRITICAL_SECTION wcm_cs;
static CRITICAL_SECTION_DEBUG wcm_cs_debug =
{
    0, 0, &wcm_cs,
    { &wcm_cs_debug.ProcessLocksList, &wcm_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": wcm_cs") }
};
static CRITICAL_SECTION wcm_cs = { &wcm_cs_debug, -1, 0, 0, 0, 0 };

static struct wcm_client_handle handle_table[WCM_MAX_HANDLES];

static struct wcm_client_handle *wcm_lookup_handle_locked(HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle - 1;

    if (idx < ARRAY_SIZE(handle_table) && handle_table[idx].magic == WCM_HANDLE_MAGIC)
        return &handle_table[idx];

    return NULL;
}

static BOOL wcm_validate_handle(HANDLE handle)
{
    BOOL valid;

    EnterCriticalSection(&wcm_cs);
    valid = (wcm_lookup_handle_locked(handle) != NULL);
    LeaveCriticalSection(&wcm_cs);
    return valid;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(rclsid), debugstr_guid(riid), ppv);
    if (ppv) *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}

HRESULT WINAPI DllRegisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

HRESULT WINAPI DllUnregisterServer(void)
{
    TRACE("()\n");
    return S_OK;
}

DWORD WINAPI wcmapi_ord4(PVOID arg1, DWORD arg2, PVOID arg3)
{
    FIXME("(%p, %#lx, %p): stub\n", arg1, arg2, arg3);
    if (!arg3) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI wcmapi_ord5(PVOID arg1)
{
    FIXME("(%p): stub\n", arg1);
    return ERROR_NOT_SUPPORTED;
}

VOID WINAPI WcmFreeMemory(PVOID mem)
{
    TRACE("(%p)\n", mem);
    if (mem) HeapFree(GetProcessHeap(), 0, mem);
}

DWORD WINAPI WcmOpenHandle(DWORD client_version, PVOID reserved,
                           PDWORD negotiated_version, PHANDLE client_handle)
{
    ULONG_PTR i;

    TRACE("(%lu, %p, %p, %p)\n", client_version, reserved, negotiated_version, client_handle);

    if (reserved || !negotiated_version || !client_handle)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wcm_cs);
    for (i = 0; i < ARRAY_SIZE(handle_table); i++)
    {
        if (handle_table[i].magic == 0)
        {
            handle_table[i].magic = WCM_HANDLE_MAGIC;
            handle_table[i].version = 1;
            *negotiated_version = 1;
            *client_handle = (HANDLE)(i + 1);
            LeaveCriticalSection(&wcm_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&wcm_cs);
    return ERROR_OUTOFMEMORY;
}

DWORD WINAPI WcmCloseHandle(HANDLE client_handle, PVOID reserved)
{
    struct wcm_client_handle *entry;

    TRACE("(%p, %p)\n", client_handle, reserved);

    if (reserved) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wcm_cs);
    entry = wcm_lookup_handle_locked(client_handle);
    if (!entry)
    {
        LeaveCriticalSection(&wcm_cs);
        return ERROR_INVALID_HANDLE;
    }
    memset(entry, 0, sizeof(*entry));
    LeaveCriticalSection(&wcm_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI WcmEnumInterfaces(HANDLE client_handle, PVOID reserved, PVOID *interface_list)
{
    struct wcm_empty_list *list;

    TRACE("(%p, %p, %p)\n", client_handle, reserved, interface_list);

    if (reserved || !interface_list)
        return ERROR_INVALID_PARAMETER;
    if (!wcm_validate_handle(client_handle))
        return ERROR_INVALID_HANDLE;

    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    if (!list) return ERROR_OUTOFMEMORY;

    *interface_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WcmGetProfileList(PVOID reserved, PVOID *profile_list)
{
    struct wcm_empty_list *list;

    TRACE("(%p, %p)\n", reserved, profile_list);

    if (reserved || !profile_list)
        return ERROR_INVALID_PARAMETER;

    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    if (!list) return ERROR_OUTOFMEMORY;

    *profile_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WcmGetProfileListByPurpose(DWORD purpose, PVOID *profile_list)
{
    struct wcm_empty_list *list;

    TRACE("(%lu, %p)\n", purpose, profile_list);

    if (!profile_list)
        return ERROR_INVALID_PARAMETER;

    list = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*list));
    if (!list) return ERROR_OUTOFMEMORY;

    *profile_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WcmSetProfileList(PVOID profile_list, DWORD position,
                               BOOL ignore_unknown_profiles, PVOID reserved)
{
    FIXME("(%p, %lu, %d, %p): stub\n", profile_list, position, ignore_unknown_profiles, reserved);
    if (!profile_list || reserved) return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

DWORD WINAPI WcmQueryProperty(const GUID *interface_guid, LPCWSTR profile_name,
                              DWORD property, PVOID reserved,
                              PDWORD data_size, PBYTE *data)
{
    FIXME("(%s, %s, %lu, %p, %p, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), property, reserved, data_size, data);
    if (reserved || !data_size || !data) return ERROR_INVALID_PARAMETER;
    *data_size = 0;
    *data = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmSetProperty(const GUID *interface_guid, LPCWSTR profile_name,
                            DWORD property, PVOID reserved,
                            DWORD data_size, const BYTE *data)
{
    FIXME("(%s, %s, %lu, %p, %lu, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), property, reserved, data_size, data);
    if (reserved) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmQueryParameter(const GUID *interface_guid, LPCWSTR profile_name,
                               DWORD parameter, PVOID reserved, PVOID context,
                               PDWORD data_size, PBYTE *data)
{
    FIXME("(%s, %s, %lu, %p, %p, %p, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), parameter, reserved, context, data_size, data);
    if (reserved || !data_size || !data) return ERROR_INVALID_PARAMETER;
    *data_size = 0;
    *data = NULL;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmSetParameter(const GUID *interface_guid, LPCWSTR profile_name,
                             DWORD parameter, PVOID reserved, DWORD data_size,
                             const BYTE *data, PVOID context)
{
    FIXME("(%s, %s, %lu, %p, %lu, %p, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), parameter, reserved, data_size, data, context);
    if (reserved) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmAddAppBasedRoutePolicy(PVOID policy)
{
    FIXME("(%p): stub\n", policy);
    if (!policy) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmDeleteAppBasedRoutePolicy(PVOID policy)
{
    FIXME("(%p): stub\n", policy);
    if (!policy) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmAddRoutePolicy(PVOID arg1, PVOID arg2, PVOID arg3, PVOID arg4)
{
    FIXME("(%p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmRemoveRoutePolicy(PVOID policy)
{
    FIXME("(%p): stub\n", policy);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmRemoveMatchingRoutePolicy(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmOpenOnDemandRequestHandle(PVOID arg1, PVOID arg2, PVOID arg3,
                                          PVOID arg4, PVOID arg5, PVOID arg6)
{
    FIXME("(%p, %p, %p, %p, %p, %p): stub\n", arg1, arg2, arg3, arg4, arg5, arg6);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmOpenOnDemandRequestHandleByWwanProfileName(LPCWSTR profile_name, PVOID arg2, PVOID arg3)
{
    FIXME("(%s, %p, %p): stub\n", debugstr_w(profile_name), arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmCloseOnDemandRequestHandle(HANDLE request_handle)
{
    FIXME("(%p): stub\n", request_handle);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WcmStartOnDemandRequest(HANDLE request_handle)
{
    FIXME("(%p): stub\n", request_handle);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WcmCancelOnDemandRequest(HANDLE request_handle)
{
    FIXME("(%p): stub\n", request_handle);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WcmQueryOnDemandRequestStateInfo(HANDLE request_handle, PVOID state_info)
{
    FIXME("(%p, %p): stub\n", request_handle, state_info);
    return ERROR_INVALID_HANDLE;
}

DWORD WINAPI WcmCheckCapabilityStatus(PVOID status)
{
    FIXME("(%p): stub\n", status);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmDeprovisionCapability(PVOID arg1, PVOID arg2, DWORD flags)
{
    FIXME("(%p, %p, %#lx): stub\n", arg1, arg2, flags);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmUpdateCapabilityAccess(PVOID arg1, PVOID arg2, DWORD arg3, DWORD arg4)
{
    FIXME("(%p, %p, %#lx, %#lx): stub\n", arg1, arg2, arg3, arg4);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmGetInterfaceContextTable(const GUID *interface_guid, PVOID arg2, PVOID arg3,
                                         PVOID arg4, PVOID arg5)
{
    FIXME("(%s, %p, %p, %p, %p): stub\n", debugstr_guid(interface_guid), arg2, arg3, arg4, arg5);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmGetRoutingHint(PVOID arg1, PVOID arg2)
{
    FIXME("(%p, %p): stub\n", arg1, arg2);
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WcmOrderConnection(PVOID arg1, DWORD arg2, PVOID arg3)
{
    FIXME("(%p, %lu, %p): stub\n", arg1, arg2, arg3);
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmSetProxyInformation(const GUID *interface_guid, LPCWSTR profile_name,
                                    PVOID proxy_info, PVOID reserved)
{
    FIXME("(%s, %s, %p, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), proxy_info, reserved);
    if (reserved) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WcmDeleteProxyInformation(const GUID *interface_guid, LPCWSTR profile_name,
                                       PVOID reserved)
{
    FIXME("(%s, %s, %p): stub\n", debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved);
    if (reserved) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_SUPPORTED;
}
