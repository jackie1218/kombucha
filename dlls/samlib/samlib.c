/*
 * Security Accounts Manager (SAM) client library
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

WINE_DEFAULT_DEBUG_CHANNEL(samlib);

static SIZE_T ustr_pack_size(const WCHAR *s)
{
    if (!s || !*s) return 0;
    return SAM_ALIGN_UP((wcslen(s) + 1) * sizeof(WCHAR), sizeof(WCHAR));
}

static void pack_ustr(BYTE **cursor, UNICODE_STRING *dst, const WCHAR *src)
{
    SIZE_T chars, bytes;

    if (!src || !*src)
    {
        dst->Length = 0;
        dst->MaximumLength = 0;
        dst->Buffer = NULL;
        return;
    }

    chars = wcslen(src);
    bytes = chars * sizeof(WCHAR);
    dst->Length = (USHORT)bytes;
    dst->MaximumLength = (USHORT)(bytes + sizeof(WCHAR));
    dst->Buffer = (WCHAR *)*cursor;
    memcpy(*cursor, src, bytes + sizeof(WCHAR));
    *cursor += SAM_ALIGN_UP(bytes + sizeof(WCHAR), sizeof(WCHAR));
}

static SIZE_T oem_pack_size(const WCHAR *s)
{
    int len;
    if (!s || !*s) return 0;
    len = WideCharToMultiByte(CP_OEMCP, 0, s, -1, NULL, 0, NULL, NULL);
    return len > 0 ? SAM_ALIGN_UP((SIZE_T)len, 4) : 0;
}

static void pack_oem_str(BYTE **cursor, STRING *dst, const WCHAR *src)
{
    int len;

    if (!src || !*src)
    {
        dst->Length = 0;
        dst->MaximumLength = 0;
        dst->Buffer = NULL;
        return;
    }

    len = WideCharToMultiByte(CP_OEMCP, 0, src, -1, (char *)*cursor, 1024, NULL, NULL);
    if (len <= 0)
    {
        dst->Length = 0;
        dst->MaximumLength = 0;
        dst->Buffer = NULL;
        return;
    }
    dst->Length = (USHORT)(len - 1);
    dst->MaximumLength = (USHORT)len;
    dst->Buffer = (char *)*cursor;
    *cursor += SAM_ALIGN_UP((SIZE_T)len, 4);
}

static NTSTATUS replace_wstr_from_ustr(WCHAR **dst, const UNICODE_STRING *src)
{
    WCHAR *copy = sam_strdup_ustr(src);
    if (!copy) return STATUS_NO_MEMORY;
    sam_free(*dst);
    *dst = copy;
    return STATUS_SUCCESS;
}

static BOOL is_local_server_name(const UNICODE_STRING *server_name)
{
    WCHAR comp_name[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD len = ARRAY_SIZE(comp_name);
    const WCHAR *p;
    USHORT chars;

    if (!server_name || !server_name->Buffer || !server_name->Length)
        return TRUE;

    p = server_name->Buffer;
    chars = server_name->Length / sizeof(WCHAR);
    while (chars >= 2 && p[0] == '\\' && p[1] == '\\')
    {
        p += 2;
        chars -= 2;
    }
    if (!chars) return TRUE;

    if ((chars == 1 && p[0] == '.') ||
        (chars == 9 && !_wcsnicmp(p, L"localhost", 9)) ||
        (chars == 9 && !_wcsnicmp(p, L"127.0.0.1", 9)))
        return TRUE;

    if (GetComputerNameW(comp_name, &len) && len == chars && !_wcsnicmp(p, comp_name, chars))
        return TRUE;

    return FALSE;
}

static BOOL check_password_complexity(const WCHAR *pwd, USHORT len, const WCHAR *username)
{
    BOOL has_upper = FALSE, has_lower = FALSE, has_digit = FALSE, has_punct = FALSE;
    int categories = 0;
    USHORT i;

    if (len < 6) return FALSE;
    for (i = 0; i < len; i++)
    {
        WCHAR c = pwd[i];
        if (c >= 'A' && c <= 'Z') has_upper = TRUE;
        else if (c >= 'a' && c <= 'z') has_lower = TRUE;
        else if (c >= '0' && c <= '9') has_digit = TRUE;
        else has_punct = TRUE;
    }
    categories = (has_upper ? 1 : 0) + (has_lower ? 1 : 0) + (has_digit ? 1 : 0) + (has_punct ? 1 : 0);
    if (categories < 3) return FALSE;

    if (username && wcslen(username) >= 3)
    {
        WCHAR *tmp = sam_alloc((len + 1) * sizeof(WCHAR));
        if (tmp)
        {
            BOOL match = FALSE;
            USHORT ulen = (USHORT)wcslen(username);
            memcpy(tmp, pwd, len * sizeof(WCHAR));
            tmp[len] = 0;
            if (len >= ulen)
            {
                for (i = 0; i <= len - ulen; i++)
                {
                    if (!_wcsnicmp(tmp + i, username, ulen))
                    {
                        match = TRUE;
                        break;
                    }
                }
            }
            sam_free(tmp);
            if (match) return FALSE;
        }
    }
    return TRUE;
}

static NTSTATUS validate_password_against_domain(struct sam_domain_obj *dom, const WCHAR *username,
                                                 const UNICODE_STRING *password)
{
    USHORT len = password ? (password->Length / sizeof(WCHAR)) : 0;

    if (dom->min_password_length && len < dom->min_password_length)
        return STATUS_PASSWORD_RESTRICTION;
    if ((dom->password_properties & DOMAIN_PASSWORD_COMPLEX) &&
        (!password || !password->Buffer || !check_password_complexity(password->Buffer, len, username)))
        return STATUS_PASSWORD_RESTRICTION;
    return STATUS_SUCCESS;
}

/* ==================== Core Connection & Handle APIs ==================== */

NTSTATUS WINAPI SamConnect(PUNICODE_STRING server_name, PSAM_HANDLE server_handle,
                           ACCESS_MASK desired_access, POBJECT_ATTRIBUTES object_attributes)
{
    struct sam_handle_obj *h;

    TRACE("(%s, %p, %#lx, %p)\n", debugstr_us(server_name), server_handle, desired_access, object_attributes);

    if (!server_handle)
        return STATUS_INVALID_PARAMETER;
    *server_handle = NULL;

    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    sam_store_lock();
    h = sam_alloc_handle(SAM_OBJ_SERVER, desired_access ? desired_access : SAM_SERVER_ALL_ACCESS, 0, 0);
    sam_store_unlock();

    if (!h) return STATUS_NO_MEMORY;
    *server_handle = h;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamConnectWithCreds(PUNICODE_STRING server_name, PSAM_HANDLE server_handle,
                                    ACCESS_MASK desired_access, POBJECT_ATTRIBUTES object_attributes,
                                    PVOID auth_identity, PWSTR server_princ_name, PULONG auth_level)
{
    TRACE("(%s, %p, %#lx, %p, %p, %s, %p)\n", debugstr_us(server_name), server_handle,
          desired_access, object_attributes, auth_identity, debugstr_w(server_princ_name), auth_level);

    return SamConnect(server_name, server_handle, desired_access, object_attributes);
}

NTSTATUS WINAPI SamCloseHandle(SAM_HANDLE sam_handle)
{
    NTSTATUS status;

    TRACE("(%p)\n", sam_handle);

    sam_store_lock();
    status = sam_close_handle_locked(sam_handle);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamFreeMemory(PVOID buffer)
{
    TRACE("(%p)\n", buffer);

    sam_free(buffer);
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamShutdownSamServer(SAM_HANDLE server_handle)
{
    NTSTATUS status;

    TRACE("(%p)\n", server_handle);

    sam_store_lock();
    sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamGetCompatibilityMode(SAM_HANDLE object_handle, PULONG mode)
{
    NTSTATUS status;

    TRACE("(%p, %p)\n", object_handle, mode);

    if (!mode) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    sam_validate_handle(object_handle, 0, &status);
    sam_store_unlock();

    if (status == STATUS_SUCCESS)
        *mode = SAM_SID_COMPATIBILITY_ALL;
    return status;
}

/* ==================== Domain APIs ==================== */

NTSTATUS WINAPI SamEnumerateDomainsInSamServer(SAM_HANDLE server_handle,
                                               PSAM_ENUMERATION_HANDLE enum_ctx,
                                               PVOID *buffer, ULONG preferred_max_len,
                                               PULONG count_returned)
{
    struct sam_domain_obj *dom;
    struct list *domains;
    ULONG total = 0, start, count = 0, idx = 0;
    SIZE_T size = 0;
    SAM_RID_ENUMERATION *out;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %p, %lu, %p)\n", server_handle, enum_ctx, buffer, preferred_max_len, count_returned);

    if (!enum_ctx || !buffer || !count_returned)
        return STATUS_INVALID_PARAMETER;

    *buffer = NULL;
    *count_returned = 0;

    sam_store_lock();
    if (!sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status))
    {
        sam_store_unlock();
        return status;
    }

    domains = sam_get_domains_list();
    LIST_FOR_EACH_ENTRY(dom, domains, struct sam_domain_obj, entry)
        total++;

    start = *enum_ctx;
    if (start >= total)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    count = total - start;
    size = count * sizeof(SAM_RID_ENUMERATION);
    LIST_FOR_EACH_ENTRY(dom, domains, struct sam_domain_obj, entry)
    {
        if (idx++ < start) continue;
        size += ustr_pack_size(dom->name);
    }

    out = sam_alloc(size);
    if (!out)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    cursor = (BYTE *)(out + count);
    idx = 0;
    count = 0;
    LIST_FOR_EACH_ENTRY(dom, domains, struct sam_domain_obj, entry)
    {
        if (idx++ < start) continue;
        out[count].RelativeId = 0;
        pack_ustr(&cursor, &out[count].Name, dom->name);
        count++;
    }

    *enum_ctx = total;
    *buffer = out;
    *count_returned = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamLookupDomainInSamServer(SAM_HANDLE server_handle, PUNICODE_STRING name,
                                           PSID *domain_id)
{
    struct sam_domain_obj *dom;
    WCHAR *name_w;
    NTSTATUS status;

    TRACE("(%p, %s, %p)\n", server_handle, debugstr_us(name), domain_id);

    if (!name || !domain_id)
        return STATUS_INVALID_PARAMETER;
    *domain_id = NULL;

    name_w = sam_strdup_ustr(name);
    if (!name_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    if (!sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status))
    {
        sam_store_unlock();
        sam_free(name_w);
        return status;
    }

    dom = sam_find_domain_by_name(name_w);
    if (!dom)
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_NO_SUCH_DOMAIN;
    }

    *domain_id = sam_dup_sid(dom->sid);
    sam_store_unlock();
    sam_free(name_w);
    return *domain_id ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

NTSTATUS WINAPI SamOpenDomain(SAM_HANDLE server_handle, ACCESS_MASK desired_access,
                              PSID domain_id, PSAM_HANDLE domain_handle)
{
    struct sam_domain_obj *dom;
    struct sam_handle_obj *h;
    NTSTATUS status;

    TRACE("(%p, %#lx, %p, %p)\n", server_handle, desired_access, domain_id, domain_handle);

    if (!domain_handle || !domain_id || !IsValidSid(domain_id))
        return STATUS_INVALID_PARAMETER;
    *domain_handle = NULL;

    sam_store_lock();
    if (!sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status))
    {
        sam_store_unlock();
        return status;
    }

    dom = sam_find_domain_by_sid(domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    h = sam_alloc_handle(SAM_OBJ_DOMAIN, desired_access ? desired_access : DOMAIN_ALL_ACCESS, dom->id, 0);
    sam_store_unlock();

    if (!h) return STATUS_NO_MEMORY;
    *domain_handle = h;
    return STATUS_SUCCESS;
}

static ULONG count_list_entries(const struct list *head)
{
    ULONG n = 0;
    const struct list *cur;
    LIST_FOR_EACH(cur, head) n++;
    return n;
}

NTSTATUS WINAPI SamQueryInformationDomain(SAM_HANDLE domain_handle,
                                          DOMAIN_INFORMATION_CLASS info_class,
                                          PVOID *buffer)
{
    struct sam_handle_obj *h;
    struct sam_domain_obj *dom;
    NTSTATUS status;
    BYTE *out = NULL, *cursor;
    SIZE_T size;

    TRACE("(%p, %u, %p)\n", domain_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;

    sam_store_lock();
    h = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!h)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(h->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    switch (info_class)
    {
    case DomainPasswordInformation:
    {
        DOMAIN_PASSWORD_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->MinPasswordLength = dom->min_password_length;
        p->PasswordHistoryLength = dom->password_history_length;
        p->PasswordProperties = dom->password_properties;
        p->MaxPasswordAge = dom->max_password_age;
        p->MinPasswordAge = dom->min_password_age;
        out = (BYTE *)p;
        break;
    }
    case DomainGeneralInformation:
    {
        DOMAIN_GENERAL_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(dom->oem_info) + ustr_pack_size(dom->name) +
               ustr_pack_size(dom->replica_source);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        p->ForceLogoff = dom->force_logoff;
        pack_ustr(&cursor, &p->OemInformation, dom->oem_info);
        pack_ustr(&cursor, &p->DomainName, dom->name);
        pack_ustr(&cursor, &p->ReplicaSourceNodeName, dom->replica_source);
        p->DomainModifiedCount = dom->modified_count;
        p->DomainServerState = dom->server_state;
        p->DomainServerRole = dom->server_role;
        p->UasCompatibilityRequired = dom->uas_compat;
        p->UserCount = count_list_entries(&dom->users);
        p->GroupCount = count_list_entries(&dom->groups);
        p->AliasCount = count_list_entries(&dom->aliases);
        out = (BYTE *)p;
        break;
    }
    case DomainGeneralInformation2:
    {
        DOMAIN_GENERAL_INFORMATION2 *p;
        size = sizeof(*p) + ustr_pack_size(dom->oem_info) + ustr_pack_size(dom->name) +
               ustr_pack_size(dom->replica_source);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        p->I1.ForceLogoff = dom->force_logoff;
        pack_ustr(&cursor, &p->I1.OemInformation, dom->oem_info);
        pack_ustr(&cursor, &p->I1.DomainName, dom->name);
        pack_ustr(&cursor, &p->I1.ReplicaSourceNodeName, dom->replica_source);
        p->I1.DomainModifiedCount = dom->modified_count;
        p->I1.DomainServerState = dom->server_state;
        p->I1.DomainServerRole = dom->server_role;
        p->I1.UasCompatibilityRequired = dom->uas_compat;
        p->I1.UserCount = count_list_entries(&dom->users);
        p->I1.GroupCount = count_list_entries(&dom->groups);
        p->I1.AliasCount = count_list_entries(&dom->aliases);
        p->LockoutDuration = dom->lockout_duration;
        p->LockoutObservationWindow = dom->lockout_window;
        p->LockoutThreshold = dom->lockout_threshold;
        out = (BYTE *)p;
        break;
    }
    case DomainLogoffInformation:
    {
        DOMAIN_LOGOFF_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->ForceLogoff = dom->force_logoff;
        out = (BYTE *)p;
        break;
    }
    case DomainOemInformation:
    {
        DOMAIN_OEM_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(dom->oem_info);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->OemInformation, dom->oem_info);
        out = (BYTE *)p;
        break;
    }
    case DomainNameInformation:
    {
        DOMAIN_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(dom->name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->DomainName, dom->name);
        out = (BYTE *)p;
        break;
    }
    case DomainReplicationInformation:
    {
        DOMAIN_REPLICATION_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(dom->replica_source);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->ReplicaSourceNodeName, dom->replica_source);
        out = (BYTE *)p;
        break;
    }
    case DomainServerRoleInformation:
    {
        DOMAIN_SERVER_ROLE_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->DomainServerRole = dom->server_role;
        out = (BYTE *)p;
        break;
    }
    case DomainModifiedInformation:
    {
        DOMAIN_MODIFIED_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->DomainModifiedCount = dom->modified_count;
        p->CreationTime = dom->creation_time;
        out = (BYTE *)p;
        break;
    }
    case DomainModifiedInformation2:
    {
        DOMAIN_MODIFIED_INFORMATION2 *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->DomainModifiedCount = dom->modified_count;
        p->CreationTime = dom->creation_time;
        p->ModifiedCountAtLastPromotion = dom->modified_count;
        out = (BYTE *)p;
        break;
    }
    case DomainStateInformation:
    {
        DOMAIN_STATE_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->DomainServerState = dom->server_state;
        out = (BYTE *)p;
        break;
    }
    case DomainLockoutInformation:
    {
        DOMAIN_LOCKOUT_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->LockoutDuration = dom->lockout_duration;
        p->LockoutObservationWindow = dom->lockout_window;
        p->LockoutThreshold = dom->lockout_threshold;
        out = (BYTE *)p;
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    sam_store_unlock();
    if (status == STATUS_SUCCESS)
        *buffer = out;
    return status;
}

NTSTATUS WINAPI SamSetInformationDomain(SAM_HANDLE domain_handle,
                                        DOMAIN_INFORMATION_CLASS info_class,
                                        PVOID buffer)
{
    struct sam_handle_obj *h;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %u, %p)\n", domain_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    h = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!h)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(h->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    switch (info_class)
    {
    case DomainPasswordInformation:
    {
        const DOMAIN_PASSWORD_INFORMATION *p = buffer;
        dom->min_password_length = p->MinPasswordLength;
        dom->password_history_length = p->PasswordHistoryLength;
        dom->password_properties = p->PasswordProperties;
        dom->max_password_age = p->MaxPasswordAge;
        dom->min_password_age = p->MinPasswordAge;
        break;
    }
    case DomainLogoffInformation:
        dom->force_logoff = ((const DOMAIN_LOGOFF_INFORMATION *)buffer)->ForceLogoff;
        break;
    case DomainOemInformation:
        status = replace_wstr_from_ustr(&dom->oem_info, &((const DOMAIN_OEM_INFORMATION *)buffer)->OemInformation);
        break;
    case DomainNameInformation:
        status = replace_wstr_from_ustr(&dom->name, &((const DOMAIN_NAME_INFORMATION *)buffer)->DomainName);
        break;
    case DomainReplicationInformation:
        status = replace_wstr_from_ustr(&dom->replica_source,
                                        &((const DOMAIN_REPLICATION_INFORMATION *)buffer)->ReplicaSourceNodeName);
        break;
    case DomainServerRoleInformation:
        dom->server_role = ((const DOMAIN_SERVER_ROLE_INFORMATION *)buffer)->DomainServerRole;
        break;
    case DomainStateInformation:
        dom->server_state = ((const DOMAIN_STATE_INFORMATION *)buffer)->DomainServerState;
        break;
    case DomainLockoutInformation:
    {
        const DOMAIN_LOCKOUT_INFORMATION *p = buffer;
        dom->lockout_duration = p->LockoutDuration;
        dom->lockout_window = p->LockoutObservationWindow;
        dom->lockout_threshold = p->LockoutThreshold;
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    if (status == STATUS_SUCCESS)
    {
        dom->modified_count.QuadPart++;
        sam_notify_change(info_class);
    }
    sam_store_unlock();
    return status;
}

/* ==================== User APIs ==================== */

NTSTATUS WINAPI SamCreateUser2InDomain(SAM_HANDLE domain_handle, PUNICODE_STRING account_name,
                                       ULONG account_type, ACCESS_MASK desired_access,
                                       PSAM_HANDLE user_handle, PULONG granted_access,
                                       PULONG relative_id)
{
    struct sam_handle_obj *dh, *uh;
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    struct sam_group_obj *none_grp;
    WCHAR *name_w;
    ULONG rid;
    NTSTATUS status;

    TRACE("(%p, %s, %#lx, %#lx, %p, %p, %p)\n", domain_handle, debugstr_us(account_name),
          account_type, desired_access, user_handle, granted_access, relative_id);

    if (!user_handle || !granted_access || !relative_id || !account_name)
        return STATUS_INVALID_PARAMETER;
    *user_handle = NULL;
    *granted_access = 0;
    *relative_id = 0;

    if (!sam_is_valid_account_name(account_name))
        return STATUS_INVALID_ACCOUNT_NAME;

    if (account_type == 0)
        account_type = USER_NORMAL_ACCOUNT;
    if ((account_type & ~USER_ACCOUNT_TYPE_MASK) != 0)
        return STATUS_INVALID_PARAMETER;

    name_w = sam_strdup_ustr(account_name);
    if (!name_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        sam_free(name_w);
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_NO_SUCH_DOMAIN;
    }

    if (sam_find_user_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_USER_EXISTS;
    }
    if (sam_find_group_by_name(dom, name_w) || sam_find_alias_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_ALIAS_EXISTS;
    }

    rid = dom->next_rid++;
    u = sam_create_user_obj(dom, name_w, account_type | USER_ACCOUNT_DISABLED, rid, FALSE);
    sam_free(name_w);
    if (!u)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    none_grp = sam_find_group_by_rid(dom, DOMAIN_GROUP_RID_USERS);
    if (none_grp)
        sam_group_add_member_locked(none_grp, u->rid,
                                    SE_GROUP_MANDATORY | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_ENABLED);

    uh = sam_alloc_handle(SAM_OBJ_USER, desired_access ? desired_access : USER_ALL_ACCESS, dom->id, u->rid);
    if (!uh)
    {
        list_remove(&u->entry);
        sam_free_user_obj(u);
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    *user_handle = uh;
    *granted_access = uh->access;
    *relative_id = u->rid;
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamCreateUserInDomain(SAM_HANDLE domain_handle, PUNICODE_STRING account_name,
                                      ACCESS_MASK desired_access, PSAM_HANDLE user_handle,
                                      PULONG relative_id)
{
    ULONG granted = 0;

    TRACE("(%p, %s, %#lx, %p, %p)\n", domain_handle, debugstr_us(account_name),
          desired_access, user_handle, relative_id);

    return SamCreateUser2InDomain(domain_handle, account_name, USER_NORMAL_ACCOUNT,
                                  desired_access, user_handle, &granted, relative_id);
}

NTSTATUS WINAPI SamOpenUser(SAM_HANDLE domain_handle, ACCESS_MASK desired_access,
                            ULONG user_id, PSAM_HANDLE user_handle)
{
    struct sam_handle_obj *dh, *uh;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %#lx, %lu, %p)\n", domain_handle, desired_access, user_id, user_handle);

    if (!user_handle) return STATUS_INVALID_PARAMETER;
    *user_handle = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }
    if (!sam_find_user_by_rid(dom, user_id))
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }

    uh = sam_alloc_handle(SAM_OBJ_USER, desired_access ? desired_access : USER_ALL_ACCESS, dom->id, user_id);
    sam_store_unlock();

    if (!uh) return STATUS_NO_MEMORY;
    *user_handle = uh;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamDeleteUser(SAM_HANDLE user_handle)
{
    struct sam_handle_obj *uh;
    struct sam_domain_obj *dom, *d;
    struct sam_user_obj *u;
    PSID user_sid;
    NTSTATUS status;

    TRACE("(%p)\n", user_handle);

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    if (!uh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(uh->domain_id);
    u = dom ? sam_find_user_by_rid(dom, uh->rid) : NULL;
    if (!u)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }
    if (u->builtin)
    {
        sam_store_unlock();
        return STATUS_SPECIAL_ACCOUNT;
    }

    user_sid = sam_make_rid_sid(dom->sid, u->rid);
    sam_remove_rid_from_domain_groups(dom, u->rid);
    if (user_sid)
    {
        LIST_FOR_EACH_ENTRY(d, sam_get_domains_list(), struct sam_domain_obj, entry)
            sam_remove_sid_from_domain_aliases(d, user_sid);
        sam_free(user_sid);
    }

    list_remove(&u->entry);
    sam_free_user_obj(u);
    dom->modified_count.QuadPart++;
    sam_close_handle_locked(user_handle);
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamEnumerateUsersInDomain2(SAM_HANDLE domain_handle,
                                           PSAM_ENUMERATION_HANDLE enum_ctx,
                                           ULONG user_account_control,
                                           ULONG extra_flags,
                                           PVOID *buffer, ULONG preferred_max_len,
                                           PULONG count_returned)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    ULONG matched = 0, start, count = 0, idx = 0;
    SIZE_T size;
    SAM_RID_ENUMERATION *out;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %#lx, %#lx, %p, %lu, %p)\n", domain_handle, enum_ctx, user_account_control,
          extra_flags, buffer, preferred_max_len, count_returned);

    if (!enum_ctx || !buffer || !count_returned)
        return STATUS_INVALID_PARAMETER;
    *buffer = NULL;
    *count_returned = 0;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
    {
        if (!user_account_control || (u->account_control & user_account_control))
            matched++;
    }

    start = *enum_ctx;
    if (start >= matched)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    count = matched - start;
    size = count * sizeof(SAM_RID_ENUMERATION);
    LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
    {
        if (user_account_control && !(u->account_control & user_account_control)) continue;
        if (idx++ < start) continue;
        size += ustr_pack_size(u->name);
    }

    out = sam_alloc(size);
    if (!out)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    cursor = (BYTE *)(out + count);
    idx = 0;
    count = 0;
    LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
    {
        if (user_account_control && !(u->account_control & user_account_control)) continue;
        if (idx++ < start) continue;
        out[count].RelativeId = u->rid;
        pack_ustr(&cursor, &out[count].Name, u->name);
        count++;
    }

    *enum_ctx = matched;
    *buffer = out;
    *count_returned = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamEnumerateUsersInDomain(SAM_HANDLE domain_handle,
                                          PSAM_ENUMERATION_HANDLE enum_ctx,
                                          ULONG user_account_control,
                                          PVOID *buffer, ULONG preferred_max_len,
                                          PULONG count_returned)
{
    return SamEnumerateUsersInDomain2(domain_handle, enum_ctx, user_account_control, 0,
                                      buffer, preferred_max_len, count_returned);
}

NTSTATUS WINAPI SamQueryInformationUser(SAM_HANDLE user_handle, USER_INFORMATION_CLASS info_class,
                                        PVOID *buffer)
{
    struct sam_handle_obj *uh;
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    NTSTATUS status;
    BYTE *out = NULL, *cursor;
    SIZE_T size;

    TRACE("(%p, %u, %p)\n", user_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    if (!uh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(uh->domain_id);
    u = dom ? sam_find_user_by_rid(dom, uh->rid) : NULL;
    if (!u)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }

    switch (info_class)
    {
    case UserGeneralInformation:
    {
        USER_GENERAL_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name) + ustr_pack_size(u->full_name) +
               ustr_pack_size(u->admin_comment) + ustr_pack_size(u->user_comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserName, u->name);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        p->PrimaryGroupId = u->primary_group_id;
        pack_ustr(&cursor, &p->AdminComment, u->admin_comment);
        pack_ustr(&cursor, &p->UserComment, u->user_comment);
        out = (BYTE *)p;
        break;
    }
    case UserPreferencesInformation:
    {
        USER_PREFERENCES_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->user_comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserComment, u->user_comment);
        p->CountryCode = u->country_code;
        p->CodePage = u->code_page;
        out = (BYTE *)p;
        break;
    }
    case UserLogonInformation:
    {
        USER_LOGON_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name) + ustr_pack_size(u->full_name) +
               ustr_pack_size(u->home_dir) + ustr_pack_size(u->home_dir_drive) +
               ustr_pack_size(u->script_path) + ustr_pack_size(u->profile_path) +
               ustr_pack_size(u->workstations) + sizeof(u->logon_hours);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserName, u->name);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        p->UserId = u->rid;
        p->PrimaryGroupId = u->primary_group_id;
        pack_ustr(&cursor, &p->HomeDirectory, u->home_dir);
        pack_ustr(&cursor, &p->HomeDirectoryDrive, u->home_dir_drive);
        pack_ustr(&cursor, &p->ScriptPath, u->script_path);
        pack_ustr(&cursor, &p->ProfilePath, u->profile_path);
        pack_ustr(&cursor, &p->WorkStations, u->workstations);
        p->LastLogon = u->last_logon;
        p->LastLogoff = u->last_logoff;
        p->PasswordLastSet = u->password_last_set;
        p->PasswordMustChange.QuadPart = 0x7FFFFFFFFFFFFFFFLL;
        p->LogonHours.UnitsPerWeek = u->units_per_week;
        p->LogonHours.LogonHours = cursor;
        memcpy(cursor, u->logon_hours, sizeof(u->logon_hours));
        p->BadPasswordCount = u->bad_password_count;
        p->LogonCount = u->logon_count;
        p->UserAccountControl = u->account_control;
        out = (BYTE *)p;
        break;
    }
    case UserLogonHoursInformation:
    {
        USER_LOGON_HOURS_INFORMATION *p = sam_alloc(sizeof(*p) + sizeof(u->logon_hours));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        p->LogonHours.UnitsPerWeek = u->units_per_week;
        p->LogonHours.LogonHours = cursor;
        memcpy(cursor, u->logon_hours, sizeof(u->logon_hours));
        out = (BYTE *)p;
        break;
    }
    case UserAccountInformation:
    {
        USER_ACCOUNT_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name) + ustr_pack_size(u->full_name) +
               ustr_pack_size(u->home_dir) + ustr_pack_size(u->home_dir_drive) +
               ustr_pack_size(u->script_path) + ustr_pack_size(u->profile_path) +
               ustr_pack_size(u->admin_comment) + ustr_pack_size(u->workstations) +
               sizeof(u->logon_hours);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserName, u->name);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        p->UserId = u->rid;
        p->PrimaryGroupId = u->primary_group_id;
        pack_ustr(&cursor, &p->HomeDirectory, u->home_dir);
        pack_ustr(&cursor, &p->HomeDirectoryDrive, u->home_dir_drive);
        pack_ustr(&cursor, &p->ScriptPath, u->script_path);
        pack_ustr(&cursor, &p->ProfilePath, u->profile_path);
        pack_ustr(&cursor, &p->AdminComment, u->admin_comment);
        pack_ustr(&cursor, &p->WorkStations, u->workstations);
        p->LastLogon = u->last_logon;
        p->LastLogoff = u->last_logoff;
        p->LogonHours.UnitsPerWeek = u->units_per_week;
        p->LogonHours.LogonHours = cursor;
        memcpy(cursor, u->logon_hours, sizeof(u->logon_hours));
        p->BadPasswordCount = u->bad_password_count;
        p->LogonCount = u->logon_count;
        p->PasswordLastSet = u->password_last_set;
        p->AccountExpires = u->account_expires;
        p->UserAccountControl = u->account_control;
        out = (BYTE *)p;
        break;
    }
    case UserNameInformation:
    {
        USER_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name) + ustr_pack_size(u->full_name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserName, u->name);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        out = (BYTE *)p;
        break;
    }
    case UserAccountNameInformation:
    {
        USER_ACCOUNT_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->UserName, u->name);
        out = (BYTE *)p;
        break;
    }
    case UserFullNameInformation:
    {
        USER_FULL_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->full_name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        out = (BYTE *)p;
        break;
    }
    case UserPrimaryGroupInformation:
    {
        USER_PRIMARY_GROUP_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->PrimaryGroupId = u->primary_group_id;
        out = (BYTE *)p;
        break;
    }
    case UserHomeInformation:
    {
        USER_HOME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->home_dir) + ustr_pack_size(u->home_dir_drive);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->HomeDirectory, u->home_dir);
        pack_ustr(&cursor, &p->HomeDirectoryDrive, u->home_dir_drive);
        out = (BYTE *)p;
        break;
    }
    case UserScriptInformation:
    {
        USER_SCRIPT_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->script_path);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->ScriptPath, u->script_path);
        out = (BYTE *)p;
        break;
    }
    case UserProfileInformation:
    {
        USER_PROFILE_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->profile_path);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->ProfilePath, u->profile_path);
        out = (BYTE *)p;
        break;
    }
    case UserAdminCommentInformation:
    {
        USER_ADMIN_COMMENT_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->admin_comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->AdminComment, u->admin_comment);
        out = (BYTE *)p;
        break;
    }
    case UserWorkStationsInformation:
    {
        USER_WORKSTATIONS_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->workstations);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->WorkStations, u->workstations);
        out = (BYTE *)p;
        break;
    }
    case UserControlInformation:
    {
        USER_CONTROL_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->UserAccountControl = u->account_control;
        out = (BYTE *)p;
        break;
    }
    case UserExpiresInformation:
    {
        USER_EXPIRES_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->AccountExpires = u->account_expires;
        out = (BYTE *)p;
        break;
    }
    case UserParametersInformation:
    {
        USER_PARAMETERS_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->parameters);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->Parameters, u->parameters);
        out = (BYTE *)p;
        break;
    }
    case UserAllInformation:
    {
        USER_ALL_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(u->name) + ustr_pack_size(u->full_name) +
               ustr_pack_size(u->home_dir) + ustr_pack_size(u->home_dir_drive) +
               ustr_pack_size(u->script_path) + ustr_pack_size(u->profile_path) +
               ustr_pack_size(u->admin_comment) + ustr_pack_size(u->workstations) +
               ustr_pack_size(u->user_comment) + ustr_pack_size(u->parameters) +
               sizeof(u->logon_hours) + SAM_ALIGN_UP(u->sd_len, 8);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        p->LastLogon = u->last_logon;
        p->LastLogoff = u->last_logoff;
        p->PasswordLastSet = u->password_last_set;
        p->AccountExpires = u->account_expires;
        p->PasswordMustChange.QuadPart = 0x7FFFFFFFFFFFFFFFLL;
        pack_ustr(&cursor, &p->UserName, u->name);
        pack_ustr(&cursor, &p->FullName, u->full_name);
        pack_ustr(&cursor, &p->HomeDirectory, u->home_dir);
        pack_ustr(&cursor, &p->HomeDirectoryDrive, u->home_dir_drive);
        pack_ustr(&cursor, &p->ScriptPath, u->script_path);
        pack_ustr(&cursor, &p->ProfilePath, u->profile_path);
        pack_ustr(&cursor, &p->AdminComment, u->admin_comment);
        pack_ustr(&cursor, &p->WorkStations, u->workstations);
        pack_ustr(&cursor, &p->UserComment, u->user_comment);
        pack_ustr(&cursor, &p->Parameters, u->parameters);
        p->UserId = u->rid;
        p->PrimaryGroupId = u->primary_group_id;
        p->UserAccountControl = u->account_control;
        p->WhichFields = USER_ALL_READ_GENERAL_MASK | USER_ALL_READ_LOGON_MASK |
                         USER_ALL_READ_ACCOUNT_MASK | USER_ALL_READ_PREFERENCES_MASK |
                         USER_ALL_PASSWORDEXPIRED;
        p->LogonHours.UnitsPerWeek = u->units_per_week;
        p->LogonHours.LogonHours = cursor;
        memcpy(cursor, u->logon_hours, sizeof(u->logon_hours));
        cursor += sizeof(u->logon_hours);
        if (u->sd && u->sd_len)
        {
            p->SecurityDescriptor.Length = u->sd_len;
            p->SecurityDescriptor.SecurityDescriptor = cursor;
            memcpy(cursor, u->sd, u->sd_len);
            p->WhichFields |= USER_ALL_SECURITYDESCRIPTOR;
        }
        p->BadPasswordCount = u->bad_password_count;
        p->LogonCount = u->logon_count;
        p->CountryCode = u->country_code;
        p->CodePage = u->code_page;
        p->NtPasswordPresent = (u->password && u->password[0]) ? TRUE : FALSE;
        p->PasswordExpired = u->password_expired;
        out = (BYTE *)p;
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    sam_store_unlock();
    if (status == STATUS_SUCCESS)
        *buffer = out;
    return status;
}

NTSTATUS WINAPI SamSetInformationUser(SAM_HANDLE user_handle, USER_INFORMATION_CLASS info_class,
                                      PVOID buffer)
{
    struct sam_handle_obj *uh;
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    FILETIME ft;
    NTSTATUS status;

    TRACE("(%p, %u, %p)\n", user_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    if (!uh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(uh->domain_id);
    u = dom ? sam_find_user_by_rid(dom, uh->rid) : NULL;
    if (!u)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }

    switch (info_class)
    {
    case UserPreferencesInformation:
    {
        const USER_PREFERENCES_INFORMATION *p = buffer;
        status = replace_wstr_from_ustr(&u->user_comment, &p->UserComment);
        if (status == STATUS_SUCCESS)
        {
            u->country_code = p->CountryCode;
            u->code_page = p->CodePage;
        }
        break;
    }
    case UserLogonHoursInformation:
    {
        const USER_LOGON_HOURS_INFORMATION *p = buffer;
        u->units_per_week = p->LogonHours.UnitsPerWeek ? p->LogonHours.UnitsPerWeek : 168;
        if (p->LogonHours.LogonHours)
        {
            ULONG bytes = (u->units_per_week + 7) / 8;
            if (bytes > sizeof(u->logon_hours)) bytes = sizeof(u->logon_hours);
            memcpy(u->logon_hours, p->LogonHours.LogonHours, bytes);
        }
        break;
    }
    case UserNameInformation:
    {
        const USER_NAME_INFORMATION *p = buffer;
        if (p->UserName.Length)
        {
            if (!sam_is_valid_account_name(&p->UserName))
            {
                status = STATUS_INVALID_ACCOUNT_NAME;
                break;
            }
            status = replace_wstr_from_ustr(&u->name, &p->UserName);
            if (status != STATUS_SUCCESS) break;
        }
        status = replace_wstr_from_ustr(&u->full_name, &p->FullName);
        break;
    }
    case UserAccountNameInformation:
    {
        const USER_ACCOUNT_NAME_INFORMATION *p = buffer;
        if (!sam_is_valid_account_name(&p->UserName))
        {
            status = STATUS_INVALID_ACCOUNT_NAME;
            break;
        }
        status = replace_wstr_from_ustr(&u->name, &p->UserName);
        break;
    }
    case UserFullNameInformation:
        status = replace_wstr_from_ustr(&u->full_name, &((const USER_FULL_NAME_INFORMATION *)buffer)->FullName);
        break;
    case UserPrimaryGroupInformation:
        u->primary_group_id = ((const USER_PRIMARY_GROUP_INFORMATION *)buffer)->PrimaryGroupId;
        break;
    case UserHomeInformation:
    {
        const USER_HOME_INFORMATION *p = buffer;
        status = replace_wstr_from_ustr(&u->home_dir, &p->HomeDirectory);
        if (status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->home_dir_drive, &p->HomeDirectoryDrive);
        break;
    }
    case UserScriptInformation:
        status = replace_wstr_from_ustr(&u->script_path, &((const USER_SCRIPT_INFORMATION *)buffer)->ScriptPath);
        break;
    case UserProfileInformation:
        status = replace_wstr_from_ustr(&u->profile_path, &((const USER_PROFILE_INFORMATION *)buffer)->ProfilePath);
        break;
    case UserAdminCommentInformation:
        status = replace_wstr_from_ustr(&u->admin_comment, &((const USER_ADMIN_COMMENT_INFORMATION *)buffer)->AdminComment);
        break;
    case UserWorkStationsInformation:
        status = replace_wstr_from_ustr(&u->workstations, &((const USER_WORKSTATIONS_INFORMATION *)buffer)->WorkStations);
        break;
    case UserSetPasswordInformation:
    {
        const USER_SET_PASSWORD_INFORMATION *p = buffer;
        status = validate_password_against_domain(dom, u->name, &p->Password);
        if (status == STATUS_SUCCESS)
        {
            status = replace_wstr_from_ustr(&u->password, &p->Password);
            if (status == STATUS_SUCCESS)
            {
                u->password_expired = p->PasswordExpired;
                GetSystemTimeAsFileTime(&ft);
                u->password_last_set.LowPart = ft.dwLowDateTime;
                u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
            }
        }
        break;
    }
    case UserControlInformation:
        u->account_control = ((const USER_CONTROL_INFORMATION *)buffer)->UserAccountControl;
        break;
    case UserExpiresInformation:
        u->account_expires = ((const USER_EXPIRES_INFORMATION *)buffer)->AccountExpires;
        break;
    case UserParametersInformation:
        status = replace_wstr_from_ustr(&u->parameters, &((const USER_PARAMETERS_INFORMATION *)buffer)->Parameters);
        break;
    case UserAllInformation:
    {
        const USER_ALL_INFORMATION *p = buffer;
        ULONG f = p->WhichFields;
        if ((f & USER_ALL_USERNAME) && status == STATUS_SUCCESS)
        {
            if (!sam_is_valid_account_name(&p->UserName))
                status = STATUS_INVALID_ACCOUNT_NAME;
            else
                status = replace_wstr_from_ustr(&u->name, &p->UserName);
        }
        if ((f & USER_ALL_FULLNAME) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->full_name, &p->FullName);
        if ((f & USER_ALL_PRIMARYGROUPID) && status == STATUS_SUCCESS)
            u->primary_group_id = p->PrimaryGroupId;
        if ((f & USER_ALL_ADMINCOMMENT) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->admin_comment, &p->AdminComment);
        if ((f & USER_ALL_USERCOMMENT) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->user_comment, &p->UserComment);
        if ((f & USER_ALL_HOMEDIRECTORY) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->home_dir, &p->HomeDirectory);
        if ((f & USER_ALL_HOMEDIRECTORYDRIVE) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->home_dir_drive, &p->HomeDirectoryDrive);
        if ((f & USER_ALL_SCRIPTPATH) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->script_path, &p->ScriptPath);
        if ((f & USER_ALL_PROFILEPATH) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->profile_path, &p->ProfilePath);
        if ((f & USER_ALL_WORKSTATIONS) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->workstations, &p->WorkStations);
        if ((f & USER_ALL_PARAMETERS) && status == STATUS_SUCCESS)
            status = replace_wstr_from_ustr(&u->parameters, &p->Parameters);
        if ((f & USER_ALL_ACCOUNTEXPIRES) && status == STATUS_SUCCESS)
            u->account_expires = p->AccountExpires;
        if ((f & USER_ALL_USERACCOUNTCONTROL) && status == STATUS_SUCCESS)
            u->account_control = p->UserAccountControl;
        if ((f & USER_ALL_COUNTRYCODE) && status == STATUS_SUCCESS)
            u->country_code = p->CountryCode;
        if ((f & USER_ALL_CODEPAGE) && status == STATUS_SUCCESS)
            u->code_page = p->CodePage;
        if ((f & USER_ALL_PASSWORDEXPIRED) && status == STATUS_SUCCESS)
            u->password_expired = p->PasswordExpired;
        if ((f & USER_ALL_NTPASSWORDPRESENT) && p->NtPasswordPresent && status == STATUS_SUCCESS)
        {
            status = replace_wstr_from_ustr(&u->password, &p->NtPassword);
            if (status == STATUS_SUCCESS)
            {
                GetSystemTimeAsFileTime(&ft);
                u->password_last_set.LowPart = ft.dwLowDateTime;
                u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
            }
        }
        if ((f & USER_ALL_LOGONHOURS) && status == STATUS_SUCCESS)
        {
            u->units_per_week = p->LogonHours.UnitsPerWeek ? p->LogonHours.UnitsPerWeek : 168;
            if (p->LogonHours.LogonHours)
            {
                ULONG bytes = (u->units_per_week + 7) / 8;
                if (bytes > sizeof(u->logon_hours)) bytes = sizeof(u->logon_hours);
                memcpy(u->logon_hours, p->LogonHours.LogonHours, bytes);
            }
        }
        break;
    }
    case UserInternal1Information:
    case UserInternal4Information:
    case UserInternal5Information:
    case UserInternal4InformationNew:
    case UserInternal5InformationNew:
        /* Accept internal password hash updates cleanly */
        GetSystemTimeAsFileTime(&ft);
        u->password_last_set.LowPart = ft.dwLowDateTime;
        u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
        break;
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    if (status == STATUS_SUCCESS)
    {
        dom->modified_count.QuadPart++;
        sam_notify_change(info_class);
    }
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamGetGroupsForUser(SAM_HANDLE user_handle, PGROUP_MEMBERSHIP *groups,
                                    PULONG membership_count)
{
    struct sam_handle_obj *uh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    struct sam_group_member *m;
    ULONG count = 0;
    GROUP_MEMBERSHIP *out = NULL;
    NTSTATUS status;

    TRACE("(%p, %p, %p)\n", user_handle, groups, membership_count);

    if (!groups || !membership_count) return STATUS_INVALID_PARAMETER;
    *groups = NULL;
    *membership_count = 0;

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    if (!uh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(uh->domain_id);
    if (!dom || !sam_find_user_by_rid(dom, uh->rid))
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }

    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
    {
        LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_group_member, entry)
        {
            if (m->rid == uh->rid) count++;
        }
    }

    if (count)
    {
        ULONG i = 0;
        out = sam_alloc(count * sizeof(*out));
        if (!out)
        {
            sam_store_unlock();
            return STATUS_NO_MEMORY;
        }
        LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
        {
            LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_group_member, entry)
            {
                if (m->rid == uh->rid)
                {
                    out[i].RelativeId = g->rid;
                    out[i].Attributes = m->attributes;
                    i++;
                }
            }
        }
    }

    *groups = out;
    *membership_count = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

/* ==================== Group APIs ==================== */

NTSTATUS WINAPI SamCreateGroupInDomain(SAM_HANDLE domain_handle, PUNICODE_STRING name,
                                       ACCESS_MASK desired_access, PSAM_HANDLE group_handle,
                                       PULONG relative_id)
{
    struct sam_handle_obj *dh, *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    WCHAR *name_w;
    ULONG rid;
    NTSTATUS status;

    TRACE("(%p, %s, %#lx, %p, %p)\n", domain_handle, debugstr_us(name), desired_access,
          group_handle, relative_id);

    if (!name || !group_handle || !relative_id) return STATUS_INVALID_PARAMETER;
    *group_handle = NULL;
    *relative_id = 0;

    if (!sam_is_valid_account_name(name))
        return STATUS_INVALID_ACCOUNT_NAME;

    name_w = sam_strdup_ustr(name);
    if (!name_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        sam_free(name_w);
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_NO_SUCH_DOMAIN;
    }
    if (sam_find_group_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_GROUP_EXISTS;
    }
    if (sam_find_user_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_USER_EXISTS;
    }

    rid = dom->next_rid++;
    g = sam_create_group_obj(dom, name_w, L"", rid, FALSE);
    sam_free(name_w);
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    gh = sam_alloc_handle(SAM_OBJ_GROUP, desired_access ? desired_access : GROUP_ALL_ACCESS, dom->id, g->rid);
    if (!gh)
    {
        list_remove(&g->entry);
        sam_free_group_obj(g);
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    *group_handle = gh;
    *relative_id = g->rid;
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamOpenGroup(SAM_HANDLE domain_handle, ACCESS_MASK desired_access,
                             ULONG group_id, PSAM_HANDLE group_handle)
{
    struct sam_handle_obj *dh, *gh;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %#lx, %lu, %p)\n", domain_handle, desired_access, group_id, group_handle);

    if (!group_handle) return STATUS_INVALID_PARAMETER;
    *group_handle = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom || !sam_find_group_by_rid(dom, group_id))
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    gh = sam_alloc_handle(SAM_OBJ_GROUP, desired_access ? desired_access : GROUP_ALL_ACCESS, dom->id, group_id);
    sam_store_unlock();

    if (!gh) return STATUS_NO_MEMORY;
    *group_handle = gh;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamDeleteGroup(SAM_HANDLE group_handle)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom, *d;
    struct sam_group_obj *g;
    PSID grp_sid;
    NTSTATUS status;

    TRACE("(%p)\n", group_handle);

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }
    if (g->builtin)
    {
        sam_store_unlock();
        return STATUS_SPECIAL_ACCOUNT;
    }

    grp_sid = sam_make_rid_sid(dom->sid, g->rid);
    if (grp_sid)
    {
        LIST_FOR_EACH_ENTRY(d, sam_get_domains_list(), struct sam_domain_obj, entry)
            sam_remove_sid_from_domain_aliases(d, grp_sid);
        sam_free(grp_sid);
    }

    list_remove(&g->entry);
    sam_free_group_obj(g);
    dom->modified_count.QuadPart++;
    sam_close_handle_locked(group_handle);
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamEnumerateGroupsInDomain(SAM_HANDLE domain_handle,
                                           PSAM_ENUMERATION_HANDLE enum_ctx,
                                           PVOID *buffer, ULONG preferred_max_len,
                                           PULONG count_returned)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    ULONG total = 0, start, count = 0, idx = 0;
    SIZE_T size;
    SAM_RID_ENUMERATION *out;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %p, %lu, %p)\n", domain_handle, enum_ctx, buffer, preferred_max_len, count_returned);

    if (!enum_ctx || !buffer || !count_returned) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;
    *count_returned = 0;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    total = count_list_entries(&dom->groups);
    start = *enum_ctx;
    if (start >= total)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    count = total - start;
    size = count * sizeof(SAM_RID_ENUMERATION);
    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
    {
        if (idx++ < start) continue;
        size += ustr_pack_size(g->name);
    }

    out = sam_alloc(size);
    if (!out)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    cursor = (BYTE *)(out + count);
    idx = 0;
    count = 0;
    LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
    {
        if (idx++ < start) continue;
        out[count].RelativeId = g->rid;
        pack_ustr(&cursor, &out[count].Name, g->name);
        count++;
    }

    *enum_ctx = total;
    *buffer = out;
    *count_returned = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamQueryInformationGroup(SAM_HANDLE group_handle,
                                         GROUP_INFORMATION_CLASS info_class,
                                         PVOID *buffer)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    NTSTATUS status;
    BYTE *out = NULL, *cursor;
    SIZE_T size;

    TRACE("(%p, %u, %p)\n", group_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    switch (info_class)
    {
    case GroupGeneralInformation:
    case GroupReplicationInformation:
    {
        GROUP_GENERAL_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(g->name) + ustr_pack_size(g->comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->Name, g->name);
        p->Attributes = g->attributes;
        p->MemberCount = count_list_entries(&g->members);
        pack_ustr(&cursor, &p->AdminComment, g->comment);
        out = (BYTE *)p;
        break;
    }
    case GroupNameInformation:
    {
        GROUP_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(g->name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->Name, g->name);
        out = (BYTE *)p;
        break;
    }
    case GroupAttributeInformation:
    {
        GROUP_ATTRIBUTE_INFORMATION *p = sam_alloc(sizeof(*p));
        if (!p) { status = STATUS_NO_MEMORY; break; }
        p->Attributes = g->attributes;
        out = (BYTE *)p;
        break;
    }
    case GroupAdminCommentInformation:
    {
        GROUP_ADM_COMMENT_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(g->comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->AdminComment, g->comment);
        out = (BYTE *)p;
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    sam_store_unlock();
    if (status == STATUS_SUCCESS)
        *buffer = out;
    return status;
}

NTSTATUS WINAPI SamSetInformationGroup(SAM_HANDLE group_handle,
                                       GROUP_INFORMATION_CLASS info_class,
                                       PVOID buffer)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    NTSTATUS status;

    TRACE("(%p, %u, %p)\n", group_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    switch (info_class)
    {
    case GroupGeneralInformation:
    case GroupReplicationInformation:
    {
        const GROUP_GENERAL_INFORMATION *p = buffer;
        if (p->Name.Length)
        {
            if (!sam_is_valid_account_name(&p->Name))
            {
                status = STATUS_INVALID_ACCOUNT_NAME;
                break;
            }
            status = replace_wstr_from_ustr(&g->name, &p->Name);
            if (status != STATUS_SUCCESS) break;
        }
        g->attributes = p->Attributes;
        status = replace_wstr_from_ustr(&g->comment, &p->AdminComment);
        break;
    }
    case GroupNameInformation:
    {
        const GROUP_NAME_INFORMATION *p = buffer;
        if (!sam_is_valid_account_name(&p->Name))
        {
            status = STATUS_INVALID_ACCOUNT_NAME;
            break;
        }
        status = replace_wstr_from_ustr(&g->name, &p->Name);
        break;
    }
    case GroupAttributeInformation:
        g->attributes = ((const GROUP_ATTRIBUTE_INFORMATION *)buffer)->Attributes;
        break;
    case GroupAdminCommentInformation:
        status = replace_wstr_from_ustr(&g->comment, &((const GROUP_ADM_COMMENT_INFORMATION *)buffer)->AdminComment);
        break;
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    if (status == STATUS_SUCCESS)
    {
        dom->modified_count.QuadPart++;
        sam_notify_change(info_class);
    }
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamAddMemberToGroup(SAM_HANDLE group_handle, ULONG member_id, ULONG attributes)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    NTSTATUS status;

    TRACE("(%p, %lu, %#lx)\n", group_handle, member_id, attributes);

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }
    if (!sam_find_user_by_rid(dom, member_id))
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_USER;
    }

    status = sam_group_add_member_locked(g, member_id, attributes);
    if (status == STATUS_SUCCESS)
        dom->modified_count.QuadPart++;
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamRemoveMemberFromGroup(SAM_HANDLE group_handle, ULONG member_id)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    NTSTATUS status;

    TRACE("(%p, %lu)\n", group_handle, member_id);

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    status = sam_group_remove_member_locked(g, member_id);
    if (status == STATUS_SUCCESS)
        dom->modified_count.QuadPart++;
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamGetMembersInGroup(SAM_HANDLE group_handle, PULONG *member_ids,
                                     PULONG *attributes, PULONG member_count)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    struct sam_group_member *m;
    ULONG count, i = 0;
    ULONG *ids = NULL, *attrs = NULL;
    NTSTATUS status;

    TRACE("(%p, %p, %p, %p)\n", group_handle, member_ids, attributes, member_count);

    if (!member_ids || !attributes || !member_count) return STATUS_INVALID_PARAMETER;
    *member_ids = NULL;
    *attributes = NULL;
    *member_count = 0;

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    count = count_list_entries(&g->members);
    if (count)
    {
        ids = sam_alloc(count * sizeof(ULONG));
        attrs = sam_alloc(count * sizeof(ULONG));
        if (!ids || !attrs)
        {
            sam_free(ids);
            sam_free(attrs);
            sam_store_unlock();
            return STATUS_NO_MEMORY;
        }
        LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_group_member, entry)
        {
            ids[i] = m->rid;
            attrs[i] = m->attributes;
            i++;
        }
    }

    *member_ids = ids;
    *attributes = attrs;
    *member_count = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamSetMemberAttributesOfGroup(SAM_HANDLE group_handle, ULONG member_id,
                                              ULONG attributes)
{
    struct sam_handle_obj *gh;
    struct sam_domain_obj *dom;
    struct sam_group_obj *g;
    struct sam_group_member *m;
    NTSTATUS status;

    TRACE("(%p, %lu, %#lx)\n", group_handle, member_id, attributes);

    sam_store_lock();
    gh = sam_validate_handle(group_handle, SAM_OBJ_GROUP, &status);
    if (!gh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(gh->domain_id);
    g = dom ? sam_find_group_by_rid(dom, gh->rid) : NULL;
    if (!g)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_GROUP;
    }

    LIST_FOR_EACH_ENTRY(m, &g->members, struct sam_group_member, entry)
    {
        if (m->rid == member_id)
        {
            m->attributes = attributes;
            dom->modified_count.QuadPart++;
            sam_store_unlock();
            return STATUS_SUCCESS;
        }
    }

    sam_store_unlock();
    return STATUS_MEMBER_NOT_IN_GROUP;
}

/* ==================== Alias APIs ==================== */

NTSTATUS WINAPI SamCreateAliasInDomain(SAM_HANDLE domain_handle, PUNICODE_STRING account_name,
                                       ACCESS_MASK desired_access, PSAM_HANDLE alias_handle,
                                       PULONG relative_id)
{
    struct sam_handle_obj *dh, *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    WCHAR *name_w;
    ULONG rid;
    NTSTATUS status;

    TRACE("(%p, %s, %#lx, %p, %p)\n", domain_handle, debugstr_us(account_name),
          desired_access, alias_handle, relative_id);

    if (!account_name || !alias_handle || !relative_id) return STATUS_INVALID_PARAMETER;
    *alias_handle = NULL;
    *relative_id = 0;

    if (!sam_is_valid_account_name(account_name))
        return STATUS_INVALID_ACCOUNT_NAME;

    name_w = sam_strdup_ustr(account_name);
    if (!name_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        sam_free(name_w);
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_NO_SUCH_DOMAIN;
    }
    if (sam_find_alias_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_ALIAS_EXISTS;
    }
    if (sam_find_user_by_name(dom, name_w))
    {
        sam_store_unlock();
        sam_free(name_w);
        return STATUS_USER_EXISTS;
    }

    rid = dom->next_rid++;
    a = sam_create_alias_obj(dom, name_w, L"", rid, FALSE);
    sam_free(name_w);
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    ah = sam_alloc_handle(SAM_OBJ_ALIAS, desired_access ? desired_access : ALIAS_ALL_ACCESS, dom->id, a->rid);
    if (!ah)
    {
        list_remove(&a->entry);
        sam_free_alias_obj(a);
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    *alias_handle = ah;
    *relative_id = a->rid;
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamOpenAlias(SAM_HANDLE domain_handle, ACCESS_MASK desired_access,
                             ULONG alias_id, PSAM_HANDLE alias_handle)
{
    struct sam_handle_obj *dh, *ah;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %#lx, %lu, %p)\n", domain_handle, desired_access, alias_id, alias_handle);

    if (!alias_handle) return STATUS_INVALID_PARAMETER;
    *alias_handle = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom || !sam_find_alias_by_rid(dom, alias_id))
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    ah = sam_alloc_handle(SAM_OBJ_ALIAS, desired_access ? desired_access : ALIAS_ALL_ACCESS, dom->id, alias_id);
    sam_store_unlock();

    if (!ah) return STATUS_NO_MEMORY;
    *alias_handle = ah;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamDeleteAlias(SAM_HANDLE alias_handle)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    NTSTATUS status;

    TRACE("(%p)\n", alias_handle);

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }
    if (a->builtin)
    {
        sam_store_unlock();
        return STATUS_SPECIAL_ACCOUNT;
    }

    list_remove(&a->entry);
    sam_free_alias_obj(a);
    dom->modified_count.QuadPart++;
    sam_close_handle_locked(alias_handle);
    sam_notify_change(0);
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamEnumerateAliasesInDomain(SAM_HANDLE domain_handle,
                                            PSAM_ENUMERATION_HANDLE enum_ctx,
                                            PVOID *buffer, ULONG preferred_max_len,
                                            PULONG count_returned)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    ULONG total = 0, start, count = 0, idx = 0;
    SIZE_T size;
    SAM_RID_ENUMERATION *out;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %p, %lu, %p)\n", domain_handle, enum_ctx, buffer, preferred_max_len, count_returned);

    if (!enum_ctx || !buffer || !count_returned) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;
    *count_returned = 0;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    total = count_list_entries(&dom->aliases);
    start = *enum_ctx;
    if (start >= total)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    count = total - start;
    size = count * sizeof(SAM_RID_ENUMERATION);
    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
    {
        if (idx++ < start) continue;
        size += ustr_pack_size(a->name);
    }

    out = sam_alloc(size);
    if (!out)
    {
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    cursor = (BYTE *)(out + count);
    idx = 0;
    count = 0;
    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
    {
        if (idx++ < start) continue;
        out[count].RelativeId = a->rid;
        pack_ustr(&cursor, &out[count].Name, a->name);
        count++;
    }

    *enum_ctx = total;
    *buffer = out;
    *count_returned = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamQueryInformationAlias(SAM_HANDLE alias_handle,
                                         ALIAS_INFORMATION_CLASS info_class,
                                         PVOID *buffer)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    NTSTATUS status;
    BYTE *out = NULL, *cursor;
    SIZE_T size;

    TRACE("(%p, %u, %p)\n", alias_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;
    *buffer = NULL;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    switch (info_class)
    {
    case AliasGeneralInformation:
    {
        ALIAS_GENERAL_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(a->name) + ustr_pack_size(a->comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->Name, a->name);
        p->MemberCount = count_list_entries(&a->members);
        pack_ustr(&cursor, &p->AdminComment, a->comment);
        out = (BYTE *)p;
        break;
    }
    case AliasNameInformation:
    {
        ALIAS_NAME_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(a->name);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->Name, a->name);
        out = (BYTE *)p;
        break;
    }
    case AliasAdminCommentInformation:
    {
        ALIAS_ADM_COMMENT_INFORMATION *p;
        size = sizeof(*p) + ustr_pack_size(a->comment);
        p = sam_alloc(size);
        if (!p) { status = STATUS_NO_MEMORY; break; }
        cursor = (BYTE *)(p + 1);
        pack_ustr(&cursor, &p->AdminComment, a->comment);
        out = (BYTE *)p;
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    sam_store_unlock();
    if (status == STATUS_SUCCESS)
        *buffer = out;
    return status;
}

NTSTATUS WINAPI SamSetInformationAlias(SAM_HANDLE alias_handle,
                                       ALIAS_INFORMATION_CLASS info_class,
                                       PVOID buffer)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    NTSTATUS status;

    TRACE("(%p, %u, %p)\n", alias_handle, info_class, buffer);

    if (!buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    switch (info_class)
    {
    case AliasGeneralInformation:
    {
        const ALIAS_GENERAL_INFORMATION *p = buffer;
        if (p->Name.Length)
        {
            if (!sam_is_valid_account_name(&p->Name))
            {
                status = STATUS_INVALID_ACCOUNT_NAME;
                break;
            }
            status = replace_wstr_from_ustr(&a->name, &p->Name);
            if (status != STATUS_SUCCESS) break;
        }
        status = replace_wstr_from_ustr(&a->comment, &p->AdminComment);
        break;
    }
    case AliasNameInformation:
    {
        const ALIAS_NAME_INFORMATION *p = buffer;
        if (!sam_is_valid_account_name(&p->Name))
        {
            status = STATUS_INVALID_ACCOUNT_NAME;
            break;
        }
        status = replace_wstr_from_ustr(&a->name, &p->Name);
        break;
    }
    case AliasAdminCommentInformation:
        status = replace_wstr_from_ustr(&a->comment, &((const ALIAS_ADM_COMMENT_INFORMATION *)buffer)->AdminComment);
        break;
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    if (status == STATUS_SUCCESS)
    {
        dom->modified_count.QuadPart++;
        sam_notify_change(info_class);
    }
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamAddMemberToAlias(SAM_HANDLE alias_handle, PSID member_id)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    NTSTATUS status;

    TRACE("(%p, %p)\n", alias_handle, member_id);

    if (!member_id || !IsValidSid(member_id)) return STATUS_INVALID_SID;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    status = sam_alias_add_member_locked(a, member_id);
    if (status == STATUS_SUCCESS)
        dom->modified_count.QuadPart++;
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamAddMultipleMembersToAlias(SAM_HANDLE alias_handle, PSID *members_buffer,
                                             ULONG member_count)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    ULONG i;
    NTSTATUS status;

    TRACE("(%p, %p, %lu)\n", alias_handle, members_buffer, member_count);

    if (member_count && !members_buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    for (i = 0; i < member_count; i++)
    {
        if (!members_buffer[i] || !IsValidSid(members_buffer[i]))
        {
            sam_store_unlock();
            return STATUS_INVALID_SID;
        }
    }

    for (i = 0; i < member_count; i++)
    {
        NTSTATUS s = sam_alias_add_member_locked(a, members_buffer[i]);
        if (s != STATUS_SUCCESS && s != STATUS_MEMBER_IN_ALIAS)
        {
            sam_store_unlock();
            return s;
        }
    }

    dom->modified_count.QuadPart++;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamRemoveMemberFromAlias(SAM_HANDLE alias_handle, PSID member_id)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    NTSTATUS status;

    TRACE("(%p, %p)\n", alias_handle, member_id);

    if (!member_id || !IsValidSid(member_id)) return STATUS_INVALID_SID;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    status = sam_alias_remove_member_locked(a, member_id);
    if (status == STATUS_SUCCESS)
        dom->modified_count.QuadPart++;
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamRemoveMultipleMembersFromAlias(SAM_HANDLE alias_handle, PSID *members_buffer,
                                                  ULONG member_count)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    ULONG i;
    NTSTATUS status;

    TRACE("(%p, %p, %lu)\n", alias_handle, members_buffer, member_count);

    if (member_count && !members_buffer) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    for (i = 0; i < member_count; i++)
    {
        if (!members_buffer[i] || !IsValidSid(members_buffer[i]))
        {
            sam_store_unlock();
            return STATUS_INVALID_SID;
        }
    }

    for (i = 0; i < member_count; i++)
        sam_alias_remove_member_locked(a, members_buffer[i]);

    dom->modified_count.QuadPart++;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamRemoveMemberFromForeignDomain(SAM_HANDLE domain_handle, PSID member_sid)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %p)\n", domain_handle, member_sid);

    if (!member_sid || !IsValidSid(member_sid)) return STATUS_INVALID_SID;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    sam_remove_sid_from_domain_aliases(dom, member_sid);
    dom->modified_count.QuadPart++;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamGetMembersInAlias(SAM_HANDLE alias_handle, PSID **member_ids,
                                     PULONG member_count)
{
    struct sam_handle_obj *ah;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    struct sam_alias_member *m;
    ULONG count, i = 0;
    SIZE_T size;
    PSID *out = NULL;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %p, %p)\n", alias_handle, member_ids, member_count);

    if (!member_ids || !member_count) return STATUS_INVALID_PARAMETER;
    *member_ids = NULL;
    *member_count = 0;

    sam_store_lock();
    ah = sam_validate_handle(alias_handle, SAM_OBJ_ALIAS, &status);
    if (!ah)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(ah->domain_id);
    a = dom ? sam_find_alias_by_rid(dom, ah->rid) : NULL;
    if (!a)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_ALIAS;
    }

    count = count_list_entries(&a->members);
    if (count)
    {
        size = count * sizeof(PSID);
        LIST_FOR_EACH_ENTRY(m, &a->members, struct sam_alias_member, entry)
            size += SAM_ALIGN_UP(GetLengthSid(m->sid), 8);

        out = sam_alloc(size);
        if (!out)
        {
            sam_store_unlock();
            return STATUS_NO_MEMORY;
        }
        cursor = (BYTE *)(out + count);
        LIST_FOR_EACH_ENTRY(m, &a->members, struct sam_alias_member, entry)
        {
            DWORD sid_len = GetLengthSid(m->sid);
            out[i] = (PSID)cursor;
            CopySid(sid_len, cursor, m->sid);
            cursor += SAM_ALIGN_UP(sid_len, 8);
            i++;
        }
    }

    *member_ids = out;
    *member_count = count;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamGetAliasMembership(SAM_HANDLE domain_handle, ULONG passed_count, PSID *sids,
                                      PULONG membership_count, PULONG *aliases)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    struct sam_alias_obj *a;
    struct sam_alias_member *m;
    ULONG count = 0, i;
    ULONG *out = NULL;
    NTSTATUS status;

    TRACE("(%p, %lu, %p, %p, %p)\n", domain_handle, passed_count, sids, membership_count, aliases);

    if (!membership_count || !aliases || (passed_count && !sids))
        return STATUS_INVALID_PARAMETER;
    *membership_count = 0;
    *aliases = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    for (i = 0; i < passed_count; i++)
    {
        if (!sids[i] || !IsValidSid(sids[i]))
        {
            sam_store_unlock();
            return STATUS_INVALID_SID;
        }
    }

    LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
    {
        BOOL found = FALSE;
        LIST_FOR_EACH_ENTRY(m, &a->members, struct sam_alias_member, entry)
        {
            for (i = 0; i < passed_count; i++)
            {
                if (EqualSid(m->sid, sids[i]))
                {
                    found = TRUE;
                    break;
                }
            }
            if (found) break;
        }
        if (found) count++;
    }

    if (count)
    {
        ULONG idx = 0;
        out = sam_alloc(count * sizeof(ULONG));
        if (!out)
        {
            sam_store_unlock();
            return STATUS_NO_MEMORY;
        }
        LIST_FOR_EACH_ENTRY(a, &dom->aliases, struct sam_alias_obj, entry)
        {
            BOOL found = FALSE;
            LIST_FOR_EACH_ENTRY(m, &a->members, struct sam_alias_member, entry)
            {
                for (i = 0; i < passed_count; i++)
                {
                    if (EqualSid(m->sid, sids[i]))
                    {
                        found = TRUE;
                        break;
                    }
                }
                if (found) break;
            }
            if (found) out[idx++] = a->rid;
        }
    }

    *membership_count = count;
    *aliases = out;
    sam_store_unlock();
    return STATUS_SUCCESS;
}

/* ==================== Lookup & Display Enumeration APIs ==================== */

NTSTATUS WINAPI SamLookupIdsInDomain(SAM_HANDLE domain_handle, ULONG count, PULONG relative_ids,
                                     PUNICODE_STRING *names, PSID_NAME_USE *use)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    ULONG i, mapped = 0;
    SIZE_T size;
    UNICODE_STRING *out_names;
    SID_NAME_USE *out_use;
    BYTE *cursor;
    NTSTATUS status;

    TRACE("(%p, %lu, %p, %p, %p)\n", domain_handle, count, relative_ids, names, use);

    if (!names || !use || (count && !relative_ids))
        return STATUS_INVALID_PARAMETER;
    *names = NULL;
    *use = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    if (!count)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    size = count * sizeof(UNICODE_STRING);
    for (i = 0; i < count; i++)
    {
        struct sam_user_obj *u = sam_find_user_by_rid(dom, relative_ids[i]);
        struct sam_group_obj *g = u ? NULL : sam_find_group_by_rid(dom, relative_ids[i]);
        struct sam_alias_obj *a = (u || g) ? NULL : sam_find_alias_by_rid(dom, relative_ids[i]);
        if (u) size += ustr_pack_size(u->name);
        else if (g) size += ustr_pack_size(g->name);
        else if (a) size += ustr_pack_size(a->name);
    }

    out_names = sam_alloc(size);
    out_use = sam_alloc(count * sizeof(SID_NAME_USE));
    if (!out_names || !out_use)
    {
        sam_free(out_names);
        sam_free(out_use);
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    cursor = (BYTE *)(out_names + count);
    for (i = 0; i < count; i++)
    {
        struct sam_user_obj *u = sam_find_user_by_rid(dom, relative_ids[i]);
        struct sam_group_obj *g = u ? NULL : sam_find_group_by_rid(dom, relative_ids[i]);
        struct sam_alias_obj *a = (u || g) ? NULL : sam_find_alias_by_rid(dom, relative_ids[i]);
        if (u)
        {
            pack_ustr(&cursor, &out_names[i], u->name);
            out_use[i] = SidTypeUser;
            mapped++;
        }
        else if (g)
        {
            pack_ustr(&cursor, &out_names[i], g->name);
            out_use[i] = SidTypeGroup;
            mapped++;
        }
        else if (a)
        {
            pack_ustr(&cursor, &out_names[i], a->name);
            out_use[i] = SidTypeAlias;
            mapped++;
        }
        else
        {
            out_use[i] = SidTypeUnknown;
        }
    }

    *names = out_names;
    *use = out_use;
    sam_store_unlock();

    if (mapped == count) return STATUS_SUCCESS;
    if (mapped > 0) return STATUS_SOME_NOT_MAPPED;
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI SamLookupNamesInDomain2(SAM_HANDLE domain_handle, ULONG count, PUNICODE_STRING names,
                                        PULONG *relative_ids, PSID_NAME_USE *use)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    ULONG i, mapped = 0;
    ULONG *out_rids;
    SID_NAME_USE *out_use;
    NTSTATUS status;

    TRACE("(%p, %lu, %p, %p, %p)\n", domain_handle, count, names, relative_ids, use);

    if (!relative_ids || !use || (count && !names))
        return STATUS_INVALID_PARAMETER;
    *relative_ids = NULL;
    *use = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    if (!count)
    {
        sam_store_unlock();
        return STATUS_SUCCESS;
    }

    out_rids = sam_alloc(count * sizeof(ULONG));
    out_use = sam_alloc(count * sizeof(SID_NAME_USE));
    if (!out_rids || !out_use)
    {
        sam_free(out_rids);
        sam_free(out_use);
        sam_store_unlock();
        return STATUS_NO_MEMORY;
    }

    for (i = 0; i < count; i++)
    {
        WCHAR *name_w = sam_strdup_ustr(&names[i]);
        struct sam_user_obj *u = name_w ? sam_find_user_by_name(dom, name_w) : NULL;
        struct sam_group_obj *g = (name_w && !u) ? sam_find_group_by_name(dom, name_w) : NULL;
        struct sam_alias_obj *a = (name_w && !u && !g) ? sam_find_alias_by_name(dom, name_w) : NULL;
        sam_free(name_w);

        if (u)
        {
            out_rids[i] = u->rid;
            out_use[i] = SidTypeUser;
            mapped++;
        }
        else if (g)
        {
            out_rids[i] = g->rid;
            out_use[i] = SidTypeGroup;
            mapped++;
        }
        else if (a)
        {
            out_rids[i] = a->rid;
            out_use[i] = SidTypeAlias;
            mapped++;
        }
        else
        {
            out_rids[i] = 0;
            out_use[i] = SidTypeUnknown;
        }
    }

    *relative_ids = out_rids;
    *use = out_use;
    sam_store_unlock();

    if (mapped == count) return STATUS_SUCCESS;
    if (mapped > 0) return STATUS_SOME_NOT_MAPPED;
    return STATUS_NONE_MAPPED;
}

NTSTATUS WINAPI SamLookupNamesInDomain(SAM_HANDLE domain_handle, ULONG count, PUNICODE_STRING names,
                                       PULONG *relative_ids, PSID_NAME_USE *use)
{
    return SamLookupNamesInDomain2(domain_handle, count, names, relative_ids, use);
}

NTSTATUS WINAPI SamRidToSid(SAM_HANDLE object_handle, ULONG rid, PSID *sid)
{
    struct sam_handle_obj *h;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %lu, %p)\n", object_handle, rid, sid);

    if (!sid) return STATUS_INVALID_PARAMETER;
    *sid = NULL;

    sam_store_lock();
    h = sam_validate_handle(object_handle, 0, &status);
    if (!h)
    {
        sam_store_unlock();
        return status;
    }
    if (h->type == SAM_OBJ_SERVER)
    {
        sam_store_unlock();
        return STATUS_OBJECT_TYPE_MISMATCH;
    }

    dom = sam_find_domain_by_id(h->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    *sid = sam_make_rid_sid(dom->sid, rid);
    sam_store_unlock();
    return *sid ? STATUS_SUCCESS : STATUS_NO_MEMORY;
}

NTSTATUS WINAPI SamGetDisplayEnumerationIndex(SAM_HANDLE domain_handle,
                                              DOMAIN_DISPLAY_INFORMATION info_class,
                                              PUNICODE_STRING prefix, PULONG index)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    WCHAR *prefix_w;
    ULONG idx = 0;
    NTSTATUS status;

    TRACE("(%p, %u, %s, %p)\n", domain_handle, info_class, debugstr_us(prefix), index);

    if (!prefix || !index) return STATUS_INVALID_PARAMETER;
    *index = 0;

    prefix_w = sam_strdup_ustr(prefix);
    if (!prefix_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        sam_free(prefix_w);
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        sam_free(prefix_w);
        return STATUS_NO_SUCH_DOMAIN;
    }

    switch (info_class)
    {
    case DomainDisplayUser:
    case DomainDisplayOemUser:
    {
        struct sam_user_obj *u;
        LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
        {
            if (!(u->account_control & USER_NORMAL_ACCOUNT)) continue;
            if (_wcsicmp(u->name, prefix_w) >= 0) break;
            idx++;
        }
        break;
    }
    case DomainDisplayMachine:
    {
        struct sam_user_obj *u;
        LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
        {
            if (!(u->account_control & (USER_WORKSTATION_TRUST_ACCOUNT | USER_SERVER_TRUST_ACCOUNT)))
                continue;
            if (_wcsicmp(u->name, prefix_w) >= 0) break;
            idx++;
        }
        break;
    }
    case DomainDisplayGroup:
    case DomainDisplayOemGroup:
    {
        struct sam_group_obj *g;
        LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
        {
            if (_wcsicmp(g->name, prefix_w) >= 0) break;
            idx++;
        }
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    *index = idx;
    sam_store_unlock();
    sam_free(prefix_w);
    return status;
}

NTSTATUS WINAPI SamQueryDisplayInformation(SAM_HANDLE domain_handle,
                                           DOMAIN_DISPLAY_INFORMATION info_class,
                                           ULONG index, ULONG entry_requested,
                                           ULONG preferred_max_len,
                                           PULONG total_available, PULONG total_returned,
                                           PULONG returned_entry_count, PVOID *sorted_buffer)
{
    struct sam_handle_obj *dh;
    struct sam_domain_obj *dom;
    ULONG total = 0, count = 0, cur = 0;
    SIZE_T size = 0;
    BYTE *out = NULL, *cursor;
    NTSTATUS status;

    TRACE("(%p, %u, %lu, %lu, %lu, %p, %p, %p, %p)\n", domain_handle, info_class, index,
          entry_requested, preferred_max_len, total_available, total_returned,
          returned_entry_count, sorted_buffer);

    if (!total_available || !total_returned || !returned_entry_count || !sorted_buffer)
        return STATUS_INVALID_PARAMETER;

    *total_available = 0;
    *total_returned = 0;
    *returned_entry_count = 0;
    *sorted_buffer = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    if (!dh)
    {
        sam_store_unlock();
        return status;
    }
    dom = sam_find_domain_by_id(dh->domain_id);
    if (!dom)
    {
        sam_store_unlock();
        return STATUS_NO_SUCH_DOMAIN;
    }

    switch (info_class)
    {
    case DomainDisplayUser:
    {
        struct sam_user_obj *u;
        DOMAIN_DISPLAY_USER *arr;
        LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            if (u->account_control & USER_NORMAL_ACCOUNT) total++;
        if (index < total && entry_requested)
        {
            count = total - index;
            if (count > entry_requested) count = entry_requested;
            size = count * sizeof(*arr);
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & USER_NORMAL_ACCOUNT)) continue;
                if (cur >= index && cur < index + count)
                    size += ustr_pack_size(u->name) + ustr_pack_size(u->admin_comment) + ustr_pack_size(u->full_name);
                cur++;
            }
            arr = sam_alloc(size);
            if (!arr) { status = STATUS_NO_MEMORY; break; }
            cursor = (BYTE *)(arr + count);
            cur = 0;
            count = 0;
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & USER_NORMAL_ACCOUNT)) continue;
                if (cur >= index && count < entry_requested)
                {
                    arr[count].Index = cur + 1;
                    arr[count].Rid = u->rid;
                    arr[count].AccountControl = u->account_control;
                    pack_ustr(&cursor, &arr[count].LogonName, u->name);
                    pack_ustr(&cursor, &arr[count].AdminComment, u->admin_comment);
                    pack_ustr(&cursor, &arr[count].FullName, u->full_name);
                    count++;
                }
                cur++;
            }
            out = (BYTE *)arr;
        }
        break;
    }
    case DomainDisplayMachine:
    {
        struct sam_user_obj *u;
        DOMAIN_DISPLAY_MACHINE *arr;
        LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            if (u->account_control & (USER_WORKSTATION_TRUST_ACCOUNT | USER_SERVER_TRUST_ACCOUNT)) total++;
        if (index < total && entry_requested)
        {
            count = total - index;
            if (count > entry_requested) count = entry_requested;
            size = count * sizeof(*arr);
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & (USER_WORKSTATION_TRUST_ACCOUNT | USER_SERVER_TRUST_ACCOUNT))) continue;
                if (cur >= index && cur < index + count)
                    size += ustr_pack_size(u->name) + ustr_pack_size(u->admin_comment);
                cur++;
            }
            arr = sam_alloc(size);
            if (!arr) { status = STATUS_NO_MEMORY; break; }
            cursor = (BYTE *)(arr + count);
            cur = 0;
            count = 0;
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & (USER_WORKSTATION_TRUST_ACCOUNT | USER_SERVER_TRUST_ACCOUNT))) continue;
                if (cur >= index && count < entry_requested)
                {
                    arr[count].Index = cur + 1;
                    arr[count].Rid = u->rid;
                    arr[count].AccountControl = u->account_control;
                    pack_ustr(&cursor, &arr[count].Machine, u->name);
                    pack_ustr(&cursor, &arr[count].Comment, u->admin_comment);
                    count++;
                }
                cur++;
            }
            out = (BYTE *)arr;
        }
        break;
    }
    case DomainDisplayGroup:
    {
        struct sam_group_obj *g;
        DOMAIN_DISPLAY_GROUP *arr;
        total = count_list_entries(&dom->groups);
        if (index < total && entry_requested)
        {
            count = total - index;
            if (count > entry_requested) count = entry_requested;
            size = count * sizeof(*arr);
            LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
            {
                if (cur >= index && cur < index + count)
                    size += ustr_pack_size(g->name) + ustr_pack_size(g->comment);
                cur++;
            }
            arr = sam_alloc(size);
            if (!arr) { status = STATUS_NO_MEMORY; break; }
            cursor = (BYTE *)(arr + count);
            cur = 0;
            count = 0;
            LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
            {
                if (cur >= index && count < entry_requested)
                {
                    arr[count].Index = cur + 1;
                    arr[count].Rid = g->rid;
                    arr[count].Attributes = g->attributes;
                    pack_ustr(&cursor, &arr[count].Group, g->name);
                    pack_ustr(&cursor, &arr[count].Comment, g->comment);
                    count++;
                }
                cur++;
            }
            out = (BYTE *)arr;
        }
        break;
    }
    case DomainDisplayOemUser:
    {
        struct sam_user_obj *u;
        DOMAIN_DISPLAY_OEM_USER *arr;
        LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            if (u->account_control & USER_NORMAL_ACCOUNT) total++;
        if (index < total && entry_requested)
        {
            count = total - index;
            if (count > entry_requested) count = entry_requested;
            size = count * sizeof(*arr);
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & USER_NORMAL_ACCOUNT)) continue;
                if (cur >= index && cur < index + count)
                    size += oem_pack_size(u->name);
                cur++;
            }
            arr = sam_alloc(size);
            if (!arr) { status = STATUS_NO_MEMORY; break; }
            cursor = (BYTE *)(arr + count);
            cur = 0;
            count = 0;
            LIST_FOR_EACH_ENTRY(u, &dom->users, struct sam_user_obj, entry)
            {
                if (!(u->account_control & USER_NORMAL_ACCOUNT)) continue;
                if (cur >= index && count < entry_requested)
                {
                    arr[count].Index = cur + 1;
                    pack_oem_str(&cursor, &arr[count].OemUser, u->name);
                    count++;
                }
                cur++;
            }
            out = (BYTE *)arr;
        }
        break;
    }
    case DomainDisplayOemGroup:
    {
        struct sam_group_obj *g;
        DOMAIN_DISPLAY_OEM_GROUP *arr;
        total = count_list_entries(&dom->groups);
        if (index < total && entry_requested)
        {
            count = total - index;
            if (count > entry_requested) count = entry_requested;
            size = count * sizeof(*arr);
            LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
            {
                if (cur >= index && cur < index + count)
                    size += oem_pack_size(g->name);
                cur++;
            }
            arr = sam_alloc(size);
            if (!arr) { status = STATUS_NO_MEMORY; break; }
            cursor = (BYTE *)(arr + count);
            cur = 0;
            count = 0;
            LIST_FOR_EACH_ENTRY(g, &dom->groups, struct sam_group_obj, entry)
            {
                if (cur >= index && count < entry_requested)
                {
                    arr[count].Index = cur + 1;
                    pack_oem_str(&cursor, &arr[count].OemGroup, g->name);
                    count++;
                }
                cur++;
            }
            out = (BYTE *)arr;
        }
        break;
    }
    default:
        status = STATUS_INVALID_INFO_CLASS;
        break;
    }

    sam_store_unlock();
    if (status != STATUS_SUCCESS) return status;

    *total_available = (ULONG)size;
    *total_returned = (ULONG)size;
    *returned_entry_count = count;
    *sorted_buffer = out;
    return (index + count < total) ? STATUS_MORE_ENTRIES : STATUS_SUCCESS;
}

/* ==================== Security Descriptor APIs ==================== */

NTSTATUS WINAPI SamQuerySecurityObject(SAM_HANDLE object_handle, SECURITY_INFORMATION sec_info,
                                       PSECURITY_DESCRIPTOR *security_descriptor)
{
    struct sam_handle_obj *h;
    struct sam_domain_obj *dom;
    PSECURITY_DESCRIPTOR src = NULL;
    ULONG src_len = 0;
    NTSTATUS status;

    TRACE("(%p, %#lx, %p)\n", object_handle, sec_info, security_descriptor);

    if (!security_descriptor) return STATUS_INVALID_PARAMETER;
    *security_descriptor = NULL;

    sam_store_lock();
    h = sam_validate_handle(object_handle, 0, &status);
    if (!h)
    {
        sam_store_unlock();
        return status;
    }

    switch (h->type)
    {
    case SAM_OBJ_SERVER:
        src = h->server_sd;
        src_len = h->server_sd_len;
        break;
    case SAM_OBJ_DOMAIN:
        dom = sam_find_domain_by_id(h->domain_id);
        if (!dom) status = STATUS_NO_SUCH_DOMAIN;
        else { src = dom->sd; src_len = dom->sd_len; }
        break;
    case SAM_OBJ_USER:
    {
        struct sam_user_obj *u;
        dom = sam_find_domain_by_id(h->domain_id);
        u = dom ? sam_find_user_by_rid(dom, h->rid) : NULL;
        if (!u) status = STATUS_NO_SUCH_USER;
        else { src = u->sd; src_len = u->sd_len; }
        break;
    }
    case SAM_OBJ_GROUP:
    {
        struct sam_group_obj *g;
        dom = sam_find_domain_by_id(h->domain_id);
        g = dom ? sam_find_group_by_rid(dom, h->rid) : NULL;
        if (!g) status = STATUS_NO_SUCH_GROUP;
        else { src = g->sd; src_len = g->sd_len; }
        break;
    }
    case SAM_OBJ_ALIAS:
    {
        struct sam_alias_obj *a;
        dom = sam_find_domain_by_id(h->domain_id);
        a = dom ? sam_find_alias_by_rid(dom, h->rid) : NULL;
        if (!a) status = STATUS_NO_SUCH_ALIAS;
        else { src = a->sd; src_len = a->sd_len; }
        break;
    }
    }

    if (status == STATUS_SUCCESS)
        status = sam_query_sd(src, src_len, security_descriptor);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamSetSecurityObject(SAM_HANDLE object_handle, SECURITY_INFORMATION sec_info,
                                     PSECURITY_DESCRIPTOR security_descriptor)
{
    struct sam_handle_obj *h;
    struct sam_domain_obj *dom;
    NTSTATUS status;

    TRACE("(%p, %#lx, %p)\n", object_handle, sec_info, security_descriptor);

    if (!security_descriptor || !IsValidSecurityDescriptor(security_descriptor))
        return STATUS_INVALID_SECURITY_DESCR;

    sam_store_lock();
    h = sam_validate_handle(object_handle, 0, &status);
    if (!h)
    {
        sam_store_unlock();
        return status;
    }

    switch (h->type)
    {
    case SAM_OBJ_SERVER:
        status = sam_set_sd(&h->server_sd, &h->server_sd_len, security_descriptor);
        break;
    case SAM_OBJ_DOMAIN:
        dom = sam_find_domain_by_id(h->domain_id);
        status = dom ? sam_set_sd(&dom->sd, &dom->sd_len, security_descriptor) : STATUS_NO_SUCH_DOMAIN;
        break;
    case SAM_OBJ_USER:
    {
        struct sam_user_obj *u;
        dom = sam_find_domain_by_id(h->domain_id);
        u = dom ? sam_find_user_by_rid(dom, h->rid) : NULL;
        status = u ? sam_set_sd(&u->sd, &u->sd_len, security_descriptor) : STATUS_NO_SUCH_USER;
        break;
    }
    case SAM_OBJ_GROUP:
    {
        struct sam_group_obj *g;
        dom = sam_find_domain_by_id(h->domain_id);
        g = dom ? sam_find_group_by_rid(dom, h->rid) : NULL;
        status = g ? sam_set_sd(&g->sd, &g->sd_len, security_descriptor) : STATUS_NO_SUCH_GROUP;
        break;
    }
    case SAM_OBJ_ALIAS:
    {
        struct sam_alias_obj *a;
        dom = sam_find_domain_by_id(h->domain_id);
        a = dom ? sam_find_alias_by_rid(dom, h->rid) : NULL;
        status = a ? sam_set_sd(&a->sd, &a->sd_len, security_descriptor) : STATUS_NO_SUCH_ALIAS;
        break;
    }
    }

    sam_store_unlock();
    return status;
}

/* ==================== Password APIs ==================== */

NTSTATUS WINAPI SamChangePasswordUser(SAM_HANDLE user_handle, PUNICODE_STRING old_password,
                                      PUNICODE_STRING new_password)
{
    struct sam_handle_obj *uh;
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    WCHAR *old_w;
    FILETIME ft;
    NTSTATUS status;

    TRACE("(%p, %p, %p)\n", user_handle, old_password, new_password);

    if (!old_password || !new_password)
        return STATUS_INVALID_PARAMETER;

    old_w = sam_strdup_ustr(old_password);
    if (!old_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    if (!uh)
    {
        sam_store_unlock();
        sam_free(old_w);
        return status;
    }
    dom = sam_find_domain_by_id(uh->domain_id);
    u = dom ? sam_find_user_by_rid(dom, uh->rid) : NULL;
    if (!u)
    {
        sam_store_unlock();
        sam_free(old_w);
        return STATUS_NO_SUCH_USER;
    }

    if (u->password && wcscmp(u->password, old_w) != 0)
    {
        sam_store_unlock();
        sam_free(old_w);
        return STATUS_WRONG_PASSWORD;
    }
    sam_free(old_w);

    status = validate_password_against_domain(dom, u->name, new_password);
    if (status == STATUS_SUCCESS)
    {
        status = replace_wstr_from_ustr(&u->password, new_password);
        if (status == STATUS_SUCCESS)
        {
            u->password_expired = FALSE;
            GetSystemTimeAsFileTime(&ft);
            u->password_last_set.LowPart = ft.dwLowDateTime;
            u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
            dom->modified_count.QuadPart++;
        }
    }
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamChangePasswordUser2(PUNICODE_STRING server_name, PUNICODE_STRING user_name,
                                       PUNICODE_STRING old_password, PUNICODE_STRING new_password)
{
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    WCHAR *user_w, *old_w;
    FILETIME ft;
    NTSTATUS status;

    TRACE("(%s, %s, %p, %p)\n", debugstr_us(server_name), debugstr_us(user_name),
          old_password, new_password);

    if (!user_name || !old_password || !new_password)
        return STATUS_INVALID_PARAMETER;
    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    user_w = sam_strdup_ustr(user_name);
    old_w = sam_strdup_ustr(old_password);
    if (!user_w || !old_w)
    {
        sam_free(user_w);
        sam_free(old_w);
        return STATUS_NO_MEMORY;
    }

    sam_store_lock();
    dom = sam_find_domain_by_id(1);
    u = dom ? sam_find_user_by_name(dom, user_w) : NULL;
    sam_free(user_w);
    if (!u)
    {
        sam_store_unlock();
        sam_free(old_w);
        return STATUS_NO_SUCH_USER;
    }
    if (u->password && wcscmp(u->password, old_w) != 0)
    {
        sam_store_unlock();
        sam_free(old_w);
        return STATUS_WRONG_PASSWORD;
    }
    sam_free(old_w);

    status = validate_password_against_domain(dom, u->name, new_password);
    if (status == STATUS_SUCCESS)
    {
        status = replace_wstr_from_ustr(&u->password, new_password);
        if (status == STATUS_SUCCESS)
        {
            u->password_expired = FALSE;
            GetSystemTimeAsFileTime(&ft);
            u->password_last_set.LowPart = ft.dwLowDateTime;
            u->password_last_set.HighPart = (LONG)ft.dwHighDateTime;
            dom->modified_count.QuadPart++;
        }
    }
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamChangePasswordUser3(PUNICODE_STRING server_name, PUNICODE_STRING user_name,
                                       PUNICODE_STRING old_password, PUNICODE_STRING new_password,
                                       ULONG effective_complexity, PVOID *dom_info, PVOID *reject_info)
{
    if (dom_info) *dom_info = NULL;
    if (reject_info) *reject_info = NULL;
    return SamChangePasswordUser2(server_name, user_name, old_password, new_password);
}

NTSTATUS WINAPI SamValidatePassword(PUNICODE_STRING server_name,
                                    PASSWORD_POLICY_VALIDATION_TYPE validation_type,
                                    PSAM_VALIDATE_INPUT_ARG input_arg,
                                    PSAM_VALIDATE_OUTPUT_ARG *output_arg)
{
    SAM_VALIDATE_OUTPUT_ARG *out;
    struct sam_domain_obj *dom;
    SAM_VALIDATE_VALIDATION_STATUS val_status = SamValidateSuccess;

    TRACE("(%s, %u, %p, %p)\n", debugstr_us(server_name), validation_type, input_arg, output_arg);

    if (!output_arg)
        return STATUS_INVALID_PARAMETER;
    *output_arg = NULL;

    if (!input_arg)
        return STATUS_INVALID_PARAMETER;
    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    if (validation_type != SamValidateAuthentication &&
        validation_type != SamValidatePasswordChange &&
        validation_type != SamValidatePasswordReset)
        return STATUS_INVALID_PARAMETER;

    out = sam_alloc(sizeof(*out));
    if (!out) return STATUS_NO_MEMORY;

    sam_store_lock();
    dom = sam_find_domain_by_id(1);
    if (validation_type == SamValidateAuthentication)
    {
        const SAM_VALIDATE_AUTHENTICATION_INPUT_ARG *in = &input_arg->ValidateAuthenticationInput;
        if (!in->PasswordMatched)
            val_status = SamValidatePasswordIncorrect;
    }
    else if (validation_type == SamValidatePasswordChange || validation_type == SamValidatePasswordReset)
    {
        const UNICODE_STRING *pwd = (validation_type == SamValidatePasswordChange) ?
            &input_arg->ValidatePasswordChangeInput.ClearPassword :
            &input_arg->ValidatePasswordResetInput.ClearPassword;
        const UNICODE_STRING *uname = (validation_type == SamValidatePasswordChange) ?
            &input_arg->ValidatePasswordChangeInput.UserAccountName :
            &input_arg->ValidatePasswordResetInput.UserAccountName;
        USHORT len = pwd->Length / sizeof(WCHAR);

        if (validation_type == SamValidatePasswordChange && !input_arg->ValidatePasswordChangeInput.PasswordMatch)
            val_status = SamValidatePasswordIncorrect;
        else if (dom && dom->min_password_length && len < dom->min_password_length)
            val_status = SamValidatePasswordTooShort;
        else if (dom && (dom->password_properties & DOMAIN_PASSWORD_COMPLEX))
        {
            WCHAR *uname_w = sam_strdup_ustr(uname);
            if (!pwd->Buffer || !check_password_complexity(pwd->Buffer, len, uname_w))
                val_status = SamValidatePasswordNotComplexEnough;
            sam_free(uname_w);
        }
    }
    sam_store_unlock();

    out->ValidateAuthenticationOutput.ValidationStatus = val_status;
    *output_arg = out;
    return STATUS_SUCCESS;
}

/* ==================== Notification & Localization & Extended Win11 APIs ==================== */

NTSTATUS WINAPI SamRegisterObjectChangeNotification(ULONG info_class, HANDLE notification_event)
{
    NTSTATUS status;

    TRACE("(%lu, %p)\n", info_class, notification_event);

    sam_store_lock();
    status = sam_register_notification(info_class, notification_event);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamUnregisterObjectChangeNotification(ULONG info_class, HANDLE notification_event)
{
    NTSTATUS status;

    TRACE("(%lu, %p)\n", info_class, notification_event);

    sam_store_lock();
    status = sam_unregister_notification(info_class, notification_event);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI OnMachineUILanguageInit(const WCHAR *lang, DWORD flags)
{
    TRACE("(%s, %#lx)\n", debugstr_w(lang), flags);

    if (flags & 1)
        return STATUS_SUCCESS;

    sam_store_init();
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamLapsSysprepCleanup(void)
{
    TRACE("()\n");
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamQueryLapsManagedAccount(PULONG relative_id, PUNICODE_STRING *account_name)
{
    TRACE("(%p, %p)\n", relative_id, account_name);

    if (!relative_id || !account_name)
        return STATUS_INVALID_PARAMETER;

    *relative_id = 0;
    *account_name = NULL;
    return STATUS_NOT_FOUND;
}

NTSTATUS WINAPI SamPerformGenericOperation(PUNICODE_STRING server_name, ULONG operation_type,
                                           PVOID input_buffer, PVOID *output_buffer)
{
    TRACE("(%s, %lu, %p, %p)\n", debugstr_us(server_name), operation_type, input_buffer, output_buffer);

    if (output_buffer) *output_buffer = NULL;
    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;
    if (!input_buffer || !output_buffer)
        return STATUS_INVALID_PARAMETER;
    return STATUS_NOT_SUPPORTED;
}

NTSTATUS WINAPI SamQueryLocalizableAccountsInDomain(SAM_HANDLE domain_handle, ULONG flags,
                                                    ULONG mask, ULONG mode, PVOID *accounts)
{
    struct sam_handle_obj *dh;
    NTSTATUS status;

    TRACE("(%p, %#lx, %#lx, %lu, %p)\n", domain_handle, flags, mask, mode, accounts);

    if (!accounts) return STATUS_INVALID_PARAMETER;
    *accounts = NULL;

    sam_store_lock();
    dh = sam_validate_handle(domain_handle, SAM_OBJ_DOMAIN, &status);
    sam_store_unlock();
    if (!dh) return status;

    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamTestPrivateFunctionsDomain(SAM_HANDLE domain_handle)
{
    TRACE("(%p)\n", domain_handle);
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI SamTestPrivateFunctionsUser(SAM_HANDLE user_handle)
{
    TRACE("(%p)\n", user_handle);
    return STATUS_NOT_IMPLEMENTED;
}

/* ==================== Internal Sami* APIs ==================== */

NTSTATUS WINAPI SamiAccountIsDelegateManagedServiceAccount(PUNICODE_STRING server_name,
                                                           PUNICODE_STRING account_name,
                                                           BOOLEAN *is_dmsa, BOOLEAN *is_migrated)
{
    TRACE("(%s, %s, %p, %p)\n", debugstr_us(server_name), debugstr_us(account_name),
          is_dmsa, is_migrated);

    if (!is_dmsa || !is_migrated)
        return STATUS_INVALID_PARAMETER;

    *is_dmsa = FALSE;
    *is_migrated = FALSE;

    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;
    if (!account_name || !account_name->Buffer || !account_name->Length)
        return STATUS_INVALID_PARAMETER;

    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiChangeKeys(void)
{
    TRACE("()\n");
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiChangePasswordUser(SAM_HANDLE user_handle, BOOLEAN lm_present,
                                       PVOID old_lm_enc, PVOID new_lm_enc,
                                       BOOLEAN nt_present, PVOID old_nt_enc, PVOID new_nt_enc)
{
    struct sam_handle_obj *uh;
    NTSTATUS status;

    TRACE("(%p, %u, %p, %p, %u, %p, %p)\n", user_handle, lm_present, old_lm_enc, new_lm_enc,
          nt_present, old_nt_enc, new_nt_enc);

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    sam_store_unlock();
    if (!uh) return status;

    if (!lm_present && !nt_present)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiChangePasswordUser2(PUNICODE_STRING server_name, PUNICODE_STRING user_name,
                                        PVOID new_pwd_enc_nt, PVOID old_nt_owf_enc,
                                        BOOLEAN lm_present, PVOID new_pwd_enc_lm, PVOID old_lm_owf_enc)
{
    struct sam_domain_obj *dom;
    struct sam_user_obj *u;
    WCHAR *user_w;

    TRACE("(%s, %s, %p, %p, %u, %p, %p)\n", debugstr_us(server_name), debugstr_us(user_name),
          new_pwd_enc_nt, old_nt_owf_enc, lm_present, new_pwd_enc_lm, old_lm_owf_enc);

    if (!user_name || !new_pwd_enc_nt || !old_nt_owf_enc)
        return STATUS_INVALID_PARAMETER;
    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;

    user_w = sam_strdup_ustr(user_name);
    if (!user_w) return STATUS_NO_MEMORY;

    sam_store_lock();
    dom = sam_find_domain_by_id(1);
    u = dom ? sam_find_user_by_name(dom, user_w) : NULL;
    sam_store_unlock();
    sam_free(user_w);

    return u ? STATUS_SUCCESS : STATUS_NO_SUCH_USER;
}

NTSTATUS WINAPI SamiChangePasswordUser3(PUNICODE_STRING server_name, PUNICODE_STRING user_name,
                                        PVOID new_pwd_enc_nt, PVOID old_nt_owf_enc,
                                        BOOLEAN lm_present, PVOID new_pwd_enc_lm, PVOID old_lm_owf_enc,
                                        PVOID *dom_info, PVOID *reject_info)
{
    if (dom_info) *dom_info = NULL;
    if (reject_info) *reject_info = NULL;
    return SamiChangePasswordUser2(server_name, user_name, new_pwd_enc_nt, old_nt_owf_enc,
                                   lm_present, new_pwd_enc_lm, old_lm_owf_enc);
}

NTSTATUS WINAPI SamiEncryptPasswords(PUNICODE_STRING old_password, PUNICODE_STRING new_password,
                                     PVOID old_nt_owf, PVOID new_nt_owf,
                                     PVOID enc_new_nt, PVOID enc_old_nt, PVOID reserved)
{
    TRACE("(%p, %p, %p, %p, %p, %p, %p)\n", old_password, new_password,
          old_nt_owf, new_nt_owf, enc_new_nt, enc_old_nt, reserved);

    if (!old_password || !new_password)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiFindOrCreateShadowAdminAccount(PUNICODE_STRING account_name, PSID *shadow_sid,
                                                   PVOID *shadow_info)
{
    TRACE("(%s, %p, %p)\n", debugstr_us(account_name), shadow_sid, shadow_info);

    if (!shadow_sid || !shadow_info)
        return STATUS_INVALID_PARAMETER;

    *shadow_sid = NULL;
    *shadow_info = NULL;
    return STATUS_NOT_IMPLEMENTED;
}

NTSTATUS WINAPI SamiGetBadPasswordErrorMessage(PUNICODE_STRING domain_name, WCHAR **message)
{
    static const WCHAR default_msg[] = L"Unable to update the password. The value provided for the new password does not meet the length, complexity, or history requirements of the domain.";
    WCHAR *buf;

    TRACE("(%s, %p)\n", debugstr_us(domain_name), message);

    if (!message) return STATUS_INVALID_PARAMETER;
    *message = NULL;

    buf = sam_strdup(default_msg);
    if (!buf) return STATUS_NO_MEMORY;
    *message = buf;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiGetBootKeyInformation(SAM_HANDLE server_handle, PULONG boot_key_info)
{
    NTSTATUS status;

    TRACE("(%p, %p)\n", server_handle, boot_key_info);

    if (!boot_key_info) return STATUS_INVALID_PARAMETER;
    *boot_key_info = 0;

    sam_store_lock();
    sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamiIsShadowAdminAccount(PSID account_sid, BOOLEAN *is_shadow,
                                         PVOID *out3, PVOID *out4)
{
    TRACE("(%p, %p, %p, %p)\n", account_sid, is_shadow, out3, out4);

    if (!is_shadow || !out3 || !out4)
        return STATUS_INVALID_PARAMETER;

    *is_shadow = FALSE;
    *out3 = NULL;
    *out4 = NULL;

    if (!account_sid || !IsValidSid(account_sid))
        return STATUS_INVALID_SID;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiLmChangePasswordUser(SAM_HANDLE user_handle, PVOID old_lm_enc, PVOID new_lm_enc)
{
    struct sam_handle_obj *uh;
    NTSTATUS status;

    TRACE("(%p, %p, %p)\n", user_handle, old_lm_enc, new_lm_enc);

    if (!old_lm_enc || !new_lm_enc) return STATUS_INVALID_PARAMETER;

    sam_store_lock();
    uh = sam_validate_handle(user_handle, SAM_OBJ_USER, &status);
    sam_store_unlock();
    return uh ? STATUS_SUCCESS : status;
}

NTSTATUS WINAPI SamiOemChangePasswordUser2(PSTRING server_name, PSTRING user_name,
                                           PVOID new_pwd_enc_lm, PVOID old_lm_owf_enc)
{
    TRACE("(%p, %p, %p, %p)\n", server_name, user_name, new_pwd_enc_lm, old_lm_owf_enc);

    if (!user_name || !new_pwd_enc_lm || !old_lm_owf_enc)
        return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiSetBootKeyInformation(SAM_HANDLE server_handle, ULONG flags,
                                          PVOID new_key, PVOID old_key)
{
    NTSTATUS status;

    TRACE("(%p, %#lx, %p, %p)\n", server_handle, flags, new_key, old_key);

    sam_store_lock();
    sam_validate_handle(server_handle, SAM_OBJ_SERVER, &status);
    sam_store_unlock();
    return status;
}

NTSTATUS WINAPI SamiSetDSRMPassword(PUNICODE_STRING server_name, ULONG user_id,
                                    PUNICODE_STRING new_password)
{
    TRACE("(%s, %lu, %p)\n", debugstr_us(server_name), user_id, new_password);

    if (!new_password) return STATUS_INVALID_PARAMETER;
    if (!is_local_server_name(server_name)) return STATUS_OBJECT_NAME_NOT_FOUND;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiSetDSRMPasswordOWF(PUNICODE_STRING server_name, ULONG user_id,
                                       PVOID new_nt_owf)
{
    TRACE("(%s, %lu, %p)\n", debugstr_us(server_name), user_id, new_nt_owf);

    if (!new_nt_owf) return STATUS_INVALID_PARAMETER;
    if (!is_local_server_name(server_name)) return STATUS_OBJECT_NAME_NOT_FOUND;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiSyncDSRMPasswordFromAccount(ULONG relative_id)
{
    TRACE("(%lu)\n", relative_id);

    if (!relative_id) return STATUS_INVALID_PARAMETER;
    return STATUS_SUCCESS;
}

NTSTATUS WINAPI SamiValidateComputerAccountReuseAttempt(PUNICODE_STRING server_name,
                                                        PUNICODE_STRING account_name,
                                                        ULONG flags, BOOLEAN *allowed)
{
    TRACE("(%s, %s, %#lx, %p)\n", debugstr_us(server_name), debugstr_us(account_name),
          flags, allowed);

    if (!allowed) return STATUS_INVALID_PARAMETER;
    *allowed = FALSE;

    if (!is_local_server_name(server_name))
        return STATUS_OBJECT_NAME_NOT_FOUND;
    if (!account_name || !account_name->Buffer || !account_name->Length)
        return STATUS_INVALID_PARAMETER;

    return STATUS_SUCCESS;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hinst);
        sam_store_init();
        break;
    case DLL_PROCESS_DETACH:
        if (!reserved)
            sam_store_cleanup();
        break;
    }
    return TRUE;
}
