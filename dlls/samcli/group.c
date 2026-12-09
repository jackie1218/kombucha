/*
 * Global Group and Local Group (Alias) APIs for samcli.dll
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

#include "samcli_private.h"

WINE_DEFAULT_DEBUG_CHANNEL(samcli);

static BOOL is_reserved_global_group_name(LPCWSTR name)
{
    if (!name) return FALSE;
    return !wcsicmp(name, L"users") ||
           !wcsicmp(name, L"guests") ||
           !wcsicmp(name, L"admins") ||
           !wcsicmp(name, L"local");
}

static SIZE_T group_info_struct_size(DWORD level)
{
    switch (level)
    {
    case 0: return sizeof(GROUP_INFO_0);
    case 1: return sizeof(GROUP_INFO_1);
    case 2: return sizeof(GROUP_INFO_2);
    case 3: return sizeof(GROUP_INFO_3);
    default: return 0;
    }
}

static SIZE_T group_info_var_size(const struct sam_group *g, DWORD level)
{
    SIZE_T sz = sam_wstr_bytes(g->name);
    if (level >= 1) sz += sam_wstr_bytes(g->comment);
    if (level == 3) sz += sizeof(DWORD) + GetLengthSid(g->sid);
    return sz;
}

static void group_info_pack(const struct sam_group *g, DWORD level, BYTE *base, void *entry, BYTE **cursor)
{
    switch (level)
    {
    case 0:
    {
        GROUP_INFO_0 *gi = entry;
        gi->grpi0_name = sam_pack_wstr(cursor, g->name);
        break;
    }
    case 1:
    {
        GROUP_INFO_1 *gi = entry;
        gi->grpi1_name = sam_pack_wstr(cursor, g->name);
        gi->grpi1_comment = sam_pack_wstr(cursor, g->comment);
        break;
    }
    case 2:
    {
        GROUP_INFO_2 *gi = entry;
        gi->grpi2_name = sam_pack_wstr(cursor, g->name);
        gi->grpi2_comment = sam_pack_wstr(cursor, g->comment);
        gi->grpi2_group_id = g->rid;
        gi->grpi2_attributes = g->attributes;
        break;
    }
    case 3:
    {
        GROUP_INFO_3 *gi = entry;
        gi->grpi3_name = sam_pack_wstr(cursor, g->name);
        gi->grpi3_comment = sam_pack_wstr(cursor, g->comment);
        gi->grpi3_group_sid = sam_pack_sid(base, cursor, g->sid);
        gi->grpi3_attributes = g->attributes;
        break;
    }
    }
}

/***********************************************************************
 * NetGroupAdd (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupAdd(LPCWSTR servername, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    LPCWSTR name = NULL, comment = NULL;
    DWORD attributes = SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED;
    struct sam_group *g;
    DWORD rid;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(servername), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    switch (level)
    {
    case 0:
        name = ((const GROUP_INFO_0 *)buf)->grpi0_name;
        break;
    case 1:
        name = ((const GROUP_INFO_1 *)buf)->grpi1_name;
        comment = ((const GROUP_INFO_1 *)buf)->grpi1_comment;
        break;
    case 2:
        name = ((const GROUP_INFO_2 *)buf)->grpi2_name;
        comment = ((const GROUP_INFO_2 *)buf)->grpi2_comment;
        if (((const GROUP_INFO_2 *)buf)->grpi2_attributes)
            attributes = ((const GROUP_INFO_2 *)buf)->grpi2_attributes;
        break;
    case 3:
        name = ((const GROUP_INFO_3 *)buf)->grpi3_name;
        comment = ((const GROUP_INFO_3 *)buf)->grpi3_comment;
        if (((const GROUP_INFO_3 *)buf)->grpi3_attributes)
            attributes = ((const GROUP_INFO_3 *)buf)->grpi3_attributes;
        break;
    }

    if (is_reserved_global_group_name(name))
        return NERR_SpeGroupOp;

    if (!sam_is_valid_account_name(name, GNLEN))
    {
        if (parm_err) *parm_err = GROUP_NAME_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    if (sam_find_group_by_name(name))
    {
        sam_unlock();
        return NERR_GroupExists;
    }

    rid = g_sam.next_rid++;
    g = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*g));
    if (!g)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g->rid = rid;
    g->sid = sam_make_sub_sid(g_sam.account_domain_sid, rid);
    g->name = sam_strdup(name);
    g->comment = sam_strdup(comment);
    g->attributes = attributes;
    list_init(&g->members);

    if (!g->sid || !g->name || !g->comment)
    {
        sam_free_group(g);
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    list_add_tail(&g_sam.groups, &g->entry);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetGroupDel (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupDel(LPCWSTR servername, LPCWSTR groupname)
{
    NET_API_STATUS status;
    struct sam_group *g;
    struct sam_localgroup *lg;

    TRACE("(%s, %s)\n", debugstr_w(servername), debugstr_w(groupname));

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!groupname || !groupname[0])
        return NERR_GroupNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    if (g->builtin)
    {
        sam_unlock();
        return NERR_SpeGroupOp;
    }

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
        sam_localgroup_remove_sid(lg, g->sid);

    list_remove(&g->entry);
    sam_free_group(g);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetGroupEnum (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupEnum(LPCWSTR servername, DWORD level, LPBYTE *bufptr,
                                   DWORD prefmaxlen, LPDWORD entriesread, LPDWORD totalentries,
                                   PDWORD_PTR resume_handle)
{
    NET_API_STATUS status;
    struct sam_group *g, **all = NULL;
    DWORD total = 0, start_idx = 0, remaining, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(servername), level, bufptr,
          prefmaxlen, entriesread, totalentries, resume_handle);

    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    if (level > 2)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    struct_sz = group_info_struct_size(level);

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
        total++;

    if (resume_handle) start_idx = (DWORD)*resume_handle;
    if (start_idx >= total)
    {
        if (resume_handle) *resume_handle = 0;
        sam_unlock();
        return NERR_Success;
    }

    all = HeapAlloc(GetProcessHeap(), 0, total * sizeof(*all));
    if (!all)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
        all[i++] = g;

    remaining = total - start_idx;
    for (i = 0; i < remaining; i++)
    {
        SIZE_T entry_sz = struct_sz + group_info_var_size(all[start_idx + i], level);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = remaining;
        HeapFree(GetProcessHeap(), 0, all);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, all);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;
    for (i = 0; i < count; i++)
        group_info_pack(all[start_idx + i], level, buf, buf + i * struct_sz, &cursor);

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

    HeapFree(GetProcessHeap(), 0, all);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetGroupGetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupGetInfo(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                      LPBYTE *bufptr)
{
    NET_API_STATUS status;
    struct sam_group *g;
    SIZE_T struct_sz, total_sz;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(servername), debugstr_w(groupname), level, bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    if (level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!groupname || !groupname[0])
        return NERR_GroupNotFound;

    struct_sz = group_info_struct_size(level);

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    total_sz = struct_sz + group_info_var_size(g, level);
    status = NetApiBufferAllocate(total_sz, (LPVOID *)&buf);
    if (status == NERR_Success)
    {
        memset(buf, 0, total_sz);
        cursor = buf + struct_sz;
        group_info_pack(g, level, buf, buf, &cursor);
        *bufptr = buf;
    }

    sam_unlock();
    return status;
}

static BOOL is_valid_group_attributes(DWORD attrs)
{
    const DWORD allowed = SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED |
                          SE_GROUP_OWNER | SE_GROUP_USE_FOR_DENY_ONLY | SE_GROUP_INTEGRITY |
                          SE_GROUP_INTEGRITY_ENABLED | SE_GROUP_RESOURCE;
    return (attrs & ~allowed) == 0;
}

/***********************************************************************
 * NetGroupSetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupSetInfo(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                      LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    struct sam_group *g;

    TRACE("(%s, %s, %lu, %p, %p)\n", debugstr_w(servername), debugstr_w(groupname), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level > 3 && level != 1002 && level != 1005)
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

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    switch (level)
    {
    case 0:
    {
        const GROUP_INFO_0 *gi = (const GROUP_INFO_0 *)buf;
        struct sam_group *existing;
        if (is_reserved_global_group_name(gi->grpi0_name))
        {
            status = NERR_SpeGroupOp;
            break;
        }
        if (!sam_is_valid_account_name(gi->grpi0_name, GNLEN))
        {
            if (parm_err) *parm_err = GROUP_NAME_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        existing = sam_find_group_by_name(gi->grpi0_name);
        if (existing && existing != g)
        {
            status = NERR_GroupExists;
            break;
        }
        sam_str_replace(&g->name, gi->grpi0_name);
        break;
    }
    case 1:
    {
        const GROUP_INFO_1 *gi = (const GROUP_INFO_1 *)buf;
        if (gi->grpi1_comment) sam_str_replace(&g->comment, gi->grpi1_comment);
        break;
    }
    case 2:
    {
        const GROUP_INFO_2 *gi = (const GROUP_INFO_2 *)buf;
        if (!is_valid_group_attributes(gi->grpi2_attributes))
        {
            if (parm_err) *parm_err = GROUP_ATTRIBUTES_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        if (gi->grpi2_comment) sam_str_replace(&g->comment, gi->grpi2_comment);
        g->attributes = gi->grpi2_attributes;
        break;
    }
    case 3:
    {
        const GROUP_INFO_3 *gi = (const GROUP_INFO_3 *)buf;
        if (!is_valid_group_attributes(gi->grpi3_attributes))
        {
            if (parm_err) *parm_err = GROUP_ATTRIBUTES_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        if (gi->grpi3_comment) sam_str_replace(&g->comment, gi->grpi3_comment);
        g->attributes = gi->grpi3_attributes;
        break;
    }
    case 1002:
    {
        const GROUP_INFO_1002 *gi = (const GROUP_INFO_1002 *)buf;
        if (gi->grpi1002_comment) sam_str_replace(&g->comment, gi->grpi1002_comment);
        break;
    }
    case 1005:
    {
        const GROUP_INFO_1005 *gi = (const GROUP_INFO_1005 *)buf;
        if (!is_valid_group_attributes(gi->grpi1005_attributes))
        {
            if (parm_err) *parm_err = GROUP_ATTRIBUTES_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
            break;
        }
        g->attributes = gi->grpi1005_attributes;
        break;
    }
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetGroupAddUser (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupAddUser(LPCWSTR servername, LPCWSTR groupname, LPCWSTR username)
{
    NET_API_STATUS status;
    struct sam_group *g;
    struct sam_user *u;

    TRACE("(%s, %s, %s)\n", debugstr_w(servername), debugstr_w(groupname), debugstr_w(username));

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (sam_group_has_rid(g, u->rid))
    {
        sam_unlock();
        return NERR_UserInGroup;
    }

    status = sam_group_add_rid(g, u->rid) ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetGroupDelUser (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupDelUser(LPCWSTR servername, LPCWSTR groupname, LPCWSTR username)
{
    NET_API_STATUS status;
    struct sam_group *g;
    struct sam_user *u;

    TRACE("(%s, %s, %s)\n", debugstr_w(servername), debugstr_w(groupname), debugstr_w(username));

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    u = sam_find_user_by_name(username);
    if (!u)
    {
        sam_unlock();
        return NERR_UserNotFound;
    }

    if (!sam_group_has_rid(g, u->rid))
    {
        sam_unlock();
        return NERR_UserNotInGroup;
    }

    if (u->primary_group_id == g->rid)
    {
        sam_unlock();
        return NERR_SpeGroupOp;
    }

    sam_group_remove_rid(g, u->rid);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetGroupGetUsers (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupGetUsers(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                       LPBYTE *bufptr, DWORD prefmaxlen,
                                       LPDWORD entriesread, LPDWORD totalentries,
                                       PDWORD_PTR resume_handle)
{
    NET_API_STATUS status;
    struct sam_group *g;
    struct sam_rid_member *m;
    struct sam_user **users = NULL;
    DWORD total = 0, start_idx = 0, remaining, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(servername), debugstr_w(groupname),
          level, bufptr, prefmaxlen, entriesread, totalentries, resume_handle);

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

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_rid_member, entry)
    {
        if (sam_find_user_by_rid(m->rid))
            total++;
    }

    if (resume_handle) start_idx = (DWORD)*resume_handle;
    if (start_idx >= total)
    {
        if (resume_handle) *resume_handle = 0;
        sam_unlock();
        return NERR_Success;
    }

    users = HeapAlloc(GetProcessHeap(), 0, total * sizeof(*users));
    if (!users)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_rid_member, entry)
    {
        struct sam_user *u = sam_find_user_by_rid(m->rid);
        if (u) users[i++] = u;
    }

    remaining = total - start_idx;
    for (i = 0; i < remaining; i++)
    {
        SIZE_T entry_sz = struct_sz + sam_wstr_bytes(users[start_idx + i]->name);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = remaining;
        HeapFree(GetProcessHeap(), 0, users);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, users);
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
            gi->grui0_name = sam_pack_wstr(&cursor, users[start_idx + i]->name);
        }
        else
        {
            GROUP_USERS_INFO_1 *gi = (GROUP_USERS_INFO_1 *)(buf + i * struct_sz);
            gi->grui1_name = sam_pack_wstr(&cursor, users[start_idx + i]->name);
            gi->grui1_attributes = g->attributes;
        }
    }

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

    HeapFree(GetProcessHeap(), 0, users);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetGroupSetUsers (samcli.@)
 */
NET_API_STATUS WINAPI NetGroupSetUsers(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                       LPBYTE buf, DWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_group *g;
    struct sam_user **targets = NULL;
    struct sam_rid_member *m, *next;
    DWORD i;

    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(servername), debugstr_w(groupname),
          level, buf, totalentries);

    if (level != 0 && level != 1)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (totalentries > 0 && !buf)
        return ERROR_INVALID_PARAMETER;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    g = sam_find_group_by_name(groupname);
    if (!g)
    {
        sam_unlock();
        return NERR_GroupNotFound;
    }

    if (totalentries > 0)
    {
        if ((SIZE_T)totalentries > ~(SIZE_T)0 / sizeof(*targets))
        {
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        targets = HeapAlloc(GetProcessHeap(), 0, (SIZE_T)totalentries * sizeof(*targets));
        if (!targets)
        {
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        for (i = 0; i < totalentries; i++)
        {
            LPCWSTR uname = (level == 0)
                ? ((const GROUP_USERS_INFO_0 *)buf)[i].grui0_name
                : ((const GROUP_USERS_INFO_1 *)buf)[i].grui1_name;
            targets[i] = sam_find_user_by_name(uname);
            if (!targets[i])
            {
                HeapFree(GetProcessHeap(), 0, targets);
                sam_unlock();
                return NERR_UserNotFound;
            }
        }
    }

    /* Ensure we do not drop any user whose primary group is g */
    LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_rid_member, entry)
    {
        struct sam_user *u = sam_find_user_by_rid(m->rid);
        if (u && u->primary_group_id == g->rid)
        {
            BOOL found = FALSE;
            for (i = 0; i < totalentries; i++)
            {
                if (targets[i] == u) { found = TRUE; break; }
            }
            if (!found)
            {
                HeapFree(GetProcessHeap(), 0, targets);
                sam_unlock();
                return NERR_SpeGroupOp;
            }
        }
    }

    /* Add any missing target members first (track additions for atomic rollback on OOM) */
    if (totalentries > 0)
    {
        BOOL *added = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)totalentries * sizeof(*added));
        DWORD j;
        if (!added)
        {
            HeapFree(GetProcessHeap(), 0, targets);
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        for (i = 0; i < totalentries; i++)
        {
            if (!sam_group_has_rid(g, targets[i]->rid))
            {
                if (!sam_group_add_rid(g, targets[i]->rid))
                {
                    for (j = 0; j < i; j++)
                        if (added[j]) sam_group_remove_rid(g, targets[j]->rid);
                    HeapFree(GetProcessHeap(), 0, added);
                    HeapFree(GetProcessHeap(), 0, targets);
                    sam_unlock();
                    return ERROR_NOT_ENOUGH_MEMORY;
                }
                added[i] = TRUE;
            }
        }
        HeapFree(GetProcessHeap(), 0, added);
    }

    /* Remove members not in target set */
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &g->members, struct sam_rid_member, entry)
    {
        BOOL keep = FALSE;
        for (i = 0; i < totalentries; i++)
        {
            if (targets[i]->rid == m->rid)
            {
                keep = TRUE;
                break;
            }
        }
        if (!keep)
        {
            list_remove(&m->entry);
            HeapFree(GetProcessHeap(), 0, m);
        }
    }

    HeapFree(GetProcessHeap(), 0, targets);
    sam_unlock();
    return NERR_Success;
}

/* Local Group (Alias) helpers */

static NET_API_STATUS localgroup_not_found_error(LPCWSTR groupname)
{
    return sam_name_exists_as_non_alias(groupname) ? ERROR_NO_SUCH_ALIAS : NERR_GroupNotFound;
}

/***********************************************************************
 * NetLocalGroupAdd (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupAdd(LPCWSTR servername, DWORD level, LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    LPCWSTR name = NULL, comment = NULL;
    struct sam_localgroup *lg;
    DWORD rid;

    TRACE("(%s, %lu, %p, %p)\n", debugstr_w(servername), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level != 0 && level != 1)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    if (level == 0)
        name = ((const LOCALGROUP_INFO_0 *)buf)->lgrpi0_name;
    else
    {
        name = ((const LOCALGROUP_INFO_1 *)buf)->lgrpi1_name;
        comment = ((const LOCALGROUP_INFO_1 *)buf)->lgrpi1_comment;
    }

    if (!sam_is_valid_account_name(name, GNLEN))
    {
        if (parm_err) *parm_err = LOCALGROUP_NAME_PARMNUM;
        return ERROR_INVALID_PARAMETER;
    }

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    if (sam_find_localgroup_by_name(name))
    {
        sam_unlock();
        return ERROR_ALIAS_EXISTS;
    }

    rid = g_sam.next_rid++;
    lg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*lg));
    if (!lg)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg->rid = rid;
    lg->sid = sam_make_sub_sid(g_sam.account_domain_sid, rid);
    lg->name = sam_strdup(name);
    lg->comment = sam_strdup(comment);
    lg->builtin = FALSE;
    list_init(&lg->members);

    if (!lg->sid || !lg->name || !lg->comment)
    {
        sam_free_localgroup(lg);
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    list_add_tail(&g_sam.localgroups, &lg->entry);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetLocalGroupDel (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupDel(LPCWSTR servername, LPCWSTR groupname)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;

    TRACE("(%s, %s)\n", debugstr_w(servername), debugstr_w(groupname));

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!groupname || !groupname[0])
        return NERR_GroupNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    if (lg->builtin)
    {
        sam_unlock();
        return NERR_SpeGroupOp;
    }

    list_remove(&lg->entry);
    sam_free_localgroup(lg);
    sam_unlock();
    return NERR_Success;
}

/***********************************************************************
 * NetLocalGroupEnum (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupEnum(LPCWSTR servername, DWORD level, LPBYTE *bufptr,
                                        DWORD prefmaxlen, LPDWORD entriesread, LPDWORD totalentries,
                                        PDWORD_PTR resume_handle)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg, **all = NULL;
    DWORD total = 0, start_idx = 0, remaining, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(servername), level, bufptr,
          prefmaxlen, entriesread, totalentries, resume_handle);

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

    struct_sz = (level == 0) ? sizeof(LOCALGROUP_INFO_0) : sizeof(LOCALGROUP_INFO_1);

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
        total++;

    if (resume_handle) start_idx = (DWORD)*resume_handle;
    if (start_idx >= total)
    {
        if (resume_handle) *resume_handle = 0;
        sam_unlock();
        return NERR_Success;
    }

    all = HeapAlloc(GetProcessHeap(), 0, total * sizeof(*all));
    if (!all)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    /* Builtin aliases first, followed by account-domain custom local groups */
    i = 0;
    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (lg->builtin) all[i++] = lg;
    }
    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (!lg->builtin) all[i++] = lg;
    }

    remaining = total - start_idx;
    for (i = 0; i < remaining; i++)
    {
        SIZE_T entry_sz = struct_sz + sam_wstr_bytes(all[start_idx + i]->name);
        if (level == 1) entry_sz += sam_wstr_bytes(all[start_idx + i]->comment);
        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = remaining;
        HeapFree(GetProcessHeap(), 0, all);
        sam_unlock();
        return NERR_BufTooSmall;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
    {
        HeapFree(GetProcessHeap(), 0, all);
        sam_unlock();
        return status;
    }

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;
    for (i = 0; i < count; i++)
    {
        if (level == 0)
        {
            LOCALGROUP_INFO_0 *li = (LOCALGROUP_INFO_0 *)(buf + i * struct_sz);
            li->lgrpi0_name = sam_pack_wstr(&cursor, all[start_idx + i]->name);
        }
        else
        {
            LOCALGROUP_INFO_1 *li = (LOCALGROUP_INFO_1 *)(buf + i * struct_sz);
            li->lgrpi1_name = sam_pack_wstr(&cursor, all[start_idx + i]->name);
            li->lgrpi1_comment = sam_pack_wstr(&cursor, all[start_idx + i]->comment);
        }
    }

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

    HeapFree(GetProcessHeap(), 0, all);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupGetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupGetInfo(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                           LPBYTE *bufptr)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;
    SIZE_T struct_sz, total_sz;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p)\n", debugstr_w(servername), debugstr_w(groupname), level, bufptr);

    if (!bufptr) return ERROR_INVALID_PARAMETER;
    *bufptr = NULL;

    if (level != 0 && level != 1 && level != 1002)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!groupname || !groupname[0])
        return NERR_GroupNotFound;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    if (level == 0)
    {
        struct_sz = sizeof(LOCALGROUP_INFO_0);
        total_sz = struct_sz + sam_wstr_bytes(lg->name);
    }
    else if (level == 1)
    {
        struct_sz = sizeof(LOCALGROUP_INFO_1);
        total_sz = struct_sz + sam_wstr_bytes(lg->name) + sam_wstr_bytes(lg->comment);
    }
    else
    {
        struct_sz = sizeof(LOCALGROUP_INFO_1002);
        total_sz = struct_sz + sam_wstr_bytes(lg->comment);
    }

    status = NetApiBufferAllocate(total_sz, (LPVOID *)&buf);
    if (status == NERR_Success)
    {
        memset(buf, 0, total_sz);
        cursor = buf + struct_sz;
        if (level == 0)
        {
            ((LOCALGROUP_INFO_0 *)buf)->lgrpi0_name = sam_pack_wstr(&cursor, lg->name);
        }
        else if (level == 1)
        {
            LOCALGROUP_INFO_1 *li = (LOCALGROUP_INFO_1 *)buf;
            li->lgrpi1_name = sam_pack_wstr(&cursor, lg->name);
            li->lgrpi1_comment = sam_pack_wstr(&cursor, lg->comment);
        }
        else
        {
            ((LOCALGROUP_INFO_1002 *)buf)->lgrpi1002_comment = sam_pack_wstr(&cursor, lg->comment);
        }
        *bufptr = buf;
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupSetInfo (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupSetInfo(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                           LPBYTE buf, LPDWORD parm_err)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;

    TRACE("(%s, %s, %lu, %p, %p)\n", debugstr_w(servername), debugstr_w(groupname), level, buf, parm_err);

    if (parm_err) *parm_err = 0;

    if (level != 0 && level != 1 && level != 1002)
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

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    if (level == 0)
    {
        const LOCALGROUP_INFO_0 *li = (const LOCALGROUP_INFO_0 *)buf;
        struct sam_localgroup *existing;
        if (!sam_is_valid_account_name(li->lgrpi0_name, GNLEN))
        {
            if (parm_err) *parm_err = LOCALGROUP_NAME_PARMNUM;
            status = ERROR_INVALID_PARAMETER;
        }
        else if ((existing = sam_find_localgroup_by_name(li->lgrpi0_name)) && existing != lg)
        {
            status = ERROR_ALIAS_EXISTS;
        }
        else
        {
            sam_str_replace(&lg->name, li->lgrpi0_name);
        }
    }
    else if (level == 1)
    {
        const LOCALGROUP_INFO_1 *li = (const LOCALGROUP_INFO_1 *)buf;
        if (li->lgrpi1_comment) sam_str_replace(&lg->comment, li->lgrpi1_comment);
    }
    else /* 1002 */
    {
        const LOCALGROUP_INFO_1002 *li = (const LOCALGROUP_INFO_1002 *)buf;
        if (li->lgrpi1002_comment) sam_str_replace(&lg->comment, li->lgrpi1002_comment);
    }

    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupAddMember (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupAddMember(LPCWSTR servername, LPCWSTR groupname, PSID membersid)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;

    TRACE("(%s, %s, %p)\n", debugstr_w(servername), debugstr_w(groupname), membersid);

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!membersid || !IsValidSid(membersid))
        return ERROR_INVALID_SID;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    if (sam_localgroup_has_sid(lg, membersid))
    {
        sam_unlock();
        return ERROR_MEMBER_IN_ALIAS;
    }

    status = sam_localgroup_add_sid(lg, membersid) ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupDelMember (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupDelMember(LPCWSTR servername, LPCWSTR groupname, PSID membersid)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;

    TRACE("(%s, %s, %p)\n", debugstr_w(servername), debugstr_w(groupname), membersid);

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    if (!membersid || !IsValidSid(membersid))
        return ERROR_INVALID_SID;

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    if (!sam_localgroup_has_sid(lg, membersid))
    {
        sam_unlock();
        return ERROR_MEMBER_NOT_IN_ALIAS;
    }

    sam_localgroup_remove_sid(lg, membersid);
    sam_unlock();
    return NERR_Success;
}

static NET_API_STATUS resolve_member_entries(DWORD level, LPBYTE buf, DWORD totalentries, PSID **out_sids)
{
    PSID *sids = NULL;
    DWORD i, j;

    *out_sids = NULL;
    if (totalentries == 0)
        return NERR_Success;

    if (!buf)
        return ERROR_INVALID_PARAMETER;

    if ((SIZE_T)totalentries > ~(SIZE_T)0 / sizeof(*sids))
        return ERROR_NOT_ENOUGH_MEMORY;

    sids = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)totalentries * sizeof(*sids));
    if (!sids)
        return ERROR_NOT_ENOUGH_MEMORY;

    for (i = 0; i < totalentries; i++)
    {
        if (level == 0)
        {
            PSID src = ((const LOCALGROUP_MEMBERS_INFO_0 *)buf)[i].lgrmi0_sid;
            if (!src || !IsValidSid(src))
            {
                for (j = 0; j < i; j++) HeapFree(GetProcessHeap(), 0, sids[j]);
                HeapFree(GetProcessHeap(), 0, sids);
                return ERROR_NO_SUCH_MEMBER;
            }
            sids[i] = sam_dup_sid(src);
            if (!sids[i])
            {
                for (j = 0; j < i; j++) HeapFree(GetProcessHeap(), 0, sids[j]);
                HeapFree(GetProcessHeap(), 0, sids);
                return ERROR_NOT_ENOUGH_MEMORY;
            }
        }
        else /* level 3 */
        {
            LPCWSTR name = ((const LOCALGROUP_MEMBERS_INFO_3 *)buf)[i].lgrmi3_domainandname;
            NET_API_STATUS st = sam_resolve_name_to_sid(name, &sids[i]);
            if (st != NERR_Success)
            {
                for (j = 0; j < i; j++) HeapFree(GetProcessHeap(), 0, sids[j]);
                HeapFree(GetProcessHeap(), 0, sids);
                return st;
            }
        }
    }

    *out_sids = sids;
    return NERR_Success;
}

static void free_sid_array(PSID *sids, DWORD count)
{
    DWORD i;
    if (!sids) return;
    for (i = 0; i < count; i++)
        HeapFree(GetProcessHeap(), 0, sids[i]);
    HeapFree(GetProcessHeap(), 0, sids);
}

/***********************************************************************
 * NetLocalGroupAddMembers (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupAddMembers(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                              LPBYTE buf, DWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;
    PSID *sids = NULL;
    DWORD i, added = 0;

    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(servername), debugstr_w(groupname),
          level, buf, totalentries);

    if (level != 0 && level != 3)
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

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    status = resolve_member_entries(level, buf, totalentries, &sids);
    if (status != NERR_Success)
    {
        sam_unlock();
        return status;
    }

    /* Atomic add with rollback on duplicate or OOM */
    for (i = 0; i < totalentries; i++)
    {
        if (sam_localgroup_has_sid(lg, sids[i]))
        {
            status = ERROR_MEMBER_IN_ALIAS;
            break;
        }
        if (!sam_localgroup_add_sid(lg, sids[i]))
        {
            status = ERROR_NOT_ENOUGH_MEMORY;
            break;
        }
        added++;
    }

    if (status != NERR_Success)
    {
        for (i = 0; i < added; i++)
            sam_localgroup_remove_sid(lg, sids[i]);
    }

    free_sid_array(sids, totalentries);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupDelMembers (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupDelMembers(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                              LPBYTE buf, DWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;
    PSID *sids = NULL;
    DWORD i, removed = 0;

    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(servername), debugstr_w(groupname),
          level, buf, totalentries);

    if (level != 0 && level != 3)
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

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    status = resolve_member_entries(level, buf, totalentries, &sids);
    if (status != NERR_Success)
    {
        sam_unlock();
        return status;
    }

    /* Atomic delete with rollback if any member is not in alias */
    for (i = 0; i < totalentries; i++)
    {
        if (!sam_localgroup_has_sid(lg, sids[i]))
        {
            status = ERROR_MEMBER_NOT_IN_ALIAS;
            break;
        }
        sam_localgroup_remove_sid(lg, sids[i]);
        removed++;
    }

    if (status != NERR_Success)
    {
        for (i = 0; i < removed; i++)
            sam_localgroup_add_sid(lg, sids[i]);
    }

    free_sid_array(sids, totalentries);
    sam_unlock();
    return status;
}

/***********************************************************************
 * NetLocalGroupSetMembers (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupSetMembers(LPCWSTR servername, LPCWSTR groupname, DWORD level,
                                              LPBYTE buf, DWORD totalentries)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;
    PSID *sids = NULL;
    struct sam_sid_member *m, *next;
    DWORD i, j;

    TRACE("(%s, %s, %lu, %p, %lu)\n", debugstr_w(servername), debugstr_w(groupname),
          level, buf, totalentries);

    if (level != 0 && level != 3)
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

    lg = sam_find_localgroup_by_name(groupname);
    if (!lg)
    {
        status = localgroup_not_found_error(groupname);
        sam_unlock();
        return status;
    }

    status = resolve_member_entries(level, buf, totalentries, &sids);
    if (status != NERR_Success)
    {
        sam_unlock();
        return status;
    }

    /* Add any missing members first (track only newly added SIDs for rollback on OOM) */
    if (totalentries > 0)
    {
        BOOL *added = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)totalentries * sizeof(*added));
        if (!added)
        {
            free_sid_array(sids, totalentries);
            sam_unlock();
            return ERROR_NOT_ENOUGH_MEMORY;
        }
        for (i = 0; i < totalentries; i++)
        {
            if (!sam_localgroup_has_sid(lg, sids[i]))
            {
                if (!sam_localgroup_add_sid(lg, sids[i]))
                {
                    for (j = 0; j < i; j++)
                        if (added[j]) sam_localgroup_remove_sid(lg, sids[j]);
                    HeapFree(GetProcessHeap(), 0, added);
                    free_sid_array(sids, totalentries);
                    sam_unlock();
                    return ERROR_NOT_ENOUGH_MEMORY;
                }
                added[i] = TRUE;
            }
        }
        HeapFree(GetProcessHeap(), 0, added);
    }

    /* Remove members not in target set */
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &lg->members, struct sam_sid_member, entry)
    {
        BOOL keep = FALSE;
        for (i = 0; i < totalentries; i++)
        {
            if (EqualSid(m->sid, sids[i]))
            {
                keep = TRUE;
                break;
            }
        }
        if (!keep)
        {
            list_remove(&m->entry);
            HeapFree(GetProcessHeap(), 0, m->sid);
            HeapFree(GetProcessHeap(), 0, m);
        }
    }

    free_sid_array(sids, totalentries);
    sam_unlock();
    return NERR_Success;
}

struct resolved_member
{
    PSID sid;
    SID_NAME_USE use;
    WCHAR *name;
    WCHAR *domain_and_name;
};

/***********************************************************************
 * NetLocalGroupGetMembers (samcli.@)
 */
NET_API_STATUS WINAPI NetLocalGroupGetMembers(LPCWSTR servername, LPCWSTR localgroupname,
                                              DWORD level, LPBYTE *bufptr, DWORD prefmaxlen,
                                              LPDWORD entriesread, LPDWORD totalentries,
                                              PDWORD_PTR resume_handle)
{
    NET_API_STATUS status;
    struct sam_localgroup *lg;
    struct sam_sid_member *m;
    struct resolved_member *members = NULL;
    DWORD total = 0, start_idx = 0, remaining, count = 0, i;
    SIZE_T struct_sz, used_sz = 0;
    BYTE *buf, *cursor;

    TRACE("(%s, %s, %lu, %p, %lu, %p, %p, %p)\n", debugstr_w(servername),
          debugstr_w(localgroupname), level, bufptr, prefmaxlen, entriesread,
          totalentries, resume_handle);

    if (bufptr) *bufptr = NULL;
    if (entriesread) *entriesread = 0;
    if (totalentries) *totalentries = 0;

    if (!bufptr || !entriesread || !totalentries)
        return ERROR_INVALID_PARAMETER;

    if (level > 3)
        return ERROR_INVALID_LEVEL;

    status = sam_validate_servername(servername);
    if (status != NERR_Success)
        return status;

    switch (level)
    {
    case 0: struct_sz = sizeof(LOCALGROUP_MEMBERS_INFO_0); break;
    case 1: struct_sz = sizeof(LOCALGROUP_MEMBERS_INFO_1); break;
    case 2: struct_sz = sizeof(LOCALGROUP_MEMBERS_INFO_2); break;
    case 3: struct_sz = sizeof(LOCALGROUP_MEMBERS_INFO_3); break;
    default: return ERROR_INVALID_LEVEL;
    }

    sam_lock();
    if (!sam_ensure_init())
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    lg = sam_find_localgroup_by_name(localgroupname);
    if (!lg)
    {
        status = localgroup_not_found_error(localgroupname);
        sam_unlock();
        return status;
    }

    LIST_FOR_EACH_ENTRY(m, &lg->members, struct sam_sid_member, entry)
        total++;

    if (resume_handle) start_idx = (DWORD)*resume_handle;
    if (start_idx >= total)
    {
        if (resume_handle) *resume_handle = 0;
        sam_unlock();
        return NERR_Success;
    }

    members = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, total * sizeof(*members));
    if (!members)
    {
        sam_unlock();
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    i = 0;
    LIST_FOR_EACH_ENTRY(m, &lg->members, struct sam_sid_member, entry)
    {
        WCHAR *dom = NULL, *name = NULL;
        members[i].sid = m->sid;
        if (level >= 1)
        {
            sam_resolve_sid_to_name(m->sid, &dom, &name, &members[i].use);
            members[i].name = name ? name : sam_strdup(L"");
            if (dom && dom[0] && members[i].name && members[i].name[0])
            {
                SIZE_T len = wcslen(dom) + 1 + wcslen(members[i].name) + 1;
                members[i].domain_and_name = HeapAlloc(GetProcessHeap(), 0, len * sizeof(WCHAR));
                if (members[i].domain_and_name)
                {
                    wcscpy(members[i].domain_and_name, dom);
                    wcscat(members[i].domain_and_name, L"\\");
                    wcscat(members[i].domain_and_name, members[i].name);
                }
            }
            else
            {
                members[i].domain_and_name = sam_strdup(members[i].name);
            }
            HeapFree(GetProcessHeap(), 0, dom);
        }
        i++;
    }

    remaining = total - start_idx;
    for (i = 0; i < remaining; i++)
    {
        const struct resolved_member *rm = &members[start_idx + i];
        SIZE_T entry_sz = struct_sz;
        if (level <= 2) entry_sz += sizeof(DWORD) + GetLengthSid(rm->sid);
        if (level == 1) entry_sz += sam_wstr_bytes(rm->name);
        if (level == 2 || level == 3) entry_sz += sam_wstr_bytes(rm->domain_and_name);

        if (prefmaxlen != MAX_PREFERRED_LENGTH && used_sz + entry_sz > prefmaxlen)
            break;
        used_sz += entry_sz;
        count++;
    }

    if (count == 0)
    {
        *totalentries = remaining;
        status = NERR_BufTooSmall;
        goto cleanup;
    }

    status = NetApiBufferAllocate(used_sz, (LPVOID *)&buf);
    if (status != NERR_Success)
        goto cleanup;

    memset(buf, 0, used_sz);
    cursor = buf + count * struct_sz;

    for (i = 0; i < count; i++)
    {
        const struct resolved_member *rm = &members[start_idx + i];
        if (level == 0)
        {
            LOCALGROUP_MEMBERS_INFO_0 *li = (LOCALGROUP_MEMBERS_INFO_0 *)(buf + i * struct_sz);
            li->lgrmi0_sid = sam_pack_sid(buf, &cursor, rm->sid);
        }
        else if (level == 1)
        {
            LOCALGROUP_MEMBERS_INFO_1 *li = (LOCALGROUP_MEMBERS_INFO_1 *)(buf + i * struct_sz);
            li->lgrmi1_sid = sam_pack_sid(buf, &cursor, rm->sid);
            li->lgrmi1_sidusage = rm->use;
            li->lgrmi1_name = sam_pack_wstr(&cursor, rm->name);
        }
        else if (level == 2)
        {
            LOCALGROUP_MEMBERS_INFO_2 *li = (LOCALGROUP_MEMBERS_INFO_2 *)(buf + i * struct_sz);
            li->lgrmi2_sid = sam_pack_sid(buf, &cursor, rm->sid);
            li->lgrmi2_sidusage = rm->use;
            li->lgrmi2_domainandname = sam_pack_wstr(&cursor, rm->domain_and_name);
        }
        else
        {
            LOCALGROUP_MEMBERS_INFO_3 *li = (LOCALGROUP_MEMBERS_INFO_3 *)(buf + i * struct_sz);
            li->lgrmi3_domainandname = sam_pack_wstr(&cursor, rm->domain_and_name);
        }
    }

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

cleanup:
    for (i = 0; i < total; i++)
    {
        HeapFree(GetProcessHeap(), 0, members[i].name);
        HeapFree(GetProcessHeap(), 0, members[i].domain_and_name);
    }
    HeapFree(GetProcessHeap(), 0, members);
    sam_unlock();
    return status;
}
