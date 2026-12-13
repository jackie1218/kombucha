/*
 * Terminal Services Registry API (regapi.dll) - Server, Policy & System Info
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

#include "regapi_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(regapi);

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
        DisableThreadLibraryCalls(instance);
    return TRUE;
}

WCHAR *regapi_ansi_to_wide(LPCSTR str)
{
    int len;
    WCHAR *wide;

    if (!str)
        return NULL;

    len = MultiByteToWideChar(CP_ACP, 0, str, -1, NULL, 0);
    if (len <= 0)
        return NULL;

    wide = LocalAlloc(LMEM_FIXED, len * sizeof(WCHAR));
    if (!wide)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }

    if (!MultiByteToWideChar(CP_ACP, 0, str, -1, wide, len))
    {
        LocalFree(wide);
        return NULL;
    }
    return wide;
}

LONG regapi_query_dword(HKEY key, LPCWSTR value_name, DWORD *out_val)
{
    DWORD type = 0, size = sizeof(DWORD), val = 0;
    LONG err;

    err = RegQueryValueExW(key, value_name, NULL, &type, (BYTE *)&val, &size);
    if (err != ERROR_SUCCESS)
        return err;
    if (type != REG_DWORD || size != sizeof(DWORD))
        return ERROR_INVALID_DATA;

    *out_val = val;
    return ERROR_SUCCESS;
}

LONG regapi_query_dword_at(HKEY root, LPCWSTR subkey, LPCWSTR value_name, DWORD *out_val)
{
    HKEY key = NULL;
    LONG err;

    err = RegOpenKeyExW(root, subkey, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = regapi_query_dword(key, value_name, out_val);
    RegCloseKey(key);
    return err;
}

LONG regapi_set_dword_at(HKEY root, LPCWSTR subkey, LPCWSTR value_name, DWORD val)
{
    HKEY key = NULL;
    LONG err;

    err = RegCreateKeyExW(root, subkey, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegSetValueExW(key, value_name, 0, REG_DWORD, (const BYTE *)&val, sizeof(val));
    RegCloseKey(key);
    return err;
}

/***********************************************************************
 *          RegOpenServerW (regapi.@)
 */
HANDLE WINAPI RegOpenServerW(LPCWSTR server_name)
{
    HKEY key = NULL;
    LONG err;

    TRACE("(%s)\n", debugstr_w(server_name));

    if (!server_name || !server_name[0])
        return HKEY_LOCAL_MACHINE;

    err = RegConnectRegistryW(server_name, HKEY_LOCAL_MACHINE, &key);
    if (err != ERROR_SUCCESS)
    {
        SetLastError(err);
        return NULL;
    }
    return key;
}

/***********************************************************************
 *          RegOpenServerA (regapi.@)
 */
HANDLE WINAPI RegOpenServerA(LPCSTR server_name)
{
    WCHAR *wide;
    HANDLE ret;

    TRACE("(%s)\n", debugstr_a(server_name));

    if (!server_name || !server_name[0])
        return HKEY_LOCAL_MACHINE;

    wide = regapi_ansi_to_wide(server_name);
    if (!wide)
        return NULL;

    ret = RegOpenServerW(wide);
    LocalFree(wide);
    return ret;
}

/***********************************************************************
 *          RegCloseServer (regapi.@)
 */
LONG WINAPI RegCloseServer(HANDLE server)
{
    TRACE("(%p)\n", server);
    return RegCloseKey((HKEY)server);
}

/***********************************************************************
 *          RegBuildNumberQuery (regapi.@)
 */
BOOLEAN WINAPI RegBuildNumberQuery(PULONG build_number)
{
    HKEY key = NULL;
    WCHAR buf[64];
    DWORD type = 0, size = sizeof(buf);
    LONG err;

    TRACE("(%p)\n", build_number);

    if (!build_number)
        return FALSE;

    *build_number = 0;
    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_CURRENT_VERSION, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return FALSE;

    err = RegQueryValueExW(key, L"CurrentBuildNumber", NULL, &type, (BYTE *)buf, &size);
    RegCloseKey(key);
    if (err != ERROR_SUCCESS || type != REG_SZ)
        return FALSE;

    buf[ARRAY_SIZE(buf) - 1] = 0;
    *build_number = wcstoul(buf, NULL, 10);
    return TRUE;
}

/***********************************************************************
 *          RegGetTServerVersion (regapi.@)
 */
BOOLEAN WINAPI RegGetTServerVersion(LPCWSTR server_name, PULONG version)
{
    HKEY root = NULL, key = NULL;
    DWORD val = 0;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(server_name), version);

    if (!version)
        return FALSE;

    if (server_name && server_name[0])
    {
        err = RegConnectRegistryW(server_name, HKEY_LOCAL_MACHINE, &root);
        if (err != ERROR_SUCCESS)
            return FALSE;
    }
    else
    {
        root = HKEY_LOCAL_MACHINE;
    }

    err = RegOpenKeyExW(root, TS_REG_BASE, 0, KEY_READ, &key);
    if (err == ERROR_SUCCESS)
    {
        err = regapi_query_dword(key, L"Version", &val);
        RegCloseKey(key);
    }

    if (root != HKEY_LOCAL_MACHINE)
        RegCloseKey(root);

    if (err != ERROR_SUCCESS)
        return FALSE;

    *version = val;
    return TRUE;
}

/***********************************************************************
 *          RegIsTServer (regapi.@)
 */
BOOLEAN WINAPI RegIsTServer(LPCWSTR server_name)
{
    HKEY root = NULL, key = NULL;
    LONG err;

    TRACE("(%s)\n", debugstr_w(server_name));

    if (server_name && server_name[0])
    {
        err = RegConnectRegistryW(server_name, HKEY_LOCAL_MACHINE, &root);
        if (err != ERROR_SUCCESS)
            return FALSE;
    }
    else
    {
        root = HKEY_LOCAL_MACHINE;
    }

    err = RegOpenKeyExW(root, TS_REG_WINSTATIONS, 0, KEY_READ, &key);
    if (err == ERROR_SUCCESS)
        RegCloseKey(key);

    if (root != HKEY_LOCAL_MACHINE)
        RegCloseKey(root);

    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *          RegQueryOEMId (regapi.@)
 */
BOOLEAN WINAPI RegQueryOEMId(LPWSTR oem_id, ULONG length)
{
    HKEY key = NULL;
    DWORD type = 0, size;
    LONG err;

    TRACE("(%p, %lu)\n", oem_id, length);

    if (!oem_id || !length)
        return FALSE;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_BASE, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return FALSE;

    size = length * sizeof(WCHAR);
    err = RegQueryValueExW(key, L"OEMId", NULL, &type, (BYTE *)oem_id, &size);
    RegCloseKey(key);
    if (err != ERROR_SUCCESS || type != REG_SZ)
        return FALSE;

    oem_id[length - 1] = 0;
    return TRUE;
}

/***********************************************************************
 *          RegFreeUtilityCommandList (regapi.@)
 */
void WINAPI RegFreeUtilityCommandList(LPWSTR *command_list)
{
    LPWSTR *entry;

    TRACE("(%p)\n", command_list);

    if (!command_list)
        return;

    for (entry = command_list; *entry; entry++)
        LocalFree(*entry);
    LocalFree(command_list);
}

/***********************************************************************
 *          RegQueryUtilityCommandList (regapi.@)
 */
LONG WINAPI RegQueryUtilityCommandList(LPCWSTR subkey_path, LPWSTR **command_list)
{
    HKEY key = NULL;
    DWORD num_values = 0, max_name_len = 0, max_data_len = 0;
    DWORD i, count = 0;
    LPWSTR *list;
    WCHAR *name_buf = NULL;
    BYTE *data_buf = NULL;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(subkey_path), command_list);

    if (!subkey_path || !command_list)
        return ERROR_INVALID_PARAMETER;

    *command_list = NULL;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey_path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryInfoKeyW(key, NULL, NULL, NULL, NULL, NULL, NULL,
                           &num_values, &max_name_len, &max_data_len, NULL, NULL);
    if (err != ERROR_SUCCESS)
    {
        RegCloseKey(key);
        return err;
    }

    list = LocalAlloc(LPTR, (num_values + 1) * sizeof(LPWSTR));
    if (!list)
    {
        RegCloseKey(key);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    if (num_values > 0)
    {
        name_buf = LocalAlloc(LMEM_FIXED, (max_name_len + 1) * sizeof(WCHAR));
        data_buf = LocalAlloc(LMEM_FIXED, max_data_len + sizeof(WCHAR));
        if (!name_buf || !data_buf)
        {
            LocalFree(name_buf);
            LocalFree(data_buf);
            LocalFree(list);
            RegCloseKey(key);
            return ERROR_NOT_ENOUGH_MEMORY;
        }

        for (i = 0; i < num_values; i++)
        {
            DWORD name_len = max_name_len + 1;
            DWORD data_len = max_data_len;
            DWORD type = 0;

            err = RegEnumValueW(key, i, name_buf, &name_len, NULL, &type, data_buf, &data_len);
            if (err == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ))
            {
                WCHAR *item = LocalAlloc(LPTR, data_len + sizeof(WCHAR));
                if (item)
                {
                    memcpy(item, data_buf, data_len);
                    list[count++] = item;
                }
            }
        }
        LocalFree(name_buf);
        LocalFree(data_buf);
    }

    RegCloseKey(key);
    list[count] = NULL;
    *command_list = list;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegDenyTSConnectionsPolicy (regapi.@)
 */
BOOLEAN WINAPI RegDenyTSConnectionsPolicy(void)
{
    DWORD val = 1;

    TRACE("()\n");

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"fDenyTSConnections", &val) == ERROR_SUCCESS)
        return val != 0;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fDenyTSConnections", &val) == ERROR_SUCCESS)
        return val != 0;

    return TRUE;
}

/***********************************************************************
 *          RegGetLicensingModePolicy (regapi.@)
 */
ULONG WINAPI RegGetLicensingModePolicy(void)
{
    DWORD val = 0;

    TRACE("()\n");

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"LicensingMode", &val) == ERROR_SUCCESS)
        return val;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"LicensingMode", &val) == ERROR_SUCCESS)
        return val;

    return 0;
}

/***********************************************************************
 *          RegGetLicensePolicyID (regapi.@)
 */
LONG WINAPI RegGetLicensePolicyID(PULONG policy_id, PBOOL is_policy)
{
    DWORD val = 0;
    LONG err;

    TRACE("(%p, %p)\n", policy_id, is_policy);

    if (!policy_id)
        return ERROR_INVALID_PARAMETER;

    if (is_policy)
        *is_policy = FALSE;

    err = regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"LicensingMode", &val);
    if (err == ERROR_SUCCESS)
    {
        *policy_id = val;
        if (is_policy)
            *is_policy = TRUE;
        return ERROR_SUCCESS;
    }

    err = regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_LICENSING_CORE, L"LicensingMode", &val);
    if (err == ERROR_SUCCESS)
    {
        *policy_id = val;
        return ERROR_SUCCESS;
    }

    err = regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"LicensingMode", &val);
    if (err == ERROR_SUCCESS)
    {
        *policy_id = val;
        return ERROR_SUCCESS;
    }

    *policy_id = 0;
    return err;
}

/***********************************************************************
 *          RegSetLicensePolicyID (regapi.@)
 */
LONG WINAPI RegSetLicensePolicyID(ULONG policy_id)
{
    TRACE("(%lu)\n", policy_id);
    return regapi_set_dword_at(HKEY_LOCAL_MACHINE, TS_REG_LICENSING_CORE, L"LicensingMode", policy_id);
}

/***********************************************************************
 *          RegIsMachineInHelpMode (regapi.@)
 */
BOOLEAN WINAPI RegIsMachineInHelpMode(void)
{
    DWORD val = 0;

    TRACE("()\n");

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fInHelpMode", &val) == ERROR_SUCCESS)
        return val != 0;

    return FALSE;
}

/***********************************************************************
 *          RegIsMachinePolicyAllowHelp (regapi.@)
 */
BOOLEAN WINAPI RegIsMachinePolicyAllowHelp(void)
{
    DWORD val = 0;

    TRACE("()\n");

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"fAllowToGetHelp", &val) == ERROR_SUCCESS)
        return val != 0;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fEnableSalem", &val) == ERROR_SUCCESS)
        return val != 0;

    return FALSE;
}

/***********************************************************************
 *          RegIsTimeZoneRedirectionEnabled (regapi.@)
 */
BOOL WINAPI RegIsTimeZoneRedirectionEnabled(LPCWSTR winstation_name)
{
    DWORD val = 0;

    TRACE("(%s)\n", debugstr_w(winstation_name));

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"fEnableTimeZoneRedirection", &val) == ERROR_SUCCESS)
        return val != 0;

    if (winstation_name && winstation_name[0])
    {
        WCHAR path[256];
        DWORD len = lstrlenW(TS_REG_WINSTATIONS) + 1 + lstrlenW(winstation_name) + 1;
        if (len <= ARRAY_SIZE(path))
        {
            lstrcpyW(path, TS_REG_WINSTATIONS);
            lstrcatW(path, L"\\");
            lstrcatW(path, winstation_name);
            if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, path, L"fEnableTimeZoneRedirection", &val) == ERROR_SUCCESS)
                return val != 0;
        }
    }

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fEnableTimeZoneRedirection", &val) == ERROR_SUCCESS)
        return val != 0;

    return FALSE;
}

/***********************************************************************
 *          RegIsSrcAcceptingConnections (regapi.@)
 */
LONG WINAPI RegIsSrcAcceptingConnections(LPCWSTR source_name, PBOOL accepting, PBOOL policy_controlled)
{
    DWORD val = 0;
    LONG err;

    TRACE("(%s, %p, %p)\n", debugstr_w(source_name), accepting, policy_controlled);

    if (!accepting)
        return ERROR_INVALID_PARAMETER;

    *accepting = FALSE;
    if (policy_controlled)
        *policy_controlled = FALSE;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"fDenyTSConnections", &val) == ERROR_SUCCESS)
    {
        *accepting = (val == 0);
        if (policy_controlled)
            *policy_controlled = TRUE;
        return ERROR_SUCCESS;
    }

    if (source_name && source_name[0])
    {
        WCHAR path[256];
        if (lstrlenW(TS_REG_CONN_HANDLER) + 1 + lstrlenW(source_name) + 1 <= ARRAY_SIZE(path))
        {
            lstrcpyW(path, TS_REG_CONN_HANDLER);
            lstrcatW(path, L"\\");
            lstrcatW(path, source_name);
            err = regapi_query_dword_at(HKEY_LOCAL_MACHINE, path, L"fAcceptConnection", &val);
            if (err == ERROR_SUCCESS)
            {
                *accepting = (val != 0);
                return ERROR_SUCCESS;
            }
        }
    }

    err = regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fDenyTSConnections", &val);
    if (err == ERROR_SUCCESS)
    {
        *accepting = (val == 0);
        return ERROR_SUCCESS;
    }

    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegSetSrcAcceptConnections (regapi.@)
 */
BOOLEAN WINAPI RegSetSrcAcceptConnections(LPCWSTR source_name, BOOL accept)
{
    LONG err;

    TRACE("(%s, %d)\n", debugstr_w(source_name), accept);

    if (source_name && source_name[0])
    {
        WCHAR path[256];
        if (lstrlenW(TS_REG_CONN_HANDLER) + 1 + lstrlenW(source_name) + 1 <= ARRAY_SIZE(path))
        {
            lstrcpyW(path, TS_REG_CONN_HANDLER);
            lstrcatW(path, L"\\");
            lstrcatW(path, source_name);
            err = regapi_set_dword_at(HKEY_LOCAL_MACHINE, path, L"fAcceptConnection", accept ? 1 : 0);
            if (err == ERROR_SUCCESS)
                return TRUE;
        }
    }

    err = regapi_set_dword_at(HKEY_LOCAL_MACHINE, TS_REG_BASE, L"fDenyTSConnections", accept ? 0 : 1);
    return err == ERROR_SUCCESS;
}

/***********************************************************************
 *          RegGetMachinePolicyNew (regapi.@)
 */
void WINAPI RegGetMachinePolicyNew(PVOID policy)
{
    HKEY key = NULL;

    TRACE("(%p)\n", policy);

    if (!policy)
        return;

    memset(policy, 0, REGAPI_POLICY_MACHINE_SIZE);

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, 0, KEY_READ, &key) == ERROR_SUCCESS)
    {
        DWORD val = 0;
        DWORD *flags = (DWORD *)policy;

        if (regapi_query_dword(key, L"fDenyTSConnections", &val) == ERROR_SUCCESS && val)
            *flags |= 0x00000001;
        if (regapi_query_dword(key, L"fSingleSessionPerUser", &val) == ERROR_SUCCESS && val)
            *flags |= 0x00000002;
        if (regapi_query_dword(key, L"fEnableTimeZoneRedirection", &val) == ERROR_SUCCESS && val)
            *flags |= 0x00000004;
        RegCloseKey(key);
    }
}

/***********************************************************************
 *          RegGetMachinePolicy (regapi.@)
 */
void WINAPI RegGetMachinePolicy(PVOID policy)
{
    TRACE("(%p)\n", policy);
    RegGetMachinePolicyNew(policy);
}

/***********************************************************************
 *          RegGetMachinePolicyEx (regapi.@)
 */
void WINAPI RegGetMachinePolicyEx(BOOL read_fips, HKEY policy_root, PVOID policy)
{
    DWORD val = 0;

    TRACE("(%d, %p, %p)\n", read_fips, policy_root, policy);

    if (!policy)
        return;

    RegGetMachinePolicyNew(policy);

    if (read_fips)
    {
        if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_LSA_FIPS, L"Enabled", &val) == ERROR_SUCCESS && val)
            ((DWORD *)policy)[0] |= 0x00000040;
    }
}

/***********************************************************************
 *          RegGetUserPolicy (regapi.@)
 */
void WINAPI RegGetUserPolicy(LPCWSTR user_sid, PVOID user_policy, PVOID reserved)
{
    HKEY root = HKEY_CURRENT_USER;
    HKEY key = NULL;

    TRACE("(%s, %p, %p)\n", debugstr_w(user_sid), user_policy, reserved);

    if (!user_policy)
        return;

    memset(user_policy, 0, sizeof(DWORD) * 4);

    if (user_sid && user_sid[0])
    {
        if (RegOpenKeyExW(HKEY_USERS, user_sid, 0, KEY_READ, &root) != ERROR_SUCCESS)
            return;
    }

    if (RegOpenKeyExW(root, TS_REG_POLICIES, 0, KEY_READ, &key) == ERROR_SUCCESS)
        RegCloseKey(key);

    if (root != HKEY_CURRENT_USER)
        RegCloseKey(root);
}

/***********************************************************************
 *          RegMergeOnlyMachinePolicy (regapi.@)
 */
void WINAPI RegMergeOnlyMachinePolicy(PVOID machine_policy, PVOID dst_config, PVOID src_config)
{
    TRACE("(%p, %p, %p)\n", machine_policy, dst_config, src_config);

    if (!machine_policy || !dst_config)
        return;

    if (src_config && src_config != dst_config)
        memcpy(dst_config, src_config, REGAPI_USERCONFIGW_SIZE);
}

/***********************************************************************
 *          RegMergeMachineAndProtocolPolicy (regapi.@)
 */
void WINAPI RegMergeMachineAndProtocolPolicy(PVOID machine_policy, PVOID dst_config, PVOID src_config)
{
    TRACE("(%p, %p, %p)\n", machine_policy, dst_config, src_config);

    if (!machine_policy || !dst_config)
        return;

    RegMergeOnlyMachinePolicy(machine_policy, dst_config, src_config);
}

/***********************************************************************
 *          WaitForTSConnectionsPolicyChanges (regapi.@)
 */
LONG WINAPI WaitForTSConnectionsPolicyChanges(HANDLE stop_event, DWORD timeout_ms)
{
    HKEY ts_key = NULL, pol_key = NULL;
    HANDLE events[3];
    DWORD count = 0, wait_res;
    HANDLE ts_evt = NULL, pol_evt = NULL;
    LONG err = ERROR_SUCCESS;

    TRACE("(%p, %lu)\n", stop_event, timeout_ms);

    if (stop_event)
        events[count++] = stop_event;

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_BASE, 0, KEY_NOTIFY, &ts_key) == ERROR_SUCCESS)
    {
        ts_evt = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (ts_evt && RegNotifyChangeKeyValue(ts_key, FALSE, REG_NOTIFY_CHANGE_LAST_SET, ts_evt, TRUE) == ERROR_SUCCESS)
            events[count++] = ts_evt;
    }

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_POLICIES_ROOT, 0, KEY_NOTIFY, &pol_key) == ERROR_SUCCESS)
    {
        pol_evt = CreateEventW(NULL, TRUE, FALSE, NULL);
        if (pol_evt && RegNotifyChangeKeyValue(pol_key, TRUE, REG_NOTIFY_CHANGE_LAST_SET | REG_NOTIFY_CHANGE_NAME, pol_evt, TRUE) == ERROR_SUCCESS)
            events[count++] = pol_evt;
    }

    if (count > 0)
    {
        wait_res = WaitForMultipleObjects(count, events, FALSE, timeout_ms);
        if (wait_res == WAIT_TIMEOUT)
            err = ERROR_TIMEOUT;
        else if (wait_res == WAIT_FAILED)
            err = GetLastError();
        else
            err = ERROR_SUCCESS;
    }

    if (ts_evt) CloseHandle(ts_evt);
    if (pol_evt) CloseHandle(pol_evt);
    if (ts_key) RegCloseKey(ts_key);
    if (pol_key) RegCloseKey(pol_key);
    return err;
}
