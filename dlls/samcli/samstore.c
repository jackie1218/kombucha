/*
 * Local SAM store for samcli.dll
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

static CRITICAL_SECTION sam_cs;
static CRITICAL_SECTION_DEBUG sam_cs_debug =
{
    0, 0, &sam_cs,
    { &sam_cs_debug.ProcessLocksList, &sam_cs_debug.ProcessLocksList },
      0, 0, { (DWORD_PTR)(__FILE__ ": sam_cs") }
};
static CRITICAL_SECTION sam_cs = { &sam_cs_debug, -1, 0, 0, 0, 0 };

struct sam_store g_sam;

void sam_lock(void)
{
    EnterCriticalSection(&sam_cs);
}

void sam_unlock(void)
{
    LeaveCriticalSection(&sam_cs);
}

WCHAR *sam_strdup(LPCWSTR s)
{
    SIZE_T bytes;
    WCHAR *copy;

    if (!s) s = L"";
    bytes = (wcslen(s) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), 0, bytes);
    if (copy) memcpy(copy, s, bytes);
    return copy;
}

void sam_str_replace(WCHAR **dst, LPCWSTR src)
{
    WCHAR *copy = sam_strdup(src);
    if (!copy) return;
    HeapFree(GetProcessHeap(), 0, *dst);
    *dst = copy;
}

void sam_password_replace(WCHAR **dst, LPCWSTR src)
{
    WCHAR *copy = sam_strdup(src);
    if (!copy) return;
    if (*dst)
    {
        SecureZeroMemory(*dst, (wcslen(*dst) + 1) * sizeof(WCHAR));
        HeapFree(GetProcessHeap(), 0, *dst);
    }
    *dst = copy;
}

PSID sam_dup_sid(PSID src)
{
    DWORD len;
    PSID dst;

    if (!src || !IsValidSid(src)) return NULL;
    len = GetLengthSid(src);
    dst = HeapAlloc(GetProcessHeap(), 0, len);
    if (dst && !CopySid(len, dst, src))
    {
        HeapFree(GetProcessHeap(), 0, dst);
        return NULL;
    }
    return dst;
}

PSID sam_make_sub_sid(PSID domain_sid, DWORD rid)
{
    UCHAR sub_count;
    DWORD len;
    PSID sid;
    UCHAR i;

    if (!domain_sid || !IsValidSid(domain_sid)) return NULL;
    sub_count = *GetSidSubAuthorityCount(domain_sid);
    if (sub_count >= SID_MAX_SUB_AUTHORITIES) return NULL;

    len = GetSidLengthRequired(sub_count + 1);
    sid = HeapAlloc(GetProcessHeap(), 0, len);
    if (!sid) return NULL;

    InitializeSid(sid, GetSidIdentifierAuthority(domain_sid), sub_count + 1);
    for (i = 0; i < sub_count; i++)
        *GetSidSubAuthority(sid, i) = *GetSidSubAuthority(domain_sid, i);
    *GetSidSubAuthority(sid, sub_count) = rid;
    return sid;
}

ULONGLONG sam_now_seconds(void)
{
    FILETIME ft;
    ULARGE_INTEGER ui;
    GetSystemTimeAsFileTime(&ft);
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return ui.QuadPart / 10000000ULL;
}

NET_API_STATUS sam_validate_servername(LPCWSTR servername)
{
    WCHAR comp_nb[MAX_COMPUTERNAME_LENGTH + 1];
    WCHAR comp_dns[256];
    DWORD len;
    SIZE_T slen;
    LPCWSTR host;

    if (!servername || !servername[0])
        return NERR_Success;

    slen = wcslen(servername);

    /* Reject single leading backslash, empty UNC prefix, triple backslash, or trailing backslash */
    if (servername[0] == '\\')
    {
        if (servername[1] != '\\')
            return ERROR_INVALID_NAME;
        if (servername[2] == 0 || servername[2] == '\\')
            return ERROR_INVALID_NAME;
        if (servername[slen - 1] == '\\')
            return ERROR_INVALID_NAME;
        host = servername + 2;
    }
    else if (servername[0] == '/')
    {
        if (servername[1] != '/' || servername[2] == 0 || servername[2] == '/')
            return ERROR_INVALID_NAME;
        if (servername[slen - 1] == '/')
            return ERROR_INVALID_NAME;
        host = servername + 2;
    }
    else
    {
        if (servername[slen - 1] == '\\')
            return ERROR_INVALID_NAME;
        host = servername;
    }

    if (!wcscmp(host, L".") || !wcsicmp(host, L"localhost"))
        return NERR_Success;

    len = ARRAY_SIZE(comp_nb);
    if (GetComputerNameExW(ComputerNameNetBIOS, comp_nb, &len) && !wcsicmp(host, comp_nb))
        return NERR_Success;

    len = ARRAY_SIZE(comp_dns);
    if (GetComputerNameExW(ComputerNameDnsFullyQualified, comp_dns, &len) && !wcsicmp(host, comp_dns))
        return NERR_Success;

    return ERROR_BAD_NETPATH;
}

BOOL sam_is_valid_account_name(LPCWSTR name, SIZE_T max_len)
{
    static const WCHAR illegal[] = L"\"/\\[]:;|=,+*?<>@";
    SIZE_T len, i;

    if (!name || !name[0]) return FALSE;
    len = wcslen(name);
    if (len > max_len) return FALSE;

    for (i = 0; i < len; i++)
    {
        if (name[i] < 0x20 || wcschr(illegal, name[i]))
            return FALSE;
    }
    return TRUE;
}

struct sam_user *sam_find_user_by_name(LPCWSTR name)
{
    struct sam_user *user;
    if (!name) return NULL;
    LIST_FOR_EACH_ENTRY(user, &g_sam.users, struct sam_user, entry)
    {
        if (!wcsicmp(user->name, name))
            return user;
    }
    return NULL;
}

struct sam_user *sam_find_user_by_rid(DWORD rid)
{
    struct sam_user *user;
    LIST_FOR_EACH_ENTRY(user, &g_sam.users, struct sam_user, entry)
    {
        if (user->rid == rid)
            return user;
    }
    return NULL;
}

struct sam_user *sam_find_user_by_sid(PSID sid)
{
    struct sam_user *user;
    if (!sid || !IsValidSid(sid)) return NULL;
    LIST_FOR_EACH_ENTRY(user, &g_sam.users, struct sam_user, entry)
    {
        if (user->sid && EqualSid(user->sid, sid))
            return user;
    }
    return NULL;
}

struct sam_group *sam_find_group_by_name(LPCWSTR name)
{
    struct sam_group *grp;
    if (!name) return NULL;
    LIST_FOR_EACH_ENTRY(grp, &g_sam.groups, struct sam_group, entry)
    {
        if (!wcsicmp(grp->name, name))
            return grp;
    }
    return NULL;
}

struct sam_group *sam_find_group_by_rid(DWORD rid)
{
    struct sam_group *grp;
    LIST_FOR_EACH_ENTRY(grp, &g_sam.groups, struct sam_group, entry)
    {
        if (grp->rid == rid)
            return grp;
    }
    return NULL;
}

struct sam_localgroup *sam_find_localgroup_by_name(LPCWSTR name)
{
    struct sam_localgroup *lg;
    if (!name) return NULL;
    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (!wcsicmp(lg->name, name))
            return lg;
    }
    return NULL;
}

BOOL sam_name_exists_as_non_alias(LPCWSTR name)
{
    if (!name) return FALSE;
    return sam_find_user_by_name(name) != NULL || sam_find_group_by_name(name) != NULL;
}

BOOL sam_group_has_rid(const struct sam_group *grp, DWORD rid)
{
    const struct sam_rid_member *m;
    LIST_FOR_EACH_ENTRY(m, &grp->members, struct sam_rid_member, entry)
    {
        if (m->rid == rid)
            return TRUE;
    }
    return FALSE;
}

BOOL sam_group_add_rid(struct sam_group *grp, DWORD rid)
{
    struct sam_rid_member *m;
    if (sam_group_has_rid(grp, rid)) return TRUE;
    m = HeapAlloc(GetProcessHeap(), 0, sizeof(*m));
    if (!m) return FALSE;
    m->rid = rid;
    list_add_tail(&grp->members, &m->entry);
    return TRUE;
}

BOOL sam_group_remove_rid(struct sam_group *grp, DWORD rid)
{
    struct sam_rid_member *m, *next;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &grp->members, struct sam_rid_member, entry)
    {
        if (m->rid == rid)
        {
            list_remove(&m->entry);
            HeapFree(GetProcessHeap(), 0, m);
            return TRUE;
        }
    }
    return FALSE;
}

BOOL sam_localgroup_has_sid(const struct sam_localgroup *lg, PSID sid)
{
    const struct sam_sid_member *m;
    if (!sid || !IsValidSid(sid)) return FALSE;
    LIST_FOR_EACH_ENTRY(m, &lg->members, struct sam_sid_member, entry)
    {
        if (EqualSid(m->sid, sid))
            return TRUE;
    }
    return FALSE;
}

BOOL sam_localgroup_add_sid(struct sam_localgroup *lg, PSID sid)
{
    struct sam_sid_member *m;
    if (!sid || !IsValidSid(sid)) return FALSE;
    if (sam_localgroup_has_sid(lg, sid)) return TRUE;
    m = HeapAlloc(GetProcessHeap(), 0, sizeof(*m));
    if (!m) return FALSE;
    m->sid = sam_dup_sid(sid);
    if (!m->sid)
    {
        HeapFree(GetProcessHeap(), 0, m);
        return FALSE;
    }
    list_add_tail(&lg->members, &m->entry);
    return TRUE;
}

BOOL sam_localgroup_remove_sid(struct sam_localgroup *lg, PSID sid)
{
    struct sam_sid_member *m, *next;
    if (!sid || !IsValidSid(sid)) return FALSE;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &lg->members, struct sam_sid_member, entry)
    {
        if (EqualSid(m->sid, sid))
        {
            list_remove(&m->entry);
            HeapFree(GetProcessHeap(), 0, m->sid);
            HeapFree(GetProcessHeap(), 0, m);
            return TRUE;
        }
    }
    return FALSE;
}

DWORD sam_compute_user_priv(const struct sam_user *user)
{
    struct sam_localgroup *lg;

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (lg->builtin && lg->rid == DOMAIN_ALIAS_RID_ADMINS && sam_localgroup_has_sid(lg, user->sid))
            return USER_PRIV_ADMIN;
    }
    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (lg->builtin && lg->rid == DOMAIN_ALIAS_RID_USERS && sam_localgroup_has_sid(lg, user->sid))
            return USER_PRIV_USER;
    }
    return USER_PRIV_GUEST;
}

DWORD sam_compute_user_auth_flags(const struct sam_user *user)
{
    DWORD flags = user->auth_flags & 0x0Fu;
    struct sam_localgroup *lg;

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (!lg->builtin || !sam_localgroup_has_sid(lg, user->sid))
            continue;
        if (lg->rid == DOMAIN_ALIAS_RID_PRINT_OPS)
            flags |= AF_OP_PRINT;
        else if (lg->rid == DOMAIN_ALIAS_RID_SYSTEM_OPS)
            flags |= AF_OP_SERVER;
        else if (lg->rid == DOMAIN_ALIAS_RID_ACCOUNT_OPS)
            flags |= AF_OP_ACCOUNTS;
    }
    return flags;
}

void sam_free_user(struct sam_user *user)
{
    if (!user) return;
    HeapFree(GetProcessHeap(), 0, user->sid);
    HeapFree(GetProcessHeap(), 0, user->name);
    if (user->password)
    {
        SecureZeroMemory(user->password, (wcslen(user->password) + 1) * sizeof(WCHAR));
        HeapFree(GetProcessHeap(), 0, user->password);
    }
    HeapFree(GetProcessHeap(), 0, user->home_dir);
    HeapFree(GetProcessHeap(), 0, user->comment);
    HeapFree(GetProcessHeap(), 0, user->script_path);
    HeapFree(GetProcessHeap(), 0, user->full_name);
    HeapFree(GetProcessHeap(), 0, user->usr_comment);
    HeapFree(GetProcessHeap(), 0, user->parms);
    HeapFree(GetProcessHeap(), 0, user->workstations);
    HeapFree(GetProcessHeap(), 0, user->logon_server);
    HeapFree(GetProcessHeap(), 0, user->profile);
    HeapFree(GetProcessHeap(), 0, user->home_dir_drive);
    HeapFree(GetProcessHeap(), 0, user);
}

void sam_free_group(struct sam_group *grp)
{
    struct sam_rid_member *m, *next;
    if (!grp) return;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &grp->members, struct sam_rid_member, entry)
    {
        list_remove(&m->entry);
        HeapFree(GetProcessHeap(), 0, m);
    }
    HeapFree(GetProcessHeap(), 0, grp->sid);
    HeapFree(GetProcessHeap(), 0, grp->name);
    HeapFree(GetProcessHeap(), 0, grp->comment);
    HeapFree(GetProcessHeap(), 0, grp);
}

void sam_free_localgroup(struct sam_localgroup *lg)
{
    struct sam_sid_member *m, *next;
    if (!lg) return;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &lg->members, struct sam_sid_member, entry)
    {
        list_remove(&m->entry);
        HeapFree(GetProcessHeap(), 0, m->sid);
        HeapFree(GetProcessHeap(), 0, m);
    }
    HeapFree(GetProcessHeap(), 0, lg->sid);
    HeapFree(GetProcessHeap(), 0, lg->name);
    HeapFree(GetProcessHeap(), 0, lg->comment);
    HeapFree(GetProcessHeap(), 0, lg);
}

static struct sam_user *sam_create_default_user(LPCWSTR name, DWORD rid, DWORD flags, BOOL builtin)
{
    struct sam_user *u = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*u));
    if (!u) return NULL;

    u->rid = rid;
    u->sid = sam_make_sub_sid(g_sam.account_domain_sid, rid);
    u->name = sam_strdup(name);
    u->password = sam_strdup(L"");
    u->password_set_sec = sam_now_seconds();
    u->home_dir = sam_strdup(L"");
    u->comment = sam_strdup(L"");
    u->flags = flags;
    u->script_path = sam_strdup(L"");
    u->auth_flags = 0;
    u->full_name = sam_strdup(L"");
    u->usr_comment = sam_strdup(L"");
    u->parms = sam_strdup(L"");
    u->workstations = sam_strdup(L"");
    u->acct_expires = TIMEQ_FOREVER;
    u->max_storage = USER_MAXSTORAGE_UNLIMITED;
    u->units_per_week = UNITS_PER_WEEK;
    memset(u->logon_hours, 0xFF, sizeof(u->logon_hours));
    u->logon_server = sam_strdup(L"\\\\*");
    u->primary_group_id = DOMAIN_GROUP_RID_USERS;
    u->profile = sam_strdup(L"");
    u->home_dir_drive = sam_strdup(L"");
    u->builtin = builtin;

    if (!u->sid || !u->name || !u->password || !u->home_dir || !u->comment ||
        !u->script_path || !u->full_name || !u->usr_comment || !u->parms ||
        !u->workstations || !u->logon_server || !u->profile || !u->home_dir_drive)
    {
        sam_free_user(u);
        return NULL;
    }

    list_add_tail(&g_sam.users, &u->entry);
    return u;
}

static struct sam_localgroup *sam_create_builtin_localgroup(LPCWSTR name, LPCWSTR comment, DWORD rid)
{
    struct sam_localgroup *lg = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*lg));
    if (!lg) return NULL;

    lg->rid = rid;
    lg->sid = sam_make_sub_sid(g_sam.builtin_domain_sid, rid);
    lg->name = sam_strdup(name);
    lg->comment = sam_strdup(comment);
    lg->builtin = TRUE;
    list_init(&lg->members);

    if (!lg->sid || !lg->name || !lg->comment)
    {
        sam_free_localgroup(lg);
        return NULL;
    }

    list_add_tail(&g_sam.localgroups, &lg->entry);
    return lg;
}

BOOL sam_ensure_init(void)
{
    LSA_OBJECT_ATTRIBUTES attrs;
    LSA_HANDLE policy = NULL;
    POLICY_ACCOUNT_DOMAIN_INFO *dom_info = NULL;
    SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    struct sam_group *none_grp;
    struct sam_localgroup *lg_admins, *lg_users, *lg_guests;
    struct sam_user *u_admin, *u_guest, *u_cur = NULL;
    WCHAR cur_user[UNLEN + 1];
    DWORD len;

    if (g_sam.initialized) return TRUE;

    list_init(&g_sam.users);
    list_init(&g_sam.groups);
    list_init(&g_sam.localgroups);

    /* Account domain info from LSA */
    memset(&attrs, 0, sizeof(attrs));
    attrs.Length = sizeof(attrs);
    if (LsaOpenPolicy(NULL, &attrs, POLICY_VIEW_LOCAL_INFORMATION, &policy) == STATUS_SUCCESS)
    {
        if (LsaQueryInformationPolicy(policy, PolicyAccountDomainInformation, (PVOID *)&dom_info) == STATUS_SUCCESS &&
            dom_info)
        {
            if (dom_info->DomainName.Buffer && dom_info->DomainName.Length)
            {
                SIZE_T chars = min(dom_info->DomainName.Length / sizeof(WCHAR),
                                   ARRAY_SIZE(g_sam.account_domain_name) - 1);
                memcpy(g_sam.account_domain_name, dom_info->DomainName.Buffer, chars * sizeof(WCHAR));
                g_sam.account_domain_name[chars] = 0;
            }
            if (dom_info->DomainSid && IsValidSid(dom_info->DomainSid))
                g_sam.account_domain_sid = sam_dup_sid(dom_info->DomainSid);
            LsaFreeMemory(dom_info);
        }
        LsaClose(policy);
    }

    if (!g_sam.account_domain_name[0])
    {
        len = ARRAY_SIZE(g_sam.account_domain_name);
        if (!GetComputerNameExW(ComputerNameNetBIOS, g_sam.account_domain_name, &len))
            wcscpy(g_sam.account_domain_name, L"WORKSTATION");
    }

    if (!g_sam.account_domain_sid)
    {
        PSID sid = HeapAlloc(GetProcessHeap(), 0, GetSidLengthRequired(4));
        if (!sid) return FALSE;
        InitializeSid(sid, &nt_auth, 4);
        *GetSidSubAuthority(sid, 0) = SECURITY_NT_NON_UNIQUE;
        *GetSidSubAuthority(sid, 1) = 1000;
        *GetSidSubAuthority(sid, 2) = 2000;
        *GetSidSubAuthority(sid, 3) = 3000;
        g_sam.account_domain_sid = sid;
    }

    g_sam.builtin_domain_sid = HeapAlloc(GetProcessHeap(), 0, GetSidLengthRequired(1));
    if (!g_sam.builtin_domain_sid) return FALSE;
    InitializeSid(g_sam.builtin_domain_sid, &nt_auth, 1);
    *GetSidSubAuthority(g_sam.builtin_domain_sid, 0) = SECURITY_BUILTIN_DOMAIN_RID;

    /* Default modals */
    g_sam.modals.min_passwd_len = 0;
    g_sam.modals.max_passwd_age = 42 * 86400;
    g_sam.modals.min_passwd_age = 0;
    g_sam.modals.force_logoff = TIMEQ_FOREVER;
    g_sam.modals.password_hist_len = 0;
    g_sam.modals.role = UAS_ROLE_PRIMARY;
    g_sam.modals.primary = sam_strdup(L"");
    g_sam.modals.lockout_duration = 1800;
    g_sam.modals.lockout_observation_window = 1800;
    g_sam.modals.lockout_threshold = 0;

    /* Default Builtin local groups (S-1-5-32-*) */
    lg_admins = sam_create_builtin_localgroup(L"Administrators",
        L"Administrators have complete and unrestricted access to the computer/domain",
        DOMAIN_ALIAS_RID_ADMINS);
    lg_users = sam_create_builtin_localgroup(L"Users",
        L"Users are prevented from making accidental or intentional system-wide changes",
        DOMAIN_ALIAS_RID_USERS);
    lg_guests = sam_create_builtin_localgroup(L"Guests",
        L"Guests have the same access as members of the Users group by default",
        DOMAIN_ALIAS_RID_GUESTS);
    sam_create_builtin_localgroup(L"Power Users",
        L"Power Users are included for backwards compatibility",
        DOMAIN_ALIAS_RID_POWER_USERS);
    sam_create_builtin_localgroup(L"Backup Operators",
        L"Backup Operators can override security restrictions for backup or restore",
        DOMAIN_ALIAS_RID_BACKUP_OPS);
    sam_create_builtin_localgroup(L"Replicator",
        L"Supports file replication in a domain",
        DOMAIN_ALIAS_RID_REPLICATOR);

    /* Default Global Group "None" (RID 513) */
    none_grp = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*none_grp));
    if (none_grp)
    {
        none_grp->rid = DOMAIN_GROUP_RID_USERS;
        none_grp->sid = sam_make_sub_sid(g_sam.account_domain_sid, DOMAIN_GROUP_RID_USERS);
        none_grp->name = sam_strdup(L"None");
        none_grp->comment = sam_strdup(L"Ordinary users");
        none_grp->attributes = SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED;
        none_grp->builtin = TRUE;
        list_init(&none_grp->members);
        list_add_tail(&g_sam.groups, &none_grp->entry);
    }

    /* Default built-in users */
    u_admin = sam_create_default_user(L"Administrator", DOMAIN_USER_RID_ADMIN,
        UF_SCRIPT | UF_NORMAL_ACCOUNT | UF_DONT_EXPIRE_PASSWD, TRUE);
    u_guest = sam_create_default_user(L"Guest", DOMAIN_USER_RID_GUEST,
        UF_SCRIPT | UF_NORMAL_ACCOUNT | UF_ACCOUNTDISABLE | UF_DONT_EXPIRE_PASSWD, TRUE);

    if (u_admin && none_grp) sam_group_add_rid(none_grp, u_admin->rid);
    if (u_admin && lg_admins) sam_localgroup_add_sid(lg_admins, u_admin->sid);
    if (u_guest && none_grp) sam_group_add_rid(none_grp, u_guest->rid);
    if (u_guest && lg_guests) sam_localgroup_add_sid(lg_guests, u_guest->sid);

    g_sam.next_rid = 1000;

    len = ARRAY_SIZE(cur_user);
    if (GetUserNameW(cur_user, &len) && cur_user[0] &&
        !sam_find_user_by_name(cur_user))
    {
        DWORD cur_rid = 1000;
        BYTE sid_buf[SECURITY_MAX_SID_SIZE];
        DWORD sid_sz = sizeof(sid_buf);
        WCHAR dom_buf[256];
        DWORD dom_sz = ARRAY_SIZE(dom_buf);
        SID_NAME_USE use;

        if (LookupAccountNameW(NULL, cur_user, (PSID)sid_buf, &sid_sz, dom_buf, &dom_sz, &use))
        {
            UCHAR cnt = *GetSidSubAuthorityCount((PSID)sid_buf);
            if (cnt > 0)
            {
                DWORD r = *GetSidSubAuthority((PSID)sid_buf, cnt - 1);
                if (r >= 1000) cur_rid = r;
            }
        }

        u_cur = sam_create_default_user(cur_user, cur_rid,
            UF_SCRIPT | UF_NORMAL_ACCOUNT | UF_DONT_EXPIRE_PASSWD, FALSE);
        if (u_cur)
        {
            if (none_grp) sam_group_add_rid(none_grp, u_cur->rid);
            if (lg_users) sam_localgroup_add_sid(lg_users, u_cur->sid);
            if (lg_admins) sam_localgroup_add_sid(lg_admins, u_cur->sid);
        }
        if (cur_rid >= g_sam.next_rid)
            g_sam.next_rid = cur_rid + 1;
    }
    else
    {
        g_sam.next_rid = 1001;
    }

    g_sam.initialized = TRUE;
    return TRUE;
}

NET_API_STATUS sam_resolve_name_to_sid(LPCWSTR domain_and_name, PSID *out_sid)
{
    const WCHAR *slash, *acct_name;
    WCHAR dom_prefix[256];
    BOOL local_dom = TRUE;
    struct sam_user *u;
    struct sam_group *g;
    struct sam_localgroup *lg;
    BYTE sid_buf[SECURITY_MAX_SID_SIZE];
    DWORD sid_sz = sizeof(sid_buf);
    WCHAR ref_dom[256];
    DWORD ref_dom_sz = ARRAY_SIZE(ref_dom);
    SID_NAME_USE use;

    *out_sid = NULL;
    if (!domain_and_name || !domain_and_name[0])
        return ERROR_NO_SUCH_MEMBER;

    slash = wcschr(domain_and_name, '\\');
    if (slash)
    {
        SIZE_T dlen = slash - domain_and_name;
        if (dlen >= ARRAY_SIZE(dom_prefix))
            return ERROR_NO_SUCH_MEMBER;
        memcpy(dom_prefix, domain_and_name, dlen * sizeof(WCHAR));
        dom_prefix[dlen] = 0;
        acct_name = slash + 1;
        if (!acct_name[0])
            return ERROR_NO_SUCH_MEMBER;

        if (wcsicmp(dom_prefix, g_sam.account_domain_name) != 0 &&
            wcsicmp(dom_prefix, L"BUILTIN") != 0 &&
            wcscmp(dom_prefix, L".") != 0)
        {
            WCHAR comp_nb[MAX_COMPUTERNAME_LENGTH + 1];
            DWORD clen = ARRAY_SIZE(comp_nb);
            if (!GetComputerNameExW(ComputerNameNetBIOS, comp_nb, &clen) ||
                wcsicmp(dom_prefix, comp_nb) != 0)
            {
                local_dom = FALSE;
            }
        }
    }
    else
    {
        dom_prefix[0] = 0;
        acct_name = domain_and_name;
    }

    if (local_dom)
    {
        if (!dom_prefix[0] || wcsicmp(dom_prefix, L"BUILTIN") != 0)
        {
            if ((u = sam_find_user_by_name(acct_name)))
            {
                *out_sid = sam_dup_sid(u->sid);
                return *out_sid ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
            }
            if ((g = sam_find_group_by_name(acct_name)))
            {
                *out_sid = sam_dup_sid(g->sid);
                return *out_sid ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
            }
        }
        if ((lg = sam_find_localgroup_by_name(acct_name)))
        {
            *out_sid = sam_dup_sid(lg->sid);
            return *out_sid ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
        }
    }

    /* Fall back to Windows/LSA LookupAccountNameW for well-known SIDs */
    if (LookupAccountNameW(NULL, domain_and_name, (PSID)sid_buf, &sid_sz, ref_dom, &ref_dom_sz, &use))
    {
        if (use == SidTypeUser || use == SidTypeGroup ||
            use == SidTypeWellKnownGroup || use == SidTypeAlias)
        {
            *out_sid = sam_dup_sid((PSID)sid_buf);
            return *out_sid ? NERR_Success : ERROR_NOT_ENOUGH_MEMORY;
        }
        return ERROR_NO_SUCH_MEMBER;
    }

    return ERROR_NO_SUCH_MEMBER;
}

void sam_resolve_sid_to_name(PSID sid, WCHAR **out_domain, WCHAR **out_name, SID_NAME_USE *out_use)
{
    struct sam_user *u;
    struct sam_group *g;
    struct sam_localgroup *lg;
    WCHAR name_buf[256], dom_buf[256];
    DWORD name_sz = ARRAY_SIZE(name_buf), dom_sz = ARRAY_SIZE(dom_buf);
    SID_NAME_USE use;

    if ((u = sam_find_user_by_sid(sid)))
    {
        *out_domain = sam_strdup(g_sam.account_domain_name);
        *out_name = sam_strdup(u->name);
        *out_use = SidTypeUser;
        return;
    }

    LIST_FOR_EACH_ENTRY(g, &g_sam.groups, struct sam_group, entry)
    {
        if (g->sid && EqualSid(g->sid, sid))
        {
            *out_domain = sam_strdup(g_sam.account_domain_name);
            *out_name = sam_strdup(g->name);
            *out_use = SidTypeGroup;
            return;
        }
    }

    LIST_FOR_EACH_ENTRY(lg, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        if (lg->sid && EqualSid(lg->sid, sid))
        {
            *out_domain = sam_strdup(lg->builtin ? L"BUILTIN" : g_sam.account_domain_name);
            *out_name = sam_strdup(lg->name);
            *out_use = SidTypeAlias;
            return;
        }
    }

    if (LookupAccountSidW(NULL, sid, name_buf, &name_sz, dom_buf, &dom_sz, &use))
    {
        *out_domain = sam_strdup(dom_buf);
        *out_name = sam_strdup(name_buf);
        *out_use = use;
        return;
    }

    *out_domain = sam_strdup(L"");
    *out_name = sam_strdup(L"");
    *out_use = SidTypeUnknown;
}

static void sam_cleanup_store(void)
{
    struct sam_user *u, *unext;
    struct sam_group *g, *gnext;
    struct sam_localgroup *lg, *lgnext;

    if (!g_sam.initialized) return;

    LIST_FOR_EACH_ENTRY_SAFE(u, unext, &g_sam.users, struct sam_user, entry)
    {
        list_remove(&u->entry);
        sam_free_user(u);
    }
    LIST_FOR_EACH_ENTRY_SAFE(g, gnext, &g_sam.groups, struct sam_group, entry)
    {
        list_remove(&g->entry);
        sam_free_group(g);
    }
    LIST_FOR_EACH_ENTRY_SAFE(lg, lgnext, &g_sam.localgroups, struct sam_localgroup, entry)
    {
        list_remove(&lg->entry);
        sam_free_localgroup(lg);
    }
    HeapFree(GetProcessHeap(), 0, g_sam.account_domain_sid);
    HeapFree(GetProcessHeap(), 0, g_sam.builtin_domain_sid);
    HeapFree(GetProcessHeap(), 0, g_sam.modals.primary);
    memset(&g_sam, 0, sizeof(g_sam));
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    TRACE("(%p, %lu, %p)\n", hinst, reason, reserved);
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            sam_cleanup_store();
        break;
    }
    return TRUE;
}
