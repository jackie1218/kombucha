/*
 * AUTHZ Implementation
 *
 * Copyright 2009 Austin English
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

#include "authz_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(authz);

WCHAR *authz_strdupW(const WCHAR *str)
{
    SIZE_T len;
    WCHAR *copy;

    if (!str)
        return NULL;

    len = (lstrlenW(str) + 1) * sizeof(WCHAR);
    copy = HeapAlloc(GetProcessHeap(), 0, len);
    if (copy)
        memcpy(copy, str, len);
    return copy;
}

PSID authz_dup_sid(PSID sid)
{
    DWORD len;
    PSID copy;

    if (!sid || !IsValidSid(sid))
        return NULL;

    len = GetLengthSid(sid);
    copy = HeapAlloc(GetProcessHeap(), 0, len);
    if (!copy)
        return NULL;

    if (!CopySid(len, copy, sid))
    {
        HeapFree(GetProcessHeap(), 0, copy);
        return NULL;
    }
    return copy;
}

static void sid_list_free(struct authz_sid_list *list)
{
    DWORD i;

    if (!list->sids)
        return;

    for (i = 0; i < list->count; i++)
        HeapFree(GetProcessHeap(), 0, list->sids[i].Sid);
    HeapFree(GetProcessHeap(), 0, list->sids);
    list->sids = NULL;
    list->count = 0;
    list->capacity = 0;
}

static BOOL sid_list_append(struct authz_sid_list *list, PSID sid, DWORD attrs)
{
    SID_AND_ATTRIBUTES *new_arr;
    PSID copy;
    DWORD new_cap;

    if (!sid || !IsValidSid(sid))
        return FALSE;

    if (list->count >= list->capacity)
    {
        new_cap = list->capacity ? list->capacity * 2 : 8;
        if (list->sids)
            new_arr = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, list->sids,
                    new_cap * sizeof(*new_arr));
        else
            new_arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, new_cap * sizeof(*new_arr));
        if (!new_arr)
            return FALSE;
        list->sids = new_arr;
        list->capacity = new_cap;
    }

    copy = authz_dup_sid(sid);
    if (!copy)
        return FALSE;

    list->sids[list->count].Sid = copy;
    list->sids[list->count].Attributes = attrs;
    list->count++;
    return TRUE;
}

static BOOL sid_list_append_array(struct authz_sid_list *list, const SID_AND_ATTRIBUTES *sids,
        DWORD count)
{
    DWORD i;

    for (i = 0; i < count; i++)
    {
        if (!sid_list_append(list, sids[i].Sid, sids[i].Attributes))
            return FALSE;
    }
    return TRUE;
}

static BOOL sid_list_clone(struct authz_sid_list *dst, const struct authz_sid_list *src)
{
    return sid_list_append_array(dst, src->sids, src->count);
}

static void attr_free(AUTHZ_SECURITY_ATTRIBUTE_V1 *attr)
{
    DWORD i;

    HeapFree(GetProcessHeap(), 0, attr->pName);
    if (attr->ValueCount)
    {
        switch (attr->ValueType)
        {
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_INT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_UINT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_BOOLEAN:
            HeapFree(GetProcessHeap(), 0, attr->Values.pUint64);
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_STRING:
            if (attr->Values.ppString)
            {
                for (i = 0; i < attr->ValueCount; i++)
                    HeapFree(GetProcessHeap(), 0, attr->Values.ppString[i]);
                HeapFree(GetProcessHeap(), 0, attr->Values.ppString);
            }
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_FQBN:
            if (attr->Values.pFqbn)
            {
                for (i = 0; i < attr->ValueCount; i++)
                    HeapFree(GetProcessHeap(), 0, attr->Values.pFqbn[i].pName);
                HeapFree(GetProcessHeap(), 0, attr->Values.pFqbn);
            }
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_SID:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_OCTET_STRING:
            if (attr->Values.pOctetString)
            {
                for (i = 0; i < attr->ValueCount; i++)
                    HeapFree(GetProcessHeap(), 0, attr->Values.pOctetString[i].pValue);
                HeapFree(GetProcessHeap(), 0, attr->Values.pOctetString);
            }
            break;
        default:
            break;
        }
    }
    memset(attr, 0, sizeof(*attr));
}

static BOOL attr_clone(AUTHZ_SECURITY_ATTRIBUTE_V1 *dst, const AUTHZ_SECURITY_ATTRIBUTE_V1 *src)
{
    DWORD i;

    memset(dst, 0, sizeof(*dst));
    if (!src->pName)
        return FALSE;

    dst->pName = authz_strdupW(src->pName);
    if (!dst->pName)
        return FALSE;

    dst->ValueType = src->ValueType;
    dst->Reserved = src->Reserved;
    dst->Flags = src->Flags;
    dst->ValueCount = src->ValueCount;

    if (!src->ValueCount)
        return TRUE;

    switch (src->ValueType)
    {
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_INT64:
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_UINT64:
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_BOOLEAN:
        if (!src->Values.pUint64)
            goto fail;
        dst->Values.pUint64 = HeapAlloc(GetProcessHeap(), 0, src->ValueCount * sizeof(ULONG64));
        if (!dst->Values.pUint64)
            goto fail;
        memcpy(dst->Values.pUint64, src->Values.pUint64, src->ValueCount * sizeof(ULONG64));
        break;
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_STRING:
        if (!src->Values.ppString)
            goto fail;
        dst->Values.ppString = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                src->ValueCount * sizeof(WCHAR *));
        if (!dst->Values.ppString)
            goto fail;
        for (i = 0; i < src->ValueCount; i++)
        {
            if (src->Values.ppString[i])
            {
                dst->Values.ppString[i] = authz_strdupW(src->Values.ppString[i]);
                if (!dst->Values.ppString[i])
                    goto fail;
            }
        }
        break;
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_FQBN:
        if (!src->Values.pFqbn)
            goto fail;
        dst->Values.pFqbn = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                src->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE));
        if (!dst->Values.pFqbn)
            goto fail;
        for (i = 0; i < src->ValueCount; i++)
        {
            dst->Values.pFqbn[i].Version = src->Values.pFqbn[i].Version;
            if (src->Values.pFqbn[i].pName)
            {
                dst->Values.pFqbn[i].pName = authz_strdupW(src->Values.pFqbn[i].pName);
                if (!dst->Values.pFqbn[i].pName)
                    goto fail;
            }
        }
        break;
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_SID:
    case AUTHZ_SECURITY_ATTRIBUTE_TYPE_OCTET_STRING:
        if (!src->Values.pOctetString)
            goto fail;
        dst->Values.pOctetString = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                src->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE));
        if (!dst->Values.pOctetString)
            goto fail;
        for (i = 0; i < src->ValueCount; i++)
        {
            ULONG len = src->Values.pOctetString[i].ValueLength;
            dst->Values.pOctetString[i].ValueLength = len;
            if (len && src->Values.pOctetString[i].pValue)
            {
                dst->Values.pOctetString[i].pValue = HeapAlloc(GetProcessHeap(), 0, len);
                if (!dst->Values.pOctetString[i].pValue)
                    goto fail;
                memcpy(dst->Values.pOctetString[i].pValue, src->Values.pOctetString[i].pValue, len);
            }
        }
        break;
    default:
        goto fail;
    }

    return TRUE;

fail:
    attr_free(dst);
    return FALSE;
}

static void attr_list_free(struct authz_attr_list *list)
{
    DWORD i;

    if (!list->attrs)
        return;

    for (i = 0; i < list->count; i++)
        attr_free(&list->attrs[i]);
    HeapFree(GetProcessHeap(), 0, list->attrs);
    list->attrs = NULL;
    list->count = 0;
    list->capacity = 0;
}

static BOOL attr_list_clone(struct authz_attr_list *dst, const struct authz_attr_list *src)
{
    DWORD i;

    if (!src->count)
        return TRUE;

    dst->attrs = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, src->count * sizeof(*dst->attrs));
    if (!dst->attrs)
        return FALSE;
    dst->capacity = src->count;

    for (i = 0; i < src->count; i++)
    {
        if (!attr_clone(&dst->attrs[i], &src->attrs[i]))
        {
            attr_list_free(dst);
            return FALSE;
        }
        dst->count++;
    }
    return TRUE;
}

static BOOL attr_list_modify(struct authz_attr_list *list,
        const AUTHZ_SECURITY_ATTRIBUTE_OPERATION *operations,
        const AUTHZ_SECURITY_ATTRIBUTES_INFORMATION *info)
{
    DWORD i, j;

    if (!operations)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (operations[0] == AUTHZ_SECURITY_ATTRIBUTE_OPERATION_REPLACE_ALL)
    {
        attr_list_free(list);
        if (!info || !info->AttributeCount)
            return TRUE;
    }

    if (!info)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (info->Version != AUTHZ_SECURITY_ATTRIBUTES_INFORMATION_VERSION_V1)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (info->AttributeCount && !info->Attribute.pAttributeV1)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < info->AttributeCount; i++)
    {
        AUTHZ_SECURITY_ATTRIBUTE_OPERATION op =
                (operations[0] == AUTHZ_SECURITY_ATTRIBUTE_OPERATION_REPLACE_ALL)
                ? AUTHZ_SECURITY_ATTRIBUTE_OPERATION_ADD : operations[i];
        const AUTHZ_SECURITY_ATTRIBUTE_V1 *src = &info->Attribute.pAttributeV1[i];
        DWORD found = list->count;

        if (!src->pName)
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        for (j = 0; j < list->count; j++)
        {
            if (!lstrcmpiW(list->attrs[j].pName, src->pName))
            {
                found = j;
                break;
            }
        }

        switch (op)
        {
        case AUTHZ_SECURITY_ATTRIBUTE_OPERATION_NONE:
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_OPERATION_DELETE:
            if (found < list->count)
            {
                attr_free(&list->attrs[found]);
                if (found + 1 < list->count)
                    memmove(&list->attrs[found], &list->attrs[found + 1],
                            (list->count - found - 1) * sizeof(*list->attrs));
                list->count--;
            }
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_OPERATION_REPLACE:
            if (found < list->count)
            {
                AUTHZ_SECURITY_ATTRIBUTE_V1 copy;
                if (!attr_clone(&copy, src))
                {
                    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                    return FALSE;
                }
                attr_free(&list->attrs[found]);
                list->attrs[found] = copy;
                break;
            }
            /* fall through to add if not found */
        case AUTHZ_SECURITY_ATTRIBUTE_OPERATION_ADD:
            if (found < list->count)
            {
                SetLastError(ERROR_ALREADY_EXISTS);
                return FALSE;
            }
            if (list->count >= list->capacity)
            {
                DWORD new_cap = list->capacity ? list->capacity * 2 : 8;
                AUTHZ_SECURITY_ATTRIBUTE_V1 *new_arr;
                if (list->attrs)
                    new_arr = HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, list->attrs,
                            new_cap * sizeof(*new_arr));
                else
                    new_arr = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                            new_cap * sizeof(*new_arr));
                if (!new_arr)
                {
                    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                    return FALSE;
                }
                list->attrs = new_arr;
                list->capacity = new_cap;
            }
            if (!attr_clone(&list->attrs[list->count], src))
            {
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return FALSE;
            }
            list->count++;
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
    }

    return TRUE;
}

static void free_client_context(struct authz_client_context *ctx)
{
    if (!ctx)
        return;

    HeapFree(GetProcessHeap(), 0, ctx->user_sid);
    sid_list_free(&ctx->groups);
    sid_list_free(&ctx->restricted_sids);
    sid_list_free(&ctx->device_sids);
    HeapFree(GetProcessHeap(), 0, ctx->app_container_sid);
    sid_list_free(&ctx->capabilities);
    attr_list_free(&ctx->security_attrs);
    attr_list_free(&ctx->user_claims);
    attr_list_free(&ctx->device_claims);
    HeapFree(GetProcessHeap(), 0, ctx);
}

static BOOL invoke_dynamic_groups(struct authz_client_context *ctx, void *dynamic_group_args)
{
    PSID_AND_ATTRIBUTES sids = NULL, restricted_sids = NULL;
    DWORD sid_count = 0, restricted_count = 0;
    BOOL ret = TRUE;

    if (!ctx->rm || !ctx->rm->compute_dyn_groups)
        return TRUE;

    if (!ctx->rm->compute_dyn_groups((AUTHZ_CLIENT_CONTEXT_HANDLE)ctx, dynamic_group_args,
            &sids, &sid_count, &restricted_sids, &restricted_count))
        return FALSE;

    if (sids && sid_count)
    {
        if (!sid_list_append_array(&ctx->groups, sids, sid_count))
            ret = FALSE;
        if (ctx->rm->free_dyn_groups)
            ctx->rm->free_dyn_groups(sids);
    }

    if (restricted_sids && restricted_count)
    {
        if (ret && !sid_list_append_array(&ctx->restricted_sids, restricted_sids, restricted_count))
            ret = FALSE;
        if (ctx->rm->free_dyn_groups)
            ctx->rm->free_dyn_groups(restricted_sids);
    }

    return ret;
}

static PSECURITY_DESCRIPTOR dup_security_descriptor(PSECURITY_DESCRIPTOR sd)
{
    DWORD size = 0;
    PSECURITY_DESCRIPTOR copy;

    if (!sd || !IsValidSecurityDescriptor(sd))
        return NULL;

    MakeSelfRelativeSD(sd, NULL, &size);
    if (!size)
        return NULL;

    copy = HeapAlloc(GetProcessHeap(), 0, size);
    if (!copy)
        return NULL;

    if (!MakeSelfRelativeSD(sd, copy, &size))
    {
        HeapFree(GetProcessHeap(), 0, copy);
        return NULL;
    }
    return copy;
}

static BOOL context_matches_sid(const struct authz_client_context *ctx, PSID sid,
        PSID principal_self_sid)
{
    static const SID_IDENTIFIER_AUTHORITY nt_auth = { SECURITY_NT_AUTHORITY };
    static const SID_IDENTIFIER_AUTHORITY world_auth = { SECURITY_WORLD_SID_AUTHORITY };
    DWORD i;

    if (!sid || !IsValidSid(sid))
        return FALSE;

    /* Check Principal Self (S-1-5-10) substitution */
    if (principal_self_sid && *GetSidSubAuthorityCount(sid) == 1 &&
            !memcmp(GetSidIdentifierAuthority(sid), &nt_auth, sizeof(nt_auth)) &&
            *GetSidSubAuthority(sid, 0) == SECURITY_PRINCIPAL_SELF_RID)
    {
        sid = principal_self_sid;
    }

    /* Everyone (S-1-1-0) always matches unless restricted */
    if (*GetSidSubAuthorityCount(sid) == 1 &&
            !memcmp(GetSidIdentifierAuthority(sid), &world_auth, sizeof(world_auth)) &&
            *GetSidSubAuthority(sid, 0) == SECURITY_WORLD_RID)
        return TRUE;

    if (ctx->user_sid && EqualSid(ctx->user_sid, sid))
        return TRUE;

    for (i = 0; i < ctx->groups.count; i++)
    {
        if ((ctx->groups.sids[i].Attributes & SE_GROUP_USE_FOR_DENY_ONLY) &&
                !(ctx->groups.sids[i].Attributes & SE_GROUP_ENABLED))
            continue;
        if (ctx->groups.sids[i].Sid && EqualSid(ctx->groups.sids[i].Sid, sid))
            return TRUE;
    }

    return FALSE;
}

static BOOL context_matches_deny_sid(const struct authz_client_context *ctx, PSID sid,
        PSID principal_self_sid)
{
    DWORD i;

    if (context_matches_sid(ctx, sid, principal_self_sid))
        return TRUE;

    for (i = 0; i < ctx->groups.count; i++)
    {
        if (ctx->groups.sids[i].Sid && EqualSid(ctx->groups.sids[i].Sid, sid))
            return TRUE;
    }

    return FALSE;
}

static PSID get_ace_sid(PACE_HEADER header)
{
    switch (header->AceType)
    {
    case ACCESS_ALLOWED_ACE_TYPE:
    case ACCESS_DENIED_ACE_TYPE:
    case SYSTEM_AUDIT_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_ACE_TYPE:
    case SYSTEM_AUDIT_CALLBACK_ACE_TYPE:
        return (PSID)&((ACCESS_ALLOWED_ACE *)header)->SidStart;
    case ACCESS_ALLOWED_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_OBJECT_ACE_TYPE:
    case SYSTEM_AUDIT_OBJECT_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE:
    case SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE:
    {
        ACCESS_ALLOWED_OBJECT_ACE *oace = (ACCESS_ALLOWED_OBJECT_ACE *)header;
        BYTE *ptr = (BYTE *)&oace->ObjectType;
        if (oace->Flags & ACE_OBJECT_TYPE_PRESENT)
            ptr += sizeof(GUID);
        if (oace->Flags & ACE_INHERITED_OBJECT_TYPE_PRESENT)
            ptr += sizeof(GUID);
        return (PSID)ptr;
    }
    default:
        return NULL;
    }
}

static BOOL is_callback_ace(BYTE ace_type)
{
    return ace_type == ACCESS_ALLOWED_CALLBACK_ACE_TYPE ||
           ace_type == ACCESS_DENIED_CALLBACK_ACE_TYPE ||
           ace_type == ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE ||
           ace_type == ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE ||
           ace_type == SYSTEM_AUDIT_CALLBACK_ACE_TYPE ||
           ace_type == SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE;
}

static BOOL is_deny_ace(BYTE ace_type)
{
    return ace_type == ACCESS_DENIED_ACE_TYPE ||
           ace_type == ACCESS_DENIED_OBJECT_ACE_TYPE ||
           ace_type == ACCESS_DENIED_CALLBACK_ACE_TYPE ||
           ace_type == ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE;
}

static BOOL is_allow_ace(BYTE ace_type)
{
    return ace_type == ACCESS_ALLOWED_ACE_TYPE ||
           ace_type == ACCESS_ALLOWED_OBJECT_ACE_TYPE ||
           ace_type == ACCESS_ALLOWED_CALLBACK_ACE_TYPE ||
           ace_type == ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE;
}

static BOOL evaluate_sd(struct authz_client_context *ctx, const AUTHZ_ACCESS_REQUEST *request,
        PSECURITY_DESCRIPTOR sd, ACCESS_MASK *granted_out, DWORD *error_out)
{
    BOOL dacl_present = FALSE, dacl_defaulted = FALSE;
    BOOL owner_defaulted = FALSE;
    PACL dacl = NULL;
    PSID owner = NULL;
    ACCESS_MASK desired = request->DesiredAccess;
    ACCESS_MASK remaining, allowed = 0, denied = 0;
    BOOL maximum_allowed = (desired & MAXIMUM_ALLOWED) != 0;

    if (!IsValidSecurityDescriptor(sd))
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }

    if (!GetSecurityDescriptorDacl(sd, &dacl_present, &dacl, &dacl_defaulted))
        return FALSE;

    GetSecurityDescriptorOwner(sd, &owner, &owner_defaulted);

    if (!dacl_present || !dacl)
    {
        *granted_out = maximum_allowed ? (STANDARD_RIGHTS_ALL | SPECIFIC_RIGHTS_ALL) :
                (desired & ~MAXIMUM_ALLOWED);
        *error_out = ERROR_SUCCESS;
        return TRUE;
    }

    remaining = desired & ~MAXIMUM_ALLOWED;

    /* Owner implicitly gets READ_CONTROL and WRITE_DAC unless denied */
    if (owner && context_matches_sid(ctx, owner, request->PrincipalSelfSid))
        allowed |= READ_CONTROL | WRITE_DAC;

    {
        ACL_SIZE_INFORMATION acl_info;
        DWORD i;

        if (!GetAclInformation(dacl, &acl_info, sizeof(acl_info), AclSizeInformation))
            return FALSE;

        for (i = 0; i < acl_info.AceCount; i++)
        {
            void *ace_ptr = NULL;
            PACE_HEADER hdr;
            PSID ace_sid;
            ACCESS_MASK mask;

            if (!GetAce(dacl, i, &ace_ptr))
                continue;

            hdr = (PACE_HEADER)ace_ptr;
            if (hdr->AceFlags & INHERIT_ONLY_ACE)
                continue;

            ace_sid = get_ace_sid(hdr);
            if (!ace_sid)
                continue;

            mask = ((ACCESS_ALLOWED_ACE *)hdr)->Mask;

            if (is_callback_ace(hdr->AceType))
            {
                BOOL applicable = FALSE;
                if (!ctx->rm || !ctx->rm->access_checker)
                    continue;
                if (!ctx->rm->access_checker((AUTHZ_CLIENT_CONTEXT_HANDLE)ctx, hdr,
                        request->OptionalArguments, &applicable))
                    return FALSE;
                if (!applicable)
                    continue;
            }

            if (is_deny_ace(hdr->AceType))
            {
                if (context_matches_deny_sid(ctx, ace_sid, request->PrincipalSelfSid))
                    denied |= mask & ~allowed;
            }
            else if (is_allow_ace(hdr->AceType))
            {
                if (context_matches_sid(ctx, ace_sid, request->PrincipalSelfSid))
                    allowed |= mask & ~denied;
            }
        }
    }

    if (maximum_allowed)
    {
        ACCESS_MASK effective = allowed & ~denied;
        if ((remaining & effective) == remaining && (effective || !desired))
        {
            *granted_out = effective;
            *error_out = ERROR_SUCCESS;
        }
        else
        {
            *granted_out = 0;
            *error_out = ERROR_ACCESS_DENIED;
        }
    }
    else
    {
        if ((remaining & allowed) == remaining && !(remaining & denied))
        {
            *granted_out = remaining;
            *error_out = ERROR_SUCCESS;
        }
        else
        {
            *granted_out = 0;
            *error_out = ERROR_ACCESS_DENIED;
        }
    }

    return TRUE;
}

static BOOL perform_access_check(struct authz_client_context *ctx, AUTHZ_ACCESS_REQUEST *request,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply)
{
    ACCESS_MASK granted = 0;
    DWORD err = ERROR_SUCCESS;
    DWORD i;

    if (!ctx || !request || !security || !reply)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!reply->ResultListLength || !reply->GrantedAccessMask || !reply->Error)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (optional_security_count && !optional_security)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!evaluate_sd(ctx, request, security, &granted, &err))
        return FALSE;

    for (i = 0; i < optional_security_count && err == ERROR_SUCCESS; i++)
    {
        ACCESS_MASK opt_granted = 0;
        DWORD opt_err = ERROR_SUCCESS;
        if (!optional_security[i])
            continue;
        if (!evaluate_sd(ctx, request, optional_security[i], &opt_granted, &opt_err))
            return FALSE;
        granted &= opt_granted;
        if (opt_err != ERROR_SUCCESS)
            err = opt_err;
    }

    for (i = 0; i < reply->ResultListLength; i++)
    {
        reply->GrantedAccessMask[i] = (err == ERROR_SUCCESS) ? granted : 0;
        reply->Error[i] = err;
        if (reply->SaclEvaluationResults)
            reply->SaclEvaluationResults[i] = 0;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeResourceManager (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeResourceManager(DWORD flags, PFN_AUTHZ_DYNAMIC_ACCESS_CHECK access_checker,
        PFN_AUTHZ_COMPUTE_DYNAMIC_GROUPS compute_dyn_groups, PFN_AUTHZ_FREE_DYNAMIC_GROUPS free_dyn_groups,
        const WCHAR *managername, AUTHZ_RESOURCE_MANAGER_HANDLE *handle)
{
    struct authz_rm *rm;

    TRACE("(%#lx, %p, %p, %p, %s, %p)\n", flags, access_checker, compute_dyn_groups,
            free_dyn_groups, debugstr_w(managername), handle);

    if (!handle)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *handle = NULL;

    if (flags & ~AUTHZ_VALID_RM_INIT_FLAGS)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    rm = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*rm));
    if (!rm)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    rm->flags = flags;
    rm->access_checker = access_checker;
    rm->compute_dyn_groups = compute_dyn_groups;
    rm->free_dyn_groups = free_dyn_groups;
    if (managername)
    {
        rm->name = authz_strdupW(managername);
        if (!rm->name)
        {
            HeapFree(GetProcessHeap(), 0, rm);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
    }

    *handle = (AUTHZ_RESOURCE_MANAGER_HANDLE)rm;
    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeResourceManagerEx (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeResourceManagerEx(DWORD flags, PAUTHZ_INIT_INFO init_info,
        PAUTHZ_RESOURCE_MANAGER_HANDLE resource_manager)
{
    struct authz_rm *rm;

    TRACE("(%#lx, %p, %p)\n", flags, init_info, resource_manager);

    if (!resource_manager)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *resource_manager = NULL;

    if (init_info && init_info->version != AUTHZ_INIT_INFO_VERSION_V1)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!AuthzInitializeResourceManager(flags,
            init_info ? init_info->pfnDynamicAccessCheck : NULL,
            init_info ? init_info->pfnComputeDynamicGroups : NULL,
            init_info ? init_info->pfnFreeDynamicGroups : NULL,
            init_info ? init_info->szResourceManagerName : NULL,
            resource_manager))
        return FALSE;

    if (init_info)
    {
        rm = (struct authz_rm *)*resource_manager;
        rm->get_cap = init_info->pfnGetCentralAccessPolicy;
        rm->free_cap = init_info->pfnFreeCentralAccessPolicy;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeRemoteResourceManager (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeRemoteResourceManager(PAUTHZ_RPC_INIT_INFO_CLIENT rpc_init_info,
        PAUTHZ_RESOURCE_MANAGER_HANDLE resource_manager)
{
    TRACE("(%p, %p)\n", rpc_init_info, resource_manager);

    if (!rpc_init_info || !resource_manager)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *resource_manager = NULL;

    if (rpc_init_info->version != AUTHZ_RPC_INIT_INFO_CLIENT_VERSION_V1)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return AuthzInitializeResourceManager(AUTHZ_RM_FLAG_NO_AUDIT, NULL, NULL, NULL,
            rpc_init_info->ServerSpn, resource_manager);
}

/***********************************************************************
 *              AuthzFreeResourceManager (AUTHZ.@)
 */
BOOL WINAPI AuthzFreeResourceManager(AUTHZ_RESOURCE_MANAGER_HANDLE handle)
{
    struct authz_rm *rm = (struct authz_rm *)handle;

    TRACE("(%p)\n", handle);

    if (!rm)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    HeapFree(GetProcessHeap(), 0, rm->name);
    HeapFree(GetProcessHeap(), 0, rm);
    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeContextFromSid (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeContextFromSid(DWORD flags, PSID sid,
        AUTHZ_RESOURCE_MANAGER_HANDLE resource_manager, LARGE_INTEGER *expire_time,
        LUID id, void *dynamic_group, AUTHZ_CLIENT_CONTEXT_HANDLE *client_context)
{
    struct authz_client_context *ctx;

    TRACE("(%#lx, %p, %p, %p, %08lx:%08lx, %p, %p)\n", flags, sid, resource_manager,
            expire_time, id.HighPart, id.LowPart, dynamic_group, client_context);

    if (!client_context || !resource_manager || !sid || !IsValidSid(sid))
    {
        if (client_context)
            *client_context = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *client_context = NULL;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    ctx->flags = flags;
    ctx->rm = (struct authz_rm *)resource_manager;
    ctx->id = id;
    if (expire_time)
        ctx->expiration_time = *expire_time;
    else
        ctx->expiration_time.QuadPart = 0x7fffffffffffffffLL;

    ctx->user_sid = authz_dup_sid(sid);
    if (!ctx->user_sid)
    {
        free_client_context(ctx);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (!invoke_dynamic_groups(ctx, dynamic_group))
    {
        free_client_context(ctx);
        return FALSE;
    }

    *client_context = (AUTHZ_CLIENT_CONTEXT_HANDLE)ctx;
    return TRUE;
}

/***********************************************************************
 *              AuthziInitializeContextFromSid (AUTHZ.@)
 */
BOOL WINAPI AuthziInitializeContextFromSid(DWORD flags, PSID sid,
        AUTHZ_RESOURCE_MANAGER_HANDLE resource_manager, LARGE_INTEGER *expire_time,
        LUID id, void *dynamic_group, AUTHZ_CLIENT_CONTEXT_HANDLE *client_context)
{
    TRACE("(%#lx, %p, %p, %p, %08lx:%08lx, %p, %p)\n", flags, sid, resource_manager,
            expire_time, id.HighPart, id.LowPart, dynamic_group, client_context);

    return AuthzInitializeContextFromSid(flags, sid, resource_manager, expire_time,
            id, dynamic_group, client_context);
}

/***********************************************************************
 *              AuthzInitializeContextFromToken (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeContextFromToken(DWORD flags, HANDLE token_handle,
        AUTHZ_RESOURCE_MANAGER_HANDLE resource_manager, LARGE_INTEGER *expire_time,
        LUID id, void *dynamic_group, AUTHZ_CLIENT_CONTEXT_HANDLE *client_context)
{
    struct authz_client_context *ctx;
    DWORD len = 0;
    TOKEN_USER *user = NULL;
    TOKEN_GROUPS *groups = NULL;
    TOKEN_STATISTICS stats;

    TRACE("(%#lx, %p, %p, %p, %08lx:%08lx, %p, %p)\n", flags, token_handle, resource_manager,
            expire_time, id.HighPart, id.LowPart, dynamic_group, client_context);

    if (!client_context || !resource_manager || !token_handle)
    {
        if (client_context)
            *client_context = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *client_context = NULL;

    GetTokenInformation(token_handle, TokenUser, NULL, 0, &len);
    if (!len)
        return FALSE;

    user = HeapAlloc(GetProcessHeap(), 0, len);
    if (!user)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (!GetTokenInformation(token_handle, TokenUser, user, len, &len))
    {
        HeapFree(GetProcessHeap(), 0, user);
        return FALSE;
    }

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
    {
        HeapFree(GetProcessHeap(), 0, user);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    ctx->flags = flags;
    ctx->rm = (struct authz_rm *)resource_manager;
    ctx->id = id;
    if (expire_time)
        ctx->expiration_time = *expire_time;
    else
        ctx->expiration_time.QuadPart = 0x7fffffffffffffffLL;

    ctx->user_sid = authz_dup_sid(user->User.Sid);
    HeapFree(GetProcessHeap(), 0, user);
    if (!ctx->user_sid)
    {
        free_client_context(ctx);
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    len = sizeof(stats);
    if (GetTokenInformation(token_handle, TokenStatistics, &stats, len, &len))
        ctx->auth_id = stats.AuthenticationId;

    len = 0;
    GetTokenInformation(token_handle, TokenGroups, NULL, 0, &len);
    if (len)
    {
        groups = HeapAlloc(GetProcessHeap(), 0, len);
        if (groups && GetTokenInformation(token_handle, TokenGroups, groups, len, &len))
            sid_list_append_array(&ctx->groups, groups->Groups, groups->GroupCount);
        HeapFree(GetProcessHeap(), 0, groups);
    }

    len = 0;
    GetTokenInformation(token_handle, TokenRestrictedSids, NULL, 0, &len);
    if (len)
    {
        groups = HeapAlloc(GetProcessHeap(), 0, len);
        if (groups && GetTokenInformation(token_handle, TokenRestrictedSids, groups, len, &len))
            sid_list_append_array(&ctx->restricted_sids, groups->Groups, groups->GroupCount);
        HeapFree(GetProcessHeap(), 0, groups);
    }

    if (!invoke_dynamic_groups(ctx, dynamic_group))
    {
        free_client_context(ctx);
        return FALSE;
    }

    *client_context = (AUTHZ_CLIENT_CONTEXT_HANDLE)ctx;
    return TRUE;
}

static struct authz_client_context *clone_client_context(const struct authz_client_context *src)
{
    struct authz_client_context *ctx;

    ctx = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*ctx));
    if (!ctx)
        return NULL;

    ctx->flags = src->flags;
    ctx->rm = src->rm;
    ctx->expiration_time = src->expiration_time;
    ctx->id = src->id;
    ctx->auth_id = src->auth_id;

    if (src->user_sid)
    {
        ctx->user_sid = authz_dup_sid(src->user_sid);
        if (!ctx->user_sid)
            goto fail;
    }

    if (src->app_container_sid)
    {
        ctx->app_container_sid = authz_dup_sid(src->app_container_sid);
        if (!ctx->app_container_sid)
            goto fail;
    }

    if (!sid_list_clone(&ctx->groups, &src->groups) ||
            !sid_list_clone(&ctx->restricted_sids, &src->restricted_sids) ||
            !sid_list_clone(&ctx->device_sids, &src->device_sids) ||
            !sid_list_clone(&ctx->capabilities, &src->capabilities) ||
            !attr_list_clone(&ctx->security_attrs, &src->security_attrs) ||
            !attr_list_clone(&ctx->user_claims, &src->user_claims) ||
            !attr_list_clone(&ctx->device_claims, &src->device_claims))
        goto fail;

    return ctx;

fail:
    free_client_context(ctx);
    return NULL;
}

/***********************************************************************
 *              AuthzInitializeContextFromAuthzContext (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeContextFromAuthzContext(DWORD flags,
        AUTHZ_CLIENT_CONTEXT_HANDLE client_context, LARGE_INTEGER *expiration_time,
        LUID id, void *dynamic_group, PAUTHZ_CLIENT_CONTEXT_HANDLE new_client_context)
{
    struct authz_client_context *src = (struct authz_client_context *)client_context;
    struct authz_client_context *ctx;

    TRACE("(%#lx, %p, %p, %08lx:%08lx, %p, %p)\n", flags, client_context, expiration_time,
            id.HighPart, id.LowPart, dynamic_group, new_client_context);

    if (!src || !new_client_context)
    {
        if (new_client_context)
            *new_client_context = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *new_client_context = NULL;

    ctx = clone_client_context(src);
    if (!ctx)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    ctx->flags = flags;
    ctx->id = id;
    if (expiration_time)
        ctx->expiration_time = *expiration_time;

    if (!invoke_dynamic_groups(ctx, dynamic_group))
    {
        free_client_context(ctx);
        return FALSE;
    }

    *new_client_context = (AUTHZ_CLIENT_CONTEXT_HANDLE)ctx;
    return TRUE;
}

/***********************************************************************
 *              AuthzInitializeCompoundContext (AUTHZ.@)
 */
BOOL WINAPI AuthzInitializeCompoundContext(AUTHZ_CLIENT_CONTEXT_HANDLE user_context,
        AUTHZ_CLIENT_CONTEXT_HANDLE device_context,
        PAUTHZ_CLIENT_CONTEXT_HANDLE compound_context)
{
    struct authz_client_context *user = (struct authz_client_context *)user_context;
    struct authz_client_context *device = (struct authz_client_context *)device_context;
    struct authz_client_context *ctx;

    TRACE("(%p, %p, %p)\n", user_context, device_context, compound_context);

    if (!user || !device || !compound_context)
    {
        if (compound_context)
            *compound_context = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *compound_context = NULL;

    ctx = clone_client_context(user);
    if (!ctx)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if (device->user_sid)
        sid_list_append(&ctx->device_sids, device->user_sid, SE_GROUP_ENABLED);
    sid_list_clone(&ctx->device_sids, &device->groups);
    attr_list_clone(&ctx->device_claims, &device->user_claims);

    *compound_context = (AUTHZ_CLIENT_CONTEXT_HANDLE)ctx;
    return TRUE;
}

/***********************************************************************
 *              AuthzAddSidsToContext (AUTHZ.@)
 */
BOOL WINAPI AuthzAddSidsToContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PSID_AND_ATTRIBUTES sids, DWORD sid_count, PSID_AND_ATTRIBUTES restricted_sids,
        DWORD restricted_sid_count, PAUTHZ_CLIENT_CONTEXT_HANDLE new_client_context)
{
    struct authz_client_context *src = (struct authz_client_context *)client_context;
    struct authz_client_context *ctx;

    TRACE("(%p, %p, %lu, %p, %lu, %p)\n", client_context, sids, sid_count,
            restricted_sids, restricted_sid_count, new_client_context);

    if (!src || !new_client_context || (sid_count && !sids) ||
            (restricted_sid_count && !restricted_sids))
    {
        if (new_client_context)
            *new_client_context = NULL;
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *new_client_context = NULL;

    ctx = clone_client_context(src);
    if (!ctx)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    if ((sid_count && !sid_list_append_array(&ctx->groups, sids, sid_count)) ||
            (restricted_sid_count &&
             !sid_list_append_array(&ctx->restricted_sids, restricted_sids, restricted_sid_count)))
    {
        free_client_context(ctx);
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *new_client_context = (AUTHZ_CLIENT_CONTEXT_HANDLE)ctx;
    return TRUE;
}

/***********************************************************************
 *              AuthzModifySids (AUTHZ.@)
 */
BOOL WINAPI AuthzModifySids(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS sid_class,
        PAUTHZ_SID_OPERATION operations, PTOKEN_GROUPS sids)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;
    struct authz_sid_list *list;
    DWORD i, j;

    TRACE("(%p, %u, %p, %p)\n", client_context, sid_class, operations, sids);

    if (!ctx || !operations)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (sid_class)
    {
    case AuthzContextInfoGroupsSids:
        list = &ctx->groups;
        break;
    case AuthzContextInfoRestrictedSids:
        list = &ctx->restricted_sids;
        break;
    case AuthzContextInfoDeviceSids:
        list = &ctx->device_sids;
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (operations[0] == AUTHZ_SID_OPERATION_REPLACE_ALL)
    {
        sid_list_free(list);
        if (!sids || !sids->GroupCount)
            return TRUE;
    }

    if (!sids)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    for (i = 0; i < sids->GroupCount; i++)
    {
        AUTHZ_SID_OPERATION op = (operations[0] == AUTHZ_SID_OPERATION_REPLACE_ALL)
                ? AUTHZ_SID_OPERATION_ADD : operations[i];
        PSID sid = sids->Groups[i].Sid;
        DWORD attrs = sids->Groups[i].Attributes;

        if (!sid || !IsValidSid(sid))
        {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        switch (op)
        {
        case AUTHZ_SID_OPERATION_NONE:
            break;
        case AUTHZ_SID_OPERATION_ADD:
            if (!sid_list_append(list, sid, attrs))
            {
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return FALSE;
            }
            break;
        case AUTHZ_SID_OPERATION_DELETE:
            for (j = 0; j < list->count; j++)
            {
                if (EqualSid(list->sids[j].Sid, sid))
                {
                    HeapFree(GetProcessHeap(), 0, list->sids[j].Sid);
                    if (j + 1 < list->count)
                        memmove(&list->sids[j], &list->sids[j + 1],
                                (list->count - j - 1) * sizeof(*list->sids));
                    list->count--;
                    break;
                }
            }
            break;
        case AUTHZ_SID_OPERATION_REPLACE:
            for (j = 0; j < list->count; j++)
            {
                if (EqualSid(list->sids[j].Sid, sid))
                {
                    list->sids[j].Attributes = attrs;
                    break;
                }
            }
            if (j == list->count && !sid_list_append(list, sid, attrs))
            {
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return FALSE;
            }
            break;
        default:
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzModifyClaims (AUTHZ.@)
 */
BOOL WINAPI AuthzModifyClaims(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS claim_class,
        PAUTHZ_SECURITY_ATTRIBUTE_OPERATION operations,
        PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION claims)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;
    struct authz_attr_list *list;

    TRACE("(%p, %u, %p, %p)\n", client_context, claim_class, operations, claims);

    if (!ctx)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (claim_class)
    {
    case AuthzContextInfoUserClaims:
        list = &ctx->user_claims;
        break;
    case AuthzContextInfoDeviceClaims:
        list = &ctx->device_claims;
        break;
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return attr_list_modify(list, operations, claims);
}

/***********************************************************************
 *              AuthzModifySecurityAttributes (AUTHZ.@)
 */
BOOL WINAPI AuthzModifySecurityAttributes(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PAUTHZ_SECURITY_ATTRIBUTE_OPERATION operations,
        PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION attributes)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;

    TRACE("(%p, %p, %p)\n", client_context, operations, attributes);

    if (!ctx)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return attr_list_modify(&ctx->security_attrs, operations, attributes);
}

/***********************************************************************
 *              AuthziModifySecurityAttributes (AUTHZ.@)
 */
BOOL WINAPI AuthziModifySecurityAttributes(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PAUTHZ_SECURITY_ATTRIBUTE_OPERATION operations,
        PAUTHZ_SECURITY_ATTRIBUTES_INFORMATION attributes)
{
    TRACE("(%p, %p, %p)\n", client_context, operations, attributes);
    return AuthzModifySecurityAttributes(client_context, operations, attributes);
}

/***********************************************************************
 *              AuthzSetAppContainerInformation (AUTHZ.@)
 */
BOOL WINAPI AuthzSetAppContainerInformation(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PSID app_container_sid, DWORD capability_count, PSID_AND_ATTRIBUTES capability_sids)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;
    PSID sid_copy;

    TRACE("(%p, %p, %lu, %p)\n", client_context, app_container_sid, capability_count, capability_sids);

    if (!ctx || !app_container_sid || !IsValidSid(app_container_sid) ||
            (capability_count && !capability_sids))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    sid_copy = authz_dup_sid(app_container_sid);
    if (!sid_copy)
    {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return FALSE;
    }

    HeapFree(GetProcessHeap(), 0, ctx->app_container_sid);
    ctx->app_container_sid = sid_copy;

    sid_list_free(&ctx->capabilities);
    if (capability_count && !sid_list_append_array(&ctx->capabilities, capability_sids, capability_count))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

static BOOL write_sid_list_info(const struct authz_sid_list *list, DWORD buffer_size,
        DWORD *size_required, void *buffer)
{
    DWORD required, i;
    TOKEN_GROUPS *tg;
    BYTE *cursor;

    required = FIELD_OFFSET(TOKEN_GROUPS, Groups[list->count]);
    for (i = 0; i < list->count; i++)
        required += GetLengthSid(list->sids[i].Sid);

    *size_required = required;
    if (buffer_size < required || !buffer)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    tg = (TOKEN_GROUPS *)buffer;
    tg->GroupCount = list->count;
    cursor = (BYTE *)buffer + FIELD_OFFSET(TOKEN_GROUPS, Groups[list->count]);
    for (i = 0; i < list->count; i++)
    {
        DWORD slen = GetLengthSid(list->sids[i].Sid);
        CopySid(slen, (PSID)cursor, list->sids[i].Sid);
        tg->Groups[i].Sid = (PSID)cursor;
        tg->Groups[i].Attributes = list->sids[i].Attributes;
        cursor += slen;
    }
    return TRUE;
}

static DWORD calc_attr_list_size(const struct authz_attr_list *list)
{
    DWORD required = sizeof(AUTHZ_SECURITY_ATTRIBUTES_INFORMATION);
    DWORD i, j;

    if (!list->count)
        return required;

    required += list->count * sizeof(AUTHZ_SECURITY_ATTRIBUTE_V1);
    for (i = 0; i < list->count; i++)
    {
        const AUTHZ_SECURITY_ATTRIBUTE_V1 *a = &list->attrs[i];
        required += (lstrlenW(a->pName) + 1) * sizeof(WCHAR);
        switch (a->ValueType)
        {
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_INT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_UINT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_BOOLEAN:
            required = (required + 7) & ~7u;
            required += a->ValueCount * sizeof(ULONG64);
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_STRING:
            required = (required + sizeof(void *) - 1) & ~(DWORD)(sizeof(void *) - 1);
            required += a->ValueCount * sizeof(WCHAR *);
            for (j = 0; j < a->ValueCount; j++)
                if (a->Values.ppString[j])
                    required += (lstrlenW(a->Values.ppString[j]) + 1) * sizeof(WCHAR);
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_FQBN:
            required = (required + 7) & ~7u;
            required += a->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE);
            for (j = 0; j < a->ValueCount; j++)
                if (a->Values.pFqbn[j].pName)
                    required += (lstrlenW(a->Values.pFqbn[j].pName) + 1) * sizeof(WCHAR);
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_SID:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_OCTET_STRING:
            required = (required + sizeof(void *) - 1) & ~(DWORD)(sizeof(void *) - 1);
            required += a->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE);
            for (j = 0; j < a->ValueCount; j++)
                required += a->Values.pOctetString[j].ValueLength;
            break;
        default:
            break;
        }
    }
    return required;
}

static BOOL write_attr_list_info(const struct authz_attr_list *list, DWORD buffer_size,
        DWORD *size_required, void *buffer)
{
    DWORD required = calc_attr_list_size(list);
    AUTHZ_SECURITY_ATTRIBUTES_INFORMATION *out;
    AUTHZ_SECURITY_ATTRIBUTE_V1 *dst_attrs;
    BYTE *base, *cursor;
    DWORD i, j;

    *size_required = required;
    if (buffer_size < required || !buffer)
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }

    memset(buffer, 0, required);
    out = (AUTHZ_SECURITY_ATTRIBUTES_INFORMATION *)buffer;
    out->Version = AUTHZ_SECURITY_ATTRIBUTES_INFORMATION_VERSION_V1;
    out->AttributeCount = list->count;
    if (!list->count)
        return TRUE;

    base = (BYTE *)buffer;
    dst_attrs = (AUTHZ_SECURITY_ATTRIBUTE_V1 *)(base + sizeof(*out));
    out->Attribute.pAttributeV1 = dst_attrs;
    cursor = (BYTE *)(dst_attrs + list->count);

    for (i = 0; i < list->count; i++)
    {
        const AUTHZ_SECURITY_ATTRIBUTE_V1 *src = &list->attrs[i];
        AUTHZ_SECURITY_ATTRIBUTE_V1 *dst = &dst_attrs[i];
        DWORD name_bytes = (lstrlenW(src->pName) + 1) * sizeof(WCHAR);

        memcpy(cursor, src->pName, name_bytes);
        dst->pName = (WCHAR *)cursor;
        cursor += name_bytes;

        dst->ValueType = src->ValueType;
        dst->Reserved = src->Reserved;
        dst->Flags = src->Flags;
        dst->ValueCount = src->ValueCount;

        switch (src->ValueType)
        {
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_INT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_UINT64:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_BOOLEAN:
            cursor = base + (((DWORD)(cursor - base) + 7) & ~7u);
            dst->Values.pUint64 = (ULONG64 *)cursor;
            memcpy(cursor, src->Values.pUint64, src->ValueCount * sizeof(ULONG64));
            cursor += src->ValueCount * sizeof(ULONG64);
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_STRING:
            cursor = base + (((DWORD)(cursor - base) + sizeof(void *) - 1) & ~(DWORD)(sizeof(void *) - 1));
            dst->Values.ppString = (WCHAR **)cursor;
            cursor += src->ValueCount * sizeof(WCHAR *);
            for (j = 0; j < src->ValueCount; j++)
            {
                if (src->Values.ppString[j])
                {
                    DWORD slen = (lstrlenW(src->Values.ppString[j]) + 1) * sizeof(WCHAR);
                    memcpy(cursor, src->Values.ppString[j], slen);
                    dst->Values.ppString[j] = (WCHAR *)cursor;
                    cursor += slen;
                }
            }
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_FQBN:
            cursor = base + (((DWORD)(cursor - base) + 7) & ~7u);
            dst->Values.pFqbn = (AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE *)cursor;
            cursor += src->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_FQBN_VALUE);
            for (j = 0; j < src->ValueCount; j++)
            {
                dst->Values.pFqbn[j].Version = src->Values.pFqbn[j].Version;
                if (src->Values.pFqbn[j].pName)
                {
                    DWORD slen = (lstrlenW(src->Values.pFqbn[j].pName) + 1) * sizeof(WCHAR);
                    memcpy(cursor, src->Values.pFqbn[j].pName, slen);
                    dst->Values.pFqbn[j].pName = (WCHAR *)cursor;
                    cursor += slen;
                }
            }
            break;
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_SID:
        case AUTHZ_SECURITY_ATTRIBUTE_TYPE_OCTET_STRING:
            cursor = base + (((DWORD)(cursor - base) + sizeof(void *) - 1) & ~(DWORD)(sizeof(void *) - 1));
            dst->Values.pOctetString = (AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE *)cursor;
            cursor += src->ValueCount * sizeof(AUTHZ_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE);
            for (j = 0; j < src->ValueCount; j++)
            {
                ULONG vlen = src->Values.pOctetString[j].ValueLength;
                dst->Values.pOctetString[j].ValueLength = vlen;
                if (vlen && src->Values.pOctetString[j].pValue)
                {
                    memcpy(cursor, src->Values.pOctetString[j].pValue, vlen);
                    dst->Values.pOctetString[j].pValue = cursor;
                    cursor += vlen;
                }
            }
            break;
        default:
            break;
        }
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzGetInformationFromContext (AUTHZ.@)
 */
BOOL WINAPI AuthzGetInformationFromContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_CONTEXT_INFORMATION_CLASS info_class, DWORD buffer_size,
        DWORD *size_required, void *buffer)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;
    DWORD required;

    TRACE("(%p, %u, %lu, %p, %p)\n", client_context, info_class, buffer_size, size_required, buffer);

    if (!ctx || !size_required)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (info_class)
    {
    case AuthzContextInfoUserSid:
    {
        DWORD slen = ctx->user_sid ? GetLengthSid(ctx->user_sid) : 0;
        TOKEN_USER *tu;
        required = sizeof(TOKEN_USER) + slen;
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        tu = (TOKEN_USER *)buffer;
        tu->User.Attributes = 0;
        if (ctx->user_sid)
        {
            tu->User.Sid = (PSID)((BYTE *)buffer + sizeof(TOKEN_USER));
            CopySid(slen, tu->User.Sid, ctx->user_sid);
        }
        else
            tu->User.Sid = NULL;
        return TRUE;
    }
    case AuthzContextInfoGroupsSids:
        return write_sid_list_info(&ctx->groups, buffer_size, size_required, buffer);
    case AuthzContextInfoRestrictedSids:
        return write_sid_list_info(&ctx->restricted_sids, buffer_size, size_required, buffer);
    case AuthzContextInfoDeviceSids:
        return write_sid_list_info(&ctx->device_sids, buffer_size, size_required, buffer);
    case AuthzContextInfoCapabilitySids:
        return write_sid_list_info(&ctx->capabilities, buffer_size, size_required, buffer);
    case AuthzContextInfoPrivileges:
    {
        TOKEN_PRIVILEGES *tp;
        required = FIELD_OFFSET(TOKEN_PRIVILEGES, Privileges[0]);
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        tp = (TOKEN_PRIVILEGES *)buffer;
        tp->PrivilegeCount = 0;
        return TRUE;
    }
    case AuthzContextInfoExpirationTime:
        required = sizeof(LARGE_INTEGER);
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *(LARGE_INTEGER *)buffer = ctx->expiration_time;
        return TRUE;
    case AuthzContextInfoIdentifier:
        required = sizeof(LUID);
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *(LUID *)buffer = ctx->id;
        return TRUE;
    case AuthzContextInfoAuthenticationId:
        required = sizeof(LUID);
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *(LUID *)buffer = ctx->auth_id;
        return TRUE;
    case AuthzContextInfoServerContext:
    case AuthzContextInfoSource:
        required = sizeof(void *);
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        *(void **)buffer = NULL;
        return TRUE;
    case AuthzContextInfoAppContainerSid:
    {
        DWORD slen = ctx->app_container_sid ? GetLengthSid(ctx->app_container_sid) : 0;
        TOKEN_APPCONTAINER_INFORMATION *tai;
        required = sizeof(TOKEN_APPCONTAINER_INFORMATION) + slen;
        *size_required = required;
        if (buffer_size < required || !buffer)
        {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }
        tai = (TOKEN_APPCONTAINER_INFORMATION *)buffer;
        if (ctx->app_container_sid)
        {
            tai->TokenAppContainer = (PSID)((BYTE *)buffer + sizeof(TOKEN_APPCONTAINER_INFORMATION));
            CopySid(slen, tai->TokenAppContainer, ctx->app_container_sid);
        }
        else
            tai->TokenAppContainer = NULL;
        return TRUE;
    }
    case AuthzContextInfoSecurityAttributes:
        return write_attr_list_info(&ctx->security_attrs, buffer_size, size_required, buffer);
    case AuthzContextInfoUserClaims:
        return write_attr_list_info(&ctx->user_claims, buffer_size, size_required, buffer);
    case AuthzContextInfoDeviceClaims:
        return write_attr_list_info(&ctx->device_claims, buffer_size, size_required, buffer);
    default:
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
}

/***********************************************************************
 *              AuthziQuerySecurityAttributes (AUTHZ.@)
 */
BOOL WINAPI AuthziQuerySecurityAttributes(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        UNICODE_STRING *names, DWORD name_count, void *buffer, DWORD buffer_size,
        DWORD *size_required)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;

    TRACE("(%p, %p, %lu, %p, %lu, %p)\n", client_context, names, name_count,
            buffer, buffer_size, size_required);

    if (!ctx || !size_required)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return write_attr_list_info(&ctx->security_attrs, buffer_size, size_required, buffer);
}

/***********************************************************************
 *              AuthziCheckContextMembership (AUTHZ.@)
 */
BOOL WINAPI AuthziCheckContextMembership(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        PSID sid, BOOL *is_member)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;

    TRACE("(%#lx, %p, %p, %p)\n", flags, client_context, sid, is_member);

    if (!ctx || !sid || !is_member || !IsValidSid(sid))
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *is_member = context_matches_sid(ctx, sid, NULL);
    return TRUE;
}

/***********************************************************************
 *              AuthzFreeContext (AUTHZ.@)
 */
BOOL WINAPI AuthzFreeContext(AUTHZ_CLIENT_CONTEXT_HANDLE client_context)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;

    TRACE("(%p)\n", client_context);

    if (!ctx)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    free_client_context(ctx);
    return TRUE;
}

/***********************************************************************
 *              AuthzAccessCheck (AUTHZ.@)
 */
BOOL WINAPI AuthzAccessCheck(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply,
        AUTHZ_ACCESS_CHECK_RESULTS_HANDLE *access_check_result)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;

    TRACE("(%#lx, %p, %p, %p, %p, %p, %lu, %p, %p)\n", flags, client_context,
            request, audit_event, security, optional_security,
            optional_security_count, reply, access_check_result);

    if (access_check_result)
        *access_check_result = NULL;

    if (!perform_access_check(ctx, request, security, optional_security,
            optional_security_count, reply))
        return FALSE;

    if (access_check_result)
    {
        struct authz_access_check_results *res;
        DWORD i;

        res = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*res));
        if (!res)
        {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        res->ctx = clone_client_context(ctx);
        res->sd = dup_security_descriptor(security);
        if (!res->ctx || !res->sd)
        {
            free_client_context(res->ctx);
            HeapFree(GetProcessHeap(), 0, res->sd);
            HeapFree(GetProcessHeap(), 0, res);
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            return FALSE;
        }
        if (optional_security_count)
        {
            res->opt_sds = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                    optional_security_count * sizeof(PSECURITY_DESCRIPTOR));
            if (res->opt_sds)
            {
                res->opt_sd_count = optional_security_count;
                for (i = 0; i < optional_security_count; i++)
                    if (optional_security[i])
                        res->opt_sds[i] = dup_security_descriptor(optional_security[i]);
            }
        }
        *access_check_result = (AUTHZ_ACCESS_CHECK_RESULTS_HANDLE)res;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthziAccessCheckEx (AUTHZ.@)
 */
BOOL WINAPI AuthziAccessCheckEx(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply,
        AUTHZ_ACCESS_CHECK_RESULTS_HANDLE *access_check_result, void *extra)
{
    TRACE("(%#lx, %p, %p, %p, %p, %p, %lu, %p, %p, %p)\n", flags, client_context,
            request, audit_event, security, optional_security,
            optional_security_count, reply, access_check_result, extra);

    return AuthzAccessCheck(flags, client_context, request, audit_event, security,
            optional_security, optional_security_count, reply, access_check_result);
}

/***********************************************************************
 *              AuthzCachedAccessCheck (AUTHZ.@)
 */
BOOL WINAPI AuthzCachedAccessCheck(DWORD flags,
        AUTHZ_ACCESS_CHECK_RESULTS_HANDLE access_check_result,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        AUTHZ_ACCESS_REPLY *reply)
{
    struct authz_access_check_results *res =
            (struct authz_access_check_results *)access_check_result;

    TRACE("(%#lx, %p, %p, %p, %p)\n", flags, access_check_result, request, audit_event, reply);

    if (!res)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return perform_access_check(res->ctx, request, res->sd, res->opt_sds, res->opt_sd_count, reply);
}

/***********************************************************************
 *              AuthzFreeHandle (AUTHZ.@)
 */
BOOL WINAPI AuthzFreeHandle(AUTHZ_ACCESS_CHECK_RESULTS_HANDLE access_check_result)
{
    struct authz_access_check_results *res =
            (struct authz_access_check_results *)access_check_result;
    DWORD i;

    TRACE("(%p)\n", access_check_result);

    if (!res)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    free_client_context(res->ctx);
    HeapFree(GetProcessHeap(), 0, res->sd);
    if (res->opt_sds)
    {
        for (i = 0; i < res->opt_sd_count; i++)
            HeapFree(GetProcessHeap(), 0, res->opt_sds[i]);
        HeapFree(GetProcessHeap(), 0, res->opt_sds);
    }
    HeapFree(GetProcessHeap(), 0, res);
    return TRUE;
}

/***********************************************************************
 *              AuthzEvaluateSacl (AUTHZ.@)
 */
BOOL WINAPI AuthzEvaluateSacl(AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, PACL sacl, ACCESS_MASK granted_access,
        BOOL access_granted, BOOL *generate_audit)
{
    struct authz_client_context *ctx = (struct authz_client_context *)client_context;
    ACL_SIZE_INFORMATION acl_info;
    BYTE wanted_flag;
    ACCESS_MASK check_mask;
    DWORD i;

    TRACE("(%p, %p, %p, %#lx, %d, %p)\n", client_context, request, sacl,
            granted_access, access_granted, generate_audit);

    if (!ctx || !request || !generate_audit)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    *generate_audit = FALSE;
    if (!sacl)
        return TRUE;

    if (!GetAclInformation(sacl, &acl_info, sizeof(acl_info), AclSizeInformation))
        return FALSE;

    wanted_flag = access_granted ? SUCCESSFUL_ACCESS_ACE_FLAG : FAILED_ACCESS_ACE_FLAG;
    check_mask = access_granted ? granted_access : request->DesiredAccess;

    for (i = 0; i < acl_info.AceCount; i++)
    {
        void *ace_ptr = NULL;
        PACE_HEADER hdr;
        PSID ace_sid;
        ACCESS_MASK mask;

        if (!GetAce(sacl, i, &ace_ptr))
            continue;

        hdr = (PACE_HEADER)ace_ptr;
        if (hdr->AceFlags & INHERIT_ONLY_ACE)
            continue;
        if (!(hdr->AceFlags & wanted_flag))
            continue;
        if (hdr->AceType != SYSTEM_AUDIT_ACE_TYPE &&
                hdr->AceType != SYSTEM_AUDIT_OBJECT_ACE_TYPE &&
                hdr->AceType != SYSTEM_AUDIT_CALLBACK_ACE_TYPE &&
                hdr->AceType != SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE)
            continue;

        ace_sid = get_ace_sid(hdr);
        if (!ace_sid || !context_matches_sid(ctx, ace_sid, request->PrincipalSelfSid))
            continue;

        mask = ((SYSTEM_AUDIT_ACE *)hdr)->Mask;
        if (mask & check_mask)
        {
            *generate_audit = TRUE;
            break;
        }
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzOpenObjectAudit (AUTHZ.@)
 */
BOOL WINAPI AuthzOpenObjectAudit(DWORD flags, AUTHZ_CLIENT_CONTEXT_HANDLE client_context,
        AUTHZ_ACCESS_REQUEST *request, AUTHZ_AUDIT_EVENT_HANDLE audit_event,
        PSECURITY_DESCRIPTOR security, PSECURITY_DESCRIPTOR *optional_security,
        DWORD optional_security_count, AUTHZ_ACCESS_REPLY *reply)
{
    TRACE("(%#lx, %p, %p, %p, %p, %p, %lu, %p)\n", flags, client_context, request,
            audit_event, security, optional_security, optional_security_count, reply);

    if (!client_context || !request || !security || !reply)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (!IsValidSecurityDescriptor(security))
    {
        SetLastError(ERROR_INVALID_SECURITY_DESCR);
        return FALSE;
    }

    return TRUE;
}

/***********************************************************************
 *              AuthzComputeEffectivePermission (AUTHZ.@)
 */
HRESULT WINAPI AuthzComputeEffectivePermission(PSID user_sid, PSID device_sid,
        const WCHAR *server_name, PSECURITY_DESCRIPTOR sd, PSECURITY_DESCRIPTOR *optional_sd,
        DWORD optional_sd_count, POBJECT_TYPE_LIST object_type_list, DWORD object_type_list_length,
        PSID_AND_ATTRIBUTES user_groups, DWORD user_group_count,
        PSID_AND_ATTRIBUTES device_groups, DWORD device_group_count,
        void *claims, ACCESS_MASK *granted_access, AUTHZ_RESOURCE_MANAGER_HANDLE rm)
{
    AUTHZ_RESOURCE_MANAGER_HANDLE local_rm = NULL;
    AUTHZ_CLIENT_CONTEXT_HANDLE ctx = NULL;
    AUTHZ_ACCESS_REQUEST request;
    AUTHZ_ACCESS_REPLY reply;
    ACCESS_MASK granted = 0;
    DWORD err = 0;
    LUID luid = { 0, 0 };
    HRESULT hr = S_OK;

    TRACE("(%p, %p, %s, %p, %p, %lu, %p, %lu, %p, %lu, %p, %lu, %p, %p, %p)\n",
            user_sid, device_sid, debugstr_w(server_name), sd, optional_sd, optional_sd_count,
            object_type_list, object_type_list_length, user_groups, user_group_count,
            device_groups, device_group_count, claims, granted_access, rm);

    if (!user_sid || !sd || !granted_access || !IsValidSid(user_sid))
        return E_INVALIDARG;

    if (device_sid && !IsValidSid(device_sid))
        return E_INVALIDARG;

    *granted_access = 0;

    if (!rm)
    {
        if (!AuthzInitializeResourceManager(AUTHZ_RM_FLAG_NO_AUDIT, NULL, NULL, NULL,
                L"AuthzComputeEffectivePermission", &local_rm))
            return HRESULT_FROM_WIN32(GetLastError());
        rm = local_rm;
    }

    if (!AuthzInitializeContextFromSid(0, user_sid, rm, NULL, luid, NULL, &ctx))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    if (user_groups && user_group_count)
    {
        AUTHZ_CLIENT_CONTEXT_HANDLE ctx2 = NULL;
        if (!AuthzAddSidsToContext(ctx, user_groups, user_group_count, NULL, 0, &ctx2))
        {
            hr = HRESULT_FROM_WIN32(GetLastError());
            goto done;
        }
        AuthzFreeContext(ctx);
        ctx = ctx2;
    }

    memset(&request, 0, sizeof(request));
    request.DesiredAccess = MAXIMUM_ALLOWED;
    request.ObjectTypeList = object_type_list;
    request.ObjectTypeListLength = object_type_list_length;

    memset(&reply, 0, sizeof(reply));
    reply.ResultListLength = 1;
    reply.GrantedAccessMask = &granted;
    reply.Error = &err;

    if (!AuthzAccessCheck(0, ctx, &request, NULL, sd, optional_sd, optional_sd_count, &reply, NULL))
    {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto done;
    }

    *granted_access = granted;

done:
    if (ctx)
        AuthzFreeContext(ctx);
    if (local_rm)
        AuthzFreeResourceManager(local_rm);
    return hr;
}
