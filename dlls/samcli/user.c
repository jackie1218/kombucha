/*
 * User, Modals, Display Information, and Password Policy APIs for samcli.dll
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

#include <stdlib.h>
#include "samcli_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(samcli);

static SIZE_T user_info_struct_size(DWORD level)
{
    switch (level)
    {
    case 0:  return sizeof(USER_INFO_0);
    case 1:  return sizeof(USER_INFO_1);
    case 2:  return sizeof(USER_INFO_2);
    case 3:  return sizeof(USER_INFO_3);
    case 4:  return sizeof(USER_INFO_4);
    case 10: return sizeof(USER_INFO_10);
    case 11: return sizeof(USER_INFO_11);
    case 20: return sizeof(USER_INFO_20);
    case 23: return sizeof(USER_INFO_23);
    case 24: return sizeof(USER_INFO_24);
    default: return 0;
    }
}

static SIZE_T user_info_var_size(const struct sam_user *u, DWORD level)
{
    SIZE_T sz = 0;

    switch (level)
    {
    case 0:
        sz += sam_wstr_bytes(u->name);
        break;
    case 1:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->home_dir);
        sz += sam_wstr_bytes(u->comment);
        sz += sam_wstr_bytes(u->script_path);
        break;
    case 2:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->home_dir);
        sz += sam_wstr_bytes(u->comment);
        sz += sam_wstr_bytes(u->script_path);
        sz += sam_wstr_bytes(u->full_name);
        sz += sam_wstr_bytes(u->usr_comment);
        sz += sam_wstr_bytes(u->parms);
        sz += sam_wstr_bytes(u->workstations);
        sz += sam_wstr_bytes(u->logon_server);
        sz += sizeof(u->logon_hours);
        break;
    case 3:
        sz += user_info_var_size(u, 2);
        sz += sam_wstr_bytes(u->profile);
        sz += sam_wstr_bytes(u->home_dir_drive);
        break;
    case 4:
        sz += user_info_var_size(u, 3);
        sz += sizeof(DWORD) + GetLengthSid(u->sid);
        break;
    case 10:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->comment);
        sz += sam_wstr_bytes(u->usr_comment);
        sz += sam_wstr_bytes(u->full_name);
        break;
    case 11:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->comment);
        sz += sam_wstr_bytes(u->usr_comment);
        sz += sam_wstr_bytes(u->full_name);
        sz += sam_wstr_bytes(u->home_dir);
        sz += sam_wstr_bytes(u->parms);
        sz += sam_wstr_bytes(u->logon_server);
        sz += sam_wstr_bytes(u->workstations);
        sz += sizeof(u->logon_hours);
        break;
    case 20:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->full_name);
        sz += sam_wstr_bytes(u->comment);
        break;
    case 23:
        sz += sam_wstr_bytes(u->name);
        sz += sam_wstr_bytes(u->full_name);
        sz += sam_wstr_bytes(u->comment);
        sz += sizeof(DWORD) + GetLengthSid(u->sid);
        break;
    case 24:
        sz += sam_wstr_bytes(L"");
        sz += sam_wstr_bytes(L"");
        sz += sizeof(DWORD) + GetLengthSid(u->sid);
        break;
    }
    return sz;
}

static void user_info_pack(const struct sam_user *u, DWORD level, BYTE *base, void *entry, BYTE **cursor)
{
    ULONGLONG now = sam_now_seconds();
    DWORD pw_age = (now >= u->password_set_sec) ? (DWORD)(now - u->password_set_sec) : 0;
    DWORD priv = sam_compute_user_priv(u);
    DWORD auth_flags = sam_compute_user_auth_flags(u);

    switch (level)
    {
    case 0:
    {
        USER_INFO_0 *ui = entry;
        ui->usri0_name = sam_pack_wstr(cursor, u->name);
        break;
    }
    case 1:
    {
        USER_INFO_1 *ui = entry;
        ui->usri1_name = sam_pack_wstr(cursor, u->name);
        ui->usri1_password = NULL;
        ui->usri1_password_age = pw_age;
        ui->usri1_priv = priv;
        ui->usri1_home_dir = sam_pack_wstr(cursor, u->home_dir);
        ui->usri1_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri1_flags = u->flags;
        ui->usri1_script_path = sam_pack_wstr(cursor, u->script_path);
        break;
    }
    case 2:
    {
        USER_INFO_2 *ui = entry;
        ui->usri2_name = sam_pack_wstr(cursor, u->name);
        ui->usri2_password = NULL;
        ui->usri2_password_age = pw_age;
        ui->usri2_priv = priv;
        ui->usri2_home_dir = sam_pack_wstr(cursor, u->home_dir);
        ui->usri2_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri2_flags = u->flags;
        ui->usri2_script_path = sam_pack_wstr(cursor, u->script_path);
        ui->usri2_auth_flags = auth_flags;
        ui->usri2_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri2_usr_comment = sam_pack_wstr(cursor, u->usr_comment);
        ui->usri2_parms = sam_pack_wstr(cursor, u->parms);
        ui->usri2_workstations = sam_pack_wstr(cursor, u->workstations);
        ui->usri2_last_logon = u->last_logon;
        ui->usri2_last_logoff = u->last_logoff;
        ui->usri2_acct_expires = u->acct_expires;
        ui->usri2_max_storage = u->max_storage;
        ui->usri2_units_per_week = u->units_per_week;
        ui->usri2_logon_hours = *cursor;
        memcpy(*cursor, u->logon_hours, sizeof(u->logon_hours));
        *cursor += sizeof(u->logon_hours);
        ui->usri2_bad_pw_count = u->bad_pw_count;
        ui->usri2_num_logons = u->num_logons;
        ui->usri2_logon_server = sam_pack_wstr(cursor, u->logon_server);
        ui->usri2_country_code = u->country_code;
        ui->usri2_code_page = u->code_page;
        break;
    }
    case 3:
    {
        USER_INFO_3 *ui = entry;
        ui->usri3_name = sam_pack_wstr(cursor, u->name);
        ui->usri3_password = NULL;
        ui->usri3_password_age = pw_age;
        ui->usri3_priv = priv;
        ui->usri3_home_dir = sam_pack_wstr(cursor, u->home_dir);
        ui->usri3_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri3_flags = u->flags;
        ui->usri3_script_path = sam_pack_wstr(cursor, u->script_path);
        ui->usri3_auth_flags = auth_flags;
        ui->usri3_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri3_usr_comment = sam_pack_wstr(cursor, u->usr_comment);
        ui->usri3_parms = sam_pack_wstr(cursor, u->parms);
        ui->usri3_workstations = sam_pack_wstr(cursor, u->workstations);
        ui->usri3_last_logon = u->last_logon;
        ui->usri3_last_logoff = u->last_logoff;
        ui->usri3_acct_expires = u->acct_expires;
        ui->usri3_max_storage = u->max_storage;
        ui->usri3_units_per_week = u->units_per_week;
        ui->usri3_logon_hours = *cursor;
        memcpy(*cursor, u->logon_hours, sizeof(u->logon_hours));
        *cursor += sizeof(u->logon_hours);
        ui->usri3_bad_pw_count = u->bad_pw_count;
        ui->usri3_num_logons = u->num_logons;
        ui->usri3_logon_server = sam_pack_wstr(cursor, u->logon_server);
        ui->usri3_country_code = u->country_code;
        ui->usri3_code_page = u->code_page;
        ui->usri3_user_id = u->rid;
        ui->usri3_primary_group_id = u->primary_group_id;
        ui->usri3_profile = sam_pack_wstr(cursor, u->profile);
        ui->usri3_home_dir_drive = sam_pack_wstr(cursor, u->home_dir_drive);
        ui->usri3_password_expired = u->password_expired;
        break;
    }
    case 4:
    {
        USER_INFO_4 *ui = entry;
        ui->usri4_name = sam_pack_wstr(cursor, u->name);
        ui->usri4_password = NULL;
        ui->usri4_password_age = pw_age;
        ui->usri4_priv = priv;
        ui->usri4_home_dir = sam_pack_wstr(cursor, u->home_dir);
        ui->usri4_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri4_flags = u->flags;
        ui->usri4_script_path = sam_pack_wstr(cursor, u->script_path);
        ui->usri4_auth_flags = auth_flags;
        ui->usri4_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri4_usr_comment = sam_pack_wstr(cursor, u->usr_comment);
        ui->usri4_parms = sam_pack_wstr(cursor, u->parms);
        ui->usri4_workstations = sam_pack_wstr(cursor, u->workstations);
        ui->usri4_last_logon = u->last_logon;
        ui->usri4_last_logoff = u->last_logoff;
        ui->usri4_acct_expires = u->acct_expires;
        ui->usri4_max_storage = u->max_storage;
        ui->usri4_units_per_week = u->units_per_week;
        ui->usri4_logon_hours = *cursor;
        memcpy(*cursor, u->logon_hours, sizeof(u->logon_hours));
        *cursor += sizeof(u->logon_hours);
        ui->usri4_bad_pw_count = u->bad_pw_count;
        ui->usri4_num_logons = u->num_logons;
        ui->usri4_logon_server = sam_pack_wstr(cursor, u->logon_server);
        ui->usri4_country_code = u->country_code;
        ui->usri4_code_page = u->code_page;
        ui->usri4_user_sid = sam_pack_sid(base, cursor, u->sid);
        ui->usri4_primary_group_id = u->primary_group_id;
        ui->usri4_profile = sam_pack_wstr(cursor, u->profile);
        ui->usri4_home_dir_drive = sam_pack_wstr(cursor, u->home_dir_drive);
        ui->usri4_password_expired = u->password_expired;
        break;
    }
    case 10:
    {
        USER_INFO_10 *ui = entry;
        ui->usri10_name = sam_pack_wstr(cursor, u->name);
        ui->usri10_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri10_usr_comment = sam_pack_wstr(cursor, u->usr_comment);
        ui->usri10_full_name = sam_pack_wstr(cursor, u->full_name);
        break;
    }
    case 11:
    {
        USER_INFO_11 *ui = entry;
        ui->usri11_name = sam_pack_wstr(cursor, u->name);
        ui->usri11_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri11_usr_comment = sam_pack_wstr(cursor, u->usr_comment);
        ui->usri11_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri11_priv = priv;
        ui->usri11_auth_flags = auth_flags;
        ui->usri11_password_age = pw_age;
        ui->usri11_home_dir = sam_pack_wstr(cursor, u->home_dir);
        ui->usri11_parms = sam_pack_wstr(cursor, u->parms);
        ui->usri11_last_logon = u->last_logon;
        ui->usri11_last_logoff = u->last_logoff;
        ui->usri11_bad_pw_count = u->bad_pw_count;
        ui->usri11_num_logons = u->num_logons;
        ui->usri11_logon_server = sam_pack_wstr(cursor, u->logon_server);
        ui->usri11_country_code = u->country_code;
        ui->usri11_workstations = sam_pack_wstr(cursor, u->workstations);
        ui->usri11_max_storage = u->max_storage;
        ui->usri11_units_per_week = u->units_per_week;
        ui->usri11_logon_hours = *cursor;
        memcpy(*cursor, u->logon_hours, sizeof(u->logon_hours));
        *cursor += sizeof(u->logon_hours);
        ui->usri11_code_page = u->code_page;
        break;
    }
    case 20:
    {
        USER_INFO_20 *ui = entry;
        ui->usri20_name = sam_pack_wstr(cursor, u->name);
        ui->usri20_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri20_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri20_flags = u->flags;
        ui->usri20_user_id = u->rid;
        break;
    }
    case 23:
    {
        USER_INFO_23 *ui = entry;
        ui->usri23_name = sam_pack_wstr(cursor, u->name);
        ui->usri23_full_name = sam_pack_wstr(cursor, u->full_name);
        ui->usri23_comment = sam_pack_wstr(cursor, u->comment);
        ui->usri23_flags = u->flags;
        ui->usri23_user_sid = sam_pack_sid(base, cursor, u->sid);
        break;
    }
    case 24:
    {
        USER_INFO_24 *ui = entry;
        ui->usri24_internet_identity = FALSE;
        ui->usri24_flags = 0;
        ui->usri24_internet_provider_name = sam_pack_wstr(cursor, L"");
        ui->usri24_internet_principal_name = sam_pack_wstr(cursor, L"");
        ui->usri24_user_sid = sam_pack_sid(base, cursor, u->sid);
        break;
    }
    }
}

/***********************************************************************
 * NetUserGetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetUserGetInfo(LPCWSTR servername, LPCWSTR username, DWORD level, LPBYTE *bufptr)
{
    NET_API_STATUS status;
    SIZE_T struct_sz, total_sz;
    struct sam_user *u;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(servername), debugstr_w(username), level, bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    struct_sz = user_info_struct_size(level);
    if (!struct_sz)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!username || !username[0])
        return NERR_UserNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    total_sz = struct_sz + user_info_var_size(u, level);
    status = NetApiBufferAllocate(total_sz, (LPVOID *)&buf);
    if (status == NERR_Success)
    {
        memset(buf, 0, total_sz);
        cursor = buf + struct_sz;
        user_info_pack(u, level, buf, buf, &cursor);
        *bufptr = buf;
    }
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserGetInternetIdentityInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetUserGetInternetIdentityInfo(LPCWSTR servername, LPCWSTR username,
                                                     DWORD level, LPBYTE *bufptr)
{
    NET_API_STATUS status;
    struct sam_user *u;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(servername), debugstr_w(username), level, bufptr);

    if (level > 1)
        return ERROR_INVALID_LEVEL;
    if (!username)
        return NERR_BadUsername;
    if (!bufptr)
        return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (level == 0)
    {
        SIZE_T struct_sz = sizeof(USER_INFO_24);
        SIZE_T total_sz = struct_sz + user_info_var_size(u, 24);
        status = NetApiBufferAllocate(total_sz, (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            memset(buf, 0, total_sz);
            cursor = buf + struct_sz;
            user_info_pack(u, 24, buf, buf, &cursor);
            *bufptr = buf;
        }
    }
    else
    {
        status = NetApiBufferAllocate(1, (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            buf[0] = 0;
            *bufptr = buf;
        }
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserEnum (samcli.@)
 */
NET_API_STATUS WINAPI NetUserEnum(LPCWSTR servername, DWORD level, DWORD filter, LPBYTE *bufptr,
                                  DWORD prefmaxlen, LPDWORD entriesread, LPDWORD totalentries,
                                  LPDWORD resume_handle)
{
    NET_API_STATUS status;
    SIZE_T struct_sz;
    struct sam_user *u, **matches = NULL;
    DWORD total_matches = 0, start_idx = 0, remaining, count = 0, i;
    SIZE_T used_sz = 0;
    BYTE *buf, *cursor;
    DWORD filter_uf;

    TRACE("(%s, %lu, 0x%lx, %p, %lu, %p, %p, %p)\n", debugstr_w(servername), level, filter,
          bufptr, prefmaxlen, entriesread, totalentries, resume_handle);

    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    if (level != 0 && level != 1 && level != 2 && level != 3 &&
        level != 10 && level != 11 && level != 20)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    struct_sz = user_info_struct_size(level);
    filter_uf = (filter & 0x3Bu) << 8;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    LIST_FOR_EACH_ENTRY(u, &g_sam.users, struct sam_user, entry)
    {
        if (filter == 0 || (u->flags & filter_uf))
            total_matches++;
    }

    if (resume_handle) start_idx = *resume_handle;
    if (start_idx >= total_matches)
    {
        if (resume_handle) *resume_handle = 0;
        sam_unlock();
        return NERR_Success;
    }

    matches = HeapAlloc(GetProcessHeap(), 0, total_matches * sizeof(*matches));
    if (!matches)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(u, &g_sam.users, struct sam_user, entry)
    {
        if (filter == 0 || (u->flags & filter_uf))
            matches[i++] = u;
    }

    remaining = total_matches - start_idx;
    for (i = 0; i < remaining; i++)
    {
        SIZE_T entry_sz = struct_sz + user_info_var_size(matches[start_idx + i], level);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = remaining;
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;
    for (i = 0; i < count; i++)
        user_info_pack(matches[start_idx + i], level, buf, buf + i * struct_sz, &cursor);

    *bufptr = buf;
    *entriesread = count;
    *totalentries = remaining;

    if (count < remaining)
    {
        if (resume_handle) *resume_handle = start_idx + count;
        status = ERROR_MORE_DATA;
    }
    else
    {
        if (resume_handle) *resume_handle = 0;
        status = NERR_Success;
    }

    HeapFree(GetProcessHeap(), 0, matches);
    sam_unlock();
    return status;
}

static NET_API_STATUS validate_user_flags(DWORD *flags, LPDWORD parm_err)
{
    DWORD acct_type;

    if (*flags & SAM_FORBIDDEN_USER_FLAGS)
    {
        if (parm_err) *parm_err = USER_FLAGS_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }
    acct_type = *flags & UF_ACCOUNT_TYPE_MASK;
    if (acct_type == 0)
    {
        *flags |= UF_NORMAL_ACCOUNT;
    }
    else if (acct_type & (acct_type - 1))
    {
        if (parm_err) *parm_err = USER_FLAGS_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }
    return NERR_Success;
}

/***********************************************************************
 * NetUserAdd (samcli.@)
 */
NET_API_STATUS WINAPI NetUserAdd(LPCWSTR servername, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    LPCWSTR name = NULL, password = NULL, home_dir = NULL, comment = NULL, script_path = NULL;
    LPCWSTR full_name = NULL, usr_comment = NULL, parms = NULL, workstations = NULL;
    LPCWSTR profile = NULL, home_dir_drive = NULL;
    DWORD flags = 0, priv = USER_PRIV_USER, auth_flags = 0;
    DWORD acct_expires = TIMEQ_FOREVER, max_storage = USER_MAXSTORAGE_UNLIMITED;
    DWORD units_per_week = UNITS_PER_WEEK, country_code = 0, code_page = 0;
    DWORD primary_group_id = DOMAIN_GROUP_RID_USERS, password_expired = 0;
    const BYTE *logon_hours = NULL;
    struct sam_user *u;
    struct sam_group *none_grp;
    DWORD rid;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(servername), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level != 1 && level != 2 && level != 3 && level != 4 && level != 22)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    switch (level)
    {
    case 1:
    {
        const USER_INFO_1 *ui = (const USER_INFO_1 *)buf;
        name = ui->usri1_name;
        password = ui->usri1_password;
        priv = ui->usri1_priv;
        home_dir = ui->usri1_home_dir;
        comment = ui->usri1_comment;
        flags = ui->usri1_flags;
        script_path = ui->usri1_script_path;
        break;
    }
    case 2:
    {
        const USER_INFO_2 *ui = (const USER_INFO_2 *)buf;
        name = ui->usri2_name;
        password = ui->usri2_password;
        priv = ui->usri2_priv;
        home_dir = ui->usri2_home_dir;
        comment = ui->usri2_comment;
        flags = ui->usri2_flags;
        script_path = ui->usri2_script_path;
        auth_flags = ui->usri2_auth_flags;
        full_name = ui->usri2_full_name;
        usr_comment = ui->usri2_usr_comment;
        parms = ui->usri2_parms;
        workstations = ui->usri2_workstations;
        acct_expires = ui->usri2_acct_expires;
        max_storage = ui->usri2_max_storage ? ui->usri2_max_storage : USER_MAXSTORAGE_UNLIMITED;
        units_per_week = ui->usri2_units_per_week ? ui->usri2_units_per_week : UNITS_PER_WEEK;
        logon_hours = ui->usri2_logon_hours;
        country_code = ui->usri2_country_code;
        code_page = ui->usri2_code_page;
        break;
    }
    case 3:
    {
        const USER_INFO_3 *ui = (const USER_INFO_3 *)buf;
        name = ui->usri3_name;
        password = ui->usri3_password;
        priv = ui->usri3_priv;
        home_dir = ui->usri3_home_dir;
        comment = ui->usri3_comment;
        flags = ui->usri3_flags;
        script_path = ui->usri3_script_path;
        auth_flags = ui->usri3_auth_flags;
        full_name = ui->usri3_full_name;
        usr_comment = ui->usri3_usr_comment;
        parms = ui->usri3_parms;
        workstations = ui->usri3_workstations;
        acct_expires = ui->usri3_acct_expires;
        max_storage = ui->usri3_max_storage ? ui->usri3_max_storage : USER_MAXSTORAGE_UNLIMITED;
        units_per_week = ui->usri3_units_per_week ? ui->usri3_units_per_week : UNITS_PER_WEEK;
        logon_hours = ui->usri3_logon_hours;
        country_code = ui->usri3_country_code;
        code_page = ui->usri3_code_page;
        if (ui->usri3_primary_group_id) primary_group_id = ui->usri3_primary_group_id;
        profile = ui->usri3_profile;
        home_dir_drive = ui->usri3_home_dir_drive;
        password_expired = ui->usri3_password_expired ? 1 : 0;
        break;
    }
    case 4:
    {
        const USER_INFO_4 *ui = (const USER_INFO_4 *)buf;
        name = ui->usri4_name;
        password = ui->usri4_password;
        priv = ui->usri4_priv;
        home_dir = ui->usri4_home_dir;
        comment = ui->usri4_comment;
        flags = ui->usri4_flags;
        script_path = ui->usri4_script_path;
        auth_flags = ui->usri4_auth_flags;
        full_name = ui->usri4_full_name;
        usr_comment = ui->usri4_usr_comment;
        parms = ui->usri4_parms;
        workstations = ui->usri4_workstations;
        acct_expires = ui->usri4_acct_expires;
        max_storage = ui->usri4_max_storage ? ui->usri4_max_storage : USER_MAXSTORAGE_UNLIMITED;
        units_per_week = ui->usri4_units_per_week ? ui->usri4_units_per_week : UNITS_PER_WEEK;
        logon_hours = ui->usri4_logon_hours;
        country_code = ui->usri4_country_code;
        code_page = ui->usri4_code_page;
        if (ui->usri4_primary_group_id) primary_group_id = ui->usri4_primary_group_id;
        profile = ui->usri4_profile;
        home_dir_drive = ui->usri4_home_dir_drive;
        password_expired = ui->usri4_password_expired ? 1 : 0;
        break;
    }
    case 22:
    {
        const USER_INFO_22 *ui = (const USER_INFO_22 *)buf;
        name = ui->usri22_name;
        password = L"";
        priv = ui->usri22_priv;
        home_dir = ui->usri22_home_dir;
        comment = ui->usri22_comment;
        flags = ui->usri22_flags;
        script_path = ui->usri22_script_path;
        auth_flags = ui->usri22_auth_flags;
        full_name = ui->usri22_full_name;
        usr_comment = ui->usri22_usr_comment;
        parms = ui->usri22_parms;
        workstations = ui->usri22_workstations;
        acct_expires = ui->usri22_acct_expires;
        max_storage = ui->usri22_max_storage ? ui->usri22_max_storage : USER_MAXSTORAGE_UNLIMITED;
        units_per_week = ui->usri22_units_per_week ? ui->usri22_units_per_week : UNITS_PER_WEEK;
        logon_hours = ui->usri22_logon_hours;
        country_code = ui->usri22_country_code;
        code_page = ui->usri22_code_page;
        break;
    }
    }

    if (!sam_is_valid_account_name(name, LM20_UNLEN))
    {
        if (parm_err) *parm_err = USER_NAME_PARMNUM;
        return NERR_BadUsername;
    }

    if (priv != USER_PRIV_USER)
    {
        if (parm_err) *parm_err = USER_PRIV_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    status = validate_user_flags(&flags, parm_err);
    if (status != NERR_Success)
        return status;

    if (auth_flags != 0)
    {
        if (parm_err) *parm_err = USER_AUTH_FLAGS_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    if (country_code > 0xFFFF)
    {
        if (parm_err) *parm_err = USER_COUNTRY_CODE_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    if (code_page > 0xFFFF)
    {
        if (parm_err) *parm_err = USER_CODE_PAGE_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    if (password && wcslen(password) > PWLEN)
        return NERR_PasswordTooShort;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    if (sam_find_user_by_name(name))
    {
        sam_unlock();
        return NERR_UserExists;
    }

    if (level != 22)
    {
        SIZE_T pwlen = password ? wcslen(password) : 0;
        if (pwlen < g_sam.modals.min_passwd_len)
        {
            sam_unlock();
            return NERR_PasswordTooShort;
        }
    }

    if (!sam_find_group_by_rid(primary_group_id))
    {
        sam_unlock();
        if (parm_err) *parm_err = USER_PRIMARY_GROUP_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    rid = g_sam.next_rid++;
    u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
    if (!u)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u->rid = rid;
    u->sid = sam_make_sub_sid(g_sam.account_domain_sid, rid);
    u->name = sam_strdup(name);
    u->password = sam_strdup(password ? password : L"");
    u->password_set_sec = sam_now_seconds();
    u->home_dir = sam_strdup(home_dir);
    u->comment = sam_strdup(comment);
    u->flags = flags | UF_SCRIPT;
    u->script_path = sam_strdup(script_path);
    u->auth_flags = 0;
    u->full_name = sam_strdup(full_name);
    u->usr_comment = sam_strdup(usr_comment);
    u->parms = sam_strdup(parms);
    u->workstations = sam_strdup(workstations);
    u->acct_expires = acct_expires ? acct_expires : TIMEQ_FOREVER;
    u->max_storage = max_storage;
    u->units_per_week = units_per_week;
    if (logon_hours)
        memcpy(u->logon_hours, logon_hours, sizeof(u->logon_hours));
    else
        memset(u->logon_hours, 0xFF, sizeof(u->logon_hours));
    u->logon_server = sam_strdup(L"\\\\*");
    u->country_code = country_code;
    u->code_page = code_page;
    u->primary_group_id = primary_group_id;
    u->profile = sam_strdup(profile);
    u->home_dir_drive = sam_strdup(home_dir_drive);
    u->password_expired = password_expired;

    if (!u->sid || !u->name || !u->password || !u->home_dir || !u->comment ||
        !u->script_path || !u->full_name || !u->usr_comment || !u->parms ||
        !u->workstations || !u->logon_server || !u->profile || !u->home_dir_drive)
    {
        sam_free_user(u);
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    none_grp = sam_find_group_by_rid(primary_group_id);
    if (none_grp && !sam_group_add_rid(none_grp, u->rid))
    {
        sam_free_user(u);
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    list_add_tail(&g_sam.users, &u->entry);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetUserDel (samcli.@)
 */
NET_API_STATUS WINAPI NetUserDel(LPCWSTR servername, LPCWSTR username)
{
    NET_API_STATUS status;
    struct sam_user *u;
    struct sam_group *g;
    struct sam_localgroup *lg;

    TRACE("(%s, %s)\n", debugstr_w(servername), debugstr_w(username));

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!username || !username[0])
        return NERR_UserNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (u->builtin)
    {
        sam_unlock();
        return NERR_LastAdmin;
    }

    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
        sam_group_remove_rid(g, u->rid);

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
        sam_localgroup_remove_sid(lg, u->sid);

    list_remove(&u->entry);
    sam_free_user(u);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetUserSetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetUserSetInfo(LPCWSTR servername, LPCWSTR username, DWORD level,
                                     LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    struct sam_user *u;

    TRACE("(%s, %s, %lu, %p, %p)\n", debugstr_w(servername), debugstr_w(username), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    if (!username || !username[0])
        return NERR_UserNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    switch (level)
    {
    case 0:
    {
        const USER_INFO_0 *ui = (const USER_INFO_0 *)buf;
        struct sam_user *existing;
        if (!sam_is_valid_account_name(ui->usri0_name, LM20_UNLEN))
        {
            if (parm_err) *parm_err = USER_NAME_PARMNUM;
            status = NERR_BadUsername;
            break;
        }
        existing = sam_find_user_by_name(ui->usri0_name);
        if (existing && existing != u)
        {
            status = NERR_UserExists;
            break;
        }
        sam_str_replace(&u->name, ui->usri0_name);
        break;
    }
    case 1:
    case 2:
    case 3:
    case 4:
    case 22:
    {
        LPCWSTR pw = NULL, home_dir = NULL, comment = NULL, script_path = NULL;
        LPCWSTR full_name = NULL, usr_comment = NULL, parms = NULL, workstations = NULL;
        LPCWSTR profile = NULL, home_dir_drive = NULL;
        DWORD flags, priv, auth_flags = 0, acct_expires = u->acct_expires;
        DWORD max_storage = USER_MAXSTORAGE_UNLIMITED, units_per_week = u->units_per_week;
        DWORD country_code = u->country_code, code_page = u->code_page;
        DWORD primary_group_id = u->primary_group_id, password_expired = u->password_expired;
        const BYTE *logon_hours = NULL;
        BOOL has_l2 = (level != 1);
        BOOL has_l3 = (level == 3 || level == 4);

        if (level == 1)
        {
            const USER_INFO_1 *ui = (const USER_INFO_1 *)buf;
            pw = ui->usri1_password;
            priv = ui->usri1_priv;
            home_dir = ui->usri1_home_dir;
            comment = ui->usri1_comment;
            flags = ui->usri1_flags;
            script_path = ui->usri1_script_path;
        }
        else if (level == 2)
        {
            const USER_INFO_2 *ui = (const USER_INFO_2 *)buf;
            pw = ui->usri2_password;
            priv = ui->usri2_priv;
            home_dir = ui->usri2_home_dir;
            comment = ui->usri2_comment;
            flags = ui->usri2_flags;
            script_path = ui->usri2_script_path;
            auth_flags = ui->usri2_auth_flags;
            full_name = ui->usri2_full_name;
            usr_comment = ui->usri2_usr_comment;
            parms = ui->usri2_parms;
            workstations = ui->usri2_workstations;
            acct_expires = ui->usri2_acct_expires;
            max_storage = ui->usri2_max_storage;
            units_per_week = ui->usri2_units_per_week;
            logon_hours = ui->usri2_logon_hours;
            country_code = ui->usri2_country_code;
            code_page = ui->usri2_code_page;
        }
        else if (level == 3)
        {
            const USER_INFO_3 *ui = (const USER_INFO_3 *)buf;
            pw = ui->usri3_password;
            priv = ui->usri3_priv;
            home_dir = ui->usri3_home_dir;
            comment = ui->usri3_comment;
            flags = ui->usri3_flags;
            script_path = ui->usri3_script_path;
            auth_flags = ui->usri3_auth_flags;
            full_name = ui->usri3_full_name;
            usr_comment = ui->usri3_usr_comment;
            parms = ui->usri3_parms;
            workstations = ui->usri3_workstations;
            acct_expires = ui->usri3_acct_expires;
            max_storage = ui->usri3_max_storage;
            units_per_week = ui->usri3_units_per_week;
            logon_hours = ui->usri3_logon_hours;
            country_code = ui->usri3_country_code;
            code_page = ui->usri3_code_page;
            primary_group_id = ui->usri3_primary_group_id;
            profile = ui->usri3_profile;
            home_dir_drive = ui->usri3_home_dir_drive;
            password_expired = ui->usri3_password_expired ? 1 : 0;
        }
        else if (level == 4)
        {
            const USER_INFO_4 *ui = (const USER_INFO_4 *)buf;
            pw = ui->usri4_password;
            priv = ui->usri4_priv;
            home_dir = ui->usri4_home_dir;
            comment = ui->usri4_comment;
            flags = ui->usri4_flags;
            script_path = ui->usri4_script_path;
            auth_flags = ui->usri4_auth_flags;
            full_name = ui->usri4_full_name;
            usr_comment = ui->usri4_usr_comment;
            parms = ui->usri4_parms;
            workstations = ui->usri4_workstations;
            acct_expires = ui->usri4_acct_expires;
            max_storage = ui->usri4_max_storage;
            units_per_week = ui->usri4_units_per_week;
            logon_hours = ui->usri4_logon_hours;
            country_code = ui->usri4_country_code;
            code_page = ui->usri4_code_page;
            primary_group_id = ui->usri4_primary_group_id;
            profile = ui->usri4_profile;
            home_dir_drive = ui->usri4_home_dir_drive;
            password_expired = ui->usri4_password_expired ? 1 : 0;
        }
        else /* 22 */
        {
            const USER_INFO_22 *ui = (const USER_INFO_22 *)buf;
            priv = ui->usri22_priv;
            home_dir = ui->usri22_home_dir;
            comment = ui->usri22_comment;
            flags = ui->usri22_flags;
            script_path = ui->usri22_script_path;
            auth_flags = ui->usri22_auth_flags;
            full_name = ui->usri22_full_name;
            usr_comment = ui->usri22_usr_comment;
            parms = ui->usri22_parms;
            workstations = ui->usri22_workstations;
            acct_expires = ui->usri22_acct_expires;
            max_storage = ui->usri22_max_storage;
            units_per_week = ui->usri22_units_per_week;
            logon_hours = ui->usri22_logon_hours;
            country_code = ui->usri22_country_code;
            code_page = ui->usri22_code_page;
        }

        if (priv != sam_compute_user_priv(u))
        {
            if (parm_err) *parm_err = USER_PRIV_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }

        status = validate_user_flags(&flags, parm_err);
        if (status != NERR_Success) break;

        if (has_l2)
        {
            if ((auth_flags & ~0x0Fu) || auth_flags != sam_compute_user_auth_flags(u))
            {
                if (parm_err) *parm_err = USER_AUTH_FLAGS_PARMNUM;
                status = ERROR_INVALID_PARAMETER;
                break;
            }
            if (max_storage != USER_MAXSTORAGE_UNLIMITED)
            {
                if (parm_err) *parm_err = USER_MAX_STORAGE_PARMNUM;
                status = ERROR_INVALID_PARAMETER;
                break;
            }
            if (country_code > 0xFFFF)
            {
                if (parm_err) *parm_err = USER_COUNTRY_CODE_PARMNUM;
                status = ERROR_INVALID_PARAMETER;
                break;
            }
            if (code_page > 0xFFFF)
            {
                if (parm_err) *parm_err = USER_CODE_PAGE_PARMNUM;
                status = ERROR_INVALID_PARAMETER;
                break;
            }
        }

        if (has_l3 && primary_group_id && !sam_find_group_by_rid(primary_group_id))
        {
            if (parm_err) *parm_err = USER_PRIMARY_GROUP_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }

        if (pw)
        {
            SIZE_T pwlen = wcslen(pw);
            if (pwlen > PWLEN || pwlen < g_sam.modals.min_passwd_len)
            {
                status = NERR_PasswordTooShort;
                break;
            }
            sam_password_replace(&u->password, pw);
            u->password_set_sec = sam_now_seconds();
        }

        u->flags = flags;
        if (home_dir) sam_str_replace(&u->home_dir, home_dir);
        if (comment) sam_str_replace(&u->comment, comment);
        if (script_path) sam_str_replace(&u->script_path, script_path);
        if (has_l2)
        {
            if (full_name) sam_str_replace(&u->full_name, full_name);
            if (usr_comment) sam_str_replace(&u->usr_comment, usr_comment);
            if (parms) sam_str_replace(&u->parms, parms);
            if (workstations) sam_str_replace(&u->workstations, workstations);
            u->acct_expires = acct_expires;
            if (logon_hours)
            {
                u->units_per_week = units_per_week ? units_per_week : UNITS_PER_WEEK;
                memcpy(u->logon_hours, logon_hours, sizeof(u->logon_hours));
            }
            u->country_code = country_code;
            u->code_page = code_page;
        }
        if (has_l3)
        {
            if (primary_group_id) u->primary_group_id = primary_group_id;
            if (profile) sam_str_replace(&u->profile, profile);
            if (home_dir_drive) sam_str_replace(&u->home_dir_drive, home_dir_drive);
            u->password_expired = password_expired;
        }
        break;
    }
    case 21:
        u->password_set_sec = sam_now_seconds();
        break;
    case 1003:
    {
        const USER_INFO_1003 *ui = (const USER_INFO_1003 *)buf;
        if (ui->usri1003_password)
        {
            SIZE_T pwlen = wcslen(ui->usri1003_password);
            if (pwlen > PWLEN || pwlen < g_sam.modals.min_passwd_len)
            {
                status = NERR_PasswordTooShort;
                break;
            }
            sam_password_replace(&u->password, ui->usri1003_password);
            u->password_set_sec = sam_now_seconds();
        }
        break;
    }
    case 1005:
    {
        const USER_INFO_1005 *ui = (const USER_INFO_1005 *)buf;
        if (ui->usri1005_priv != sam_compute_user_priv(u))
        {
            if (parm_err) *parm_err = USER_PRIV_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        break;
    }
    case 1006:
    {
        const USER_INFO_1006 *ui = (const USER_INFO_1006 *)buf;
        if (ui->usri1006_home_dir) sam_str_replace(&u->home_dir, ui->usri1006_home_dir);
        break;
    }
    case 1007:
    {
        const USER_INFO_1007 *ui = (const USER_INFO_1007 *)buf;
        if (ui->usri1007_comment) sam_str_replace(&u->comment, ui->usri1007_comment);
        break;
    }
    case 1008:
    {
        const USER_INFO_1008 *ui = (const USER_INFO_1008 *)buf;
        DWORD flags = ui->usri1008_flags;
        status = validate_user_flags(&flags, parm_err);
        if (status == NERR_Success)
            u->flags = flags;
        break;
    }
    case 1009:
    {
        const USER_INFO_1009 *ui = (const USER_INFO_1009 *)buf;
        if (ui->usri1009_script_path) sam_str_replace(&u->script_path, ui->usri1009_script_path);
        break;
    }
    case 1010:
    {
        const USER_INFO_1010 *ui = (const USER_INFO_1010 *)buf;
        if ((ui->usri1010_auth_flags & ~0x0Fu) ||
            ui->usri1010_auth_flags != sam_compute_user_auth_flags(u))
        {
            if (parm_err) *parm_err = USER_AUTH_FLAGS_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        break;
    }
    case 1011:
    {
        const USER_INFO_1011 *ui = (const USER_INFO_1011 *)buf;
        if (ui->usri1011_full_name) sam_str_replace(&u->full_name, ui->usri1011_full_name);
        break;
    }
    case 1012:
    {
        const USER_INFO_1012 *ui = (const USER_INFO_1012 *)buf;
        if (ui->usri1012_usr_comment) sam_str_replace(&u->usr_comment, ui->usri1012_usr_comment);
        break;
    }
    case 1013:
    {
        const USER_INFO_1013 *ui = (const USER_INFO_1013 *)buf;
        if (ui->usri1013_parms) sam_str_replace(&u->parms, ui->usri1013_parms);
        break;
    }
    case 1014:
    {
        const USER_INFO_1014 *ui = (const USER_INFO_1014 *)buf;
        if (ui->usri1014_workstations) sam_str_replace(&u->workstations, ui->usri1014_workstations);
        break;
    }
    case 1017:
    {
        const USER_INFO_1017 *ui = (const USER_INFO_1017 *)buf;
        u->acct_expires = ui->usri1017_acct_expires;
        break;
    }
    case 1018:
    {
        const USER_INFO_1018 *ui = (const USER_INFO_1018 *)buf;
        if (ui->usri1018_max_storage != USER_MAXSTORAGE_UNLIMITED)
        {
            if (parm_err) *parm_err = USER_MAX_STORAGE_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        else
            u->max_storage = ui->usri1018_max_storage;
        break;
    }
    case 1020:
    {
        const USER_INFO_1020 *ui = (const USER_INFO_1020 *)buf;
        if (ui->usri1020_logon_hours)
        {
            if (ui->usri1020_units_per_week != UNITS_PER_WEEK)
            {
                if (parm_err) *parm_err = USER_UNITS_PER_WEEK_PARMNUM;
                status = ERROR_INVALID_PARAMETER;
                break;
            }
            u->units_per_week = ui->usri1020_units_per_week;
            memcpy(u->logon_hours, ui->usri1020_logon_hours, sizeof(u->logon_hours));
        }
        break;
    }
    case 1024:
    {
        const USER_INFO_1024 *ui = (const USER_INFO_1024 *)buf;
        if (ui->usri1024_country_code > 0xFFFF)
        {
            if (parm_err) *parm_err = USER_COUNTRY_CODE_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        else
            u->country_code = ui->usri1024_country_code;
        break;
    }
    case 1025:
    {
        const USER_INFO_1025 *ui = (const USER_INFO_1025 *)buf;
        if (ui->usri1025_code_page > 0xFFFF)
        {
            if (parm_err) *parm_err = USER_CODE_PAGE_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        else
            u->code_page = ui->usri1025_code_page;
        break;
    }
    case 1051:
    {
        const USER_INFO_1051 *ui = (const USER_INFO_1051 *)buf;
        if (!sam_find_group_by_rid(ui->usri1051_primary_group_id))
        {
            if (parm_err) *parm_err = USER_PRIMARY_GROUP_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        else
            u->primary_group_id = ui->usri1051_primary_group_id;
        break;
    }
    case 1052:
    {
        const USER_INFO_1052 *ui = (const USER_INFO_1052 *)buf;
        if (ui->usri1052_profile) sam_str_replace(&u->profile, ui->usri1052_profile);
        break;
    }
    case 1053:
    {
        const USER_INFO_1053 *ui = (const USER_INFO_1053 *)buf;
        if (ui->usri1053_home_dir_drive) sam_str_replace(&u->home_dir_drive, ui->usri1053_home_dir_drive);
        break;
    }
    default:
        if (parm_err) *parm_err = PARM_ERROR_UNKNOWN;
        status = ERROR_INVALID_PARAMETER;
        break;
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserChangePassword (samcli.@)
 */
NET_API_STATUS WINAPI NetUserChangePassword(LPCWSTR domainname, LPCWSTR username,
                                            LPCWSTR oldpassword, LPCWSTR newpassword)
{
    WCHAR sam_buf[UNLEN + DNLEN + 2];
    WCHAR resolved_dom[256] = { 0 };
    WCHAR resolved_user[UNLEN + 1] = { 0 };
    LPCWSTR eff_dom = domainname;
    LPCWSTR eff_user = username;
    struct sam_user *u;
    BOOL is_local = FALSE;

    TRACE("(%s, %s, ..., ...)\n", debugstr_w(domainname), debugstr_w(username));

    if (!oldpassword || !newpassword)
        return ERROR_INVALID_PARAMETER;

    if (!eff_dom || !eff_user)
    {
        ULONG sz = ARRAY_SIZE(sam_buf);
        if (GetUserNameExW(NameSamCompatible, sam_buf, &sz))
        {
            WCHAR *slash = wcschr(sam_buf, '\\');
            if (slash)
            {
                *slash = 0;
                lstrcpynW(resolved_dom, sam_buf, ARRAY_SIZE(resolved_dom));
                lstrcpynW(resolved_user, slash + 1, ARRAY_SIZE(resolved_user));
            }
            else
            {
                lstrcpynW(resolved_user, sam_buf, ARRAY_SIZE(resolved_user));
            }
        }
        else
        {
            DWORD usz = ARRAY_SIZE(resolved_user);
            GetUserNameW(resolved_user, &usz);
        }
        if (!eff_dom) eff_dom = resolved_dom;
        if (!eff_user) eff_user = resolved_user;
    }

    if (wcslen(oldpassword) >= 64 || wcslen(newpassword) >= 64)
        return ERROR_PASSWORD_RESTRICTION;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    if (!eff_dom || !eff_dom[0] ||
        sam_validate_servername(eff_dom) == NERR_Success ||
        !wcsicmp(eff_dom, g_sam.account_domain_name))
    {
        is_local = TRUE;
    }

    if (!is_local)
    {
        sam_unlock();
        return NERR_DCNotFound;
    }

    u = sam_find_user_by_name(eff_user);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (wcscmp(u->password, oldpassword) != 0)
    {
        sam_unlock();
        return ERROR_INVALID_PASSWORD;
    }

    if (u->flags & UF_PASSWD_CANT_CHANGE)
    {
        sam_unlock();
        return ERROR_ACCESS_DENIED;
    }

    if (wcslen(newpassword) < g_sam.modals.min_passwd_len)
    {
        sam_unlock();
        return NERR_PasswordTooShort;
    }

    sam_password_replace(&u->password, newpassword);
    u->password_set_sec = sam_now_seconds();
    u->password_expired = 0;

    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetUserGetGroups (samcli.@)
 */
NET_API_STATUS WINAPI NetUserGetGroups(LPCWSTR servername, LPCWSTR username, DWORD level,
                                       LPBYTE *bufptr, DWORD prefmaxlen,
                                       LPDWORD entriesread, LPDWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_user *u;
    struct sam_group *g, **matches = NULL;
    DWORD total = 0, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p, %lu, %p, %p)\n", debugstr_w(servername), debugstr_w(username),
          level, bufptr, prefmaxlen, entriesread, totalentries);

    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    if (level != 0 && level != 1)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    struct_sz = (level == 0) ? sizeof(GROUP_USERS_INFO_0) : sizeof(GROUP_USERS_INFO_1);

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
    {
        if (sam_group_has_rid(g, u->rid))
            total++;
    }

    if (total == 0)
    {
        sam_unlock();
        return NERR_Success;
    }

    matches = HeapAlloc(GetProcessHeap(), 0, total * sizeof(*matches));
    if (!matches)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
    {
        if (sam_group_has_rid(g, u->rid))
            matches[i++] = g;
    }

    for (i = 0; i < total; i++)
    {
        SIZE_T entry_sz = struct_sz + sam_wstr_bytes(matches[i]->name);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = total;
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;
    for (i = 0; i < count; i++)
    {
        if (level == 0)
        {
            GROUP_USERS_INFO_0 *gi = (GROUP_USERS_INFO_0 *)(buf + i * struct_sz);
            gi->grui0_name = sam_pack_wstr(&cursor, matches[i]->name);
        }
        else
        {
            GROUP_USERS_INFO_1 *gi = (GROUP_USERS_INFO_1 *)(buf + i * struct_sz);
            gi->grui1_name = sam_pack_wstr(&cursor, matches[i]->name);
            gi->grui1_attributes = matches[i]->attributes;
        }
    }

    *bufptr = buf;
    *entriesread = count;
    *totalentries = total;
    status = (count < total) ? ERROR_MORE_DATA : NERR_Success;

    HeapFree(GetProcessHeap(), 0, matches);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserSetGroups (samcli.@)
 */
NET_API_STATUS WINAPI NetUserSetGroups(LPCWSTR servername, LPCWSTR username, DWORD level,
                                       LPBYTE buf, DWORD num_entries)
{
    NET_API_STATUS status;
    struct sam_user *u;
    struct sam_group *g, **targets = NULL;
    DWORD i;

    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(servername), debugstr_w(username),
          level, buf, num_entries);

    if (level != 0 && level != 1)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (num_entries > 0 && !buf)
        return ERROR_INVALID_PARAMETER;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (num_entries > 0)
    {
        if ((SIZE_T)num_entries > ~(SIZE_T)0 / sizeof(*targets))
        {
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        targets = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)num_entries * sizeof(*targets));
        if (!targets)
        {
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        for (i = 0; i < num_entries; i++)
        {
            LPCWSTR gname = (level == 0)
                ? ((const GROUP_USERS_INFO_0 *)buf)[i].grui0_name
                : ((const GROUP_USERS_INFO_1 *)buf)[i].grui1_name;
            targets[i] = sam_find_group_by_name(gname);
            if (!targets[i])
            {
                HeapFree(GetProcessHeap(), 0, targets);
                sam_unlock();
                return NERR_GroupNotFound;
            }
        }
    }

    /* Add user to all requested groups first */
    for (i = 0; i < num_entries; i++)
    {
        if (!sam_group_add_rid(targets[i], u->rid))
        {
            HeapFree(GetProcessHeap(), 0, targets);
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
    }

    /* Remove user from groups not in the requested set (keeping primary group if needed) */
    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
    {
        BOOL keep = FALSE;
        for (i = 0; i < num_entries; i++)
        {
            if (targets[i] == g)
            {
                keep = TRUE;
                break;
            }
        }
        if (!keep)
            sam_group_remove_rid(g, u->rid);
    }

    HeapFree(GetProcessHeap(), 0, targets);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetUserGetLocalGroups (samcli.@)
 */
NET_API_STATUS WINAPI NetUserGetLocalGroups(LPCWSTR servername, LPCWSTR username, DWORD level,
                                            DWORD flags, LPBYTE *bufptr, DWORD prefmaxlen,
                                            LPDWORD entriesread, LPDWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_user *u;
    struct sam_localgroup *lg, **matches = NULL;
    LPCWSTR eff_name = username;
    const WCHAR *slash;
    DWORD total = 0, count = 0, i;
    SIZE_T used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, 0x%lx, %p, %lu, %p, %p)\n", debugstr_w(servername), debugstr_w(username),
          level, flags, bufptr, prefmaxlen, entriesread, totalentries);

    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    if (flags & ~LG_INCLUDE_INDIRECT)
        return ERROR_INVALID_PARAMETER;

    if (level != 0)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!username || !username[0])
        return NERR_UserNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    slash = wcschr(username, '\\');
    if (slash)
    {
        WCHAR dom[256];
        SIZE_T dlen = slash - username;
        if (dlen < ARRAY_SIZE(dom))
        {
            memcpy(dom, username, dlen * sizeof(WCHAR));
            dom[dlen] = 0;
            if (!wcsicmp(dom, g_sam.account_domain_name) ||
                sam_validate_servername(dom) == NERR_Success)
            {
                eff_name = slash + 1;
            }
        }
    }

    u = sam_find_user_by_name(eff_name);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        BOOL member = sam_localgroup_has_sid(lg, u->sid);
        if (!member && (flags & LG_INCLUDE_INDIRECT))
        {
            struct sam_group *g;
            LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
            {
                if (sam_group_has_rid(g, u->rid) && sam_localgroup_has_sid(lg, g->sid))
                {
                    member = TRUE;
                    break;
                }
            }
        }
        if (member) total++;
    }

    if (total == 0)
    {
        sam_unlock();
        return NERR_Success;
    }

    matches = HeapAlloc(GetProcessHeap(), 0, total * sizeof(*matches));
    if (!matches)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        BOOL member = sam_localgroup_has_sid(lg, u->sid);
        if (!member && (flags & LG_INCLUDE_INDIRECT))
        {
            struct sam_group *g;
            LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
            {
                if (sam_group_has_rid(g, u->rid) && sam_localgroup_has_sid(lg, g->sid))
                {
                    member = TRUE;
                    break;
                }
            }
        }
        if (member) matches[i++] = lg;
    }

    for (i = 0; i < total; i++)
    {
        SIZE_T entry_sz = sizeof(LOCALGROUP_USERS_INFO_0) + sam_wstr_bytes(matches[i]->name);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = total;
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, matches);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * sizeof(LOCALGROUP_USERS_INFO_0);
    for (i = 0; i < count; i++)
    {
        LOCALGROUP_USERS_INFO_0 *li = (LOCALGROUP_USERS_INFO_0 *)(buf + i * sizeof(LOCALGROUP_USERS_INFO_0));
        li->lgrui0_name = sam_pack_wstr(&cursor, matches[i]->name);
    }

    *bufptr = buf;
    *entriesread = count;
    *totalentries = total;
    status = (count < total) ? ERROR_MORE_DATA : NERR_Success;

    HeapFree(GetProcessHeap(), 0, matches);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserModalsGet (samcli.@)
 */
NET_API_STATUS WINAPI NetUserModalsGet(LPCWSTR servername, DWORD level, LPBYTE *bufptr)
{
    NET_API_STATUS status;
    BYTE *buf, *cursor;

    TRACE("(%s, %lu, %p)\n", debugstr_w(servername), level, bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    if (level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    switch (level)
    {
    case 0:
    {
        USER_MODALS_INFO_0 *m;
        status = NetApiBufferAllocate(sizeof(*m), (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            m = (USER_MODALS_INFO_0 *)buf;
            m->usrmod0_min_passwd_len = g_sam.modals.min_passwd_len;
            m->usrmod0_max_passwd_age = g_sam.modals.max_passwd_age;
            m->usrmod0_min_passwd_age = g_sam.modals.min_passwd_age;
            m->usrmod0_force_logoff = g_sam.modals.force_logoff;
            m->usrmod0_password_hist_len = g_sam.modals.password_hist_len;
            *bufptr = buf;
        }
        break;
    }
    case 1:
    {
        SIZE_T sz = sizeof(USER_MODALS_INFO_1) + sam_wstr_bytes(g_sam.modals.primary);
        status = NetApiBufferAllocate(sz, (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            USER_MODALS_INFO_1 *m = (USER_MODALS_INFO_1 *)buf;
            cursor = buf + sizeof(*m);
            m->usrmod1_role = g_sam.modals.role;
            m->usrmod1_primary = sam_pack_wstr(&cursor, g_sam.modals.primary);
            *bufptr = buf;
        }
        break;
    }
    case 2:
    {
        SIZE_T sz = sizeof(USER_MODALS_INFO_2) + sam_wstr_bytes(g_sam.account_domain_name) +
                    sizeof(DWORD) + GetLengthSid(g_sam.account_domain_sid);
        status = NetApiBufferAllocate(sz, (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            USER_MODALS_INFO_2 *m = (USER_MODALS_INFO_2 *)buf;
            cursor = buf + sizeof(*m);
            m->usrmod2_domain_name = sam_pack_wstr(&cursor, g_sam.account_domain_name);
            m->usrmod2_domain_id = sam_pack_sid(buf, &cursor, g_sam.account_domain_sid);
            *bufptr = buf;
        }
        break;
    }
    case 3:
    {
        USER_MODALS_INFO_3 *m;
        status = NetApiBufferAllocate(sizeof(*m), (LPVOID *)&buf);
        if (status == NERR_Success)
        {
            m = (USER_MODALS_INFO_3 *)buf;
            m->usrmod3_lockout_duration = g_sam.modals.lockout_duration;
            m->usrmod3_lockout_observation_window = g_sam.modals.lockout_observation_window;
            m->usrmod3_lockout_threshold = g_sam.modals.lockout_threshold;
            *bufptr = buf;
        }
        break;
    }
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetUserModalsSet (samcli.@)
 */
NET_API_STATUS WINAPI NetUserModalsSet(LPCWSTR servername, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    struct sam_modals next_modals;
    WCHAR *new_primary = NULL;
    WCHAR new_domain[MAX_COMPUTERNAME_LENGTH + 1];
    BOOL update_domain = FALSE;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(servername), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level > 3 && (level < 1001 || level > 1007))
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    next_modals = g_sam.modals;

    switch (level)
    {
    case 0:
    {
        const USER_MODALS_INFO_0 *m = (const USER_MODALS_INFO_0 *)buf;
        if (m->usrmod0_min_passwd_len > 0xFFFF)
        {
            if (parm_err) *parm_err = MODALS_MIN_PASSWD_LEN_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        if (m->usrmod0_password_hist_len > 0xFFFF)
        {
            if (parm_err) *parm_err = MODALS_PASSWD_HIST_LEN_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.min_passwd_len = m->usrmod0_min_passwd_len;
        next_modals.max_passwd_age = m->usrmod0_max_passwd_age;
        next_modals.min_passwd_age = m->usrmod0_min_passwd_age;
        next_modals.force_logoff = m->usrmod0_force_logoff;
        next_modals.password_hist_len = m->usrmod0_password_hist_len;
        break;
    }
    case 1:
    {
        const USER_MODALS_INFO_1 *m = (const USER_MODALS_INFO_1 *)buf;
        if (m->usrmod1_role != UAS_ROLE_BACKUP && m->usrmod1_role != UAS_ROLE_PRIMARY)
        {
            if (parm_err) *parm_err = MODALS_ROLE_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.role = m->usrmod1_role;
        if (m->usrmod1_primary)
        {
            new_primary = sam_strdup(m->usrmod1_primary);
            if (!new_primary) status = ERROR_NOT_ENOUGH_MEMORY;
        }
        break;
    }
    case 2:
    {
        const USER_MODALS_INFO_2 *m = (const USER_MODALS_INFO_2 *)buf;
        if (!m->usrmod2_domain_name || !m->usrmod2_domain_name[0] ||
            wcslen(m->usrmod2_domain_name) > MAX_COMPUTERNAME_LENGTH)
        {
            if (parm_err) *parm_err = MODALS_DOMAIN_NAME_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        wcscpy(new_domain, m->usrmod2_domain_name);
        update_domain = TRUE;
        break;
    }
    case 3:
    {
        const USER_MODALS_INFO_3 *m = (const USER_MODALS_INFO_3 *)buf;
        if (m->usrmod3_lockout_threshold > 0xFFFF)
        {
            if (parm_err) *parm_err = MODALS_LOCKOUT_THRESHOLD_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.lockout_duration = m->usrmod3_lockout_duration;
        next_modals.lockout_observation_window = m->usrmod3_lockout_observation_window;
        next_modals.lockout_threshold = m->usrmod3_lockout_threshold;
        break;
    }
    case 1001:
    {
        const USER_MODALS_INFO_1001 *m = (const USER_MODALS_INFO_1001 *)buf;
        if (m->usrmod1001_min_passwd_len > 0xFFFF)
        {
            if (parm_err) *parm_err = MODALS_MIN_PASSWD_LEN_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.min_passwd_len = m->usrmod1001_min_passwd_len;
        break;
    }
    case 1002:
    {
        const USER_MODALS_INFO_1002 *m = (const USER_MODALS_INFO_1002 *)buf;
        next_modals.max_passwd_age = m->usrmod1002_max_passwd_age;
        break;
    }
    case 1003:
    {
        const USER_MODALS_INFO_1003 *m = (const USER_MODALS_INFO_1003 *)buf;
        next_modals.min_passwd_age = m->usrmod1003_min_passwd_age;
        break;
    }
    case 1004:
    {
        const USER_MODALS_INFO_1004 *m = (const USER_MODALS_INFO_1004 *)buf;
        next_modals.force_logoff = m->usrmod1004_force_logoff;
        break;
    }
    case 1005:
    {
        const USER_MODALS_INFO_1005 *m = (const USER_MODALS_INFO_1005 *)buf;
        if (m->usrmod1005_password_hist_len > 0xFFFF)
        {
            if (parm_err) *parm_err = MODALS_PASSWD_HIST_LEN_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.password_hist_len = m->usrmod1005_password_hist_len;
        break;
    }
    case 1006:
    {
        const USER_MODALS_INFO_1006 *m = (const USER_MODALS_INFO_1006 *)buf;
        if (m->usrmod1006_role != UAS_ROLE_BACKUP && m->usrmod1006_role != UAS_ROLE_PRIMARY)
        {
            if (parm_err) *parm_err = MODALS_ROLE_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        next_modals.role = m->usrmod1006_role;
        break;
    }
    case 1007:
    {
        const USER_MODALS_INFO_1007 *m = (const USER_MODALS_INFO_1007 *)buf;
        if (m->usrmod1007_primary)
        {
            new_primary = sam_strdup(m->usrmod1007_primary);
            if (!new_primary) status = ERROR_NOT_ENOUGH_MEMORY;
        }
        break;
    }
    }

    if (status == NERR_Success &&
        next_modals.min_passwd_age != 0 &&
        next_modals.max_passwd_age != TIMEQ_FOREVER &&
        next_modals.min_passwd_age >= next_modals.max_passwd_age)
    {
        if (parm_err) *parm_err = MODALS_MIN_PASSWD_AGE_PARMNUM;
        status = ERROR_INVALID_PARAMETER;
    }

    if (status == NERR_Success)
    {
        if (new_primary)
        {
            HeapFree(GetProcessHeap(), 0, g_sam.modals.primary);
            next_modals.primary = new_primary;
        }
        g_sam.modals = next_modals;
        if (update_domain)
            wcscpy(g_sam.account_domain_name, new_domain);
    }
    else
    {
        HeapFree(GetProcessHeap(), 0, new_primary);
    }

    sam_unlock();
    return status;
}

/* Sorted display info helpers */
struct display_item
{
    LPCWSTR name;
    LPCWSTR comment;
    LPCWSTR full_name;
    DWORD flags_or_attrs;
    DWORD rid;
};

static int __cdecl cmp_display_item(const void *a, const void *b)
{
    const struct display_item *da = a;
    const struct display_item *db = b;
    return wcsicmp(da->name, db->name);
}

static NET_API_STATUS collect_display_items(DWORD level, struct display_item **out_items, DWORD *out_count)
{
    struct display_item *items = NULL;
    DWORD count = 0, i = 0;

    *out_items = NULL;
    *out_count = 0;

    if (level == 1 || level == 2)
    {
        DWORD mask = (level == 1) ? UF_NORMAL_ACCOUNT : (UF_WORKSTATION_TRUST_ACCOUNT | UF_SERVER_TRUST_ACCOUNT);
        struct sam_user *u;

        LIST_FOR_EACH_ENTRY(u, &g_sam.users, struct sam_user, entry)
        {
            if (u->flags & mask) count++;
        }
        if (count == 0) return NERR_Success;

        items = HeapAlloc(GetProcessHeap(), 0, count * sizeof(*items));
        if (!items) return ERROR_NOT_ENOUGH_MEMORY;

        LIST_FOR_EACH_ENTRY(u, &g_sam.users, struct sam_user, entry)
        {
            if (u->flags & mask)
            {
                items[i].name = u->name;
                items[i].comment = u->comment;
                items[i].full_name = u->full_name;
                items[i].flags_or_attrs = u->flags;
                items[i].rid = u->rid;
                i++;
            }
        }
    }
    else if (level == 3)
    {
        struct sam_group *g;

        LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
            count++;
        if (count == 0) return NERR_Success;

        items = HeapAlloc(GetProcessHeap(), 0, count * sizeof(*items));
        if (!items) return ERROR_NOT_ENOUGH_MEMORY;

        LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
        {
            items[i].name = g->name;
            items[i].comment = g->comment;
            items[i].full_name = L"";
            items[i].flags_or_attrs = g->attributes;
            items[i].rid = g->rid;
            i++;
        }
    }

    qsort(items, count, sizeof(*items), cmp_display_item);
    *out_items = items;
    *out_count = count;
    return NERR_Success;
}

/***********************************************************************
 * NetQueryDisplayInformation (samcli.@)
 */
NET_API_STATUS WINAPI NetQueryDisplayInformation(LPCWSTR servername, DWORD level, DWORD index,
                                                 DWORD entriesrequested, DWORD preferredmaximumlength,
                                                 LPDWORD returnedentrycount, PVOID *sortedbuffer)
{
    NET_API_STATUS status;
    struct display_item *items = NULL;
    DWORD total = 0, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %lu, %lu, %lu, %lu, %p, %p)\n", debugstr_w(servername), level, index,
          entriesrequested, preferredmaximumlength, returnedentrycount, sortedbuffer);

    if (returnedentrycount) *returnedentrycount = 0;
    if (sortedbuffer) *sortedbuffer = NULL;

    if (!returnedentrycount || !sortedbuffer)
        return ERROR_INVALID_PARAMETER;

    if (level < 1 || level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    struct_sz = (level == 1) ? sizeof(NET_DISPLAY_USER)
              : (level == 2) ? sizeof(NET_DISPLAY_MACHINE)
                             : sizeof(NET_DISPLAY_GROUP);

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    status = collect_display_items(level, &items, &total);
    if (status != NERR_Success)
    {
        sam_unlock();
        return status;
    }

    if (index >= total || entriesrequested == 0)
    {
        HeapFree(GetProcessHeap(), 0, items);
        sam_unlock();
        return (index < total && entriesrequested == 0) ? ERROR_MORE_DATA : NERR_Success;
    }

    for (i = index; i < total && count < entriesrequested; i++)
    {
        SIZE_T entry_sz = struct_sz + sam_wstr_bytes(items[i].name) + sam_wstr_bytes(items[i].comment);
        if (level == 1)
            entry_sz += sam_wstr_bytes(items[i].full_name);

        if (count > 0 && preferredmaximumlength != MAX_PREFERRED_LENGTH &&
            used_sz + entry_sz > preferredmaximumlength)
            break;

        used_sz += entry_sz;
        count++;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, items);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;

    for (i = 0; i < count; i++)
    {
        const struct display_item *it = &items[index + i];
        DWORD next_idx = index + i + 1;

        if (level == 1)
        {
            NET_DISPLAY_USER *du = (NET_DISPLAY_USER *)(buf + i * struct_sz);
            du->usri1_name = sam_pack_wstr(&cursor, it->name);
            du->usri1_comment = sam_pack_wstr(&cursor, it->comment);
            du->usri1_flags = it->flags_or_attrs;
            du->usri1_full_name = sam_pack_wstr(&cursor, it->full_name);
            du->usri1_user_id = it->rid;
            du->usri1_next_index = next_idx;
        }
        else if (level == 2)
        {
            NET_DISPLAY_MACHINE *dm = (NET_DISPLAY_MACHINE *)(buf + i * struct_sz);
            dm->usri2_name = sam_pack_wstr(&cursor, it->name);
            dm->usri2_comment = sam_pack_wstr(&cursor, it->comment);
            dm->usri2_flags = it->flags_or_attrs;
            dm->usri2_user_id = it->rid;
            dm->usri2_next_index = next_idx;
        }
        else
        {
            NET_DISPLAY_GROUP *dg = (NET_DISPLAY_GROUP *)(buf + i * struct_sz);
            dg->grpi3_name = sam_pack_wstr(&cursor, it->name);
            dg->grpi3_comment = sam_pack_wstr(&cursor, it->comment);
            dg->grpi3_group_id = it->rid;
            dg->grpi3_attributes = it->flags_or_attrs;
            dg->grpi3_next_index = next_idx;
        }
    }

    *returnedentrycount = count;
    *sortedbuffer = buf;
    status = (index + count < total) ? ERROR_MORE_DATA : NERR_Success;

    HeapFree(GetProcessHeap(), 0, items);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetGetDisplayInformationIndex (samcli.@)
 */
NET_API_STATUS WINAPI NetGetDisplayInformationIndex(LPCWSTR servername, DWORD level,
                                                    LPCWSTR prefix, LPDWORD index)
{
    NET_API_STATUS status;
    struct display_item *items = NULL;
    DWORD total = 0, i;

    TRACE("(%s, %lu, %s, %p)\n", debugstr_w(servername), level, debugstr_w(prefix), index);

    if (!index) return ERROR_INVALID_PARAMETER;
    *index = 0;

    if (level < 1 || level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    status = collect_display_items(level, &items, &total);
    if (status != NERR_Success)
    {
        sam_unlock();
        return status;
    }

    if (!prefix || !prefix[0])
    {
        *index = 0;
    }
    else
    {
        for (i = 0; i < total; i++)
        {
            if (wcsicmp(items[i].name, prefix) >= 0)
                break;
        }
        *index = i;
    }

    HeapFree(GetProcessHeap(), 0, items);
    sam_unlock();
    return NERR_Success;
}

static ULONGLONG filetime_to_ull(const FILETIME *ft)
{
    return ((ULONGLONG)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
}

/***********************************************************************
 * NetValidatePasswordPolicy (samcli.@)
 */
NET_API_STATUS WINAPI NetValidatePasswordPolicy(LPCWSTR servername, LPVOID qualifier,
                                                NET_VALIDATE_PASSWORD_TYPE validationtype,
                                                LPVOID inputarg, LPVOID *outputarg)
{
    NET_API_STATUS status;
    NET_VALIDATE_OUTPUT_ARG *out;
    FILETIME now_ft;
    ULONGLONG now_ull;
    struct sam_modals modals;

    TRACE("(%s, %p, %u, %p, %p)\n", debugstr_w(servername), qualifier, validationtype,
          inputarg, outputarg);

    if (outputarg) *outputarg = NULL;

    if (qualifier != NULL || !outputarg || !inputarg)
        return ERROR_INVALID_PARAMETER;

    if (validationtype != NetValidateAuthentication &&
        validationtype != NetValidatePasswordChange &&
        validationtype != NetValidatePasswordReset)
        return ERROR_INVALID_PARAMETER;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    modals = g_sam.modals;
    sam_unlock();

    status = NetApiBufferAllocate(sizeof(*out), (LPVOID *)&out);
    if (status != NERR_Success)
        return status;
    memset(out, 0, sizeof(*out));

    GetSystemTimeAsFileTime(&now_ft);
    now_ull = filetime_to_ull(&now_ft);

    switch (validationtype)
    {
    case NetValidateAuthentication:
    {
        const NET_VALIDATE_AUTHENTICATION_INPUT_ARG *in = inputarg;
        const NET_VALIDATE_PERSISTED_FIELDS *pf = &in->InputPersistedFields;
        BOOL locked_out = FALSE;

        if (modals.lockout_threshold > 0 &&
            (pf->PresentFields & NET_VALIDATE_LOCKOUT_TIME) &&
            filetime_to_ull(&pf->LockoutTime) != 0)
        {
            ULONGLONG lock_ull = filetime_to_ull(&pf->LockoutTime);
            ULONGLONG dur_ticks = (ULONGLONG)modals.lockout_duration * 10000000ULL;
            if (modals.lockout_duration == TIMEQ_FOREVER ||
                (now_ull >= lock_ull && (now_ull - lock_ull) < dur_ticks))
            {
                locked_out = TRUE;
            }
        }

        if (locked_out)
        {
            out->ValidationStatus = ERROR_ACCOUNT_LOCKED_OUT;
        }
        else if (!in->PasswordMatched)
        {
            ULONG bad_cnt = (pf->PresentFields & NET_VALIDATE_BAD_PASSWORD_COUNT) ? pf->BadPasswordCount : 0;
            if ((pf->PresentFields & NET_VALIDATE_BAD_PASSWORD_TIME) &&
                modals.lockout_observation_window != 0 &&
                modals.lockout_observation_window != TIMEQ_FOREVER)
            {
                ULONGLONG last_bad = filetime_to_ull(&pf->BadPasswordTime);
                ULONGLONG obs_ticks = (ULONGLONG)modals.lockout_observation_window * 10000000ULL;
                if (now_ull > last_bad && (now_ull - last_bad) > obs_ticks)
                    bad_cnt = 0;
            }
            bad_cnt++;
            out->ChangedPersistedFields.PresentFields |=
                NET_VALIDATE_BAD_PASSWORD_COUNT | NET_VALIDATE_BAD_PASSWORD_TIME;
            out->ChangedPersistedFields.BadPasswordCount = bad_cnt;
            out->ChangedPersistedFields.BadPasswordTime = now_ft;

            if (modals.lockout_threshold > 0 && bad_cnt >= modals.lockout_threshold)
            {
                out->ChangedPersistedFields.PresentFields |= NET_VALIDATE_LOCKOUT_TIME;
                out->ChangedPersistedFields.LockoutTime = now_ft;
                out->ValidationStatus = ERROR_ACCOUNT_LOCKED_OUT;
            }
            else
            {
                out->ValidationStatus = ERROR_INVALID_PASSWORD;
            }
        }
        else
        {
            if ((pf->PresentFields & NET_VALIDATE_PASSWORD_LAST_SET) &&
                modals.max_passwd_age != TIMEQ_FOREVER &&
                modals.max_passwd_age != 0 &&
                filetime_to_ull(&pf->PasswordLastSet) != 0)
            {
                ULONGLONG set_ull = filetime_to_ull(&pf->PasswordLastSet);
                ULONGLONG max_ticks = (ULONGLONG)modals.max_passwd_age * 10000000ULL;
                if (now_ull > set_ull && (now_ull - set_ull) >= max_ticks)
                {
                    out->ValidationStatus = ERROR_PASSWORD_EXPIRED;
                    break;
                }
            }
            if ((pf->PresentFields & NET_VALIDATE_BAD_PASSWORD_COUNT) && pf->BadPasswordCount != 0)
            {
                out->ChangedPersistedFields.PresentFields |= NET_VALIDATE_BAD_PASSWORD_COUNT;
                out->ChangedPersistedFields.BadPasswordCount = 0;
            }
            out->ValidationStatus = NERR_Success;
        }
        break;
    }
    case NetValidatePasswordChange:
    case NetValidatePasswordReset:
    {
        const NET_VALIDATE_PERSISTED_FIELDS *pf;
        LPCWSTR clear_pw;
        const NET_VALIDATE_PASSWORD_HASH *new_hash;
        BOOLEAN pw_match = TRUE;

        if (validationtype == NetValidatePasswordChange)
        {
            const NET_VALIDATE_PASSWORD_CHANGE_INPUT_ARG *in = inputarg;
            pf = &in->InputPersistedFields;
            clear_pw = in->ClearPassword;
            new_hash = &in->HashedPassword;
            pw_match = in->PasswordMatch;
        }
        else
        {
            const NET_VALIDATE_PASSWORD_RESET_INPUT_ARG *in = inputarg;
            pf = &in->InputPersistedFields;
            clear_pw = in->ClearPassword;
            new_hash = &in->HashedPassword;
        }

        if (validationtype == NetValidatePasswordChange && !pw_match)
        {
            out->ValidationStatus = ERROR_INVALID_PASSWORD;
            break;
        }

        if (validationtype == NetValidatePasswordChange &&
            modals.min_passwd_age != 0 &&
            (pf->PresentFields & NET_VALIDATE_PASSWORD_LAST_SET) &&
            filetime_to_ull(&pf->PasswordLastSet) != 0)
        {
            ULONGLONG set_ull = filetime_to_ull(&pf->PasswordLastSet);
            ULONGLONG min_ticks = (ULONGLONG)modals.min_passwd_age * 10000000ULL;
            if (now_ull >= set_ull && (now_ull - set_ull) < min_ticks)
            {
                out->ValidationStatus = NERR_PasswordTooRecent;
                break;
            }
        }

        if (clear_pw)
        {
            SIZE_T len = wcslen(clear_pw);
            if (len < modals.min_passwd_len)
            {
                out->ValidationStatus = NERR_PasswordTooShort;
                break;
            }
            if (len > PWLEN)
            {
                out->ValidationStatus = ERROR_PASSWORD_RESTRICTION;
                break;
            }
        }
        else if (modals.min_passwd_len > 0)
        {
            out->ValidationStatus = NERR_PasswordTooShort;
            break;
        }

        out->ChangedPersistedFields.PresentFields |= NET_VALIDATE_PASSWORD_LAST_SET;
        out->ChangedPersistedFields.PasswordLastSet = now_ft;

        if (modals.password_hist_len > 0 && new_hash->Length > 0 && new_hash->Hash)
        {
            ULONG hist_cap = modals.password_hist_len;
            ULONG old_len = (pf->PresentFields & NET_VALIDATE_PASSWORD_HISTORY) ? pf->PasswordHistoryLength : 0;
            ULONG new_len = (old_len >= hist_cap) ? hist_cap : (old_len + 1);
            PNET_VALIDATE_PASSWORD_HASH arr = NULL;

            if ((SIZE_T)new_len <= ~(SIZE_T)0 / sizeof(*arr))
                arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)new_len * sizeof(*arr));
            if (arr)
            {
                ULONG idx;
                arr[0].Hash = HeapAlloc(GetProcessHeap(), 0, new_hash->Length);
                if (arr[0].Hash)
                {
                    arr[0].Length = new_hash->Length;
                    memcpy(arr[0].Hash, new_hash->Hash, new_hash->Length);
                }
                for (idx = 1; idx < new_len && pf->PasswordHistory; idx++)
                {
                    ULONG src = idx - 1;
                    if (pf->PasswordHistory[src].Length && pf->PasswordHistory[src].Hash)
                    {
                        arr[idx].Hash = HeapAlloc(GetProcessHeap(), 0, pf->PasswordHistory[src].Length);
                        if (arr[idx].Hash)
                        {
                            arr[idx].Length = pf->PasswordHistory[src].Length;
                            memcpy(arr[idx].Hash, pf->PasswordHistory[src].Hash, arr[idx].Length);
                        }
                    }
                }
                out->ChangedPersistedFields.PresentFields |=
                    NET_VALIDATE_PASSWORD_HISTORY | NET_VALIDATE_PASSWORD_HISTORY_LENGTH;
                out->ChangedPersistedFields.PasswordHistoryLength = new_len;
                out->ChangedPersistedFields.PasswordHistory = arr;
            }
        }

        out->ValidationStatus = NERR_Success;
        break;
    }
    }

    *outputarg = out;
    return NERR_Success;
}

/***********************************************************************
 * NetValidatePasswordPolicyFree (samcli.@)
 */
NET_API_STATUS WINAPI NetValidatePasswordPolicyFree(LPVOID *outputarg)
{
    NET_VALIDATE_OUTPUT_ARG *p;
    ULONG i;

    TRACE("(%p)\n", outputarg);

    if (!outputarg || !*outputarg)
        return NERR_Success;

    p = (NET_VALIDATE_OUTPUT_ARG *)*outputarg;
    if (p->ChangedPersistedFields.PasswordHistory)
    {
        for (i = 0; i < p->ChangedPersistedFields.PasswordHistoryLength; i++)
        {
            if (p->ChangedPersistedFields.PasswordHistory[i].Hash)
            {
                SecureZeroMemory(p->ChangedPersistedFields.PasswordHistory[i].Hash,
                                 p->ChangedPersistedFields.PasswordHistory[i].Length);
                HeapFree(GetProcessHeap(), 0, p->ChangedPersistedFields.PasswordHistory[i].Hash);
            }
        }
        HeapFree(GetProcessHeap(), 0, p->ChangedPersistedFields.PasswordHistory);
    }

    NetApiBufferFree(p);
    *outputarg = NULL;
    return NERR_Success;
}
