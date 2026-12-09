/*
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

#ifndef __SAMCLI_PRIVATE_H
#define __SAMCLI_PRIVATE_H

#include <stdarg.h>

#define SECURITY_WIN32
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winerror.h"
#include "winnt.h"
#include "lmcons.h"
#include "lmerr.h"
#include "lmaccess.h"
#include "lmapibuf.h"
#include "ntsecapi.h"
#include "secext.h"
#include "wine/debug.h"
#include "wine/list.h"

#define SAM_ALIGN_UP(val, align) (((val) + ((align) - 1)) & ~((SIZE_T)(align) - 1))
#define SAM_FORBIDDEN_USER_FLAGS 0xF0008404u

struct sam_sid_member
{
    struct list entry;
    PSID sid;
};

struct sam_rid_member
{
    struct list entry;
    DWORD rid;
};

struct sam_user
{
    struct list entry;
    DWORD rid;
    PSID sid;
    WCHAR *name;
    WCHAR *password;
    ULONGLONG password_set_sec;
    WCHAR *home_dir;
    WCHAR *comment;
    DWORD flags;
    WCHAR *script_path;
    DWORD auth_flags;
    WCHAR *full_name;
    WCHAR *usr_comment;
    WCHAR *parms;
    WCHAR *workstations;
    DWORD last_logon;
    DWORD last_logoff;
    DWORD acct_expires;
    DWORD max_storage;
    DWORD units_per_week;
    BYTE logon_hours[21];
    DWORD bad_pw_count;
    DWORD num_logons;
    WCHAR *logon_server;
    DWORD country_code;
    DWORD code_page;
    DWORD primary_group_id;
    WCHAR *profile;
    WCHAR *home_dir_drive;
    DWORD password_expired;
    BOOL builtin;
};

struct sam_group
{
    struct list entry;
    DWORD rid;
    PSID sid;
    WCHAR *name;
    WCHAR *comment;
    DWORD attributes;
    BOOL builtin;
    struct list members; /* struct sam_rid_member */
};

struct sam_localgroup
{
    struct list entry;
    DWORD rid;
    PSID sid;
    WCHAR *name;
    WCHAR *comment;
    BOOL builtin;
    struct list members; /* struct sam_sid_member */
};

struct sam_modals
{
    DWORD min_passwd_len;
    DWORD max_passwd_age;
    DWORD min_passwd_age;
    DWORD force_logoff;
    DWORD password_hist_len;
    DWORD role;
    WCHAR *primary;
    DWORD lockout_duration;
    DWORD lockout_observation_window;
    DWORD lockout_threshold;
};

struct sam_store
{
    BOOL initialized;
    WCHAR account_domain_name[MAX_COMPUTERNAME_LENGTH + 1];
    PSID account_domain_sid;
    PSID builtin_domain_sid;
    DWORD next_rid;
    struct sam_modals modals;
    struct list users;
    struct list groups;
    struct list localgroups;
};

extern struct sam_store g_sam;

void sam_lock(void);
void sam_unlock(void);
BOOL sam_ensure_init(void);

NET_API_STATUS sam_validate_servername(LPCWSTR servername);
BOOL sam_is_valid_account_name(LPCWSTR name, SIZE_T max_len);
ULONGLONG sam_now_seconds(void);

WCHAR *sam_strdup(LPCWSTR s);
void sam_str_replace(WCHAR **dst, LPCWSTR src);
void sam_password_replace(WCHAR **dst, LPCWSTR src);
PSID sam_dup_sid(PSID src);
PSID sam_make_sub_sid(PSID domain_sid, DWORD rid);

struct sam_user *sam_find_user_by_name(LPCWSTR name);
struct sam_user *sam_find_user_by_rid(DWORD rid);
struct sam_user *sam_find_user_by_sid(PSID sid);
struct sam_group *sam_find_group_by_name(LPCWSTR name);
struct sam_group *sam_find_group_by_rid(DWORD rid);
struct sam_localgroup *sam_find_localgroup_by_name(LPCWSTR name);
BOOL sam_name_exists_as_non_alias(LPCWSTR name);

DWORD sam_compute_user_priv(const struct sam_user *user);
DWORD sam_compute_user_auth_flags(const struct sam_user *user);

BOOL sam_group_has_rid(const struct sam_group *grp, DWORD rid);
BOOL sam_group_add_rid(struct sam_group *grp, DWORD rid);
BOOL sam_group_remove_rid(struct sam_group *grp, DWORD rid);

BOOL sam_localgroup_has_sid(const struct sam_localgroup *lg, PSID sid);
BOOL sam_localgroup_add_sid(struct sam_localgroup *lg, PSID sid);
BOOL sam_localgroup_remove_sid(struct sam_localgroup *lg, PSID sid);

void sam_free_user(struct sam_user *user);
void sam_free_group(struct sam_group *grp);
void sam_free_localgroup(struct sam_localgroup *lg);

NET_API_STATUS sam_resolve_name_to_sid(LPCWSTR domain_and_name, PSID *out_sid);
void sam_resolve_sid_to_name(PSID sid, WCHAR **out_domain, WCHAR **out_name, SID_NAME_USE *out_use);

static inline SIZE_T sam_wstr_bytes(LPCWSTR s)
{
    return (s ? wcslen(s) + 1 : 1) * sizeof(WCHAR);
}

static inline LPWSTR sam_pack_wstr(BYTE **cursor, LPCWSTR s)
{
    LPWSTR dst = (LPWSTR)*cursor;
    SIZE_T bytes = sam_wstr_bytes(s);
    if (s)
        memcpy(dst, s, bytes);
    else
        dst[0] = 0;
    *cursor += bytes;
    return dst;
}

static inline PSID sam_pack_sid(BYTE *base, BYTE **cursor, PSID sid)
{
    DWORD len = GetLengthSid(sid);
    SIZE_T off = SAM_ALIGN_UP((SIZE_T)(*cursor - base), sizeof(DWORD));
    PSID dst = (PSID)(base + off);
    memcpy(dst, sid, len);
    *cursor = base + off + len;
    return dst;
}

#endif /* __SAMCLI_PRIVATE_H */
