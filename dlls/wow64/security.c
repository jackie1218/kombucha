/*
 * WoW64 security functions
 *
 * Copyright 2021 Alexandre Julliard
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

#include <stdarg.h>

#include "ntstatus.h"
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wow64_private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wow);


static TOKEN_GROUPS *token_groups_32to64( const TOKEN_GROUPS32 *groups32, NTSTATUS *status )
{
    TOKEN_GROUPS *groups;
    ULONG count, i;

    *status = STATUS_SUCCESS;
    if (!groups32) return NULL;
    count = groups32->GroupCount;
    if (count > 0x10000)
    {
        *status = STATUS_INVALID_PARAMETER;
        return NULL;
    }
    groups = Wow64AllocateTemp( offsetof( TOKEN_GROUPS, Groups[count] ));
    if (!groups)
    {
        *status = STATUS_NO_MEMORY;
        return NULL;
    }
    groups->GroupCount = count;
    for (i = 0; i < count; i++)
    {
        groups->Groups[i].Sid = ULongToPtr( groups32->Groups[i].Sid );
        groups->Groups[i].Attributes = groups32->Groups[i].Attributes;
    }
    return groups;
}

static inline OBJECT_TYPE_LIST *objtypelist_32to64( OBJECT_TYPE_LIST *list, const OBJECT_TYPE_LIST32 *list32 )
{
    if (!list32) return NULL;
    list->Level      = list32->Level;
    list->Sbz        = list32->Sbz;
    list->ObjectType = ULongToPtr( list32->ObjectType );
    return list;
}


/**********************************************************************
 *           wow64_NtAccessCheck
 */
NTSTATUS WINAPI wow64_NtAccessCheck( UINT *args )
{
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    HANDLE handle = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    ULONG *retlen = get_ptr( &args );
    ACCESS_MASK *access_granted = get_ptr( &args );
    NTSTATUS *access_status = get_ptr( &args );

    SECURITY_DESCRIPTOR sd;

    return NtAccessCheck( secdesc_32to64( &sd, sd32 ), handle, access, mapping,
                          privs, retlen, access_granted, access_status );
}


/**********************************************************************
 *           wow64_NtAccessCheckAndAuditAlarm
 */
NTSTATUS WINAPI wow64_NtAccessCheckAndAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *subsystem32 = get_ptr( &args );
    HANDLE handle = get_handle( &args );
    UNICODE_STRING32 *typename32 = get_ptr( &args );
    UNICODE_STRING32 *objname32 = get_ptr( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    BOOLEAN creation = get_ulong( &args );
    ACCESS_MASK *access_granted = get_ptr( &args );
    NTSTATUS *access_status = get_ptr( &args );
    BOOLEAN *onclose = get_ptr( &args );

    UNICODE_STRING subsystem, typename, objname;
    SECURITY_DESCRIPTOR sd;

    return NtAccessCheckAndAuditAlarm( unicode_str_32to64( &subsystem, subsystem32 ), handle,
                                       unicode_str_32to64( &typename, typename32 ),
                                       unicode_str_32to64( &objname, objname32 ),
                                       secdesc_32to64( &sd, sd32 ), access, mapping, creation,
                                       access_granted, access_status, onclose );
}


/**********************************************************************
 *           wow64_NtAccessCheckByTypeAndAuditAlarm
 */
NTSTATUS WINAPI wow64_NtAccessCheckByTypeAndAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *subsystem32 = get_ptr( &args );
    HANDLE handle = get_handle( &args );
    UNICODE_STRING32 *typename32 = get_ptr( &args );
    UNICODE_STRING32 *objname32 = get_ptr( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    SID *sid = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    AUDIT_EVENT_TYPE audit_type = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    OBJECT_TYPE_LIST32 *list32 = get_ptr( &args );
    ULONG list_len = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    BOOLEAN creation = get_ulong( &args );
    ACCESS_MASK *access_granted = get_ptr( &args );
    NTSTATUS *access_status = get_ptr( &args );
    BOOLEAN *onclose = get_ptr( &args );

    UNICODE_STRING subsystem, typename, objname;
    SECURITY_DESCRIPTOR sd;
    OBJECT_TYPE_LIST obj_list;

    return NtAccessCheckByTypeAndAuditAlarm( unicode_str_32to64( &subsystem, subsystem32 ), handle,
                                             unicode_str_32to64( &typename, typename32 ),
                                             unicode_str_32to64( &objname, objname32 ),
                                             secdesc_32to64( &sd, sd32 ), sid, access, audit_type, flags,
                                             objtypelist_32to64( &obj_list, list32 ), list_len,
                                             mapping, creation, access_granted, access_status, onclose );
}


/**********************************************************************
 *           wow64_NtAdjustGroupsToken
 */
NTSTATUS WINAPI wow64_NtAdjustGroupsToken( UINT *args )
{
    HANDLE handle = get_handle( &args );
    BOOLEAN reset = get_ulong( &args );
    TOKEN_GROUPS32 *groups = get_ptr( &args );
    ULONG len = get_ulong( &args );
    TOKEN_GROUPS32 *prev = get_ptr( &args );
    ULONG *retlen = get_ptr( &args );

    FIXME( "%p %d %p %lu %p %p\n", handle, reset, groups, len, prev, retlen );
    return STATUS_NOT_IMPLEMENTED;
}


/**********************************************************************
 *           wow64_NtAdjustPrivilegesToken
 */
NTSTATUS WINAPI wow64_NtAdjustPrivilegesToken( UINT *args )
{
    HANDLE handle = get_handle( &args );
    BOOLEAN disable = get_ulong( &args );
    TOKEN_PRIVILEGES *privs = get_ptr( &args );
    ULONG len = get_ulong( &args );
    TOKEN_PRIVILEGES *prev = get_ptr( &args );
    ULONG *retlen = get_ptr( &args );

    return NtAdjustPrivilegesToken( handle, disable, privs, len, prev, retlen );
}


/**********************************************************************
 *           wow64_NtCloseObjectAuditAlarm
 */
NTSTATUS WINAPI wow64_NtCloseObjectAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *subsystem32 = get_ptr( &args );
    HANDLE handle = get_handle( &args );
    BOOLEAN onclose = get_ulong( &args );

    UNICODE_STRING subsystem;

    return NtCloseObjectAuditAlarm( unicode_str_32to64( &subsystem, subsystem32 ), handle, onclose );
}


/**********************************************************************
 *           wow64_NtCreateLowBoxToken
 */
NTSTATUS WINAPI wow64_NtCreateLowBoxToken( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    HANDLE token = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    SID *sid = get_ptr( &args );
    ULONG count = get_ulong( &args );
    SID_AND_ATTRIBUTES32 *capabilities32 = get_ptr( &args );
    ULONG handle_count = get_ulong( &args );
    ULONG *handles32 = get_ptr( &args );

    struct object_attr64 attr;
    SID_AND_ATTRIBUTES *capabilities = NULL;
    HANDLE *handles = NULL;
    HANDLE handle = 0;
    NTSTATUS status;
    ULONG i;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)handle_ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
    *handle_ptr = 0;
    if ((count && !capabilities32) || (handle_count && !handles32) || count > 0x10000 || handle_count > 0x10000)
        return STATUS_INVALID_PARAMETER;

    if (count)
    {
        capabilities = Wow64AllocateTemp( (SIZE_T)count * sizeof(*capabilities) );
        if (!capabilities) return STATUS_NO_MEMORY;
        for (i = 0; i < count; i++)
        {
            capabilities[i].Sid = ULongToPtr( capabilities32[i].Sid );
            capabilities[i].Attributes = capabilities32[i].Attributes;
        }
    }
    if (handle_count)
    {
        handles = Wow64AllocateTemp( (SIZE_T)handle_count * sizeof(*handles) );
        if (!handles) return STATUS_NO_MEMORY;
        for (i = 0; i < handle_count; i++)
            handles[i] = LongToHandle( handles32[i] );
    }

    status = NtCreateLowBoxToken( &handle, token, access, objattr_32to64( &attr, attr32 ),
                                  sid, count, capabilities, handle_count, handles );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtCreateToken
 */
NTSTATUS WINAPI wow64_NtCreateToken( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    TOKEN_TYPE type = get_ulong( &args );
    LUID *luid = get_ptr( &args );
    LARGE_INTEGER *expire = get_ptr( &args );
    TOKEN_USER32 *user32 = get_ptr( &args );
    TOKEN_GROUPS32 *groups32 = get_ptr( &args );
    TOKEN_PRIVILEGES *privs = get_ptr( &args );
    TOKEN_OWNER32 *owner32 = get_ptr( &args );
    TOKEN_PRIMARY_GROUP32 *group32 = get_ptr( &args );
    TOKEN_DEFAULT_DACL32 *dacl32 = get_ptr( &args );
    TOKEN_SOURCE *source = get_ptr( &args );

    struct object_attr64 attr;
    TOKEN_USER user;
    TOKEN_OWNER owner;
    TOKEN_PRIMARY_GROUP group;
    TOKEN_DEFAULT_DACL dacl;
    HANDLE handle = 0;
    TOKEN_GROUPS *groups;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    groups = token_groups_32to64( groups32, &status );
    if (status) return status;
    status = NtCreateToken( &handle, access, objattr_32to64( &attr, attr32 ), type, luid, expire,
                            token_user_32to64( &user, user32 ), groups, privs,
                            token_owner_32to64( &owner, owner32 ), token_primary_group_32to64( &group, group32 ),
                            token_default_dacl_32to64( &dacl, dacl32 ), source );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtDuplicateToken
 */
NTSTATUS WINAPI wow64_NtDuplicateToken( UINT *args )
{
    HANDLE token = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    BOOLEAN effective_only = get_ulong( &args );
    TOKEN_TYPE type = get_ulong( &args );
    ULONG *handle_ptr = get_ptr( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtDuplicateToken( token, access, objattr_32to64( &attr, attr32 ), effective_only, type, &handle );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtFilterToken
 */
NTSTATUS WINAPI wow64_NtFilterToken( UINT *args )
{
    HANDLE token = get_handle( &args );
    ULONG flags = get_ulong( &args );
    TOKEN_GROUPS32 *disable_sids32 = get_ptr( &args );
    TOKEN_PRIVILEGES *privs = get_ptr( &args );
    TOKEN_GROUPS32 *restrict_sids32 = get_ptr( &args );
    ULONG *handle_ptr = get_ptr( &args );

    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    {
        TOKEN_GROUPS *disable_sids = token_groups_32to64( disable_sids32, &status );
        TOKEN_GROUPS *restrict_sids;
        if (status) return status;
        restrict_sids = token_groups_32to64( restrict_sids32, &status );
        if (status) return status;
        status = NtFilterToken( token, flags, disable_sids, privs, restrict_sids, &handle );
    }
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtCompareTokens
 */
NTSTATUS WINAPI wow64_NtCompareTokens( UINT *args )
{
    HANDLE first = get_handle( &args );
    HANDLE second = get_handle( &args );
    BOOLEAN *equal = get_ptr( &args );

    return NtCompareTokens( first, second, equal );
}

/**********************************************************************
 *           wow64_NtImpersonateAnonymousToken
 */
NTSTATUS WINAPI wow64_NtImpersonateAnonymousToken( UINT *args )
{
    HANDLE handle = get_handle( &args );

    return NtImpersonateAnonymousToken( handle );
}


/**********************************************************************
 *           wow64_NtOpenProcessToken
 */
NTSTATUS WINAPI wow64_NtOpenProcessToken( UINT *args )
{
    HANDLE process = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    ULONG *handle_ptr = get_ptr( &args );

    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtOpenProcessToken( process, access, &handle );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenProcessTokenEx
 */
NTSTATUS WINAPI wow64_NtOpenProcessTokenEx( UINT *args )
{
    HANDLE process = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    ULONG attributes = get_ulong( &args );
    ULONG *handle_ptr = get_ptr( &args );

    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtOpenProcessTokenEx( process, access, attributes, &handle );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenThreadToken
 */
NTSTATUS WINAPI wow64_NtOpenThreadToken( UINT *args )
{
    HANDLE thread = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    BOOLEAN self = get_ulong( &args );
    ULONG *handle_ptr = get_ptr( &args );

    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtOpenThreadToken( thread, access, self, &handle );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtOpenThreadTokenEx
 */
NTSTATUS WINAPI wow64_NtOpenThreadTokenEx( UINT *args )
{
    HANDLE thread = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    BOOLEAN self = get_ulong( &args );
    ULONG attributes = get_ulong( &args );
    ULONG *handle_ptr = get_ptr( &args );

    HANDLE handle = 0;
    NTSTATUS status;

    if (!handle_ptr) return STATUS_ACCESS_VIOLATION;
    *handle_ptr = 0;
    status = NtOpenThreadTokenEx( thread, access, self, attributes, &handle );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtPrivilegeCheck
 */
NTSTATUS WINAPI wow64_NtPrivilegeCheck( UINT *args )
{
    HANDLE token = get_handle( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    BOOLEAN *res = get_ptr( &args );

    return NtPrivilegeCheck( token, privs, res );
}


/**********************************************************************
 *           wow64_NtQueryInformationToken
 */
NTSTATUS WINAPI wow64_NtQueryInformationToken( UINT *args )
{
    HANDLE handle = get_handle( &args );
    TOKEN_INFORMATION_CLASS class = get_ulong( &args );
    void *info = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    NTSTATUS status;
    ULONG ret_size, sid_len;

    if (!retlen) return STATUS_ACCESS_VIOLATION;
    if ((ULONG_PTR)retlen & 3) return STATUS_DATATYPE_MISALIGNMENT;
    *(volatile ULONG *)retlen = *(volatile ULONG *)retlen;
    if (len)
    {
        volatile char *p = info;
        if (!p || (ULONG_PTR)p + len < (ULONG_PTR)p) return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)p & 3) return STATUS_DATATYPE_MISALIGNMENT;
        p[0] = p[0];
        p[len - 1] = p[len - 1];
    }

    switch (class)
    {
    case TokenPrivileges: /* TOKEN_PRIVILEGES */
    case TokenSource: /* TOKEN_SOURCE */
    case TokenImpersonationLevel:  /* SECURITY_IMPERSONATION_LEVEL */
    case TokenStatistics:  /* TOKEN_STATISTICS */
    case TokenType: /* TOKEN_TYPE */
    case TokenElevationType:  /* TOKEN_ELEVATION_TYPE */
    case TokenElevation: /* TOKEN_ELEVATION */
    case TokenSessionId:  /* ULONG */
    case TokenSandBoxInert: /* ULONG */
    case TokenAuditPolicy: /* 31 bytes */
    case TokenOrigin: /* LUID */
    case TokenHasRestrictions: /* ULONG */
    case TokenVirtualizationAllowed: /* ULONG */
    case TokenVirtualizationEnabled:  /* ULONG */
    case TokenUIAccess:  /* ULONG */
    case TokenMandatoryPolicy: /* ULONG */
    case TokenIsAppContainer:  /* ULONG */
    case TokenAppContainerNumber: /* ULONG */
    case TokenIsRestricted: /* ULONG */
    case TokenPrivateNameSpace: /* ULONG */
    case TokenIsSandboxed: /* ULONG */
    case TokenIsAppSilo: /* ULONG */
        /* layout identical between 32-bit and 64-bit */
        return NtQueryInformationToken( handle, class, info, len, retlen );

    case TokenUser:  /* TOKEN_USER + SID */
    case TokenIntegrityLevel:  /* TOKEN_MANDATORY_LABEL + SID */
    {
        ULONG_PTR buffer[(sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE + sizeof(ULONG_PTR) - 1) / sizeof(ULONG_PTR)];
        TOKEN_USER *user = (TOKEN_USER *)buffer;
        TOKEN_USER32 *user32 = info;
        SID *sid;

        status = NtQueryInformationToken( handle, class, &buffer, sizeof(buffer), &ret_size );
        if (status) return status;
        sid = user->User.Sid;
        sid_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        if (len >= sizeof(*user32) + sid_len)
        {
            user32->User.Sid = PtrToUlong( user32 + 1 );
            user32->User.Attributes = user->User.Attributes;
            memcpy( user32 + 1, sid, sid_len );
        }
        else status = STATUS_BUFFER_TOO_SMALL;
        *retlen = sizeof(*user32) + sid_len;
        return status;
    }

    case TokenOwner:  /* TOKEN_OWNER + SID  */
    case TokenPrimaryGroup:  /* TOKEN_PRIMARY_GROUP + SID */
    {
        ULONG_PTR buffer[(sizeof(TOKEN_OWNER) + SECURITY_MAX_SID_SIZE + sizeof(ULONG_PTR) - 1) / sizeof(ULONG_PTR)];
        TOKEN_OWNER *owner = (TOKEN_OWNER *)buffer;
        TOKEN_OWNER32 *owner32 = info;
        SID *sid;

        status = NtQueryInformationToken( handle, class, &buffer, sizeof(buffer), &ret_size );
        if (status) return status;
        sid = owner->Owner;
        sid_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        if (len >= sizeof(*owner32) + sid_len)
        {
            owner32->Owner = PtrToUlong( owner32 + 1 );
            memcpy( owner32 + 1, sid, sid_len );
        }
        else status = STATUS_BUFFER_TOO_SMALL;
        *retlen = sizeof(*owner32) + sid_len;
        return status;
    }

    case TokenAppContainerSid:  /* TOKEN_APPCONTAINER_INFORMATION + optional SID */
    case TokenProcessTrustLevel: /* PSID + optional SID */
    {
        ULONG_PTR buffer[(sizeof(TOKEN_OWNER) + SECURITY_MAX_SID_SIZE + sizeof(ULONG_PTR) - 1) / sizeof(ULONG_PTR)];
        TOKEN_OWNER *owner = (TOKEN_OWNER *)buffer;
        TOKEN_OWNER32 *owner32 = info;
        SID *sid;

        status = NtQueryInformationToken( handle, class, &buffer, sizeof(buffer), &ret_size );
        if (status) return status;
        sid = owner->Owner;
        if (!sid)
        {
            *retlen = sizeof(*owner32);
            if (len < sizeof(*owner32)) return STATUS_BUFFER_TOO_SMALL;
            owner32->Owner = 0;
            return STATUS_SUCCESS;
        }
        sid_len = offsetof( SID, SubAuthority[sid->SubAuthorityCount] );
        *retlen = sizeof(*owner32) + sid_len;
        if (len >= sizeof(*owner32) + sid_len)
        {
            owner32->Owner = PtrToUlong( owner32 + 1 );
            memcpy( owner32 + 1, sid, sid_len );
        }
        else status = STATUS_BUFFER_TOO_SMALL;
        return status;
    }

    case TokenGroups:  /* TOKEN_GROUPS */
    case TokenRestrictedSids: /* TOKEN_GROUPS */
    case TokenLogonSid:   /* TOKEN_GROUPS */
    case TokenCapabilities: /* TOKEN_GROUPS */
    {
        TOKEN_GROUPS32 *groups32 = info;
        TOKEN_GROUPS *groups;
        ULONG i, group_len, group32_len;

        status = NtQueryInformationToken( handle, class, NULL, 0, &ret_size );
        if (status != STATUS_BUFFER_TOO_SMALL) return status;
        if (!(groups = Wow64AllocateTemp( ret_size ))) return STATUS_NO_MEMORY;
        status = NtQueryInformationToken( handle, class, groups, ret_size, &ret_size );
        if (status) return status;
        group_len = offsetof( TOKEN_GROUPS, Groups[groups->GroupCount] );
        group32_len = offsetof( TOKEN_GROUPS32, Groups[groups->GroupCount] );
        sid_len = ret_size - group_len;
        ret_size = group32_len + sid_len;
        if (len >= ret_size)
        {
            SID *sid = (SID *)((char *)groups + group_len);
            SID *sid32 = (SID *)((char *)groups32 + group32_len);

            if (sid_len) memcpy( sid32, sid, sid_len );
            groups32->GroupCount = groups->GroupCount;
            for (i = 0; i < groups->GroupCount; i++)
            {
                groups32->Groups[i].Sid = PtrToUlong(sid32) + ((char *)groups->Groups[i].Sid - (char *)sid);
                groups32->Groups[i].Attributes = groups->Groups[i].Attributes;
            }
        }
        else status = STATUS_BUFFER_TOO_SMALL;
        *retlen = ret_size;
        return status;
    }

    case TokenDeviceGroups:
    {
        DWORD dummy;
        status = NtQueryInformationToken( handle, TokenType, &dummy, sizeof(dummy), &ret_size );
        if (status) return status;
        *retlen = sizeof(TOKEN_GROUPS32);
        if (len < sizeof(TOKEN_GROUPS32)) return STATUS_BUFFER_TOO_SMALL;
        memset( info, 0, sizeof(TOKEN_GROUPS32) );
        return STATUS_SUCCESS;
    }

    case TokenDefaultDacl:  /* TOKEN_DEFAULT_DACL + ACL */
    {
        TOKEN_DEFAULT_DACL32 *dacl32 = info;
        TOKEN_DEFAULT_DACL *dacl;
        ULONG needed;

        status = NtQueryInformationToken( handle, class, NULL, 0, &ret_size );
        if (status != STATUS_BUFFER_TOO_SMALL) return status;
        if (!(dacl = Wow64AllocateTemp( ret_size ))) return STATUS_NO_MEMORY;
        status = NtQueryInformationToken( handle, class, dacl, ret_size, &ret_size );
        if (status) return status;
        needed = ret_size + sizeof(*dacl32) - sizeof(*dacl);
        *retlen = needed;
        if (len < needed) return STATUS_BUFFER_TOO_SMALL;
        dacl32->DefaultDacl = dacl->DefaultDacl ? PtrToUlong( dacl32 + 1 ) : 0;
        if (dacl->DefaultDacl) memcpy( dacl32 + 1, dacl->DefaultDacl, ret_size - sizeof(*dacl) );
        return STATUS_SUCCESS;
    }

    case TokenLinkedToken:  /* TOKEN_LINKED_TOKEN */
    {
        TOKEN_LINKED_TOKEN link;

        if (len != sizeof(ULONG))
        {
            DWORD dummy;
            status = NtQueryInformationToken( handle, TokenType, &dummy, sizeof(dummy), &ret_size );
            if (status) return status;
            *retlen = sizeof(ULONG);
            return STATUS_INFO_LENGTH_MISMATCH;
        }
        status = NtQueryInformationToken( handle, class, &link, sizeof(link), &ret_size );
        if (!status)
        {
            *(ULONG *)info = HandleToLong( link.LinkedToken );
            *retlen = sizeof(ULONG);
        }
        return status;
    }

    case TokenGroupsAndPrivileges:
    {
        TOKEN_GROUPS_AND_PRIVILEGES *gap;
        TOKEN_GROUPS_AND_PRIVILEGES32 *gap32 = info;
        ULONG sids_raw_len, restr_raw_len, needed, i;

        status = NtQueryInformationToken( handle, class, NULL, 0, &ret_size );
        if (status != STATUS_BUFFER_TOO_SMALL) return status;
        if (!(gap = Wow64AllocateTemp( ret_size ))) return STATUS_NO_MEMORY;
        status = NtQueryInformationToken( handle, class, gap, ret_size, &ret_size );
        if (status) return status;

        sids_raw_len = gap->SidLength - gap->SidCount * sizeof(SID_AND_ATTRIBUTES);
        restr_raw_len = gap->RestrictedSidLength - gap->RestrictedSidCount * sizeof(SID_AND_ATTRIBUTES);
        needed = sizeof(*gap32)
               + gap->SidCount * sizeof(SID_AND_ATTRIBUTES32) + sids_raw_len
               + gap->RestrictedSidCount * sizeof(SID_AND_ATTRIBUTES32) + restr_raw_len
               + gap->PrivilegeLength;
        *retlen = needed;
        if (len < needed) return STATUS_BUFFER_TOO_SMALL;
        {
            char *p = (char *)(gap32 + 1);
            SID_AND_ATTRIBUTES32 *sa32 = (SID_AND_ATTRIBUTES32 *)p;
            char *sdst = (char *)&sa32[gap->SidCount];

            gap32->SidCount = gap->SidCount;
            gap32->SidLength = gap->SidCount * sizeof(SID_AND_ATTRIBUTES32) + sids_raw_len;
            gap32->Sids = gap->SidCount ? PtrToUlong( sa32 ) : 0;
            for (i = 0; i < gap->SidCount; i++)
            {
                SID *s = gap->Sids[i].Sid;
                ULONG sl = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
                sa32[i].Sid = PtrToUlong( sdst );
                sa32[i].Attributes = gap->Sids[i].Attributes;
                memcpy( sdst, s, sl );
                sdst += sl;
            }
            p = sdst;

            gap32->RestrictedSidCount = gap->RestrictedSidCount;
            gap32->RestrictedSidLength = gap->RestrictedSidCount * sizeof(SID_AND_ATTRIBUTES32) + restr_raw_len;
            if (gap->RestrictedSidCount)
            {
                SID_AND_ATTRIBUTES32 *rsa32 = (SID_AND_ATTRIBUTES32 *)p;
                char *rsdst = (char *)&rsa32[gap->RestrictedSidCount];
                gap32->RestrictedSids = PtrToUlong( rsa32 );
                for (i = 0; i < gap->RestrictedSidCount; i++)
                {
                    SID *s = gap->RestrictedSids[i].Sid;
                    ULONG sl = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
                    rsa32[i].Sid = PtrToUlong( rsdst );
                    rsa32[i].Attributes = gap->RestrictedSids[i].Attributes;
                    memcpy( rsdst, s, sl );
                    rsdst += sl;
                }
                p = rsdst;
            }
            else gap32->RestrictedSids = 0;

            gap32->PrivilegeCount = gap->PrivilegeCount;
            gap32->PrivilegeLength = gap->PrivilegeLength;
            if (gap->PrivilegeLength)
            {
                gap32->Privileges = PtrToUlong( p );
                memcpy( p, gap->Privileges, gap->PrivilegeLength );
            }
            else gap32->Privileges = 0;
            gap32->AuthenticationId = gap->AuthenticationId;
        }
        return STATUS_SUCCESS;
    }

    case TokenAccessInformation:
    {
        struct token_access_info_64
        {
            SID_AND_ATTRIBUTES_HASH *SidHash;
            SID_AND_ATTRIBUTES_HASH *RestrictedSidHash;
            TOKEN_PRIVILEGES        *Privileges;
            LUID                     AuthenticationId;
            TOKEN_TYPE               TokenType;
            SECURITY_IMPERSONATION_LEVEL ImpersonationLevel;
            TOKEN_MANDATORY_POLICY   MandatoryPolicy;
            DWORD                    Flags;
            DWORD                    AppContainerNumber;
            PSID                     PackageSid;
            SID_AND_ATTRIBUTES_HASH *CapabilitiesHash;
            PSID                     TrustLevelSid;
            void                    *SecurityAttributes;
        } *tai;
        TOKEN_ACCESS_INFORMATION32 *tai32 = info;
        ULONG sid_cnt, restr_cnt, cap_cnt, sid_bytes = 0, restr_bytes = 0, cap_bytes = 0;
        ULONG priv_bytes, pkg_bytes = 0, trust_bytes = 0, needed, i;

        status = NtQueryInformationToken( handle, class, NULL, 0, &ret_size );
        if (status != STATUS_BUFFER_TOO_SMALL) return status;
        if (!(tai = Wow64AllocateTemp( ret_size ))) return STATUS_NO_MEMORY;
        status = NtQueryInformationToken( handle, class, tai, ret_size, &ret_size );
        if (status) return status;

        sid_cnt = tai->SidHash ? tai->SidHash->SidCount : 0;
        restr_cnt = tai->RestrictedSidHash ? tai->RestrictedSidHash->SidCount : 0;
        cap_cnt = tai->CapabilitiesHash ? tai->CapabilitiesHash->SidCount : 0;
        for (i = 0; i < sid_cnt; i++)
        {
            SID *s = tai->SidHash->SidAttr[i].Sid;
            sid_bytes += offsetof( SID, SubAuthority[s->SubAuthorityCount] );
        }
        for (i = 0; i < restr_cnt; i++)
        {
            SID *s = tai->RestrictedSidHash->SidAttr[i].Sid;
            restr_bytes += offsetof( SID, SubAuthority[s->SubAuthorityCount] );
        }
        for (i = 0; i < cap_cnt; i++)
        {
            SID *s = tai->CapabilitiesHash->SidAttr[i].Sid;
            cap_bytes += offsetof( SID, SubAuthority[s->SubAuthorityCount] );
        }
        priv_bytes = FIELD_OFFSET( TOKEN_PRIVILEGES, Privileges ) +
                     (tai->Privileges ? tai->Privileges->PrivilegeCount * sizeof(LUID_AND_ATTRIBUTES) : 0);
        if (tai->PackageSid)
        {
            SID *s = tai->PackageSid;
            pkg_bytes = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
        }
        if (tai->TrustLevelSid)
        {
            SID *s = tai->TrustLevelSid;
            trust_bytes = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
        }

        needed = sizeof(*tai32) + 3 * sizeof(SID_AND_ATTRIBUTES_HASH32)
               + sid_cnt * sizeof(SID_AND_ATTRIBUTES32) + ((sid_bytes + 3) & ~3u)
               + restr_cnt * sizeof(SID_AND_ATTRIBUTES32) + ((restr_bytes + 3) & ~3u)
               + cap_cnt * sizeof(SID_AND_ATTRIBUTES32) + ((cap_bytes + 3) & ~3u)
               + ((priv_bytes + 3) & ~3u)
               + ((pkg_bytes + 3) & ~3u)
               + ((trust_bytes + 3) & ~3u)
               + sizeof(TOKEN_SECURITY_ATTRIBUTES_HDR32);
        *retlen = needed;
        if (len < needed) return STATUS_BUFFER_TOO_SMALL;
        {
            char *p = (char *)(tai32 + 1);
            SID_AND_ATTRIBUTES_HASH32 *sh32, *rh32, *ch32;
            TOKEN_SECURITY_ATTRIBUTES_HDR32 *sa_hdr;

            memset( tai32, 0, needed );
            sh32 = (SID_AND_ATTRIBUTES_HASH32 *)p; p += sizeof(*sh32);
            rh32 = (SID_AND_ATTRIBUTES_HASH32 *)p; p += sizeof(*rh32);
            ch32 = (SID_AND_ATTRIBUTES_HASH32 *)p; p += sizeof(*ch32);

            tai32->SidHash = PtrToUlong( sh32 );
            tai32->RestrictedSidHash = PtrToUlong( rh32 );
            tai32->CapabilitiesHash = PtrToUlong( ch32 );
            tai32->AuthenticationId = tai->AuthenticationId;
            tai32->TokenType = tai->TokenType;
            tai32->ImpersonationLevel = tai->ImpersonationLevel;
            tai32->MandatoryPolicy = tai->MandatoryPolicy;
            tai32->Flags = tai->Flags;
            tai32->AppContainerNumber = tai->AppContainerNumber;

            sh32->SidCount = sid_cnt;
            if (sid_cnt)
            {
                SID_AND_ATTRIBUTES32 *sa = (SID_AND_ATTRIBUTES32 *)p;
                char *sdst = (char *)&sa[sid_cnt];
                sh32->SidAttr = PtrToUlong( sa );
                for (i = 0; i < sid_cnt; i++)
                {
                    SID *s = tai->SidHash->SidAttr[i].Sid;
                    ULONG sl = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
                    sa[i].Sid = PtrToUlong( sdst );
                    sa[i].Attributes = tai->SidHash->SidAttr[i].Attributes;
                    memcpy( sdst, s, sl );
                    sdst += sl;
                }
                p = (char *)&sa[sid_cnt] + ((sid_bytes + 3) & ~3u);
            }
            rh32->SidCount = restr_cnt;
            if (restr_cnt)
            {
                SID_AND_ATTRIBUTES32 *sa = (SID_AND_ATTRIBUTES32 *)p;
                char *sdst = (char *)&sa[restr_cnt];
                rh32->SidAttr = PtrToUlong( sa );
                for (i = 0; i < restr_cnt; i++)
                {
                    SID *s = tai->RestrictedSidHash->SidAttr[i].Sid;
                    ULONG sl = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
                    sa[i].Sid = PtrToUlong( sdst );
                    sa[i].Attributes = tai->RestrictedSidHash->SidAttr[i].Attributes;
                    memcpy( sdst, s, sl );
                    sdst += sl;
                }
                p = (char *)&sa[restr_cnt] + ((restr_bytes + 3) & ~3u);
            }
            ch32->SidCount = cap_cnt;
            if (cap_cnt)
            {
                SID_AND_ATTRIBUTES32 *sa = (SID_AND_ATTRIBUTES32 *)p;
                char *sdst = (char *)&sa[cap_cnt];
                ch32->SidAttr = PtrToUlong( sa );
                for (i = 0; i < cap_cnt; i++)
                {
                    SID *s = tai->CapabilitiesHash->SidAttr[i].Sid;
                    ULONG sl = offsetof( SID, SubAuthority[s->SubAuthorityCount] );
                    sa[i].Sid = PtrToUlong( sdst );
                    sa[i].Attributes = tai->CapabilitiesHash->SidAttr[i].Attributes;
                    memcpy( sdst, s, sl );
                    sdst += sl;
                }
                p = (char *)&sa[cap_cnt] + ((cap_bytes + 3) & ~3u);
            }
            tai32->Privileges = PtrToUlong( p );
            if (tai->Privileges) memcpy( p, tai->Privileges, priv_bytes );
            p += (priv_bytes + 3) & ~3u;
            if (pkg_bytes)
            {
                tai32->PackageSid = PtrToUlong( p );
                memcpy( p, tai->PackageSid, pkg_bytes );
                p += (pkg_bytes + 3) & ~3u;
            }
            if (trust_bytes)
            {
                tai32->TrustLevelSid = PtrToUlong( p );
                memcpy( p, tai->TrustLevelSid, trust_bytes );
                p += (trust_bytes + 3) & ~3u;
            }
            sa_hdr = (TOKEN_SECURITY_ATTRIBUTES_HDR32 *)p;
            sa_hdr->Version = 1;
            sa_hdr->Reserved = 0;
            sa_hdr->AttributeCount = 0;
            sa_hdr->pAttributeV1 = 0;
            tai32->SecurityAttributes = PtrToUlong( sa_hdr );
        }
        return STATUS_SUCCESS;
    }

    case TokenUserClaimAttributes:
    case TokenDeviceClaimAttributes:
    case TokenSecurityAttributes:
    case TokenSingletonAttributes:
    {
        DWORD dummy;
        status = NtQueryInformationToken( handle, TokenType, &dummy, sizeof(dummy), &ret_size );
        if (status) return status;
        *retlen = sizeof(TOKEN_SECURITY_ATTRIBUTES_HDR32);
        if (len < sizeof(TOKEN_SECURITY_ATTRIBUTES_HDR32)) return STATUS_BUFFER_TOO_SMALL;
        {
            TOKEN_SECURITY_ATTRIBUTES_HDR32 *hdr = info;
            hdr->Version = 1;
            hdr->Reserved = 0;
            hdr->AttributeCount = 0;
            hdr->pAttributeV1 = 0;
        }
        return STATUS_SUCCESS;
    }

    case TokenBnoIsolation:
    {
        DWORD dummy;
        status = NtQueryInformationToken( handle, TokenType, &dummy, sizeof(dummy), &ret_size );
        if (status) return status;
        *retlen = sizeof(TOKEN_BNO_ISOLATION_INFORMATION32);
        if (len < sizeof(TOKEN_BNO_ISOLATION_INFORMATION32)) return STATUS_BUFFER_TOO_SMALL;
        memset( info, 0, sizeof(TOKEN_BNO_ISOLATION_INFORMATION32) );
        return STATUS_SUCCESS;
    }

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}


/**********************************************************************
 *           wow64_NtQuerySecurityObject
 */
NTSTATUS WINAPI wow64_NtQuerySecurityObject( UINT *args )
{
    HANDLE handle = get_handle( &args );
    SECURITY_INFORMATION info = get_ulong( &args );
    SECURITY_DESCRIPTOR *sd = get_ptr( &args );
    ULONG len = get_ulong( &args );
    ULONG *retlen = get_ptr( &args );

    /* returned descriptor is always SE_SELF_RELATIVE, no mapping needed */
    return NtQuerySecurityObject( handle, info, sd, len, retlen );
}


/**********************************************************************
 *           wow64_NtSetInformationToken
 */
NTSTATUS WINAPI wow64_NtSetInformationToken( UINT *args )
{
    HANDLE handle = get_handle( &args );
    TOKEN_INFORMATION_CLASS class = get_ulong( &args );
    void *ptr = get_ptr( &args );
    ULONG len = get_ulong( &args );

    if (len)
    {
        if (!ptr) return STATUS_ACCESS_VIOLATION;
        if ((ULONG_PTR)ptr & 3) return STATUS_DATATYPE_MISALIGNMENT;
    }

    switch ((unsigned int)class)
    {
    case TokenOwner:
    case TokenPrimaryGroup:
        if (len < sizeof(ULONG))
            return NtSetInformationToken( handle, class, ptr, 0 );
        {
            void *sid = ULongToPtr( *(ULONG *)ptr );
            return NtSetInformationToken( handle, class, &sid, sizeof(sid) );
        }

    case TokenIntegrityLevel: /* TOKEN_MANDATORY_LABEL */
        if (len < sizeof(TOKEN_MANDATORY_LABEL32))
            return NtSetInformationToken( handle, class, ptr, 0 );
        {
            TOKEN_MANDATORY_LABEL32 *label32 = ptr;
            TOKEN_MANDATORY_LABEL label;

            label.Label.Sid = ULongToPtr( label32->Label.Sid );
            label.Label.Attributes = label32->Label.Attributes;
            return NtSetInformationToken( handle, class, &label, sizeof(label) );
        }

    case TokenDefaultDacl:   /* TOKEN_DEFAULT_DACL */
        if (len < sizeof(TOKEN_DEFAULT_DACL32))
            return NtSetInformationToken( handle, class, ptr, 0 );
        {
            TOKEN_DEFAULT_DACL32 *dacl32 = ptr;
            TOKEN_DEFAULT_DACL dacl = { ULongToPtr( dacl32->DefaultDacl ) };

            return NtSetInformationToken( handle, class, &dacl, sizeof(dacl) );
        }

    case TokenLinkedToken:
        if (len != sizeof(ULONG))
            return NtSetInformationToken( handle, class, ptr, 0 );
        {
            TOKEN_LINKED_TOKEN lt = { LongToHandle( *(ULONG *)ptr ) };
            return NtSetInformationToken( handle, class, &lt, sizeof(lt) );
        }

    case TokenSessionId:
    case TokenSessionReference:
    case TokenAuditPolicy:
    case TokenOrigin:
    case TokenVirtualizationAllowed:
    case TokenVirtualizationEnabled:
    case TokenUIAccess:
    case TokenMandatoryPolicy:
    case TokenIsAppContainer:
    case TokenSecurityAttributes:
    case TokenPrivateNameSpace:
    case TokenChildProcessFlags:
    case 52:
    case 58:
        return NtSetInformationToken( handle, class, ptr, len );

    default:
        return STATUS_INVALID_INFO_CLASS;
    }
}


/**********************************************************************
 *           wow64_NtSetSecurityObject
 */
NTSTATUS WINAPI wow64_NtSetSecurityObject( UINT *args )
{
    HANDLE handle = get_handle( &args );
    SECURITY_INFORMATION info = get_ulong( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );

    SECURITY_DESCRIPTOR sd;

    return NtSetSecurityObject( handle, info, secdesc_32to64( &sd, sd32 ));
}


/**********************************************************************
 *           wow64_NtCompareSigningLevels
 */
NTSTATUS WINAPI wow64_NtCompareSigningLevels( UINT *args )
{
    UCHAR current_level = (UCHAR)get_ulong( &args );
    UCHAR required_level = (UCHAR)get_ulong( &args );

    return NtCompareSigningLevels( current_level, required_level );
}


/**********************************************************************
 *           wow64_NtQuerySecurityAttributesToken
 */
NTSTATUS WINAPI wow64_NtQuerySecurityAttributesToken( UINT *args )
{
    HANDLE token = get_handle( &args );
    UNICODE_STRING32 *attrs32 = get_ptr( &args );
    ULONG count = get_ulong( &args );
    void *buffer = get_ptr( &args );
    ULONG length = get_ulong( &args );
    ULONG *ret_len = get_ptr( &args );

    UNICODE_STRING attr;
    if (count && !attrs32) return STATUS_INVALID_PARAMETER;
    return NtQuerySecurityAttributesToken( token, attrs32 ? unicode_str_32to64( &attr, attrs32 ) : NULL,
                                           count, buffer, length, ret_len );
}


/**********************************************************************
 *           wow64_NtGetCachedSigningLevel
 */
NTSTATUS WINAPI wow64_NtGetCachedSigningLevel( UINT *args )
{
    HANDLE file = get_handle( &args );
    ULONG *flags = get_ptr( &args );
    UCHAR *level = get_ptr( &args );
    UCHAR *thumbprint = get_ptr( &args );
    ULONG *thumbprint_size = get_ptr( &args );
    ULONG *thumbprint_alg = get_ptr( &args );

    return NtGetCachedSigningLevel( file, flags, level, thumbprint, thumbprint_size, thumbprint_alg );
}


/**********************************************************************
 *           wow64_NtSetCachedSigningLevel
 */
NTSTATUS WINAPI wow64_NtSetCachedSigningLevel( UINT *args )
{
    ULONG flags = get_ulong( &args );
    UCHAR level = (UCHAR)get_ulong( &args );
    ULONG *source32 = get_ptr( &args );
    ULONG count = get_ulong( &args );
    HANDLE target = get_handle( &args );

    HANDLE *sources = NULL;
    ULONG i;

    if (count)
    {
        if (!source32) return STATUS_INVALID_PARAMETER;
        sources = Wow64AllocateTemp( count * sizeof(*sources) );
        for (i = 0; i < count; i++) sources[i] = LongToHandle( source32[i] );
    }
    return NtSetCachedSigningLevel( flags, level, sources, count, target );
}


/**********************************************************************
 *           wow64_NtSetCachedSigningLevel2
 */
NTSTATUS WINAPI wow64_NtSetCachedSigningLevel2( UINT *args )
{
    ULONG flags = get_ulong( &args );
    UCHAR level = (UCHAR)get_ulong( &args );
    ULONG *source32 = get_ptr( &args );
    ULONG count = get_ulong( &args );
    HANDLE target = get_handle( &args );
    void *info = get_ptr( &args );

    HANDLE *sources = NULL;
    ULONG i;

    if (count)
    {
        if (!source32) return STATUS_INVALID_PARAMETER;
        sources = Wow64AllocateTemp( count * sizeof(*sources) );
        for (i = 0; i < count; i++) sources[i] = LongToHandle( source32[i] );
    }
    return NtSetCachedSigningLevel2( flags, level, sources, count, target, info );
}


/**********************************************************************
 *           wow64_NtAccessCheckByType
 */
NTSTATUS WINAPI wow64_NtAccessCheckByType( UINT *args )
{
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    PSID principal_sid = get_ptr( &args );
    HANDLE token = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    void *obj_list = get_ptr( &args );
    ULONG list_len = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    ULONG *priv_len = get_ptr( &args );
    ACCESS_MASK *granted = get_ptr( &args );
    NTSTATUS *status = get_ptr( &args );

    SECURITY_DESCRIPTOR sd;

    return NtAccessCheckByType( secdesc_32to64( &sd, sd32 ), principal_sid, token, access,
                                obj_list, list_len, mapping, privs, priv_len, granted, status );
}


/**********************************************************************
 *           wow64_NtAccessCheckByTypeResultList
 */
NTSTATUS WINAPI wow64_NtAccessCheckByTypeResultList( UINT *args )
{
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    PSID principal_sid = get_ptr( &args );
    HANDLE token = get_handle( &args );
    ACCESS_MASK access = get_ulong( &args );
    void *obj_list = get_ptr( &args );
    ULONG list_len = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    ULONG *priv_len = get_ptr( &args );
    ACCESS_MASK *granted = get_ptr( &args );
    NTSTATUS *status = get_ptr( &args );

    SECURITY_DESCRIPTOR sd;

    return NtAccessCheckByTypeResultList( secdesc_32to64( &sd, sd32 ), principal_sid, token, access,
                                          obj_list, list_len, mapping, privs, priv_len, granted, status );
}


/**********************************************************************
 *           wow64_NtAccessCheckByTypeResultListAndAuditAlarm
 */
NTSTATUS WINAPI wow64_NtAccessCheckByTypeResultListAndAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    void *handle_id = get_ptr( &args );
    UNICODE_STRING32 *type32 = get_ptr( &args );
    UNICODE_STRING32 *obj32 = get_ptr( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    PSID principal_sid = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    AUDIT_EVENT_TYPE audit_type = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    void *obj_list = get_ptr( &args );
    ULONG list_len = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    BOOLEAN creation = get_ulong( &args );
    ACCESS_MASK *granted = get_ptr( &args );
    NTSTATUS *status = get_ptr( &args );
    BOOLEAN *on_close = get_ptr( &args );

    UNICODE_STRING sub, type, obj;
    SECURITY_DESCRIPTOR sd;

    return NtAccessCheckByTypeResultListAndAuditAlarm( unicode_str_32to64( &sub, sub32 ), handle_id,
                                                       unicode_str_32to64( &type, type32 ),
                                                       unicode_str_32to64( &obj, obj32 ),
                                                       secdesc_32to64( &sd, sd32 ), principal_sid,
                                                       access, audit_type, flags, obj_list, list_len,
                                                       mapping, creation, granted, status, on_close );
}


/**********************************************************************
 *           wow64_NtAccessCheckByTypeResultListAndAuditAlarmByHandle
 */
NTSTATUS WINAPI wow64_NtAccessCheckByTypeResultListAndAuditAlarmByHandle( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    void *handle_id = get_ptr( &args );
    HANDLE client_token = get_handle( &args );
    UNICODE_STRING32 *type32 = get_ptr( &args );
    UNICODE_STRING32 *obj32 = get_ptr( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    PSID principal_sid = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    AUDIT_EVENT_TYPE audit_type = get_ulong( &args );
    ULONG flags = get_ulong( &args );
    void *obj_list = get_ptr( &args );
    ULONG list_len = get_ulong( &args );
    GENERIC_MAPPING *mapping = get_ptr( &args );
    BOOLEAN creation = get_ulong( &args );
    ACCESS_MASK *granted = get_ptr( &args );
    NTSTATUS *status = get_ptr( &args );
    BOOLEAN *on_close = get_ptr( &args );

    UNICODE_STRING sub, type, obj;
    SECURITY_DESCRIPTOR sd;

    return NtAccessCheckByTypeResultListAndAuditAlarmByHandle( unicode_str_32to64( &sub, sub32 ), handle_id,
                                                               client_token, unicode_str_32to64( &type, type32 ),
                                                               unicode_str_32to64( &obj, obj32 ),
                                                               secdesc_32to64( &sd, sd32 ), principal_sid,
                                                               access, audit_type, flags, obj_list, list_len,
                                                               mapping, creation, granted, status, on_close );
}


/**********************************************************************
 *           wow64_NtRevertContainerImpersonation
 */
NTSTATUS WINAPI wow64_NtRevertContainerImpersonation( UINT *args )
{
    return NtRevertContainerImpersonation();
}


/**********************************************************************
 *           wow64_NtImpersonateThread
 */
NTSTATUS WINAPI wow64_NtImpersonateThread( UINT *args )
{
    HANDLE thread = get_handle( &args );
    HANDLE target = get_handle( &args );
    SECURITY_QUALITY_OF_SERVICE *qos = get_ptr( &args );

    return NtImpersonateThread( thread, target, qos );
}


/**********************************************************************
 *           wow64_NtAdjustTokenClaimsAndDeviceGroups
 */
NTSTATUS WINAPI wow64_NtAdjustTokenClaimsAndDeviceGroups( UINT *args )
{
    HANDLE token = get_handle( &args );
    BOOLEAN user_reset = get_ulong( &args );
    BOOLEAN device_reset = get_ulong( &args );
    BOOLEAN groups_reset = get_ulong( &args );
    void *a5 = get_ptr( &args );
    void *a6 = get_ptr( &args );
    void *a7 = get_ptr( &args );
    void *a8 = get_ptr( &args );
    void *a9 = get_ptr( &args );
    void *a10 = get_ptr( &args );
    void *a11 = get_ptr( &args );
    void *a12 = get_ptr( &args );
    ULONG a13 = get_ulong( &args );
    void *a14 = get_ptr( &args );
    void *a15 = get_ptr( &args );
    ULONG *a16 = get_ptr( &args );

    return NtAdjustTokenClaimsAndDeviceGroups( token, user_reset, device_reset, groups_reset,
                                               a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16 );
}


/**********************************************************************
 *           wow64_NtCreateTokenEx
 */
NTSTATUS WINAPI wow64_NtCreateTokenEx( UINT *args )
{
    ULONG *handle_ptr = get_ptr( &args );
    ACCESS_MASK access = get_ulong( &args );
    OBJECT_ATTRIBUTES32 *attr32 = get_ptr( &args );
    TOKEN_TYPE type = get_ulong( &args );
    LUID *auth_id = get_ptr( &args );
    LARGE_INTEGER *expiration = get_ptr( &args );
    void *user = get_ptr( &args );
    void *groups = get_ptr( &args );
    void *privs = get_ptr( &args );
    void *user_attrs = get_ptr( &args );
    void *device_attrs = get_ptr( &args );
    void *owner = get_ptr( &args );
    void *primary_group = get_ptr( &args );
    void *dacl = get_ptr( &args );
    void *source = get_ptr( &args );
    void *device_groups = get_ptr( &args );
    void *auth_policy = get_ptr( &args );

    struct object_attr64 attr;
    HANDLE handle = 0;
    NTSTATUS status;

    status = NtCreateTokenEx( &handle, access, objattr_32to64( &attr, attr32 ), type, auth_id, expiration,
                              user, groups, privs, user_attrs, device_attrs, owner, primary_group,
                              dacl, source, device_groups, auth_policy );
    put_handle( handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtFilterTokenEx
 */
NTSTATUS WINAPI wow64_NtFilterTokenEx( UINT *args )
{
    HANDLE token = get_handle( &args );
    ULONG flags = get_ulong( &args );
    TOKEN_GROUPS32 *sids32 = get_ptr( &args );
    TOKEN_PRIVILEGES *privs = get_ptr( &args );
    TOKEN_GROUPS32 *restricted32 = get_ptr( &args );
    ULONG c1 = get_ulong( &args );
    void *p1 = get_ptr( &args );
    ULONG c2 = get_ulong( &args );
    void *p2 = get_ptr( &args );
    ULONG c3 = get_ulong( &args );
    void *p3 = get_ptr( &args );
    ULONG c4 = get_ulong( &args );
    void *p4 = get_ptr( &args );
    ULONG *new_handle_ptr = get_ptr( &args );

    TOKEN_GROUPS *sids, *restricted;
    HANDLE handle = 0;
    NTSTATUS status = STATUS_SUCCESS;

    sids = token_groups_32to64( sids32, &status );
    if (status) return status;
    restricted = token_groups_32to64( restricted32, &status );
    if (status) return status;
    status = NtFilterTokenEx( token, flags, sids, privs, restricted, c1, p1, c2, p2, c3, p3, c4, p4, &handle );
    put_handle( new_handle_ptr, handle );
    return status;
}


/**********************************************************************
 *           wow64_NtDeleteObjectAuditAlarm
 */
NTSTATUS WINAPI wow64_NtDeleteObjectAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    void *handle_id = get_ptr( &args );
    BOOLEAN on_close = get_ulong( &args );

    UNICODE_STRING sub;
    return NtDeleteObjectAuditAlarm( unicode_str_32to64( &sub, sub32 ), handle_id, on_close );
}


/**********************************************************************
 *           wow64_NtOpenObjectAuditAlarm
 */
NTSTATUS WINAPI wow64_NtOpenObjectAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    ULONG *handle_id = get_ptr( &args );
    UNICODE_STRING32 *type32 = get_ptr( &args );
    UNICODE_STRING32 *obj32 = get_ptr( &args );
    SECURITY_DESCRIPTOR *sd32 = get_ptr( &args );
    HANDLE client_token = get_handle( &args );
    ACCESS_MASK desired = get_ulong( &args );
    ACCESS_MASK granted = get_ulong( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    BOOLEAN creation = get_ulong( &args );
    BOOLEAN access_granted = get_ulong( &args );
    BOOLEAN *on_close = get_ptr( &args );

    UNICODE_STRING sub, type, obj;
    SECURITY_DESCRIPTOR sd;
    HANDLE id = handle_id ? LongToHandle( *handle_id ) : NULL;

    return NtOpenObjectAuditAlarm( unicode_str_32to64( &sub, sub32 ), handle_id ? &id : NULL,
                                   unicode_str_32to64( &type, type32 ), unicode_str_32to64( &obj, obj32 ),
                                   secdesc_32to64( &sd, sd32 ), client_token, desired, granted,
                                   privs, creation, access_granted, on_close );
}


/**********************************************************************
 *           wow64_NtPrivilegeObjectAuditAlarm
 */
NTSTATUS WINAPI wow64_NtPrivilegeObjectAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    HANDLE handle_id = get_handle( &args );
    HANDLE token = get_handle( &args );
    ULONG desired = get_ulong( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    BOOLEAN granted = get_ulong( &args );

    UNICODE_STRING sub;
    return NtPrivilegeObjectAuditAlarm( unicode_str_32to64( &sub, sub32 ), handle_id, token, desired, privs, granted );
}


/**********************************************************************
 *           wow64_NtPrivilegedServiceAuditAlarm
 */
NTSTATUS WINAPI wow64_NtPrivilegedServiceAuditAlarm( UINT *args )
{
    UNICODE_STRING32 *sub32 = get_ptr( &args );
    UNICODE_STRING32 *svc32 = get_ptr( &args );
    HANDLE token = get_handle( &args );
    PRIVILEGE_SET *privs = get_ptr( &args );
    BOOLEAN granted = get_ulong( &args );

    UNICODE_STRING sub, svc;
    return NtPrivilegedServiceAuditAlarm( unicode_str_32to64( &sub, sub32 ), unicode_str_32to64( &svc, svc32 ),
                                          token, privs, granted );
}


/**********************************************************************
 *           wow64_NtQuerySecurityPolicy
 */
NTSTATUS WINAPI wow64_NtQuerySecurityPolicy( UINT *args )
{
    UNICODE_STRING32 *policy32 = get_ptr( &args );
    UNICODE_STRING32 *key32 = get_ptr( &args );
    UNICODE_STRING32 *val32 = get_ptr( &args );
    ULONG val_type = get_ulong( &args );
    void *value = get_ptr( &args );
    ULONG *val_size = get_ptr( &args );

    UNICODE_STRING policy, key, val;
    return NtQuerySecurityPolicy( unicode_str_32to64( &policy, policy32 ), unicode_str_32to64( &key, key32 ),
                                  unicode_str_32to64( &val, val32 ), val_type, value, val_size );
}
