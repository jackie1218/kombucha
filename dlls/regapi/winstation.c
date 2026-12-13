/*
 * Terminal Services Registry API (regapi.dll) - WinStation, Wd, Pd, Cd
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

/* Build subkey path "<base>\\<name>" safely */
static BOOL build_subkey_path(WCHAR *buf, DWORD buf_chars, LPCWSTR base, LPCWSTR name)
{
    DWORD len_base, len_name;

    if (!base || !name || !name[0])
        return FALSE;

    len_base = lstrlenW(base);
    len_name = lstrlenW(name);
    if (len_base + 1 + len_name + 1 > buf_chars)
        return FALSE;

    memcpy(buf, base, len_base * sizeof(WCHAR));
    buf[len_base] = '\\';
    memcpy(buf + len_base + 1, name, (len_name + 1) * sizeof(WCHAR));
    return TRUE;
}

static BOOL build_driver_subpath(WCHAR *buf, DWORD buf_chars, LPCWSTR wd_name,
                                 LPCWSTR subdir, LPCWSTR item_name)
{
    WCHAR mid[256];
    DWORD len_wd, len_sub;

    if (!wd_name || !wd_name[0] || !subdir)
        return FALSE;

    if (!build_subkey_path(mid, ARRAY_SIZE(mid), TS_REG_WDS, wd_name))
        return FALSE;

    len_wd = lstrlenW(mid);
    len_sub = lstrlenW(subdir);
    if (len_wd + 1 + len_sub + 1 > ARRAY_SIZE(mid))
        return FALSE;

    mid[len_wd] = '\\';
    memcpy(mid + len_wd + 1, subdir, (len_sub + 1) * sizeof(WCHAR));

    if (!item_name)
    {
        if (lstrlenW(mid) + 1 > buf_chars)
            return FALSE;
        lstrcpyW(buf, mid);
        return TRUE;
    }

    return build_subkey_path(buf, buf_chars, mid, item_name);
}

/* Generic fixed-width subkey enumerator (33 chars per name entry) */
static LONG enum_subkeys_w(HANDLE server, LPCWSTR base_path, PULONG index,
                           PULONG entries, LPWSTR out_names, PULONG byte_count)
{
    HKEY key = NULL;
    DWORD cur_idx, max_entries, count = 0;
    WCHAR name_buf[256];
    LONG err;

    if (!index || !entries || !byte_count)
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(regapi_root_key(server), base_path, 0, KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE, &key);
    if (err != ERROR_SUCCESS)
    {
        *entries = 0;
        *byte_count = 0;
        return err;
    }

    cur_idx = *index;
    max_entries = (*byte_count) / (REGAPI_NAME_BUF_LEN * sizeof(WCHAR));
    if (!out_names)
        max_entries = 0;

    while (TRUE)
    {
        DWORD name_len = ARRAY_SIZE(name_buf);

        err = RegEnumKeyExW(key, cur_idx, name_buf, &name_len, NULL, NULL, NULL, NULL);
        if (err == ERROR_NO_MORE_ITEMS)
        {
            err = (count > 0) ? ERROR_SUCCESS : ERROR_NO_MORE_ITEMS;
            break;
        }
        if (err != ERROR_SUCCESS)
            break;

        if (count >= max_entries)
        {
            err = ERROR_MORE_DATA;
            break;
        }

        if (name_len > REGAPI_NAME_LENGTH)
            name_len = REGAPI_NAME_LENGTH;

        memset(out_names + count * REGAPI_NAME_BUF_LEN, 0, REGAPI_NAME_BUF_LEN * sizeof(WCHAR));
        memcpy(out_names + count * REGAPI_NAME_BUF_LEN, name_buf, name_len * sizeof(WCHAR));
        count++;
        cur_idx++;
    }

    RegCloseKey(key);
    *index = cur_idx;
    *entries = count;
    *byte_count = count * REGAPI_NAME_BUF_LEN * sizeof(WCHAR);
    return err;
}

static LONG enum_subkeys_a(HANDLE server, LPCWSTR base_path, PULONG index,
                           PULONG entries, LPSTR out_names, PULONG byte_count)
{
    ULONG max_entries, w_bytes, w_entries = 0, i;
    LPWSTR w_buf = NULL;
    LONG err;

    if (!index || !entries || !byte_count)
        return ERROR_INVALID_PARAMETER;

    max_entries = (*byte_count) / REGAPI_NAME_BUF_LEN;
    w_bytes = max_entries * REGAPI_NAME_BUF_LEN * sizeof(WCHAR);
    if (out_names && w_bytes > 0)
    {
        w_buf = LocalAlloc(LPTR, w_bytes);
        if (!w_buf)
            return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = enum_subkeys_w(server, base_path, index, &w_entries, w_buf, &w_bytes);
    if ((err == ERROR_SUCCESS || err == ERROR_MORE_DATA) && out_names && w_buf)
    {
        for (i = 0; i < w_entries; i++)
        {
            memset(out_names + i * REGAPI_NAME_BUF_LEN, 0, REGAPI_NAME_BUF_LEN);
            WideCharToMultiByte(CP_ACP, 0, w_buf + i * REGAPI_NAME_BUF_LEN, -1,
                                out_names + i * REGAPI_NAME_BUF_LEN, REGAPI_NAME_BUF_LEN, NULL, NULL);
            out_names[i * REGAPI_NAME_BUF_LEN + REGAPI_NAME_LENGTH] = '\0';
        }
    }

    LocalFree(w_buf);
    *entries = w_entries;
    *byte_count = w_entries * REGAPI_NAME_BUF_LEN;
    return err;
}

/* Generic config create/query helpers */
static LONG create_config_key(HANDLE server, LPCWSTR path, BOOL create_new,
                              LPCVOID config, ULONG config_len, ULONG min_size)
{
    HKEY key = NULL;
    DWORD disp = 0;
    LONG err;

    if (!config || config_len < min_size)
        return ERROR_INSUFFICIENT_BUFFER;

    if (create_new)
    {
        err = RegCreateKeyExW(regapi_root_key(server), path, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, &disp);
        if (err == ERROR_SUCCESS && disp == REG_OPENED_EXISTING_KEY)
        {
            RegCloseKey(key);
            return ERROR_ALREADY_EXISTS;
        }
    }
    else
    {
        err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_ALL_ACCESS, &key);
    }

    if (err != ERROR_SUCCESS)
        return err;

    err = RegSetValueExW(key, L"ConfigData", 0, REG_BINARY, config, min_size);
    RegCloseKey(key);
    return err;
}

static LONG query_config_key(HANDLE server, LPCWSTR path, PVOID config,
                             ULONG config_len, ULONG min_size, PULONG ret_len)
{
    HKEY key = NULL;
    DWORD type = 0, size = min_size;
    LONG err;

    if (!config || config_len < min_size)
    {
        if (ret_len)
            *ret_len = min_size;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memset(config, 0, config_len);

    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, L"ConfigData", NULL, &type, config, &size);
    if (err == ERROR_FILE_NOT_FOUND)
        err = ERROR_SUCCESS;
    RegCloseKey(key);

    if (err == ERROR_SUCCESS && ret_len)
        *ret_len = min_size;
    return err;
}

static LONG delete_subkey_w(HANDLE server, LPCWSTR base_path, LPCWSTR name)
{
    HKEY base_key = NULL;
    LONG err;

    if (!name || !name[0])
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(regapi_root_key(server), base_path, 0, DELETE | KEY_ENUMERATE_SUB_KEYS | KEY_QUERY_VALUE, &base_key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegDeleteTreeW(base_key, name);
    if (err == ERROR_SUCCESS)
        err = RegDeleteKeyExW(base_key, name, 0, 0);
    if (err == ERROR_FILE_NOT_FOUND)
        err = ERROR_SUCCESS;

    RegCloseKey(base_key);
    return err;
}

/***********************************************************************
 *          WinStation CRUD & Enumeration
 */
LONG WINAPI RegWinStationCreateW(HANDLE server, LPCWSTR name, BOOL create_new,
                                 PVOID config, ULONG config_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %d, %p, %lu)\n", server, debugstr_w(name), create_new, config, config_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    return create_config_key(server, path, create_new, config, config_len, REGAPI_WINSTATIONCONFIGW_SIZE);
}

LONG WINAPI RegWinStationCreateA(HANDLE server, LPCSTR name, BOOL create_new,
                                 PVOID config, ULONG config_len)
{
    WCHAR *name_w;
    BYTE *w_cfg;
    LONG err;

    TRACE("(%p, %s, %d, %p, %lu)\n", server, debugstr_a(name), create_new, config, config_len);

    if (!config || config_len < REGAPI_WINSTATIONCONFIGA_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    name_w = regapi_ansi_to_wide(name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    w_cfg = LocalAlloc(LPTR, REGAPI_WINSTATIONCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(name_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    memcpy(w_cfg, config, REGAPI_WINSTATIONCONFIGA_SIZE);
    err = RegWinStationCreateW(server, name_w, create_new, w_cfg, REGAPI_WINSTATIONCONFIGW_SIZE);
    LocalFree(w_cfg);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWinStationDeleteW(HANDLE server, LPCWSTR name)
{
    TRACE("(%p, %s)\n", server, debugstr_w(name));
    return delete_subkey_w(server, TS_REG_WINSTATIONS, name);
}

LONG WINAPI RegWinStationDeleteA(HANDLE server, LPCSTR name)
{
    WCHAR *name_w;
    LONG err;

    TRACE("(%p, %s)\n", server, debugstr_a(name));

    name_w = regapi_ansi_to_wide(name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    err = RegWinStationDeleteW(server, name_w);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWinStationEnumerateW(HANDLE server, PULONG index, PULONG entries,
                                    PVOID names, PULONG byte_count)
{
    TRACE("(%p, %p, %p, %p, %p)\n", server, index, entries, names, byte_count);
    return enum_subkeys_w(server, TS_REG_WINSTATIONS, index, entries, names, byte_count);
}

LONG WINAPI RegWinStationEnumerateA(HANDLE server, PULONG index, PULONG entries,
                                    PVOID names, PULONG byte_count)
{
    TRACE("(%p, %p, %p, %p, %p)\n", server, index, entries, names, byte_count);
    return enum_subkeys_a(server, TS_REG_WINSTATIONS, index, entries, names, byte_count);
}

LONG WINAPI RegWinStationQueryW(HANDLE server, LPCWSTR name, PVOID config,
                                ULONG config_len, PULONG ret_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_w(name), config, config_len, ret_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    return query_config_key(server, path, config, config_len, REGAPI_WINSTATIONCONFIGW_SIZE, ret_len);
}

LONG WINAPI RegWinStationQueryA(HANDLE server, LPCSTR name, PVOID config,
                                ULONG config_len, PULONG ret_len)
{
    WCHAR *name_w;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_a(name), config, config_len, ret_len);

    if (!config || config_len < REGAPI_WINSTATIONCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    name_w = regapi_ansi_to_wide(name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    w_cfg = LocalAlloc(LPTR, REGAPI_WINSTATIONCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(name_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegWinStationQueryW(server, name_w, w_cfg, REGAPI_WINSTATIONCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(config, w_cfg, REGAPI_WINSTATIONCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWinStationQueryExNew(HANDLE server, PVOID machine_policy, LPCWSTR name,
                                    PVOID config, ULONG config_len, PULONG ret_len,
                                    BOOLEAN merge_policy)
{
    LONG err;

    TRACE("(%p, %p, %s, %p, %lu, %p, %u)\n", server, machine_policy, debugstr_w(name),
          config, config_len, ret_len, merge_policy);

    if (!config || config_len < REGAPI_WINSTATIONCONFIGW_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGW_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    err = RegWinStationQueryW(server, name, config, config_len, ret_len);
    if (err == ERROR_SUCCESS && merge_policy && machine_policy)
        RegMergeMachineAndProtocolPolicy(machine_policy, config, NULL);
    return err;
}

LONG WINAPI RegWinStationQueryEx(HANDLE server, PVOID user_policy, LPCWSTR name,
                                 PVOID config, ULONG config_len, PULONG ret_len,
                                 BOOLEAN merge_policy)
{
    BYTE *policy;
    LONG err;

    TRACE("(%p, %p, %s, %p, %lu, %p, %u)\n", server, user_policy, debugstr_w(name),
          config, config_len, ret_len, merge_policy);

    policy = LocalAlloc(LPTR, REGAPI_POLICY_MACHINE_SIZE);
    if (!policy)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (merge_policy)
        RegGetMachinePolicyNew(policy);

    err = RegWinStationQueryExNew(server, policy, name, config, config_len, ret_len, merge_policy);
    LocalFree(policy);
    return err;
}

LONG WINAPI RegWinStationQueryExW(LPCWSTR name, PVOID config, ULONG config_len)
{
    ULONG ret_len = 0;

    TRACE("(%s, %p, %lu)\n", debugstr_w(name), config, config_len);

    if (!name || !config)
        return ERROR_INVALID_PARAMETER;
    if (config_len < REGAPI_WINSTATIONCONFIGW_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    return RegWinStationQueryW(NULL, name, config, config_len, &ret_len);
}

/***********************************************************************
 *          WinStation Values & Extended Settings
 */
LONG WINAPI RegWinStationQueryNumValueW(HANDLE server, LPCWSTR name, LPCWSTR value_name, PULONG value)
{
    WCHAR path[256];
    DWORD val = 0;
    LONG err;

    TRACE("(%p, %s, %s, %p)\n", server, debugstr_w(name), debugstr_w(value_name), value);

    if (!value || !value_name)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = regapi_query_dword_at(regapi_root_key(server), path, value_name, &val);
    if (err == ERROR_SUCCESS)
        *value = val;
    return err;
}

LONG WINAPI RegWinStationSetNumValueW(HANDLE server, LPCWSTR name, LPCWSTR value_name, ULONG value)
{
    WCHAR path[256];

    TRACE("(%p, %s, %s, %lu)\n", server, debugstr_w(name), debugstr_w(value_name), value);

    if (!value_name)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    return regapi_set_dword_at(regapi_root_key(server), path, value_name, value);
}

LONG WINAPI RegWinStationQueryValueW(HANDLE server, LPCWSTR name, LPCWSTR value_name,
                                     PVOID value_data, ULONG value_len, PULONG ret_len)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD size = value_len;
    LONG err;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", server, debugstr_w(name),
          debugstr_w(value_name), value_data, value_len, ret_len);

    if (!value_name)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, value_name, NULL, NULL, value_data, &size);
    RegCloseKey(key);

    if (ret_len)
        *ret_len = size;
    return err;
}

LONG WINAPI RegWinStationQueryExtendedSettingsW(HANDLE server, LPCWSTR name,
                                                PVOID settings, ULONG settings_len)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD type = 0, size = settings_len;
    LONG err;

    TRACE("(%p, %s, %p, %lu)\n", server, debugstr_w(name), settings, settings_len);

    if (!settings || !settings_len)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    memset(settings, 0, settings_len);
    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, L"ExtendedSettings", NULL, &type, settings, &size);
    if (err == ERROR_FILE_NOT_FOUND)
        err = ERROR_SUCCESS;
    RegCloseKey(key);
    return err;
}

LONG WINAPI RegWinStationSetExtendedSettingsW(HANDLE server, LPCWSTR name,
                                              PVOID settings, ULONG settings_len)
{
    WCHAR path[256];
    HKEY key = NULL;
    LONG err;

    TRACE("(%p, %s, %p, %lu)\n", server, debugstr_w(name), settings, settings_len);

    if (!settings || !settings_len)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_WRITE, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegSetValueExW(key, L"ExtendedSettings", 0, REG_BINARY, settings, settings_len);
    RegCloseKey(key);
    return err;
}

/***********************************************************************
 *          WinStation Security
 */
LONG WINAPI RegWinStationAccessCheck(HANDLE server, ACCESS_MASK access_mask)
{
    HKEY key = NULL;
    LONG err;

    TRACE("(%p, %#lx)\n", server, (unsigned long)access_mask);

    err = RegOpenKeyExW(regapi_root_key(server), TS_REG_WINSTATIONS, 0, access_mask, &key);
    if (err == ERROR_SUCCESS)
        RegCloseKey(key);
    return err;
}

static LONG query_sd_value(HANDLE server, LPCWSTR path, LPCWSTR value_name,
                           PSECURITY_DESCRIPTOR sd, ULONG sd_len, PULONG ret_len)
{
    HKEY key = NULL;
    DWORD type = 0, size = sd_len;
    LONG err;

    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, value_name, NULL, &type, (BYTE *)sd, &size);
    RegCloseKey(key);

    if (ret_len)
        *ret_len = size;
    if (err == ERROR_MORE_DATA)
        return ERROR_INSUFFICIENT_BUFFER;
    return err;
}

static LONG set_sd_value(HANDLE server, LPCWSTR path, LPCWSTR value_name,
                         PSECURITY_DESCRIPTOR sd)
{
    HKEY key = NULL;
    DWORD self_rel_len = 0;
    PSECURITY_DESCRIPTOR self_rel = NULL;
    LONG err;

    if (!sd || !IsValidSecurityDescriptor(sd))
        return ERROR_INVALID_SECURITY_DESCR;

    MakeSelfRelativeSD(sd, NULL, &self_rel_len);
    if (!self_rel_len)
        self_rel_len = GetSecurityDescriptorLength(sd);

    self_rel = LocalAlloc(LMEM_FIXED, self_rel_len);
    if (!self_rel)
        return ERROR_NOT_ENOUGH_MEMORY;

    if (!MakeSelfRelativeSD(sd, self_rel, &self_rel_len))
    {
        /* Already self-relative or copy directly */
        self_rel_len = GetSecurityDescriptorLength(sd);
        memcpy(self_rel, sd, self_rel_len);
    }

    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_WRITE, &key);
    if (err == ERROR_SUCCESS)
    {
        err = RegSetValueExW(key, value_name, 0, REG_BINARY, (const BYTE *)self_rel, self_rel_len);
        RegCloseKey(key);
    }

    LocalFree(self_rel);
    return err;
}

LONG WINAPI RegWinStationQueryDefaultSecurity(HANDLE server, PSECURITY_DESCRIPTOR sd,
                                              ULONG sd_len, PULONG ret_len)
{
    TRACE("(%p, %p, %lu, %p)\n", server, sd, sd_len, ret_len);
    return query_sd_value(server, TS_REG_WINSTATIONS, L"DefaultSecurity", sd, sd_len, ret_len);
}

LONG WINAPI RegWinStationSetDefaultSecurity(HANDLE server, PSECURITY_DESCRIPTOR sd)
{
    TRACE("(%p, %p)\n", server, sd);
    return set_sd_value(server, TS_REG_WINSTATIONS, L"DefaultSecurity", sd);
}

LONG WINAPI RegWinStationQuerySecurityW(HANDLE server, LPCWSTR name, PSECURITY_DESCRIPTOR sd,
                                        ULONG sd_len, PULONG ret_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_w(name), sd, sd_len, ret_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    return query_sd_value(server, path, L"Security", sd, sd_len, ret_len);
}

LONG WINAPI RegWinStationQuerySecurityA(HANDLE server, LPCSTR name, PSECURITY_DESCRIPTOR sd,
                                        ULONG sd_len, PULONG ret_len)
{
    WCHAR *name_w;
    LONG err;

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_a(name), sd, sd_len, ret_len);

    name_w = regapi_ansi_to_wide(name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    err = RegWinStationQuerySecurityW(server, name_w, sd, sd_len, ret_len);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWinStationSetSecurityW(HANDLE server, LPCWSTR name, PSECURITY_DESCRIPTOR sd,
                                      ULONG sd_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %p, %lu)\n", server, debugstr_w(name), sd, sd_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    return set_sd_value(server, path, L"Security", sd);
}

LONG WINAPI RegWinStationSetSecurityA(HANDLE server, LPCSTR name, PSECURITY_DESCRIPTOR sd,
                                      ULONG sd_len)
{
    WCHAR *name_w;
    LONG err;

    TRACE("(%p, %s, %p, %lu)\n", server, debugstr_a(name), sd, sd_len);

    name_w = regapi_ansi_to_wide(name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    err = RegWinStationSetSecurityW(server, name_w, sd, sd_len);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWinstationQuerySecurityConfig_Machine(LPCWSTR name, PVOID config)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD *out = (DWORD *)config;
    DWORD val = 0;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(name), config);

    if (!config || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    if (regapi_query_dword(key, L"SecurityLayer", &val) == ERROR_SUCCESS)
        out[0] = val;
    if (regapi_query_dword(key, L"UserAuthentication", &val) == ERROR_SUCCESS)
        out[1] = val;
    RegCloseKey(key);
    return ERROR_SUCCESS;
}

LONG WINAPI RegWinstationQuerySecurityConfig_Merged(LPCWSTR name, PVOID config)
{
    DWORD val = 0;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(name), config);

    err = RegWinstationQuerySecurityConfig_Machine(name, config);
    if (err != ERROR_SUCCESS)
        return err;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"SecurityLayer", &val) == ERROR_SUCCESS)
        ((DWORD *)config)[0] = val;
    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, TS_REG_POLICIES, L"UserAuthentication", &val) == ERROR_SUCCESS)
        ((DWORD *)config)[1] = val;
    return ERROR_SUCCESS;
}

LONG WINAPI RegWinstationSetSecurityConfig(LPCWSTR name, PVOID config)
{
    WCHAR path[256];
    HKEY key = NULL;
    const DWORD *in = (const DWORD *)config;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(name), config);

    if (!config || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_WRITE, &key);
    if (err != ERROR_SUCCESS)
        return err;

    RegSetValueExW(key, L"SecurityLayer", 0, REG_DWORD, (const BYTE *)&in[0], sizeof(DWORD));
    RegSetValueExW(key, L"UserAuthentication", 0, REG_DWORD, (const BYTE *)&in[1], sizeof(DWORD));
    RegCloseKey(key);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          Console Shadow & Connection / Session / Monitor / Listener
 */
LONG WINAPI RegConsoleShadowQueryW(HANDLE server, LPCWSTR winstation_name, LPCWSTR domain,
                                   PVOID config, ULONG config_len, PULONG ret_len)
{
    TRACE("(%p, %s, %s, %p, %lu, %p)\n", server, debugstr_w(winstation_name),
          debugstr_w(domain), config, config_len, ret_len);

    if (!config || config_len < REGAPI_WINSTATIONCONFIGW_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGW_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    return RegWinStationQueryW(server, winstation_name ? winstation_name : L"Console",
                               config, config_len, ret_len);
}

LONG WINAPI RegConsoleShadowQueryA(HANDLE server, LPCSTR winstation_name, LPCSTR domain,
                                   PVOID config, ULONG config_len, PULONG ret_len)
{
    WCHAR *ws_w = NULL, *dom_w = NULL;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", server, debugstr_a(winstation_name),
          debugstr_a(domain), config, config_len, ret_len);

    if (!config || config_len < REGAPI_WINSTATIONCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    if (winstation_name)
        ws_w = regapi_ansi_to_wide(winstation_name);
    if (domain)
        dom_w = regapi_ansi_to_wide(domain);

    w_cfg = LocalAlloc(LPTR, REGAPI_WINSTATIONCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(ws_w);
        LocalFree(dom_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegConsoleShadowQueryW(server, ws_w, dom_w, w_cfg, REGAPI_WINSTATIONCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(config, w_cfg, REGAPI_WINSTATIONCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_WINSTATIONCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(ws_w);
    LocalFree(dom_w);
    return err;
}

LONG WINAPI RegCreateMonitorConfigW(HANDLE server, LPCWSTR name, PVOID monitor_config)
{
    WCHAR path[256];
    HKEY key = NULL;
    const DWORD *cfg = (const DWORD *)monitor_config;
    LONG err;

    TRACE("(%p, %s, %p)\n", server, debugstr_w(name), monitor_config);

    if (!monitor_config || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegCreateKeyExW(regapi_root_key(server), path, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL);
    if (err != ERROR_SUCCESS)
        return err;

    RegSetValueExW(key, L"MaxMonitors", 0, REG_DWORD, (const BYTE *)&cfg[0], sizeof(DWORD));
    RegSetValueExW(key, L"MaxXResolution", 0, REG_DWORD, (const BYTE *)&cfg[1], sizeof(DWORD));
    RegSetValueExW(key, L"MaxYResolution", 0, REG_DWORD, (const BYTE *)&cfg[2], sizeof(DWORD));
    RegCloseKey(key);
    return ERROR_SUCCESS;
}

LONG WINAPI RegCreateUserConfigW(HANDLE server, LPCWSTR name, PVOID user_config)
{
    WCHAR path[256];
    HKEY key = NULL;
    LONG err;

    TRACE("(%p, %s, %p)\n", server, debugstr_w(name), user_config);

    if (!user_config || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegCreateKeyExW(regapi_root_key(server), path, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegSetValueExW(key, L"UserConfig", 0, REG_BINARY, user_config, REGAPI_USERCONFIGW_SIZE);
    RegCloseKey(key);
    return err;
}

LONG WINAPI RegQueryConnectionSettings(HANDLE server, LPCWSTR name, PVOID settings,
                                       ULONG settings_len, PULONG ret_len)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD size = settings_len;
    LONG err;

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_w(name), settings, settings_len, ret_len);

    if (!settings || !settings_len)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    memset(settings, 0, settings_len);
    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, L"ConnectionSettings", NULL, NULL, settings, &size);
    if (err == ERROR_FILE_NOT_FOUND)
    {
        size = settings_len;
        err = ERROR_SUCCESS;
    }
    RegCloseKey(key);

    if (ret_len)
        *ret_len = size;
    return err;
}

LONG WINAPI RegQuerySessionSettings(HANDLE server, LPCWSTR name, PVOID settings, ULONG settings_len)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD size = settings_len;
    LONG err;

    TRACE("(%p, %s, %p, %lu)\n", server, debugstr_w(name), settings, settings_len);

    if (!settings || !settings_len)
        return ERROR_INVALID_PARAMETER;
    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    memset(settings, 0, settings_len);
    err = RegOpenKeyExW(regapi_root_key(server), path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    err = RegQueryValueExW(key, L"SessionSettings", NULL, NULL, settings, &size);
    if (err == ERROR_FILE_NOT_FOUND)
        err = ERROR_SUCCESS;
    RegCloseKey(key);
    return err;
}

LONG WINAPI RegQueryMonitorSettings(LPCWSTR name, PVOID monitor_config)
{
    WCHAR path[256];
    HKEY key = NULL;
    DWORD *cfg = (DWORD *)monitor_config;
    DWORD val = 0;
    LONG err;

    TRACE("(%s, %p)\n", debugstr_w(name), monitor_config);

    if (!monitor_config || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return ERROR_INVALID_PARAMETER;

    err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);
    if (err != ERROR_SUCCESS)
        return err;

    cfg[0] = (regapi_query_dword(key, L"MaxMonitors", &val) == ERROR_SUCCESS) ? val : 0;
    cfg[1] = (regapi_query_dword(key, L"MaxXResolution", &val) == ERROR_SUCCESS) ? val : 0;
    cfg[2] = (regapi_query_dword(key, L"MaxYResolution", &val) == ERROR_SUCCESS) ? val : 0;
    RegCloseKey(key);
    return ERROR_SUCCESS;
}

BOOLEAN WINAPI RegQueryListenerStart(LPCWSTR name, PBOOL start_listener)
{
    WCHAR path[256];
    DWORD val = 0;

    TRACE("(%s, %p)\n", debugstr_w(name), start_listener);

    if (!start_listener)
        return FALSE;

    *start_listener = FALSE;
    if (!name || !build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WINSTATIONS, name))
        return FALSE;

    if (regapi_query_dword_at(HKEY_LOCAL_MACHINE, path, L"fEnableWinStation", &val) == ERROR_SUCCESS)
    {
        *start_listener = (val != 0);
        return TRUE;
    }
    return FALSE;
}

/***********************************************************************
 *          WinStation Driver (Wd) CRUD & Enumeration
 */
LONG WINAPI RegWdCreateW(HANDLE server, LPCWSTR wd_name, BOOL create_new,
                         PVOID config, ULONG config_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %d, %p, %lu)\n", server, debugstr_w(wd_name), create_new, config, config_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WDS, wd_name))
        return ERROR_INVALID_PARAMETER;

    return create_config_key(server, path, create_new, config, config_len, REGAPI_WDCONFIGW_SIZE);
}

LONG WINAPI RegWdCreateA(HANDLE server, LPCSTR wd_name, BOOL create_new,
                         PVOID config, ULONG config_len)
{
    WCHAR *name_w;
    BYTE *w_cfg;
    LONG err;

    TRACE("(%p, %s, %d, %p, %lu)\n", server, debugstr_a(wd_name), create_new, config, config_len);

    if (!config || config_len < REGAPI_WDCONFIGA_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    name_w = regapi_ansi_to_wide(wd_name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    w_cfg = LocalAlloc(LPTR, REGAPI_WDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(name_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    memcpy(w_cfg, config, REGAPI_WDCONFIGA_SIZE);
    err = RegWdCreateW(server, name_w, create_new, w_cfg, REGAPI_WDCONFIGW_SIZE);
    LocalFree(w_cfg);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWdDeleteW(HANDLE server, LPCWSTR wd_name)
{
    TRACE("(%p, %s)\n", server, debugstr_w(wd_name));
    return delete_subkey_w(server, TS_REG_WDS, wd_name);
}

LONG WINAPI RegWdDeleteA(HANDLE server, LPCSTR wd_name)
{
    WCHAR *name_w;
    LONG err;

    TRACE("(%p, %s)\n", server, debugstr_a(wd_name));

    name_w = regapi_ansi_to_wide(wd_name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    err = RegWdDeleteW(server, name_w);
    LocalFree(name_w);
    return err;
}

LONG WINAPI RegWdEnumerateW(HANDLE server, PULONG index, PULONG entries,
                            PVOID names, PULONG byte_count)
{
    TRACE("(%p, %p, %p, %p, %p)\n", server, index, entries, names, byte_count);
    return enum_subkeys_w(server, TS_REG_WDS, index, entries, names, byte_count);
}

LONG WINAPI RegWdEnumerateA(HANDLE server, PULONG index, PULONG entries,
                            PVOID names, PULONG byte_count)
{
    TRACE("(%p, %p, %p, %p, %p)\n", server, index, entries, names, byte_count);
    return enum_subkeys_a(server, TS_REG_WDS, index, entries, names, byte_count);
}

LONG WINAPI RegWdQueryW(HANDLE server, LPCWSTR wd_name, PVOID config,
                        ULONG config_len, PULONG ret_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_w(wd_name), config, config_len, ret_len);

    if (!build_subkey_path(path, ARRAY_SIZE(path), TS_REG_WDS, wd_name))
        return ERROR_INVALID_PARAMETER;

    return query_config_key(server, path, config, config_len, REGAPI_WDCONFIGW_SIZE, ret_len);
}

LONG WINAPI RegWdQueryA(HANDLE server, LPCSTR wd_name, PVOID config,
                        ULONG config_len, PULONG ret_len)
{
    WCHAR *name_w;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%p, %s, %p, %lu, %p)\n", server, debugstr_a(wd_name), config, config_len, ret_len);

    if (!config || config_len < REGAPI_WDCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_WDCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    name_w = regapi_ansi_to_wide(wd_name);
    if (!name_w)
        return ERROR_INVALID_PARAMETER;

    w_cfg = LocalAlloc(LPTR, REGAPI_WDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(name_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegWdQueryW(server, name_w, w_cfg, REGAPI_WDCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(config, w_cfg, REGAPI_WDCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_WDCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(name_w);
    return err;
}

/***********************************************************************
 *          Protocol Driver (Pd) CRUD & Enumeration
 */
LONG WINAPI RegPdCreateW(HANDLE server, LPCWSTR wd_name, BOOLEAN is_cd, LPCWSTR pd_name,
                         BOOL create_new, PVOID config, ULONG config_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %u, %s, %d, %p, %lu)\n", server, debugstr_w(wd_name), is_cd,
          debugstr_w(pd_name), create_new, config, config_len);

    if (!build_driver_subpath(path, ARRAY_SIZE(path), wd_name, is_cd ? L"Cds" : L"Pds", pd_name))
        return ERROR_INVALID_PARAMETER;

    return create_config_key(server, path, create_new, config, config_len, REGAPI_PDCONFIGW_SIZE);
}

LONG WINAPI RegPdCreateA(HANDLE server, LPCSTR wd_name, BOOLEAN is_cd, LPCSTR pd_name,
                         BOOL create_new, PVOID config, ULONG config_len)
{
    WCHAR *wd_w, *pd_w;
    BYTE *w_cfg;
    LONG err;

    TRACE("(%p, %s, %u, %s, %d, %p, %lu)\n", server, debugstr_a(wd_name), is_cd,
          debugstr_a(pd_name), create_new, config, config_len);

    if (!config || config_len < REGAPI_PDCONFIGA_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    wd_w = regapi_ansi_to_wide(wd_name);
    pd_w = regapi_ansi_to_wide(pd_name);
    if (!wd_w || !pd_w)
    {
        LocalFree(wd_w);
        LocalFree(pd_w);
        return ERROR_INVALID_PARAMETER;
    }

    w_cfg = LocalAlloc(LPTR, REGAPI_PDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(wd_w);
        LocalFree(pd_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    memcpy(w_cfg, config, REGAPI_PDCONFIGA_SIZE);
    err = RegPdCreateW(server, wd_w, is_cd, pd_w, create_new, w_cfg, REGAPI_PDCONFIGW_SIZE);
    LocalFree(w_cfg);
    LocalFree(wd_w);
    LocalFree(pd_w);
    return err;
}

LONG WINAPI RegPdDeleteW(HANDLE server, LPCWSTR wd_name, BOOLEAN is_cd, LPCWSTR pd_name)
{
    WCHAR base[256];

    TRACE("(%p, %s, %u, %s)\n", server, debugstr_w(wd_name), is_cd, debugstr_w(pd_name));

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_name, is_cd ? L"Cds" : L"Pds", NULL))
        return ERROR_INVALID_PARAMETER;

    return delete_subkey_w(server, base, pd_name);
}

LONG WINAPI RegPdDeleteA(HANDLE server, LPCSTR wd_name, BOOLEAN is_cd, LPCSTR pd_name)
{
    WCHAR *wd_w, *pd_w;
    LONG err;

    TRACE("(%p, %s, %u, %s)\n", server, debugstr_a(wd_name), is_cd, debugstr_a(pd_name));

    wd_w = regapi_ansi_to_wide(wd_name);
    pd_w = regapi_ansi_to_wide(pd_name);
    if (!wd_w || !pd_w)
    {
        LocalFree(wd_w);
        LocalFree(pd_w);
        return ERROR_INVALID_PARAMETER;
    }

    err = RegPdDeleteW(server, wd_w, is_cd, pd_w);
    LocalFree(wd_w);
    LocalFree(pd_w);
    return err;
}

LONG WINAPI RegPdEnumerateW(HANDLE server, LPCWSTR wd_name, BOOLEAN is_cd,
                            PULONG index, PULONG entries, PVOID names, PULONG byte_count)
{
    WCHAR base[256];

    TRACE("(%p, %s, %u, %p, %p, %p, %p)\n", server, debugstr_w(wd_name), is_cd,
          index, entries, names, byte_count);

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_name, is_cd ? L"Cds" : L"Pds", NULL))
        return ERROR_INVALID_PARAMETER;

    return enum_subkeys_w(server, base, index, entries, names, byte_count);
}

LONG WINAPI RegPdEnumerateA(HANDLE server, LPCSTR wd_name, BOOLEAN is_cd,
                            PULONG index, PULONG entries, PVOID names, PULONG byte_count)
{
    WCHAR *wd_w;
    WCHAR base[256];
    LONG err;

    TRACE("(%p, %s, %u, %p, %p, %p, %p)\n", server, debugstr_a(wd_name), is_cd,
          index, entries, names, byte_count);

    wd_w = regapi_ansi_to_wide(wd_name);
    if (!wd_w)
        return ERROR_INVALID_PARAMETER;

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_w, is_cd ? L"Cds" : L"Pds", NULL))
    {
        LocalFree(wd_w);
        return ERROR_INVALID_PARAMETER;
    }

    err = enum_subkeys_a(server, base, index, entries, names, byte_count);
    LocalFree(wd_w);
    return err;
}

LONG WINAPI RegPdQueryW(HANDLE server, LPCWSTR wd_name, BOOLEAN is_cd, LPCWSTR pd_name,
                        PVOID config, ULONG config_len, PULONG ret_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %u, %s, %p, %lu, %p)\n", server, debugstr_w(wd_name), is_cd,
          debugstr_w(pd_name), config, config_len, ret_len);

    if (!build_driver_subpath(path, ARRAY_SIZE(path), wd_name, is_cd ? L"Cds" : L"Pds", pd_name))
        return ERROR_INVALID_PARAMETER;

    return query_config_key(server, path, config, config_len, REGAPI_PDCONFIGW_SIZE, ret_len);
}

LONG WINAPI RegPdQueryA(HANDLE server, LPCSTR wd_name, BOOLEAN is_cd, LPCSTR pd_name,
                        PVOID config, ULONG config_len, PULONG ret_len)
{
    WCHAR *wd_w, *pd_w;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%p, %s, %u, %s, %p, %lu, %p)\n", server, debugstr_a(wd_name), is_cd,
          debugstr_a(pd_name), config, config_len, ret_len);

    if (!config || config_len < REGAPI_PDCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_PDCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    wd_w = regapi_ansi_to_wide(wd_name);
    pd_w = regapi_ansi_to_wide(pd_name);
    if (!wd_w || !pd_w)
    {
        LocalFree(wd_w);
        LocalFree(pd_w);
        return ERROR_INVALID_PARAMETER;
    }

    w_cfg = LocalAlloc(LPTR, REGAPI_PDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(wd_w);
        LocalFree(pd_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegPdQueryW(server, wd_w, is_cd, pd_w, w_cfg, REGAPI_PDCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(config, w_cfg, REGAPI_PDCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_PDCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(wd_w);
    LocalFree(pd_w);
    return err;
}

/***********************************************************************
 *          Connection Driver (Cd) CRUD & Enumeration
 */
LONG WINAPI RegCdCreateW(HANDLE server, LPCWSTR wd_name, BOOL create_new, LPCWSTR cd_name,
                         PVOID config, ULONG config_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %d, %s, %p, %lu)\n", server, debugstr_w(wd_name), create_new,
          debugstr_w(cd_name), config, config_len);

    if (!build_driver_subpath(path, ARRAY_SIZE(path), wd_name, L"Cds", cd_name))
        return ERROR_INVALID_PARAMETER;

    return create_config_key(server, path, create_new, config, config_len, REGAPI_CDCONFIGW_SIZE);
}

LONG WINAPI RegCdCreateA(HANDLE server, LPCSTR wd_name, BOOL create_new, LPCSTR cd_name,
                         PVOID config, ULONG config_len)
{
    WCHAR *wd_w, *cd_w;
    BYTE *w_cfg;
    LONG err;

    TRACE("(%p, %s, %d, %s, %p, %lu)\n", server, debugstr_a(wd_name), create_new,
          debugstr_a(cd_name), config, config_len);

    if (!config || config_len < REGAPI_CDCONFIGA_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    wd_w = regapi_ansi_to_wide(wd_name);
    cd_w = regapi_ansi_to_wide(cd_name);
    if (!wd_w || !cd_w)
    {
        LocalFree(wd_w);
        LocalFree(cd_w);
        return ERROR_INVALID_PARAMETER;
    }

    w_cfg = LocalAlloc(LPTR, REGAPI_CDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(wd_w);
        LocalFree(cd_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    memcpy(w_cfg, config, REGAPI_CDCONFIGA_SIZE);
    err = RegCdCreateW(server, wd_w, create_new, cd_w, w_cfg, REGAPI_CDCONFIGW_SIZE);
    LocalFree(w_cfg);
    LocalFree(wd_w);
    LocalFree(cd_w);
    return err;
}

LONG WINAPI RegCdDeleteW(HANDLE server, LPCWSTR wd_name, LPCWSTR cd_name)
{
    WCHAR base[256];

    TRACE("(%p, %s, %s)\n", server, debugstr_w(wd_name), debugstr_w(cd_name));

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_name, L"Cds", NULL))
        return ERROR_INVALID_PARAMETER;

    return delete_subkey_w(server, base, cd_name);
}

LONG WINAPI RegCdDeleteA(HANDLE server, LPCSTR wd_name, LPCSTR cd_name)
{
    WCHAR *wd_w, *cd_w;
    LONG err;

    TRACE("(%p, %s, %s)\n", server, debugstr_a(wd_name), debugstr_a(cd_name));

    wd_w = regapi_ansi_to_wide(wd_name);
    cd_w = regapi_ansi_to_wide(cd_name);
    if (!wd_w || !cd_w)
    {
        LocalFree(wd_w);
        LocalFree(cd_w);
        return ERROR_INVALID_PARAMETER;
    }

    err = RegCdDeleteW(server, wd_w, cd_w);
    LocalFree(wd_w);
    LocalFree(cd_w);
    return err;
}

LONG WINAPI RegCdEnumerateW(HANDLE server, LPCWSTR wd_name, PULONG index,
                            PULONG entries, PVOID names, PULONG byte_count)
{
    WCHAR base[256];

    TRACE("(%p, %s, %p, %p, %p, %p)\n", server, debugstr_w(wd_name),
          index, entries, names, byte_count);

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_name, L"Cds", NULL))
        return ERROR_INVALID_PARAMETER;

    return enum_subkeys_w(server, base, index, entries, names, byte_count);
}

LONG WINAPI RegCdEnumerateA(HANDLE server, LPCSTR wd_name, PULONG index,
                            PULONG entries, PVOID names, PULONG byte_count)
{
    WCHAR *wd_w;
    WCHAR base[256];
    LONG err;

    TRACE("(%p, %s, %p, %p, %p, %p)\n", server, debugstr_a(wd_name),
          index, entries, names, byte_count);

    wd_w = regapi_ansi_to_wide(wd_name);
    if (!wd_w)
        return ERROR_INVALID_PARAMETER;

    if (!build_driver_subpath(base, ARRAY_SIZE(base), wd_w, L"Cds", NULL))
    {
        LocalFree(wd_w);
        return ERROR_INVALID_PARAMETER;
    }

    err = enum_subkeys_a(server, base, index, entries, names, byte_count);
    LocalFree(wd_w);
    return err;
}

LONG WINAPI RegCdQueryW(HANDLE server, LPCWSTR wd_name, LPCWSTR cd_name,
                        PVOID config, ULONG config_len, PULONG ret_len)
{
    WCHAR path[256];

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", server, debugstr_w(wd_name),
          debugstr_w(cd_name), config, config_len, ret_len);

    if (!build_driver_subpath(path, ARRAY_SIZE(path), wd_name, L"Cds", cd_name))
        return ERROR_INVALID_PARAMETER;

    return query_config_key(server, path, config, config_len, REGAPI_CDCONFIGW_SIZE, ret_len);
}

LONG WINAPI RegCdQueryA(HANDLE server, LPCSTR wd_name, LPCSTR cd_name,
                        PVOID config, ULONG config_len, PULONG ret_len)
{
    WCHAR *wd_w, *cd_w;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%p, %s, %s, %p, %lu, %p)\n", server, debugstr_a(wd_name),
          debugstr_a(cd_name), config, config_len, ret_len);

    if (!config || config_len < REGAPI_CDCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_CDCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    wd_w = regapi_ansi_to_wide(wd_name);
    cd_w = regapi_ansi_to_wide(cd_name);
    if (!wd_w || !cd_w)
    {
        LocalFree(wd_w);
        LocalFree(cd_w);
        return ERROR_INVALID_PARAMETER;
    }

    w_cfg = LocalAlloc(LPTR, REGAPI_CDCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(wd_w);
        LocalFree(cd_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegCdQueryW(server, wd_w, cd_w, w_cfg, REGAPI_CDCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(config, w_cfg, REGAPI_CDCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_CDCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(wd_w);
    LocalFree(cd_w);
    return err;
}
