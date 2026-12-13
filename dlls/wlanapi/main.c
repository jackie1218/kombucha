/*
 * Copyright 2010 Ričardas Barkauskas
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
#include <stdio.h>
#include <string.h>

#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "wine/debug.h"

#include "wlanapi_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(wlanapi);

static CRITICAL_SECTION wlan_cs;
static CRITICAL_SECTION_DEBUG wlan_cs_debug =
{
    0, 0, &wlan_cs,
    { &wlan_cs_debug.ProcessLocksList, &wlan_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": wlan_cs") }
};
static CRITICAL_SECTION wlan_cs = { &wlan_cs_debug, -1, 0, 0, 0, 0 };

static struct wine_wlan handle_table[64];

static BOOL hosted_network_enabled = FALSE;
static DWORD hosted_network_key_len = 0;
static unsigned char hosted_network_key[64];
static BOOL hosted_network_key_passphrase = TRUE;
static BOOL hosted_network_key_persistent = FALSE;

static DWORD autoconf_show_denied = 0;
static DWORD autoconf_power_setting = 0;
static DWORD autoconf_only_gp = 0;
static DWORD autoconf_allow_explicit = 1;
static DWORD autoconf_block_period = 60;
static DWORD autoconf_vstation_ext = 0;

struct wine_wlan *wlan_handle_lookup(HANDLE handle)
{
    ULONG_PTR i = (ULONG_PTR)handle - 1;

    if (i < ARRAY_SIZE(handle_table) && handle_table[i].magic == WLAN_MAGIC)
        return &handle_table[i];

    return NULL;
}

BOOL wlan_handle_is_valid(HANDLE handle)
{
    BOOL valid;

    EnterCriticalSection(&wlan_cs);
    valid = (wlan_handle_lookup(handle) != NULL);
    LeaveCriticalSection(&wlan_cs);
    return valid;
}

static HANDLE handle_new_locked(struct wine_wlan **entry)
{
    ULONG_PTR i;

    for (i = 0; i < ARRAY_SIZE(handle_table); i++)
    {
        if (handle_table[i].magic == 0)
        {
            *entry = &handle_table[i];
            return (HANDLE)(i + 1);
        }
    }

    return NULL;
}

void WINAPI WlanFreeMemory(void *ptr)
{
    TRACE("(%p)\n", ptr);

    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

void *WINAPI WlanAllocateMemory(DWORD size)
{
    void *ret;

    TRACE("(%lu)\n", size);

    if (!size)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    ret = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
    if (!ret)
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);

    return ret;
}

DWORD WINAPI WlanOpenHandle(DWORD client_version, void *reserved, DWORD *negotiated_version, HANDLE *handle)
{
    struct wine_wlan *wlan;
    HANDLE ret_handle;

    TRACE("(%lu, %p, %p, %p)\n", client_version, reserved, negotiated_version, handle);

    if (reserved || !negotiated_version || !handle)
        return ERROR_INVALID_PARAMETER;

    if (client_version != 1 && client_version != 2)
        return ERROR_NOT_SUPPORTED;

    EnterCriticalSection(&wlan_cs);
    ret_handle = handle_new_locked(&wlan);
    if (!ret_handle)
    {
        LeaveCriticalSection(&wlan_cs);
        return ERROR_REMOTE_SESSION_LIMIT_EXCEEDED;
    }

    memset(wlan, 0, sizeof(*wlan));
    wlan->magic = WLAN_MAGIC;
    wlan->cli_version = *negotiated_version = client_version;
    *handle = ret_handle;
    LeaveCriticalSection(&wlan_cs);

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanCloseHandle(HANDLE handle, void *reserved)
{
    struct wine_wlan *wlan;

    TRACE("(%p, %p)\n", handle, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wlan_cs);
    wlan = wlan_handle_lookup(handle);
    if (!wlan)
    {
        LeaveCriticalSection(&wlan_cs);
        return ERROR_INVALID_HANDLE;
    }

    memset(wlan, 0, sizeof(*wlan));
    LeaveCriticalSection(&wlan_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanEnumInterfaces(HANDLE handle, void *reserved, WLAN_INTERFACE_INFO_LIST **interface_list)
{
    WLAN_INTERFACE_INFO_LIST *ret_list;

    TRACE("(%p, %p, %p)\n", handle, reserved, interface_list);

    if (!handle || reserved || !interface_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    ret_list = WlanAllocateMemory(sizeof(WLAN_INTERFACE_INFO_LIST));
    if (!ret_list)
        return ERROR_NOT_ENOUGH_MEMORY;

    ret_list->dwNumberOfItems = 0;
    ret_list->dwIndex = 0;
    *interface_list = ret_list;

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanRegisterNotification(HANDLE handle, DWORD notify_source, BOOL ignore_dup,
                                      WLAN_NOTIFICATION_CALLBACK callback, void *context,
                                      void *reserved, DWORD *notify_prev)
{
    struct wine_wlan *wlan;
    DWORD prev;

    TRACE("(%p, 0x%lx, %d, %p, %p, %p, %p)\n",
          handle, notify_source, ignore_dup, callback, context, reserved, notify_prev);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (notify_source && !callback)
        return ERROR_INVALID_PARAMETER;

    EnterCriticalSection(&wlan_cs);
    wlan = wlan_handle_lookup(handle);
    if (!wlan)
    {
        LeaveCriticalSection(&wlan_cs);
        return ERROR_INVALID_HANDLE;
    }

    prev = wlan->notify_source;
    wlan->notify_source = notify_source;
    wlan->ignore_dup = ignore_dup;
    wlan->callback = callback;
    wlan->context = context;
    LeaveCriticalSection(&wlan_cs);

    if (notify_prev)
        *notify_prev = prev;

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanScan(HANDLE handle, const GUID *guid, const DOT11_SSID *ssid,
                      const WLAN_RAW_DATA *raw, void *reserved)
{
    TRACE("(%p, %s, %p, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), ssid, raw, reserved);

    if (!handle || !guid || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanConnect(HANDLE handle, const GUID *guid, const WLAN_CONNECTION_PARAMETERS *params, void *reserved)
{
    TRACE("(%p, %s, %p, %p)\n", handle, wine_dbgstr_guid(guid), params, reserved);

    if (!handle || !guid || !params || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanDisconnect(HANDLE handle, const GUID *guid, void *reserved)
{
    TRACE("(%p, %s, %p)\n", handle, wine_dbgstr_guid(guid), reserved);

    if (!handle || !guid || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetAvailableNetworkList(HANDLE handle, const GUID *guid, DWORD flags,
                                         void *reserved, WLAN_AVAILABLE_NETWORK_LIST **network_list)
{
    TRACE("(%p, %s, 0x%lx, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), flags, reserved, network_list);

    if (!handle || !guid || reserved || !network_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetAvailableNetworkList2(HANDLE handle, const GUID *guid, DWORD flags,
                                          void *reserved, void **network_list)
{
    TRACE("(%p, %s, 0x%lx, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), flags, reserved, network_list);

    if (!handle || !guid || reserved || !network_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetNetworkBssList(HANDLE handle, const GUID *guid, const DOT11_SSID *ssid,
                                   DOT11_BSS_TYPE bss_type, BOOL security_enabled,
                                   void *reserved, WLAN_BSS_LIST **bss_list)
{
    TRACE("(%p, %s, %p, %d, %d, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), ssid, bss_type, security_enabled, reserved, bss_list);

    if (!handle || !guid || reserved || !bss_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetInterfaceCapability(HANDLE handle, const GUID *guid, void *reserved,
                                        WLAN_INTERFACE_CAPABILITY **capability)
{
    TRACE("(%p, %s, %p, %p)\n", handle, wine_dbgstr_guid(guid), reserved, capability);

    if (!handle || !guid || reserved || !capability)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanQueryInterface(HANDLE handle, const GUID *guid, WLAN_INTF_OPCODE opcode,
                                void *reserved, DWORD *data_size, void **data,
                                WLAN_OPCODE_VALUE_TYPE *opcode_type)
{
    TRACE("(%p, %s, 0x%x, %p, %p, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), opcode, reserved, data_size, data, opcode_type);

    if (!handle || !guid || reserved || !data_size || !data)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetInterface(HANDLE handle, const GUID *guid, WLAN_INTF_OPCODE opcode,
                              DWORD data_size, const void *data, void *reserved)
{
    TRACE("(%p, %s, 0x%x, %lu, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), opcode, data_size, data, reserved);

    if (!handle || !guid || !data || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetProfileList(HANDLE handle, const GUID *guid, void *reserved,
                                WLAN_PROFILE_INFO_LIST **profile_list)
{
    TRACE("(%p, %s, %p, %p)\n", handle, wine_dbgstr_guid(guid), reserved, profile_list);

    if (!handle || !guid || reserved || !profile_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetProfile(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                            void *reserved, LPWSTR *profile_xml, DWORD *flags, DWORD *access)
{
    TRACE("(%p, %s, %s, %p, %p, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), reserved, profile_xml, flags, access);

    if (!handle || !guid || !profile_name || reserved || !profile_xml)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfile(HANDLE handle, const GUID *guid, DWORD flags, LPCWSTR profile_xml,
                            LPCWSTR all_user_profile_security, BOOL overwrite, void *reserved,
                            DWORD *reason_code)
{
    TRACE("(%p, %s, 0x%lx, %p, %p, %d, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), flags, profile_xml, all_user_profile_security,
          overwrite, reserved, reason_code);

    if (!handle || !guid || !profile_xml || reserved || !reason_code)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    *reason_code = WLAN_REASON_CODE_SUCCESS;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanDeleteProfile(HANDLE handle, const GUID *guid, LPCWSTR profile_name, void *reserved)
{
    TRACE("(%p, %s, %s, %p)\n", handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), reserved);

    if (!handle || !guid || !profile_name || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanRenameProfile(HANDLE handle, const GUID *guid, LPCWSTR old_name,
                               LPCWSTR new_name, void *reserved)
{
    TRACE("(%p, %s, %s, %s, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(old_name), debugstr_w(new_name), reserved);

    if (!handle || !guid || !old_name || !new_name || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSaveTemporaryProfile(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                      LPCWSTR all_user_profile_security, DWORD flags,
                                      BOOL overwrite, void *reserved)
{
    TRACE("(%p, %s, %s, %p, 0x%lx, %d, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name),
          all_user_profile_security, flags, overwrite, reserved);

    if (!handle || !guid || !profile_name || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfileList(HANDLE handle, const GUID *guid, DWORD items,
                                LPCWSTR *profile_list, void *reserved)
{
    TRACE("(%p, %s, %lu, %p, %p)\n", handle, wine_dbgstr_guid(guid), items, profile_list, reserved);

    if (!handle || !guid || (items && !profile_list) || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfilePosition(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                    DWORD position, void *reserved)
{
    TRACE("(%p, %s, %s, %lu, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), position, reserved);

    if (!handle || !guid || !profile_name || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetProfileCustomUserData(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                          void *reserved, DWORD *data_size, BYTE **data)
{
    TRACE("(%p, %s, %s, %p, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), reserved, data_size, data);

    if (!handle || !guid || !profile_name || reserved || !data_size || !data)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfileCustomUserData(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                          DWORD data_size, const BYTE *data, void *reserved)
{
    TRACE("(%p, %s, %s, %lu, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), data_size, data, reserved);

    if (!handle || !guid || !profile_name || (data_size && !data) || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfileEapUserData(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                       EAP_METHOD_TYPE eap_type, DWORD flags,
                                       DWORD data_size, const BYTE *data, void *reserved)
{
    TRACE("(%p, %s, %s, %u, 0x%lx, %lu, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name),
          eap_type.eapType.type, flags, data_size, data, reserved);

    if (!handle || !guid || !profile_name || (data_size && !data) || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanSetProfileEapXmlUserData(HANDLE handle, const GUID *guid, LPCWSTR profile_name,
                                          DWORD flags, LPCWSTR eap_xml, void *reserved)
{
    TRACE("(%p, %s, %s, 0x%lx, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), debugstr_w(profile_name), flags, eap_xml, reserved);

    if (!handle || !guid || !profile_name || !eap_xml || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanGetFilterList(HANDLE handle, WLAN_FILTER_LIST_TYPE list_type, void *reserved,
                               DOT11_NETWORK_LIST **network_list)
{
    DOT11_NETWORK_LIST *list;

    TRACE("(%p, %d, %p, %p)\n", handle, list_type, reserved, network_list);

    if (!handle || reserved || !network_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    list = WlanAllocateMemory(sizeof(*list));
    if (!list)
        return ERROR_NOT_ENOUGH_MEMORY;

    list->dwNumberOfItems = 0;
    list->dwIndex = 0;
    *network_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanSetFilterList(HANDLE handle, WLAN_FILTER_LIST_TYPE list_type,
                               const DOT11_NETWORK_LIST *network_list, void *reserved)
{
    TRACE("(%p, %d, %p, %p)\n", handle, list_type, network_list, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanQueryAutoConfigParameter(HANDLE handle, WLAN_AUTOCONF_OPCODE opcode, void *reserved,
                                          DWORD *data_size, void **data, WLAN_OPCODE_VALUE_TYPE *value_type)
{
    DWORD *val;
    DWORD cur;

    TRACE("(%p, %d, %p, %p, %p, %p)\n", handle, opcode, reserved, data_size, data, value_type);

    if (!handle || reserved || !data_size || !data)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    EnterCriticalSection(&wlan_cs);
    switch (opcode)
    {
    case wlan_autoconf_opcode_show_denied_networks:
        cur = autoconf_show_denied;
        break;
    case wlan_autoconf_opcode_power_setting:
        cur = autoconf_power_setting;
        break;
    case wlan_autoconf_opcode_only_use_gp_profiles_for_allowed_networks:
        cur = autoconf_only_gp;
        break;
    case wlan_autoconf_opcode_allow_explicit_creds:
        cur = autoconf_allow_explicit;
        break;
    case wlan_autoconf_opcode_block_period:
        cur = autoconf_block_period;
        break;
    case wlan_autoconf_opcode_allow_virtual_station_extensibility:
        cur = autoconf_vstation_ext;
        break;
    default:
        LeaveCriticalSection(&wlan_cs);
        return ERROR_INVALID_PARAMETER;
    }
    LeaveCriticalSection(&wlan_cs);

    val = WlanAllocateMemory(sizeof(DWORD));
    if (!val)
        return ERROR_NOT_ENOUGH_MEMORY;

    *val = cur;
    *data_size = sizeof(DWORD);
    *data = val;
    if (value_type)
        *value_type = wlan_opcode_value_type_set_by_user;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanSetAutoConfigParameter(HANDLE handle, WLAN_AUTOCONF_OPCODE opcode,
                                        DWORD data_size, const void *data, void *reserved)
{
    DWORD val;

    TRACE("(%p, %d, %lu, %p, %p)\n", handle, opcode, data_size, data, reserved);

    if (!handle || !data || data_size < sizeof(DWORD) || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    val = *(const DWORD *)data;
    EnterCriticalSection(&wlan_cs);
    switch (opcode)
    {
    case wlan_autoconf_opcode_show_denied_networks:
        autoconf_show_denied = val ? 1 : 0;
        break;
    case wlan_autoconf_opcode_power_setting:
        autoconf_power_setting = val;
        break;
    case wlan_autoconf_opcode_only_use_gp_profiles_for_allowed_networks:
        autoconf_only_gp = val ? 1 : 0;
        break;
    case wlan_autoconf_opcode_allow_explicit_creds:
        autoconf_allow_explicit = val ? 1 : 0;
        break;
    case wlan_autoconf_opcode_block_period:
        autoconf_block_period = val;
        break;
    case wlan_autoconf_opcode_allow_virtual_station_extensibility:
        autoconf_vstation_ext = val ? 1 : 0;
        break;
    default:
        LeaveCriticalSection(&wlan_cs);
        return ERROR_INVALID_PARAMETER;
    }
    LeaveCriticalSection(&wlan_cs);
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanGetSecuritySettings(HANDLE handle, WLAN_SECURABLE_OBJECT securable_object,
                                     WLAN_OPCODE_VALUE_TYPE *value_type, LPWSTR *sddl, DWORD *granted_access)
{
    static const WCHAR default_sddl[] = L"D:(A;;GRGW;;;BA)(A;;GR;;;AU)";
    LPWSTR copy;
    SIZE_T size;

    TRACE("(%p, %d, %p, %p, %p)\n", handle, securable_object, value_type, sddl, granted_access);

    if (!handle || securable_object >= WLAN_SECURABLE_OBJECT_COUNT)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (sddl)
    {
        size = sizeof(default_sddl);
        copy = WlanAllocateMemory((DWORD)size);
        if (!copy)
            return ERROR_NOT_ENOUGH_MEMORY;
        memcpy(copy, default_sddl, size);
        *sddl = copy;
    }
    if (value_type)
        *value_type = wlan_opcode_value_type_query_only;
    if (granted_access)
        *granted_access = 0x00020001; /* WLAN_READ_ACCESS | STANDARD_RIGHTS_READ */

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanSetSecuritySettings(HANDLE handle, WLAN_SECURABLE_OBJECT securable_object, LPCWSTR sddl)
{
    TRACE("(%p, %d, %s)\n", handle, securable_object, debugstr_w(sddl));

    if (!handle || !sddl || securable_object >= WLAN_SECURABLE_OBJECT_COUNT)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanExtractPsdIEDataList(HANDLE handle, DWORD ie_data_size, const BYTE *raw_ie_data,
                                      LPCWSTR format, void *reserved, WLAN_RAW_DATA_LIST **psd_list)
{
    WLAN_RAW_DATA_LIST *list;

    TRACE("(%p, %lu, %p, %s, %p, %p)\n",
          handle, ie_data_size, raw_ie_data, debugstr_w(format), reserved, psd_list);

    if (!handle || !raw_ie_data || !format || reserved || !psd_list)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    list = WlanAllocateMemory(sizeof(*list));
    if (!list)
        return ERROR_NOT_ENOUGH_MEMORY;

    list->dwTotalSize = sizeof(*list);
    list->dwNumberOfItems = 0;
    *psd_list = list;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanSetPsdIEDataList(HANDLE handle, LPCWSTR format, const WLAN_RAW_DATA_LIST *psd_list, void *reserved)
{
    TRACE("(%p, %s, %p, %p)\n", handle, debugstr_w(format), psd_list, reserved);

    if (!handle || !format || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    return ERROR_SUCCESS;
}

DWORD WINAPI WlanIhvControl(HANDLE handle, const GUID *guid, WLAN_IHV_CONTROL_TYPE type,
                            DWORD in_size, void *in_buf, DWORD out_size, void *out_buf, DWORD *bytes_returned)
{
    TRACE("(%p, %s, %d, %lu, %p, %lu, %p, %p)\n",
          handle, wine_dbgstr_guid(guid), type, in_size, in_buf, out_size, out_buf, bytes_returned);

    if (!handle || !guid || !bytes_returned)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    *bytes_returned = 0;
    return ERROR_NOT_FOUND;
}

DWORD WINAPI WlanReasonCodeToString(DWORD reason_code, DWORD buffer_size, WCHAR *buffer, void *reserved)
{
    const WCHAR *msg = NULL;
    WCHAR fallback[64];
    DWORD len;

    TRACE("(0x%lx, %lu, %p, %p)\n", reason_code, buffer_size, buffer, reserved);

    if (!buffer || !buffer_size || reserved)
        return ERROR_INVALID_PARAMETER;

    switch (reason_code)
    {
    case WLAN_REASON_CODE_SUCCESS:
        msg = L"The operation was successful.";
        break;
    case 0x00010001:
        msg = L"Unknown wireless LAN error.";
        break;
    case 0x00020001:
        msg = L"The network is not available.";
        break;
    case 0x00030001:
        msg = L"The wireless network profile is invalid.";
        break;
    case 0x00040001:
        msg = L"The operation was cancelled by the user.";
        break;
    case 0x00050001:
        msg = L"Wireless security authentication failed.";
        break;
    default:
        swprintf(fallback, ARRAY_SIZE(fallback), L"WLAN reason code 0x%08lx", reason_code);
        msg = fallback;
        break;
    }

    len = (DWORD)wcslen(msg);
    if (len >= buffer_size)
    {
        memcpy(buffer, msg, (buffer_size - 1) * sizeof(WCHAR));
        buffer[buffer_size - 1] = 0;
        return ERROR_SUCCESS;
    }

    memcpy(buffer, msg, (len + 1) * sizeof(WCHAR));
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkInitSettings(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_interface_unavailable;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkForceStart(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_interface_unavailable;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkForceStop(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkStartUsing(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_interface_unavailable;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkStopUsing(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkRefreshSecuritySettings(HANDLE handle, WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %p, %p)\n", handle, fail_reason, reserved);

    if (!handle || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkQueryProperty(HANDLE handle, WLAN_HOSTED_NETWORK_OPCODE opcode,
                                            DWORD *data_size, void **data,
                                            WLAN_OPCODE_VALUE_TYPE *opcode_type, void *reserved)
{
    BOOL *enabled_ptr;

    TRACE("(%p, 0x%x, %p, %p, %p, %p)\n",
          handle, opcode, data_size, data, opcode_type, reserved);

    if (!handle || !data_size || !data || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (opcode == wlan_hosted_network_opcode_enable)
    {
        enabled_ptr = WlanAllocateMemory(sizeof(BOOL));
        if (!enabled_ptr)
            return ERROR_NOT_ENOUGH_MEMORY;
        EnterCriticalSection(&wlan_cs);
        *enabled_ptr = hosted_network_enabled;
        LeaveCriticalSection(&wlan_cs);
        *data_size = sizeof(BOOL);
        *data = enabled_ptr;
        if (opcode_type)
            *opcode_type = wlan_opcode_value_type_set_by_user;
        return ERROR_SUCCESS;
    }

    return ERROR_BAD_CONFIGURATION;
}

DWORD WINAPI WlanHostedNetworkSetProperty(HANDLE handle, WLAN_HOSTED_NETWORK_OPCODE opcode,
                                          DWORD data_size, void *data,
                                          WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, 0x%x, %lu, %p, %p, %p)\n",
          handle, opcode, data_size, data, fail_reason, reserved);

    if (!handle || !data || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    if (opcode == wlan_hosted_network_opcode_enable && data_size >= sizeof(BOOL))
    {
        EnterCriticalSection(&wlan_cs);
        hosted_network_enabled = *(BOOL *)data ? TRUE : FALSE;
        LeaveCriticalSection(&wlan_cs);
    }

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkQuerySecondaryKey(HANDLE handle, DWORD *key_size, unsigned char **key,
                                                BOOL *passphrase, BOOL *persistent,
                                                WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    unsigned char *buf = NULL;

    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n",
          handle, key_size, key, passphrase, persistent, fail_reason, reserved);

    if (!handle || !key_size || !key || !passphrase || !persistent || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    EnterCriticalSection(&wlan_cs);
    if (hosted_network_key_len)
    {
        buf = WlanAllocateMemory(hosted_network_key_len);
        if (!buf)
        {
            LeaveCriticalSection(&wlan_cs);
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        memcpy(buf, hosted_network_key, hosted_network_key_len);
    }
    *key_size = hosted_network_key_len;
    *key = buf;
    *passphrase = hosted_network_key_passphrase;
    *persistent = hosted_network_key_persistent;
    LeaveCriticalSection(&wlan_cs);

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkSetSecondaryKey(HANDLE handle, DWORD key_size, unsigned char *key,
                                              BOOL passphrase, BOOL persistent,
                                              WLAN_HOSTED_NETWORK_REASON *fail_reason, void *reserved)
{
    TRACE("(%p, %lu, %p, %d, %d, %p, %p)\n",
          handle, key_size, key, passphrase, persistent, fail_reason, reserved);

    if (!handle || !key || !key_size || key_size > sizeof(hosted_network_key) || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    EnterCriticalSection(&wlan_cs);
    memcpy(hosted_network_key, key, key_size);
    hosted_network_key_len = key_size;
    hosted_network_key_passphrase = passphrase;
    hosted_network_key_persistent = persistent;
    LeaveCriticalSection(&wlan_cs);

    if (fail_reason)
        *fail_reason = wlan_hosted_network_reason_success;
    return ERROR_SUCCESS;
}

DWORD WINAPI WlanHostedNetworkQueryStatus(HANDLE handle, WLAN_HOSTED_NETWORK_STATUS **status, void *reserved)
{
    WLAN_HOSTED_NETWORK_STATUS *info;

    TRACE("(%p, %p, %p)\n", handle, status, reserved);

    if (!handle || !status || reserved)
        return ERROR_INVALID_PARAMETER;

    if (!wlan_handle_is_valid(handle))
        return ERROR_INVALID_HANDLE;

    info = WlanAllocateMemory(sizeof(*info));
    if (!info)
        return ERROR_NOT_ENOUGH_MEMORY;

    info->HostedNetworkState = wlan_hosted_network_unavailable;
    info->dwNumberOfPeers = 0;
    *status = info;
    return ERROR_SUCCESS;
}
