/*
 * Terminal Services Registry API (regapi.dll) - UserConfig & UserParameters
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

#define USERPARMS_PREFIX_CHARS 48
#define USERPARMS_SIGNATURE    L'P'
#define USERPARMS_MAX_BYTES    0x7fff

static int hex_nibble(WCHAR ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

static WCHAR nibble_to_hex(unsigned int v)
{
    static const WCHAR digits[] = L"0123456789abcdef";
    return digits[v & 0xf];
}

/***********************************************************************
 *          CheckStringForAsciiConversion (regapi.@)
 */
NTSTATUS WINAPI CheckStringForAsciiConversion(LPCWSTR str, ULONG length, BOOL *is_ascii)
{
    ULONG i;

    TRACE("(%p, %lu, %p)\n", str, length, is_ascii);

    if (!is_ascii)
        return STATUS_INVALID_PARAMETER;

    *is_ascii = TRUE;
    if (!str)
        return STATUS_SUCCESS;

    for (i = 0; i < length; i++)
    {
        if (str[i] == 0)
            break;
        if (str[i] >= 0x80)
        {
            *is_ascii = FALSE;
            break;
        }
    }
    return STATUS_SUCCESS;
}

/***********************************************************************
 *          QueryUserProperty (regapi.@)
 */
NTSTATUS WINAPI QueryUserProperty(LPWSTR user_parms, LPWSTR property,
                                  USHORT *property_flag, PUNICODE_STRING property_value)
{
    ULONG total_chars, prop_chars, pos, count, i;

    TRACE("(%p, %s, %p, %p)\n", user_parms, debugstr_w(property), property_flag, property_value);

    if (property_flag)
        *property_flag = 0;
    if (property_value)
    {
        property_value->Length = 0;
        property_value->MaximumLength = 0;
        property_value->Buffer = NULL;
    }

    if (!user_parms || !property || !property_value)
        return STATUS_INVALID_PARAMETER;

    total_chars = lstrlenW(user_parms);
    if ((total_chars + 1) * sizeof(WCHAR) > USERPARMS_MAX_BYTES)
        return STATUS_INVALID_PARAMETER;

    if (total_chars < USERPARMS_PREFIX_CHARS + 2 ||
        user_parms[USERPARMS_PREFIX_CHARS] != USERPARMS_SIGNATURE)
        return STATUS_OBJECT_NAME_NOT_FOUND;

    prop_chars = lstrlenW(property);
    count = (ULONG)user_parms[USERPARMS_PREFIX_CHARS + 1];
    pos = USERPARMS_PREFIX_CHARS + 2;

    for (i = 0; i < count; i++)
    {
        ULONG name_bytes, name_chars, val_hex_chars;
        USHORT flag;

        if (pos + 3 > total_chars)
            break;

        name_bytes = (ULONG)user_parms[pos];
        val_hex_chars = (ULONG)user_parms[pos + 1];
        flag = user_parms[pos + 2];
        pos += 3;

        name_chars = name_bytes / sizeof(WCHAR);
        if (pos + name_chars + val_hex_chars > total_chars)
            break;

        if (name_chars == prop_chars &&
            !memcmp(user_parms + pos, property, name_chars * sizeof(WCHAR)))
        {
            ULONG raw_bytes = val_hex_chars / 2;
            BYTE *decoded = NULL;
            ULONG j;

            if (raw_bytes > 0)
            {
                decoded = LocalAlloc(LPTR, raw_bytes + sizeof(WCHAR));
                if (!decoded)
                    return STATUS_NO_MEMORY;

                for (j = 0; j < raw_bytes; j++)
                {
                    int hi = hex_nibble(user_parms[pos + name_chars + j * 2]);
                    int lo = hex_nibble(user_parms[pos + name_chars + j * 2 + 1]);
                    if (hi < 0 || lo < 0)
                    {
                        LocalFree(decoded);
                        return STATUS_INVALID_PARAMETER;
                    }
                    decoded[j] = (BYTE)((hi << 4) | lo);
                }
            }

            if (property_flag)
                *property_flag = flag;
            property_value->Length = (USHORT)raw_bytes;
            property_value->MaximumLength = (USHORT)(raw_bytes ? raw_bytes + sizeof(WCHAR) : 0);
            property_value->Buffer = (PWSTR)decoded;
            return STATUS_SUCCESS;
        }

        pos += name_chars + val_hex_chars;
    }

    return STATUS_OBJECT_NAME_NOT_FOUND;
}

/***********************************************************************
 *          SetUserProperty (regapi.@)
 */
NTSTATUS WINAPI SetUserProperty(LPWSTR user_parms, LPWSTR property, UNICODE_STRING property_value,
                                USHORT property_flag, DWORD reserved, LPWSTR *new_user_parms,
                                BOOL *update)
{
    ULONG total_chars = 0, prop_chars, val_bytes, val_hex_chars;
    ULONG old_count = 0, new_count = 0, pos = 0, i;
    ULONG out_cap, out_pos;
    WCHAR *out_buf;
    BOOL has_bag = FALSE;

    TRACE("(%p, %s, len=%u, flag=%u, %#lx, %p, %p)\n",
          user_parms, debugstr_w(property), property_value.Length,
          property_flag, (unsigned long)reserved, new_user_parms, update);

    if (!property || !new_user_parms || !update)
        return STATUS_INVALID_PARAMETER;

    *new_user_parms = NULL;
    *update = FALSE;

    if (user_parms)
    {
        total_chars = lstrlenW(user_parms);
        if ((total_chars + 1) * sizeof(WCHAR) > USERPARMS_MAX_BYTES)
            return STATUS_INVALID_PARAMETER;
        if (total_chars >= USERPARMS_PREFIX_CHARS + 2 &&
            user_parms[USERPARMS_PREFIX_CHARS] == USERPARMS_SIGNATURE)
        {
            has_bag = TRUE;
            old_count = (ULONG)user_parms[USERPARMS_PREFIX_CHARS + 1];
        }
    }

    prop_chars = lstrlenW(property);
    val_bytes = property_value.Buffer ? property_value.Length : 0;
    val_hex_chars = val_bytes * 2;

    out_cap = (has_bag ? total_chars : USERPARMS_PREFIX_CHARS + 2) +
              3 + prop_chars + val_hex_chars + 16;
    if ((out_cap + 1) * sizeof(WCHAR) > USERPARMS_MAX_BYTES)
        return STATUS_BUFFER_TOO_SMALL;

    out_buf = LocalAlloc(LPTR, (out_cap + 1) * sizeof(WCHAR));
    if (!out_buf)
        return STATUS_NO_MEMORY;

    /* Copy or initialize 48-char prefix */
    for (i = 0; i < USERPARMS_PREFIX_CHARS; i++)
    {
        if (user_parms && i < total_chars)
            out_buf[i] = user_parms[i];
        else
            out_buf[i] = L' ';
    }
    out_buf[USERPARMS_PREFIX_CHARS] = USERPARMS_SIGNATURE;
    out_pos = USERPARMS_PREFIX_CHARS + 2;

    /* Copy all existing properties except the one being replaced */
    if (has_bag)
    {
        pos = USERPARMS_PREFIX_CHARS + 2;
        for (i = 0; i < old_count; i++)
        {
            ULONG name_bytes, name_chars, hex_chars, rec_len;

            if (pos + 3 > total_chars)
                break;

            name_bytes = (ULONG)user_parms[pos];
            hex_chars = (ULONG)user_parms[pos + 1];
            name_chars = name_bytes / sizeof(WCHAR);
            rec_len = 3 + name_chars + hex_chars;

            if (pos + rec_len > total_chars)
                break;

            if (!(name_chars == prop_chars &&
                  !memcmp(user_parms + pos + 3, property, name_chars * sizeof(WCHAR))))
            {
                memcpy(out_buf + out_pos, user_parms + pos, rec_len * sizeof(WCHAR));
                out_pos += rec_len;
                new_count++;
            }
            pos += rec_len;
        }
    }

    /* Append updated property if value is non-empty */
    if (val_bytes > 0)
    {
        const BYTE *raw = (const BYTE *)property_value.Buffer;

        out_buf[out_pos++] = (WCHAR)(prop_chars * sizeof(WCHAR));
        out_buf[out_pos++] = (WCHAR)val_hex_chars;
        out_buf[out_pos++] = property_flag;
        memcpy(out_buf + out_pos, property, prop_chars * sizeof(WCHAR));
        out_pos += prop_chars;

        for (i = 0; i < val_bytes; i++)
        {
            out_buf[out_pos++] = nibble_to_hex(raw[i] >> 4);
            out_buf[out_pos++] = nibble_to_hex(raw[i] & 0xf);
        }
        new_count++;
    }

    out_buf[USERPARMS_PREFIX_CHARS + 1] = (WCHAR)new_count;
    out_buf[out_pos] = 0;

    *new_user_parms = out_buf;
    *update = TRUE;
    return STATUS_SUCCESS;
}

static WCHAR *make_ctx_prop_name(LPCWSTR prop_name)
{
    ULONG len;
    WCHAR *full;

    if (!prop_name)
        return NULL;

    len = lstrlenW(prop_name);
    full = LocalAlloc(LMEM_FIXED, (3 + len + 1) * sizeof(WCHAR));
    if (!full)
        return NULL;

    memcpy(full, L"Ctx", 3 * sizeof(WCHAR));
    memcpy(full + 3, prop_name, (len + 1) * sizeof(WCHAR));
    return full;
}

/***********************************************************************
 *          UsrPropGetValue (regapi.@)
 */
NTSTATUS WINAPI UsrPropGetValue(LPCWSTR prop_name, PVOID value, USHORT value_len, LPWSTR user_parms)
{
    WCHAR *ctx_name;
    USHORT flag = 0;
    UNICODE_STRING val;
    NTSTATUS status;

    TRACE("(%s, %p, %u, %p)\n", debugstr_w(prop_name), value, value_len, user_parms);

    if (!prop_name || !value)
        return STATUS_INVALID_PARAMETER;

    ctx_name = make_ctx_prop_name(prop_name);
    if (!ctx_name)
        return STATUS_NO_MEMORY;

    status = QueryUserProperty(user_parms, ctx_name, &flag, &val);
    LocalFree(ctx_name);
    if (status != STATUS_SUCCESS)
        return status;

    if (val.Length > value_len)
    {
        LocalFree(val.Buffer);
        return STATUS_BUFFER_TOO_SMALL;
    }

    memset(value, 0, value_len);
    if (val.Buffer && val.Length)
        memcpy(value, val.Buffer, val.Length);
    LocalFree(val.Buffer);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *          UsrPropGetString (regapi.@)
 */
NTSTATUS WINAPI UsrPropGetString(LPCWSTR prop_name, LPWSTR value, USHORT value_chars, LPWSTR user_parms)
{
    WCHAR *ctx_name;
    USHORT flag = 0;
    UNICODE_STRING val;
    NTSTATUS status;

    TRACE("(%s, %p, %u, %p)\n", debugstr_w(prop_name), value, value_chars, user_parms);

    if (!prop_name || !value || !value_chars)
        return STATUS_INVALID_PARAMETER;

    value[0] = 0;
    ctx_name = make_ctx_prop_name(prop_name);
    if (!ctx_name)
        return STATUS_NO_MEMORY;

    status = QueryUserProperty(user_parms, ctx_name, &flag, &val);
    LocalFree(ctx_name);
    if (status != STATUS_SUCCESS)
        return status;

    if (val.Buffer && val.Length)
    {
        ULONG copy_chars = val.Length / sizeof(WCHAR);
        if (copy_chars >= value_chars)
            copy_chars = value_chars - 1;
        memcpy(value, val.Buffer, copy_chars * sizeof(WCHAR));
        value[copy_chars] = 0;
    }

    LocalFree(val.Buffer);
    return STATUS_SUCCESS;
}

/***********************************************************************
 *          UsrPropSetValue (regapi.@)
 */
NTSTATUS WINAPI UsrPropSetValue(LPCWSTR prop_name, PVOID value, USHORT value_len,
                                BOOL allow_update, LPWSTR user_parms, LPWSTR *new_user_parms)
{
    WCHAR *ctx_name;
    UNICODE_STRING val;
    BOOL updated = FALSE;
    NTSTATUS status;

    TRACE("(%s, %p, %u, %d, %p, %p)\n", debugstr_w(prop_name), value, value_len,
          allow_update, user_parms, new_user_parms);

    if (!prop_name || !new_user_parms)
        return STATUS_INVALID_PARAMETER;

    ctx_name = make_ctx_prop_name(prop_name);
    if (!ctx_name)
        return STATUS_NO_MEMORY;

    val.Length = value_len;
    val.MaximumLength = value_len;
    val.Buffer = (PWSTR)value;

    status = SetUserProperty(user_parms, ctx_name, val, 1, allow_update ? 1 : 0,
                             new_user_parms, &updated);
    LocalFree(ctx_name);
    return status;
}

/***********************************************************************
 *          UsrPropSetString (regapi.@)
 */
NTSTATUS WINAPI UsrPropSetString(LPCWSTR prop_name, LPCWSTR value, BOOL allow_update,
                                 LPWSTR user_parms, LPWSTR *new_user_parms)
{
    USHORT byte_len = 0;

    TRACE("(%s, %s, %d, %p, %p)\n", debugstr_w(prop_name), debugstr_w(value),
          allow_update, user_parms, new_user_parms);

    if (value && value[0])
        byte_len = (USHORT)((lstrlenW(value) + 1) * sizeof(WCHAR));

    return UsrPropSetValue(prop_name, (PVOID)value, byte_len, allow_update,
                           user_parms, new_user_parms);
}

/***********************************************************************
 *          QueryUserConfig (regapi.@)
 */
LONG WINAPI QueryUserConfig(HKEY key, PVOID user_config, PVOID policy)
{
    HKEY cfg_key = NULL;
    DWORD size = REGAPI_USERCONFIGW_SIZE;
    LONG err;

    TRACE("(%p, %p, %p)\n", key, user_config, policy);

    if (!user_config)
        return ERROR_INVALID_PARAMETER;

    memset(user_config, 0, REGAPI_USERCONFIGW_SIZE);

    if (key == HKEY_LOCAL_MACHINE)
    {
        err = RegOpenKeyExW(HKEY_LOCAL_MACHINE, TS_REG_DEFAULT_USERCFG, 0, KEY_READ, &cfg_key);
        if (err != ERROR_SUCCESS)
            return ERROR_SUCCESS;
        key = cfg_key;
    }

    if (key)
        RegQueryValueExW(key, L"UserConfig", NULL, NULL, user_config, &size);

    if (cfg_key)
        RegCloseKey(cfg_key);
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegDefaultUserConfigQueryW (regapi.@)
 */
LONG WINAPI RegDefaultUserConfigQueryW(LPCWSTR server_name, PVOID user_config,
                                       ULONG user_config_len, PULONG ret_len)
{
    HANDLE server = NULL;
    HKEY key = NULL;
    LONG err;

    TRACE("(%s, %p, %lu, %p)\n", debugstr_w(server_name), user_config, user_config_len, ret_len);

    if (!user_config || user_config_len < REGAPI_USERCONFIGW_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_USERCONFIGW_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    memset(user_config, 0, user_config_len);

    server = RegOpenServerW(server_name);
    if (!server)
        return GetLastError();

    err = RegOpenKeyExW((HKEY)server, TS_REG_DEFAULT_USERCFG, 0, KEY_READ, &key);
    if (err == ERROR_SUCCESS)
    {
        QueryUserConfig(key, user_config, NULL);
        RegCloseKey(key);
    }
    else
    {
        QueryUserConfig(HKEY_LOCAL_MACHINE, user_config, NULL);
        err = ERROR_SUCCESS;
    }

    if (server != HKEY_LOCAL_MACHINE)
        RegCloseServer(server);

    if (ret_len)
        *ret_len = REGAPI_USERCONFIGW_SIZE;
    return err;
}

/***********************************************************************
 *          RegDefaultUserConfigQueryA (regapi.@)
 */
LONG WINAPI RegDefaultUserConfigQueryA(LPCSTR server_name, PVOID user_config,
                                       ULONG user_config_len, PULONG ret_len)
{
    WCHAR *srv_w = NULL;
    BYTE *w_cfg;
    ULONG w_ret = 0;
    LONG err;

    TRACE("(%s, %p, %lu, %p)\n", debugstr_a(server_name), user_config, user_config_len, ret_len);

    if (!user_config || user_config_len < REGAPI_USERCONFIGA_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_USERCONFIGA_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    if (server_name)
        srv_w = regapi_ansi_to_wide(server_name);

    w_cfg = LocalAlloc(LPTR, REGAPI_USERCONFIGW_SIZE);
    if (!w_cfg)
    {
        LocalFree(srv_w);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    err = RegDefaultUserConfigQueryW(srv_w, w_cfg, REGAPI_USERCONFIGW_SIZE, &w_ret);
    if (err == ERROR_SUCCESS)
    {
        memcpy(user_config, w_cfg, REGAPI_USERCONFIGA_SIZE);
        if (ret_len)
            *ret_len = REGAPI_USERCONFIGA_SIZE;
    }

    LocalFree(w_cfg);
    LocalFree(srv_w);
    return err;
}

/***********************************************************************
 *          GetDomainName (regapi.@)
 */
LONG WINAPI GetDomainName(LPCWSTR server_name, LPWSTR *domain_name)
{
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp_name);
    LPWSTR out;

    TRACE("(%s, %p)\n", debugstr_w(server_name), domain_name);

    if (!domain_name)
        return ERROR_INVALID_PARAMETER;

    *domain_name = NULL;

    if (!GetComputerNameW(comp_name, &len))
        return GetLastError();

    out = LocalAlloc(LMEM_FIXED, (len + 1) * sizeof(WCHAR));
    if (!out)
        return ERROR_NOT_ENOUGH_MEMORY;

    memcpy(out, comp_name, (len + 1) * sizeof(WCHAR));
    *domain_name = out;
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegSAMUserConfig (regapi.@)
 */
LONG WINAPI RegSAMUserConfig(DWORD flags, LPCWSTR server_name, LPCWSTR user_name, PVOID user_config)
{
    TRACE("(%#lx, %s, %s, %p)\n", (unsigned long)flags, debugstr_w(server_name),
          debugstr_w(user_name), user_config);

    if (!user_name || !user_config)
        return ERROR_INVALID_PARAMETER;

    /* Default to querying default user configuration when SAM backend is unavailable */
    if (!(flags & 1))
        return RegDefaultUserConfigQueryW(server_name, user_config, REGAPI_USERCONFIGW_SIZE, NULL);

    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegUserConfigQuery (regapi.@)
 */
LONG WINAPI RegUserConfigQuery(LPCWSTR server_name, LPCWSTR user_name, PVOID user_config,
                               ULONG user_config_len, PULONG ret_len)
{
    LONG err;

    TRACE("(%s, %s, %p, %lu, %p)\n", debugstr_w(server_name), debugstr_w(user_name),
          user_config, user_config_len, ret_len);

    if (user_config_len < REGAPI_USERCONFIGW_SIZE)
    {
        if (ret_len)
            *ret_len = REGAPI_USERCONFIGW_SIZE;
        return ERROR_INSUFFICIENT_BUFFER;
    }

    if (!user_name || !user_config)
        return ERROR_INVALID_PARAMETER;

    err = RegSAMUserConfig(0, server_name, user_name, user_config);
    if (err == ERROR_SUCCESS && ret_len)
        *ret_len = REGAPI_USERCONFIGW_SIZE;
    return err;
}

/***********************************************************************
 *          RegUserConfigSet (regapi.@)
 */
LONG WINAPI RegUserConfigSet(LPCWSTR server_name, LPCWSTR user_name, PVOID user_config,
                             ULONG user_config_len)
{
    TRACE("(%s, %s, %p, %lu)\n", debugstr_w(server_name), debugstr_w(user_name),
          user_config, user_config_len);

    if (user_config_len < REGAPI_USERCONFIGW_SIZE)
        return ERROR_INSUFFICIENT_BUFFER;

    if (!user_name || !user_config)
        return ERROR_INVALID_PARAMETER;

    return RegSAMUserConfig(1, server_name, user_name, user_config);
}

/***********************************************************************
 *          RegUserConfigDelete (regapi.@)
 */
LONG WINAPI RegUserConfigDelete(LPCWSTR server_name, LPCWSTR user_name)
{
    TRACE("(%s, %s)\n", debugstr_w(server_name), debugstr_w(user_name));
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegUserConfigRename (regapi.@)
 */
LONG WINAPI RegUserConfigRename(LPCWSTR server_name, LPCWSTR old_user, LPCWSTR new_user)
{
    TRACE("(%s, %s, %s)\n", debugstr_w(server_name), debugstr_w(old_user), debugstr_w(new_user));
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegGetUserConfigFromUserParameters (regapi.@)
 */
LONG WINAPI RegGetUserConfigFromUserParameters(LPWSTR user_parms, PVOID user_config)
{
    TRACE("(%p, %p)\n", user_parms, user_config);

    if (!user_config)
        return ERROR_INVALID_PARAMETER;

    memset(user_config, 0, REGAPI_USERCONFIGW_SIZE);
    if (user_parms)
    {
        DWORD cfg_flags = 0;
        if (UsrPropGetValue(L"CfgFlags1", &cfg_flags, sizeof(cfg_flags), user_parms) == STATUS_SUCCESS)
            ((DWORD *)user_config)[0] = cfg_flags;
    }
    return ERROR_SUCCESS;
}

/***********************************************************************
 *          RegMergeUserConfigWithUserParameters (regapi.@)
 */
LONG WINAPI RegMergeUserConfigWithUserParameters(LPWSTR user_parms, PVOID user_config,
                                                 LPWSTR *new_user_parms)
{
    NTSTATUS status;

    TRACE("(%p, %p, %p)\n", user_parms, user_config, new_user_parms);

    if (!user_config || !new_user_parms)
        return ERROR_INVALID_PARAMETER;

    *new_user_parms = NULL;
    status = UsrPropSetValue(L"CfgFlags1", user_config, sizeof(DWORD), TRUE,
                             user_parms, new_user_parms);
    return RtlNtStatusToDosError(status);
}
