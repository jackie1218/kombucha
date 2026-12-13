/*
 * SAM client library in-process object store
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

#include <string.h>
#include "samlib_private.h"

static CRITICAL_SECTION sam_cs;
static CRITICAL_SECTION_DEBUG sam_cs_debug =
{
    0, 0, &sam_cs,
    { &sam_cs_debug.ProcessLocksList, &sam_cs_debug.ProcessLocksList },
    0, 0, { (DWORD_PTR)(__FILE__ ": sam_cs") }
};
static CRITICAL_SECTION sam_cs = { &sam_cs_debug, -1, 0, 0, 0, 0 };

static struct list sam_domains = LIST_INIT(sam_domains);
static struct list sam_handles = LIST_INIT(sam_handles);
static struct list sam_notifications = LIST_INIT(sam_notifications);
static BOOL sam_initialized;

void *sam_alloc(SIZE_T size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size ? size : 1);
}

void sam_free(void *ptr)
{
    if (ptr)
        HeapFree(GetProcessHeap(), 0, ptr);
}

WCHAR *sam_strdup(const WCHAR *s)
{
    SIZE_T len;
    WCHAR *copy;

    if (!s) return NULL;
    len = (wcslen(s) + 1) * sizeof(WCHAR);
    copy = sam_alloc(len);
    if (copy) memcpy(copy, s, len);
    return copy;
}

WCHAR *sam_strdup_ustr(const UNICODE_STRING *ustr)
{
    SIZE_T chars;
    WCHAR *copy;

    if (!ustr || !ustr->Buffer || !ustr->Length)
        return sam_strdup(L"");
    chars = ustr->Length / sizeof(WCHAR);
    copy = sam_alloc((chars + 1) * sizeof(WCHAR));
    if (!copy) return NULL;
    memcpy(copy, ustr->Buffer, chars * sizeof(WCHAR));
    copy[chars] = 0;
    return copy;
}

PSID sam_dup_sid(PSID sid)
{
    DWORD len;
    PSID copy;

    if (!sid || !IsValidSid(sid)) return NULL;
    len = GetLengthSid(sid);
    copy = sam_alloc(len);
    if (!copy) return NULL;
    if (!CopySid(len, copy, sid))
    {
        sam_free(copy);
        return NULL;
    }
    return copy;
}

PSID sam_make_rid_sid(PSID domain_sid, ULONG rid)
{
    UCHAR sub_count;
    DWORD len;
    PSID out;
    SID *s;
    UCHAR i;

    if (!domain_sid || !IsValidSid(domain_sid)) return NULL;
    sub_count = *GetSidSubAuthorityCount(domain_sid);
    if (sub_count >= SID_MAX_SUB_AUTHORITIES) return NULL;

    len = GetSidLengthRequired(sub_count + 1);
    out = sam_alloc(len);
    if (!out) return NULL;

    s = (SID *)out;
    s->Revision = SID_REVISION;
    s->SubAuthorityCount = sub_count + 1;
    s->IdentifierAuthority = *GetSidIdentifierAuthority(domain_sid);
    for (i = 0; i < sub_count; i++)
        s->SubAuthority[i] = *GetSidSubAuthority(domain_sid, i);
    s->SubAuthority[sub_count] = rid;
    return out;
}

PSECURITY_DESCRIPTOR sam_create_default_sd(PSID owner_sid, ULONG *out_len)
{
    SECURITY_DESCRIPTOR abs_sd;
    PSECURITY_DESCRIPTOR self_rel;
    DWORD needed = 0;

    *out_len = 0;
    if (!InitializeSecurityDescriptor(&abs_sd, SECURITY_DESCRIPTOR_REVISION))
        return NULL;
    if (owner_sid && IsValidSid(owner_sid))
        SetSecurityDescriptorOwner(&abs_sd, owner_sid, FALSE);
    SetSecurityDescriptorDacl(&abs_sd, TRUE, NULL, FALSE);

    MakeSelfRelativeSD(&abs_sd, NULL, &needed);
    if (!needed) return NULL;
    self_rel = sam_alloc(needed);
    if (!self_rel) return NULL;
    if (!MakeSelfRelativeSD(&abs_sd, self_rel, &needed))
    {
        sam_free(self_rel);
        return NULL;
    }
    *out_len = needed;
    return self_rel;
}

NTSTATUS sam_set_sd(PSECURITY_DESCRIPTOR *dst, ULONG *dst_len, PSECURITY_DESCRIPTOR src)
{
    DWORD len = 0;
    PSECURITY_DESCRIPTOR copy;
    SECURITY_DESCRIPTOR_CONTROL ctrl = 0;
    DWORD rev = 0;

    if (!src || !IsValidSecurityDescriptor(src))
        return STATUS_INVALID_SECURITY_DESCR;

    if (!GetSecurityDescriptorControl(src, &ctrl, &rev))
        return STATUS_INVALID_SECURITY_DESCR;

    if (ctrl & SE_SELF_RELATIVE)
    {
        len = GetSecurityDescriptorLength(src);
        copy = sam_alloc(len);
        if (!copy) return STATUS_NO_MEMORY;
        memcpy(copy, src, len);
    }
    else
    {
        MakeSelfRelativeSD(src, NULL, &len);
        if (!len) return STATUS_INVALID_SECURITY_DESCR;
        copy = sam_alloc(len);
        if (!copy) return STATUS_NO_MEMORY;
        if (!MakeSelfRelativeSD(src, copy, &len))
        {
            sam_free(copy);
            return STATUS_INVALID_SECURITY_DESCR;
        }
    }

    sam_free(*dst);
    *dst = copy;
    *dst_len = len;
    return STATUS_SUCCESS;
}

NTSTATUS sam_query_sd(PSECURITY_DESCRIPTOR src, ULONG src_len, PSECURITY_DESCRIPTOR *out)
{
    PSECURITY_DESCRIPTOR copy;

    if (!out) return STATUS_INVALID_PARAMETER;
    *out = NULL;
    if (!src || !src_len)
    {
        ULONG def_len = 0;
        copy = sam_create_default_sd(NULL, &def_len);
        if (!copy) return STATUS_NO_MEMORY;
        *out = copy;
        return STATUS_SUCCESS;
    }
    copy = sam_alloc(src_len);
    if (!copy) return STATUS_NO_MEMORY;
    memcpy(copy, src, src_len);
    *out = copy;
    return STATUS_SUCCESS;
}

void sam_free_user_obj(struct sam_user_obj *u)
{
    if (!u) return;
    sam_free(u->name);
    sam_free(u->full_name);
    sam_free(u->home_dir);
    sam_free(u->home_dir_drive);
    sam_free(u->script_path);
    sam_free(u->profile_path);
    sam_free(u->admin_comment);
    sam_free(u->user_comment);
    sam_free(u->workstations);
    sam_free(u->parameters);
    if (u->password)
    {
        SecureZeroMemory(u->password, wcslen(u->password) * sizeof(WCHAR));
        sam_free(u->password);
    }
    sam_free(u->sd);
    sam_free(u);
}

void sam_free_group_obj(struct sam_group_obj *g)
{
    struct sam_group_member *m, *next;

    if (!g) return;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &g->members, struct sam_group_member, entry)
    {
        list_remove(&m->entry);
        sam_free(m);
    }
    sam_free(g->name);
    sam_free(g->comment);
    sam_free(g->sd);
    sam_free(g);
}

void sam_free_alias_obj(struct sam_alias_obj *a)
{
    struct sam_alias_member *m, *next;

    if (!a) return;
    LIST_FOR_EACH_ENTRY_SAFE(m, next, &a->members, struct sam_alias_member, entry)
    {
        list_remove(&m->entry);
        sam_free(m->sid);
        sam_free(m);
    }
    sam_free(a->name);
    sam_free(a->comment);
    sam_free(a->sd);
    sam_free(a);
}

struct sam_user_obj *sam_create_user_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                         ULONG account_control, ULONG rid, BOOLEAN builtin)
{
    struct sam_user_obj *u;
    FILETIME ft;

    u = sam_alloc(sizeof(*u));
    if (!u) return NULL;

    u->rid = rid;
    u->name = sam_strdup(name);
    u->full_name = sam_strdup(L"");
    u->home_dir = sam_strdup(L"");
    u->home_dir_drive = sam_strdup(L"");
    u->script_path = sam_strdup(L"");
    u->profile_path = sam_strdup(L"");
    u->admin_comment = sam_strdup(L"");
    u->user_comment = sam_strdup(L"");
    u->workstations = sam_strdup(L"");
    u->parameters = sam_strdup(L"");
    u->password = sam_strdup(L"");
    u->primary_group_id = DOMAIN_GROUP_RID_USERS;
    u->account_control = account_control ? account_control : USER_NORMAL_ACCOUNT;
    u->units_per_week = 168;
    memset(u->logon_hours, 0xFF, sizeof(u->logon_hours));
    u->account_expires.QuadPart = 0x7FFFFFFFFFFFFFFFLL;
    GetSystemTimeAsFileTime(&ft);
    u->password_last_set.LowPart = ft.dwLowDateTime;
    u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
    u->builtin = builtin;
    u->sd = sam_create_default_sd(dom->sid, &u->sd_len);

    if (!u->name || !u->full_name || !u->home_dir || !u->home_dir_drive ||
        !u->script_path || !u->profile_path || !u->admin_comment || !u->user_comment ||
        !u->workstations || !u->parameters || !u->password)
    {
        sam_free_user_obj(u);
        return NULL;
    }

    list_add_tail(&dom->users, &u->entry);
    dom->modified_count.QuadPart++;
    return u;
}

struct sam_group_obj *sam_create_group_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                           const WCHAR *comment, ULONG rid, BOOLEAN builtin)
{
    struct sam_group_obj *g;

    g = sam_alloc(sizeof(*g));
    if (!g) return NULL;

    list_init(&g->members);
    g->rid = rid;
    g->name = sam_strdup(name);
    g->comment = sam_strdup(comment ? comment : L"");
    g->attributes = SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED;
    g->builtin = builtin;
    g->sd = sam_create_default_sd(dom->sid, &g->sd_len);

    if (!g->name || !g->comment)
    {
        sam_free_group_obj(g);
        return NULL;
    }

    list_add_tail(&dom->groups, &g->entry);
    dom->modified_count.QuadPart++;
    return g;
}

struct sam_alias_obj *sam_create_alias_obj(struct sam_domain_obj *dom, const WCHAR *name,
                                           const WCHAR *comment, ULONG rid, BOOLEAN builtin)
{
    struct sam_alias_obj *a;

    a = sam_alloc(sizeof(*a));
    if (!a) return NULL;

    list_init(&a->members);
    a->rid = rid;
    a->name = sam_strdup(name);
    a->comment = sam_strdup(comment ? comment : L"");
    a->builtin = builtin;
    a->sd = sam_create_default_sd(dom->sid, &a->sd_len);

    if (!a->name || !a->comment)
    {
        sam_free_alias_obj(a);
        return NULL;
    }

    list_add_tail(&dom->aliases, &a->entry);
    dom->modified_count.QuadPart++;
    return a;
}

NTSTATUS sam_group_add_member_locked(struct sam_group_obj *grp, ULONG rid, ULONG attrs)
{
    struct sam_group_member *m;

    LIST_FOR_EACH_ENTRY(m, &grp->members, struct sam_group_member, entry)
    {
        if (m->rid == rid)
            return STATUS_MEMBER_IN_GROUP;
    }

    m = sam_alloc(sizeof(*m));
    if (!m) return STATUS_NO_MEMORY;
    m->rid = rid;
    m->attributes = attrs ? attrs : (SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED);
    list_add_tail(&grp->members, &m->entry);
    return STATUS_SUCCESS;
}

NTSTATUS sam_group_remove_member_locked(struct sam_group_obj *grp, ULONG rid)
{
    struct sam_group_member *m;

    LIST_FOR_EACH_ENTRY(m, &grp->members, struct sam_group_member, entry)
    {
        if (m->rid == rid)
        {
            list_remove(&m->entry);
            sam_free(m);
            return STATUS_SUCCESS;
        }
    }
    return STATUS_MEMBER_NOT_IN_GROUP;
}

NTSTATUS sam_alias_add_member_locked(struct sam_alias_obj *alias, PSID sid)
{
    struct sam_alias_member *m;

    if (!sid || !IsValidSid(sid))
        return STATUS_INVALID_SID;

    LIST_FOR_EACH_ENTRY(m, &alias->members, struct sam_alias_member, entry)
    {
        if (EqualSid(m->sid, sid))
            return STATUS_MEMBER_IN_ALIAS;
    }

    m = sam_alloc(sizeof(*m));
    if (!m) return STATUS_NO_MEMORY;
    m->sid = sam_dup_sid(sid);
    if (!m->sid)
    {
        sam_free(m);
        return STATUS_NO_MEMORY;
    }
    list_add_tail(&alias->members, &m->entry);
    return STATUS_SUCCESS;
}

NTSTATUS sam_alias_remove_member_locked(struct sam_alias_obj *alias, PSID sid)
{
    struct sam_alias_member *m;

    if (!sid || !IsValidSid(sid))
        return STATUS_INVALID_SID;

    LIST_FOR_EACH_ENTRY(m, &alias->members, struct sam_alias_member, entry)
    {
        if (EqualSid(m->sid, sid))
        {
            list_remove(&m->entry);
            sam_free(m->sid);
            sam_free(m);
            return STATUS_SUCCESS;
        }
    }
    return STATUS_MEMBER_NOT_IN_ALIAS;
}

void sam_remove_sid_from_domain_aliases(struct sam_domain_obj *dom, PSID sid)
{
    struct sam_alias_obj *a;

    if (!dom || !sid || !IsValidSid(sid)) return;
    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
        sam_alias_remove_member_locked(a, sid);
}

void sam_remove_rid_from_domain_groups(struct sam_domain_obj *dom, ULONG rid)
{
    struct sam_group_obj *g;

    if (!dom) return;
    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
        sam_group_remove_member_locked(g, rid);
}

static struct sam_domain_obj *sam_create_domain_obj(ULONG id, const WCHAR *name, PSID sid)
{
    struct sam_domain_obj *dom;
    FILETIME ft;

    dom = sam_alloc(sizeof(*dom));
    if (!dom) return NULL;

    list_init(&dom->users);
    list_init(&dom->groups);
    list_init(&dom->aliases);
    dom->id = id;
    dom->name = sam_strdup(name);
    dom->oem_info = sam_strdup(L"");
    dom->replica_source = sam_strdup(L"");
    dom->sid = sam_dup_sid(sid);
    dom->min_password_length = 0;
    dom->password_history_length = 0;
    dom->password_properties = 0;
    dom->max_password_age.QuadPart = -36288000000000LL; /* 42 days */
    dom->min_password_age.QuadPart = 0;
    dom->force_logoff.QuadPart = 0x8000000000000000LL; /* never */
    dom->lockout_duration.QuadPart = -18000000000LL; /* 30 minutes */
    dom->lockout_window.QuadPart = -18000000000LL;
    dom->lockout_threshold = 0;
    dom->modified_count.QuadPart = 1;
    GetSystemTimeAsFileTime(&ft);
    dom->creation_time.LowPart = ft.dwLowDateTime;
    dom->creation_time.HighPart = (LONG)ft.dwHighDateTime;
    dom->server_state = DomainServerEnabled;
    dom->server_role = DomainServerRolePrimary;
    dom->uas_compat = FALSE;
    dom->next_rid = 1001;
    dom->sd = sam_create_default_sd(dom->sid, &dom->sd_len);

    if (!dom->name || !dom->oem_info || !dom->replica_source || !dom->sid)
    {
        sam_free(dom->name);
        sam_free(dom->oem_info);
        sam_free(dom->replica_source);
        sam_free(dom->sid);
        sam_free(dom->sd);
        sam_free(dom);
        return NULL;
    }

    list_add_tail(&sam_domains, &dom->entry);
    return dom;
}

static void sam_populate_defaults(void)
{
    static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 1];
    WCHAR user_name[256];
    DWORD len;
    PSID acct_sid = NULL, builtin_sid = NULL;
    PSID admin_sid = NULL, cur_sid = NULL;
    struct sam_domain_obj *acct_dom, *builtin_dom;
    struct sam_group_obj *none_grp;
    struct sam_alias_obj *admins_alias, *users_alias, *guests_alias;
    struct sam_user_obj *u;

    len = ARRAY_SIZE(comp_name);
    if (!GetComputerNameW(comp_name, &len) || !comp_name[0])
        wcscpy(comp_name, L"COMPUTER");

    if (!AllocateAndInitializeSid((PSID_IDENTIFIER_AUTHORITY)&nt_auth, 4,
                                  SECURITY_NT_NON_UNIQUE, 0x12345678, 0x9ABCDEF0, 0x13579BDF,
                                  0, 0, 0, 0, &acct_sid))
        return;

    if (!AllocateAndInitializeSid((PSID_IDENTIFIER_AUTHORITY)&nt_auth, 1,
                                  SECURITY_BUILTIN_DOMAIN_RID,
                                  0, 0, 0, 0, 0, 0, 0, &builtin_sid))
    {
        FreeSid(acct_sid);
        return;
    }

    acct_dom = sam_create_domain_obj(1, comp_name, acct_sid);
    builtin_dom = sam_create_domain_obj(2, L"Builtin", builtin_sid);
    FreeSid(acct_sid);
    FreeSid(builtin_sid);

    if (!acct_dom || !builtin_dom) return;

    /* Default users in account domain */
    u = sam_create_user_obj(acct_dom, L"Administrator",
                            USER_NORMAL_ACCOUNT | USER_DONT_EXPIRE_PASSWORD,
                            DOMAIN_USER_RID_ADMIN, TRUE);
    if (u)
    {
        sam_free(u->admin_comment);
        u->admin_comment = sam_strdup(L"Built-in account for administering the computer/domain");
    }

    u = sam_create_user_obj(acct_dom, L"Guest",
                            USER_NORMAL_ACCOUNT | USER_ACCOUNT_DISABLED |
                            USER_PASSWORD_NOT_REQUIRED | USER_DONT_EXPIRE_PASSWORD,
                            DOMAIN_USER_RID_GUEST, TRUE);
    if (u)
    {
        sam_free(u->admin_comment);
        u->admin_comment = sam_strdup(L"Built-in account for guest access to the computer/domain");
    }

    len = ARRAY_SIZE(user_name);
    if (GetUserNameW(user_name, &len) && user_name[0] &&
        _wcsicmp(user_name, L"Administrator") != 0 && _wcsicmp(user_name, L"Guest") != 0)
    {
        sam_create_user_obj(acct_dom, user_name,
                            USER_NORMAL_ACCOUNT | USER_DONT_EXPIRE_PASSWORD,
                            1000, FALSE);
    }

    /* Default group "None" in account domain */
    none_grp = sam_create_group_obj(acct_dom, L"None", L"Ordinary users",
                                    DOMAIN_GROUP_RID_USERS, TRUE);
    if (none_grp)
    {
        LIST_FOR_EACH_ENTRY(u, &acct_dom->users, struct sam_user_obj, entry)
            sam_group_add_member_locked(none_grp, u->rid,
                                        SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED);
    }

    /* Builtin aliases */
    admins_alias = sam_create_alias_obj(builtin_dom, L"Administrators",
                                        L"Administrators have complete and unrestricted access to the computer/domain",
                                        DOMAIN_ALIAS_RID_ADMINS, TRUE);
    users_alias = sam_create_alias_obj(builtin_dom, L"Users",
                                       L"Users are prevented from making accidental or intentional system-wide changes",
                                       DOMAIN_ALIAS_RID_USERS, TRUE);
    guests_alias = sam_create_alias_obj(builtin_dom, L"Guests",
                                        L"Guests have the same access as members of the Users group by default",
                                        DOMAIN_ALIAS_RID_GUESTS, TRUE);
    sam_create_alias_obj(builtin_dom, L"Power Users",
                         L"Power Users are included for backwards compatibility",
                         DOMAIN_ALIAS_RID_POWER_USERS, TRUE);
    sam_create_alias_obj(builtin_dom, L"Backup Operators",
                         L"Backup Operators can override security restrictions for the sole purpose of backing up or restoring files",
                         DOMAIN_ALIAS_RID_BACKUP_OPS, TRUE);
    sam_create_alias_obj(builtin_dom, L"Replicator",
                         L"Supports file replication in a domain",
                         DOMAIN_ALIAS_RID_REPLICATOR, TRUE);
    sam_create_alias_obj(builtin_dom, L"Remote Desktop Users",
                         L"Members in this group are granted the right to logon remotely",
                         DOMAIN_ALIAS_RID_REMOTE_DESKTOP_USERS, TRUE);

    admin_sid = sam_make_rid_sid(acct_dom->sid, DOMAIN_USER_RID_ADMIN);
    if (admin_sid)
    {
        if (admins_alias) sam_alias_add_member_locked(admins_alias, admin_sid);
        sam_free(admin_sid);
    }
    if (sam_find_user_by_rid(acct_dom, 1000))
    {
        cur_sid = sam_make_rid_sid(acct_dom->sid, 1000);
        if (cur_sid)
        {
            if (admins_alias) sam_alias_add_member_locked(admins_alias, cur_sid);
            if (users_alias) sam_alias_add_member_locked(users_alias, cur_sid);
            sam_free(cur_sid);
        }
    }
    if (guests_alias)
    {
        PSID guest_sid = sam_make_rid_sid(acct_dom->sid, DOMAIN_USER_RID_GUEST);
        if (guest_sid)
        {
            sam_alias_add_member_locked(guests_alias, guest_sid);
            sam_free(guest_sid);
        }
    }
}

void sam_store_init(void)
{
    EnterCriticalSection(&sam_cs);
    if (!sam_initialized)
    {
        sam_initialized = TRUE;
        sam_populate_defaults();
    }
    LeaveCriticalSection(&sam_cs);
}

void sam_store_cleanup(void)
{
    struct sam_domain_obj *dom, *dom_next;
    struct sam_user_obj *u, *u_next;
    struct sam_group_obj *g, *g_next;
    struct sam_alias_obj *a, *a_next;
    struct sam_handle_obj *h, *h_next;
    struct sam_notification_entry *n, *n_next;

    EnterCriticalSection(&sam_cs);
    LIST_FOR_EACH_ENTRY_SAFE(h, h_next, &sam_handles, struct sam_handle_obj, entry)
    {
        list_remove(&h->entry);
        h->magic = 0;
        sam_free(h->server_sd);
        sam_free(h);
    }
    LIST_FOR_EACH_ENTRY_SAFE(n, n_next, &sam_notifications, struct sam_notification_entry, entry)
    {
        list_remove(&n->entry);
        sam_free(n);
    }
    LIST_FOR_EACH_ENTRY_SAFE(dom, dom_next, &sam_domains, struct sam_domain_obj, entry)
    {
        list_remove(&dom->entry);
        LIST_FOR_EACH_ENTRY_SAFE(u, u_next, &dom->users, struct sam_user_obj, entry)
        {
            list_remove(&u->entry);
            sam_free_user_obj(u);
        }
        LIST_FOR_EACH_ENTRY_SAFE(g, g_next, &dom->groups, struct sam_group_obj, entry)
        {
            list_remove(&g->entry);
            sam_free_group_obj(g);
        }
        LIST_FOR_EACH_ENTRY_SAFE(a, a_next, &dom->aliases, struct sam_alias_obj, entry)
        {
            list_remove(&a->entry);
            sam_free_alias_obj(a);
        }
        sam_free(dom->name);
        sam_free(dom->oem_info);
        sam_free(dom->replica_source);
        sam_free(dom->sid);
        sam_free(dom->sd);
        sam_free(dom);
    }
    sam_initialized = FALSE;
    LeaveCriticalSection(&sam_cs);
}

void sam_store_lock(void)
{
    EnterCriticalSection(&sam_cs);
    if (!sam_initialized)
    {
        sam_initialized = TRUE;
        sam_populate_defaults();
    }
}

void sam_store_unlock(void)
{
    LeaveCriticalSection(&sam_cs);
}

struct list *sam_get_domains_list(void)
{
    return &sam_domains;
}

struct sam_handle_obj *sam_alloc_handle(enum sam_object_type type, ACCESS_MASK access,
                                        ULONG domain_id, ULONG rid)
{
    struct sam_handle_obj *h;

    h = sam_alloc(sizeof(*h));
    if (!h) return NULL;
    h->magic = SAM_HANDLE_MAGIC;
    h->type = type;
    h->access = access;
    h->domain_id = domain_id;
    h->rid = rid;
    if (type == SAM_OBJ_SERVER)
        h->server_sd = sam_create_default_sd(NULL, &h->server_sd_len);
    list_add_tail(&sam_handles, &h->entry);
    return h;
}

struct sam_handle_obj *sam_validate_handle(SAM_HANDLE handle, enum sam_object_type expected_type,
                                           NTSTATUS *status)
{
    struct sam_handle_obj *h;

    if (!handle)
    {
        if (status) *status = STATUS_INVALID_HANDLE;
        return NULL;
    }

    LIST_FOR_EACH_ENTRY(h, &sam_handles, struct sam_handle_obj, entry)
    {
        if (h == (struct sam_handle_obj *)handle && h->magic == SAM_HANDLE_MAGIC)
        {
            if (expected_type != 0 && h->type != expected_type)
            {
                if (status) *status = STATUS_OBJECT_TYPE_MISMATCH;
                return NULL;
            }
            if (status) *status = STATUS_SUCCESS;
            return h;
        }
    }

    if (status) *status = STATUS_INVALID_HANDLE;
    return NULL;
}

NTSTATUS sam_close_handle_locked(SAM_HANDLE handle)
{
    struct sam_handle_obj *h;
    NTSTATUS status;

    h = sam_validate_handle(handle, 0, &status);
    if (!h) return status;

    list_remove(&h->entry);
    h->magic = 0;
    sam_free(h->server_sd);
    sam_free(h);
    return STATUS_SUCCESS;
}

struct sam_domain_obj *sam_find_domain_by_id(ULONG domain_id)
{
    struct sam_domain_obj *dom;

    LIST_FOR_EACH_ENTRY(dom, &sam_domains, struct sam_domain_obj, entry)
    {
        if (dom->id == domain_id) return dom;
    }
    return NULL;
}

struct sam_domain_obj *sam_find_domain_by_sid(PSID sid)
{
    struct sam_domain_obj *dom;

    if (!sid || !IsValidSid(sid)) return NULL;
    LIST_FOR_EACH_ENTRY(dom, &sam_domains, struct sam_domain_obj, entry)
    {
        if (EqualSid(dom->sid, sid)) return dom;
    }
    return NULL;
}

struct sam_domain_obj *sam_find_domain_by_name(const WCHAR *name)
{
    struct sam_domain_obj *dom;

    if (!name) return NULL;
    LIST_FOR_EACH_ENTRY(dom, &sam_domains, struct sam_domain_obj, entry)
    {
        if (!_wcsicmp(dom->name, name)) return dom;
    }
    return NULL;
}

struct sam_user_obj *sam_find_user_by_rid(struct sam_domain_obj *dom, ULONG rid)
{
    struct sam_user_obj *u;

    if (!dom) return NULL;
    LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
    {
        if (u->rid == rid) return u;
    }
    return NULL;
}

struct sam_user_obj *sam_find_user_by_name(struct sam_domain_obj *dom, const WCHAR *name)
{
    struct sam_user_obj *u;

    if (!dom || !name) return NULL;
    LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
    {
        if (!_wcsicmp(u->name, name)) return u;
    }
    return NULL;
}

struct sam_group_obj *sam_find_group_by_rid(struct sam_domain_obj *dom, ULONG rid)
{
    struct sam_group_obj *g;

    if (!dom) return NULL;
    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
    {
        if (g->rid == rid) return g;
    }
    return NULL;
}

struct sam_group_obj *sam_find_group_by_name(struct sam_domain_obj *dom, const WCHAR *name)
{
    struct sam_group_obj *g;

    if (!dom || !name) return NULL;
    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
    {
        if (!_wcsicmp(g->name, name)) return g;
    }
    return NULL;
}

struct sam_alias_obj *sam_find_alias_by_rid(struct sam_domain_obj *dom, ULONG rid)
{
    struct sam_alias_obj *a;

    if (!dom) return NULL;
    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
    {
        if (a->rid == rid) return a;
    }
    return NULL;
}

struct sam_alias_obj *sam_find_alias_by_name(struct sam_domain_obj *dom, const WCHAR *name)
{
    struct sam_alias_obj *a;

    if (!dom || !name) return NULL;
    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
    {
        if (!_wcsicmp(a->name, name)) return a;
    }
    return NULL;
}

BOOLEAN sam_is_valid_account_name(const UNICODE_STRING *name)
{
    static const WCHAR illegal[] = L"\"/\\[]:|<>+=;,?*@";
    USHORT i, count;

    if (!name || !name->Buffer || !name->Length || (name->Length & 1))
        return FALSE;

    count = name->Length / sizeof(WCHAR);
    if (count > 256) return FALSE;

    for (i = 0; i < count; i++)
    {
        WCHAR ch = name->Buffer[i];
        if (ch < 0x20 || wcschr(illegal, ch))
            return FALSE;
    }
    return TRUE;
}

void sam_notify_change(ULONG info_class)
{
    struct sam_notification_entry *n;

    LIST_FOR_EACH_ENTRY(n, &sam_notifications, struct sam_notification_entry, entry)
    {
        if (n->info_class == info_class && n->event)
            SetEvent(n->event);
    }
}

NTSTATUS sam_register_notification(ULONG info_class, HANDLE event)
{
    struct sam_notification_entry *n;

    if (!event) return STATUS_INVALID_PARAMETER;

    LIST_FOR_EACH_ENTRY(n, &sam_notifications, struct sam_notification_entry, entry)
    {
        if (n->info_class == info_class && n->event == event)
            return STATUS_SUCCESS;
    }

    n = sam_alloc(sizeof(*n));
    if (!n) return STATUS_NO_MEMORY;
    n->info_class = info_class;
    n->event = event;
    list_add_tail(&sam_notifications, &n->entry);
    return STATUS_SUCCESS;
}

NTSTATUS sam_unregister_notification(ULONG info_class, HANDLE event)
{
    struct sam_notification_entry *n;

    if (!event) return STATUS_INVALID_PARAMETER;

    LIST_FOR_EACH_ENTRY(n, &sam_notifications, struct sam_notification_entry, entry)
    {
        if (n->info_class == info_class && n->event == event)
        {
            list_remove(&n->entry);
            sam_free(n);
            return STATUS_SUCCESS;
        }
    }
    return STATUS_SUCCESS;
}
