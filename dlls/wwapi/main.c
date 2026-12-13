/*
 * Mobile Broadband (WWAN) API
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

WINE_DEFAULT_DEBUG_CHANNEL(wwapi);

#define WWAN_HANDLE_MAGIC 0x5757414eu
#define WWAN_MAX_HANDLES  64

struct wwan_client_handle
{
    DWORD magic;
    DWORD version;
    DWORD notif_source;
    void *callback;
    void *context;
};

struct wwan_interface_info_list
{
    DWORD dwNumberOfItems;
    DWORD dwIndex;
};

static CRITICAL_SECTION wwapi_cs;
static CRITICAL_SECTION_DEBUG wwapi_cs_debug =
{
    0, 0, &wwapi_cs,
    { &wwapi_cs_debug.ProcessLocksList, &wwapi_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": wwapi_cs") }
};
static CRITICAL_SECTION wwapi_cs = { &wwapi_cs_debug, -1, 0, 0, 0, 0 };

static struct wwan_client_handle handle_table[WWAN_MAX_HANDLES];

static struct wwan_client_handle *wwan_lookup_handle_locked(HANDLE handle)
{
    ULONG_PTR idx = (ULONG_PTR)handle - 1;

    if (idx < ARRAY_SIZE(handle_table) && handle_table[idx].magic == WWAN_HANDLE_MAGIC)
        return &handle_table[idx];

    return NULL;
}

static BOOL wwan_validate_handle(HANDLE handle)
{
    BOOL valid;

    EnterCriticalSection(&wwapi_cs);
    valid = (wwan_lookup_handle_locked(handle) != NULL);
    LeaveCriticalSection(&wwapi_cs);
    return valid;
}

static DWORD wwan_alloc_handle(DWORD version, HANDLE *out_handle)
{
    ULONG_PTR i;

    EnterCriticalSection(&wwapi_cs);
    for (i = 0; i < ARRAY_SIZE(handle_table); i++)
    {
        if (handle_table[i].magic == 0)
        {
            memset(&handle_table[i], 0, sizeof(handle_table[i]));
            handle_table[i].magic = WWAN_HANDLE_MAGIC;
            handle_table[i].version = version;
            *out_handle = (HANDLE)(i + 1);
            LeaveCriticalSection(&wwapi_cs);
            return ERROR_SUCCESS;
        }
    }
    LeaveCriticalSection(&wwapi_cs);
    return ERROR_OUTOFMEMORY;
}

static DWORD wwan_free_handle(HANDLE handle)
{
    struct wwan_client_handle *entry;

    EnterCriticalSection(&wwapi_cs);
    entry = wwan_lookup_handle_locked(handle);
    if (!entry)
    {
        LeaveCriticalSection(&wwapi_cs);
        return ERROR_INVALID_HANDLE;
    }
    memset(entry, 0, sizeof(*entry));
    LeaveCriticalSection(&wwapi_cs);
    return ERROR_SUCCESS;
}

PVOID WINAPI WwanAllocateMemory(DWORD size)
{
    TRACE("(%lu)\n", size);

    if (!size) return NULL;
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

VOID WINAPI WwanFreeMemory(PVOID mem)
{
    TRACE("(%p)\n", mem);

    if (mem) HeapFree(GetProcessHeap(), 0, mem);
}

DWORD WINAPI WwanOpenHandle(DWORD client_version, PVOID reserved,
                            PDWORD negotiated_version, PHANDLE client_handle)
{
    DWORD version;

    TRACE("(%lu, %p, %p, %p)\n", client_version, reserved, negotiated_version, client_handle);

    if (reserved || !negotiated_version || !client_handle)
        return ERROR_INVALID_PARAMETER;

    version = (client_version >= 2) ? 2 : 1;
    *negotiated_version = version;
    return wwan_alloc_handle(version, client_handle);
}

DWORD WINAPI WwanCloseHandle(HANDLE client_handle, PVOID reserved)
{
    TRACE("(%p, %p)\n", client_handle, reserved);

    if (reserved) return ERROR_INVALID_PARAMETER;
    return wwan_free_handle(client_handle);
}

DWORD WINAPI WwanEnumerateInterfaces(HANDLE client_handle, PDWORD reserved,
                                     PVOID *interface_list)
{
    struct wwan_interface_info_list *list;

    TRACE("(%p, %p, %p)\n", client_handle, reserved, interface_list);

    if (reserved || !interface_list)
        return ERROR_INVALID_PARAMETER;
    if (!wwan_validate_handle(client_handle))
        return ERROR_INVALID_HANDLE;

    list = WwanAllocateMemory(sizeof(*list));
    if (!list) return ERROR_OUTOFMEMORY;

    list->dwNumberOfItems = 0;
    list->dwIndex = 0;
    *interface_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WwanRegisterNotification(HANDLE client_handle, DWORD notif_source,
                                      PVOID callback, PVOID context,
                                      PVOID reserved, PDWORD prev_notif_source)
{
    struct wwan_client_handle *entry;

    TRACE("(%p, %#lx, %p, %p, %p, %p)\n", client_handle, notif_source, callback,
          context, reserved, prev_notif_source);

    if (reserved) return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wwapi_cs);
    entry = wwan_lookup_handle_locked(client_handle);
    if (!entry)
    {
        LeaveCriticalSection(&wwapi_cs);
        return ERROR_INVALID_HANDLE;
    }

    if (prev_notif_source) *prev_notif_source = entry->notif_source;
    entry->notif_source = notif_source;
    entry->callback = callback;
    entry->context = context;
    LeaveCriticalSection(&wwapi_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI Wwan2OpenHandle(DWORD client_version, PDWORD negotiated_version,
                             PHANDLE client_handle)
{
    DWORD version;

    TRACE("(%lu, %p, %p)\n", client_version, negotiated_version, client_handle);

    if (!negotiated_version || !client_handle)
        return ERROR_INVALID_PARAMETER;

    version = (client_version >= 2) ? 2 : 1;
    *negotiated_version = version;
    return wwan_alloc_handle(version, client_handle);
}

DWORD WINAPI Wwan2CloseHandle(HANDLE client_handle)
{
    TRACE("(%p)\n", client_handle);
    return wwan_free_handle(client_handle);
}

DWORD WINAPI Wwan2QueryInterfaces(HANDLE client_handle, PVOID reserved, PVOID *interface_list)
{
    struct wwan_interface_info_list *list;

    TRACE("(%p, %p, %p)\n", client_handle, reserved, interface_list);

    if (reserved || !interface_list)
        return ERROR_INVALID_PARAMETER;
    if (!wwan_validate_handle(client_handle))
        return ERROR_INVALID_HANDLE;

    list = WwanAllocateMemory(sizeof(*list));
    if (!list) return ERROR_OUTOFMEMORY;

    list->dwNumberOfItems = 0;
    list->dwIndex = 0;
    *interface_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI Wwan2RegisterNotification(HANDLE client_handle, DWORD notif_source,
                                       PVOID callback, PVOID context, PDWORD prev_source)
{
    return WwanRegisterNotification(client_handle, notif_source, callback, context, NULL, prev_source);
}

DWORD WINAPI Wwan2EnumerateDeviceServices(HANDLE client_handle, const GUID *interface_guid,
                                          PVOID *service_list, PDWORD count, PVOID request_id)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          service_list, count, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (!interface_guid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2OpenDeviceServiceCommandSession(HANDLE client_handle, const GUID *interface_guid,
                                                  const GUID *service_guid, PVOID request_id)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_guid(service_guid), request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (!interface_guid || !service_guid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2CloseDeviceServiceCommandSession(HANDLE client_handle, const GUID *interface_guid,
                                                   const GUID *service_guid, PVOID request_id)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_guid(service_guid), request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2OpenDeviceServiceDataSession(HANDLE client_handle, const GUID *interface_guid,
                                               const GUID *service_guid, PVOID session_id, PVOID request_id)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_guid(service_guid), session_id, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2CloseDeviceServiceDataSession(HANDLE client_handle, const GUID *interface_guid,
                                                PVOID session_id, PVOID request_id)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          session_id, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2QueryDeviceServiceSupportedCommands(HANDLE client_handle, const GUID *interface_guid,
                                                      const GUID *service_guid, PVOID request_id)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_guid(service_guid), request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2SendDeviceServiceCommand(HANDLE client_handle, const GUID *interface_guid,
                                           DWORD command_id, PVOID service_guid, DWORD data_size,
                                           PVOID data, PVOID reserved, PVOID request_id)
{
    FIXME("(%p, %s, %lu, %p, %lu, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          command_id, service_guid, data_size, data, reserved, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI Wwan2SubscribePowerStateEvents(HANDLE client_handle, PVOID params)
{
    FIXME("(%p, %p): stub\n", client_handle, params);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI Wwan2WriteDeviceServiceData(HANDLE client_handle, const GUID *interface_guid,
                                         PVOID session_id, DWORD data_size, PVOID data, PVOID request_id)
{
    FIXME("(%p, %s, %p, %lu, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          session_id, data_size, data, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanAcquireOnDemandConnection(HANDLE client_handle, const GUID *interface_guid,
                                           PVOID params, PVOID reserved, PVOID request_id)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          params, reserved, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanActivateNotification(HANDLE client_handle, DWORD flags)
{
    FIXME("(%p, %#lx): stub\n", client_handle, flags);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_SUCCESS;
}

DWORD WINAPI WwanAuthChallenge(HANDLE client_handle, const GUID *interface_guid,
                               DWORD auth_method, PVOID auth_challenge, PVOID reserved,
                               PVOID request_id, PVOID out_data, PVOID out_size)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          auth_method, auth_challenge, reserved, request_id, out_data, out_size);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanConnect(HANDLE client_handle, const GUID *interface_guid,
                         PVOID connection_params, PVOID reserved,
                         PVOID request_id, PVOID reserved2, PVOID reserved3)
{
    FIXME("(%p, %s, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          connection_params, reserved, request_id, reserved2, reserved3);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanConnectAdditionalPdpContext(HANDLE client_handle, const GUID *interface_guid,
                                             PVOID params, PVOID reserved,
                                             PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          params, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanConnectByActivityId(HANDLE client_handle, const GUID *interface_guid,
                                     PVOID params, const GUID *activity_id,
                                     PVOID reserved, PVOID request_id,
                                     PVOID reserved2, PVOID reserved3)
{
    FIXME("(%p, %s, %p, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          params, debugstr_guid(activity_id), reserved, request_id, reserved2, reserved3);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

PVOID WINAPI WwanConvertToInterfaceObject(PVOID arg)
{
    FIXME("(%p): stub\n", arg);
    return NULL;
}

DWORD WINAPI WwanDeleteDMConfigProfile(HANDLE client_handle, const GUID *interface_guid,
                                       LPCWSTR profile_name)
{
    FIXME("(%p, %s, %s): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name));
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanDeleteProfile(HANDLE client_handle, const GUID *interface_guid,
                               LPCWSTR profile_name, PVOID reserved)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (reserved || !interface_guid || !profile_name) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanDisconnect(HANDLE client_handle, const GUID *interface_guid,
                            DWORD connection_id, PVOID reserved,
                            PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %lu, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          connection_id, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetDMConfigBinary(HANDLE client_handle, const GUID *interface_guid,
                                   PVOID data_size, PVOID *data)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          data_size, data);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetDMConfigProfile(HANDLE client_handle, const GUID *interface_guid,
                                    LPCWSTR profile_name, PVOID *profile_xml)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), profile_xml);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetDMConfigProfileList(HANDLE client_handle, const GUID *interface_guid,
                                        PVOID *profile_list)
{
    FIXME("(%p, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid), profile_list);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetInfGuidAndProfileByProfileIndex(HANDLE client_handle, DWORD index,
                                                    GUID *interface_guid, PVOID *profile_name)
{
    FIXME("(%p, %lu, %p, %p): stub\n", client_handle, index, interface_guid, profile_name);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetInterfaceGuid(HANDLE client_handle, PVOID arg2, PVOID arg3,
                                  PVOID arg4, PVOID arg5)
{
    FIXME("(%p, %p, %p, %p, %p): stub\n", client_handle, arg2, arg3, arg4, arg5);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfile(HANDLE client_handle, const GUID *interface_guid,
                            LPCWSTR profile_name, PVOID reserved,
                            LPWSTR *profile_xml, PDWORD flags, PDWORD granted_access)
{
    FIXME("(%p, %s, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved, profile_xml, flags, granted_access);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (reserved || !interface_guid || !profile_name || !profile_xml)
        return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileHomeProviderName(HANDLE client_handle, const GUID *interface_guid,
                                            LPCWSTR profile_name, LPWSTR *provider_name)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), provider_name);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileIndex(HANDLE client_handle, const GUID *interface_guid,
                                 LPCWSTR profile_name, PDWORD index)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), index);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileIstream(HANDLE client_handle, const GUID *interface_guid,
                                   LPCWSTR profile_name, PVOID reserved, PVOID *stream)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved, stream);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileList(HANDLE client_handle, const GUID *interface_guid,
                                PVOID reserved, PVOID *profile_list)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          reserved, profile_list);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (reserved || !interface_guid || !profile_list) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileListByPurpose(HANDLE client_handle, const GUID *interface_guid,
                                         PVOID purpose_guid, PVOID *profile_list)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          purpose_guid, profile_list);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileMetaData(HANDLE client_handle, const GUID *interface_guid,
                                    LPCWSTR profile_name, PVOID reserved,
                                    PVOID *metadata_xml, PDWORD flags, PDWORD granted_access)
{
    FIXME("(%p, %s, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved, metadata_xml, flags, granted_access);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetProfileState(HANDLE client_handle, const GUID *interface_guid,
                                 LPCWSTR profile_name, PDWORD state)
{
    FIXME("(%p, %s, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), state);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanGetTrafficDescriptorList(HANDLE client_handle, const GUID *interface_guid,
                                          PVOID *descriptor_list)
{
    FIXME("(%p, %s, %p): stub\n", client_handle, debugstr_guid(interface_guid), descriptor_list);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanModemLogging(HANDLE client_handle, const GUID *interface_guid,
                              PVOID arg3, PVOID arg4, PVOID arg5,
                              PVOID arg6, PVOID arg7, PVOID arg8)
{
    FIXME("(%p, %s, %p, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          arg3, arg4, arg5, arg6, arg7, arg8);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_SUPPORTED;
}

DWORD WINAPI WwanQueryIPv6eHRPDControl(HANDLE client_handle, const GUID *interface_guid,
                                       PDWORD enabled, PVOID reserved)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          enabled, reserved);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanQueryInterface(HANDLE client_handle, const GUID *interface_guid,
                                DWORD opcode, PVOID reserved, PDWORD data_size,
                                PVOID *data, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          opcode, reserved, data_size, data, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (!interface_guid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanQueryInterfaceEx(HANDLE client_handle, const GUID *interface_guid,
                                  DWORD opcode, PVOID in_data, PDWORD data_size,
                                  PVOID *data, PVOID request_id, PVOID reserved)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          opcode, in_data, data_size, data, request_id, reserved);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    if (!interface_guid) return ERROR_INVALID_PARAMETER;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanRegister(HANDLE client_handle, const GUID *interface_guid,
                          DWORD register_mode, PVOID register_params,
                          PVOID reserved, PVOID request_id,
                          PVOID reserved2, PVOID reserved3)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          register_mode, register_params, reserved, request_id, reserved2, reserved3);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanReleaseOnDemandConnection(HANDLE client_handle, const GUID *interface_guid,
                                           PVOID params, PVOID reserved)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          params, reserved);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanScan(HANDLE client_handle, const GUID *interface_guid,
                      PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSearchProfile(HANDLE client_handle, const GUID *interface_guid,
                               PVOID search_params, PVOID *profile_list)
{
    FIXME("(%p, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          search_params, profile_list);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetDMConfigBinary(HANDLE client_handle, const GUID *interface_guid,
                                   DWORD flags, PVOID data, DWORD data_size, PVOID reserved)
{
    FIXME("(%p, %s, %#lx, %p, %lu, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          flags, data, data_size, reserved);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetDMConfigProfile(HANDLE client_handle, const GUID *interface_guid,
                                    LPCWSTR profile_xml, PVOID reserved, PVOID reason)
{
    FIXME("(%p, %s, %s, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_xml), reserved, reason);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetIPv6eHRPDControl(HANDLE client_handle, const GUID *interface_guid,
                                     DWORD enabled, PVOID reserved, PVOID request_id,
                                     PVOID reserved2, PVOID reserved3)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          enabled, reserved, request_id, reserved2, reserved3);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetInterface(HANDLE client_handle, const GUID *interface_guid,
                              DWORD opcode, DWORD data_size, PVOID data,
                              PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %lu, %lu, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          opcode, data_size, data, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetNetworkQuietMode(HANDLE client_handle, const GUID *interface_guid, DWORD mode)
{
    FIXME("(%p, %s, %lu): stub\n", client_handle, debugstr_guid(interface_guid), mode);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetProfile(HANDLE client_handle, const GUID *interface_guid,
                            DWORD flags, LPCWSTR profile_xml, LPCWSTR all_user_profile_security,
                            BOOL overwrite, DWORD reserved_size, PVOID reserved,
                            PDWORD reason_code, PVOID reserved2)
{
    FIXME("(%p, %s, %#lx, %s, %s, %d, %lu, %p, %p, %p): stub\n",
          client_handle, debugstr_guid(interface_guid), flags, debugstr_w(profile_xml),
          debugstr_w(all_user_profile_security), overwrite, reserved_size, reserved,
          reason_code, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetProfileMetaData(HANDLE client_handle, const GUID *interface_guid,
                                    LPCWSTR profile_name, PVOID reserved,
                                    DWORD data_size, PVOID data, PDWORD reason_code)
{
    FIXME("(%p, %s, %s, %p, %lu, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          debugstr_w(profile_name), reserved, data_size, data, reason_code);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSetSmsConfiguration(HANDLE client_handle, const GUID *interface_guid,
                                     PVOID config, PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          config, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSmsDelete(HANDLE client_handle, const GUID *interface_guid,
                           PVOID filter, PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          filter, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSmsRead(HANDLE client_handle, const GUID *interface_guid,
                         PVOID filter, PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          filter, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanSmsSend(HANDLE client_handle, const GUID *interface_guid,
                         DWORD format, PVOID sms_data, PVOID reserved,
                         PVOID request_id, PVOID reserved2, PVOID reserved3)
{
    FIXME("(%p, %s, %lu, %p, %p, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          format, sms_data, reserved, request_id, reserved2, reserved3);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanUiccCloseChannel(HANDLE client_handle, const GUID *interface_guid,
                                  DWORD channel, DWORD channel_group,
                                  PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %lu, %lu, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          channel, channel_group, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanUiccOpenChannel(HANDLE client_handle, const GUID *interface_guid,
                                 DWORD app_id_size, PVOID app_id, DWORD select_p2,
                                 DWORD channel_group, PVOID reserved, PVOID request_id)
{
    FIXME("(%p, %s, %lu, %p, %lu, %lu, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          app_id_size, app_id, select_p2, channel_group, reserved, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanUiccSendApdu(HANDLE client_handle, const GUID *interface_guid,
                              DWORD channel, DWORD flags, PVOID apdu, DWORD apdu_size,
                              PVOID reserved, PVOID request_id, PVOID reserved2)
{
    FIXME("(%p, %s, %lu, %#lx, %p, %lu, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          channel, flags, apdu, apdu_size, reserved, request_id, reserved2);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanUiccSetTerminalCapability(HANDLE client_handle, const GUID *interface_guid,
                                           DWORD count, PVOID capabilities,
                                           PVOID reserved, PVOID request_id)
{
    FIXME("(%p, %s, %lu, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          count, capabilities, reserved, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WwanUssdRequest(HANDLE client_handle, const GUID *interface_guid,
                             PVOID ussd_request, PVOID reserved, PVOID request_id)
{
    FIXME("(%p, %s, %p, %p, %p): stub\n", client_handle, debugstr_guid(interface_guid),
          ussd_request, reserved, request_id);
    if (!wwan_validate_handle(client_handle)) return ERROR_INVALID_HANDLE;
    return ERROR_NOT_FOUND;
}
